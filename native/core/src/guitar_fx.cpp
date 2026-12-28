/*
 * The oversampling of the wave shapers follows Chromium, third_party/blink/renderer/platform/audio/ at 158.0.8127.18:
 *   up_sampler.cc   (the 128-tap kernel, the even samples 64 frames late, the odd ones by convolution)
 *   down_sampler.cc (the half-band kernel of 256 taps with its odd terms, the 0.5 centre term, the odd samples one frame late)
 * Their notice (the same text in both):
 *
 * Copyright (C) 2013 Google Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *     * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *     * Neither the name of Google Inc. nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * The curve lookup, the 2x/4x cascade and its latency follow third_party/blink/renderer/modules/webaudio/wave_shaper_handler.cc, and the
 * approach of a gain to its target (one step per frame, in float) audio_param_handler.cc in the same directory, both at 158.0.8127.18.
 * Their notice (Chromium's LICENSE, with the copyright line of both files):
 *
 * Copyright 2022 The Chromium Authors
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *    * Redistributions of source code must retain the above copyright
 * notice, this list of conditions and the following disclaimer.
 *    * Redistributions in binary form must reproduce the above
 * copyright notice, this list of conditions and the following disclaimer
 * in the documentation and/or other materials provided with the
 * distribution.
 *    * Neither the name of Google LLC nor the names of its
 * contributors may be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * The filters' coefficients (SetLowpassParams, SetHighpassParams, SetPeakingParams: lowpassOf, highpassOf, peakingOf) and the filter step
 * (Biquad::step) follow platform/audio/biquad.cc; both stand in sampler.h, under the same notice at Biquad::step. Its notice:
 *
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
 *
 * The discrete time constant of an approach, 1 - exp(-1 / (rate * tc)), is DiscreteTimeConstantForSampleRate of platform/audio/audio_utilities.cc
 * (read at main, as for compressor.cpp). Its notice:
 *
 * Copyright (C) 2010, Google Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH
 * DAMAGE.
 *
 * Read only, nothing taken: direct_convolver.cc (Copyright (C) 2012 Intel Inc.) and simple_fft_convolver.cc, whose convolutions the
 * streaming FIRs below equal up to rounding; and (Task 20b) what wave_shaper_handler.cc and biquad_filter_handler.cc (Copyright 2022 The
 * Chromium Authors) do when their input's channel count changes, from which GuitarFx::process departs.
 */
#include "guitar_fx.h"
#include "simd.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace btg::detail {
namespace {

// guitar-fx.js: the creation fade (a start) and the lazy one (a first knob while playing), the bias, the ramps of the knobs
struct Fade { double delay, tc; };
constexpr Fade CREATE { 0.08, 0.008 }, LAZY { 0.15, 0.02 };
constexpr double BIAS_TC = 0.04, TC = 0.02, FUZZ_DRIVE_TC = 0.1;
constexpr float FUZZ_BIAS = 0.06f;
constexpr double Q_DB = 0.7; // filter(): Q 0.7 (dB for lowpass and highpass), the peaking's Q is 1.2 (linear)

struct Kernels { float up[Fir::K], down[Fir::K]; };

// up_sampler.cc MakeKernel(128): an ideal band-limited filter that samples between the source frames (offset -0.5), Blackman window
// (alpha 0.16), for the odd output frames. down_sampler.cc MakeReducedKernel(256): the half-band filter, the odd terms only.
const Kernels& kernels() {
    static const Kernels built = [] {
        Kernels k {};
        const double alpha = 0.16, a0 = 0.5 * (1.0 - alpha), a1 = 0.5, a2 = 0.5 * alpha, twoPi = 2 * std::numbers::pi;
        const int upSize = 128, downSize = 256;
        for (int i = 0; i < upSize; ++i) {
            const double s = std::numbers::pi * (i - upSize / 2 + 0.5), sinc = !s ? 1.0 : std::sin(s) / s;
            const double x = (i + 0.5) / upSize, window = a0 - a1 * std::cos(twoPi * x) + a2 * std::cos(twoPi * 2.0 * x);
            k.up[i] = static_cast<float>(sinc * window);
        }
        for (int i = 1; i < downSize; i += 2) {
            const double s = 0.5 * std::numbers::pi * (i - downSize / 2), sinc = (!s ? 1.0 : std::sin(s) / s) * 0.5;
            const double x = static_cast<double>(i) / downSize, window = a0 - a1 * std::cos(twoPi * x) + a2 * std::cos(twoPi * 2.0 * x);
            k.down[(i - 1) / 2] = static_cast<float>(sinc * window);
        }
        return k;
    }();
    return built;
}

// guitar-fx.js 7 to 19: 16385 points, x from -1 to 1, in double, stored as float
struct Curves { std::array<std::array<float, CURVE_POINTS>, 4> value; };
const Curves& curves() {
    static const Curves& built = *[] {
        static Curves c; // static storage: 256 KB is no stack object
        for (int i = 0; i < CURVE_POINTS; ++i) {
            const double x = (2.0 * i) / (CURVE_POINTS - 1) - 1;
            c.value[0][i] = static_cast<float>(std::tanh(2.5 * x));
            const double z = x / 0.1;
            c.value[1][i] = static_cast<float>(z / std::pow(1 + std::pow(std::fabs(z), 6), 1.0 / 6));
            const double f = std::tanh(6 * x);
            c.value[2][i] = static_cast<float>((f + 0.3 * f * f) / 1.3);
            c.value[3][i] = static_cast<float>(std::tanh(3 * x));
        }
        return &c;
    }();
    return built;
}

} // namespace

