// The convolver of the engine (design: .superpowers/sdd/2026-11-18-generator-port/phase-3-design.md, section 5). normalizationScale
// follows CalculateNormalizationScale of Chromium, third_party/blink/renderer/platform/audio/reverb.cc at 158.0.8127.18, under this notice:
/*
 * Copyright (C) 2010 Google Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 * 3.  Neither the name of Apple Computer, Inc. ("Apple") nor the names of
 *     its contributors may be used to endorse or promote products derived
 *     from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE AND ITS CONTRIBUTORS "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
#include "convolver.h"

#include "fft.h"
#include "simd.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <stdexcept>

namespace btg::detail {
namespace {
// sum += h * a, complex, over n bins (real arithmetic: GCC and Clang guard std::complex' product with a NaN check)
#if defined(BTG_X64)
BTG_AVX2 int addProductWide(float* yr, float* yi, const float* hr, const float* hi, const float* ar, const float* ai, int n) {
    int k = 0;
    for (; k + 8 <= n; k += 8) {
        const __m256 r = _mm256_loadu_ps(hr + k), i = _mm256_loadu_ps(hi + k), x = _mm256_loadu_ps(ar + k), y = _mm256_loadu_ps(ai + k);
        _mm256_storeu_ps(yr + k, _mm256_fnmadd_ps(i, y, _mm256_fmadd_ps(r, x, _mm256_loadu_ps(yr + k))));
        _mm256_storeu_ps(yi + k, _mm256_fmadd_ps(i, x, _mm256_fmadd_ps(r, y, _mm256_loadu_ps(yi + k))));
    }
    _mm256_zeroupper();
    return k;
}
#endif
void addProduct(float* yr, float* yi, const float* hr, const float* hi, const float* ar, const float* ai, int n) {
    int k = 0;
#if defined(BTG_X64)
    if (avx2) k = addProductWide(yr, yi, hr, hi, ar, ai, n);
#endif
    for (; k < n; ++k) {
        yr[k] += hr[k] * ar[k] - hi[k] * ai[k];
        yi[k] += hr[k] * ai[k] + hi[k] * ar[k];
    }
}
} // namespace

std::vector<std::vector<float>> noiseBuffer(Rng rng, double seconds, int channels, double decay, double sampleRate) {
    const size_t length = static_cast<size_t>(std::ceil(sampleRate * seconds));
    std::vector<std::vector<float>> out(static_cast<size_t>(channels), std::vector<float>(length));
    for (std::vector<float>& d : out)
        for (size_t i = 0; i < length; ++i) d[i] = static_cast<float>((rng.next() * 2 - 1) * std::exp((-decay * static_cast<double>(i)) / sampleRate));
    return out;
}

// The browser's level, also its fall with the sample rate (the power of the result goes with 1 / rate: 3 dB less at 96 than at 48 kHz).
// The web app is the reference: nothing compensates it (phase-3-rulings.md, ruling 3).
double normalizationScale(const std::vector<std::vector<float>>& response, double sampleRate) {
    const double kGainCalibration = -58, kGainCalibrationSampleRate = 44100, kMinPower = 0.000125;
    const size_t length = response.empty() ? 0 : response[0].size();
    double power = 0.0;
    for (const std::vector<float>& channel : response)
        for (const float x : channel) power += static_cast<double>(x) * x;
    power = std::sqrt(power / static_cast<double>(response.size() * length));
    if (!std::isfinite(power) || power < kMinPower) power = kMinPower;
    double scale = 1 / power;
    scale *= std::pow(10.0, kGainCalibration * 0.05);
    if (sampleRate != 0) scale *= kGainCalibrationSampleRate / sampleRate;
    if (response.size() == 4) scale *= 0.5;
    return scale;
}

std::vector<std::vector<float>> normalizedNoise(const std::string& label, double seconds, double decay, double sampleRate) {
    std::vector<std::vector<float>> response = noiseBuffer(Rng(1).fork(label), seconds, 2, decay, sampleRate);
    const double scale = normalizationScale(response, sampleRate);
    for (std::vector<float>& channel : response)
        for (float& x : channel) x = static_cast<float>(x * scale);
    return response;
}

std::vector<std::vector<float>> hallNoise(double seconds, double decay, double toneHz, double sampleRate) {
    const auto noise = [&](double length, double fall) { return noiseBuffer(Rng(1).fork("reverb"), length, 2, fall, sampleRate); };
    std::vector<std::vector<float>> response = noise(seconds, decay);
    const double scale = normalizationScale(seconds == 2 && decay == 3 ? response : noise(2, 3), sampleRate);
    const double keep = toneHz > 0 ? std::exp(-2 * std::numbers::pi * toneHz / sampleRate) : 0;
    for (std::vector<float>& channel : response) {
        double first = 0, second = 0;
        for (float& x : channel) {
            first = x * scale + keep * (first - x * scale);
            second = first + keep * (second - first);
            x = static_cast<float>(second);
        }
    }
    return response;
}

PairFft::PairFft(int n) : n_(n), wr_(static_cast<size_t>(n)), wi_(static_cast<size_t>(n)), tr_(static_cast<size_t>(n)), ti_(static_cast<size_t>(n)) {
    for (int k = 0; k < n; ++k) {
        const double at = -2 * 3.14159265358979323846 * k / n;
        wr_[static_cast<size_t>(k)] = static_cast<float>(std::cos(at));
        wi_[static_cast<size_t>(k)] = static_cast<float>(std::sin(at));
    }
}

void PairFft::forward(float* re, float* im) {
    const float *wr = wr_.data(), *wi = wi_.data();
    float *tr = tr_.data(), *ti = ti_.data();
    // the first two passes as one of four
    const int q = n_ / 4;
    for (int j = 0; j < q; ++j) {
        const float ar = re[j] + re[j + 2 * q], ai = im[j] + im[j + 2 * q], br = re[j] - re[j + 2 * q], bi = im[j] - im[j + 2 * q];
        const float cr = re[j + q] + re[j + 3 * q], ci = im[j + q] + im[j + 3 * q], dr = im[j + q] - im[j + 3 * q], di = re[j + 3 * q] - re[j + q]; // d: -i times it
        const auto put = [&](int at, float r, float i, int turn) { tr[at] = r * wr[turn] - i * wi[turn]; ti[at] = r * wi[turn] + i * wr[turn]; };
        tr[4 * j] = ar + cr;
        ti[4 * j] = ai + ci;
        put(4 * j + 1, br + dr, bi + di, j);
        put(4 * j + 2, ar - cr, ai - ci, 2 * j);
        put(4 * j + 3, br - dr, bi - di, 3 * j);
    }
    float *xr = tr, *xi = ti, *yr = re, *yi = im;
    for (int l = n_ / 8, m = 4; l >= 1; l /= 2, m *= 2) {
        for (int j = 0; j < l; ++j) {
            const float cr = wr[j * m], ci = wi[j * m]; // exp(-pi i j / l): l * m is n / 2
            const float *ar = xr + j * m, *ai = xi + j * m, *br = ar + l * m, *bi = ai + l * m;
            float *pr = yr + 2 * j * m, *pi = yi + 2 * j * m, *qr = pr + m, *qi = pi + m;
            for (int k = 0; k < m; ++k) {
                const float dr = ar[k] - br[k], di = ai[k] - bi[k];
                pr[k] = ar[k] + br[k];
                pi[k] = ai[k] + bi[k];
                qr[k] = dr * cr - di * ci;
                qi[k] = dr * ci + di * cr;
            }
        }
        std::swap(xr, yr);
        std::swap(xi, yi);
    }
    if (xr != re) {
        std::copy(xr, xr + n_, re);
        std::copy(xi, xi + n_, im);
    }
}

Convolver::Stage::Stage(const std::vector<std::vector<float>>& response, int blockSize, int end)
    : size(blockSize), partitions(end > blockSize ? (end - 1) / blockSize : 0), fft(2 * blockSize), re(static_cast<size_t>(2 * blockSize)), im(static_cast<size_t>(2 * blockSize)) {
    const size_t bins = static_cast<size_t>(size) + 1, spectra = static_cast<size_t>(partitions) * bins, n = static_cast<size_t>(2 * size);
    for (Channel& ch : channels) {
        ch.input.assign(n, 0.0f);
        ch.tail.assign(static_cast<size_t>(size), 0.0f);
        for (std::vector<float>* v : { &ch.kernelRe, &ch.kernelIm, &ch.ringRe, &ch.ringIm }) v->assign(spectra, 0.0f);
        ch.sumRe.assign(bins, 0.0f);
        ch.sumIm.assign(bins, 0.0f);
    }
    std::vector<std::complex<double>> work(n);
    for (int c = 0; c < 2; ++c)
        for (int p = 0; p < partitions; ++p) {
            std::fill(work.begin(), work.end(), 0.0);
            for (int k = 0; k < size && (p + 1) * size + k < end; ++k) work[static_cast<size_t>(k)] = response[static_cast<size_t>(c)][static_cast<size_t>((p + 1) * size + k)] / static_cast<double>(n); // the inverse's factor
            btg::fft(work);
            for (size_t k = 0; k < bins; ++k) {
                channels[c].kernelRe[static_cast<size_t>(p) * bins + k] = static_cast<float>(work[k].real());
                channels[c].kernelIm[static_cast<size_t>(p) * bins + k] = static_cast<float>(work[k].imag());
            }
        }
}

void Convolver::Stage::block() {
    if (partitions == 0) return;
    const int n = 2 * size, bins = size + 1;
    newest = newest + 1 == partitions ? 0 : newest + 1;
    std::copy(channels[0].input.begin(), channels[0].input.end(), re.begin()); // the last two blocks of both channels in one transform
    std::copy(channels[1].input.begin(), channels[1].input.end(), im.begin());
    fft.forward(re.data(), im.data());
    float* x[2][2];
    for (int c = 0; c < 2; ++c) { x[c][0] = channels[c].ringRe.data() + static_cast<size_t>(newest) * bins; x[c][1] = channels[c].ringIm.data() + static_cast<size_t>(newest) * bins; }
    for (int k = 0; k < bins; ++k) { // taken apart: the even part is the left channel's spectrum, the odd one i times the right one's
        const int m = (n - k) & (n - 1);
        x[0][0][k] = 0.5f * (re[k] + re[m]);
        x[0][1][k] = 0.5f * (im[k] - im[m]);
        x[1][0][k] = 0.5f * (im[k] + im[m]);
        x[1][1][k] = 0.5f * (re[m] - re[k]);
    }
    for (Channel& ch : channels) { // Y = the sum over p of H_p * X_{newest - p}
        std::fill(ch.sumRe.begin(), ch.sumRe.end(), 0.0f);
        std::fill(ch.sumIm.begin(), ch.sumIm.end(), 0.0f);
        for (int p = 0, slot = newest; p < partitions; ++p, slot = slot == 0 ? partitions - 1 : slot - 1) {
            const size_t h = static_cast<size_t>(p) * bins, a = static_cast<size_t>(slot) * bins;
            addProduct(ch.sumRe.data(), ch.sumIm.data(), ch.kernelRe.data() + h, ch.kernelIm.data() + h, ch.ringRe.data() + a, ch.ringIm.data() + a, bins);
        }
    }
    const float *lr = channels[0].sumRe.data(), *li = channels[0].sumIm.data(), *rr = channels[1].sumRe.data(), *ri = channels[1].sumIm.data();
    for (int k = 0; k < bins; ++k) { // left + i * right, over the whole circle
        re[k] = lr[k] - ri[k];
        im[k] = li[k] + rr[k];
    }
    for (int k = 1; k < size; ++k) {
        re[n - k] = lr[k] + ri[k];
        im[n - k] = rr[k] - li[k];
    }
    fft.inverse(re.data(), im.data());
    std::copy(re.begin() + size, re.end(), channels[0].tail.begin()); // the valid half: the next block's output
    std::copy(im.begin() + size, im.end(), channels[1].tail.begin());
    for (Channel& ch : channels) std::copy(ch.input.begin() + size, ch.input.end(), ch.input.begin());
}

void Convolver::Stage::reset() {
    for (Channel& ch : channels)
        for (std::vector<float>* v : { &ch.input, &ch.tail, &ch.ringRe, &ch.ringIm }) std::fill(v->begin(), v->end(), 0.0f);
    newest = 0;
}

// Overlap-save in two sizes behind a direct head: taps 0..SMALL-1 in the time domain, up to BLOCK in partitions of SMALL, the rest in partitions of BLOCK.
Convolver::Convolver(const std::vector<std::vector<float>>& response)
    : frames_(response.size() == 2 && response[1].size() == response[0].size() ? static_cast<int>(response[0].size()) : throw std::invalid_argument("Convolver: two channels of the same length")),
      small_(response, SMALL, std::min(frames_, BLOCK)), large_(response, BLOCK, frames_) {
    for (int c = 0; c < 2; ++c) head_[c].assign(response[static_cast<size_t>(c)].begin(), response[static_cast<size_t>(c)].begin() + std::min(frames_, SMALL));
}

void Convolver::process(const float* inLeft, const float* inRight, float* outLeft, float* outRight, int count) {
    const float* in[2] = { inLeft, inRight };
    float* out[2] = { outLeft, outRight };
    for (int done = 0; done < count;) {
        const int at = at_ % SMALL, run = std::min(count - done, SMALL - at);
        for (int c = 0; c < 2; ++c) {
            float* const x = small_.channels[c].input.data() + SMALL + at; // the block before it lies in front: the head's past
            std::copy(in[c] + done, in[c] + done + run, x);
            std::copy(in[c] + done, in[c] + done + run, large_.channels[c].input.data() + BLOCK + at_);
            float y[SMALL];
            const float *near = small_.channels[c].tail.data() + at, *far = large_.channels[c].tail.data() + at_;
            for (int i = 0; i < run; ++i) y[i] = near[i] + far[i];
            const std::vector<float>& h = head_[c];
            for (int k = 0; k < static_cast<int>(h.size()); ++k) {
                const float tap = h[static_cast<size_t>(k)];
                const float* const past = x - k;
                for (int i = 0; i < run; ++i) y[i] += tap * past[i];
            }
            std::copy(y, y + run, out[c] + done);
        }
        done += run;
        at_ += run;
        if (at_ % SMALL == 0) {
            if (small_.partitions > 0) small_.block();
            else for (Stage::Channel& ch : small_.channels) std::copy(ch.input.begin() + SMALL, ch.input.end(), ch.input.begin()); // the head's past
        }
        if (at_ == BLOCK) {
            at_ = 0;
            large_.block();
        }
    }
}

void Convolver::reset() {
    small_.reset();
    large_.reset();
    at_ = 0;
}

int Convolver::frames() const { return frames_; }
int Convolver::partitions() const { return large_.partitions; }

} // namespace btg::detail
