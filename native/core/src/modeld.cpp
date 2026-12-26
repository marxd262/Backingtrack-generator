// The Model D style synth block (modeld.h). Written from the published methods, no code taken from elsewhere:
//   oscillators: PolyBLEP for jumps and its integral (PolyBLAMP) for corners (Välimäki et al., "Antialiasing oscillators in subtractive
//   synthesis", IEEE SPM 2007), all at four times the output rate; the filter: a four-pole ladder of topology-preserving one-poles with the
//   feedback solved for the linear loop (Zavalishin, "The Art of VA Filter Design") and a tanh where the ladder takes its input, so that
//   it saturates like the transistor ladder and sings on its cutoff when the feedback passes 4; a windowed-sinc FIR (Kaiser) brings the
//   sound back to the output rate.
#include "modeld.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace btg::detail {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr int TAPS = 32 * ModelD::OVERSAMPLE - 1; // the decimator: a lowpass at the output's Nyquist
constexpr double SMOOTH_SEC = 0.005;  // continuous values glide over about this
constexpr double DUCK_SEC = 0.0025;   // a switch: down this long, then up this long
constexpr double ATTACK_TOP = 1.3;    // the attack charges towards this and stops at 1 (the contour of the Model D charges past its top)
constexpr double OUT_GAIN = 0.5;
constexpr double WIDE = 0.3, NARROW = 0.12; // pulse widths
constexpr double STRIKE_SEC = 0.03;   // setPoly: a chord's tones start within this
constexpr double POLY_IN = 0.18;      // setPoly: the mixer into the drive and the ladder, made up for behind it: four tones in one saturating filter growl (-19 dB beside their partials at 0.35, -26 dB here); lower and a singing filter gets louder than the chord

double polyBlep(double t, double dt) { // the step's residual at phase t (0..1) for a jump at 0, per unit jump of 2
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}
double polyBlamp(double t, double dt) { // the ramp's residual (the integral of the step's), per unit change of slope per sample
    if (t < dt) { const double x = 1.0 - t / dt; return x * x * x / 3.0; }
    if (t > 1.0 - dt) { const double x = 1.0 + (t - 1.0) / dt; return x * x * x / 3.0; }
    return 0.0;
}
double frac(double x) { return x - std::floor(x); }

