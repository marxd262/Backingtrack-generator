#include "tape.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace btg::detail {
namespace {

// The wobble: two slow waves that never meet again soon, and a little flutter. Its depth in cents with the knob at 1; the player's guitar does not wobble along, so the
// start value of a style (0.25) has to stay within 6 cents and the whole way within 25.
constexpr double DEPTH = 23;
constexpr struct { double hz, share; } WAVES[] = { { 0.55, 0.6 }, { 0.31, 0.3 }, { 7, 0.1 } };
constexpr int GRID = 32; // frames between two values of the wobble, straight between them
constexpr double LONGEST = 0.02; // seconds of delay, twice what the waves add up to
constexpr double CATCH_UP = 0.05, FADE = 0.02;
constexpr double GLIDE = 0.2; // seconds: the tape's knob, slow because a delay that comes at once bends the pitch
constexpr double SETTLED = 1e-4;
constexpr double BUTTERWORTH = -3.0103; // dB

double gain(double db) { return std::pow(10.0, db / 20); }

} // namespace

TapeParams tapeParams(const MasterTimbre& t) { return { t.tape, t.crackle }; }

void Tape::prepare(double sampleRate) {
    sr_ = sampleRate;
    for (ModDelay& d : delay_) d.prepare(LONGEST, sampleRate);
    tape_ = crackle_ = 0;
    clear();
    start();
}

void Tape::clear() {
    for (ModDelay& d : delay_) d.reset();
    for (Biquad& f : low_) f.x1 = f.x2 = f.y1 = f.y2 = 0;
    applied_ = lag_ = 0;
    hiss_[0] = hiss_[1] = pop_ = 0;
    fresh_ = true; // the next song's knobs stand at once, they do not glide in from the last one's
    lowSet_ = -1;  // the sample rate may be another one
}

void Tape::start() {
    lag_ = applied_; // the wobble itself starts at 0
    lagStep_ = lag_ / (CATCH_UP * sr_);
    frame_ = 0;
    from_ = 0;
    to_ = wobble(GRID);
    seed_ = 0x9E3779B9u;
    fade_ = 0;
    pop_ = 0;
    untilPop_ = 0;
}

double Tape::wobble(int64_t frame) const {
    double sum = 0;
    for (const auto& [hz, share] : WAVES) {
        const double w = 2 * std::numbers::pi * hz; // a wave of c cents is a delay that moves by c * ln 2 / 1200 / w
        sum += DEPTH * share * std::numbers::ln2 / 1200 / w * (1 - std::cos(w * static_cast<double>(frame) / sr_));
    }
    return sum;
}

float Tape::noise() {
    seed_ ^= seed_ << 13;
    seed_ ^= seed_ >> 17;
    seed_ ^= seed_ << 5;
    return static_cast<float>(static_cast<int32_t>(seed_)) / 2147483648.0f;
}

void Tape::nextPop() {
    const auto chance = [&] { return 0.5 * (1.0 + noise()); };
    untilPop_ = 1 + static_cast<int64_t>(-std::log(std::max(chance(), 1e-6)) / (2 + 10 * crackle_) * sr_);
    pop_ = gain(-20 * chance()); // under the loudest
    popFall_ = std::exp(-5 / ((0.0002 + 0.0018 * chance()) * sr_));
    const double side = noise();
    popSide_[0] = side < 0 ? 1 : 0.3;
    popSide_[1] = side < 0 ? 0.3 : 1;
}

void Tape::addCrackle(float* left, float* right, int count, double target, bool sounding) {
    const double glide = 1 - std::exp(-1 / (FADE * sr_)), fall = 1 / (FADE * sr_), soft = 1 - std::exp(-2 * std::numbers::pi * 3000 / sr_); // no sharp hiss
    float* out[2] = { left, right };
    double set = -1, hiss = 0, pops = 0;
    for (int i = 0; i < count; ++i) {
        crackle_ += glide * (target - crackle_);
        if (std::fabs(crackle_ - target) < SETTLED) crackle_ = target;
        fade_ = std::clamp(fade_ + (sounding ? fall : -fall), 0.0, 1.0);
        if (crackle_ <= 0 || fade_ <= 0) continue;
        if (crackle_ != set) {
            set = crackle_;
            const double in = std::min(1.0, set / 0.05);
            hiss = in * gain(-75 + 30 * set) * 3.6; // 3.6: what the uniform noise and its lowpass lose
            pops = in * gain(-45 + 30 * set);
        }
        if (--untilPop_ <= 0) nextPop();
        const double burst = pop_ > 1e-4 ? pop_ * noise() : 0;
        pop_ *= popFall_;
        for (int c = 0; c < 2; ++c) {
            hiss_[c] += soft * (noise() - hiss_[c]);
            out[c][i] += static_cast<float>(fade_ * (hiss * hiss_[c] + pops * popSide_[c] * burst));
        }
    }
}

void Tape::process(float* left, float* right, int count, const TapeParams& target, bool sounding) {
    if (fresh_) { // nothing sounded before that could click
        tape_ = target.tape;
        crackle_ = target.crackle;
        fresh_ = false;
    }
    if (target.crackle > 0 || crackle_ > 0) addCrackle(left, right, count, target.crackle, sounding);
    if (target.tape <= 0 && tape_ <= 0 && lag_ <= 0) { // off; the clock goes on, so that the wobble does not depend on when the knob was turned
        frame_ += count;
        applied_ = 0;
        lowSet_ = -1;
        return;
    }
    float* channel[2] = { left, right };
    if (lowSet_ < 0) { // on again: what the delays and the filters hold is old
        for (ModDelay& d : delay_) d.reset();
        for (int c = 0; c < 2; ++c) low_[c] = {};
        from_ = wobble(frame_ / GRID * GRID);
        to_ = wobble((frame_ / GRID + 1) * GRID);
    }
    const double glide = 1 - std::exp(-1 / (GLIDE * sr_));
    double mix = 0, drive = 0;
    const auto set = [&] {
        mix = std::min(1.0, tape_ / 0.05);
        drive = 1.2 * tape_;
        if (std::fabs(tape_ - lowSet_) < SETTLED && lowSet_ >= 0) return;
        const Biquad f = lowpass(std::min(4000 * std::pow(5.0, (1 - tape_) * (1 - tape_)), 0.45 * sr_), BUTTERWORTH, sr_);
        for (Biquad& b : low_) { b.b0 = f.b0; b.b1 = f.b1; b.b2 = f.b2; b.a1 = f.a1; b.a2 = f.a2; }
        lowSet_ = tape_;
    };
    set();
    for (int i = 0; i < count; ++i) {
        if (tape_ != target.tape) {
            tape_ += glide * (target.tape - tape_);
            if (std::fabs(tape_ - target.tape) < SETTLED) tape_ = target.tape;
            set();
        }
        const int at = static_cast<int>(frame_ % GRID);
        if (at == 0) { from_ = wobble(frame_); to_ = wobble(frame_ + GRID); }
        ++frame_;
        lag_ = std::max(0.0, lag_ - lagStep_);
        applied_ = tape_ * (from_ + (to_ - from_) * at / GRID) + lag_;
        for (int c = 0; c < 2; ++c) {
            const double x = delay_[c].process(channel[c][i], static_cast<float>(applied_));
            const double y = x + mix * (low_[c].process(x) - x);
            channel[c][i] = static_cast<float>(drive > 0 ? std::tanh(drive * y) / drive : y);
        }
    }
}

} // namespace btg::detail