const float* guitarCurve(Curve c) { return curves().value[static_cast<size_t>(c)].data(); }

void Ramp::jump(float x) { value = target = last = x; idle = true; }

void Ramp::to(float x, double delaySeconds, double tc, double sampleRate, bool endsWithValue) {
    target = x;
    value = last;
    rate = sampleRate;
    delay = delaySeconds;
    const float timeConstant = static_cast<float>(tc); // the event's time constant is a float (ProcessSetTarget)
    tenTc = static_cast<double>(10.0f * timeConstant);  // kTimeConstantsToConverge * time_constant, in floats
    step = static_cast<float>(1 - std::exp(-1 / (sampleRate * timeConstant)));
    hold = static_cast<int>(std::ceil(delaySeconds * sampleRate));
    end = endsWithValue ? static_cast<int>(std::ceil((delaySeconds + 10 * tc) * sampleRate)) : 0;
    age = at = size = 0;
    idle = settled = false;
}

// The part of the SetTarget event that lies in one render quantum (ProcessSetTarget): from the quantum's start, or the event's, to the
// quantum's end, or the event's.
void Ramp::part() {
    constexpr float THRESHOLD = 4.539992976248485e-05f; // kSetTargetThreshold
    const int length = std::min(128 - (age & 127), end > 0 ? end - age : 128);
    size = length;
    at = 0;
    float v = value;
    // a quantum later: the next value of the approach. At the event's start the value is target + (value - target) * exp(-(its start - the
    // event's start) / tc), whose exponential is 1 here: the float difference is what rounds (it does not give `value` back for every pair)
    if (age != hold) v += (target - v) * step;
    else v = static_cast<float>(static_cast<double>(target) + static_cast<double>(v - target));
    // HasSetTargetConverged: 10 time constants have passed, or the value is within the threshold of the target
    const bool converged = static_cast<double>(age) / rate > delay + tenTc
        || (target == 0 ? std::fabs(v) < THRESHOLD : std::fabs(target - v) < THRESHOLD * std::fabs(v));
    if (converged) {
        std::fill(buf, buf + length, target);
        value = target;
        settled = end == 0; // later quanta would fill the target again: from the end of this buffer the ramp is idle, and `age` stops counting
        return;
    }
    // four frames at a time from the value at their start, v + delta·c0 .. c2, then v + delta·c3 (c1 to c3 expand the recursion), then the rest one by one
    const float c0 = step, c1 = c0 * (2 - c0), c2 = c0 * ((c0 - 3) * c0 + 3), c3 = c0 * (c0 * ((4 - c0) * c0 - 6) + 4);
    int k = 0;
    for (; k + 4 <= length; k += 4) {
        const float delta = target - v;
        buf[k] = v;
        buf[k + 1] = v + delta * c0;
        buf[k + 2] = v + delta * c1;
        buf[k + 3] = v + delta * c2;
        v += delta * c3;
    }
    for (; k < length; ++k) {
        buf[k] = v;
        v += (target - v) * c0;
    }
    value = buf[length - 1];
}