// One band-limited oscillator value at phase t with phase step dt.
double wave(ModelDWave w, double t, double dt) {
    switch (w) {
    case ModelDWave::saw: return 2.0 * t - 1.0 - polyBlep(t, dt);
    case ModelDWave::revSaw: return 1.0 - 2.0 * t + polyBlep(t, dt);
    case ModelDWave::square:
    case ModelDWave::wide:
    case ModelDWave::narrow: {
        const double width = w == ModelDWave::square ? 0.5 : w == ModelDWave::wide ? WIDE : NARROW;
        const double naive = t < width ? 1.0 : -1.0;
        return naive + polyBlep(t, dt) - polyBlep(frac(t - width + 1.0), dt) - (2.0 * width - 1.0); // without its DC
    }
    case ModelDWave::tri:
    case ModelDWave::triSaw: {
        const double c = w == ModelDWave::tri ? 0.5 : 0.8; // where it turns: the triangle in the middle, the tri-saw late (a slow rise, a quick fall)
        const double up = 2.0 / c, down = -2.0 / (1.0 - c);
        double y = t < c ? -1.0 + up * t : 1.0 + down * (t - c);
        y += (down - up) * dt * polyBlamp(frac(t - c + 1.0), dt) + (up - down) * dt * polyBlamp(t, dt);
        return y; // both are symmetric about 0: no DC
    }
    }
    return 0.0;
}
double footageFactor(int footage) { return footage < 0 ? 1.0 / 64.0 : 8.0 / footage; }
double besselI0(double x) {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
    return sum;
}
bool sameDiscrete(const ModelDParams& a, const ModelDParams& b) {
    for (size_t i = 0; i < 3; ++i)
        if (a.osc[i].footage != b.osc[i].footage || a.osc[i].wave != b.osc[i].wave || a.osc[i].on != b.osc[i].on) return false;
    return a.octave == b.octave && a.osc3Kbd == b.osc3Kbd && a.noiseOn == b.noiseOn && a.noisePink == b.noisePink && a.driveOn == b.driveOn
        && a.oscMod == b.oscMod && a.filterMod == b.filterMod && a.modLeftFilterEg == b.modLeftFilterEg && a.modRightLfo == b.modRightLfo
        && a.lfoSquare == b.lfoSquare && a.kbd1 == b.kbd1 && a.kbd2 == b.kbd2;
}
void copyDiscrete(ModelDParams& to, const ModelDParams& from) {
    for (size_t i = 0; i < 3; ++i) { to.osc[i].footage = from.osc[i].footage; to.osc[i].wave = from.osc[i].wave; to.osc[i].on = from.osc[i].on; }
    to.octave = from.octave; to.osc3Kbd = from.osc3Kbd; to.noiseOn = from.noiseOn; to.noisePink = from.noisePink; to.driveOn = from.driveOn;
    to.oscMod = from.oscMod; to.filterMod = from.filterMod; to.modLeftFilterEg = from.modLeftFilterEg; to.modRightLfo = from.modRightLfo;
    to.lfoSquare = from.lfoSquare; to.kbd1 = from.kbd1; to.kbd2 = from.kbd2;
}
// the values that do not glide and need no duck: times and the switches of glide and release
void copyInstant(ModelDParams& to, const ModelDParams& from) {
    to.glideSec = from.glideSec; to.glideOn = from.glideOn; to.releaseIsDecay = from.releaseIsDecay;
    to.fA = from.fA; to.fD = from.fD; to.fS = from.fS; to.aA = from.aA; to.aD = from.aD; to.aS = from.aS;
}
double coef(double seconds, double rate) { return 1.0 - std::exp(-1.0 / (std::max(seconds, 1e-5) * rate)); }

} // namespace

void ModelD::prepare(double sampleRate) {
    rate_ = sampleRate;
    irate_ = sampleRate * OVERSAMPLE;
    smoothCoef_ = coef(SMOOTH_SEC, irate_);
    duckStep_ = 1.0 / (DUCK_SEC * irate_);
    // the decimator: a windowed sinc with its cutoff at the output's Nyquist (1 / (2 OVERSAMPLE) of the internal rate)
    fir_.assign(TAPS, 0.0);
    const double beta = 7.0, mid = (TAPS - 1) / 2.0;
    double sum = 0.0;
    for (int n = 0; n < TAPS; ++n) {
        const double x = n - mid, r = x / mid;
        const double sinc = x == 0.0 ? 1.0 / OVERSAMPLE : std::sin(PI * x / OVERSAMPLE) / (PI * x);
        fir_[static_cast<size_t>(n)] = sinc * besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / besselI0(beta);
        sum += fir_[static_cast<size_t>(n)];
    }
    for (double& h : fir_) h /= sum;
    hist_.assign(2 * TAPS, 0.0);
    reset();
}

void ModelD::reset() {
    tones_ = {};
    if (count_ > 1) // apart from each other, so that a chord's waves do not all start on their edge
        for (int i = 1; i < count_; ++i) for (int j = 0; j < 3; ++j) tones_[static_cast<size_t>(i)].phase[static_cast<size_t>(j)] = frac(0.37 * i + 0.21 * j);
    strike_ = 0;
    strikeAt_ = 0;
    track_ = 60.0;
    trackJump_ = true;
    cutoff_ = {};
    shelfCoef_ = {};
    glide_ = {};
    lfoPhase_ = 0.0;
    rng_ = 0x9e3779b97f4a7c15ull;
    pink_[0] = pink_[1] = pink_[2] = 0.0;
    for (double& s : ladder_) s = 0.0;
    shelf_ = driveLast_ = kick_ = 0.0;
    fEnv_ = {};
    now_ = 0;
    havePitch_ = false;
    pendingCount_ = 0;
    std::fill(hist_.begin(), hist_.end(), 0.0);
    histAt_ = 0;
    duck_ = 1.0;
    duckDir_ = 0;
    discretePending_ = false;
    choking_ = false;
    active_ = target_;
    cutoffLog_ = std::log2(std::max(target_.cutoffHz, 1.0));
    silent_ = true;
}

