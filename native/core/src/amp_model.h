#pragma once

// The general amp presets (sound.json `amps`, fitted by native/tools/amp-fit.mjs to the user's Helix renders): filters before the amp, a sag
// without look-ahead, the drive into a saturation of chosen hardness and asymmetry (four times oversampled: guitar_fx.h Shaper), the box as
// filters after it, the output gain. Only these numbers are kept, never a render or an impulse response. The curve has a slope of 1 at rest:
// the small-signal sound is that of the filters and the gain, the drive only says how soon it saturates. The user's knobs: gain (dB more or
// less into the saturation and the sag, the small-signal level kept), tone (a high shelf after the box), and for the bass the mix with the dry
// signal (delayed by the amp's latency). An AmpPreset is built where allocating is allowed; an AmpRun plays it without allocating or locking.

#include "amp_params.h"
#include "guitar_fx.h"

#include <vector>

namespace btg::detail {

// The biquad of one filter by the RBJ cookbook (Q linear), as amp-fit.mjs computes its magnitude
Biquad ampBiquad(const AmpFilter& f, double sampleRate);

// A preset ready to play at one rate: the curve (of knee and bias only; the drive scales the input to it), the filters' coefficients, the sag's.
struct AmpPreset {
    static constexpr int POINTS = 16385, MAX_FILTERS = 16;
    static constexpr double RANGE = 32.0; // the curve spans the saturation's input ±RANGE; beyond, it holds its end
    std::vector<float> curve;
    Biquad pre[MAX_FILTERS], post[MAX_FILTERS];
    int preCount = 0, postCount = 0;
    double drive = 1.0, out = 1.0;                                     // linear
    double sagThreshold = 1.0, sagSlope = 0.0, sagAttack = 1.0, sagRelease = 1.0; // linear threshold, 1 − 1/ratio, coefficients
};
AmpPreset makeAmpPreset(const AmpParams& p, double sampleRate);

// The amp's EQ knobs in dB (0: flat): a low shelf at 120 Hz (bass), a peak at 800 Hz (mid), a high shelf at 2 kHz (treble, the knob "tone"
// of before). set() takes new coefficients and keeps the state, so a knob turned mid-song does not click; nothing allocates.
struct AmpEq {
    double bass = 0.0, mid = 0.0, treble = 0.0;
    bool operator==(const AmpEq&) const = default;
};
struct AmpEqFilters {
    Biquad f[3];
    void set(const AmpEq& eq, double sampleRate);
    void reset() { for (Biquad& b : f) b.x1 = b.x2 = b.y1 = b.y2 = 0.0; }
    double process(double v) { for (Biquad& b : f) v = b.process(v); return v; }
};

// One channel of an amp: the preset it plays (not owned) and the knobs, its state. set() keeps the state (a knob turned mid-song does not click).
class AmpRun {
public:
    static constexpr int FACTOR = 4;
    void set(const AmpPreset* preset, double gainDb, const AmpEq& eq, double sampleRate);
    void reset();
    void process(float* x, int n); // in place, late by latency()
    static int latency() { return Shaper::latency(FACTOR); }
    const AmpPreset* preset() const { return preset_; }

private:
    const AmpPreset* preset_ = nullptr;
    Shaper shaper_;
    Biquad pre_[AmpPreset::MAX_FILTERS], post_[AmpPreset::MAX_FILTERS];
    AmpEqFilters eq_;
    double drive_ = 1.0, sagThreshold_ = 1.0, env_ = 0.0;
};

} // namespace btg::detail
