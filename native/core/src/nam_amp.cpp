#include "nam_amp.h"


#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace btg::detail {

namespace {
constexpr double PI = 3.14159265358979323846;
constexpr int PHASES = 512; // the sinc table's resolution between two input frames

double besselI0(double x) {
    double sum = 1, term = 1;
    for (int k = 1; k < 30; ++k) { term *= (x / (2 * k)) * (x / (2 * k)); sum += term; }
    return sum;
}
} // namespace

uint64_t namModelId(const std::string& text) {
    uint64_t h = 14695981039346656037ULL;
    for (const unsigned char c : text) { h ^= c; h *= 1099511628211ULL; }
    return h & ((uint64_t(1) << 48) - 1);
}

bool namPlayable(const std::string& text, std::string& architecture) {
    try {
        const nlohmann::json j = nlohmann::json::parse(text);
        const std::unique_ptr<nam::DSP> dsp = nam::get_dsp(j);
        if (!dsp || dsp->NumInputChannels() != 1 || dsp->NumOutputChannels() != 1) return false;
        const double rate = dsp->GetExpectedSampleRate();
        if (rate > 0 && (rate < NAM_MIN_RATE || rate > NAM_MAX_RATE)) return false;
        architecture = j.value("architecture", std::string());
        return true;
    } catch (...) { return false; }
}

double namInputGainDb(std::optional<double> inputLevelDbu) { return inputLevelDbu ? NAM_REFERENCE_DBU - *inputLevelDbu : 0.0; }

// ---------- StreamResampler ----------

void StreamResampler::init(double fromRate, double toRate, int maxPush) {
    step_ = fromRate / toRate;
    cutoff_ = 0.5 * std::min(1.0, toRate / fromRate) * 0.92; // cycles per input frame: below both Nyquists
    // the kernel per phase: PHASES + 1 rows of 2 * HALF taps (row p: the output lies p / PHASES of a frame after the tap at HALF - 1)
    window_.assign(static_cast<size_t>((PHASES + 1) * 2 * HALF), 0.0f);
    const double beta = 8.0, norm = besselI0(beta);
    for (int p = 0; p <= PHASES; ++p) {
        const double frac = static_cast<double>(p) / PHASES;
        double sum = 0;
        float* row = &window_[static_cast<size_t>(p * 2 * HALF)];
        for (int k = 0; k < 2 * HALF; ++k) {
            const double d = frac + (HALF - 1 - k); // the output's distance from tap k, in input frames
            const double x = d / HALF, w = std::abs(x) >= 1 ? 0.0 : besselI0(beta * std::sqrt(1 - x * x)) / norm;
            const double s = d == 0 ? 2 * cutoff_ : std::sin(2 * PI * cutoff_ * d) / (PI * d);
            row[k] = static_cast<float>(s * w);
            sum += s * w;
        }
        for (int k = 0; k < 2 * HALF; ++k) row[k] = static_cast<float>(row[k] / sum); // unity gain at DC
    }
    in_.assign(static_cast<size_t>(maxPush + 4 * HALF + 8), 0.0f);
    out_.assign(static_cast<size_t>(std::ceil(maxPush / step_) + 4 * HALF + 16), 0.0f);
    reset();
}

void StreamResampler::reset() {
    std::fill(in_.begin(), in_.end(), 0.0f);
    inCount_ = HALF; // silence before the first frame, so that the first outputs have their taps
    t_ = HALF - 1;
    outRead_ = outCount_ = 0;
}