void ModelD::setPoly(bool poly, bool tied) {
    const int count = poly ? TONES : 1;
    if (count == count_ && tied == tied_) return;
    count_ = count;
    tied_ = tied;
    reset();
}

void ModelD::set(const ModelDParams& p) {
    target_ = p;
    copyInstant(active_, p);
    if (!busy()) { // nothing sounds: everything at once
        active_ = p;
        cutoffLog_ = std::log2(std::max(p.cutoffHz, 1.0));
        discretePending_ = false;
        duck_ = 1.0;
        duckDir_ = 0;
        return;
    }
    if (!sameDiscrete(p, discretePending_ ? pendingDiscrete_ : active_)) {
        pendingDiscrete_ = p;
        discretePending_ = true;
        duckDir_ = -1;
    }
}

void ModelD::note(const ModelDNote& n) {
    if (pendingCount_ >= PENDING) return; // the oldest waiting stay
    Pending entry { now_ + static_cast<int64_t>(std::max(0, n.startFrame)) * OVERSAMPLE, n };
    int at = pendingCount_;
    while (at > 0 && pending_[static_cast<size_t>(at - 1)].start > entry.start) { pending_[static_cast<size_t>(at)] = pending_[static_cast<size_t>(at - 1)]; --at; }
    pending_[static_cast<size_t>(at)] = entry;
    ++pendingCount_;
}

void ModelD::closeGate(Tone& t) {
    t.gate = false;
    if (t.aEnv.stage != 0) t.aEnv.stage = 3;
}

void ModelD::choke() {
    pendingCount_ = 0;
    choking_ = true;
    for (Tone& t : tones_) { closeGate(t); t.choked = true; }
    if (fEnv_.stage != 0) fEnv_.stage = 3;
}

void ModelD::cancelPending() { pendingCount_ = 0; }

void ModelD::release() {
    bool open = false;
    for (Tone& t : tones_) if (t.gate) { closeGate(t); t.gateEnd = std::min(t.gateEnd, now_); open = true; } // else it still counts as held (lying)
    if (open && fEnv_.stage != 0) fEnv_.stage = 3;
}

// Sounding: the gate is open, the attack runs, or the tone has not fallen below -80 dB. Only then does the synth compute anything: a silent
// stretch before a note costs nothing and leaves no trace, so a note sounds the same however early it was handed over (the engine hands it over
// at the start of the block it starts in, whose size varies).
bool ModelD::sounding() const { return std::any_of(tones_.begin(), tones_.begin() + count_, [](const Tone& t) { return t.sounding(); }); }
bool ModelD::busy() const { return sounding() || pendingCount_ > 0; }

void ModelD::startNote(const ModelDNote& n, int64_t start) {
    if (count_ > 1) { startPoly(n, start); return; }
    Tone& t = tones_[0];
    const bool legato = t.gate && t.gateEnd > start + static_cast<int64_t>(0.001 * irate_);
    if (!havePitch_ || !active_.glideOn || active_.glideSec <= 0.0) t.pitch = n.midi; // the first note after a reset does not glide
    havePitch_ = true;
    if (!legato) { fEnv_.stage = 1; kick_ = 0.3; }
    hold(t, n, start, !legato);
}

