// The engine: the events of the song, handed to the voice of each layer (sampler.h), and the layer chain of the web app's
// synth.js (the distortion chain of bass, chords, pad and lead, mute, fader, trim, balance, master, the reverb and the shared room, echo,
// brightness shelf, bus compressor and limiter). The vibrato and chorus of those layers come right behind the distortion chain.
#include "btg/engine.h"

#include "btg/generator.h"
#include "btg/pack.h"
#include "compressor.h"
#include "convolver.h"
#include "echo.h"
#include "amp_model.h"
#include "amp_probe.h"
#include "nam_amp.h"
#include "guitar_fx.h"
#include "mod_fx.h"
#include "patch.h"
#include "sampler.h"
#include "sound_data.h"
#include "sound_model.h"
#include "tape.h"
#include "track_internal.h"

#include <nlohmann/json.hpp>

#include <array>
#include <atomic>
#include <future>
#include <iterator>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace btg {
namespace {

using detail::ART_NAMES;
using detail::Art;
using detail::HIT_NAMES;
using detail::LAYER_NAMES;
using detail::makeVoice;
using detail::PlayEvent;
using detail::PlaySong;
using detail::Rng;
using detail::SynthTone;
using detail::Tone;
using detail::Tones;
using detail::Tuning;
using detail::Voice;
using detail::VoiceState;
using json = nlohmann::json;

const int CHUNK = 256;
static_assert(CHUNK == detail::SYNTH_FRAMES, "a synth tone renders at most SYNTH_FRAMES frames per call: the chunk");
const double MASTER = 0.6; // synth.js: master.gain.value = MASTER * mix.level

// What the audio thread plays with: the voice of every layer (nullptr = silent), its serial and the layer's place by mix/pan, and the
// sum's values from the timbre (masterParams): gain, shelf and the width that multiplies every place; the sends (masterParams,
// drumParams, mix/room) and their two convolvers, built on the control thread for the rate of the last prepare (none before it) and
// used and changed only by the audio thread; the echo's values (its line lives on the audio side); the bus (applyBus of synth.js); the
// layer effects' values (fxChainParams and the vibrato and chorus knobs, only the four layers with a chain have any).
struct Setup {
    std::shared_ptr<const Voice> voice[Engine::layerCount];
    uint64_t serial[Engine::layerCount] = {};
    float pan[Engine::layerCount] = {};
    detail::FxChainParams fx[Engine::layerCount] = {};
    double vibrato[Engine::layerCount] = {}, chorus[Engine::layerCount] = {}; // modParams takes them with the tempo of the moment
    // the layer's amp (amp_model.h; the tuning's amp/<layer>, where the layer's voice plays one): the preset's place in soundData().amps
    // (-1: none), the gain into it and the tone in dB, the share of the amp beside the dry voice, the level after it (linear), and the scale
    // of its input: the layer's trim times MASTER, so that the amp hears the layer at the level it has in the mix, the level of the voices
    // the presets were fitted on (amp-input.mjs: btg_render's output); taken back after it
    // `nam`: a NAM model in place of the preset, per generation (Impl::namRuns owns them; freed only in prepare, when nothing renders);
    // `twin`: the right guitar's own runs of it, where the layer is played twice (`doubled`)
    struct Amp {
        int preset = -1;
        double gain = 0.0;
        detail::AmpEq eq;
        double mix = 1.0, out = 1.0, in = 1.0;
        detail::NamRun* nam[2] = {};
        detail::NamRun* twin[2] = {};
        bool on() const { return preset >= 0 || nam[0] != nullptr; }
        bool operator==(const Amp&) const = default;
    } amp[Engine::layerCount];
    bool doubled = false; // the chords are a guitar played twice, one left and one right (detail::doubledGuitar)
    detail::TapeParams tape;
    float drumsGain = 1.0f; // the style's, on the drums alone (mix/style, drums)
    double masterGain = 0.6, styleGain = 1.0, shelfDb = 0.0, shelfHz = 800.0, width = 1.0;
    double reverbWet = 0.15, roomSend = 0.0, roomWet = 1.0, roomTone = 7000.0, roomSends[Engine::layerCount] = {};
    detail::Sends sends[Engine::layerCount]; // the instruments' own shares (the drums and the percussion have roomSend)
    std::shared_ptr<detail::Convolver> reverb, room;
    double echoWet = 0.3, echoFeedback = 0.38, echoTone = 2400.0;
    // The sum's compressors (threshold dB, knee dB, ratio, attack s, release s) and the gains behind them: on = glue compressor, then
    // limiter at the ceiling; off = the old limiter alone (-10 dB, with the make-up the compressor gives itself).
    // The defaults are the web's (MIX_TUNABLES: on 0); only setCompressors() without a setup reads them, and that one never runs without one.
    struct Bus { bool on = false; float glue[5] = { 0, 0, 1, 0.03f, 0.25f }, limiter[5] = { -10, 0, 20, 0.001f, 0.1f }; double glueOut = 1.0, limiterOut = 1.0; } bus;
};

void clear(detail::Biquad& f) { f.x1 = f.x2 = f.y1 = f.y2 = 0.0; } // the filter's state, not its coefficients

// Tones::late for an event `at` frames into the chunk on `frame`: less than 1/2048 frame after the frame counts as the frame, where
// Chromium starts a buffer (TimeToSampleFrame rounds through 1/1024 frame) while its params' events wait for the next frame, so that no
// tone's start plays its first frame at the gains' defaults (the beat arithmetic puts events on the grid a hair after their frame; a source
// a voice starts at a time it derives, such as the organ's click at a note's end, still can)
double lateOf(double at, int frame) { return at - frame < 1.0 / 2048 ? 0.0 : at - frame; }

} // namespace

struct Engine::Impl {
    // control side, under `control` (every control call and prepare take it; the audio thread never)
    std::recursive_mutex control;
    double rate = 0.0; // of the last prepare: the rate the responses are built for
    // The convolvers of the setups: the same objects while rate, the style's hall and mix.roomSize stay, so that their state goes on across knob moves.
    std::shared_ptr<detail::Convolver> reverb, room;
    std::array<double, 3> hall {}; // of `reverb`: seconds, decay, tone (mix/hall)
    double roomSize = NAN; // of `room`
    // Every reverb built for this rate, by its hall: building one takes 10 to 15 ms, more than a style switch does otherwise. The audio thread's last hold on one
    // (`leaving`) is never the last of all.
    // shortcut: none is dropped while the rate stays (two of a hall at most, 6 MB each for one of 4 s), upgrade: drop the oldest when more than a handful of styles bring halls
    std::vector<std::pair<std::array<double, 3>, std::shared_ptr<detail::Convolver>>> halls;
    PackSource source;
    // shortcut: packs are never released while the engine lives (tones point into them); release by reference count when memory matters.
    std::map<std::string, std::shared_ptr<const Pack>> packs;
    struct Chosen { std::string key, status = "silent"; std::shared_ptr<const Voice> voice; uint64_t serial = 0; };
    using Voices = std::array<Chosen, layerCount>;
    Voices chosen;
    Tuning tuning;
    detail::Timbre timbre; // DEFAULT_TIMBRE until setSound
    uint64_t serials = 0;
    std::shared_ptr<const PlaySong> current; // the song last set: the chosen voices are prepared for it at `rate` (Voice::prepare)
    // The keeper (phase-5-design.md 3, "Task 24's buffers"): every set of buffers a prepared voice holds (Voice::held), kept here until its
    // use_count() is 1, so that the last reference is dropped here, on the control thread, never by the audio thread. A tone copies a set only
    // from a voice it plays (a setup's), and voices are freed only on this thread: once neither a voice nor a tone holds a set, nothing can
    // reach it again, and the tones' own drops (a tone reused, or found inactive in the chunk loop) are never the last.
    std::vector<std::shared_ptr<const void>> keep;
    // Song and setup reach the audio thread through `pending`; it hands the ones it dropped back through `retired`, freed here.
    std::mutex swap;
    std::shared_ptr<const PlaySong> pendingSong, retiredSong;
    std::shared_ptr<const Setup> pendingSetup, retiredSetup;
    bool pendingAnew = false; // the pending song and setup are a setSong's: a playing song goes over to them as a whole (joinSong)
    std::atomic<bool> hasPending { false };
    std::atomic<double> lengthBeats { 0.0 }, bpm { 120.0 };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<float> fader[layerCount], pan[layerCount], master { 1.0f }, peaks[layerCount + 1];
    std::atomic<double> ampInPeak[layerCount] = {}, ampInSum[layerCount] = {}, ampInCount[layerCount] = {}; // takeAmpInput: the audio thread adds, a tool takes
    std::atomic<bool> muted[layerCount];
    std::atomic<bool> limiterOn { true };
    std::atomic<int> note { -1 }; // playNote's layer until the next block takes it
    VoiceState noteState;         // audio side: a standing note's own voice state, fresh for each (the web's audition builds its voice anew per note)
    VoiceState auditions[layerCount]; // audio side: a Model D layer's standing notes, one state each (they share its slot: a new note goes on from the last)
    float trim[layerCount]; // synth.js, LAYER_AUDIO
    bool roomLayer[layerCount]; // LAYER_AUDIO room: the layer goes into the reverb through roomSend

