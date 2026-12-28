#pragma once

// The distortion chain of a layer (src/audio/guitar-fx.js, created by createGuitarFx) as the web app's graph computes it in Chromium: its
// gains are AudioParams (Ramp), its filters BiquadFilterNodes (Biquad::step), its four curves WaveShaperNodes with Chromium's oversampling
// (Shaper). Everything runs in float, node after node in the order of the graph, a run of frames at a time (phase-4-design.md 2 to 4). No allocation,
// no lock, no throw once prepared.

#include "btg/engine.h"
#include "sampler.h"
#include "sound_model.h"

namespace btg::detail {

// A gain's AudioParam under to() of guitar-fx.js (135 to 141): cancelScheduledValues(now), setValueAtTime(value, now),
// setTargetAtTime(x, now + delay, tc), setValueAtTime(x, now + delay + 10 tc). One value per frame, computed as Chromium computes them
// (AudioParamHandler::ProcessSetTarget, x86 path: per render quantum of 128 frames, in groups of four from c0 to c3, floats), where a
// call of to() stands at the beginning of a quantum (the web's scripts run between quanta). A Ramp that does not move costs one test.
struct Ramp {
    float value = 0.0f, target = 0.0f, step = 0.0f, last = 0.0f; // value: the approach's state; last: what next() returned last (param.value)
    int hold = 0, end = 0, age = 0, at = 0, size = 0; // frames: until the approach begins, until the value is exactly the target (none: end 0),
                                                      // since to(); the place in buf and the length of the quantum's part that is in it
    bool idle = true, settled = false; // settled: a ramp without an end value has converged (its last buffer is all the target): it then goes idle
    double rate = 1.0, delay = 0.0, tenTc = 0.0;
    float buf[128] = {};
    void jump(float x);                                                                     // param.value = x (and nothing scheduled)
    void to(float x, double delaySeconds, double tc, double sampleRate, bool endsWithValue = true); // from the value now; no end value: the bias
    float next() { return idle ? last : advance(); }
    void run(float* out, int n) { for (int i = 0; i < n; ++i) out[i] = next(); }

private:
    float advance();
    void part();
};

constexpr int CURVE_POINTS = 16385; // guitar-fx.js POINTS
enum class Curve { soft, hard, fuzz, muff };
const float* guitarCurve(Curve c); // guitar-fx.js 7 to 19, computed once; GuitarFx::prepare touches it first, so it is never first on the audio thread

// One FIR, y[n] = sum k[j]·x[n - j] over K = 128 taps, a run of frames at once: nothing in it depends on its own output, so many frames can be summed side by
// side. The terms are added from the oldest to the newest, which fixes the rounding (the bits do not depend on how the input is cut into runs).
struct Fir {
    static constexpr int K = 128, RUN = 256; // taps, the most frames of a run
    const float* kernel = nullptr;
    float line[K + RUN] = {}; // the last K inputs, then the run's
    float* entry() { return line + K; } // where a run's input goes
    void run(float* y, int n);
    void reset();
};
// UpSampler (up_sampler.cc), block size 128: even output = the input 64 frames late, odd output = the kernel's interpolation.
struct Up {
    Fir fir;
    void prepare();
    void reset() { fir.reset(); }
    void run(const float* x, float* y, int n); // n frames in, 2 n out
};
// DownSampler (down_sampler.cc): half-band kernel of 256 taps (only the odd ones are kept, 128) plus the centre tap 0.5 on the even samples.
struct Down {
    Fir fir;
    float even[64 + Fir::RUN] = {}, odd = 0.0f; // the even samples of the 2x stream, 64 frames late; the odd one the last run ended with
    void prepare();
    void reset();
    void run(const float* x, float* y, int n); // 2 n frames in, n out
};

// WaveShaperNode with oversample '2x' or '4x' (wave_shaper_handler.cc): up, the curve on every sample, down; 4x runs it twice.
class Shaper {
public:
    void prepare(const float* curve, int points, int factor); // then reset()
    // another curve (amp_model.h, a preset switched mid-song): fresh (never prepared) prepares and resets, else the state goes on
    void setCurve(const float* curve, int points, int factor, bool fresh);
    void reset();
    void process(float* x, int n);  // in place, late by latency(factor)
    static int latency(int factor); // 128 or 192 frames
private:
    static constexpr int RUN = Fir::RUN / 2; // the inner samplers of 4x run at twice the rate
    void shape(float* x, int n) const;
    const float* curve_ = nullptr;
    int points_ = 0, factor_ = 2;
    float scale_ = 0.0f;
    Up up1_, up2_;
    Down down1_, down2_;
};

// One layer's chain, in place, in one channel (the left) or two, as Chromium runs every node of it once its input has two channels: a state
// of every filter and shaper per channel, the gains (AudioParams) and the bias once for both.
class GuitarFx {
public:
    // bass, chords, pad, lead; coefficients, ramp constants, the curves; then reset().
    void prepare(Engine::Layer layer, double sampleRate);
    void reset();                                         // not built, mono, every state empty
    void set(const FxChainParams& p, bool atStart);       // guitar-fx.js set(): atStart = createInstruments' { immediate: true }
    bool built() const { return built_; }
    // Untouched while not built. stereo false: the left channel alone (right is not touched); true: both. The first stereo call turns the
    // chain to two channels for good (until reset).
    void process(float* left, float* right, int count, bool stereo);

private:
    static constexpr int RUN = 128; // the most frames the nodes run at once
    struct Stage { Ramp bypass, wet, drive, makeup; };
    struct StageGains {
        float bypass[RUN], wet[RUN], drive[RUN], makeup[RUN];
        void run(Stage& of, int n) { of.bypass.run(bypass, n); of.wet.run(wet, n); of.drive.run(drive, n); of.makeup.run(makeup, n); }
    };
    // the chain's twelve filters in the order of the graph: coefficients from prepare, state from reset
    enum { odHp, odLp, distHp, distLp1, distLp2, fuzzHp, toneLp, toneHp, cabHp, cabPeak, cabLp1, cabLp2, filterCount };
    struct Channel { Shaper soft, hard, fuzz, muff; Biquad filter[filterCount]; };

    double rate_ = 48000.0;
    float ref_ = 1.0f, invRef_ = 1.0f;
    bool built_ = false, stereo_ = false;
    Ramp dry_, wetOut_, cabDry_, cabWet_, bias_, fuzzIn_;
    Stage od_, dist_, fuzz_;
    Channel channel_[2];
};

} // namespace btg::detail