// Gives the tone its note, struck anew or carried over.
void ModelD::hold(Tone& t, const ModelDNote& n, int64_t start, bool strike) {
    if (!t.sounding()) t.vel = n.vel;
    if (strike) t.aEnv.stage = 1;
    else if (t.aEnv.stage == 3) t.aEnv.stage = 2;
    t.target = n.midi;
    t.quick = n.quick ? coef(n.durFrames / rate_ / 9.0, irate_) : 0.0; // a glide's time is three time constants
    t.velTarget = n.vel;
    t.vibSemi = n.vibSemi;
    t.vibHz = n.vibHz;
    t.vibPhase = 0.0;
    t.vibStart = start + static_cast<int64_t>(std::max(0, n.vibStartFrames)) * OVERSAMPLE;
    t.gate = true;
    t.gateEnd = start + static_cast<int64_t>(std::max(0, n.durFrames)) * OVERSAMPLE;
    t.choked = false;
    t.strike = strike_;
    choking_ = false;
    silent_ = false;
}

// Only the notes of the same frame: whether a later one is already here depends on the block size.
bool ModelD::waits(double midi, int64_t start) const {
    return std::any_of(pending_.begin(), pending_.begin() + pendingCount_, [&](const Pending& p) { return p.n.midi == midi && p.start == start; });
}

void ModelD::startPoly(const ModelDNote& n, int64_t start) {
    const int64_t strike = static_cast<int64_t>(STRIKE_SEC * irate_);
    const bool glides = active_.glideOn && active_.glideSec > 0.0;
    if (strike_ == 0 || start > strikeAt_ + strike) {
        // a new strike: the filter contour starts with it, under a pad only when no tone goes on
        const bool goesOn = tied_ && std::any_of(tones_.begin(), tones_.end(), [&](const Tone& t) {
            return t.lying(start, strike) && (glides || t.target == n.midi || waits(t.target, start)); });
        if (!goesOn) { fEnv_.stage = 1; kick_ = 0.3; }
        else if (fEnv_.stage == 3) fEnv_.stage = 2;
        ++strike_;
        strikeAt_ = start;
    }
    // the last strike's nearest tone, leaving those alone that another note of this one keeps
    Tone* near = nullptr;
    for (Tone& t : tones_) {
        const bool usable = tied_ ? t.strike != strike_ && t.lying(start, strike) : t.strike == strike_ - 1;
        if (!usable || (tied_ && t.target != n.midi && waits(t.target, start))) continue;
        if (near == nullptr || std::fabs(t.target - n.midi) < std::fabs(near->target - n.midi)) near = &t;
    }
    const bool same = near != nullptr && near->target == n.midi;
    if (tied_ && near != nullptr && (same || glides)) { // carried over: no new attack
        hold(*near, n, start, false);
        return;
    }
    const double from = near != nullptr && glides ? near->pitch : n.midi;
    Tone* to = same ? near : &tones_[0];
    if (!same) { // a silent tone, the one that was silent longest first; else the quietest that rings out; else the oldest
        const auto rank = [](const Tone& t) { return t.sounding() ? (t.gate ? 1e6 : 1e3 * (1.0 + t.aEnv.level * t.vel)) : 0.0; };
        for (Tone& t : tones_) {
            const double a = rank(t), b = rank(*to);
            if (a < b || (a == b && t.strike < to->strike)) to = &t;
        }
    }
    to->pitch = from;
    hold(*to, n, start, true);
}

// One contour step: attack towards ATTACK_TOP until 1, decay towards the sustain, release towards 0.
double ModelD::env(Env& e, double a, double d, double s, double release, double rate) {
    switch (e.stage) {
    case 1:
        e.level += (ATTACK_TOP - e.level) * e.coef(a / std::log(ATTACK_TOP / (ATTACK_TOP - 1.0)), [&](double sec) { return coef(sec, rate); });
        if (e.level >= 1.0) { e.level = 1.0; e.stage = 2; }
        break;
    case 2: e.level += (s - e.level) * e.coef(d / std::log(10.0), [&](double sec) { return coef(sec, rate); }); break;
    case 3:
        e.level -= e.level * e.coef(release, [&](double sec) { return coef(sec, rate); });
        if (e.level < 1e-6) { e.level = 0.0; e.stage = 0; }
        break;
    default: break;
    }
    return e.level;
}

