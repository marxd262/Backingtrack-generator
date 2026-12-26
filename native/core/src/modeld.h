#pragma once

// A monophonic synth after the Minimoog Model D (docs/superpowers/specs/2026-12-20-synth-model-d-design.md): three band-limited
// oscillators, noise, a mixer with drive, a nonlinear four-pole ladder filter, two contours (attack, decay, sustain), glide, and modulation
// from oscillator 3, the filter contour, noise or an LFO. Everything runs at four times the output rate and is decimated by a windowed-sinc lowpass.
// One tone at a time, the newest note wins; an older note's end never releases a newer one. setPoly: several tones, each with its own
// oscillators, pitch and loudness contour, through the one drive, filter and filter contour (docs/superpowers/specs/2026-12-25-poly-synth-drohne-design.md).
// prepare() may allocate; everything else is for the audio thread: no allocation, no lock, no throw.

#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace btg::detail {

enum class ModelDWave : uint8_t { tri, triSaw, saw, revSaw, square, wide, narrow };

struct ModelDOsc {
    int footage = 8;               // -1 = LO, else 32, 16, 8, 4, 2 (8' plays the written note)
    ModelDWave wave = ModelDWave::saw;
    double semi = 0.0;             // oscillators 2 and 3: the distance to oscillator 1 in semitones
    double level = 0.0;            // 0..1 (the mixer's volume after its audio law)
    bool on = false;               // the mixer's switch
};

// The front in DSP units (modeld_values.cpp maps the front's knobs to these).
struct ModelDParams {
    double tuneSemi = 0.0;
    int octave = 0;                // moves the pitch, not the pivot of the filter's keyboard tracking
    double glideSec = 0.0;
    bool glideOn = false;
    double modMix = 0.0;           // 0 = only the left source, 1 = only the right one
    bool modLeftFilterEg = false;  // left source: oscillator 3 (false) or the filter contour (true)
    bool modRightLfo = true;       // right source: noise (false) or the LFO (true)
    double lfoHz = 1.0;
    bool lfoSquare = false;
    double modAmount = 0.0;        // 0..1, what the modulation wheel would give
    bool oscMod = false, filterMod = false;
    std::array<ModelDOsc, 3> osc { ModelDOsc { 8, ModelDWave::saw, 0.0, 1.0, true }, ModelDOsc { 8, ModelDWave::saw, 0.0, 0.0, false },
                                   ModelDOsc { 8, ModelDWave::saw, 0.0, 0.0, false } };
    bool osc3Kbd = true;           // oscillator 3 follows the keyboard; off: it stays on C4 (a drone, or an LFO in its LO range)
    double noiseLevel = 0.0;
    bool noiseOn = false, noisePink = false;
    double drive = 0.0;            // 0..1
    bool driveOn = false;
    double cutoffHz = 2000.0;
    double emphasis = 0.0;         // 0..1, the filter sings from about 0.8
    double contourOct = 0.0;       // 0..4 octaves the filter contour opens the cutoff
    bool kbd1 = false, kbd2 = false; // the filter follows the keyboard by 1/3, 2/3, or fully with both
    double fA = 0.001, fD = 0.3, fS = 0.0;  // filter contour: attack, decay (s), sustain (0..1)
    double aA = 0.001, aD = 0.3, aS = 1.0;  // loudness contour
    bool releaseIsDecay = true;    // a released note rings out with the decay time; off: it ends within about 30 ms
    double volume = 0.8;           // the output gain (modelDParams: (knob/10)^2 times the synth's level in the app)
};

// A note as the voice hands it over: where it starts (frames from the next render's first frame on), how long its gate stays open, its
// pitch (the written MIDI note), its loudness factor and the generator's vibrato (semitones, rate, and the frames from its start until it sets in).
struct ModelDNote {
    int startFrame = 0;
    double midi = 60.0;
    double vel = 1.0;
    int durFrames = 0;
    double vibSemi = 0.0, vibHz = 0.0;
    int vibStartFrames = 0;
    bool quick = false;            // a glide takes a third of the note at most (a sequence's tones: with the front's time they would never arrive)
};

class ModelD {
public:
    static constexpr int OVERSAMPLE = 4;
    static constexpr int PENDING = 16;    // notes waiting to start; more are dropped (the oldest waiting stays)
    static constexpr double SILENT = 1e-4; // -80 dB: a tone that rings out ends here
    static constexpr int TONES = 8;       // with setPoly: four that sound and the last chord's four that ring out