float Ramp::advance() {
    float out;
    if (age < hold) out = value; // setValueAtTime(param.value, now): held
    else if (end > 0 && age >= end) { // setValueAtTime(x, now + delay + 10 tc)
        value = last = target;
        idle = true;
        return target;
    } else {
        if (at >= size) part();
        out = buf[at++];
    }
    ++age;
    last = out;
    if (settled && at >= size) idle = true; // last is the target; next() returns it from here, bit for bit what the next quanta would fill
    return out;
}

void Fir::reset() { std::fill(std::begin(line), std::end(line), 0.0f); }

namespace {
#if defined(BTG_X64)
// The outputs of 64 frames side by side, then of 8; the frames it did, the rest is the loop's below. x: the first frame's input, its past in front of it.
BTG_AVX2 int firWide(const float* kernel, const float* x, float* y, int n) {
    int i = 0;
    for (; i + 64 <= n; i += 64) {
        __m256 a = _mm256_setzero_ps(), b = a, c = a, d = a, e = a, f = a, g = a, h = a;
        for (int j = Fir::K - 1; j >= 0; --j) { // no FMA: the same bits as the loop below
            const __m256 k = _mm256_broadcast_ss(kernel + j);
            const float* const from = x + i - j;
            a = _mm256_add_ps(a, _mm256_mul_ps(k, _mm256_loadu_ps(from)));
            b = _mm256_add_ps(b, _mm256_mul_ps(k, _mm256_loadu_ps(from + 8)));
            c = _mm256_add_ps(c, _mm256_mul_ps(k, _mm256_loadu_ps(from + 16)));
            d = _mm256_add_ps(d, _mm256_mul_ps(k, _mm256_loadu_ps(from + 24)));
            e = _mm256_add_ps(e, _mm256_mul_ps(k, _mm256_loadu_ps(from + 32)));
            f = _mm256_add_ps(f, _mm256_mul_ps(k, _mm256_loadu_ps(from + 40)));
            g = _mm256_add_ps(g, _mm256_mul_ps(k, _mm256_loadu_ps(from + 48)));
            h = _mm256_add_ps(h, _mm256_mul_ps(k, _mm256_loadu_ps(from + 56)));
        }
        const __m256 sums[] = { a, b, c, d, e, f, g, h };
        for (int r = 0; r < 8; ++r) _mm256_storeu_ps(y + i + 8 * r, sums[r]);
    }
    for (; i + 8 <= n; i += 8) {
        __m256 a = _mm256_setzero_ps();
        for (int j = Fir::K - 1; j >= 0; --j) a = _mm256_add_ps(a, _mm256_mul_ps(_mm256_broadcast_ss(kernel + j), _mm256_loadu_ps(x + i - j)));
        _mm256_storeu_ps(y + i, a);
    }
    _mm256_zeroupper();
    return i;
}
#endif
} // namespace

void Fir::run(float* y, int n) {
    int i = 0;
#if defined(BTG_X64)
    if (avx2) i = firWide(kernel, entry(), y, n);
#endif
    if (i < n) {
        float sum[RUN] = {}; // of its own: the compiler sees that nothing else lies there
        for (int j = K - 1; j >= 0; --j) {
            const float tap = kernel[j];
            const float* const from = entry() - j;
            for (int at = i; at < n; ++at) sum[at] += tap * from[at];
        }
        std::copy(sum + i, sum + n, y + i);
    }
    std::copy(line + n, line + n + K, line);
}

