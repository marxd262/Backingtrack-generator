#pragma once
// Shared by the models of the analysis (beat_model.cpp, note_model.cpp): both take the track at 22050 Hz.
#include <algorithm>
#include <cmath>
#include <vector>

namespace btg::detail {

constexpr int MODEL_RATE = 22050;

// Band-limited resampling with a windowed sinc (16 zero crossings to each side, Blackman window).
inline std::vector<float> resample(const float* in, size_t frames, double rate) {
    if (rate == MODEL_RATE) return std::vector<float>(in, in + frames);
    const double ratio = rate / MODEL_RATE;                       // input samples per output sample
    const double cutoff = 0.94 * std::min(1.0, 1.0 / ratio); // of the input's half rate
    const int half = static_cast<int>(std::ceil(16 / cutoff));
    const auto kernel = [&](double x) { // x in input samples from the centre
        const double a = 3.141592653589793 * cutoff * x, w = 3.141592653589793 * x / half;
        return cutoff * (std::fabs(a) < 1e-9 ? 1.0 : std::sin(a) / a) * (0.42 + 0.5 * std::cos(w) + 0.08 * std::cos(2 * w));
    };
    // The kernel in a table, 256 steps to the input sample, read with a straight line between the steps
    // (computing it per tap costs seconds on a long track).
    const int FINE = 256;
    std::vector<float> table(static_cast<size_t>(2 * half * FINE + 2));
    for (size_t j = 0; j < table.size(); ++j) table[j] = static_cast<float>(kernel(static_cast<double>(j) / FINE - half));
    std::vector<float> out(static_cast<size_t>(static_cast<double>(frames) / ratio));
    const long long total = static_cast<long long>(frames);
    for (size_t n = 0; n < out.size(); ++n) {
        const double centre = static_cast<double>(n) * ratio;
        const long long base = static_cast<long long>(centre);
        const double frac = centre - static_cast<double>(base);
        const double step = (1 - frac) * FINE;            // table position of tap k is (k - 1 + half) * FINE + step
        const size_t whole = static_cast<size_t>(step);
        const float part = static_cast<float>(step - static_cast<double>(whole));
        const long long first = std::max<long long>(-half + 1, -base), last = std::min<long long>(half, total - 1 - base);
        float sum = 0.0f;
        for (long long k = first; k <= last; ++k) {
            const float* at = table.data() + static_cast<size_t>(k - 1 + half) * FINE + whole;
            sum += in[base + k] * (at[0] + part * (at[1] - at[0]));
        }
        out[n] = sum;
    }
    return out;
}

} // namespace btg::detail
