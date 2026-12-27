#include "amp_model.h"

#include <algorithm>
#include <cmath>

namespace btg::detail {

namespace {
constexpr double PI = 3.14159265358979323846;
double soft(double x, double k) { return x / std::pow(1.0 + std::pow(std::fabs(x), k), 1.0 / k); }
double slope(double x, double k) { return std::pow(1.0 + std::pow(std::fabs(x), k), -1.0 - 1.0 / k); } // soft'(x)
void takeCoefficients(Biquad& to, const Biquad& from) { to.b0 = from.b0; to.b1 = from.b1; to.b2 = from.b2; to.a1 = from.a1; to.a2 = from.a2; }
} // namespace

Biquad ampBiquad(const AmpFilter& f, double sr) {
    const double w0 = 2 * PI * std::clamp(f.hz, 1.0, 0.49 * sr) / sr, c = std::cos(w0), s = std::sin(w0);
    const double q = std::max(0.05, f.q), A = std::pow(10.0, f.gain / 40.0);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    if (f.type == "lp" || f.type == "hp") {
        const double alpha = s / (2 * q), lp = f.type == "lp";
        b0 = lp ? (1 - c) / 2 : (1 + c) / 2;
        b1 = lp ? 1 - c : -(1 + c);
        b2 = b0;
        a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha;
    } else if (f.type == "peak") {
        const double alpha = s / (2 * q);
        b0 = 1 + alpha * A; b1 = -2 * c; b2 = 1 - alpha * A;
        a0 = 1 + alpha / A; a1 = -2 * c; a2 = 1 - alpha / A;
    } else if (f.type == "lowshelf" || f.type == "highshelf") {
        const double alpha = s / 2 * std::sqrt(2.0), r = 2 * std::sqrt(A) * alpha;
        if (f.type == "lowshelf") {
            b0 = A * ((A + 1) - (A - 1) * c + r); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - r);
            a0 = (A + 1) + (A - 1) * c + r; a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - r;
        } else {
            b0 = A * ((A + 1) + (A - 1) * c + r); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - r);
            a0 = (A + 1) - (A - 1) * c + r; a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - r;
        }
    }
    Biquad q2;
    q2.b0 = b0 / a0; q2.b1 = b1 / a0; q2.b2 = b2 / a0; q2.a1 = a1 / a0; q2.a2 = a2 / a0;
    return q2;
}

AmpPreset makeAmpPreset(const AmpParams& p, double sampleRate) {
    AmpPreset a;
    // the curve over v in [−RANGE, RANGE] (the shaper's input [−1, 1] times RANGE): soft(v + bias) − soft(bias), divided by its slope at rest
    const double k = std::clamp(p.knee, 1.0, 30.0), b = p.bias, rest = soft(b, k), norm = slope(b, k);
    a.curve.resize(AmpPreset::POINTS);
    for (int i = 0; i < AmpPreset::POINTS; ++i) {
        const double v = AmpPreset::RANGE * (-1.0 + 2.0 * i / (AmpPreset::POINTS - 1));
        a.curve[static_cast<size_t>(i)] = static_cast<float>((soft(v + b, k) - rest) / norm);
    }
    a.preCount = static_cast<int>(std::min<size_t>(p.pre.size(), AmpPreset::MAX_FILTERS));
    a.postCount = static_cast<int>(std::min<size_t>(p.post.size(), AmpPreset::MAX_FILTERS));
    for (int i = 0; i < a.preCount; ++i) a.pre[i] = ampBiquad(p.pre[static_cast<size_t>(i)], sampleRate);
    for (int i = 0; i < a.postCount; ++i) a.post[i] = ampBiquad(p.post[static_cast<size_t>(i)], sampleRate);
    a.drive = std::pow(10.0, p.drive / 20.0);
    a.out = std::pow(10.0, p.out / 20.0);
    a.sagThreshold = std::pow(10.0, p.sagThreshold / 20.0);
    a.sagSlope = 1.0 - 1.0 / std::max(1.0, p.sagRatio);
    a.sagAttack = 1.0 - std::exp(-1.0 / (std::max(1e-4, p.sagAttack) * sampleRate));
    a.sagRelease = 1.0 - std::exp(-1.0 / (std::max(1e-4, p.sagRelease) * sampleRate));
    return a;
}

void AmpEqFilters::set(const AmpEq& eq, double sampleRate) {
    takeCoefficients(f[0], ampBiquad({ "lowshelf", 120.0, eq.bass, 0.707 }, sampleRate));
    takeCoefficients(f[1], ampBiquad({ "peak", 800.0, eq.mid, 0.7 }, sampleRate));
    takeCoefficients(f[2], ampBiquad({ "highshelf", 2000.0, eq.treble, 0.707 }, sampleRate));
}

void AmpRun::set(const AmpPreset* preset, double gainDb, const AmpEq& eq, double sampleRate) {
    if (preset != preset_) {
        const bool fresh = preset_ == nullptr;
        preset_ = preset;
        if (preset_ == nullptr) return;
        shaper_.setCurve(preset_->curve.data(), AmpPreset::POINTS, FACTOR, fresh);
        for (int i = 0; i < preset_->preCount; ++i) takeCoefficients(pre_[i], preset_->pre[i]);
        for (int i = 0; i < preset_->postCount; ++i) takeCoefficients(post_[i], preset_->post[i]);
    }
    if (preset_ == nullptr) return;
    const double g = std::pow(10.0, gainDb / 20.0);
    drive_ = preset_->drive * g;
    sagThreshold_ = preset_->sagThreshold / g; // the sag hears the same level the saturation does
    eq_.set(eq, sampleRate);
}

void AmpRun::reset() {
    env_ = 0.0;
    shaper_.reset();
    for (auto& f : pre_) f.x1 = f.x2 = f.y1 = f.y2 = 0.0;
    for (auto& f : post_) f.x1 = f.x2 = f.y1 = f.y2 = 0.0;
    eq_.reset();
}

void AmpRun::process(float* x, int n) {
    const AmpPreset& p = *preset_;
    for (int at = 0; at < n; ++at) {
        double v = x[at];
        for (int i = 0; i < p.preCount; ++i) v = pre_[i].process(v);
        if (p.sagSlope > 0.0) {
            const double a = std::fabs(v);
            env_ += (a > env_ ? p.sagAttack : p.sagRelease) * (a - env_);
            if (env_ > sagThreshold_) v *= std::pow(env_ / sagThreshold_, -p.sagSlope);
        }
        x[at] = static_cast<float>(v * drive_ / AmpPreset::RANGE);
    }
    // the drive into the curve and back: the curve's slope at rest is 1, so a quiet signal passes at its own level
    shaper_.process(x, n);
    for (int at = 0; at < n; ++at) {
        double v = x[at] / drive_;
        for (int i = 0; i < p.postCount; ++i) v = post_[i].process(v);
        v = eq_.process(v);
        x[at] = static_cast<float>(v * p.out);
    }
}

} // namespace btg::detail
