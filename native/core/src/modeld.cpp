// The Model D style synth block (modeld.h). Written from the published methods, no code taken from elsewhere:
//   oscillators: PolyBLEP for jumps and its integral (PolyBLAMP) for corners (Välimäki et al., "Antialiasing oscillators in subtractive
//   synthesis", IEEE SPM 2007), all at four times the output rate; the filter: a four-pole ladder of topology-preserving one-poles with the
//   feedback solved for the linear loop (Zavalishin, "The Art of VA Filter Design") and a tanh where the ladder takes its input, so that
//   it saturates like the transistor ladder and sings on its cutoff when the feedback passes 4; a windowed-sinc FIR (Kaiser) brings the
//   sound back to the output rate.
#include "modeld.h"

#include <algorithm>
#include <cmath>

namespace btg::detail {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr int TAPS = 32 * ModelD::OVERSAMPLE - 1; // the decimator: a lowpass at the output's Nyquist
constexpr double SMOOTH_SEC = 0.005;  // continuous values glide over about this
constexpr double DUCK_SEC = 0.0025;   // a switch: down this long, then up this long
constexpr double ATTACK_TOP = 1.3;    // the attack charges towards this and stops at 1 (the contour of the Model D charges past its top)
constexpr double OUT_GAIN = 0.5;
constexpr double WIDE = 0.3, NARROW = 0.12; // pulse widths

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
    phase_ = {};
    lfoPhase_ = 0.0;
    rng_ = 0x9e3779b97f4a7c15ull;
    pink_[0] = pink_[1] = pink_[2] = 0.0;
    for (double& s : ladder_) s = 0.0;
    shelf_ = driveLast_ = kick_ = 0.0;
    fEnv_ = {};
    aEnv_ = {};
    gate_ = false;
    gateEnd_ = now_ = 0;
    havePitch_ = false;
    pitch_ = targetPitch_ = 60.0;
    vel_ = velTarget_ = 1.0;
    vibSemi_ = vibHz_ = vibPhase_ = 0.0;
    vibStart_ = 0;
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

void ModelD::choke() {
    pendingCount_ = 0;
    gate_ = false;
    choking_ = true;
    if (fEnv_.stage != 0) fEnv_.stage = 3;
    if (aEnv_.stage != 0) aEnv_.stage = 3;
}

void ModelD::cancelPending() { pendingCount_ = 0; }

void ModelD::release() {
    if (!gate_) return;
    gate_ = false;
    if (fEnv_.stage != 0) fEnv_.stage = 3;
    if (aEnv_.stage != 0) aEnv_.stage = 3;
}

// Sounding: the gate is open, the attack runs, or the tone has not fallen below -80 dB. Only then does the synth compute anything: a silent
// stretch before a note costs nothing and leaves no trace, so a note sounds the same however early it was handed over (the engine hands it over
// at the start of the block it starts in, whose size varies).
bool ModelD::sounding() const { return gate_ || aEnv_.stage == 1 || aEnv_.level > 1e-4; }
bool ModelD::busy() const { return sounding() || pendingCount_ > 0; }

void ModelD::startNote(const ModelDNote& n, int64_t start) {
    const bool legato = gate_ && gateEnd_ > start + static_cast<int64_t>(0.001 * irate_);
    targetPitch_ = n.midi;
    if (!havePitch_ || !active_.glideOn || active_.glideSec <= 0.0) pitch_ = n.midi; // the first note after a reset does not glide
    havePitch_ = true;
    velTarget_ = n.vel;
    if (!sounding()) vel_ = n.vel;
    vibSemi_ = n.vibSemi;
    vibHz_ = n.vibHz;
    vibPhase_ = 0.0;
    vibStart_ = start + static_cast<int64_t>(std::max(0, n.vibStartFrames)) * OVERSAMPLE;
    gate_ = true;
    choking_ = false;
    gateEnd_ = start + static_cast<int64_t>(std::max(0, n.durFrames)) * OVERSAMPLE;
    if (!legato) { fEnv_.stage = 1; aEnv_.stage = 1; kick_ = 0.3; }
    silent_ = false;
}

// One contour step: attack towards ATTACK_TOP until 1, decay towards the sustain, release towards 0.
double ModelD::env(Env& e, double a, double d, double s, double release, double rate) {
    switch (e.stage) {
    case 1:
        e.level += (ATTACK_TOP - e.level) * coef(a / std::log(ATTACK_TOP / (ATTACK_TOP - 1.0)), rate);
        if (e.level >= 1.0) { e.level = 1.0; e.stage = 2; }
        break;
    case 2: e.level += (s - e.level) * coef(d / std::log(10.0), rate); break;
    case 3:
        e.level -= e.level * coef(release, rate);
        if (e.level < 1e-6) { e.level = 0.0; e.stage = 0; }
        break;
    default: break;
    }
    return e.level;
}

double ModelD::sample() {
    if (gate_ && now_ >= gateEnd_) {
        gate_ = false;
        if (fEnv_.stage != 0) fEnv_.stage = 3;
        if (aEnv_.stage != 0) aEnv_.stage = 3;
    }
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
    cutoffLog_ += (std::log2(std::max(t.cutoffHz, 1.0)) - cutoffLog_) * c;
    vel_ += (velTarget_ - vel_) * c;
    if (duckDir_ < 0) {
        duck_ -= duckStep_;
        if (duck_ <= 0.0) { duck_ = 0.0; if (discretePending_) { copyDiscrete(p, pendingDiscrete_); discretePending_ = false; } duckDir_ = 1; }
    } else if (duckDir_ > 0) {
        duck_ += duckStep_;
        if (duck_ >= 1.0) { duck_ = 1.0; duckDir_ = 0; }
    }

    // glide and vibrato
    if (p.glideOn && p.glideSec > 0.0) pitch_ += (targetPitch_ - pitch_) * coef(p.glideSec / 3.0, irate_);
    else pitch_ = targetPitch_;
    double vib = 0.0;
    if (vibSemi_ > 0.0 && now_ >= vibStart_) { vib = vibSemi_ * std::sin(vibPhase_); vibPhase_ += 2.0 * PI * vibHz_ / irate_; if (vibPhase_ > 2.0 * PI) vibPhase_ -= 2.0 * PI; }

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
    const double aEnv = env(aEnv_, p.aA, p.aD, p.aS, choking_ ? 0.001 : p.releaseIsDecay ? p.aD / std::log(10.0) : 0.004, irate_);

    // oscillators (3 first: it modulates 1 and 2)
    double out[3] {};
    const double base = pitch_ + vib + 12.0 * p.octave + p.tuneSemi;
    double mod = 0.0;
    for (int i = 2; i >= 0; --i) {
        const ModelDOsc& o = p.osc[static_cast<size_t>(i)];
        double semi = (i == 2 && !p.osc3Kbd ? 60.0 + 12.0 * p.octave + p.tuneSemi : base) + (i > 0 ? o.semi : 0.0);
        if (i < 2 && p.oscMod) semi += mod * 12.0 * p.modAmount * p.modAmount;
        const double freq = 440.0 * std::exp2((semi - 69.0) / 12.0) * footageFactor(o.footage);
        const double dt = std::min(freq / irate_, 0.45);
        out[i] = wave(o.wave, phase_[static_cast<size_t>(i)], dt);
        phase_[static_cast<size_t>(i)] = frac(phase_[static_cast<size_t>(i)] + dt);
        if (i == 2) {
            const double left = p.modLeftFilterEg ? fEnv : out[2], right = p.modRightLfo ? lfo : white;
            mod = (1.0 - p.modMix) * left + p.modMix * right;
        }
    }

    // mixer, drive (a soft knee and a lift of the low end, as the feedback of the output into the external input gives)
    double x = 0.0;
    for (size_t i = 0; i < 3; ++i) if (p.osc[i].on) x += p.osc[i].level * out[i];
    if (p.noiseOn) x += p.noiseLevel * (p.noisePink ? pink : white);
    if (p.driveOn) {
        // tanh with first-order antiderivative antialiasing (Parker et al., DAFx 2016): the mean of tanh between this input and the last
        const double xd = x * (1.0 + 3.0 * p.drive);
        const auto F = [](double v) { const double a = std::fabs(v); return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453; };
        x = std::fabs(xd - driveLast_) < 1e-6 ? std::tanh(0.5 * (xd + driveLast_)) : (F(xd) - F(driveLast_)) / (xd - driveLast_);
        driveLast_ = xd;
        shelf_ += (x - shelf_) * (1.0 - std::exp(-2.0 * PI * 80.0 / irate_));
        x += shelf_ * 0.41 * p.drive;
    }

    // the ladder
    const double track = (p.kbd1 ? 1.0 / 3.0 : 0.0) + (p.kbd2 ? 2.0 / 3.0 : 0.0);
    double logHz = cutoffLog_ + track * (pitch_ - 60.0) / 12.0 + p.contourOct * fEnv;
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
    double y = u * aEnv * vel_ * p.volume * OUT_GAIN * duck_;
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
                aEnv_ = {};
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