void StreamResampler::push(const float* x, int n) {
    n = std::min(n, static_cast<int>(in_.size()) - inCount_);
    std::memcpy(in_.data() + inCount_, x, sizeof(float) * static_cast<size_t>(n));
    inCount_ += n;
    const int cap = static_cast<int>(out_.size());
    while (static_cast<int>(t_) + HALF < inCount_ && outCount_ < cap) {
        const int base = static_cast<int>(t_);
        const double frac = (t_ - base) * PHASES;
        const int p = static_cast<int>(frac);
        const float mix = static_cast<float>(frac - p);
        const float* r0 = &window_[static_cast<size_t>(p * 2 * HALF)];
        const float* r1 = r0 + 2 * HALF;
        const float* taps = in_.data() + base - (HALF - 1);
        float y = 0;
        for (int k = 0; k < 2 * HALF; ++k) y += taps[k] * (r0[k] + mix * (r1[k] - r0[k]));
        out_[static_cast<size_t>((outRead_ + outCount_) % cap)] = y;
        ++outCount_;
        t_ += step_;
    }
    // drop the frames no later output needs
    const int drop = std::max(0, static_cast<int>(t_) - (HALF - 1));
    if (drop > 0) {
        std::memmove(in_.data(), in_.data() + drop, sizeof(float) * static_cast<size_t>(inCount_ - drop));
        inCount_ -= drop;
        t_ -= drop;
    }
}

void StreamResampler::prime(int n) {
    const int cap = static_cast<int>(out_.size());
    for (int i = 0; i < n && outCount_ < cap; ++i) out_[static_cast<size_t>((outRead_ + outCount_++) % cap)] = 0.0f;
}

void StreamResampler::pop(float* y, int n) {
    const int cap = static_cast<int>(out_.size()), have = std::min(n, outCount_);
    for (int i = 0; i < have; ++i) y[i] = out_[static_cast<size_t>((outRead_ + i) % cap)];
    for (int i = have; i < n; ++i) y[i] = 0.0f;
    outRead_ = (outRead_ + have) % cap;
    outCount_ -= have;
}

// ---------- NamRun ----------

NamRun::~NamRun() = default;

std::unique_ptr<NamRun> NamRun::make(const std::string& json, double sampleRate, int maxBlock, std::string& error, const NamRun* levelsFrom, bool full) {
    std::unique_ptr<NamRun> run(new NamRun());
    try {
        run->dsp_ = nam::get_dsp(nlohmann::json::parse(json));
    } catch (const std::exception& e) {
        error = e.what();
        return nullptr;
    }
    if (!run->dsp_ || run->dsp_->NumInputChannels() != 1 || run->dsp_->NumOutputChannels() != 1) {
        error = "not a mono NAM model";
        return nullptr;
    }
    nam::DSP& dsp = *run->dsp_;
    if (auto* slim = dynamic_cast<nam::SlimmableModel*>(&dsp)) slim->SetSlimmableSize(full ? 1.0 : NAM_SIZE);
    const double expected = dsp.GetExpectedSampleRate();
    if (expected > 0 && (expected < NAM_MIN_RATE || expected > NAM_MAX_RATE)) {
        error = "the model's rate is outside 22.05 to 192 kHz";
        return nullptr;
    }
    run->modelRate_ = expected > 0 ? expected : 48000.0;
    run->rate_ = sampleRate;
    run->maxBlock_ = maxBlock;
    run->inputGain_ = std::pow(10.0, namInputGainDb(dsp.HasInputLevel() ? std::optional<double>(dsp.GetInputLevel()) : std::nullopt) / 20.0);
    run->resample_ = std::abs(sampleRate - run->modelRate_) > 0.5;
    const int modelBlock = run->resample_ ? static_cast<int>(std::ceil(maxBlock * run->modelRate_ / sampleRate)) + 4 * StreamResampler::HALF : maxBlock;
    run->a_.assign(static_cast<size_t>(modelBlock), 0.0f);
    run->b_.assign(static_cast<size_t>(modelBlock), 0.0f);

    // the measured levels: a guitar-like signal (plucked harmonics) at -18 dBFS RMS, at the model's rate, per gain knob value
    const int length = static_cast<int>(run->modelRate_ * 2);
    std::vector<float> probe(static_cast<size_t>(length)), heard(static_cast<size_t>(length));
    static const double ROOTS[] { 82.4, 110.0, 146.8, 196.0, 246.9, 329.6, 220.0, 164.8 };
    for (int i = 0; i < length; ++i) {
        const int note = i / static_cast<int>(run->modelRate_ / 4);
        const double t = (i % static_cast<int>(run->modelRate_ / 4)) / run->modelRate_, f = ROOTS[note % 8];
        double x = 0;
        for (int h = 1; h <= 6; ++h) x += std::sin(2 * PI * f * h * t) / h;
        probe[static_cast<size_t>(i)] = static_cast<float>(x * std::exp(-t / 0.3));
    }
    double sum = 0;
    for (float x : probe) sum += double(x) * x;
    const float scale = static_cast<float>(std::pow(10.0, -18 / 20.0) / std::sqrt(sum / length));
    for (float& x : probe) x *= scale;
    dsp.Reset(run->modelRate_, modelBlock);
    if (levelsFrom != nullptr) run->levels_ = levelsFrom->levels_;
    else for (double gainDb = -24; gainDb <= 24; gainDb += 6) {
        run->gain_ = std::pow(10.0, gainDb / 20.0);
        dsp.Reset(run->modelRate_, modelBlock); // a fresh state per measurement (it prewarms)
        for (int i = 0; i < length; i += modelBlock) run->run(probe.data() + i, heard.data() + i, std::min(modelBlock, length - i));
        double out = 0;
        for (int i = length / 4; i < length; ++i) out += double(heard[static_cast<size_t>(i)]) * heard[static_cast<size_t>(i)];
        run->levels_.emplace_back(gainDb, 10 * std::log10(std::max(1e-20, out / (length - length / 4))) - (-18.0));
    }
    dsp.Reset(run->modelRate_, modelBlock);
    if (run->resample_) {
        run->up_.init(sampleRate, run->modelRate_, maxBlock);
        run->down_.init(run->modelRate_, sampleRate, modelBlock);
        // Each kernel holds back HALF frames of its input until the frames after them came: the way out starts that much silence ahead (at the
        // device's rate, rounded up, and a margin for the blocks' rounding), so that every block finds its frames there. That silence is the latency.
        run->latency_ = StreamResampler::HALF + static_cast<int>(std::ceil(StreamResampler::HALF * sampleRate / run->modelRate_)) + 8;
        run->down_.prime(run->latency_);
        // and each kernel's output lies one of its input's frames after that input (the silence before the first frame): one frame, and one
        // model frame at the device's rate
        run->latency_ += 1 + static_cast<int>(std::lround(sampleRate / run->modelRate_));
    }
    run->set(0.0, AmpEq {});
    return run;
}

