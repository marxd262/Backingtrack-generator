#pragma once

// A NAM amp model (Neural Amp Modeler, docs/superpowers/specs/2026-12-18-pegel-und-nam-design.md) as one channel of a layer's amp. Built from the
// model's JSON text where allocating is allowed (make); played without allocating or locking (set, process). The input is the layer's signal as
// the amp hears it; it is lifted to the level the model was trained at where the model says that level (input_level_dbu), and by the gain knob.
// Where the device runs at another rate than the model, the model runs at its own rate between two resamplers. Its output level per gain is
// measured once at make (makeupDb), so that the engine can bring it to the loudness of the dry signal, as it does with the presets' gainLevels.

#include "amp_model.h" // AmpEq

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nam { class DSP; }

namespace btg::detail {

// The interface we play the models through: 0 dBFS is this many dBu, as the NAM plugin's default calibration (a model trained at the same
// level then hears the signal as it is).
inline constexpr double NAM_REFERENCE_DBU = 12.0;
// The size an A2 model plays at (SlimmableModel: 0 the smallest, Lite; 1 the largest, Full). Lite: three layers and the crossfade of two
// generations stay well inside the audio thread's budget (A2 Full 21 times, Lite 77 times faster than real time on one core, btg_nam_tests).
inline constexpr double NAM_SIZE = 0.0;

// A model's id: the text's FNV-1a hash, 48 bits, so that it is a whole number a double (the tuning's values) holds exactly
uint64_t namModelId(const std::string& text);

// Whether `text` is a NAM model the engine can play (one input, one output): builds it, without measuring it (a few ms). Its architecture
// ("WaveNet", "SlimmableContainer", ...) in `architecture`.
// A model whose rate lies outside 22.05 to 192 kHz is none: below, the resamplers' latency outgrows the engine's dry line; a rate near 0 divides by 0.
bool namPlayable(const std::string& text, std::string& architecture);
inline constexpr double NAM_MIN_RATE = 22050.0, NAM_MAX_RATE = 192000.0;

// dB the input is lifted by so that the model hears our interface's level as the one it was trained at; 0 when the model does not say it
double namInputGainDb(std::optional<double> inputLevelDbu);

// A streaming resampler (windowed sinc, Kaiser): push frames at one rate, pop them at the other. Capacity is fixed at init (no allocation after).
class StreamResampler {
public:
    void init(double fromRate, double toRate, int maxPush);
    void reset();
    void push(const float* x, int n);
    int available() const { return outCount_; }
    void pop(float* y, int n); // n <= available(); missing frames are zeros
    void prime(int n);         // n frames of silence ahead of the output
    static constexpr int HALF = 16; // taps on each side

private:
    double step_ = 1.0, cutoff_ = 0.5, t_ = 0.0;
    std::vector<float> in_;  // the input not yet passed, from in_[0]
    int inCount_ = 0;
    std::vector<float> out_; // a ring
    int outRead_ = 0, outCount_ = 0;
    std::vector<float> window_; // Kaiser over 2 * HALF taps, sampled finely
};

class NamRun {
public:
    // The model of `json` for a device at sampleRate, blocks of at most maxBlock frames. nullptr and `error` when the text is no model it can play.
    // `levelsFrom`: a run of the same model whose measured levels it takes (the measuring plays 22 s of audio through the model), else it measures.
    // `full`: an A2 model at its full size (about 3.5 times the time of the small one, Lite), else the smallest. `bass`: for a bass, whose
    // makeup stays the one of before 2026-12-23 (plain RMS, from the probe's third note on): half of it plays dry beside the amp, and it sits right against the drums as it is
    static std::unique_ptr<NamRun> make(const std::string& json, double sampleRate, int maxBlock, std::string& error, const NamRun* levelsFrom = nullptr, bool full = false, bool bass = false);
    ~NamRun();
    static const NamRun& unmeasured(); // for `levelsFrom`: a run whose levels nobody asks for (makeupDb 0)
    void set(double gainDb, const AmpEq& eq); // the knobs; the state stays
    void process(const float* in, float* out, int n); // mono, n <= maxBlock
    int latency() const { return latency_; }          // frames at the device's rate (the resamplers'; 0 at the model's own rate)
    // dB to add to the output so that a voice that reaches the amp at voiceDb (RMS, dBFS) is as loud (K-weighted) as it is dry, at this gain knob
    // and with the treble turned by so much (the profile may start with less: session.cpp putNam)
    double makeupDb(double voiceDb, double gainDb, double trebleDb) const;
    double modelRate() const { return modelRate_; }

private:
    NamRun() = default;
    std::unique_ptr<nam::DSP> dsp_;
    double modelRate_ = 48000.0, rate_ = 48000.0, inputGain_ = 1.0, gain_ = 1.0;
    int latency_ = 0, maxBlock_ = 0;
    bool resample_ = false;
    StreamResampler up_, down_;
    std::vector<float> a_, b_; // scratch at the model's rate
    AmpEqFilters eq_;
    std::vector<std::pair<double, double>> levels_; // dB into the model above the probe's level -> the output's loudness against the probe's, dB
    std::shared_ptr<const std::vector<float>> heard_; // the output at about a guitar's level in the app, on which makeupDb hears the treble knob
    void run(const float* in, float* out, int n);   // the model at its rate on n frames, lifted by inputGain_ * gain_
};

// What a profile is by itself, for the start of its knobs (docs/superpowers/specs/2026-12-23-schrille-amps-design.md), measured with the guitar-like
// signal at a guitar's usual level in the app: `clean`, the highest gain (dB, 0 down to -24, in steps of 3) at which what it adds to its own quiet
// sound stays below NAM_CLEAN_DB, for the loudest guitars too (AMP_LOUD_DB); `highs`, the share of 4 to 7 kHz (K-weighted, dB) at that gain, and `drivenHighs` at gain 0. The architecture is
// empty for a text the engine cannot play (namPlayable). Builds the model: 0.1 to 0.6 s for an A2 model, up to 3 s for a large old one.
struct NamSound { std::string architecture; double clean = 0.0, highs = 0.0, drivenHighs = 0.0; };
NamSound namSound(const std::string& text);
inline constexpr double NAM_CLEAN_DB = -12.0;
// the share of the output that is not the amp's quiet sound, dB, for a voice that reaches it at voiceDb (a run at 48 kHz, blocks of 256)
double namDirt(NamRun& run, double gainDb, double voiceDb);

} // namespace btg::detail