double ModelD::sample() {
    const std::span<Tone> tones(tones_.data(), static_cast<size_t>(count_));
    bool open = false, closed = false;
    for (Tone& t : tones) {
        if (t.gate && now_ >= t.gateEnd) { closeGate(t); closed = true; }
        open = open || t.gate;
    }
    if (closed && !open && fEnv_.stage != 0) fEnv_.stage = 3; // the filter contour ends with the last tone
    // continuous values glide towards the target; switches wait for the duck
    ModelDParams& p = active_;
    const ModelDParams& t = target_;
    const double c = smoothCoef_;
    p.tuneSemi += (t.tuneSemi - p.tuneSemi) * c;
    p.modMix += (t.modMix - p.modMix) * c;
    p.lfoHz += (t.lfoHz - p.lfoHz) * c;
    p.modAmount += (t.modAmount - p.modAmount) * c;
    for (size_t i = 0; i < 3; ++i) { p.osc[i].semi += (t.osc[i].semi - p.osc[i].semi) * c; p.osc[i].level += (t.osc[i].level - p.osc[i].level) * c; }
    p.noiseLevel += (t.noiseLevel - p.noiseLevel) * c;
    p.drive += (t.drive - p.drive) * c;
    p.emphasis += (t.emphasis - p.emphasis) * c;
    p.contourOct += (t.contourOct - p.contourOct) * c;
    p.volume += (t.volume - p.volume) * c;
    cutoffLog_ += (cutoff_(t.cutoffHz, [](double hz) { return std::log2(std::max(hz, 1.0)); }) - cutoffLog_) * c;
    if (duckDir_ < 0) {
        duck_ -= duckStep_;
        if (duck_ <= 0.0) { duck_ = 0.0; if (discretePending_) { copyDiscrete(p, pendingDiscrete_); discretePending_ = false; } duckDir_ = 1; }
    } else if (duckDir_ > 0) {
        duck_ += duckStep_;
        if (duck_ >= 1.0) { duck_ = 1.0; duckDir_ = 0; }
    }

    // modulation sources
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 7; rng_ ^= rng_ << 17;
    const double white = static_cast<double>(rng_ >> 11) * (2.0 / 9007199254740992.0) - 1.0;
    pink_[0] = 0.99765 * pink_[0] + white * 0.0990460;
    pink_[1] = 0.96300 * pink_[1] + white * 0.2965164;
    pink_[2] = 0.57000 * pink_[2] + white * 1.0526913;
    const double pink = (pink_[0] + pink_[1] + pink_[2] + white * 0.1848) * 0.25;
    lfoPhase_ = frac(lfoPhase_ + p.lfoHz / irate_);
    const double lfo = p.lfoSquare ? (lfoPhase_ < 0.5 ? 1.0 : -1.0) : 1.0 - 4.0 * std::fabs(lfoPhase_ - 0.5);
    const double fEnv = env(fEnv_, p.fA, p.fD, p.fS, choking_ ? 0.001 : p.releaseIsDecay ? p.fD / std::log(10.0) : 0.004, irate_);

    // the tones' loudness: the loudest one's contour stands behind the filter (so that a singing filter ends with it), the others are mixed
    // into the filter relative to it
    const double glide = glide_(p.glideSec / 3.0, [this](double sec) { return coef(sec, irate_); });
    const Tone* top = nullptr;
    double topLevel = 0.0;
    for (Tone& tone : tones) {
        if (count_ > 1 && !tone.sounding()) continue;
        tone.vel += (tone.velTarget - tone.vel) * c;
        env(tone.aEnv, p.aA, p.aD, p.aS, tone.choked ? 0.001 : p.releaseIsDecay ? p.aD / std::log(10.0) : 0.004, irate_);
        if (p.glideOn && p.glideSec > 0.0) tone.pitch += (tone.target - tone.pitch) * std::max(glide, tone.quick);
        else tone.pitch = tone.target;
        if (const double level = tone.aEnv.level * tone.vel; top == nullptr || level > topLevel) { top = &tone; topLevel = level; }
    }

    if (top == nullptr) { ++now_; return 0.0; } // the last one fell silent within this frame

    // oscillators (3 first: it modulates 1 and 2); a third one off the keyboard is one for all tones
    const bool needs3 = p.osc[2].on || ((p.oscMod || p.filterMod) && !p.modLeftFilterEg);
    double x = 0.0, modSum = 0.0, weights = 0.0, lowest = 1e9, common3 = 0.0;
    bool have3 = false;
    for (Tone& tone : tones) {
        if (count_ > 1 && &tone != top && !tone.sounding()) continue;
        const double weight = &tone == top ? 1.0 : topLevel > 0.0 ? tone.aEnv.level * tone.vel / topLevel : 0.0;
        double vib = 0.0;
        if (tone.vibSemi > 0.0 && now_ >= tone.vibStart) { vib = tone.vibSemi * std::sin(tone.vibPhase); tone.vibPhase += 2.0 * PI * tone.vibHz / irate_; if (tone.vibPhase > 2.0 * PI) tone.vibPhase -= 2.0 * PI; }
        if (tone.gate || count_ == 1) lowest = std::min(lowest, tone.pitch);
        const double base = tone.pitch + vib + 12.0 * p.octave + p.tuneSemi;
        double out[3] {}, mod = 0.0, sum = 0.0;
        for (int i = 2; i >= 0; --i) {
            const auto at = static_cast<size_t>(i);
            const ModelDOsc& o = p.osc[at];
            const bool free3 = i == 2 && !p.osc3Kbd;
            if (free3 && have3) out[2] = common3;
            else {
                Tone& own = free3 ? tones_[0] : tone;
                double semi = (free3 ? 60.0 + 12.0 * p.octave + p.tuneSemi : base) + (i > 0 ? o.semi : 0.0);
                if (i < 2 && p.oscMod) semi += mod * 12.0 * p.modAmount * p.modAmount;
                const double freq = 440.0 * own.ratio[at](semi, [](double v) { return std::exp2((v - 69.0) / 12.0); }) * footageFactor(o.footage);
                const double dt = std::min(freq / irate_, 0.45);
                if (i == 2 ? needs3 : o.on) out[i] = wave(o.wave, own.phase[at], dt);
                own.phase[at] = frac(own.phase[at] + dt);
                if (free3) { have3 = true; common3 = out[2]; }
            }
            if (i == 2) {
                const double left = p.modLeftFilterEg ? fEnv : out[2], right = p.modRightLfo ? lfo : white;
                mod = (1.0 - p.modMix) * left + p.modMix * right;
            }
        }
        for (size_t i = 0; i < (p.osc3Kbd ? 3u : 2u); ++i) if (p.osc[i].on) sum += p.osc[i].level * out[i];
        x += weight * sum;
        modSum += weight * mod;
        weights += weight;
    }
    const double mod = modSum / weights;
    if (!p.osc3Kbd && p.osc[2].on) x += p.osc[2].level * common3;
    if (count_ > 1 && lowest < 1e9) { track_ = trackJump_ ? lowest : track_ + (lowest - track_) * c; trackJump_ = false; }

    // mixer, drive (a soft knee and a lift of the low end, as the feedback of the output into the external input gives)
    if (p.noiseOn) x += p.noiseLevel * (p.noisePink ? pink : white);
    if (count_ > 1) x *= POLY_IN;
    if (p.driveOn) {
        // tanh with first-order antiderivative antialiasing (Parker et al., DAFx 2016): the mean of tanh between this input and the last
        const double xd = x * (1.0 + 3.0 * p.drive);
        const auto F = [](double v) { const double a = std::fabs(v); return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453; };
        x = std::fabs(xd - driveLast_) < 1e-6 ? std::tanh(0.5 * (xd + driveLast_)) : (F(xd) - F(driveLast_)) / (xd - driveLast_);
        driveLast_ = xd;
        shelf_ += (x - shelf_) * shelfCoef_(80.0, [this](double hz) { return 1.0 - std::exp(-2.0 * PI * hz / irate_); });
        x += shelf_ * 0.41 * p.drive;
    }

    // the ladder
    const double track = (p.kbd1 ? 1.0 / 3.0 : 0.0) + (p.kbd2 ? 2.0 / 3.0 : 0.0);
    double logHz = cutoffLog_ + track * ((count_ > 1 ? track_ : tones_[0].pitch) - 60.0) / 12.0 + p.contourOct * fEnv;
    if (p.filterMod) logHz += mod * 4.0 * p.modAmount;
    const double hz = std::clamp(std::exp2(logHz), 10.0, 0.45 * irate_);
    const double g = std::tan(PI * hz / irate_), G = g / (1.0 + g), b = 1.0 / (1.0 + g);
    const double k = 5.0 * p.emphasis;
    const double in = x * (1.0 + 0.3 * k);
    const double S = G * G * G * b * ladder_[0] + G * G * b * ladder_[1] + G * b * ladder_[2] + b * ladder_[3];
    const double G4 = G * G * G * G;
    const double y4 = (G4 * in + S) / (1.0 + k * G4);
    // a little noise lets the singing start from silence: more where the loop can sing (k above 4), next to none elsewhere
    double u = std::tanh(in - k * y4) + white * 1e-6;
    if (kick_ != 0.0) { if (k > 4.0) ladder_[3] += kick_; kick_ = 0.0; } // a filter that can sing starts at once (its last pole rings), as the ladder does from its own noise
    for (double& s : ladder_) { const double v = (u - s) * G, y = v + s; s = y + v; u = y; }
    double y = u * top->aEnv.level * top->vel * p.volume * OUT_GAIN * duck_;
    if (count_ > 1) y /= POLY_IN;
    if (!std::isfinite(y)) { for (double& s : ladder_) s = 0.0; y = 0.0; }
    ++now_;
    return y;
}

