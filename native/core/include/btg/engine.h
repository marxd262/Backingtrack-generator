#pragma once

#include "btg/transport.h"

#include <array>
#include <functional>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace btg {

struct Pack;

// Plays the generator's events of all six layers with the voices chosen for them (sample voices and the synth voices: the classic synth,
// the e-piano, the organ, the synth kit and percussion, the string model), the distortion chain, vibrato and chorus of bass, chords, pad and lead, a mixer, the web app's sends (reverb, shared room, echo) and its sum (brightness shelf,
// bus compressor and limiter, both after Chromium's DynamicsCompressor, no clamp at the output). The position comes in from outside
// (Transport::Block), so the same engine runs under the app's own transport, in an offline render and later under a host's play head.
class Engine {
public:
    enum Layer { drums, bass, chords, pad, lead, percussion, layerCount };
    // Delivers the sample pack with this id ("bass-finger"); throws std::exception with the reason when it cannot. The shell
    // fills it (the app: files of the repository), so the core reads no files. Called on the control thread only.
    using PackSource = std::function<std::shared_ptr<const Pack>(const std::string& id)>;

    Engine();
    ~Engine();

    // Control calls: any thread (the app: its loader thread); they lock one another out and never wait for the audio thread.
    void setPackSource(PackSource source);         // before the first setTrack or setVoices
    // plays from the next block on. The track must be one that the web app's normalizeTrack wrote and validateTrack accepted (a later task
    // validates here). Throws like buildSong when the JSON is not a track at all (then nothing changes); an inconsistent track is not checked. Then setVoices with the track's "voices"
    // and every voice prepared for the song (the string voices compute its buffers here: about 0.1 s for a band track at 48 kHz), and the
    // song reaches the audio thread together with them. setVoices, setTuning, setSound and prepare compute them anew where they change what
    // a string voice's buffers depend on (its key, its params, the rate). Building or preparing a voice can throw (out of memory): then the
    // call changes nothing, here and on the audio side (only a pack it read stays in the engine's cache), and the caller catches it (the
    // shell's control()); the same holds for setVoices, setTuning and setSound.
    void setTrack(const std::string& trackJson);
    // Song, timbre and fine values at once, with the NAM models the tuning names (id and text, as setNamModel; the ones given before are forgotten): what
    // setSound, setNamModel, keepNamModels, setTuning and setTrack do one after the other, but the audio thread takes all of it in one block. A song that
    // plays goes over to the new one there: its notes end and ring out through their own amps and effects, the new song sounds through its own from its
    // first frame, and long notes that lie across the place begin at it. anew = false, for a song that is the same but for a knob: what sounds goes on, as after
    // the single calls. Throws like setTrack, then nothing changes.
    void setSong(const std::string& trackJson, const std::string& timbreJson, const std::string& tuningJson, const std::vector<std::pair<uint64_t, std::string>>& models = {}, bool anew = true);
    void setVoices(const std::string& voicesJson); // {"bass":{"id":"sample","variant":"pick"},...}; a layer not named keeps its voice. Reads the packs it does not have yet, here; until then the old voice plays. A pack that fails to read is reported in voiceStatus, not thrown; computing a string voice's buffers can still throw (out of memory): then nothing changes (setTrack), the caller catches it
    void setTuning(const std::string& tuningJson); // overrides of the fine values as setTuning of the web app ({"bass/sample/finger":{"level":3}}); replaces the earlier ones. Text that is no valid JSON or holds invalid values never throws and counts as the default; building a voice (or a convolver) can still throw (out of memory): then nothing changes (setTrack), the caller catches it
    void setSound(const std::string& timbreJson);  // the timbre of the web app's resolveTrackTimbre(track); what is missing or invalid counts as DEFAULT_TIMBRE; replaces the earlier one. Text that is no valid JSON or holds invalid values never throws and counts as DEFAULT_TIMBRE; building a voice (or a convolver) can still throw (out of memory): then nothing changes (setTrack), the caller catches it
    void setDraft(bool on); // for a picture instead of ears (the waveform): NAM amps play at their small size whatever the tuning asks for; from the next setTuning, setTrack or setSong on
    // A NAM amp model (its .nam text) under its id (detail::namModelId of the text), for the tuning's amp/<layer> {"nam": id}: until it is given,
    // that layer plays the tuning's preset as if "nam" were not there. Builds it here (it allocates; some ms, and about 40 ms more when a layer first
    // plays it: its loudness there is measured), and the setup again so that a layer waiting for it plays it. False, and nothing changes, when the text is no model it can play.
    bool setNamModel(uint64_t id, const std::string& json);
    void keepNamModels(const std::vector<uint64_t>& ids); // forgets every model given with another id (one the collection no longer has): from the next setTuning, setSound or setTrack a layer that chose it plays its preset
    static uint64_t namModelId(const std::string& text);        // the id of a model's text (FNV-1a over its bytes, the lower 48 bits)
    static std::string namArchitecture(const std::string& text); // the architecture of a model the engine can play, empty for any other text
    // The same, and what the model sounds like, for the start of its knobs (Session, setNamLibrary's `sound`): the highest gain (dB, 0 to -24) at which a
    // guitar stays clean through it, the share of its highs (4 to 7 kHz, dB) there, and at gain 0. Plays up to 16 s of audio through it: 0.1 to 3 s.
    static std::string namSound(const std::string& text, std::array<double, 3>& sound);
    static std::vector<uint64_t> namModelsOf(const std::string& tuningJson); // the ids a tuning's amp/<layer> {"nam": id} name, once each, in key order; none for text that is no valid JSON
    std::string voiceStatus() const;              // {"drums":"ready","bass":"error: bass-pick: <reason>","chords":"silent",...}, layers in enum order
    double lengthBeats() const;
    double bpm() const;      // of the track last set
    int beatsPerBar() const; // of its first bar

