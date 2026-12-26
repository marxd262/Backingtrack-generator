#include "amp_probe.h"

#include "amp_model.h"
#include "loudness.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>

namespace btg::detail {

std::vector<float> ampProbe(double rate, bool bass) {
    constexpr double PI = 3.14159265358979323846;
    const int count = static_cast<int>(rate * 2), slot = static_cast<int>(rate / 4);
    static const double GUITAR[] { 164.8, 220.0, 146.8, 196.0, 246.9, 110.0, 329.6, 185.0 }, BASS[] { 82.4, 110.0, 146.8, 196.0, 246.9, 329.6, 220.0, 164.8 };
    static const double CHORD[] { 1.0, 1.26, 1.5 };
    std::vector<double> x(static_cast<size_t>(count));
    uint32_t noise = 1; // the harmonics' phases
    for (int note = 0; note * slot < count; ++note)
        for (int voice = 0; voice < (bass ? 1 : 3); ++voice) {
            const double root = (bass ? BASS : GUITAR)[note % 8] * CHORD[voice];
            for (int h = 1; bass ? h <= 6 : h * root < std::min(10000.0, rate * 0.45); ++h) {
                noise = noise * 1664525u + 1013904223u;
                const double hz = h * root, phase = bass ? 0.0 : noise * (2 * PI / 4294967296.0), decay = bass ? 0.3 : 0.3 / (1 + hz / 3000);
                const double level = bass ? 1.0 / h : 1 / std::sqrt(1 + std::pow(250 / hz, 2)) / (1 + std::pow(hz / 900, 2));
                std::complex<double> tone = std::polar(level, phase);
                const std::complex<double> step = std::polar(std::exp(-1 / (decay * rate)), 2 * PI * hz / rate);
                for (int i = 0; i < slot && note * slot + i < count; ++i, tone *= step) x[static_cast<size_t>(note * slot + i)] += tone.imag() * (bass ? 1.0 : std::min(1.0, i / (0.002 * rate)));
            }
        }
    double sum = 0;
    for (const double v : x) sum += v * v;
    const double scale = std::pow(10.0, AMP_PROBE_DB / 20) / std::sqrt(sum / count);
    std::vector<float> out(x.size());
    std::transform(x.begin(), x.end(), out.begin(), [&](double v) { return static_cast<float>(v * scale); });
    return out;
}

std::pair<double, std::vector<std::pair<double, double>>> ampPresetMakeup(const AmpEntry& amp) {
    constexpr double RATE = 48000;
    const std::vector<float> x = ampProbe(RATE);
    const double dry = kLevelDb(x.data(), x.size(), RATE);
    const AmpPreset preset = makeAmpPreset(amp.params, RATE);
    const auto makeup = [&](double moreDb) { // the gain turned is the level turned: only their sum reaches the curve (AmpRun keeps the quiet level)
        AmpRun run;
        run.set(&preset, amp.gain + moreDb, {}, RATE);
        std::vector<float> y(x.size());
        std::transform(x.begin(), x.end(), y.begin(), [&](float v) { return run.process(v); });
        return dry - kLevelDb(y.data(), y.size(), RATE);
    };
    const double level = makeup(0);
    std::vector<std::pair<double, double>> more;
    for (double dB = -36; dB <= 24; dB += 6) more.emplace_back(dB, dB == 0 ? 0.0 : makeup(dB) - level);
    return { level, more };
}

double ampMakeupDb(const AmpEntry& amp, double voiceDb, double gainDb) { return amp.level + ampGainLevel(amp, voiceDb - AMP_PROBE_DB + gainDb); }

} // namespace btg::detail
