// The NAM core (NeuralAmpModelerCore, fetched by CMake): its example models load and play, and how fast. The models come from the fetched source
// tree (BTG_NAM_EXAMPLES), never from this repository.
//   btg_nam_tests
#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

#include "../src/nam_amp.h"
#include "json.hpp"

#include <chrono>
#include <fstream>
#include <sstream>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const char* what) { if (!ok) { std::printf("FAIL: %s\n", what); ++failures; } }

// Plays one second of a 220 Hz sine at -18 dBFS RMS through the model at 48 kHz in blocks of 512; returns the output's RMS and the real-time factor
std::pair<double, double> play(nam::DSP& model) {
    const int rate = 48000, block = 512;
    model.Reset(rate, block);
    std::vector<float> in(block), out(block);
    double sum = 0;
    int n = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int done = 0; done < rate; done += block) {
        for (int i = 0; i < block; ++i) in[i] = static_cast<float>(std::sqrt(2.0) * std::pow(10.0, -18 / 20.0) * std::sin(2 * 3.14159265358979 * 220 * (done + i) / rate));
        float* ins[] { in.data() };
        float* outs[] { out.data() };
        model.process(ins, outs, block);
        for (float x : out) { if (!std::isfinite(x)) return { NAN, 0 }; sum += x * x; ++n; }
    }
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return { std::sqrt(sum / n), 1.0 / seconds };
}
std::string text(const std::filesystem::path& file) { std::ifstream in(file, std::ios::binary); std::stringstream s; s << in.rdbuf(); return s.str(); }
constexpr double PI = 3.14159265358979323846;
double rms(const std::vector<float>& x, size_t from = 0) { double s = 0; for (size_t i = from; i < x.size(); ++i) s += double(x[i]) * x[i]; return std::sqrt(s / double(x.size() - from)); }
double db(double x) { return 20 * std::log10(x); }
// the share of the signal's energy at hz (Goertzel over the whole buffer from `from`)
double share(const std::vector<float>& x, double hz, double rate, size_t from) {
    const double w = 2 * PI * hz / rate, c = 2 * std::cos(w);
    double s1 = 0, s2 = 0, total = 0;
    for (size_t i = from; i < x.size(); ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; total += double(x[i]) * x[i]; }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 2 * power / double(x.size() - from) / total;
}
std::vector<float> sine(double hz, double rmsDb, double rate, double seconds) {
    std::vector<float> x(static_cast<size_t>(rate * seconds));
    for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(std::sqrt(2.0) * std::pow(10.0, rmsDb / 20) * std::sin(2 * PI * hz * double(i) / rate));
    return x;
}
std::vector<float> through(btg::detail::NamRun& run, const std::vector<float>& in, int block = 256) {
    std::vector<float> out(in.size());
    for (size_t i = 0; i < in.size(); i += block) run.process(in.data() + i, out.data() + i, static_cast<int>(std::min<size_t>(block, in.size() - i)));
    return out;
}

