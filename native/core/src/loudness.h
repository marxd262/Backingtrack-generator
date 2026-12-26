#pragma once

// The ear's weighting of a level (ITU-R BS.1770, the K curve): a shelf that lifts what lies above about 1.5 kHz by 4 dB, and a high-pass that
// drops what lies below about 40 Hz. The filters are the standard's at 48 kHz, made for any rate by the bilinear transform. Not for the audio thread's hot path.

#include "sampler.h" // Biquad

#include <cmath>
#include <cstddef>

namespace btg::detail {

class KWeighting {
public:
    explicit KWeighting(double rate) {
        const double pi = 3.14159265358979323846;
        {
            const double k = std::tan(pi * 1681.974450955533 / rate), q = 0.7071752369554196, vh = std::pow(10.0, 3.999843853973347 / 20.0), vb = std::pow(vh, 0.4996667741545416);
            const double a0 = 1 + k / q + k * k;
            shelf_.b0 = (vh + vb * k / q + k * k) / a0;
            shelf_.b1 = 2 * (k * k - vh) / a0;
            shelf_.b2 = (vh - vb * k / q + k * k) / a0;
            shelf_.a1 = 2 * (k * k - 1) / a0;
            shelf_.a2 = (1 - k / q + k * k) / a0;
        }
        {
            const double k = std::tan(pi * 38.13547087602444 / rate), q = 0.5003270373238773, a0 = 1 + k / q + k * k;
            high_.b0 = 1; high_.b1 = -2; high_.b2 = 1;
            high_.a1 = 2 * (k * k - 1) / a0;
            high_.a2 = (1 - k / q + k * k) / a0;
        }
    }
    double process(double x) { return high_.process(shelf_.process(x)); }

private:
    Biquad shelf_, high_;
};

// the K-weighted level of `count` frames in dB (mean square; the filters start silent, the first `skip` frames only settle them)
inline double kLevelDb(const float* x, size_t count, double rate, size_t skip = 0) {
    KWeighting k(rate);
    double sum = 0;
    for (size_t i = 0; i < count; ++i) { const double y = k.process(x[i]); if (i >= skip) sum += y * y; }
    return 10 * std::log10(sum / static_cast<double>(count > skip ? count - skip : 1) + 1e-20);
}

} // namespace btg::detail
