// The Model D synth as a voice (docs/superpowers/plans/2026-12-20-synth-model-d.md, Task 3), under chords and pad with several tones at once
// (docs/superpowers/plans/2026-12-25-poly-synth.md): its values come from the tuning's
// synth/<layer> (synth_values.h); a voice instance holds one slot of Tones::monos (VoiceState::mono) and hands it its notes. A scoop's or a
// slide's lead is left out: the note starts on its event with its own pitch (glide does that job here); the generator's vibrato is played.
// A new setup with only other values reaches the sounding note through retune (no new attack).
#include "../patch.h"
#include "../sampler.h"
#include "../synth_values.h"

#include <algorithm>
#include <cmath>

namespace btg::detail {

namespace {

class ModelDVoice final : public Voice {
public:
    ModelDParams params;

    bool poly() const { return layer == Engine::chords || layer == Engine::pad; }

    MonoSlot* slotOf(VoiceState& state, Tones& tones) const {
        if (state.mono < 0) return nullptr;
        MonoSlot& slot = tones.monos[static_cast<size_t>(state.mono)];
        return slot.live && !slot.orphan && slot.serial == state.monoSerial ? &slot : nullptr;
    }

    void play(const PlayEvent& e, int delay, double secondsPerBeat, VoiceState& state, Tones& tones) const override {
        if (e.hit) return;
        MonoSlot* slot = slotOf(state, tones);
        if (slot == nullptr) {
            state.mono = tones.takeMono(layer);
            if (state.mono < 0) return; // not prepared yet
            slot = &tones.monos[static_cast<size_t>(state.mono)];
            state.monoSerial = slot->serial;
        }
        slot->synth.setPoly(poly(), layer == Engine::pad);
        slot->synth.set(params); // the voice's values now (an audition note after a turned knob; unchanged values change nothing)
        const double framesPerBeat = secondsPerBeat * tones.sr, lead = std::max(0.0, e.leadBeats);
        ModelDNote n;
        n.midi = e.midi;
        n.vel = poly() ? std::clamp(e.vel, 0.0, 1.0) // as the classic synth
                       : 0.75 + 0.25 * std::clamp(e.vel, 0.0, 1.0); // the generator's dynamics, lightly (the Model D knows none)
        // a note on a block's edge is this block's last frame or the next one's first, as the beats round: the same frame either way
        n.startFrame = delay + (tones.late > 1.0 - 1e-6 ? 1 : 0) + static_cast<int>(std::lround(lead * framesPerBeat));
        n.durFrames = std::max(0, static_cast<int>(std::lround((e.durBeats - lead) * framesPerBeat)));
        n.quick = e.art == Art::step;
        if (e.art == Art::vibrato) { // as the sampler reads it (sampler.cpp, Art::vibrato): from 0.3 s on, after its start time
            const double span = (e.durBeats - lead) * secondsPerBeat;
            if (span >= 0.3) {
                n.vibSemi = std::isfinite(e.artSemi) ? std::fabs(e.artSemi) : 0.15;
                n.vibHz = std::isfinite(e.artRate) ? e.artRate : 5.5;
                n.vibStartFrames = static_cast<int>(std::lround(std::min(std::isfinite(e.artTime) ? e.artTime : 0.2, 0.4 * span) * tones.sr));
            }
        }
        slot->synth.note(n);
    }

    void retune(VoiceState& state, Tones& tones) const override {
        if (MonoSlot* slot = slotOf(state, tones)) slot->synth.set(params);
    }
};

} // namespace

std::shared_ptr<Voice> modelDVoice(Engine::Layer layer, const std::string& key, const Tuning& tuning) {
    auto voice = std::make_shared<ModelDVoice>();
    const auto values = tuning.find("synth/" + key.substr(0, key.find('/')));
    voice->params = modelDParams(values != tuning.end() ? values->second : std::map<std::string, double> {});
    voice->layer = layer;
    return voice;
}

} // namespace btg::detail