    // Any thread; they take effect in the next block.
    void setLevel(Layer layer, float fader); // fader position 0..1, gain is the square (as in the web mixer)
    void setMuted(Layer layer, bool muted);
    void setPan(Layer layer, float pan);     // -1 left .. 1 right; NaN: where the fine value mix/pan puts the layer (the default)
    void setMaster(float fader);
    void setLimiter(bool on);                // default on; off (for measuring): no bus compressor, no limiter (so no delay and no make-up), the sum only gets the master gain, the sends and the shelf
    // One note of `layer` as the web's audition page plays it ("Ton anspielen", src/ui/render-harness.html 154-158: bass MIDI 40, chords 57, pad 60,
    // lead 72; 1.2 s, velocity 0.8) with the layer's voice and the fine values in force, at the next block's first frame, through the layer's chain
    // (effects, fader, place, mute) beside the song, after the control calls made before it; the song's events, place and loop stay as they are.
    // Standing, the same note sounds the same whatever played before (but for the two shortcuts at the note in render): chains built anew from the
    // sound in force, the sends closed, a voice state of its own. Playing, it is a note of the layer like the song's (it takes the layer's voice state:
    // the layer's later notes vary on from it; a string voice plays the note's own buffer and moves no turn on). Drums
    // and percussion have none: nothing. A second call before that block replaces the first.
    void playNote(Layer layer);
    float takePeak(int channel);             // a Layer, or layerCount for the output: peak since the last call
    int activeSynthTones() const;            // tests only, never while render runs (it reads the audio side): the synth tones that sound
    int busyOrganChains() const;             // tests only, as activeSynthTones: the organ chains with a tone or a tail to process
    // tools and tests (native/tools/amp-levels.mjs through btg_render --amp-input): what reached each layer's amp since the last call, as the amp
    // hears it (its input scale applied): {"bass":{"peak":0.5,"rms":0.1},...}, only layers whose amp ran
    std::string takeAmpInput();
    int keptBuffers() const;                 // tests only, a control call: the sets of buffers of the string voices the control side keeps (a
                                             // voice or a ringing tone holds each; one that nothing holds is freed at the next publish)

    // Offline, a song's work shared by engines on several cores (the export): this one plays the notes of the layers in `tones` (bit l: Layer l) and runs the
    // amps and effects of those in `effects`. A layer whose notes it does not play comes in from `in`, chunk by chunk, ahead of the effects. With `out` it hands
    // on every layer it worked on, behind them, and sums nothing (render leaves its output as it was). Fed with the same song and the same blocks, the one without
    // `out` puts out the samples that one engine alone would, to the bit, if one engine plays the notes of all layers (they share a pool of tones, whose order
    // is the order they are added in) but a Model D's, which has none there. Before the first setSong, never while render runs.
    using Stem = std::function<void(Layer layer, float* left, float* right, int frames)>;
    void setShare(unsigned tones, unsigned effects, Stem in, Stem out);
    // The network of a layer's amp (a NAM model), most of an amp's work, can be shared further: it forgets, so several engines can play it a stretch of the song
    // each, side by side. They hear their stretch and the networkMemory frames before it, in the blocks render gets, and give the very samples one would.
    int networkMemory(Layer layer) const; // of the song set; 0: no network on the layer, or one that must hear the song from its beginning
    void network(Layer layer, const float* left, const float* right, float* outLeft, float* outRight, int frames); // the layer's notes through it; no render on this engine
    void setNetwork(Stem in);             // render takes the output of its layers' networks from here, chunk by chunk, and runs none
    // And the sum: with `out` render ends where the reverb and the room begin and hands on, chunk by chunk, the dry sum and what those two hear; with `in` it
    // begins behind them, with the dry sum and what they give. Before the first setSong, never while render runs. resound is one of the two, for a thread each,
    // also while render runs: over one play, from its first frame on, on an engine that has the song and its `in`, or that renders nothing.
    enum class Bus { dry, reverb, room };
    using BusStem = std::function<void(Bus bus, float* left, float* right, int frames)>;
    void setBuses(BusStem out, BusStem in);
    void resound(Bus bus, const float* left, const float* right, float* outLeft, float* outRight, int frames);

    // Before rendering and never during it (JUCE prepareToPlay): builds what depends on the rate (the reverb's and the room's responses, the
    // synth voices' noise and the organ chains' delays, and at a new rate every voice again, with the same serials: the organ's waves are
    // per rate, up to about 5 ms per organ voice the first time at 96 kHz, 0.1 ms once its waves are cached; the string voices' buffers of
    // the song set, about 0.05 to 0.07 s per voice for a band track at 48 kHz), so it allocates, and it takes the control calls' lock: it
    // waits for a running one (up to about 1 s while a pack loads). A song set and not yet taken by the audio thread it hands over at once,
    // together with the setup prepared for it.
    void prepare(double sampleRate);
    // Audio thread: no lock that waits, no allocation.
    void render(float* left, float* right, int frames, const Transport::Block& block);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace btg