    // audio side
    std::shared_ptr<const PlaySong> song;
    std::shared_ptr<const Setup> setup;
    std::shared_ptr<detail::Convolver> leaving; // the hall of the setup before, fading out with nothing going in (`halls` holds it, too)
    int leavingLeft = 0;                        // frames of that fade still to come
    VoiceState states[layerCount];
    Tones tones;
    size_t next = 0;
    double expected = 0.0;
    bool wasPlaying = false, reseek = true;
    bool startPending = false; // a play began and the clock has not moved yet (a lead): the song's place is taken at its first moving block
    unsigned starts = 0; // Transport::Block::starts of the last block
    double skipBefore = -INFINITY; // song beat of the last jump less a frame: events triggered before it do not play (but see render)
    float gainNow[layerCount] = {}, panNow[layerCount] = {}, masterNow = 1.0f;
    float spreadNow[2] = { 1.0f, 1.0f }; // per channel, how far the two guitars of a doubled one stand apart (spreadTarget)
    // The layers with a distortion chain and a modulation chain behind it (src/core/layers.js 10 to 15: fx), their chains in two generations
    // (phase 5 ruling 5, applyFx): tones.gen[l] is the one a tone started now rings through (Tone::gen). Per generation: whether the chains
    // run in two channels, and the frames rendered since it last had an active tone (up to `drain`: see the chunk loop). The values the
    // current generation was last given (modApplied: vibrato, chorus and the tempo of the last modParams).
    static constexpr Layer FX_LAYERS[] = { bass, chords, pad, lead };
    detail::GuitarFx guitar[2][layerCount];
    detail::ModFx mod[2][layerCount];
    // the amps before the distortion chains (Setup::Amp): the presets built for the rate at prepare, per generation and layer a run per channel,
    // the values it was set to, and the dry voice delayed by the amp's latency for the mix (AMP_LINE frames: a whole
    // chunk goes in before it is read, so it holds that and any amp's latency, at most 256)
    static constexpr int AMP_LINE = CHUNK + 256;
    std::vector<detail::AmpPreset> ampPresets;
    // NAM models (Engine::setNamModel): by id, and per layer and id the runs of both generations at the current rate (built when a
    // setup first needs them, on the control thread; prepare frees them, at a new rate). The audio side's buffers for a chunk of a NAM amp.
    // shortcut: a run is never freed while the rate stays (a model removed in the app keeps its runs, about 1 MB each); free unused ones in prepare when memory matters.
    std::map<uint64_t, std::shared_ptr<const detail::NamModel>> namModels;
    using NamRuns = std::array<std::unique_ptr<detail::NamRun>, 4>; // both generations', then those of a doubled guitar's right side (built when it is first doubled)
    std::map<std::tuple<int, uint64_t, bool>, NamRuns> namRuns; // layer, id, full size
    float namIn[CHUNK] = {}, namOut[CHUNK] = {};
    int namTail = 0; // frames a NAM amp rings after its input ends (its receptive field, about 0.13 s): its chain runs that much longer
    void meterAmpInput(int l, const float* x, int n) { // audio thread: plain loads and stores (only it writes), no lock
        double peak = ampInPeak[l].load(std::memory_order_relaxed), sum = 0;
        for (int i = 0; i < n; ++i) { peak = std::max(peak, static_cast<double>(std::fabs(x[i]))); sum += static_cast<double>(x[i]) * x[i]; }
        ampInPeak[l].store(peak, std::memory_order_relaxed);
        ampInSum[l].store(ampInSum[l].load(std::memory_order_relaxed) + sum, std::memory_order_relaxed);
        ampInCount[l].store(ampInCount[l].load(std::memory_order_relaxed) + n, std::memory_order_relaxed);
    }
    // A switch of a layer's amp while playing (setAmp): the configuration it left, the bank of preset runs that one plays on, the frames the new
    // one still warms up silently and the frames of the fade left (of `frames`)
    struct AmpFade { Setup::Amp from; int bank = 0, warm = 0, left = 0, frames = 1; };
    AmpFade ampFade[2][layerCount];
    int ampBank[2][layerCount] = {}; // which bank of preset runs (amp[bank]) the configuration in force plays on
    float ampNow[2][CHUNK] = {}, ampWas[2][CHUNK] = {};
    // Audio thread: one configuration's output on a chunk whose input is io and whose dry frames the line holds from `pos` on: the amp mixed
    // with its dry line at its own latency; no amp: the input as it is
    static void middle(const float* left, const float* right, int channels, double in, float* mid, int count) { // what a NAM amp hears
        for (int i = 0; i < count; ++i) mid[i] = static_cast<float>((channels == 2 ? 0.5f * (left[i] + right[i]) : left[i]) * in);
    }
    void ampOut(const Setup::Amp& a, int g, int l, int bank, int channels, float* const io[2], float out[2][CHUNK], int count, int pos) {
        if (a.nam[g] != nullptr) {
            const int sides = a.twin[g] != nullptr && channels == 2 ? 2 : 1;
            for (int side = 0; side < sides; ++side) {
                detail::NamRun& run = side == 0 ? *a.nam[g] : *a.twin[g];
                if (networkIn) std::copy(networked[side], networked[side] + count, out[side]); // offline: no switch, one generation
                else {
                    float heard[CHUNK];
                    middle(io[side], io[1], sides == 2 ? 1 : channels, a.in, heard, count);
                    run.network(heard, out[side], count);
                }
                run.finish(out[side], count);
                for (int i = 0; i < count; ++i) out[side][i] = static_cast<float>(out[side][i] * a.out / a.in);
            }
            if (channels > sides) std::copy(out[0], out[0] + count, out[1]);
        } else if (a.preset >= 0) {
            for (int c = 0; c < channels; ++c) {
                for (int i = 0; i < count; ++i) out[c][i] = static_cast<float>(io[c][i] * a.in);
                amp[bank][g][l][c].process(out[c], count);
                for (int i = 0; i < count; ++i) out[c][i] = static_cast<float>(out[c][i] * a.out / a.in);
            }
        } else {
            for (int c = 0; c < channels; ++c) std::copy(io[c], io[c] + count, out[c]);
            return;
        }
        if (a.mix >= 1.0) return;
        const int lag = a.nam[g] != nullptr ? a.nam[g]->latency() : detail::AmpRun::latency();
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < count; ++i)
                out[c][i] = static_cast<float>(a.mix * out[c][i] + (1.0 - a.mix) * ampLine[g][l][c][(pos + i - lag + 2 * AMP_LINE) % AMP_LINE]);
    }
    int drainOf(int g, int l) const { return drain + (ampApplied[g][l].nam[g] != nullptr ? namTail : 0); }
    // Control thread, or one it waits for (each with another layer): the runs of the model `value` names (the tuning's "nam") for layer l, none when there is none (yet).
    // twice: those of the right side too (NamRuns)
    std::array<detail::NamRun*, 4> namFor(int l, double value, bool full, bool twice) {
        if (value < 0 || rate <= 0) return {};
        const uint64_t id = static_cast<uint64_t>(value);
        const auto model = namModels.find(id);
        if (model == namModels.end()) return {};
        NamRuns& runs = runsOf({ l, id, full });
        const size_t wanted = twice ? 4 : 2;
        std::array<std::future<std::unique_ptr<detail::NamRun>>, 4> building;
        for (size_t i = 0; i < wanted; ++i)
            if (!runs[i]) building[i] = std::async(std::launch::async, [&] { std::string error; return detail::NamRun::make(model->second, rate, CHUNK, error, full, l == bass); });
        std::array<detail::NamRun*, 4> out {};
        for (size_t i = 0; i < wanted; ++i) {
            if (building[i].valid()) runs[i] = building[i].get();
            out[i] = runs[i].get();
        }
        if (std::find(out.begin(), out.begin() + static_cast<long>(wanted), nullptr) != out.begin() + static_cast<long>(wanted)) return {};
        return out;
    }
    bool draft = false; // Engine::setDraft
    unsigned plays = ~0u, affects = ~0u; // Engine::setShare
    Stem stemIn, stemOut, networkIn;
    BusStem busOut, busIn; // Engine::setBuses
    static void resound(detail::Convolver* in, const float* left, const float* right, float* outLeft, float* outRight, int count) { // reverb or room; none: silence
        if (in != nullptr) in->process(left, right, outLeft, outRight, count);
        else for (float* const channel : { outLeft, outRight }) std::fill(channel, channel + count, 0.0f);
    }
    float networked[2][CHUNK] = {}; // from networkIn: the network's output for the layer at work
    const Setup* newest() const { return pendingSetup ? pendingSetup.get() : setup.get(); } // before render took it over
    void pass(const Stem& to, int l, int count) { to(static_cast<Layer>(l), buffers[tones.gen[l]][l][0], buffers[tones.gen[l]][l][1], count); }
    std::mutex runsLock; // of the map alone: its entries stay where they are
    NamRuns& runsOf(const std::tuple<int, uint64_t, bool>& key) {
        const std::lock_guard<std::mutex> hold(runsLock);
        return namRuns[key];
    }
    // The amp the session chose for the layer, where its voice is one an amp plays on (threads as namFor)
    Setup::Amp ampOf(int l, const std::string& voiceKey, const Tuning& withTuning) {
        if ((affects >> l & 1u) == 0) return {};
        const auto& sd = detail::soundData();
        const auto chosenAmp = withTuning.find(std::string("amp/") + LAYER_NAMES[l]);
        const auto onVoices = sd.ampVoices.find(LAYER_NAMES[l]);
        if (chosenAmp == withTuning.end() || onVoices == sd.ampVoices.end() || onVoices->second.count(voiceKey) == 0) return {};
        const auto value = [&](const char* name, double fallback) { const auto v = chosenAmp->second.find(name); return v == chosenAmp->second.end() ? fallback : v->second; };
        const double at = value("preset", -1.0);
        const auto voiceTrim = sd.ampInput.find(voiceKey), voiceLevel = sd.ampLevel.find(voiceKey);
        // so loud it reaches the amp, as loud it leaves it (a bass: as before, NamRun::make)
        const double voiceDb = l == bass ? detail::AMP_PROBE_DB : voiceLevel != sd.ampLevel.end() ? voiceLevel->second : detail::AMP_VOICE_DB;
        const double into = sd.trim.at(LAYER_NAMES[l]) * MASTER * std::pow(10.0, (voiceTrim != sd.ampInput.end() ? voiceTrim->second : 0.0) / 20.0); // the voice at the fit's level
        const double offset = std::clamp(value("gain", 0.0), -30.0, 30.0), mix = std::clamp(value("mix", 1.0), 0.0, 1.0);
        const detail::AmpEq eq { std::clamp(value("bass", 0.0), -15.0, 15.0), std::clamp(value("mid", 0.0), -15.0, 15.0), std::clamp(value("tone", 0.0), -15.0, 15.0) };
        if (const auto runs = namFor(l, value("nam", -1.0), value("full", 0.0) > 0.5 && !draft, detail::doubledGuitar(static_cast<Layer>(l), voiceKey, withTuning)); runs[0] != nullptr)
            return { -1, offset, eq, mix, std::pow(10.0, runs[0]->makeupDb(voiceDb, offset, eq.treble) / 20.0), into, { runs[0], runs[1] }, { runs[2], runs[3] } };
        if (at < 0 || at >= static_cast<double>(sd.amps.size())) return {};
        const detail::AmpEntry& e = sd.amps[static_cast<size_t>(at)];
        return { static_cast<int>(at), e.gain + offset, eq, mix, std::pow(10.0, detail::ampMakeupDb(e, voiceDb, offset) / 20.0), into, {}, {} };
    }
    // Whether the layer's amp is a NAM model this engine has not built yet: that takes a while (its levels are measured, too), so buildSetup builds them side by side
    bool buildsNam(int l, const Tuning& withTuning) const {
        const auto amp = withTuning.find(std::string("amp/") + LAYER_NAMES[l]);
        if (amp == withTuning.end() || !(rate > 0)) return false;
        const auto id = amp->second.find("nam"), full = amp->second.find("full");
        return id != amp->second.end() && id->second >= 0 && namModels.count(static_cast<uint64_t>(id->second)) > 0
            && namRuns.count({ l, static_cast<uint64_t>(id->second), full != amp->second.end() && full->second > 0.5 && !draft }) == 0;
    }
    detail::AmpRun amp[2][2][layerCount][2]; // [bank][generation][layer][channel]: a switch while playing fades from one bank to the other
    Setup::Amp ampApplied[2][layerCount] = {};
    float ampLine[2][layerCount][2][AMP_LINE] = {};
    int ampLinePos[2][layerCount] = {};
    bool stereo[2][layerCount] = {};
    int quietFor[2][layerCount] = {}, drain = 0;
    detail::FxChainParams fxApplied[layerCount] = {};
    double modApplied[layerCount][3] = {};
    bool fxAtOnce = true; // the next playing block with a setup is a start: every layer's chains are built anew (createInstruments, { immediate: true }; applyFx)
    double masterGainNow = MASTER, styleGainNow = 1.0, shelfNow = 0.0, shelfSet = 0.0; // the sum's gain (synth.js `master`) and the shelf's gain now, and the one its coefficients are for
    detail::Biquad shelf[2];
    detail::Tape tape;
    detail::Compressor glue, limiter; // Chromium's compressors (limiter: the name of the node in synth.js); each keeps its state across a restart
    double glueOutNow = 1.0, limiterOutNow = 1.0; // the gains behind them
    bool glueWasIn = false, limiterWasIn = false; // in the chain in the last chunk (a compressor that comes back is reset)
    // the sends now (they follow the setup's values) and the room's return filters, and the tone their coefficients are for
    double reverbWetNow = 0.0, roomWetNow = 0.0, roomSendNow = 0.0, roomToneSet = 7000.0;
    float roomSendsNow[layerCount] = {}, reverbSendsNow[layerCount] = {}, echoSendsNow[layerCount] = {};
    detail::Biquad roomHp[2], roomLp[2];
    detail::Echo echo;
    double echoWetNow = 0.0, echoFeedbackNow = 0.0, echoToneSet = 2400.0;
    bool echoAtOnce = true; // the next playing block with a tempo sets the echo's time at once (a start), later ones glide
    double wetAt[CHUNK];    // the wet fade's value of each frame of the chunk
    int wetFadeFrames = 2400, wetFadeLeft = -1; // the wet returns' fade after a stop or a restart: frames left, -1 = none
    bool wetClosed = false;                     // a stop's fade is over: the wet returns stay at 0 until playing resumes
    bool quiet = false;                         // stopped, faded, no tone and the layer chains drained: the chain is skipped
    float buffers[2][layerCount][2][CHUNK];     // [generation][layer][channel]: what each generation's tones and chains make
    float monoOut[CHUNK];                       // one Model D synth's chunk before it is added to its layer's buffer
    float mixed[2][CHUNK], reverbIn[2][CHUNK], reverbOut[2][CHUNK], silence[CHUNK] = {}, leavingOut[2][CHUNK], roomIn[2][CHUNK], roomOut[2][CHUNK], shelved[2][CHUNK];

    Impl() {
        for (int l = 0; l < layerCount; ++l) {
            fader[l] = 1.0f;
            pan[l] = NAN;
            muted[l] = false;
            trim[l] = static_cast<float>(detail::soundData().trim.at(LAYER_NAMES[l]));
            roomLayer[l] = detail::soundData().roomLayers.count(LAYER_NAMES[l]) > 0;
        }
        for (auto& p : peaks) p = 0.0f;
    }

    // Control thread: a new song or setup or both (nullptr: unchanged) for the audio thread, under one lock, so that it takes a song together
    // with the setup whose voices are prepared for it. What the audio thread gave back since the last publish is freed here, not on the
    // audio thread (after the lock), and then every kept set of buffers that nothing else holds.
    void publish(std::shared_ptr<const PlaySong> newSong, std::shared_ptr<const Setup> made, bool anew = false) {
        {
            std::shared_ptr<const PlaySong> oldSongs[2];
            std::shared_ptr<const Setup> oldSetups[2];
            const std::lock_guard<std::mutex> lock(swap);
            oldSongs[0] = std::move(retiredSong);
            oldSetups[0] = std::move(retiredSetup);
            if (newSong) oldSongs[1] = std::exchange(pendingSong, std::move(newSong));
            if (made) oldSetups[1] = std::exchange(pendingSetup, std::move(made));
            pendingAnew = pendingAnew || anew;
            hasPending = true;
        }
        release();
    }
    void release() { std::erase_if(keep, [](const std::shared_ptr<const void>& set) { return set.use_count() == 1; }); }
    // Control thread: `c`'s voice prepared for `forSong` (nullptr: no song yet, an empty one) at the current rate (Voice::prepare; a voice that
    // computes nothing ahead stays as it is; without a rate it waits). `same`: the layer's voice as it was prepared for this song and rate before it was built again,
    // or nullptr.
    std::shared_ptr<const Voice> prepared(const Chosen& c, const PlaySong* forSong, const Voice* same) const {
        if (!c.voice || !(rate > 0)) return c.voice;
        static const PlaySong none; // before any song: a string voice still prepares the audition's note (Engine::playNote)
        std::shared_ptr<const Voice> made = c.voice->prepare(forSong ? *forSong : none, rate, same);
        return made ? made : c.voice;
    }
    // Control thread: the voices a call built and prepared (a copy of `chosen` it changed) become the chosen ones, their sets of buffers
    // kept. Nothing here throws (buildSetup made room in `keep`): a call commits through this after everything that can throw.
    void commit(Voices& voices) {
        for (const Chosen& c : voices)
            if (std::shared_ptr<const void> held = c.voice ? c.voice->held() : nullptr; held && std::find(keep.begin(), keep.end(), held) == keep.end()) keep.push_back(std::move(held));
        chosen = std::move(voices);
    }
    // Control thread, under `control`: the setup of these voices, fine values and timbre. From the first prepare on it carries the
    // convolvers; a new mix.roomSize (exact compare, as applyRoom) gets a new, empty room: its tail is cut, as Chromium's
    // ConvolverHandler::SetBuffer does.
    std::shared_ptr<Setup> buildSetup(const Voices& voices, const Tuning& withTuning, const detail::Timbre& withTimbre) {
        keep.reserve(keep.size() + layerCount); // commit() then cannot throw
        auto made = std::make_shared<Setup>();
        std::array<std::future<Setup::Amp>, layerCount> building;
        bool toBuild[layerCount];
        for (int l = 0; l < layerCount; ++l) toBuild[l] = buildsNam(l, withTuning);
        for (int l = 0; l < layerCount; ++l)
            if (toBuild[l]) building[l] = std::async(std::launch::async, [&, l] { return ampOf(l, voices[l].key, withTuning); });
        for (int l = 0; l < layerCount; ++l) {
            made->voice[l] = voices[l].voice;
            made->serial[l] = voices[l].serial;
            made->pan[l] = static_cast<float>(detail::tunedValue("mix/pan", LAYER_NAMES[l], withTuning));
            made->roomSends[l] = detail::tunedValue("mix/room", LAYER_NAMES[l], withTuning);
            made->amp[l] = building[l].valid() ? building[l].get() : ampOf(l, voices[l].key, withTuning);
        }
        made->doubled = detail::doubledGuitar(chords, voices[chords].key, withTuning);
        if (made->doubled) made->pan[chords] = 0.0f; // the two stand left and right of the middle
        const detail::Timbre& t = withTimbre;
        const detail::MasterParams mix = detail::masterParams(t.master);
        // the style's level (music.json styles[].level, in dB, sent by the session as the fine value mix/style): on the whole sum with its rooms, in front of
        // the compressors, so that a loud style is squeezed less and a quiet one keeps its peaks under the limiter
        const auto style = withTuning.find("mix/style");
        const auto styleValue = [&](const char* name) { return style != withTuning.end() && style->second.count(name) ? std::clamp(style->second.at(name), -12.0, 12.0) : 0.0; };
        made->masterGain = MASTER * mix.level;
        made->styleGain = std::pow(10.0, styleValue("db") / 20);
        made->drumsGain = static_cast<float>(std::pow(10.0, styleValue("drums") / 20));
        made->tape = detail::tapeParams(t.master);
        made->shelfDb = mix.shelfDb;
        made->shelfHz = mix.shelfFreq;
        made->width = mix.width;
        made->reverbWet = mix.reverbWet;
        made->roomSend = detail::drumParams(t.drums).roomSend;
        made->roomWet = mix.roomWet * detail::tunedValue("mix/room", "wet", withTuning);
        made->roomTone = detail::tunedValue("mix/room", "tone", withTuning);
        made->sends[bass] = detail::sendsOf(t.bass.reverb, t.bass.echo);
        made->sends[chords] = detail::sendsOf(t.chords.reverb, t.chords.echo);
        made->sends[pad] = detail::sendsOf(t.pad.reverb, t.pad.echo);
        made->sends[lead] = detail::sendsOf(t.lead.reverb, t.lead.echo);
        made->echoWet = mix.echoWet;
        made->echoFeedback = mix.echoFeedback;
        made->echoTone = mix.echoTone;
        made->fx[bass] = detail::fxChainParams(t.bass.fuzz, t.bass.overdrive, t.bass.distortion, bass);
        made->fx[chords] = detail::fxChainParams(t.chords.fuzz, t.chords.overdrive, t.chords.distortion, chords);
        made->fx[pad] = detail::fxChainParams(t.pad.fuzz, t.pad.overdrive, t.pad.distortion, pad);
        made->fx[lead] = detail::fxChainParams(t.lead.fuzz, t.lead.overdrive, t.lead.distortion, lead);
        // synth.js 231 to 234: a chain whose chosen voice makes the chorus itself (ownChorus: the classic chord synth) gets 0; the web reads
        // `chosen`, also when that voice failed to build
        const auto chorus = [&](Layer l, double knob) {
            const std::string name = detail::LAYER_NAMES[l];
            if (voices[l].key == name + "/modeld/poly") // the synth's own knob, or the song's if that is higher
                if (const auto values = withTuning.find("synth/" + name); values != withTuning.end())
                    if (const auto own = values->second.find("chorus"); own != values->second.end()) knob = std::max(knob, std::clamp(own->second / 10.0, 0.0, 1.0));
            return detail::ownsChorus(LAYER_NAMES[l], voices[l].key) ? 0.0 : knob;
        };
        made->vibrato[bass] = t.bass.vibrato; made->chorus[bass] = chorus(bass, t.bass.chorus);
        made->vibrato[chords] = t.chords.vibrato; made->chorus[chords] = chorus(chords, t.chords.chorus);
        made->vibrato[pad] = t.pad.vibrato; made->chorus[pad] = chorus(pad, t.pad.chorus);
        made->vibrato[lead] = t.lead.vibrato; made->chorus[lead] = chorus(lead, t.lead.chorus);
        // applyBus (synth.js 77 to 86); the compressor's own make-up (autoMakeupDb, knee 0) is taken back by the gain behind it
        const auto v = [&](const char* name) { return detail::tunedValue("mix/bus", name, withTuning); };
        const auto autoMakeupDb = [](double threshold, double ratio) { return -0.6 * threshold * (1 - 1 / ratio); };
        const bool on = v("on") >= 0.5;
        const double glueDb = on ? v("glueDb") : 0, glueRatio = on ? v("glueRatio") : 1, ceiling = on ? v("ceilingDb") : -10;
        made->bus = { on, { static_cast<float>(glueDb), 0, static_cast<float>(glueRatio), static_cast<float>(v("glueAttack")), static_cast<float>(v("glueRelease")) },
                      { static_cast<float>(ceiling), 0, 20, 0.001f, 0.1f }, on ? std::pow(10.0, (v("gainDb") - autoMakeupDb(glueDb, glueRatio)) / 20) : 1.0,
                      on ? std::pow(10.0, -autoMakeupDb(ceiling, 20) / 20) : 1.0 };
        if (rate > 0) {
            const auto own = withTuning.find("mix/hall"); // the style's (music.json styles[].fine), else the usual one
            const auto hallValue = [&](const char* name, double usual, double least, double most) {
                return own != withTuning.end() && own->second.count(name) ? std::clamp(own->second.at(name), least, most) : usual;
            };
            const std::array<double, 3> wanted { hallValue("seconds", 2, 0.5, 6), hallValue("decay", 3, 0.5, 6), hallValue("tone", 0, 0, 20000) };
            if (!reverb || hall != wanted) {
                auto kept = std::find_if(halls.begin(), halls.end(), [&](const auto& h) { return h.first == wanted && h.second.use_count() == 1; }); // no setup has it, nor `leaving`
                if (kept == halls.end()) kept = halls.emplace(kept, wanted, std::make_shared<detail::Convolver>(detail::hallNoise(wanted[0], wanted[1], wanted[2], rate)));
                else {
                    std::atomic_thread_fence(std::memory_order_acquire); // after what the audio thread wrote before it let go
                    kept->second->reset();
                }
                reverb = kept->second;
                hall = wanted;
            }
            if (!room || roomSize != mix.roomSize) {
                room = std::make_shared<detail::Convolver>(detail::normalizedNoise("room", mix.roomSize, 6.9 / mix.roomSize, rate));
                roomSize = mix.roomSize;
            }
            made->reverb = reverb;
            made->room = room;
        }
        return made;
    }
    static std::string keyIn(const json& given, int l);
    unsigned chooseVoices(const json& given, Voices& voices, uint64_t& serial, const PlaySong* forSong, const Tuning& withTuning, const detail::Timbre& withTimbre); // setVoices' build
    void take(const std::string& trackJson, Tuning withTuning, const detail::Timbre& withTimbre, bool newValues, bool anew); // (below)
    // Control thread: `voices` (a copy of the chosen ones) built again from these fine values and timbre at the current rate, with the same
    // serial (the layer's state goes on, as in the web), and prepared for the current song; `sameRate`: the rate is the one they were
    // prepared for, so what does not depend on the change is taken over.
    void rebuildVoices(Voices& voices, const Tuning& withTuning, const detail::Timbre& withTimbre, bool sameRate) {
        for (int l = 0; l < layerCount; ++l) {
            Chosen& c = voices[l];
            if (!c.voice) continue;
            const std::shared_ptr<const Voice> before = c.voice;
            c.voice = makeVoice(static_cast<Layer>(l), c.key, before->pack, withTuning, withTimbre, rate);
            c.voice = prepared(c, current.get(), sameRate ? before.get() : nullptr);
        }
    }
    // Audio thread: where the layer goes, the mixer's pan or else the place mix/pan gives it, times the timbre's width (synth.js 173).
    float panTarget(int l) const {
        const float p = pan[l];
        const double place = std::isnan(p) ? (setup ? setup->pan[l] : 0.0f) : p;
        return static_cast<float>(std::clamp((setup ? setup->width : 1.0) * place, -1.0, 1.0));
    }
    // Audio thread: how far the channel's guitar of a doubled one stands from the middle: all the way, nearer from the timbre's width 1 down,
    // both in the middle at 0. The pan moves the pair: on its side the two close up, or the balance below would only take one of them away.
    float spreadTarget(int c) const {
        if (!setup || !setup->doubled) return 1.0f;
        const float width = static_cast<float>(std::clamp(setup->width, 0.0, 1.0)), aside = (c == 0 ? -1.0f : 1.0f) * panTarget(chords);
        return aside > 0 ? width * (1 - aside) / (1 + aside) : width;
    }
    float gainTarget(int l) const { return muted[l] ? 0.0f : fader[l] * fader[l] * (l == drums && setup ? setup->drumsGain : 1.0f); }
    void settlePlaces() { for (int l = 0; l < layerCount; ++l) panNow[l] = panTarget(l); for (int c = 0; c < 2; ++c) spreadNow[c] = spreadTarget(c); }
    // Audio thread: the compressors' parameters from the setup (they jump: the web ramps them 20 ms, design open point 9); their state stays.
    void setCompressors() {
        const Setup::Bus defaults {};
        const Setup::Bus& b = setup ? setup->bus : defaults;
        glue.set(b.glue[0], b.glue[1], b.glue[2], b.glue[3], b.glue[4]);
        limiter.set(b.limiter[0], b.limiter[1], b.limiter[2], b.limiter[3], b.limiter[4]);
    }
    // Audio thread: the sum's gain, shelf and sends at the values the setup says, at once, with the filters' state empty.
    void settleSum() {
        masterGainNow = setup ? setup->masterGain : MASTER;
        styleGainNow = setup ? setup->styleGain : 1.0;
        shelfNow = shelfSet = setup ? setup->shelfDb : 0.0;
        for (detail::Biquad& f : shelf) f = detail::highshelf(setup ? setup->shelfHz : 800.0, shelfNow, tones.sr);
        if (setup) {
            reverbWetNow = setup->reverbWet;
            roomWetNow = setup->roomWet;
            roomSendNow = setup->roomSend;
            for (int l = 0; l < layerCount; ++l) {
                roomSendsNow[l] = static_cast<float>(setup->roomSends[l]);
                reverbSendsNow[l] = static_cast<float>(setup->sends[l].reverb);
                echoSendsNow[l] = static_cast<float>(setup->sends[l].echo);
            }
            roomToneSet = setup->roomTone;
            echoWetNow = setup->echoWet;
            echoFeedbackNow = setup->echoFeedback;
            echo.setTone(echoToneSet = setup->echoTone);
            glueOutNow = setup->bus.glueOut;
            limiterOutNow = setup->bus.limiterOut;
        }
        setCompressors();
        for (int c = 0; c < 2; ++c) {
            roomHp[c] = detail::highpass(120, 1, tones.sr);
            roomLp[c] = detail::lowpass(roomToneSet, 1, tones.sr);
        }
    }
    // Audio thread: the sends empty (convolvers, room filters, echo), as in the web's new graph at every play().
    void clearSends() {
        if (!busIn) { // else another thread may play them already (resound)
            if (setup && setup->reverb) setup->reverb->reset();
            if (setup && setup->room) setup->room->reset();
        }
        leaving = nullptr;
        echo.reset();
        for (detail::Biquad* f : { &roomHp[0], &roomHp[1], &roomLp[0], &roomLp[1] }) clear(*f);
    }

    // Audio thread: the chains' values from the setup. At a start every fx layer gets fresh chains built from them at once (the web's new
    // graph at every play()): in its current generation when none of the layer's tones is active there, else in the other one, so that the
    // old song's tones (choked by a stop shortly before, or by this play itself; at a start only they are active) ring out on the chains
    // they began under, as on the web's old graph, while the new song meets fresh ones (phase 5 ruling 5; it replaces ruling P of Phase 4).
    // A third start while both generations still ring resets the one it takes under the tones of two starts before, as every start under
    // ringing tones did before Phase 4 (it needs three starts within the old tones' ring-out of about 0.3 s). Later only the current
    // generation of a layer whose values changed gets them (the web sets them again on every change, with the same result once its ramps
    // are over); the other keeps the values it had when it was left. The modulation chain also follows the tempo (setTempo -> applyFx in
    // synth.js): a change of more than 1e-9 bpm gets a ramp of its rate. The chains run in two channels from a start whose voice feeds two
    // (Voice::stereo) or from a later block whose setup has such a voice (a setup that arrived while playing), until they are reset.
    void applyFx(bool atStart, double tempo, unsigned layers = ~0u) { // layers: only these layers' chains
        for (const Layer l : FX_LAYERS) {
            if ((layers >> l & 1u) == 0) continue;
            const double v = setup->vibrato[l], c = setup->chorus[l];
            const bool twoChannels = setup->voice[l] && setup->voice[l]->stereo();
            int g = tones.gen[l];
            if (atStart) { // an organ chain counts as long as it is busy (its tones or its tail)
                const auto sounds = [l, g](const auto& t) { return t.active && t.layer == l && t.gen == g; };
                const auto rings = [l, g](const detail::OrganChain& chain) { return chain.busy() && chain.layer == l && chain.gen == g; };
                const auto synthRings = [l, g](const detail::MonoSlot& s) { return s.live && s.synth.busy() && s.layer == l && s.gen == g; }; // a Model D that still sounds
                if (std::any_of(tones.all.begin(), tones.all.end(), sounds) || std::any_of(tones.synth.begin(), tones.synth.end(), sounds)
                    || std::any_of(tones.chains.begin(), tones.chains.end(), rings) || std::any_of(tones.monos.begin(), tones.monos.end(), synthRings))
                    tones.gen[l] = static_cast<uint8_t>(g = 1 - g);
                guitar[g][l].reset();
                guitar[g][l].set(setup->fx[l], true);
                setAmp(g, l, true);
                mod[g][l].reset();
                mod[g][l].set(detail::modParams(v, c, tempo), true);
                stereo[g][l] = twoChannels;
                quietFor[g][l] = drain; // empty
            } else {
                if (!(setup->fx[l] == fxApplied[l])) guitar[g][l].set(setup->fx[l], false);
                if (!(setup->amp[l] == ampApplied[g][l])) setAmp(g, l, false);
                if (v != modApplied[l][0] || c != modApplied[l][1] || std::fabs(tempo - modApplied[l][2]) > 1e-9) mod[g][l].set(detail::modParams(v, c, tempo), false);
                stereo[g][l] = stereo[g][l] || twoChannels;
            }
            fxApplied[l] = setup->fx[l];
            modApplied[l][0] = v; modApplied[l][1] = c; modApplied[l][2] = tempo;
        }
    }
    // Audio thread: the amp of generation g of layer l takes the setup's values; fresh (a start): its state and the dry line emptied too.
    // A preset switched mid-song keeps the filters' and the shaper's state (no click), the new coefficients act from the next frame.
    void setAmp(int g, int l, bool fresh) {
        const Setup::Amp& a = setup->amp[l];
        const detail::AmpPreset* preset = a.preset >= 0 && a.preset < static_cast<int>(ampPresets.size()) ? &ampPresets[static_cast<size_t>(a.preset)] : nullptr;
        const Setup::Amp wanted = preset != nullptr || a.nam[g] != nullptr ? a : Setup::Amp {};
        Setup::Amp& now = ampApplied[g][l];
        AmpFade& fade = ampFade[g][l];
        // another preset or model, or on or off, while the layer plays: fade (a knob turned is no switch; the state goes on)
        const auto differ = [g](const Setup::Amp& x, const Setup::Amp& y) { return x.preset != y.preset || x.nam[g] != y.nam[g]; };
        if (!fresh && differ(wanted, now)) {
            const bool warming = fade.left > 0 && fade.warm > 0; // a switch during the warm-up: the one still heard stays the old one
            if (!warming) { fade.from = now; fade.bank = ampBank[g][l]; }
            if (warming && !differ(wanted, fade.from)) { // back to the one still heard: it plays on (a model has one state, it cannot run twice)
                ampBank[g][l] = fade.bank;
                fade.left = fade.warm = 0;
            } else {
                fade.frames = fade.left = std::max(1, static_cast<int>(std::ceil(0.03 * tones.sr)));
                fade.warm = wanted.nam[g] != nullptr ? namTail : 0;
                ampBank[g][l] = 1 - fade.bank;
                for (auto& run : amp[ampBank[g][l]][g][l]) run.reset();
            }
        }
        for (auto& run : amp[ampBank[g][l]][g][l]) {
            if (fresh) run.reset();
            run.set(preset, a.gain, a.eq, tones.sr);
        }
        if (fresh) {
            for (auto& line : ampLine[g][l]) std::fill(std::begin(line), std::end(line), 0.0f);
            ampLinePos[g][l] = 0;
            fade.left = fade.warm = 0;
        }
        for (detail::NamRun* run : { wanted.nam[g], wanted.twin[g] }) if (run != nullptr) run->set(wanted.gain, wanted.eq);
        now = wanted;
    }
    // Audio thread: no generation of a layer chain that is built still has its last tones in its pipelines (the chunk loop says how that is decided).
    bool drained() const {
        for (const Layer l : FX_LAYERS)
            for (int g = 0; g < 2; ++g)
                if ((guitar[g][l].built() || mod[g][l].built() || ampApplied[g][l].on() || ampFade[g][l].left > 0) && quietFor[g][l] < drainOf(g, l)) return false;
        return true;
    }

    // Audio thread: layers whose voice changed (all: when playing starts) begin with the state of a voice just built. The organ chain the
    // old state held rings out as an orphan (the web's old chain, on the old `out` or in the old voice's closure).
    // A layer's held audition slot (Model D) rings out and is freed.
    void giveUpAudition(int l) {
        VoiceState& a = auditions[l];
        if (a.mono >= 0 && tones.monos[static_cast<size_t>(a.mono)].serial == a.monoSerial) tones.monos[static_cast<size_t>(a.mono)].orphan = true;
        a = VoiceState {};
    }
    // Audio thread: held notes end (their release begins; a synth tone falls over its voice's release), hits ring out, what has not begun never will
    void letGo(unsigned layers = ~0u) {
        for (Tone& t : tones.all) {
            if (!t.active || (layers >> t.layer & 1u) == 0) continue;
            if (t.delay > 0) t.active = false;
            else if (t.layer != drums && t.layer != percussion) t.toNoteEnd = 0;
        }
        for (SynthTone& t : tones.synth) {
            if (!t.active || (layers >> t.layer & 1u) == 0) continue;
            if (t.delay > 0) t.active = false;
            else if (t.layer != drums && t.layer != percussion) t.release(tones.sr);
        }
        for (detail::MonoSlot& s : tones.monos) if (s.live && (layers >> s.layer & 1u)) { s.synth.cancelPending(); s.synth.release(); }
    }
    // Audio thread: a song that came with its sound (setSong) while another one plays. What sounded rings out on its own chains (applyFx, atStart) while the
    // new song plays through its own from this block on, and its long notes that lie across the place begin here: no layer waits for its next note.
    // `layers`: those that begin anew, the others play on.
    void joinSong(double place, double secondsPerBeat, double tempo, unsigned layers) {
        restart(true, layers); // the voices' states of a play's start
        for (const Layer l : FX_LAYERS) { // two switches in quick succession: the generation to take still rings with the song before the last
            if ((layers >> l & 1u) == 0) continue;
            const int g = 1 - tones.gen[l];
            for (Tone& t : tones.all) if (t.active && t.layer == l && t.gen == g) t.choke(0, 0.004, tones.sr);
            for (SynthTone& t : tones.synth) if (t.active && t.layer == l && t.gen == g) t.choke(0, 0.004, tones.sr);
            for (detail::MonoSlot& s : tones.monos) if (s.live && s.layer == l && s.gen == g) s.synth.choke();
        }
        applyFx(true, tempo, layers);
        applyFx(false, tempo, ~layers);
        constexpr double LONG = 0.5; // beats left: a shorter rest of a note is over before it is heard as one
        for (size_t i = 0; i < next; ++i) {
            const PlayEvent& e = song->events[i];
            const double left = e.beat + e.durBeats - place;
            const Voice* voice = setup ? setup->voice[e.layer].get() : nullptr;
            if (e.hit || left < LONG || voice == nullptr || (layers >> e.layer & 1u) == 0) continue;
            PlayEvent rest = e;
            rest.dur = e.dur * left / (e.durBeats - e.leadBeats);
            rest.durBeats = left;
            rest.leadBeats = 0.0;
            tones.late = 0.0;
            voice->play(rest, 0, secondsPerBeat, states[e.layer], tones);
        }
    }
    void restart(bool all, unsigned layers = ~0u) {
        for (int l = 0; l < layerCount; ++l) {
            if ((layers >> l & 1u) == 0) continue;
            if (all) giveUpAudition(l); // a start: the standing notes' slots ring out
            const uint64_t serial = setup ? setup->serial[l] : 0;
            if (!all && states[l].serial == serial) continue;
            const Voice* voice = setup ? setup->voice[l].get() : nullptr;
            if (states[l].chain >= 0) tones.chains[static_cast<size_t>(states[l].chain)].orphan = true;
            if (states[l].mono >= 0 && tones.monos[static_cast<size_t>(states[l].mono)].serial == states[l].monoSerial) tones.monos[static_cast<size_t>(states[l].mono)].orphan = true;
            states[l] = VoiceState {};
            states[l].rng = voice ? voice->startRng : Rng(1);
            states[l].serial = serial;
        }
    }
};