// NamRun: the level rules, a text that is no model, the device at another rate than the model, the knobs, the measured levels
void namRun(const std::filesystem::path& dir) {
    using btg::detail::NamRun;
    check(std::abs(btg::detail::namInputGainDb(14.76) - (12 - 14.76)) < 1e-9 && btg::detail::namInputGainDb(std::nullopt) == 0, "namInputGainDb");
    std::string error;
    check(NamRun::make("{", 48000, 256, error) == nullptr && !error.empty(), "broken JSON is taken or gives no error");
    check(NamRun::make(R"({"architecture":"Nonsense","config":{},"weights":[]})", 48000, 256, error) == nullptr && !error.empty(), "an unknown architecture is taken");
    // a model whose rate is nonsense (a crash, or a latency the engine's dry line cannot hold): refused by both checks
    {
        const auto at = [&](double rate) { nlohmann::json j = nlohmann::json::parse(text(dir / "lstm.nam")); j["sample_rate"] = rate; return j.dump(); };
        std::string arch;
        const std::string lstm = at(2), fast = at(1e7);
        check(NamRun::make(lstm, 48000, 256, error) == nullptr && !btg::detail::namPlayable(lstm, arch), "a model at 2 Hz is taken");
        check(NamRun::make(fast, 48000, 256, error) == nullptr && !btg::detail::namPlayable(fast, arch), "a model at 10 MHz is taken");
    }
    // the latency at rates far from the model's is what the dry line needs: below 256 frames up to 192 kHz
    for (const double rate : { 22050.0, 96000.0, 192000.0 }) {
        const auto run = NamRun::make(text(dir / "lstm.nam"), rate, 256, error);
        check(run && run->latency() < 256, "a latency the engine's dry line cannot hold");
    }
    const std::string a2 = text(dir / "A2.nam");
    const auto at48 = NamRun::make(a2, 48000, 256, error), at44 = NamRun::make(a2, 44100, 256, error);
    check(at48 && at44, ("A2.nam does not load: " + error).c_str());
    if (!at48 || !at44) return;
    check(at48->latency() == 0 && at44->latency() > 0 && at44->latency() < 200, "latency: 0 at the model's rate, a little between resamplers");
    const auto out48 = through(*at48, sine(1000, -18, 48000, 1)), out44 = through(*at44, sine(1000, -18, 44100, 1));
    const double l48 = db(rms(out48, 4800)), l44 = db(rms(out44, 4410));
    std::printf("1 kHz at -18 dBFS RMS: %.2f dB at 48 kHz, %.2f dB at 44.1 kHz; at 1 kHz %.0f %% and %.0f %% of the energy\n", l48, l44,
                100 * share(out48, 1000, 48000, 4800), 100 * share(out44, 1000, 44100, 4410));
    check(std::abs(l48 - l44) < 0.5, "the level at 44.1 kHz differs from 48 kHz by 0.5 dB or more");
    check(share(out44, 1000, 44100, 4410) > 0.5 && share(out48, 1000, 48000, 4800) > 0.5, "the tone is not at 1 kHz (the resampling)");
    // gain +12 dB: more of the energy away from the tone (distortion); tone -6 dB: a 6 kHz tone quieter
    const auto distortion = [&](double gainDb) { at48->set(gainDb, {}); const auto y = through(*at48, sine(1000, -18, 48000, 1)); return 1 - share(y, 1000, 48000, 4800); };
    const double clean = distortion(0), driven = distortion(12);
    std::printf("distortion: %.1f %% at gain 0, %.1f %% at +12 dB\n", 100 * clean, 100 * driven);
    check(driven > clean, "gain +12 dB does not distort more");
    // the EQ: each band where it belongs (bass 120 Hz, mid 800 Hz, treble 2 kHz), measured through the model at a quiet level
    const auto band = [&](double hz, const btg::detail::AmpEq& eq) { at48->set(0, eq); return db(rms(through(*at48, sine(hz, -30, 48000, 0.5)), 2400)); };
    const double low = band(80, { 12, 0, 0 }) - band(80, {}), mid = band(800, { 0, -12, 0 }) - band(800, {}), high = band(6000, { 0, 0, -6 }) - band(6000, {});
    const double lowElsewhere = band(6000, { 12, 0, 0 }) - band(6000, {});
    std::printf("eq: bass +12 at 80 Hz %+.1f dB (at 6 kHz %+.1f), mid -12 at 800 Hz %+.1f dB, treble -6 at 6 kHz %+.1f dB\n", low, lowElsewhere, mid, high);
    check(low > 6 && std::abs(lowElsewhere) < 1.5 && mid < -6 && high < -3, "the EQ's bands do not act where they belong");
    at48->set(0, {});
    const double l0 = at48->levelDb(0), l24 = at48->levelDb(24);
    std::printf("levels: %.1f dB at gain 0, %.1f dB at +24\n", l0, l24);
    // the full size of an A2 model: another network, finite, another sound
    const auto full = NamRun::make(a2, 48000, 256, error, nullptr, true);
    check(full != nullptr, "A2 at full size does not load");
    if (full) {
        const auto big = through(*full, sine(1000, -18, 48000, 1)), small = through(*at48, sine(1000, -18, 48000, 1));
        double diff = 0;
        for (size_t i = 4800; i < big.size(); ++i) diff = std::max(diff, double(std::fabs(big[i] - small[i])));
        std::printf("A2 full against lite: %.1f dB RMS, largest difference %.3f\n", db(rms(big, 4800)), diff);
        check(std::isfinite(rms(big, 4800)) && diff > 1e-3, "A2 at full size plays as the small one");
    }
    check(std::isfinite(l0) && std::isfinite(l24) && l24 - l0 < 24, "the measured levels are not finite or do not saturate");
}

