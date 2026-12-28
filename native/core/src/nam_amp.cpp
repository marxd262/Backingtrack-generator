#include "nam_amp.h"

#include "amp_probe.h"
#include "loudness.h"
#include "simd.h"

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <future>
#include <set>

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

namespace {
// the taps against a kernel between two rows of the window
#if defined(BTG_X64)
BTG_AVX2 float tapsWide(const float* taps, const float* r0, const float* r1, float mix) {
    static_assert(2 * StreamResampler::HALF % 8 == 0);
    const __m256 m = _mm256_set1_ps(mix);
    __m256 y = _mm256_setzero_ps();
    for (int k = 0; k < 2 * StreamResampler::HALF; k += 8) {
        const __m256 low = _mm256_loadu_ps(r0 + k);
        y = _mm256_fmadd_ps(_mm256_loadu_ps(taps + k), _mm256_fmadd_ps(m, _mm256_sub_ps(_mm256_loadu_ps(r1 + k), low), low), y);
    }
    alignas(32) float s[8];
    _mm256_store_ps(s, y);
    _mm256_zeroupper();
    return ((s[0] + s[1]) + (s[2] + s[3])) + ((s[4] + s[5]) + (s[6] + s[7]));
}
#endif
float tapsOf(const float* taps, const float* r0, const float* r1, float mix) {
#if defined(BTG_X64)
    if (avx2) return tapsWide(taps, r0, r1, mix);
#endif
    float y = 0;
    for (int k = 0; k < 2 * StreamResampler::HALF; ++k) y += taps[k] * (r0[k] + mix * (r1[k] - r0[k]));
    return y;
}
} // namespace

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
        out_[static_cast<size_t>((outRead_ + outCount_) % cap)] = tapsOf(taps, r0, r1, mix);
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

struct NamModel {
    nlohmann::json json;
    uint64_t id;
};

std::shared_ptr<const NamModel> readNam(const std::string& text, std::string& error) {
    try {
        return std::make_shared<const NamModel>(NamModel { nlohmann::json::parse(text), namModelId(text) });
    } catch (const std::exception& e) {
        error = e.what();
        return nullptr;
    }
}

std::shared_ptr<const NamModel> namModel(uint64_t id, const std::string& text) {
    static std::mutex lock;
    static std::map<uint64_t, std::shared_ptr<const NamModel>> known;
    const std::lock_guard<std::mutex> hold(lock);
    if (const auto found = known.find(id); found != known.end()) return found->second;
    std::string error;
    return known[id] = readNam(text, error);
}

namespace {
// Whether every network in the model is one that forgets (convolutions): a container names its parts', a WaveNet its condition's
bool forgets(const nlohmann::json& j) {
    if (j.is_array() && !j.empty() && j.front().is_number()) return true; // weights
    if (!j.is_structured()) return true;
    if (const auto name = j.is_object() ? j.find("architecture") : j.end(); j.is_object() && name != j.end())
        if (*name != "WaveNet" && *name != "ConvNet" && *name != "Linear" && *name != "SlimmableContainer") return false;
    return std::all_of(j.begin(), j.end(), [](const auto& part) { return forgets(part); });
}
} // namespace

NamRun::~NamRun() = default;

std::unique_ptr<NamRun> NamRun::make(const std::string& text, double sampleRate, int maxBlock, std::string& error, bool full, bool bass) {
    const std::shared_ptr<const NamModel> model = readNam(text, error);
    return model ? make(model, sampleRate, maxBlock, error, full, bass) : nullptr;
}

