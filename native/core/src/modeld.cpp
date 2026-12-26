// The Model D style synth block (modeld.h). Written from the published methods, no code taken from elsewhere:
//   oscillators: PolyBLEP for jumps and its integral (PolyBLAMP) for corners (Välimäki et al., "Antialiasing oscillators in subtractive
//   synthesis", IEEE SPM 2007), all at four times the output rate; the filter: a four-pole ladder of topology-preserving one-poles with the
//   feedback solved for the linear loop (Zavalishin, "The Art of VA Filter Design") and a tanh where the ladder takes its input, so that
//   it saturates like the transistor ladder and sings on its cutoff when the feedback passes 4; a windowed-sinc FIR (Kaiser) brings the
//   sound back to the output rate.
#include "modeld.h"

#include "simd.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace btg::detail {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr int N = ModelD::OVERSAMPLE;  // the internal samples of an output frame
constexpr int TAPS = 32 * N - 1;       // the decimator: a lowpass at the output's Nyquist
constexpr double SMOOTH_SEC = 0.005;  // continuous values glide over about this
constexpr double DUCK_SEC = 0.0025;   // a switch: down this long, then up this long
constexpr double ATTACK_TOP = 1.3;    // the attack charges towards this and stops at 1 (the contour of the Model D charges past its top)
constexpr double OUT_GAIN = 0.5;
constexpr double MIDDLE = 2.5 / N;     // a glide's pitch for a whole frame: the mean of its samples
constexpr double WIDE = 0.3, NARROW = 0.12; // pulse widths
constexpr double POLE_LOW = 3.0, POLE_STEPS = 32.0; // the table of the filter's gain: from 8 Hz, steps per octave
const double LOWEST = (std::log2(10.0) - POLE_LOW) * POLE_STEPS; // 10 Hz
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
double wrap(double x) { return x >= 1.0 ? x - 1.0 : x; } // of 0..2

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
        return naive + polyBlep(t, dt) - polyBlep(wrap(t - width + 1.0), dt) - (2.0 * width - 1.0); // without its DC
    }
    case ModelDWave::tri:
    case ModelDWave::triSaw: {
        const double c = w == ModelDWave::tri ? 0.5 : 0.8; // where it turns: the triangle in the middle, the tri-saw late (a slow rise, a quick fall)
        const double up = 2.0 / c, down = -2.0 / (1.0 - c);
        double y = t < c ? -1.0 + up * t : 1.0 + down * (t - c);
        y += (down - up) * dt * polyBlamp(wrap(t - c + 1.0), dt) + (up - down) * dt * polyBlamp(t, dt);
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

// A cubic through two neighbours of a table of values and slopes (the slope per step).
double cubic(const double* at, double f) {
    const double y0 = at[0], m0 = at[1], y1 = at[2], m1 = at[3], d = y1 - y0;
    return y0 + f * (m0 + f * (3.0 * d - 2.0 * m0 - m1 + f * (m0 + m1 - 2.0 * d)));
}

// tanh and its integral, ln cosh, from tables: within 1e-8, a few times as fast as the library's.
struct Saturation {
    static constexpr int STEPS = 32, TOP = 16; // per unit; above the top tanh is 1 and ln cosh is |x| - ln 2
    std::array<double, 2 * (TOP * STEPS + 2)> value {}, integral {};
    Saturation() {
        for (int i = 0; i < TOP * STEPS + 2; ++i) {
            const double x = static_cast<double>(i) / STEPS, y = std::tanh(x);
            const size_t at = 2 * static_cast<size_t>(i);
            value[at] = y;
            value[at + 1] = (1.0 - y * y) / STEPS;
            integral[at] = x + std::log1p(std::exp(-2.0 * x)) - std::numbers::ln2;
            integral[at + 1] = y / STEPS;
        }
    }
    double tanh(double v) const {
        const double a = std::fabs(v) * STEPS;
        if (!(a < TOP * STEPS)) return v < 0.0 ? -1.0 : v > 0.0 ? 1.0 : v; // a NaN stays one
        const int i = static_cast<int>(a);
        return std::copysign(cubic(&value[2 * static_cast<size_t>(i)], a - i), v);
    }
    double lnCosh(double v) const {
        const double a = std::fabs(v) * STEPS;
        if (!(a < TOP * STEPS)) return std::fabs(v) - std::numbers::ln2;
        const int i = static_cast<int>(a);
        return cubic(&integral[2 * static_cast<size_t>(i)], a - i);
    }
};
const Saturation saturation;

// Adds an oscillator's N samples from phase t on (step dt), times gain, to sum.
void addWave(ModelDWave w, double t, double dt, double gain, double* sum) {
    for (int k = 0; k < N; ++k) {
        sum[k] += gain * wave(w, t, dt);
        t = wrap(t + dt);
    }
}

#if defined(BTG_X64)
static_assert(N == 4);
// polyBlep and the integral's cube for four phases at once: where = 0 off the edges
struct Edge { __m256d before, after; }; // 1 - t / dt just after the edge, 1 + (t - 1) / dt just before it, else 0
BTG_AVX2 inline Edge edge(__m256d t, __m256d dt, __m256d per) {
    const __m256d one = _mm256_set1_pd(1.0);
    return { _mm256_and_pd(_mm256_cmp_pd(t, _mm256_sub_pd(one, dt), _CMP_GT_OQ), _mm256_fmadd_pd(_mm256_sub_pd(t, one), per, one)),
             _mm256_and_pd(_mm256_cmp_pd(t, dt, _CMP_LT_OQ), _mm256_fnmadd_pd(t, per, one)) };
}
BTG_AVX2 inline __m256d blep4(__m256d t, __m256d dt, __m256d per) {
    const Edge e = edge(t, dt, per);
    return _mm256_fmsub_pd(e.before, e.before, _mm256_mul_pd(e.after, e.after));
}
BTG_AVX2 inline __m256d blamp4(__m256d t, __m256d dt, __m256d per) {
    const Edge e = edge(t, dt, per);
    const __m256d x = _mm256_add_pd(e.before, e.after); // dt < 0.5: never both
    return _mm256_mul_pd(_mm256_mul_pd(x, x), _mm256_mul_pd(x, _mm256_set1_pd(1.0 / 3.0)));
}
BTG_AVX2 inline __m256d wrap4(__m256d x) { return _mm256_sub_pd(x, _mm256_and_pd(_mm256_cmp_pd(x, _mm256_set1_pd(1.0), _CMP_GE_OQ), _mm256_set1_pd(1.0))); }

BTG_AVX2 void addWaveWide(ModelDWave w, double phase, double step, double gain, double* sum) {
    const __m256d one = _mm256_set1_pd(1.0), dt = _mm256_set1_pd(step), per = _mm256_set1_pd(1.0 / step);
    __m256d t = _mm256_fmadd_pd(dt, _mm256_setr_pd(0.0, 1.0, 2.0, 3.0), _mm256_set1_pd(phase)), y;
    t = _mm256_sub_pd(t, _mm256_floor_pd(t));
    switch (w) {
    case ModelDWave::saw:
    case ModelDWave::revSaw:
        y = _mm256_sub_pd(_mm256_fmsub_pd(_mm256_set1_pd(2.0), t, one), blep4(t, dt, per));
        if (w == ModelDWave::revSaw) gain = -gain;
        break;
    case ModelDWave::tri:
    case ModelDWave::triSaw: {
        const double c = w == ModelDWave::tri ? 0.5 : 0.8, up = 2.0 / c, down = -2.0 / (1.0 - c);
        const __m256d turn = _mm256_set1_pd(c);
        const __m256d rise = _mm256_fmsub_pd(_mm256_set1_pd(up), t, one), fall = _mm256_fmadd_pd(_mm256_set1_pd(down), _mm256_sub_pd(t, turn), one);
        const __m256d corners = _mm256_sub_pd(blamp4(t, dt, per), blamp4(wrap4(_mm256_add_pd(_mm256_sub_pd(t, turn), one)), dt, per));
        y = _mm256_fmadd_pd(_mm256_set1_pd((up - down) * step), corners, _mm256_blendv_pd(fall, rise, _mm256_cmp_pd(t, turn, _CMP_LT_OQ)));
        break;
    }
    default: {
        const double width = w == ModelDWave::square ? 0.5 : w == ModelDWave::wide ? WIDE : NARROW;
        const __m256d high = _mm256_set1_pd(width), dc = _mm256_set1_pd(2.0 * width - 1.0);
        const __m256d naive = _mm256_blendv_pd(_mm256_set1_pd(-1.0), one, _mm256_cmp_pd(t, high, _CMP_LT_OQ));
        const __m256d edges = _mm256_sub_pd(blep4(t, dt, per), blep4(wrap4(_mm256_add_pd(_mm256_sub_pd(t, high), one)), dt, per));
        y = _mm256_sub_pd(_mm256_add_pd(naive, edges), dc);
        break;
    }
    }
    _mm256_storeu_pd(sum, _mm256_fmadd_pd(_mm256_set1_pd(gain), y, _mm256_loadu_pd(sum)));
    _mm256_zeroupper();
}

BTG_AVX2 double dotWide(const double* a, const double* b, int count) { // count: a multiple of 16
    __m256d s0 = _mm256_setzero_pd(), s1 = s0, s2 = s0, s3 = s0;
    for (int i = 0; i < count; i += 16) {
        s0 = _mm256_fmadd_pd(_mm256_loadu_pd(a + i), _mm256_loadu_pd(b + i), s0);
        s1 = _mm256_fmadd_pd(_mm256_loadu_pd(a + i + 4), _mm256_loadu_pd(b + i + 4), s1);
        s2 = _mm256_fmadd_pd(_mm256_loadu_pd(a + i + 8), _mm256_loadu_pd(b + i + 8), s2);
        s3 = _mm256_fmadd_pd(_mm256_loadu_pd(a + i + 12), _mm256_loadu_pd(b + i + 12), s3);
    }
    double y[4];
    _mm256_storeu_pd(y, _mm256_add_pd(_mm256_add_pd(s0, s1), _mm256_add_pd(s2, s3)));
    _mm256_zeroupper();
    return y[0] + y[1] + y[2] + y[3];
}
#endif

double dot(const double* a, const double* b, int count) {
#if defined(BTG_X64)
    if (avx2) return dotWide(a, b, count);
#endif
    double s[4] {};
    for (int i = 0; i < count; i += 4) for (int k = 0; k < 4; ++k) s[k] += a[i + k] * b[i + k];
    return s[0] + s[1] + s[2] + s[3];
}

} // namespace