// the resampler alone: 44.1 kHz to 48 kHz and back gives the sine again, a little later
void resampler() {
    btg::detail::StreamResampler up, down;
    up.init(44100, 48000, 256);
    down.init(48000, 44100, 512);
    const auto x = sine(1000, -18, 44100, 0.5);
    std::vector<float> y, mid(600), back(256);
    for (size_t i = 0; i < x.size(); i += 256) {
        const int n = static_cast<int>(std::min<size_t>(256, x.size() - i));
        up.push(x.data() + i, n);
        const int m = up.available();
        up.pop(mid.data(), m);
        down.push(mid.data(), m);
        const int k = down.available();
        back.resize(k);
        down.pop(back.data(), k);
        y.insert(y.end(), back.begin(), back.end());
    }
    // the delay (to a hundredth of a frame) at which the output is the sine best, then what is left
    const double amp = std::sqrt(2.0) * std::pow(10.0, -18 / 20.0);
    double best = 1e9, lag = 0;
    for (double d = 0; d < 8; d += 0.01) {
        double e = 0;
        for (size_t i = 2000; i < 10000 && i < y.size(); ++i) e += std::pow(double(y[i]) - amp * std::sin(2 * PI * 1000 * (double(i) - d) / 44100), 2);
        if (e < best) { best = e; lag = d; }
    }
    const double err = db(std::sqrt(best / 8000)) - db(rms(x));
    std::printf("resampler 44.1 -> 48 -> 44.1 kHz: %.2f frames late, error %.1f dB below the signal\n", lag, -err);
    check(err < -40, "the resampled sine differs by more than -40 dB");
    check(lag >= 1 && lag <= 3, "the resamplers delay by other than about two frames");
}
} // namespace

int main() try {
    const std::filesystem::path dir = BTG_NAM_EXAMPLES;
    for (const char* name : { "A2.nam", "wavenet_a1_standard.nam", "lstm.nam" }) {
        auto model = nam::get_dsp(dir / name);
        check(model != nullptr, name);
        if (!model) continue;
        const auto [rms, speed] = play(*model);
        std::printf("%s: output %.1f dBFS RMS, %.0fx real time\n", name, 20 * std::log10(rms), speed);
        check(std::isfinite(rms) && rms > 1e-4, "the output is silent or not finite");
        if (auto* slim = dynamic_cast<nam::SlimmableModel*>(model.get())) {
            slim->SetSlimmableSize(0.0);
            const auto [liteRms, liteSpeed] = play(*model);
            std::printf("%s at its smallest size: output %.1f dBFS RMS, %.0fx real time\n", name, 20 * std::log10(liteRms), liteSpeed);
            check(std::isfinite(liteRms) && liteRms > 1e-4, "the smallest size is silent or not finite");
        }
    }
    namRun(dir);
    resampler();
    std::printf("nam: %d failures\n", failures);
    return failures ? 1 : 0;
} catch (const std::exception& e) {
    std::printf("FAIL: threw: %s\n", e.what());
    return 1;
}