void NamRun::set(double gainDb, const AmpEq& eq) {
    gain_ = std::pow(10.0, gainDb / 20.0);
    eq_.set(eq, rate_);
}

void NamRun::run(const float* in, float* out, int n) {
    const float g = static_cast<float>(inputGain_ * gain_);
    for (int i = 0; i < n; ++i) a_[static_cast<size_t>(i)] = in[i] * g;
    float* ins[] { a_.data() };
    float* outs[] { out };
    dsp_->process(ins, outs, n);
}

void NamRun::process(const float* in, float* out, int n) {
    if (!resample_) run(in, out, n);
    else {
        up_.push(in, n);
        const int m = up_.available();
        up_.pop(b_.data(), m);
        if (m > 0) run(b_.data(), b_.data(), m); // run() copies into a_ first, so in and out may be the same
        down_.push(b_.data(), m);
        down_.pop(out, n);
    }
    for (int i = 0; i < n; ++i) out[i] = static_cast<float>(eq_.process(out[i]));
}

double NamRun::levelDb(double gainDb) const {
    if (levels_.empty()) return 0.0;
    if (gainDb <= levels_.front().first) return levels_.front().second;
    if (gainDb >= levels_.back().first) return levels_.back().second;
    for (size_t i = 1; i < levels_.size(); ++i)
        if (gainDb <= levels_[i].first) {
            const auto& [x0, y0] = levels_[i - 1];
            const auto& [x1, y1] = levels_[i];
            return y0 + (y1 - y0) * (gainDb - x0) / (x1 - x0);
        }
    return levels_.back().second;
}

} // namespace btg::detail