void Up::prepare() { fir.kernel = kernels().up; }
void Up::run(const float* x, float* y, int n) {
    float odd[Fir::RUN];
    std::copy(x, x + n, fir.entry());
    for (int i = 0; i < n; ++i) y[2 * i] = fir.entry()[i - 64];
    fir.run(odd, n);
    for (int i = 0; i < n; ++i) y[2 * i + 1] = odd[i];
}

void Down::prepare() { fir.kernel = kernels().down; }
void Down::reset() { fir.reset(); std::fill(std::begin(even), std::end(even), 0.0f); odd = 0.0f; }
void Down::run(const float* x, float* y, int n) {
    float* const in = fir.entry(); // the odd samples one frame late, as the reduced kernel's shift
    in[0] = odd;
    for (int i = 1; i < n; ++i) in[i] = x[2 * i - 1];
    odd = x[2 * n - 1];
    for (int i = 0; i < n; ++i) even[64 + i] = x[2 * i];
    fir.run(y, n);
    for (int i = 0; i < n; ++i) y[i] += 0.5f * even[i]; // the centre term: the even sample 128 stream frames (64 of ours) back
    std::copy(even + n, even + n + 64, even);
}

void Shaper::prepare(const float* curve, int points, int factor) {
    curve_ = curve;
    points_ = points;
    factor_ = factor;
    scale_ = static_cast<float>(0.5 * (points - 1));
    up1_.prepare(); up2_.prepare(); down1_.prepare(); down2_.prepare();
    reset();
}

void Shaper::reset() { up1_.reset(); up2_.reset(); down1_.reset(); down2_.reset(); }

void Shaper::setCurve(const float* curve, int points, int factor, bool fresh) {
    if (fresh) { prepare(curve, points, factor); return; }
    curve_ = curve;
    points_ = points;
    factor_ = factor;
    scale_ = static_cast<float>(0.5 * (points - 1));
}

int Shaper::latency(int factor) { return factor == 2 ? 128 : 192; }

// WaveShaperHandler::WaveShaperCurveValues, the x86 path, all in float: the index, its clamped neighbour, the interpolation
void Shaper::shape(float* x, int n) const {
    const float top = static_cast<float>(points_ - 1);
    const int max = points_ - 1;
    for (int i = 0; i < n; ++i) {
        float v = (x[i] + 1.0f) * scale_;
        if (!(v > 0.0f)) v = 0.0f; // also a NaN
        else if (v > top) v = top;
        const int i1 = std::min(static_cast<int>(v), max), i2 = std::min(i1 + 1, max);
        const float f = v - static_cast<float>(i1), v1 = curve_[i1], v2 = curve_[i2];
        x[i] = f * (v2 - v1) + v1;
    }
}

void Shaper::process(float* x, int n) {
    float two[2 * RUN], four[4 * RUN];
    for (; n > 0; x += RUN, n -= RUN) {
        const int run = std::min(n, RUN);
        up1_.run(x, two, run);
        if (factor_ == 2) shape(two, 2 * run);
        else {
            up2_.run(two, four, 2 * run);
            shape(four, 4 * run);
            down2_.run(four, two, 2 * run);
        }
        down1_.run(two, x, run);
    }
}