Engine::Engine() : impl_(std::make_unique<Impl>()) {}
Engine::~Engine() = default;

void Engine::setDraft(bool on) {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    impl_->draft = on;
}

void Engine::setShare(unsigned tones, unsigned effects, Stem in, Stem out) {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    impl_->plays = tones;
    impl_->affects = effects;
    impl_->stemIn = std::move(in);
    impl_->stemOut = std::move(out);
}

void Engine::setNetwork(Stem in) {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    impl_->networkIn = std::move(in);
}

int Engine::networkMemory(Layer layer) const {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    const auto* setup = impl_->newest();
    return setup != nullptr && setup->amp[layer].nam[0] != nullptr ? setup->amp[layer].nam[0]->memory() : 0;
}

void Engine::network(Layer layer, const float* left, const float* right, float* outLeft, float* outRight, int frames) {
    const auto& setup = *impl_->newest();
    const auto& amp = setup.amp[layer];
    for (detail::NamRun* run : { amp.nam[0], amp.twin[0] }) if (run != nullptr) run->set(amp.gain, amp.eq);
    float mid[CHUNK];
    for (int done = 0; done < frames; done += CHUNK) {
        const int count = std::min(CHUNK, frames - done);
        Impl::middle(left + done, right + done, amp.twin[0] == nullptr && setup.voice[layer]->stereo() ? 2 : 1, amp.in, mid, count);
        amp.nam[0]->network(mid, outLeft + done, count);
        if (amp.twin[0] == nullptr) { std::copy(outLeft + done, outLeft + done + count, outRight + done); continue; }
        Impl::middle(right + done, right + done, 1, amp.in, mid, count);
        amp.twin[0]->network(mid, outRight + done, count);
    }
}