void ModelD::render(float* out, int count) {
    for (int f = 0; f < count; ++f) {
        while (pendingCount_ > 0 && pending_[0].start <= now_) { // the notes that start on this frame (always on a frame: start is now_ + OVERSAMPLE * frames)
            const Pending first = pending_[0];
            for (int i = 1; i < pendingCount_; ++i) pending_[static_cast<size_t>(i - 1)] = pending_[static_cast<size_t>(i)];
            --pendingCount_;
            startNote(first.n, first.start);
        }
        if (!sounding()) {
            out[f] = 0.0f;
            if (!silent_) { // the tone has rung out: a clean state (no denormals, nothing left in the filter)
                for (double& s : ladder_) s = 0.0;
                shelf_ = 0.0;
                std::fill(hist_.begin(), hist_.end(), 0.0);
                fEnv_ = {};
                for (Tone& t : tones_) t.aEnv = {};
                trackJump_ = true;
                choking_ = false;
                silent_ = true;
            }
            now_ += OVERSAMPLE;
            continue;
        }
        double y = 0.0;
        for (int k = 0; k < OVERSAMPLE; ++k) {
            const double s = sample();
            histAt_ = (histAt_ + 1) % TAPS;
            hist_[static_cast<size_t>(histAt_)] = hist_[static_cast<size_t>(histAt_ + TAPS)] = s;
        }
        for (int i = 0; i < TAPS; ++i) y += fir_[static_cast<size_t>(i)] * hist_[static_cast<size_t>(histAt_ + TAPS - i)];
        out[f] = static_cast<float>(y);
    }
}

} // namespace btg::detail