void GuitarFx::prepare(Engine::Layer layer, double sampleRate) {
    const LayerFx& p = layerFx(layer);
    rate_ = sampleRate;
    ref_ = static_cast<float>(p.ref);
    invRef_ = static_cast<float>(1 / p.ref);
    Channel& c = channel_[0];
    c.soft.prepare(guitarCurve(Curve::soft), CURVE_POINTS, 2);
    c.hard.prepare(guitarCurve(Curve::hard), CURVE_POINTS, 4);
    c.fuzz.prepare(guitarCurve(Curve::fuzz), CURVE_POINTS, 4);
    c.muff.prepare(guitarCurve(Curve::muff), CURVE_POINTS, 2);
    // every AudioParam value is a float first
    const auto f = [](double v) { return static_cast<double>(static_cast<float>(v)); };
    const double q = f(Q_DB);
    c.filter[odHp] = highpassOf(f(720), q, sampleRate);
    c.filter[odLp] = lowpassOf(f(3500), q, sampleRate);
    c.filter[distHp] = highpassOf(f(p.distHp), q, sampleRate);
    c.filter[distLp1] = lowpassOf(f(6000), q, sampleRate);
    c.filter[distLp2] = lowpassOf(f(4500), q, sampleRate);
    c.filter[fuzzHp] = highpassOf(f(35), q, sampleRate);
    c.filter[toneLp] = lowpassOf(f(p.toneHz), q, sampleRate);
    c.filter[toneHp] = highpassOf(f(p.toneHz), q, sampleRate);
    c.filter[cabHp] = highpassOf(f(p.cabHp), q, sampleRate);
    c.filter[cabPeak] = peakingOf(f(p.cabPeakHz), f(1.2), f(p.cabPeakDb), sampleRate);
    c.filter[cabLp1] = lowpassOf(f(p.cabLp), q, sampleRate);
    c.filter[cabLp2] = lowpassOf(f(p.cabLp * 1.2), q, sampleRate);
    channel_[1] = c; // the same shapers and coefficients
    reset();
}

void GuitarFx::reset() {
    built_ = stereo_ = false;
    for (Ramp* r : { &dry_, &wetOut_, &cabDry_, &cabWet_, &bias_, &fuzzIn_, &od_.bypass, &od_.wet, &od_.drive, &od_.makeup, &dist_.bypass, &dist_.wet, &dist_.drive,
                     &dist_.makeup, &fuzz_.bypass, &fuzz_.wet, &fuzz_.drive, &fuzz_.makeup }) r->jump(0.0f);
    dry_.jump(1.0f);
    for (Channel& c : channel_) {
        for (Biquad& b : c.filter) b.x1 = b.x2 = b.y1 = b.y2 = 0.0;
        c.soft.reset(); c.hard.reset(); c.fuzz.reset(); c.muff.reset();
    }
}

void GuitarFx::set(const FxChainParams& p, bool atStart) {
    bool immediate = atStart;
    Fade fade { 0.0, TC };
    if (!built_) {
        if (!p.active) return;
        // build(): the nodes' first values; the chain itself fades in after a delay (the first 80 ms or 150 ms are the dry path)
        for (Stage* s : { &od_, &dist_, &fuzz_ }) { s->bypass.jump(1.0f); s->wet.jump(0.0f); s->drive.jump(1.0f); s->makeup.jump(1.0f); }
        wetOut_.jump(0.0f);
        fuzzIn_.jump(1.0f);
        cabDry_.jump(1.0f);
        cabWet_.jump(0.0f);
        bias_.jump(0.0f);
        // ConstantSource offset, setTargetAtTime from the build; no setValueAtTime ends it (Chromium's convergence test does, at a quantum's start)
        bias_.to(FUZZ_BIAS, 0.0, BIAS_TC, rate_, false);
        built_ = true;
        fade = atStart ? CREATE : LAZY;
        immediate = true;
    }
    const auto to = [&](Ramp& r, double value, Fade by = { 0.0, TC }) {
        const float v = static_cast<float>(value);
        if (immediate && by.delay == 0.0) r.jump(v);
        else r.to(v, by.delay, by.tc, rate_);
    };
    to(dry_, p.active ? 0 : 1, fade);
    to(wetOut_, p.active ? 1 : 0, fade);
    const FxStage* values[3] = { &p.od, &p.dist, &p.fuzz };
    Stage* stages[3] = { &od_, &dist_, &fuzz_ };
    for (int i = 0; i < 3; ++i) {
        to(stages[i]->bypass, 1 - values[i]->mix);
        to(stages[i]->wet, values[i]->mix);
        to(stages[i]->drive, values[i]->drive, i == 2 ? Fade { 0.0, FUZZ_DRIVE_TC } : Fade { 0.0, TC });
        to(stages[i]->makeup, values[i]->makeup);
    }
    to(fuzzIn_, p.fuzzInput);
    to(cabDry_, 1 - p.cab);
    to(cabWet_, p.cab);
}