void Engine::setBuses(BusStem out, BusStem in) {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    impl_->busOut = std::move(out);
    impl_->busIn = std::move(in);
}

void Engine::resound(Bus bus, const float* left, const float* right, float* outLeft, float* outRight, int frames) {
    // the control side's: render moves its setups about meanwhile
    Impl::resound((bus == Bus::reverb ? impl_->reverb : impl_->room).get(), left, right, outLeft, outRight, frames);
}

void Engine::setPackSource(PackSource source) {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    impl_->source = std::move(source);
}

namespace {
// The track's events as the engine plays them; `built`: the song as the generator's reader gives it
std::shared_ptr<PlaySong> playSong(const Song& built) {
    using Layer = Engine::Layer;
    constexpr int layerCount = Engine::layerCount;
    static const std::map<std::string, Art> ARTS {
        { "staccato", Art::staccato }, { "dead", Art::dead }, { "chuck", Art::chuck }, { "choke", Art::choke }, { "palmMute", Art::palmMute }, { "hammer", Art::hammer },
        { "pull", Art::hammer }, { "slideIn", Art::slideIn }, { "scoop", Art::scoop }, { "slideOff", Art::slideOff }, { "fall", Art::fall }, { "bend", Art::bend },
        { "vibrato", Art::vibrato }, { "swell", Art::swell }, { "step", Art::step } };
    auto song = std::make_shared<PlaySong>();
    for (const int beats : built.barBeats) song->lengthBeats += beats;
    const double beatsPerSecond = built.bpm / 60;
    for (const Event& e : built.events) {
        if (e.type != Event::Type::note && e.type != Event::Type::hit) continue;
        PlayEvent p;
        const auto layer = std::find(std::begin(LAYER_NAMES), std::end(LAYER_NAMES), e.layer);
        if (layer == std::end(LAYER_NAMES)) continue;
        p.layer = static_cast<Layer>(layer - std::begin(LAYER_NAMES));
        p.hit = e.type == Event::Type::hit;
        if (p.hit) {
            const auto name = std::find(std::begin(HIT_NAMES), std::end(HIT_NAMES), e.name);
            if (name == std::end(HIT_NAMES)) continue;
            p.name = static_cast<int>(name - std::begin(HIT_NAMES));
        }
        p.beat = e.t * beatsPerSecond;
        p.durBeats = e.dur * beatsPerSecond;
        p.midi = e.midi;
        p.vel = e.vel;
        const auto art = ARTS.find(e.art);
        if (art != ARTS.end()) p.art = art->second;
        const auto artName = std::find(std::begin(ART_NAMES), std::end(ART_NAMES), e.art);
        if (artName != std::end(ART_NAMES)) p.artName = *artName;
        if (e.artSemi) p.artSemi = *e.artSemi;
        if (e.artTime) p.artTime = *e.artTime;
        if (e.artRate) p.artRate = *e.artRate;
        if (e.strum) { p.strumIndex = e.strum->first; p.strumCount = e.strum->second; }
        if (e.strumUp) p.strumUp = *e.strumUp;
        p.ring = e.ring;
        p.t = e.t;
        p.dur = e.dur;
        if (e.beat) p.beatInBar = *e.beat;
        if (e.leslie) p.leslie = *e.leslie;
        if (e.swell) p.swell = *e.swell;
        if (p.art == Art::slideIn || p.art == Art::scoop) { // sampler.js: the glide starts early so that the note arrives on time (offline: room = t)
            const double lead = e.t > 0.02 ? std::min(std::isfinite(p.artTime) ? p.artTime : 0.08, e.t) : 0.0;
            p.leadBeats = lead * beatsPerSecond;
            p.beat -= p.leadBeats;
            p.durBeats += p.leadBeats;
            song->maxLeadBeats = std::max(song->maxLeadBeats, p.leadBeats);
        }
        song->events.push_back(p);
    }
    std::stable_sort(song->events.begin(), song->events.end(), [](const PlayEvent& x, const PlayEvent& y) { return x.beat < y.beat; });
    return song;
}
} // namespace