void ModelD::prepare(double sampleRate) {
    rate_ = sampleRate;
    irate_ = sampleRate * OVERSAMPLE;
    rateLog_ = std::log2(irate_);
    smoothCoef_ = coef(SMOOTH_SEC, rate_);
    duckStep_ = 1.0 / (DUCK_SEC * irate_);
    // the decimator: a windowed sinc with its cutoff at the output's Nyquist (1 / (2 OVERSAMPLE) of the internal rate)
    fir_.assign(TAPS + 1, 0.0); // the last one stays 0: the ring's length is a multiple of the frame's
    const double beta = 7.0, mid = (TAPS - 1) / 2.0;
    double sum = 0.0;
    for (int n = 0; n < TAPS; ++n) {
        const double x = n - mid, r = x / mid;
        const double sinc = x == 0.0 ? 1.0 / OVERSAMPLE : std::sin(PI * x / OVERSAMPLE) / (PI * x);
        fir_[static_cast<size_t>(n)] = sinc * besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / besselI0(beta);
        sum += fir_[static_cast<size_t>(n)];
    }
    for (double& h : fir_) h /= sum;
    std::rotate(fir_.begin(), fir_.end() - 1, fir_.end()); // symmetric: the 0 meets the oldest value
    hist_.assign(2 * (TAPS + 1), 0.0);
    // the ladder's one-pole gain G = g / (1 + g), g = tan(pi hz / rate), over log2(hz)
    pole_.clear();
    for (int i = 0; i <= static_cast<int>((std::log2(0.45 * irate_) - POLE_LOW) * POLE_STEPS) + 2; ++i) {
        const double w = PI * std::exp2(POLE_LOW + static_cast<double>(i) / POLE_STEPS) / irate_, g = std::tan(std::min(w, 1.5));
        pole_.push_back(g / (1.0 + g));
        pole_.push_back(w * std::numbers::ln2 * (1.0 + g * g) / ((1.0 + g) * (1.0 + g)) / POLE_STEPS);
    }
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
    shelf_ = driveLast_ = driveLastF_ = kick_ = 0.0;
    cutoffWas_ = 0.0;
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
    t.quick = n.quick ? coef(n.durFrames / rate_ / 9.0, rate_) : 0.0; // a glide's time is three time constants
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

// A frame of the contour: attack towards ATTACK_TOP until 1, decay towards the sustain, release towards 0.
void ModelD::env(Env& e, double a, double d, double s, double release, double rate, double* out) {
    static const double RISE = 1.0 / std::log(ATTACK_TOP / (ATTACK_TOP - 1.0));
    const auto step = [rate](double sec) { return coef(sec, rate); };
    double to = 0.0, k = 0.0;
    switch (e.stage) {
    case 1: to = ATTACK_TOP; k = e.coef(a * RISE, step); break;
    case 2: to = s; k = e.coef(d / std::numbers::ln10, step); break;
    case 3: k = e.coef(release, step); break;
    default: std::fill(out, out + N, e.level); return;
    }
    for (int i = 0; i < N; ++i) {
        e.level += (to - e.level) * k;
        if (e.stage == 1 && e.level >= 1.0) { e.level = 1.0; e.stage = 2; to = s; k = e.coef(d / std::numbers::ln10, step); }
        out[i] = e.level;
    }
    if (e.stage == 3 && e.level < 1e-6) { e.level = 0.0; e.stage = 0; }
}

// One output frame: N internal samples. Notes and gates move on whole frames only; the front's values, the pitches and the loudness glide once per frame
// (in a straight line within it), the contours, the oscillators, the drive and the ladder run at the internal rate.
void ModelD::frame(double* out) {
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
    double duck[N];
    for (double& d : duck) {
        if (duckDir_ < 0) {
            duck_ -= duckStep_;
            if (duck_ <= 0.0) { duck_ = 0.0; if (discretePending_) { copyDiscrete(p, pendingDiscrete_); discretePending_ = false; } duckDir_ = 1; }
        } else if (duckDir_ > 0) {
            duck_ += duckStep_;
            if (duck_ >= 1.0) { duck_ = 1.0; duckDir_ = 0; }
        }
        d = duck_;
    }

    // modulation sources
    double white[N], lfo[N], fEnv[N];
    const double lfoStep = p.lfoHz / irate_;
    for (int k = 0; k < N; ++k) {
        rng_ ^= rng_ << 13; rng_ ^= rng_ >> 7; rng_ ^= rng_ << 17;
        white[k] = static_cast<double>(rng_ >> 11) * (2.0 / 9007199254740992.0) - 1.0;
        lfoPhase_ = wrap(lfoPhase_ + lfoStep);
        lfo[k] = p.lfoSquare ? (lfoPhase_ < 0.5 ? 1.0 : -1.0) : 1.0 - 4.0 * std::fabs(lfoPhase_ - 0.5);
    }
    env(fEnv_, p.fA, p.fD, p.fS, choking_ ? 0.001 : p.releaseIsDecay ? p.fD / std::numbers::ln10 : 0.004, irate_, fEnv);

    // the tones' loudness: the loudest one's contour stands behind the filter (so that a singing filter ends with it), the others are mixed
    // into the filter relative to it
    const bool poly = count_ > 1, gliding = p.glideOn && p.glideSec > 0.0;
    const double glide = gliding ? glide_(p.glideSec / 3.0, [this](double sec) { return coef(sec, rate_); }) : 0.0;
    const double keyboardWas = poly ? track_ : tones_[0].pitch;
    double level[TONES][N], heard[TONES] {}, topLevel[N] {}, lowest = 1e9;
    std::array<int, TONES> playing {};
    int on[TONES] {}, count = 0; // on: the samples until it falls silent; there its oscillators stop, the loudest one's a sample later
    for (int n = 0; n < count_; ++n) {
        Tone& tone = tones_[static_cast<size_t>(n)];
        if (poly && !tone.sounding()) continue;
        playing[static_cast<size_t>(count++)] = n;
        const double velWas = tone.vel, pitchWas = tone.pitch;
        tone.vel += (tone.velTarget - tone.vel) * c;
        env(tone.aEnv, p.aA, p.aD, p.aS, tone.choked ? 0.001 : p.releaseIsDecay ? p.aD / std::numbers::ln10 : 0.004, irate_, level[n]);
        on[n] = N;
        while (poly && !tone.sounding() && on[n] > 0 && level[n][on[n] - 1] <= SILENT) --on[n];
        for (int k = 0; k < N; ++k) {
            level[n][k] *= velWas + (tone.vel - velWas) * (k + 1) / N;
            topLevel[k] = std::max(topLevel[k], level[n][k]);
        }
        if (gliding) tone.pitch += (tone.target - tone.pitch) * std::max(glide, tone.quick);
        else tone.pitch = tone.target;
        heard[n] = gliding ? pitchWas + (tone.pitch - pitchWas) * MIDDLE : tone.pitch;
        if (tone.gate || !poly) lowest = std::min(lowest, tone.pitch);
    }

    // oscillators (3 first: it modulates 1 and 2); a third one off the keyboard is one for all tones
    const bool modulates = p.oscMod || p.filterMod, by3 = modulates && !p.modLeftFilterEg;
    const auto stepOf = [&](Tone& own, size_t i, double semi) { // the phase's step per internal sample
        const double freq = 440.0 * own.ratio[i](semi, [](double v) { return std::exp2((v - 69.0) / 12.0); }) * footageFactor(p.osc[i].footage);
        return std::min(freq / irate_, 0.45);
    };
    const auto play = [&](Tone& own, size_t i, double dt, double gain, double* sum) {
#if defined(BTG_X64)
        if (avx2) addWaveWide(p.osc[i].wave, own.phase[i], dt, gain, sum);
        else
#endif
        addWave(p.osc[i].wave, own.phase[i], dt, gain, sum);
    };
    const auto advance = [](double& phase, double by) { phase += by; phase -= static_cast<int>(phase); };
    const auto mix = [&](const double* osc3, double* mod) {
        for (int k = 0; k < N; ++k) mod[k] = (1.0 - p.modMix) * (p.modLeftFilterEg ? fEnv[k] : osc3[k]) + p.modMix * (p.modRightLfo ? lfo[k] : white[k]);
    };
    double x[N] {}, mod[N] {}, common3[N] {};
    if (!p.osc3Kbd) {
        const double dt = stepOf(tones_[0], 2, 60.0 + 12.0 * p.octave + p.tuneSemi + p.osc[2].semi);
        if (p.osc[2].on || by3) play(tones_[0], 2, dt, 1.0, common3);
        advance(tones_[0].phase[2], N * dt);
        if (modulates) mix(common3, mod);
    }
    for (int at = 0; at < count; ++at) {
        const int n = playing[static_cast<size_t>(at)];
        Tone& tone = tones_[static_cast<size_t>(n)];
        if (on[n] < N && level[n][on[n]] == topLevel[on[n]]) ++on[n];
        double vib = 0.0;
        if (tone.vibSemi > 0.0 && now_ >= tone.vibStart) {
            const double step = 2.0 * PI * tone.vibHz / irate_;
            vib = tone.vibSemi * std::sin(tone.vibPhase + 1.5 * step); // the middle of the frame
            tone.vibPhase += N * step;
            if (tone.vibPhase > 2.0 * PI) tone.vibPhase -= 2.0 * PI;
        }
        const double base = heard[n] + vib + 12.0 * p.octave + p.tuneSemi;
        double sum[N] {}, own3[N] {}, ownMod[N];
        if (p.osc3Kbd) {
            const double dt = stepOf(tone, 2, base + p.osc[2].semi);
            if (by3) {
                play(tone, 2, dt, 1.0, own3);
                if (p.osc[2].on) for (int k = 0; k < N; ++k) sum[k] = p.osc[2].level * own3[k];
            } else if (p.osc[2].on) play(tone, 2, dt, p.osc[2].level, sum);
            advance(tone.phase[2], on[n] * dt);
            if (modulates) {
                mix(own3, ownMod);
                for (int k = 0; k < N; ++k) mod[k] += (poly ? level[n][k] : 1.0) * ownMod[k];
            }
        }
        for (size_t i = 0; i < 2; ++i) {
            const ModelDOsc& o = p.osc[i];
            const double semi = base + (i > 0 ? o.semi : 0.0);
            if (!p.oscMod) {
                const double dt = stepOf(tone, i, semi);
                if (o.on) play(tone, i, dt, o.level, sum);
                advance(tone.phase[i], on[n] * dt);
            } else for (int k = 0; k < N; ++k) { // modulated at the internal rate: the step changes with every sample
                const double dt = stepOf(tone, i, semi + (p.osc3Kbd ? ownMod[k] : mod[k]) * 12.0 * p.modAmount * p.modAmount);
                if (o.on) sum[k] += o.level * wave(o.wave, tone.phase[i], dt);
                if (k < on[n]) tone.phase[i] = wrap(tone.phase[i] + dt);
            }
        }
        for (int k = 0; k < N; ++k) x[k] += (poly ? level[n][k] : 1.0) * sum[k];
    }
    if (poly) {
        for (int k = 0; k < N; ++k) x[k] *= topLevel[k] > 0.0 ? 1.0 / topLevel[k] : 0.0;
        if (modulates && p.osc3Kbd)
            for (int k = 0; k < N; ++k) {
                double weights = 0.0;
                for (int at = 0; at < count; ++at) weights += level[playing[static_cast<size_t>(at)]][k];
                mod[k] = weights > 0.0 ? mod[k] / weights : 0.0;
            }
        if (lowest < 1e9) { track_ = trackJump_ ? lowest : track_ + (lowest - track_) * c; }
    }

    // mixer, drive (a soft knee and a lift of the low end, as the feedback of the output into the external input gives)
    if (!p.osc3Kbd && p.osc[2].on) for (int k = 0; k < N; ++k) x[k] += p.osc[2].level * common3[k];
    if (p.noiseOn)
        for (int k = 0; k < N; ++k) {
            double v = white[k];
            if (p.noisePink) {
                pink_[0] = 0.99765 * pink_[0] + white[k] * 0.0990460;
                pink_[1] = 0.96300 * pink_[1] + white[k] * 0.2965164;
                pink_[2] = 0.57000 * pink_[2] + white[k] * 1.0526913;
                v = (pink_[0] + pink_[1] + pink_[2] + white[k] * 0.1848) * 0.25;
            }
            x[k] += p.noiseLevel * v;
        }
    if (poly) for (double& v : x) v *= POLY_IN;
    if (p.driveOn) {
        const double gain = 1.0 + 3.0 * p.drive, shelf = shelfCoef_(80.0, [this](double hz) { return 1.0 - std::exp(-2.0 * PI * hz / irate_); });
        for (double& v : x) {
            // tanh with first-order antiderivative antialiasing (Parker et al., DAFx 2016): the mean of tanh between this input and the last
            const double xd = v * gain, F = saturation.lnCosh(xd), d = xd - driveLast_;
            v = std::fabs(d) < 1e-6 ? saturation.tanh(0.5 * (xd + driveLast_)) : (F - driveLastF_) / d;
            driveLast_ = xd;
            driveLastF_ = F;
            shelf_ += (v - shelf_) * shelf;
            v += shelf_ * 0.41 * p.drive;
        }
    }

    // the ladder
    const double keyboard = poly ? track_ : tones_[0].pitch, tracking = (p.kbd1 ? 1.0 / 3.0 : 0.0) + (p.kbd2 ? 2.0 / 3.0 : 0.0);
    const double cutoff = cutoffLog_ + tracking * (keyboard - 60.0) / 12.0;
    const double cutoffWas = trackJump_ ? cutoff : cutoffWas_, k4 = 5.0 * p.emphasis;
    cutoffWas_ = cutoff;
    trackJump_ = false;
    const double highest = (std::log2(0.45) + rateLog_ - POLE_LOW) * POLE_STEPS;
    double s0 = ladder_[0], s1 = ladder_[1], s2 = ladder_[2], s3 = ladder_[3];
    for (int k = 0; k < N; ++k) {
        double logHz = cutoffWas + (cutoff - cutoffWas) * (k + 1) / N + p.contourOct * fEnv[k];
        if (p.filterMod) logHz += mod[k] * 4.0 * p.modAmount;
        const double at = std::clamp((logHz - POLE_LOW) * POLE_STEPS, LOWEST, highest);
        const int cell = static_cast<int>(at);
        const double G = cubic(&pole_[2 * static_cast<size_t>(cell)], at - cell), b = 1.0 - G, G2 = G * G, G4 = G2 * G2;
        const double in = x[k] * (1.0 + 0.3 * k4);
        const double S = b * (G2 * G * s0 + G2 * s1 + G * s2 + s3);
        const double y4 = (G4 * in + S) / (1.0 + k4 * G4);
        // a little noise lets the singing start from silence: more where the loop can sing (k above 4), next to none elsewhere
        double u = saturation.tanh(in - k4 * y4) + white[k] * 1e-6;
        if (kick_ != 0.0) { if (k4 > 4.0) s3 += kick_; kick_ = 0.0; } // a filter that can sing starts at once (its last pole rings), as the ladder does from its own noise
        for (double* s : { &s0, &s1, &s2, &s3 }) { const double v = (u - *s) * G, y = v + *s; *s = y + v; u = y; }
        double y = u * (poly ? topLevel[k] / POLY_IN : level[0][k]) * p.volume * OUT_GAIN * duck[k];
        if (!std::isfinite(y)) { s0 = s1 = s2 = s3 = 0.0; y = 0.0; }
        out[k] = y;
    }
    ladder_[0] = s0; ladder_[1] = s1; ladder_[2] = s2; ladder_[3] = s3;
    now_ += N;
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
            now_ += N;
            continue;
        }
        double* const newest = hist_.data() + histAt_;
        frame(newest);
        std::copy(newest, newest + N, newest + TAPS + 1);
        histAt_ = histAt_ + N > TAPS ? 0 : histAt_ + N;
        out[f] = static_cast<float>(dot(fir_.data(), hist_.data() + histAt_, TAPS + 1)); // from the oldest value on
    }
}

} // namespace btg::detail