void GuitarFx::process(float* left, float* right, int count, bool stereo) {
    if (!built_) return;
    // The turn to two channels: the right channel goes on from the left one's states. Here the core departs from Chromium, whose
    // WaveShaperNodes and BiquadFilterNodes start empty in both channels when their input becomes stereo (wave_shaper_handler.cc 400 to 423,
    // biquad_filter_handler.cc 377 to 400): under a ringing distortion that is a step (phase 5 ruling 4).
    if (stereo && !stereo_) {
        channel_[1] = channel_[0];
        stereo_ = true;
    }
    float* const x[2] = { left, right };
    const int channels = stereo ? 2 : 1;
    for (int done = 0; done < count; done += RUN) {
        const int n = std::min(RUN, count - done);
        StageGains od, dist, fuzz;
        float fuzzIn[RUN], bias[RUN], cabDry[RUN], cabWet[RUN], wetOut[RUN], dry[RUN];
        od.run(od_, n);
        dist.run(dist_, n);
        fuzz.run(fuzz_, n);
        fuzzIn_.run(fuzzIn, n);
        bias_.run(bias, n);
        cabDry_.run(cabDry, n);
        cabWet_.run(cabWet, n);
        wetOut_.run(wetOut, n);
        dry_.run(dry, n);
        for (int c = 0; c < channels; ++c) {
            Channel& ch = channel_[c];
            Biquad* const f = ch.filter;
            float* const io = x[c] + done;
            float past[RUN], driven[RUN]; // beside the stage at work, through it
            for (int i = 0; i < n; ++i) { // overdrive: the highpassed copy driven and added to the signal, soft clipping at 2x, lowpass
                const float s = io[i] * ref_; // the input node (gain 1), then `scaled`
                past[i] = s * od.bypass[i];
                const float odDriven = f[odHp].step(s) * od.drive[i];
                driven[i] = s + odDriven;
            }
            ch.soft.process(driven, n);
            for (int i = 0; i < n; ++i) { // distortion: highpass, drive, lowpass, hard clipping at 4x, lowpass
                const float odOut = past[i] + (f[odLp].step(driven[i]) * od.makeup[i]) * od.wet[i];
                past[i] = odOut * dist.bypass[i];
                const float distDriven = f[distHp].step(odOut) * dist.drive[i];
                driven[i] = f[distLp1].step(distDriven);
            }
            ch.hard.process(driven, n);
            // fuzz: its input gain (fuzzIn), the bias in front of the drive (a mono source, in both channels), the Fuzz Face curve at 4x,
            // highpass, 1.5, the Big Muff curve at 2x, the tone's two branches
            for (int i = 0; i < n; ++i) {
                const float distOut = past[i] + (f[distLp2].step(driven[i]) * dist.makeup[i]) * dist.wet[i];
                past[i] = distOut * fuzz.bypass[i];
                driven[i] = (distOut * fuzzIn[i] + bias[i]) * fuzz.drive[i];
            }
            ch.fuzz.process(driven, n);
            for (int i = 0; i < n; ++i) driven[i] = f[fuzzHp].step(driven[i]) * 1.5f;
            ch.muff.process(driven, n);
            for (int i = 0; i < n; ++i) {
                const float muff = driven[i];
                const float tone = f[toneLp].step(muff) * 0.7f + f[toneHp].step(muff) * 0.6f;
                const float fuzzOut = past[i] + (tone * fuzz.makeup[i]) * fuzz.wet[i];
                // cabinet: highpass, bell, two lowpasses; the dry part of the cabinet stage beside it; then 1 / ref and the chain's output gain
                const float cabDried = fuzzOut * cabDry[i];
                const float cabbed = f[cabLp2].step(f[cabLp1].step(f[cabPeak].step(f[cabHp].step(fuzzOut)))) * cabWet[i];
                const float wet = ((cabDried + cabbed) * invRef_) * wetOut[i];
                io[i] = io[i] * dry[i] + wet;
            }
        }
    }
}

} // namespace btg::detail