void Engine::setTrack(const std::string& trackJson) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    m.take(trackJson, m.tuning, m.timbre, false, false);
}

void Engine::setSong(const std::string& trackJson, const std::string& timbreJson, const std::string& tuningJson, const std::vector<std::pair<uint64_t, std::string>>& models, bool anew) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    std::map<uint64_t, std::shared_ptr<const detail::NamModel>> given;
    for (const auto& [id, text] : models)
        if (auto model = detail::namModel(id, text)) given[id] = std::move(model); // one the engine cannot play builds no run: the preset plays (namFor)
    std::swap(m.namModels, given);
    try {
        m.take(trackJson, detail::parseTuning(tuningJson), detail::completeTimbre(timbreJson), true, anew);
    } catch (...) {
        std::swap(m.namModels, given);
        throw;
    }
}

// Control thread, under `control`: the song with these fine values and this timbre, for the audio thread in one piece. newValues: they are not the
// ones the voices have; anew: the band begins anew (setSong), else what sounds goes on
void Engine::Impl::take(const std::string& trackJson, Tuning withTuning, const detail::Timbre& withTimbre, bool newValues, bool anew) {
    Impl& m = *this;
    const std::shared_ptr<const Song> held = songOf(trackJson);
    const Song& built = *held;
    std::shared_ptr<const PlaySong> song = playSong(built);
    // the track's voices (prepared for the new song as they are chosen), every other voice prepared for it, the setup; then the control
    // side takes them (nothing of it changes before: a throw, a prepare out of memory, leaves it as it was), and song and setup reach the
    // audio thread in one swap
    const json track = json::parse(trackJson); // songOf has read it already
    Impl::Voices voices = m.chosen;
    uint64_t serial = m.serials;
    const json wanted = track.is_object() && track.contains("voices") ? track.at("voices") : json();
    // an amp the engine has not built yet takes as long as a pack: both at once. ampOf keeps what it builds, buildSetup finds it
    std::array<std::string, layerCount> toBuild; // the voice's key per layer with such an amp
    for (int l = 0; l < layerCount; ++l)
        if (m.buildsNam(l, withTuning)) { toBuild[l] = keyIn(wanted, l); if (toBuild[l].empty()) toBuild[l] = m.chosen[l].key; }
    std::vector<std::future<void>> amps;
    for (int l = 0; l < layerCount; ++l)
        if (!toBuild[l].empty()) amps.push_back(std::async(std::launch::async, [&, l] { m.ampOf(l, toBuild[l], withTuning); }));
    const unsigned changed = m.chooseVoices(wanted, voices, serial, song.get(), withTuning, withTimbre);
    for (int l = 0; l < layerCount; ++l) {
        if (changed >> l & 1u) continue;
        if (newValues && voices[l].voice) voices[l].voice = makeVoice(static_cast<Layer>(l), voices[l].key, voices[l].voice->pack, withTuning, withTimbre, rate);
        voices[l].voice = m.prepared(voices[l], song.get(), nullptr);
    }
    for (auto& amp : amps) amp.get();
    std::shared_ptr<const Setup> made = m.buildSetup(voices, withTuning, withTimbre);
    m.commit(voices);
    m.serials = serial;
    m.tuning = std::move(withTuning);
    m.timbre = withTimbre;
    m.current = song;
    m.lengthBeats = song->lengthBeats;
    m.bpm = built.bpm;
    if (!built.barBeats.empty()) m.beatsPerBar = built.barBeats[0];
    m.publish(std::move(song), std::move(made), anew);
}

void Engine::setVoices(const std::string& voicesJson) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    Impl::Voices voices = m.chosen;
    uint64_t serial = m.serials;
    if (!m.chooseVoices(json::parse(voicesJson, nullptr, false), voices, serial, m.current.get(), m.tuning, m.timbre)) return;
    std::shared_ptr<const Setup> made = m.buildSetup(voices, m.tuning, m.timbre);
    m.commit(voices);
    m.serials = serial;
    m.publish(nullptr, std::move(made));
}

// The key ("chords/organ/jazz") of the voice `given` names for a layer, empty when it names none. A removed voice plays its successor, as completeVoices
// gives it to the web's player (synth.js 107, 274: chords sample/organ is organ/jazz)
std::string Engine::Impl::keyIn(const json& given, int l) {
    const auto named = given.find(LAYER_NAMES[l]);
    if (named == given.end() || !named->is_object()) return {};
    const auto text = [&](const char* field) {
        const auto f = named->find(field);
        return f != named->end() && f->is_string() ? f->get<std::string>() : std::string();
    };
    std::pair<std::string, std::string> voice { text("id"), text("variant") };
    if (const auto* to = detail::movedTo(LAYER_NAMES[l], voice.first, voice.second)) voice = *to;
    return std::string(LAYER_NAMES[l]) + "/" + voice.first + "/" + voice.second;
}

// Control thread, under `control`: the voices `given` names that differ from those in `voices` (or failed), built into `voices` with
// serials counted on from `serial`, and prepared for `forSong`; one bit per layer whose voice changed. The pack cache is the only state of
// the engine it changes.
unsigned Engine::Impl::chooseVoices(const json& given, Voices& voices, uint64_t& serial, const PlaySong* forSong, const Tuning& withTuning, const detail::Timbre& withTimbre) {
    Impl& m = *this;
    if (!given.is_object()) return 0u;
    unsigned changed = 0u;
    for (int l = 0; l < layerCount; ++l) {
        const std::string key = keyIn(given, l);
        if (key.empty()) continue; // a layer not named keeps its voice, an unknown voice is silent
        Impl::Chosen& c = voices[l];
        if (key == c.key && c.status.rfind("error: ", 0) != 0) continue; // unchanged: its state goes on
        changed |= 1u << l;
        c.key = key;
        c.serial = ++serial;
        c.voice = nullptr;
        c.status = "silent";
        const auto id = detail::soundData().packs.find(key);
        if (id == detail::soundData().packs.end()) { // not a sample voice: a synth voice, when the core has it
            c.voice = makeVoice(static_cast<Layer>(l), key, nullptr, withTuning, withTimbre, m.rate);
            if (c.voice) c.status = "ready";
            c.voice = m.prepared(c, forSong, nullptr);
            continue;
        }
        try {
            std::shared_ptr<const Pack> pack;
            if (const auto held = m.packs.find(id->second); held != m.packs.end()) pack = held->second;
            else {
                pack = m.source(id->second);
                if (pack == nullptr) throw std::runtime_error("no pack");
                m.packs[id->second] = pack;
            }
            c.voice = makeVoice(static_cast<Layer>(l), key, std::move(pack), withTuning, withTimbre, m.rate);
            if (c.voice) c.status = "ready";
        } catch (const std::exception& error) {
            c.status = "error: " + id->second + ": " + error.what();
        }
    }
    return changed;
}

void Engine::setTuning(const std::string& tuningJson) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    Tuning tuning = detail::parseTuning(tuningJson);
    Impl::Voices voices = m.chosen;
    m.rebuildVoices(voices, tuning, m.timbre, true);
    std::shared_ptr<const Setup> made = m.buildSetup(voices, tuning, m.timbre);
    m.commit(voices); // the control side changes from here on, after everything that can throw
    m.tuning = std::move(tuning);
    m.publish(nullptr, std::move(made));
}

void Engine::setSound(const std::string& timbreJson) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    const detail::Timbre timbre = detail::completeTimbre(timbreJson);
    Impl::Voices voices = m.chosen;
    m.rebuildVoices(voices, m.tuning, timbre, true);
    std::shared_ptr<const Setup> made = m.buildSetup(voices, m.tuning, timbre);
    m.commit(voices); // the control side changes from here on, after everything that can throw
    m.timbre = timbre;
    m.publish(nullptr, std::move(made));
}

bool Engine::setNamModel(uint64_t id, const std::string& json) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    if (m.namModels.count(id) > 0) return true; // the id is the text's hash: the same model
    std::string architecture;
    if (!detail::namPlayable(json, architecture)) return false; // builds it once, without measuring it (namFor does, at the first use)
    m.namModels[id] = detail::namModel(id, json);
    if (m.rate > 0) m.publish(nullptr, m.buildSetup(m.chosen, m.tuning, m.timbre)); // a layer waiting for it plays it now
    return true;
}

void Engine::keepNamModels(const std::vector<uint64_t>& ids) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    // no new setup here: the next one (setTuning, setSound, setTrack) leaves the model out, so a switch to another model, which the shell gives with
    // its tuning first, goes from one model to the other without the preset between them
    for (auto it = m.namModels.begin(); it != m.namModels.end();) {
        if (std::find(ids.begin(), ids.end(), it->first) != ids.end()) { ++it; continue; }
        it = m.namModels.erase(it); // its runs stay in namRuns until prepare (the setup in force still points at them)
    }
}

uint64_t Engine::namModelId(const std::string& text) { return detail::namModelId(text); }

std::string Engine::namArchitecture(const std::string& text) {
    std::string architecture;
    return detail::namPlayable(text, architecture) ? architecture : std::string();
}

std::string Engine::namSound(const std::string& text, std::array<double, 3>& sound) {
    const detail::NamSound s = detail::namSound(text);
    sound = { s.clean, s.highs, s.drivenHighs };
    return s.architecture;
}

std::vector<uint64_t> Engine::namModelsOf(const std::string& tuningJson) {
    std::vector<uint64_t> ids;
    const nlohmann::json tuning = nlohmann::json::parse(tuningJson, nullptr, false);
    if (!tuning.is_object()) return ids;
    for (const auto& [key, amp] : tuning.items()) {
        if (key.rfind("amp/", 0) != 0 || !amp.is_object() || !amp.contains("nam") || !amp.at("nam").is_number() || amp.at("nam").get<double>() < 0) continue;
        const uint64_t id = amp.at("nam").is_number_unsigned() ? amp.at("nam").get<uint64_t>() : static_cast<uint64_t>(amp.at("nam").get<double>());
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    }
    return ids;
}

std::string Engine::voiceStatus() const {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    nlohmann::ordered_json status = nlohmann::ordered_json::object();
    for (int l = 0; l < layerCount; ++l) status[LAYER_NAMES[l]] = impl_->chosen[l].status;
    return status.dump(-1, ' ', false, nlohmann::ordered_json::error_handler_t::replace); // a reason need not be UTF-8 (paths)
}