std::unique_ptr<NamRun> NamRun::make(std::shared_ptr<const NamModel> model, double sampleRate, int maxBlock, std::string& error, bool full, bool bass) {
    std::unique_ptr<NamRun> run(new NamRun());
    try {
        run->dsp_ = nam::get_dsp(model->json);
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

    if (!run->resample_ && forgets(model->json)) run->memory_ = dsp.GetPrewarmSamples();
    run->levels_ = NamLevels::of(std::move(model), full, bass);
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

void NamRun::network(const float* in, float* out, int n) {
    if (!resample_) run(in, out, n);
    else {
        up_.push(in, n);
        const int m = up_.available();
        up_.pop(b_.data(), m);
        if (m > 0) run(b_.data(), b_.data(), m); // run() copies into a_ first, so in and out may be the same
        down_.push(b_.data(), m);
        down_.pop(out, n);
    }
}

void NamRun::finish(float* out, int n) {
    for (int i = 0; i < n; ++i) out[i] = static_cast<float>(eq_.process(out[i]));
}

double NamRun::makeupDb(double voiceDb, double gainDb, double trebleDb) const {
    const double voice = voiceDb - AMP_PROBE_DB;
    levels_->measure(voice + gainDb, trebleDb != 0.0);
    return voice - levels_->wetDb(voice + gainDb) - levels_->trebleDb(trebleDb);
}

// ---------- NamLevels ----------

std::shared_ptr<NamLevels> NamLevels::of(std::shared_ptr<const NamModel> model, bool full, bool bass) {
    static std::mutex lock;
    static std::map<std::tuple<uint64_t, bool, bool>, std::shared_ptr<NamLevels>> known;
    const std::lock_guard<std::mutex> hold(lock);
    auto& levels = known[{ model->id, full, bass }];
    if (!levels) levels = std::make_shared<NamLevels>(std::move(model), full, bass);
    return levels;
}

namespace {
// the probe and its loudness as NamLevels counts it, made once per rate
struct Probe { std::vector<float> x; double level = 0.0; };
double loudness(const std::vector<float>& x, double rate, bool bass) {
    if (!bass) return kLevelDb(x.data(), x.size(), rate);
    double sum = 0;
    for (size_t i = x.size() / 4; i < x.size(); ++i) sum += double(x[i]) * x[i];
    return 10 * std::log10(sum / static_cast<double>(x.size() - x.size() / 4) + 1e-20);
}
const Probe& probeAt(double rate, bool bass) {
    static std::mutex lock;
    static std::map<std::pair<double, bool>, Probe> made;
    const std::lock_guard<std::mutex> hold(lock);
    Probe& probe = made[{ rate, bass }];
    if (probe.x.empty()) {
        probe.x = ampProbe(rate, bass);
        probe.level = bass ? AMP_PROBE_DB : loudness(probe.x, rate, bass);
    }
    return probe;
}
} // namespace

std::vector<float> NamLevels::play(int i) {
    std::string error;
    const std::unique_ptr<NamRun> run = NamRun::make(model_, 48000, 256, error, full_, bass_); // a fresh state per measurement
    if (!run) return {};
    rate_ = run->modelRate_;
    std::vector<float> x = probeAt(rate_, bass_).x;
    run->gain_ = std::pow(10.0, (LOWEST + STEP * i) / 20.0);
    const size_t block = run->a_.size(); // at the model's own rate, without the resamplers
    for (size_t at = 0; at < x.size(); at += block) run->run(&x[at], &x[at], static_cast<int>(std::min(block, x.size() - at)));
    return x;
}

std::optional<double> NamLevels::point(int i) {
    std::optional<std::optional<double>>& known = points_[static_cast<size_t>(i)];
    if (known) return *known;
    known.emplace(); // none, unless it plays numbers
    std::vector<float> wet = play(i);
    if (wet.empty()) return *known;
    if (const double heard = loudness(wet, rate_, bass_); std::isfinite(heard)) *known = heard - probeAt(rate_, bass_).level;
    if (LOWEST + STEP * i == -12.0) heard_ = std::move(wet);
    return *known;
}

void NamLevels::measure(double intoDb, bool treble) {
    const std::lock_guard<std::mutex> hold(lock_);
    const int low = std::clamp(static_cast<int>((intoDb - LOWEST) / STEP), 0, POINTS - 2);
    std::set<int> wanted { low, low + 1 };
    if (treble && !bass_) wanted.insert(static_cast<int>((-12.0 - LOWEST) / STEP));
    std::vector<std::future<void>> others; // each writes its own point, and only the one at -12 dB heard_
    for (const int i : wanted) if (!points_[static_cast<size_t>(i)]) others.push_back(std::async(std::launch::async, [this, i] { point(i); }));
    for (auto& other : others) other.get();
}

// Between the two points around it; held at the ends (below, a model is linear or gates: both only once in a while) and at the last gain it plays numbers at.
double NamLevels::wetDb(double intoDb) {
    const std::lock_guard<std::mutex> hold(lock_);
    const double at = std::clamp((intoDb - LOWEST) / STEP, 0.0, static_cast<double>(POINTS - 1));
    int low = std::min(static_cast<int>(at), POINTS - 2), high = low + 1;
    std::optional<double> below, above;
    while (low >= 0 && !(below = point(low))) --low;
    if (at > low || !below) while (high < POINTS && !(above = point(high))) ++high;
    if (!below || !above) return below ? *below : above ? *above : 0.0;
    return *below + (*above - *below) * std::clamp((at - low) / (high - low), 0.0, 1.0);
}

double NamLevels::trebleDb(double knobDb) {
    if (knobDb == 0.0 || bass_) return 0.0;
    const std::lock_guard<std::mutex> hold(lock_);
    if (const auto known = treble_.find(knobDb); known != treble_.end()) return known->second;
    if (heard_.empty() && !point(static_cast<int>((-12.0 - LOWEST) / STEP))) return 0.0;
    AmpEqFilters eq;
    eq.set({ 0, 0, knobDb }, rate_);
    std::vector<float> turned(heard_.size());
    std::transform(heard_.begin(), heard_.end(), turned.begin(), [&](float v) { return static_cast<float>(eq.process(v)); });
    return treble_[knobDb] = kLevelDb(turned.data(), turned.size(), rate_) - kLevelDb(heard_.data(), heard_.size(), rate_);
}

// ---------- a profile's sound ----------

namespace {
constexpr int SOUND_BLOCK = 256;
std::vector<float> heardAt(NamRun& run, double gainDb) { // the guitar-like signal at a guitar's level in the app, the gain turned by gainDb
    static const std::vector<float> probe = ampProbe(48000, false);
    std::vector<float> x(probe.size()), y(probe.size()), rest(SOUND_BLOCK);
    const float scale = static_cast<float>(std::pow(10.0, (AMP_VOICE_DB - AMP_PROBE_DB) / 20));
    std::transform(probe.begin(), probe.end(), x.begin(), [&](float v) { return v * scale; });
    run.set(gainDb, AmpEq {});
    for (int i = 0; i < 12000; i += SOUND_BLOCK) run.process(std::vector<float>(SOUND_BLOCK).data(), rest.data(), SOUND_BLOCK); // the last take's tail
    for (size_t i = 0; i < x.size(); i += SOUND_BLOCK) run.process(x.data() + i, y.data() + i, static_cast<int>(std::min<size_t>(SOUND_BLOCK, x.size() - i)));
    return y;
}
// the share of 4 to 7 kHz in the K-weighted energy, dB
double highsOf(const std::vector<float>& x) {
    KWeighting all(48000), part(48000);
    Biquad low = ampBiquad({ "hp", 4000, 0, 0.707 }, 48000), low2 = low, high = ampBiquad({ "lp", 7000, 0, 0.707 }, 48000), high2 = high;
    double band = 0, sum = 0;
    for (const float v : x) {
        const double b = part.process(high2.process(high.process(low2.process(low.process(v))))), a = all.process(v);
        band += b * b;
        sum += a * a;
    }
    return 10 * std::log10(band / (sum + 1e-30) + 1e-12);
}
// what is left of `y` when the sound of `quiet` is taken out of it at its best level, dB of y
double leftOver(const std::vector<float>& quiet, const std::vector<float>& y) {
    double qy = 0, qq = 0, yy = 0;
    for (size_t i = 0; i < y.size(); ++i) { qy += double(quiet[i]) * y[i]; qq += double(quiet[i]) * quiet[i]; yy += double(y[i]) * y[i]; }
    return 10 * std::log10(std::max(0.0, 1 - qy * qy / (qq * yy + 1e-30)) + 1e-9);
}
constexpr double QUIET_DB = -20.0; // the gain at which its quiet sound is taken: 48 dB below full scale
} // namespace

double namDirt(NamRun& run, double gainDb, double voiceDb) { return leftOver(heardAt(run, QUIET_DB), heardAt(run, gainDb + voiceDb - AMP_VOICE_DB)); }

NamSound namSound(const std::string& text) {
    NamSound out;
    std::string architecture, error;
    if (!namPlayable(text, architecture)) return out;
    const auto run = NamRun::make(text, 48000, SOUND_BLOCK, error);
    if (!run) return out;
    out.architecture = architecture;
    constexpr double LOUDER = AMP_LOUD_DB - AMP_VOICE_DB; // a louder voice is the gain turned up
    const std::vector<float> quiet = heardAt(*run, QUIET_DB), driven = heardAt(*run, 0);
    out.highs = out.drivenHighs = highsOf(driven);
    if (!std::isfinite(out.highs)) { out.highs = out.drivenHighs = 0.0; return out; } // it plays no numbers: nothing to say
    if (leftOver(quiet, heardAt(*run, LOUDER)) <= NAM_CLEAN_DB) return out;
    int clean = 8, dirty = 0; // steps of -3 dB: the lowest counts as clean, whatever it does
    while (clean - dirty > 1) {
        const int step = (clean + dirty) / 2;
        (leftOver(quiet, heardAt(*run, LOUDER - 3.0 * step)) <= NAM_CLEAN_DB ? clean : dirty) = step;
    }
    out.clean = -3.0 * clean;
    out.highs = highsOf(heardAt(*run, out.clean));
    return out;
}

} // namespace btg::detail