    void prepare(double sampleRate);      // control thread: sets the rate, builds the decimator, resets
    // Several tones at once. tied (the pad): a tone the next chord keeps sounds on, and with glide the others move over to their nearest new
    // tone; otherwise (chords) every strike starts its tones and the filter contour anew. Resets when it changes.
    void setPoly(bool poly, bool tied);
    void set(const ModelDParams& p);      // continuous values glide over about 5 ms, switches, waves and ranges cross over a short duck
    void note(const ModelDNote& n);
    void choke();                         // down to silence within about 5 ms, the gate closed, nothing waiting
    void cancelPending();                 // notes that have not started yet are dropped
    void release();                       // the gate closes now: the contours ring out as at a note's end
    void render(float* out, int count);   // writes `count` mono frames
    bool busy() const;
    bool prepared() const { return !fir_.empty(); }
    void reset();

private:
    struct Memo { // the last result of a costly function: the pitch and the contours' times rarely move
        double at = std::numeric_limits<double>::quiet_NaN(), value = 0.0;
        template <class F> double operator()(double x, F f) { if (x != at) { value = f(x); at = x; } return value; }
    };
    struct Env { double level = 0.0; int stage = 0; Memo coef {}; }; // stage: 0 idle, 1 attack, 2 decay/sustain, 3 release
    struct Pending { int64_t start = 0; ModelDNote n; };
    struct Tone {
        std::array<double, 3> phase {};
        std::array<Memo, 3> ratio {};
        Env aEnv {};
        bool gate = false;
        int64_t gateEnd = 0;                  // in internal frames
        double pitch = 60.0, target = 60.0;   // written MIDI pitch, glided
        double quick = 0.0;                   // the slowest its glide may be, as a coefficient per frame (ModelDNote::quick)
        double vel = 1.0, velTarget = 1.0;
        double vibSemi = 0.0, vibHz = 0.0, vibPhase = 0.0;
        int64_t vibStart = 0;
        bool choked = false;                  // falls within about a millisecond (choke)
        int strike = -2;                      // the strike it belongs to (setPoly)
        bool sounding() const { return gate || aEnv.stage == 1 || aEnv.level > SILENT; }
        bool lying(int64_t now, int64_t slack) const { return !choked && sounding() && (gate || gateEnd + slack >= now); } // held, or let go only just now
    };

    void frame(double* out);              // OVERSAMPLE internal samples
    bool sounding() const;
    void startNote(const ModelDNote& n, int64_t start);
    void startPoly(const ModelDNote& n, int64_t start);
    void hold(Tone& t, const ModelDNote& n, int64_t start, bool strike);
    bool waits(double midi, int64_t start) const; // a note of this pitch starts then too
    void closeGate(Tone& t);
    static void env(Env& e, double a, double d, double s, double release, double rate, double* out);

    double rate_ = 48000.0, irate_ = 192000.0, rateLog_ = 0.0; // the output's rate, the internal one and its log2
    ModelDParams target_ {}, active_ {};  // active_: what plays, its continuous values moving towards target_
    ModelDParams pendingDiscrete_ {};
    bool discretePending_ = false;
    double duck_ = 1.0;
    int duckDir_ = 0;                     // -1 fading out for a switch, +1 fading back in
    double smoothCoef_ = 0.0, duckStep_ = 0.0;
    double cutoffLog_ = 0.0;              // the smoothed cutoff, in log2(Hz)

    std::array<Tone, TONES> tones_ {};    // without setPoly only the first
    int count_ = 1;
    bool tied_ = false;
    int strike_ = 0;                      // setPoly: notes that start within STRIKE_SEC of each other are one strike
    int64_t strikeAt_ = 0;
    double track_ = 60.0;                 // the pitch the filter follows: the lowest held tone
    bool trackJump_ = true;               // the first tone after silence sets it at once
    double cutoffWas_ = 0.0;              // the cutoff with the keyboard's part at the last frame's end
    Memo cutoff_ {}, shelfCoef_ {}, glide_ {};
    double lfoPhase_ = 0.0;
    uint64_t rng_ = 0x9e3779b97f4a7c15ull;
    double pink_[3] {};
    double ladder_[4] {}, shelf_ = 0.0;
    Env fEnv_ {};
    int64_t now_ = 0;                     // in internal frames
    bool havePitch_ = false;
    std::array<Pending, PENDING> pending_ {};
    int pendingCount_ = 0;
    std::vector<double> fir_;             // the halfband decimator's taps
    std::vector<double> hist_;            // its history, twice the length (no modulo in the loop)
    std::vector<double> pole_;            // the ladder's gain over the cutoff: values and slopes
    int histAt_ = 0;
    bool silent_ = true;                  // the state was reset after the tone fell silent
    double driveLast_ = 0.0, driveLastF_ = 0.0, kick_ = 0.0; // the drive's last input and its integral (antialiasing); a start for the singing filter
    bool choking_ = false;                // the filter contour falls within about a millisecond (choke)
};

} // namespace btg::detail