double Engine::lengthBeats() const { return impl_->lengthBeats; }
double Engine::bpm() const { return impl_->bpm; }
int Engine::beatsPerBar() const { return impl_->beatsPerBar; }
void Engine::setLevel(Layer layer, float fader) { impl_->fader[layer] = std::clamp(fader, 0.0f, 1.0f); }
void Engine::setMuted(Layer layer, bool muted) { impl_->muted[layer] = muted; }
void Engine::setPan(Layer layer, float pan) { impl_->pan[layer] = std::isnan(pan) ? pan : std::clamp(pan, -1.0f, 1.0f); }
void Engine::setMaster(float fader) { impl_->master = std::clamp(fader, 0.0f, 1.0f); }
void Engine::setLimiter(bool on) { impl_->limiterOn = on; }
void Engine::playNote(Layer layer) { if (layer != drums && layer != percussion && layer >= 0 && layer < layerCount) impl_->note = layer; }
float Engine::takePeak(int channel) { return impl_->peaks[channel].exchange(0.0f); }
int Engine::activeSynthTones() const {
    const auto& synth = impl_->tones.synth;
    return static_cast<int>(std::count_if(synth.begin(), synth.end(), [](const detail::SynthTone& t) { return t.active; }));
}
int Engine::busyOrganChains() const {
    const auto& chains = impl_->tones.chains;
    return static_cast<int>(std::count_if(chains.begin(), chains.end(), [](const detail::OrganChain& c) { return c.busy(); }));
}
std::string Engine::takeAmpInput() {
    nlohmann::ordered_json out = nlohmann::ordered_json::object();
    for (int l = 0; l < layerCount; ++l) {
        const double n = impl_->ampInCount[l].exchange(0.0), sum = impl_->ampInSum[l].exchange(0.0), peak = impl_->ampInPeak[l].exchange(0.0);
        if (n > 0) out[LAYER_NAMES[l]] = { { "peak", peak }, { "rms", std::sqrt(sum / n) } };
    }
    return out.dump();
}

int Engine::keptBuffers() const {
    const std::lock_guard<std::recursive_mutex> hold(impl_->control);
    return static_cast<int>(impl_->keep.size());
}

void Engine::prepare(double sampleRate) {
    Impl& m = *impl_;
    const std::lock_guard<std::recursive_mutex> hold(m.control);
    const bool newRate = sampleRate != m.rate;
    if (newRate) { m.reverb = nullptr; m.room = nullptr; m.halls.clear(); } // responses for the new rate
    m.rate = sampleRate;
    Impl::Voices voices = m.chosen;
    if (newRate) m.namRuns.clear(); // nothing renders now; the setups that point at them are replaced below
    m.namTail = static_cast<int>(std::ceil(0.15 * sampleRate));
    if (newRate) m.rebuildVoices(voices, m.tuning, m.timbre, false); // the organ's waves and the string voices' buffers are built for the rate
    std::shared_ptr<const Setup> made = m.buildSetup(voices, m.tuning, m.timbre), old[3]; // what this replaces is freed here, at the end, never on the audio thread
    m.commit(voices);
    std::shared_ptr<const PlaySong> oldSongs[2];
    {
        const std::lock_guard<std::mutex> lock(m.swap);
        old[0] = std::move(m.pendingSetup);
        old[1] = std::move(m.retiredSetup);
        oldSongs[0] = std::move(m.retiredSong);
        if (m.pendingSong) { // with the setup prepared for it (the song last set): the two arrive together
            oldSongs[1] = std::exchange(m.song, std::move(m.pendingSong));
            m.reseek = true;
        }
        m.pendingAnew = false;
        m.hasPending = false;
    }
    old[2] = std::exchange(m.setup, std::move(made)); // the audio side's: prepare never runs during render
    m.tones.sr = sampleRate;
    m.tones.basic = &detail::basicWaves(sampleRate); // allocates the first time at a rate
    m.tones.quantum = 0;
    for (Tone& t : m.tones.all) t.active = false;
    for (SynthTone& t : m.tones.synth) { t.active = false; t.hold = nullptr; }
    m.tones.noise = detail::synthNoise(sampleRate); // allocates
    for (detail::OrganChain& c : m.tones.chains) c.prepare(sampleRate); // allocates: the Leslie's delays; every chain given up
    for (detail::MonoSlot& s : m.tones.monos) { s.synth.prepare(sampleRate); s.live = false; } // allocates: the decimator
    m.restart(true);
    for (int l = 0; l < layerCount; ++l) m.gainNow[l] = m.gainTarget(l);
    m.settlePlaces();
    m.masterNow = m.master * m.master;
    m.echo.prepare(sampleRate); // allocates: the line's size depends on the rate
    m.echoAtOnce = true;
    m.tape.prepare(sampleRate); // allocates: its delays
    m.glue.prepare(static_cast<float>(sampleRate)); // a fresh node, before settleSum gives it its parameters
    m.limiter.prepare(static_cast<float>(sampleRate));
    m.settleSum();
    // the four shapers' latency in series and 0.05 s for the modulation chain (mod_fx.cpp MAX_DELAY, the most one delay holds; the vibrato's
    // delay and a chorus copy's are in series and take 26 ms together with today's values): the chunk loop
    m.drain = 2 * (detail::Shaper::latency(2) + detail::Shaper::latency(4)) + detail::AmpRun::latency() + static_cast<int>(std::ceil(0.05 * sampleRate)); // and the amp's shaper
    // the amp presets for this rate (the curves allocate: here, never on the audio thread); every run lets go of the old ones
    m.ampPresets.clear();
    for (const detail::AmpEntry& e : detail::soundData().amps) m.ampPresets.push_back(detail::makeAmpPreset(e.params, sampleRate));
    for (const Layer l : Impl::FX_LAYERS) { // the curves and kernels are computed here, never first on the audio thread
        for (int g = 0; g < 2; ++g) {
            m.guitar[g][l].prepare(l, sampleRate);
            for (auto& bank : m.amp) for (auto& run : bank[g][l]) { run.set(nullptr, 0.0, {}, sampleRate); run.reset(); }
            m.ampFade[g][l] = {};
            m.ampBank[g][l] = 0;
            m.ampApplied[g][l] = {};
            m.mod[g][l].prepare(sampleRate); // allocates: the six rings
            m.stereo[g][l] = false;
            m.quietFor[g][l] = m.drain;
        }
        m.tones.gen[l] = 0;
        m.fxApplied[l] = {};
        for (double& v : m.modApplied[l]) v = 0.0;
    }
    m.fxAtOnce = true;
    m.clearSends(); // a cached convolver may hold an old tail
    m.wetFadeFrames = std::max(1, static_cast<int>(std::lround(0.05 * sampleRate)));
    m.wetFadeLeft = -1;
    m.wetClosed = true; // as after a stop: a standing note is dry, and the first play opens the returns on empty sends
    m.quiet = false;
    m.reseek = true;
    m.wasPlaying = false;
    for (auto& s : old) s = nullptr; // what this replaced, then the kept buffers nothing holds any more
    for (auto& s : oldSongs) s = nullptr;
    m.release();
}

void Engine::render(float* left, float* right, int frames, const Transport::Block& block) {
    Impl& m = *impl_;
    // playNote's note, taken before the pending setup: a control call published before the note is seen with it (both atomics are sequentially
    // consistent), so the note never plays on the setup before the actions that came before it
    int asked = m.note.exchange(-1);
    unsigned anew = 0; // the layers that begin anew: all of them with a setSong, the chords when their guitar is doubled or no longer
    if (m.hasPending) {
        const std::unique_lock<std::mutex> lock(m.swap, std::try_to_lock); // never waits: a busy lock means next block
        if (!lock.owns_lock() && asked >= 0) { // the setup waits for the next block: so does the note, unless a newer one replaced it
            int none = -1;
            m.note.compare_exchange_strong(none, asked);
            asked = -1;
        }
        if (lock.owns_lock()) {
            // retired is empty here: every publish emptied it before it set pending, so nothing is freed on this thread
            anew = std::exchange(m.pendingAnew, false) ? ~0u : m.setup && m.pendingSetup && m.setup->doubled != m.pendingSetup->doubled ? 1u << chords : 0u;
            if (m.pendingSong) {
                m.retiredSong = std::move(m.song);
                m.song = std::move(m.pendingSong);
                m.reseek = true;
            }
            if (m.pendingSetup) {
                const bool first = !m.setup;
                if (!m.busIn && !m.busOut && m.setup && m.setup->reverb != m.pendingSetup->reverb) { // shortcut: one still fading from a change less than 50 ms ago is cut, upgrade: a second place if halls ever change that fast
                    m.leaving = m.setup->reverb;
                    m.leavingLeft = m.wetFadeFrames;
                }
                m.retiredSetup = std::move(m.setup);
                m.setup = std::move(m.pendingSetup);
                m.restart(false);
                // a layer whose voice goes on (only fine values changed) hands them to what its state holds: a Model D note goes on with them (a new song's
                // sound is none for the notes of the old one)
                for (int l = 0; l < layerCount; ++l) if (m.setup->voice[l] && ((anew >> l & 1u) == 0 || !block.playing)) m.setup->voice[l]->retune(m.states[l], m.tones);
                if (first) { // the places, the gain, the shelf and the sends at once, not a sweep from the middle
                    m.settlePlaces();
                    m.settleSum();
                } else {
                    if (m.setup->roomTone != m.roomToneSet) { // new coefficients, the state stays (the web ramps the tone: design open point 9)
                        const detail::Biquad f = detail::lowpass(m.setup->roomTone, 1, m.tones.sr);
                        for (detail::Biquad& b : m.roomLp) { b.b0 = f.b0; b.b1 = f.b1; b.b2 = f.b2; b.a1 = f.a1; b.a2 = f.a2; }
                        m.roomToneSet = m.setup->roomTone;
                    }
                    if (m.setup->echoTone != m.echoToneSet) m.echo.setTone(m.echoToneSet = m.setup->echoTone);
                    m.setCompressors();
                }
            }
            m.hasPending = false;
        }
    }
    const double sr = m.tones.sr, length = m.song ? m.song->lengthBeats : 0.0;
    const double step = block.beatsPerFrame, secondsPerBeat = step > 0 ? 1 / (step * sr) : 0.0;
    const float smoothLevel = static_cast<float>(1 - std::exp(-1 / (0.020 * sr)));

    const bool restarted = block.playing && m.wasPlaying && block.starts != m.starts; // play() again, no stopped block between
    m.starts = block.starts;
    // stop: everything fades in about 50 ms; a tone that has not begun (strum, a later event of the block) never will. The wet returns
    // fade linearly over the web's 0.05 s (play.js FADE) and the sends are emptied at its end. Playing by then (a restart): the returns open
    // at once. Stopped: they stay at 0 (the web is silent 50 ms after a stop), while the choked tones still feed the sends, and the first
    // playing block empties the sends again and opens them (the web builds a new graph at every play()).
    if (m.wasPlaying && (!block.playing || restarted)) {
        for (Tone& t : m.tones.all) if (t.active) { if (t.delay > 0) t.active = false; else t.choke(0, 0.015, sr); }
        for (SynthTone& t : m.tones.synth) if (t.active) { if (t.delay > 0) t.active = false; else t.choke(0, 0.015, sr); }
        for (detail::MonoSlot& s : m.tones.monos) if (s.live) s.synth.choke();
        if (m.wetFadeLeft < 0) m.wetFadeLeft = m.wetFadeFrames;
    }
    // The start logic fires once, at the first block of a play (the first block of its lead, when it has one); the song's place is taken at
    // the first block that is not a lead's (startPending), which is no jump: the place is the one the lead stood on. A lead's blocks
    // schedule nothing (other standing blocks, as a render's tail or a test's, are handled as before).
    if (block.playing && (!m.wasPlaying || restarted)) { // the web builds its voices (and its delay, with the time of the tempo) anew at every play()
        m.tones.quantum = 0; // the render quanta are counted from a play's first frame (the web's play() falls on one; a jump does not move them)
        m.restart(true);
        m.echoAtOnce = true;
        m.fxAtOnce = true;
        m.startPending = true;
    }
    double joinAt = 0.0; // the song's place, for the layers that begin anew
    if (block.playing && length > 0 && !block.lead) {
        const bool jumped = m.wasPlaying && !m.startPending && std::fabs(block.beats - m.expected) > 1e-6;
        if (jumped || anew) m.letGo(jumped ? ~0u : anew);
        joinAt = std::fmod(block.beats, length);
        if (jumped || m.startPending || m.reseek) {
            // After a jump or a start, what lies less than a frame before the new place belongs to its first frame (a loop wraps up
            // to a frame after its start), and the cursor goes back to the earliest trigger whose note may still lie ahead (a glide
            // begins its lead earlier). A new song while playing goes on from the place itself: what lies before it has been played.
            const bool jump = jumped || m.startPending;
            m.skipBefore = std::fmod(block.beats, length) - (jump ? step : 0.0);
            m.next = static_cast<size_t>(std::lower_bound(m.song->events.begin(), m.song->events.end(), m.skipBefore - (jump ? m.song->maxLeadBeats : 0.0),
                                                          [](const PlayEvent& e, double b) { return e.beat < b; }) - m.song->events.begin());
            m.reseek = false;
        }
    }
    if (block.playing && !block.lead && m.startPending) m.tape.start(); // with the song, not with its lead: so an export wobbles as the player does
    if (!block.lead) m.startPending = false;
    m.wasPlaying = block.playing;
    m.expected = block.beats + frames * step;
    // echoTime(bpm) = 60 / bpm * 0.75 with bpm = step * sr * 60; a tempo change glides (setTempo). A standing or stopped block leaves it.
    // A start inside the wet fade (a restart, or a start before a stop's 50 ms are over) finds the old song's echoes in the line: the time
    // stays where it is, not even gliding, until the fade is over and the line is cleared (the end of the chunk loop sets it then).
    if (block.playing && step > 0 && !(m.echoAtOnce && m.wetFadeLeft >= 0)) {
        m.echo.setTarget(0.75 / (step * sr), m.echoAtOnce);
        m.echoAtOnce = false;
    }
    // The layer effects: built at a play's first block, a lead's too (the creation fade and the bias then run in the lead as in the live web
    // app), and not again when the clock begins to move; later blocks only hand over what changed. A layer whose old tones still ring at
    // that block builds them in its other generation (applyFx). Not in the echo's block: a start inside the wet fade must still build the chains.
    // The vibrato's rate follows the tempo of the moment: the moving clock's (as the echo's), in a lead the block's own (Transport::Block::bpm),
    // else the song's.
    // playNote's note. Standing, it meets its layer's chains built anew from the sound in force, as a start builds them (the web's audition builds
    // its instruments per note): the same note sounds the same whatever played before
    const Voice* noteVoice = asked >= 0 && m.setup ? m.setup->voice[asked].get() : nullptr;
    if (block.playing && m.setup) {
        const double tempo = step > 0 ? step * sr * 60 : block.bpm > 0 ? block.bpm : m.bpm.load();
        const unsigned fresh = m.fxAtOnce ? ~0u : anew;
        if (anew && !m.fxAtOnce && length > 0 && !block.lead) m.joinSong(joinAt, secondsPerBeat, tempo, anew);
        else {
            m.applyFx(true, tempo, fresh);
            m.applyFx(false, tempo, ~fresh);
        }
        m.fxAtOnce = false;
    } else if (noteVoice) {
        // shortcut: a standing note within about 60 ms of a stop resets its layer's chains and so cuts the stopped song's faded effect tail on that layer,
        // upgrade: build the note's chains in the other generation when the tail still drains, if that cut is heard
        // A Model D's note goes on in the last one's slot: while that sounds, its chains go on too and take what changed (the chorus' knob).
        const VoiceState& last = m.auditions[asked];
        const bool goesOn = last.mono >= 0 && last.serial == m.setup->serial[asked] && m.tones.monos[static_cast<size_t>(last.mono)].synth.busy();
        m.applyFx(!goesOn, m.bpm.load(), 1u << asked);
    }
    // Stopped, the fade over, no tone left and the layer chains drained: the shelf and the compressors start empty, and the chain is skipped
    // until playing resumes. A note wakes it as a play does; the returns stay closed while it stands (dry, as the web's audition renders it).
    if (block.playing || noteVoice) {
        if (m.quiet) { // a new song's sound is there from its first frame, not gliding in from the last song's (every state it touches is empty)
            m.settlePlaces();
            for (int l = 0; l < layerCount; ++l) m.gainNow[l] = m.gainTarget(l); // a level set while quiet stands at once, as the web sets it at a start
            m.masterNow = m.master * m.master;
            m.settleSum();
            // a standing note's render quanta count from its own first frame, as a start's do. shortcut: only when it wakes the engine; a second standing
            // note while the first rings counts on (only a synth voice's first block depends on it), upgrade: if two such notes must start alike
            if (!block.playing) m.tones.quantum = 0;
        }
        m.quiet = false;
        if (block.playing && m.wetClosed) {
            m.clearSends();
            m.wetClosed = false;
        }
    } else if (const auto active = [](const auto& t) { return t.active; };
               !m.quiet && m.wetFadeLeft < 0 && std::none_of(m.tones.all.begin(), m.tones.all.end(), active) && std::none_of(m.tones.synth.begin(), m.tones.synth.end(), active)
               && std::none_of(m.tones.chains.begin(), m.tones.chains.end(), [](const detail::OrganChain& c) { return c.busy(); })
               && std::none_of(m.tones.monos.begin(), m.tones.monos.end(), [](const detail::MonoSlot& s) { return s.live && s.synth.busy(); }) && m.drained()) {
        for (detail::Biquad& f : m.shelf) clear(f);
        m.tape.clear();
        m.glue.reset();
        m.limiter.reset();
        m.quiet = true;
    }
    if (m.quiet) {
        std::fill(left, left + frames, 0.0f);
        std::fill(right, right + frames, 0.0f);
        return;
    }
    if (noteVoice) { // at one beat a second; NaN time: it never joins a strum of the song's chord tones
        PlayEvent e;
        e.layer = static_cast<Layer>(asked);
        static constexpr int NOTE_MIDI[layerCount] = { 0, 40, 57, 60, 72, 0 };
        e.midi = NOTE_MIDI[asked];
        e.vel = 0.8;
        e.durBeats = e.dur = 1.2;
        e.t = NAN;
        m.tones.late = 0.0;
        if (block.playing) noteVoice->play(e, 0, 1.0, m.states[asked], m.tones); // as a note of the song on the layer: it moves the layer's variation on
        else { // standing: a fresh state, its organ chain (if it takes one) orphaned at once, so that it rings out and is freed
            // a Model D layer's notes (a knob turned while it stands, every 0.3 s) share one slot: each goes on from the last with the new values, none
            // piles up or cuts another; the slot is given up at the next start, or when the layer's voice changes
            VoiceState& audition = m.auditions[asked];
            const uint64_t serial = m.setup->serial[asked];
            if (audition.mono >= 0 && audition.serial == serial) noteVoice->play(e, 0, 1.0, audition, m.tones);
            else {
                m.giveUpAudition(asked);
                m.noteState = VoiceState {};
                m.noteState.rng = noteVoice->startRng;
                m.noteState.serial = serial;
                noteVoice->play(e, 0, 1.0, m.noteState, m.tones);
                if (m.noteState.chain >= 0) m.tones.chains[static_cast<size_t>(m.noteState.chain)].orphan = true;
                if (m.noteState.mono >= 0) audition = m.noteState; // the Model D: its slot stays held for the next note
            }
        }
    }

    for (int done = 0; done < frames; done += CHUNK) {
        const int count = std::min(CHUNK, frames - done);
        if (block.playing && length > 0 && !block.lead) {
            // events of this chunk start `delay` frames in; past the end the song begins again
            const double from = std::fmod(block.beats + done * step, length), to = from + count * step;
            double lap = 0.0;
            const auto& events = m.song->events;
            for (;;) {
                if (m.next < events.size() && events[m.next].beat + lap < to) {
                    const PlayEvent& e = events[m.next++];
                    const Voice* voice = m.setup && (m.plays >> e.layer & 1u) ? m.setup->voice[e.layer].get() : nullptr;
                    if (e.beat + lap < m.skipBefore) {
                        // triggered before the place just jumped to: gone, unless it is a glide whose note is still ahead. That one
                        // begins now with the lead that is left (sampler.js 128: 20 ms or less is none, the tone begins on its note).
                        const double note = e.beat + e.leadBeats + lap;
                        if (note < m.skipBefore || !voice) continue;
                        const double ahead = std::max(0.0, note - from);
                        PlayEvent late = e;
                        late.leadBeats = ahead * secondsPerBeat > 0.02 ? ahead : 0.0;
                        late.durBeats -= e.leadBeats - late.leadBeats;
                        const double at = step > 0 ? (ahead - late.leadBeats) / step : 0.0;
                        m.tones.late = lateOf(at, static_cast<int>(at));
                        voice->play(late, static_cast<int>(at), secondsPerBeat, m.states[e.layer], m.tones);
                        continue;
                    }
                    // the event's frame in the chunk, and the part of a frame after it, which the synth tones start at (Tones::late)
                    const double at = step > 0 ? (e.beat + lap - from) / step : 0.0;
                    const int delay = std::clamp(static_cast<int>(at), 0, count - 1);
                    m.tones.late = lateOf(at, delay);
                    if (voice) voice->play(e, delay, secondsPerBeat, m.states[e.layer], m.tones);
                } else if (m.next >= events.size() && to >= length + lap) {
                    m.next = 0;
                    lap += length;
                    m.skipBefore = -INFINITY;
                } else break;
            }
        }
        for (auto& gen : m.buffers) for (auto& layer : gen) for (auto& channel : layer) std::fill(channel, channel + count, 0.0f);
        for (detail::OrganChain& c : m.tones.chains) if (c.live) c.clear(count);
        bool sounding[2][layerCount] = {}; // a tone of that generation and layer is active in this chunk, or an organ chain is busy
        for (Tone& t : m.tones.all) if (t.active) { sounding[t.gen][t.layer] = true; t.render(m.buffers[t.gen][t.layer][0], m.buffers[t.gen][t.layer][1], count); }
        for (SynthTone& t : m.tones.synth) {
            if (t.active) {
                sounding[t.gen][t.layer] = true;
                if (t.bus < 0) t.render(m.buffers[t.gen][t.layer][0], m.buffers[t.gen][t.layer][1], count, m.tones.scratch);
                else { // into its organ chain's entry
                    detail::OrganChain& c = m.tones.chains[static_cast<size_t>(t.bus / 3)];
                    c.heard = true;
                    t.render(c.in[t.bus % 3], nullptr, count, m.tones.scratch);
                }
            }
            if (!t.active && t.hold) t.hold = nullptr; // its buffer is no longer read: the keeper frees it, this is never the last reference
        }
        // The organ chains, each into the buffer of its layer and generation: one that is busy (a tone played into it in this chunk, or its
        // tail has not passed) and the one a voice instance holds while playing (its LFOs run on, as the web's do until its dead). An orphan
        // that has rung out is free.
        for (detail::OrganChain& c : m.tones.chains) {
            if (!c.live) continue;
            if (c.busy() || (block.playing && !c.orphan)) c.process(m.buffers[c.gen][c.layer][0], m.buffers[c.gen][c.layer][1], count, m.tones.quantum);
            if (c.busy()) sounding[c.gen][c.layer] = true;
            else if (c.orphan) c.live = false;
        }
        // The Model D synths, each into its layer's buffer of its generation, the same on both channels (the voice is mono, and a mono layer without
        // effects or amp takes its right channel from the tones themselves); an orphan that has rung out is free.
        for (detail::MonoSlot& s : m.tones.monos) {
            if (!s.live) continue;
            if (s.synth.busy()) {
                s.synth.render(m.monoOut, count);
                float* const left = m.buffers[s.gen][s.layer][0];
                float* const right = m.buffers[s.gen][s.layer][1];
                for (int i = 0; i < count; ++i) { left[i] += m.monoOut[i]; right[i] += m.monoOut[i]; }
                sounding[s.gen][s.layer] = true;
            } else if (s.orphan) s.live = false;
        }
        m.tones.quantum = (m.tones.quantum + count) % 128;
        if (m.stemIn) // setShare
            for (int l = 0; l < layerCount; ++l) if ((m.plays >> l & 1u) == 0 && (!m.stemOut || (m.affects >> l & 1u))) m.pass(m.stemIn, l, count);
        // The distortion chains hear the sum of the layer's tones, before mute, fader and trim (synth.js: voice -> fx.input), the modulation
        // chains what comes out of them: in one channel, the right one then taking the left until the chorus makes two of it, or in two where
        // the voice feeds two (Voice::stereo). Each generation hears the tones started under it. The current one runs while playing, as the
        // web's chains do; a generation otherwise runs while it has an active tone and until it has drained: `drain` frames rendered after
        // the last chunk in which it had one (the four shapers' latency in series and 0.05 s for the modulation chain, 3040 frames at
        // 48 kHz: by then its pipelines hold nothing of its tones; what its filters still ring then is cut: 1.7e-7 for one bass tone's
        // tail behind fuzz 1, measured once by a probe, not by a test). A drained generation that is not the current one costs nothing;
        // the output of one that runs joins
        // the current one's.
        for (const Layer l : Impl::FX_LAYERS) {
            if ((m.affects >> l & 1u) == 0) continue;
            if (m.networkIn) m.networkIn(l, m.networked[0], m.networked[1], count);
            const int now = m.tones.gen[l];
            for (const int g : { now, 1 - now }) {
                int& quietFor = m.quietFor[g][l];
                const bool runs = (block.playing && g == now) || sounding[g][l] || quietFor < m.drainOf(g, l);
                quietFor = sounding[g][l] ? 0 : std::min(quietFor + count, m.drainOf(g, l));
                if (!runs) continue;
                float* const bl = m.buffers[g][l][0];
                float* const br = m.buffers[g][l][1];
                if (Impl::AmpFade& fade = m.ampFade[g][l]; m.ampApplied[g][l].on() || fade.left > 0) { // the amp, before the distortion chain (Setup::Amp)
                    const int channels = m.stereo[g][l] ? 2 : 1;
                    float* const io[2] = { bl, br };
                    // the dry line takes this chunk first, so that each configuration reads its own delay of it (NAM at the model's rate: none)
                    int& pos = m.ampLinePos[g][l];
                    for (int c = 0; c < channels; ++c)
                        for (int i = 0; i < count; ++i) m.ampLine[g][l][c][(pos + i) % Impl::AMP_LINE] = io[c][i];
                    for (int i = 0; i < count; ++i) m.namIn[i] = static_cast<float>((channels == 2 && !(l == chords && m.setup && m.setup->doubled) ? 0.5f * (bl[i] + br[i]) : bl[i]) * m.ampApplied[g][l].in); // of two guitars: the left one
                    m.meterAmpInput(l, m.namIn, count);
                    m.ampOut(m.ampApplied[g][l], g, l, m.ampBank[g][l], channels, io, m.ampNow, count, pos);
                    if (fade.left > 0) { // a switch while playing: the new one warms up silently (a NAM model's context), then fades in over the old one
                        m.ampOut(fade.from, g, l, fade.bank, channels, io, m.ampWas, count, pos);
                        for (int i = 0; i < count; ++i) {
                            float k = 0.0f;
                            if (fade.warm > 0) --fade.warm;
                            else if (fade.left > 0) k = 1.0f - static_cast<float>(--fade.left) / static_cast<float>(fade.frames);
                            else k = 1.0f;
                            for (int c = 0; c < channels; ++c) m.ampNow[c][i] = k * m.ampNow[c][i] + (1.0f - k) * m.ampWas[c][i];
                        }
                    }
                    for (int c = 0; c < channels; ++c) std::copy(m.ampNow[c], m.ampNow[c] + count, io[c]);
                    pos = (pos + count) % Impl::AMP_LINE;
                    if (channels == 1) std::copy(bl, bl + count, br); // a mono layer: the right channel is the left one
                }
                if (m.guitar[g][l].built()) m.guitar[g][l].process(bl, br, count, m.stereo[g][l]);
                if (m.mod[g][l].built()) m.mod[g][l].process(bl, br, bl, br, count, m.stereo[g][l]);
                else if (m.guitar[g][l].built() && !m.stereo[g][l]) std::copy(bl, bl + count, br);
                if (g != now)
                    for (int c = 0; c < 2; ++c) for (int i = 0; i < count; ++i) m.buffers[now][l][c][i] += m.buffers[g][l][c][i];
            }
        }

        if (m.stemOut) { // setShare
            for (int l = 0; l < layerCount; ++l) if ((m.plays | m.affects) >> l & 1u) m.pass(m.stemOut, l, count);
            continue;
        }

        const float masterTarget = m.master * m.master;
        const bool limit = m.limiterOn;
        const Setup* s = m.setup.get();
        const double masterGainTarget = s ? s->masterGain : MASTER, styleGainTarget = s ? s->styleGain : 1.0, shelfTarget = s ? s->shelfDb : 0.0, shelfHz = s ? s->shelfHz : 800.0;
        const double reverbWetTarget = s ? s->reverbWet : 0.0, roomWetTarget = s ? s->roomWet : 0.0, roomSendTarget = s ? s->roomSend : 0.0;
        const double echoWetTarget = s ? s->echoWet : 0.0, echoFeedbackTarget = s ? s->echoFeedback : 0.0;
        const double glueOutTarget = s ? s->bus.glueOut : 1.0, limiterOutTarget = s ? s->bus.limiterOut : 1.0;
        float peak[layerCount + 1] = {};
        for (int i = 0; i < count; ++i) { // the wet fade's value of each frame, for both passes
            double wet = m.wetClosed ? 0.0 : 1.0;
            if (m.wetFadeLeft >= 0) { // at 0 it stays 0 to the end of the chunk; after it the sends are emptied
                wet = static_cast<double>(m.wetFadeLeft) / m.wetFadeFrames;
                if (m.wetFadeLeft > 0) --m.wetFadeLeft;
            }
            m.wetAt[i] = wet;
        }
        // First pass: the layers and the echo's return into the dry sum (m = dry · master gain), the reverb's input (m and the drums' send)
        // and the room's.
        if (!m.busIn) {
            float sum[2][CHUNK] = {}, drumsSend[2][CHUNK] = {}, echoIn[2][CHUNK] = {}, reverbMore[2][CHUNK] = {}; // reverbMore: what the instruments' own shares add to the dry sum's or take from it
            for (auto& channel : m.roomIn) std::fill(channel, channel + count, 0.0f);
            const auto follow = [&](float& now, float target, float* out) { // each frame's value on the way to the target
                for (int i = 0; i < count; ++i) {
                    const float next = now + smoothLevel * (target - now);
                    if (next == now) { std::fill(out + i, out + count, now); return; } // it moves no more
                    out[i] = now = next;
                }
            };
            if (const float target[2] = { m.spreadTarget(0), m.spreadTarget(1) }; target[0] != 1.0f || target[1] != 1.0f || m.spreadNow[0] != 1.0f || m.spreadNow[1] != 1.0f) {
                float spread[2][CHUNK];
                for (int c = 0; c < 2; ++c) {
                    follow(m.spreadNow[c], target[c], spread[c]);
                    if (std::fabs(target[c] - m.spreadNow[c]) < 1e-4f) m.spreadNow[c] = target[c]; // all the way, so that a single guitar is not touched again
                }
                float* const left = m.buffers[m.tones.gen[chords]][chords][0];
                float* const right = m.buffers[m.tones.gen[chords]][chords][1];
                for (int i = 0; i < count; ++i) {
                    const float mid = 0.5f * (left[i] + right[i]);
                    left[i] = mid + spread[0][i] * (left[i] - mid);
                    right[i] = mid + spread[1][i] * (right[i] - mid);
                }
            }
            for (int l = 0; l < layerCount; ++l) {
                float gain[CHUNK], pan[CHUNK], send[CHUNK], reverbSend[CHUNK], echoSend[CHUNK], x[CHUNK];
                follow(m.gainNow[l], m.gainTarget(l), gain);
                follow(m.panNow[l], m.panTarget(l), pan);
                follow(m.roomSendsNow[l], s ? static_cast<float>(s->roomSends[l]) : 0.0f, send);
                const float toReverb = s ? static_cast<float>(s->sends[l].reverb) : 1.0f, toEcho = s ? static_cast<float>(s->sends[l].echo) : 0.0f;
                const bool ownReverb = toReverb != 1.0f || m.reverbSendsNow[l] != 1.0f, echoes = toEcho != 0.0f || m.echoSendsNow[l] != 0.0f;
                if (ownReverb) follow(m.reverbSendsNow[l], toReverb, reverbSend);
                if (echoes) follow(m.echoSendsNow[l], toEcho, echoSend);
                for (int i = 0; i < count; ++i) gain[i] *= m.trim[l];
                for (int c = 0; c < 2; ++c) {
                    const float* const layer = m.buffers[m.tones.gen[l]][l][c]; // both generations' output (the chains above)
                    for (int i = 0; i < count; ++i) x[i] = layer[i] * gain[i]; // after mute, fader and trim: the drums' send taps here
                    if (m.roomLayer[l]) for (int i = 0; i < count; ++i) drumsSend[c][i] += x[i];
                    if (echoes) for (int i = 0; i < count; ++i) echoIn[c][i] += echoSend[i] * x[i];
                    const float side = c == 0 ? -1.0f : 1.0f; // synth.js balance: the room's send taps here
                    for (int i = 0; i < count; ++i) x[i] *= 1 + side * pan[i];
                    for (int i = 0; i < count; ++i) sum[c][i] += x[i];
                    if (ownReverb) for (int i = 0; i < count; ++i) reverbMore[c][i] += (reverbSend[i] - 1) * x[i];
                    for (int i = 0; i < count; ++i) m.roomIn[c][i] += send[i] * x[i];
                    for (int i = 0; i < count; ++i) peak[l] = std::max(peak[l], std::fabs(x[i]));
                }
            }
            for (int i = 0; i < count; ++i) {
                m.echoWetNow += smoothLevel * (echoWetTarget - m.echoWetNow);
                m.echoFeedbackNow += smoothLevel * (echoFeedbackTarget - m.echoFeedbackNow);
                float echoOut[2];
                m.echo.process(echoIn[0][i], echoIn[1][i], m.echoFeedbackNow, echoOut[0], echoOut[1]);
                // The sum (synth.js 64, 91, 100, 102): the master gain; the echo's return is in it, so the reverb hears it and the drums' send.
                m.masterGainNow += smoothLevel * (masterGainTarget - m.masterGainNow);
                m.roomSendNow += smoothLevel * (roomSendTarget - m.roomSendNow);
                for (int c = 0; c < 2; ++c) {
                    const double dry = (sum[c][i] + m.wetAt[i] * m.echoWetNow * echoOut[c]) * m.masterGainNow;
                    m.mixed[c][i] = static_cast<float>(dry);
                    m.reverbIn[c][i] = static_cast<float>(dry + m.roomSendNow * drumsSend[c][i] + m.masterGainNow * reverbMore[c][i]);
                }
            }
        }
        if (m.busOut) { // setBuses
            m.busOut(Bus::dry, m.mixed[0], m.mixed[1], count);
            m.busOut(Bus::reverb, m.reverbIn[0], m.reverbIn[1], count);
            m.busOut(Bus::room, m.roomIn[0], m.roomIn[1], count);
            continue;
        }
        if (m.busIn) {
            m.busIn(Bus::dry, m.mixed[0], m.mixed[1], count);
            m.busIn(Bus::reverb, m.reverbOut[0], m.reverbOut[1], count);
            m.busIn(Bus::room, m.roomOut[0], m.roomOut[1], count);
        } else {
            Impl::resound(s ? s->reverb.get() : nullptr, m.reverbIn[0], m.reverbIn[1], m.reverbOut[0], m.reverbOut[1], count);
            if (m.leaving) {
                m.leaving->process(m.silence, m.silence, m.leavingOut[0], m.leavingOut[1], count);
                for (int i = 0; i < count && m.leavingLeft > 0; ++i, --m.leavingLeft) {
                    const float share = static_cast<float>(m.leavingLeft) / static_cast<float>(m.wetFadeFrames);
                    for (int c = 0; c < 2; ++c) m.reverbOut[c][i] += share * m.leavingOut[c][i];
                }
                if (m.leavingLeft == 0) m.leaving = nullptr;
            }
            Impl::resound(s ? s->room.get() : nullptr, m.roomIn[0], m.roomIn[1], m.roomOut[0], m.roomOut[1], count);
        }
        // Second pass (synth.js 88 to 91, 214 to 226): the bus is the dry sum, the reverb's return and the room's (120 Hz highpass, tone lowpass),
        // then the brightness shelf. Wet values and the shelf follow their targets.
        for (int i = 0; i < count; ++i) {
            m.reverbWetNow += smoothLevel * (reverbWetTarget - m.reverbWetNow);
            m.roomWetNow += smoothLevel * (roomWetTarget - m.roomWetNow);
            m.styleGainNow += smoothLevel * (styleGainTarget - m.styleGainNow);
            const double wet = m.wetAt[i];
            double bus[2];
            for (int c = 0; c < 2; ++c) {
                const double room = m.roomLp[c].process(m.roomHp[c].process(m.roomOut[c][i])) * m.roomWetNow;
                bus[c] = m.styleGainNow * (m.mixed[c][i] + wet * (m.reverbWetNow * m.reverbOut[c][i] + room));
            }
            m.shelfNow += smoothLevel * (shelfTarget - m.shelfNow);
            if (std::fabs(m.shelfNow - m.shelfSet) > 1e-4) { // new coefficients, the filters' state stays
                const detail::Biquad f = detail::highshelf(shelfHz, m.shelfNow, sr);
                for (detail::Biquad& b : m.shelf) { b.b0 = f.b0; b.b1 = f.b1; b.b2 = f.b2; b.a1 = f.a1; b.a2 = f.a2; }
                m.shelfSet = m.shelfNow;
            }
            for (int c = 0; c < 2; ++c) m.shelved[c][i] = static_cast<float>(m.shelf[c].process(bus[c]));
        }
        m.tape.process(m.shelved[0], m.shelved[1], count, s ? s->tape : detail::TapeParams {}, block.playing && !block.lead); // in front of the compressors: an old recording, mastered today
        // The bus compressors (applyBus): glue, its gain, limiter, its gain; the glue only when the bus is on. Limiter off: none of it.
        // One that was left out comes back empty (its ring would replay up to 1024 frames from before, its detector and gain are stale).
        const bool glueIn = limit && s && s->bus.on;
        if (glueIn && !m.glueWasIn) m.glue.reset();
        if (limit && !m.limiterWasIn) m.limiter.reset();
        m.glueWasIn = glueIn;
        m.limiterWasIn = limit;
        if (limit) {
            if (glueIn) {
                m.glue.process(m.shelved[0], m.shelved[1], count);
                for (int i = 0; i < count; ++i) {
                    m.glueOutNow += smoothLevel * (glueOutTarget - m.glueOutNow);
                    for (auto& channel : m.shelved) channel[i] *= static_cast<float>(m.glueOutNow);
                }
            }
            m.limiter.process(m.shelved[0], m.shelved[1], count);
            for (int i = 0; i < count; ++i) {
                m.limiterOutNow += smoothLevel * (limiterOutTarget - m.limiterOutNow);
                for (auto& channel : m.shelved) channel[i] *= static_cast<float>(m.limiterOutNow);
            }
        }
        // The master fader; nothing clamps here (the shell clips), so that what the chain makes is what gets measured.
        for (int i = 0; i < count; ++i) {
            m.masterNow += smoothLevel * (masterTarget - m.masterNow);
            const float l = m.shelved[0][i] * m.masterNow, r = m.shelved[1][i] * m.masterNow;
            peak[layerCount] = std::max(peak[layerCount], std::max(std::fabs(l), std::fabs(r)));
            left[done + i] = l;
            right[done + i] = r;
        }
        if (m.wetFadeLeft == 0) {
            m.clearSends();
            m.wetFadeLeft = -1;
            m.wetClosed = !block.playing;
            if (block.playing && step > 0 && m.echoAtOnce) { // the start's time, held back while the old echoes faded
                m.echo.setTarget(0.75 / (step * sr), true);
                m.echoAtOnce = false;
            }
        }
        for (int c = 0; c <= layerCount; ++c) if (peak[c] > m.peaks[c].load()) m.peaks[c].store(peak[c]);
    }
}

} // namespace btg
