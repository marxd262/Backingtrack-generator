// The Model D style synth block alone (modeld.h; docs/superpowers/plans/2026-12-20-synth-model-d.md, Task 1): pitch of every range and wave,
// aliasing, the ladder's slope, self-oscillation that follows the keyboard, contours, glide, legato, extremes, smoothing, choke, determinism.
#include "../src/loudness.h"
#include "../src/modeld.h"
#include "../src/simd.h"
#include "../src/sound_data.h"
#include "../src/synth_values.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

static int failures = 0, checks = 0;
#define CHECK(cond) \
    do { ++checks; if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

using namespace btg::detail;
static constexpr double PI = 3.14159265358979323846;

// ---------- helpers ----------
static std::vector<float> run(ModelD& m, int frames, int block = 256) {
    std::vector<float> out(static_cast<size_t>(frames));
    for (int at = 0; at < frames; at += block) m.render(out.data() + at, std::min(block, frames - at));
    return out;
}
static ModelDNote noteAt(double midi, int start, int dur, double vel = 1.0) { ModelDNote n; n.midi = midi; n.startFrame = start; n.durFrames = dur; n.vel = vel; return n; }
// a plain patch: oscillator 1 alone, filter wide open, no contour, loudness at once and held
static ModelDParams plain(ModelDWave wave = ModelDWave::saw, int footage = 8) {
    ModelDParams p;
    p.osc[0] = { footage, wave, 0.0, 0.25, true };
    p.cutoffHz = 20000.0;
    p.aA = 0.001; p.aD = 1.0; p.aS = 1.0;
    p.fA = 0.001; p.fD = 1.0; p.fS = 0.0;
    p.volume = 1.0;
    return p;
}
// the mean frequency from the rising zero crossings (interpolated) after the mean is removed, from `from` on
static double pitchOf(const std::vector<float>& x, double fs, size_t from) {
    double mean = 0;
    for (size_t i = from; i < x.size(); ++i) mean += x[i];
    mean /= static_cast<double>(x.size() - from);
    double first = -1, last = -1;
    int crossings = 0;
    for (size_t i = from + 1; i < x.size(); ++i) {
        const double a = x[i - 1] - mean, b = x[i] - mean;
        if (a < 0 && b >= 0) {
            const double t = static_cast<double>(i - 1) + a / (a - b);
            if (first < 0) first = t;
            last = t;
            ++crossings;
        }
    }
    return crossings > 1 ? fs * (crossings - 1) / (last - first) : 0.0;
}
static double cents(double f, double ref) { return 1200.0 * std::log2(f / ref); }
static void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const std::complex<double> w = std::polar(1.0, -2 * PI / static_cast<double>(len));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> u = 1;
            for (size_t k = 0; k < len / 2; ++k, u *= w) {
                const auto t = a[i + k + len / 2] * u;
                a[i + k + len / 2] = a[i + k] - t;
                a[i + k] += t;
            }
        }
    }
}
// magnitude spectrum (Blackman-Harris) of `n` frames from `from` on
static std::vector<double> spectrum(const std::vector<float>& x, size_t from, size_t n) {
    std::vector<std::complex<double>> a(n);
    for (size_t i = 0; i < n; ++i) {
        const double t = 2 * PI * static_cast<double>(i) / static_cast<double>(n - 1);
        const double w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
        a[i] = x[from + i] * w;
    }
    fft(a);
    std::vector<double> mag(n / 2);
    for (size_t i = 0; i < n / 2; ++i) mag[i] = std::abs(a[i]);
    return mag;
}
// power at frequency f, averaged over Hann-windowed blocks of 8192 (Welch)
static double powerAt(const std::vector<float>& x, double fs, double f, size_t from) {
    const size_t n = 8192;
    double sum = 0;
    int blocks = 0;
    for (size_t at = from; at + n <= x.size(); at += n / 2, ++blocks) {
        std::vector<std::complex<double>> a(n);
        for (size_t i = 0; i < n; ++i) a[i] = x[at + i] * (0.5 - 0.5 * std::cos(2 * PI * static_cast<double>(i) / static_cast<double>(n - 1)));
        fft(a);
        const size_t bin = static_cast<size_t>(std::lround(f * static_cast<double>(n) / fs));
        for (size_t b = bin - 3; b <= bin + 3; ++b) sum += std::norm(a[b]);
    }
    return sum / std::max(1, blocks);
}
static double rms(const std::vector<float>& x, size_t from, size_t to) {
    double s = 0;
    for (size_t i = from; i < to; ++i) s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / static_cast<double>(std::max<size_t>(1, to - from)));
}
static double peak(const std::vector<float>& x) { double m = 0; for (float v : x) m = std::max(m, static_cast<double>(std::fabs(v))); return m; }
static bool finite(const std::vector<float>& x) { return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); }); }
// the worst non-harmonic line below `upTo` Hz (above 40 Hz), in dB relative to the fundamental
static double worstAlias(const std::vector<float>& x, double fs, double f0, double lowHz, double upTo) {
    const size_t n = 32768;
    const std::vector<double> mag = spectrum(x, x.size() - n, n);
    const double binHz = fs / static_cast<double>(n);
    const double fund = *std::max_element(mag.begin() + static_cast<long>(f0 / binHz) - 4, mag.begin() + static_cast<long>(f0 / binHz) + 5);
    double worst = 0;
    for (size_t b = static_cast<size_t>(lowHz / binHz); b < static_cast<size_t>(upTo / binHz) && b < mag.size(); ++b) {
        const double f = static_cast<double>(b) * binHz, k = std::round(f / f0);
        if (k >= 1 && std::fabs(f - k * f0) < 8 * binHz) continue; // a harmonic and its window's main lobe
        worst = std::max(worst, mag[b]);
    }
    return 20 * std::log10(std::max(worst, 1e-30) / fund);
}

// the wide instructions and the portable twin: the same sound, every wave, one tone and a chord, low and high (steps near the limit)
static void twins(double fs) {
    const bool had = avx2;
    double worst = 0;
    for (const bool poly : { false, true })
        for (const ModelDWave w : { ModelDWave::tri, ModelDWave::triSaw, ModelDWave::saw, ModelDWave::revSaw, ModelDWave::square, ModelDWave::wide, ModelDWave::narrow })
            for (const int footage : { 32, 2 }) {
                std::vector<float> out[2];
                for (const bool wide : { false, true }) {
                    avx2 = had && wide;
                    ModelD m;
                    m.prepare(fs);
                    m.setPoly(poly, false);
                    ModelDParams p = plain(w, footage);
                    p.driveOn = true;
                    p.drive = 0.3;
                    m.set(p);
                    for (int v = 0; v < (poly ? 4 : 1); ++v) m.note(noteAt(footage == 2 ? 100 + 9 * v : 40 + 5 * v, 5, 4000));
                    out[wide] = run(m, 6000);
                }
                for (size_t i = 0; i < out[0].size(); ++i) worst = std::max(worst, static_cast<double>(std::fabs(out[0][i] - out[1][i])));
            }
    avx2 = had;
    CHECK(worst < 1e-6);
}

int main() {
    const double FS = 48000.0;
    twins(FS);
    // ---------- pitch: every range and wave, oscillator 1 alone; octave; oscillator 2 a fifth up ----------
    {
        const int foot[] = { -1, 32, 16, 8, 4, 2 };
        const ModelDWave waves[] = { ModelDWave::tri, ModelDWave::triSaw, ModelDWave::saw, ModelDWave::revSaw, ModelDWave::square, ModelDWave::wide, ModelDWave::narrow };
        double worst = 0;
        for (const int footage : foot)
            for (const ModelDWave w : waves) {
                ModelD m;
                m.prepare(FS);
                m.set(plain(w, footage));
                m.note(noteAt(57, 0, 1 << 30)); // A3: 8' = 220 Hz
                const double want = 220.0 * (footage < 0 ? 1.0 / 64 : 8.0 / footage);
                const int frames = footage < 0 ? static_cast<int>(FS * 12) : static_cast<int>(FS * 2);
                const double got = pitchOf(run(m, frames), FS, static_cast<size_t>(FS * 0.1));
                worst = std::max(worst, std::fabs(cents(got, want)));
                if (std::fabs(cents(got, want)) > 0.5) std::printf("pitch: footage %d wave %d: %.4f Hz, want %.4f\n", footage, static_cast<int>(w), got, want);
            }
        std::printf("pitch: worst %.3f cents over every range and wave\n", worst);
        CHECK(worst <= 0.5);
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain(ModelDWave::tri);
        p.octave = 2;
        m.set(p);
        m.note(noteAt(45, 0, 1 << 30)); // A2 two octaves up = 440
        CHECK(std::fabs(cents(pitchOf(run(m, 96000), FS, 4800), 440.0)) <= 0.5);
        ModelD two;
        two.prepare(FS);
        p = plain(ModelDWave::tri);
        p.osc[0].on = false;
        p.osc[1] = { 8, ModelDWave::tri, 7.0, 0.25, true };
        two.set(p);
        two.note(noteAt(57, 0, 1 << 30));
        CHECK(std::fabs(cents(pitchOf(run(two, 96000), FS, 4800), 220.0 * std::pow(2.0, 7.0 / 12))) <= 0.5);
    }
    // ---------- aliasing: a saw on C7, clean and driven at the lead's highest note ----------
    for (const double fs : { 44100.0, 96000.0 }) {
        ModelD m;
        m.prepare(fs);
        m.set(plain(ModelDWave::saw));
        m.note(noteAt(96, 0, 1 << 30)); // C7 = 2093 Hz
        const std::vector<float> x = run(m, static_cast<int>(fs * 1.5));
        const double f0 = 440.0 * std::pow(2.0, (96 - 69) / 12.0);
        const double low = worstAlias(x, fs, f0, 40, 10000), mid = worstAlias(x, fs, f0, 10000, 16000);
        std::printf("aliasing (saw C7, %.0f Hz): below 10 kHz %.1f dB, 10-16 kHz %.1f dB\n", fs, low, mid);
        CHECK(low <= -60 && mid <= -45);
    }
    {
        // the highest lead note with oscillator 2 at 2' + 7, drive full, filter open
        const double fs = 44100.0;
        ModelD m;
        m.prepare(fs);
        ModelDParams p = plain(ModelDWave::saw, 2);
        p.osc[0].on = false;
        p.osc[1] = { 2, ModelDWave::saw, 7.0, 0.6, true };
        p.drive = 1.0;
        p.driveOn = true;
        m.set(p);
        m.note(noteAt(84, 0, 1 << 30)); // C6 at 2' + 7: G8, 6272 Hz
        const std::vector<float> x = run(m, static_cast<int>(fs * 1.5));
        const double f0 = 440.0 * std::pow(2.0, (84 + 24 + 7 - 69) / 12.0);
        const double low = worstAlias(x, fs, f0, 40, 10000), mid = worstAlias(x, fs, f0, 10000, 16000);
        std::printf("aliasing driven (G8 %.0f Hz): below 10 kHz %.1f dB, 10-16 kHz %.1f dB\n", f0, low, mid);
        // Ruling (Task 1): -50 dB for this extreme (full drive on G8). The drive has antiderivative antialiasing; the tanh where the ladder
        // takes its input sits in the feedback and gets none (it would detune the singing filter). The clean tone keeps -60 dB.
        CHECK(low <= -50 && mid <= -45);
    }
    // ---------- the ladder's slope: noise, cutoff 1 kHz, no emphasis ----------
    {
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain();
        p.osc[0].on = false;
        p.noiseOn = true;
        p.noiseLevel = 0.1;
        p.cutoffHz = 1000.0;
        m.set(p);
        m.note(noteAt(60, 0, 1 << 30));
        const std::vector<float> x = run(m, static_cast<int>(FS * 8));
        const double at250 = powerAt(x, FS, 250, 4800), at1k = powerAt(x, FS, 1000, 4800), at4k = powerAt(x, FS, 4000, 4800);
        const double d1 = 10 * std::log10(at1k / at250), d4 = 10 * std::log10(at4k / at250);
        std::printf("filter: 1 kHz %.1f dB, 4 kHz %.1f dB against 250 Hz\n", d1, d4);
        CHECK(d1 <= -6 && d1 >= -15 && d4 <= -40);
    }
    // ---------- self-oscillation: from silence within 20 ms; follows the keyboard over the lead's range ----------
    {
        double worst = 0;
        bool startsSoon = true;
        for (int midi = 55; midi <= 84; midi += 3) {
            ModelD m;
            m.prepare(FS);
            ModelDParams p = plain();
            p.osc[0].on = false;
            p.emphasis = 1.0;
            p.kbd1 = p.kbd2 = true;
            p.cutoffHz = 440.0 / std::pow(2.0, 9.0 / 12); // A4 sings on MIDI 69 (the pivot is C4)
            m.set(p);
            m.note(noteAt(midi, 0, 1 << 30));
            const std::vector<float> x = run(m, static_cast<int>(FS * 1.5));
            if (rms(x, static_cast<size_t>(FS * 0.015), static_cast<size_t>(FS * 0.02)) < 0.01) startsSoon = false;
            const double want = 440.0 * std::pow(2.0, (midi - 69) / 12.0);
            worst = std::max(worst, std::fabs(cents(pitchOf(x, FS, static_cast<size_t>(FS * 0.5)), want)));
        }
        std::printf("self-oscillation: worst %.1f cents over MIDI 55-84, audible within 20 ms: %s\n", worst, startsSoon ? "yes" : "no");
        CHECK(worst <= 10 && startsSoon);
    }
    // ---------- contours ----------
    {
        // Ruling (Task 1): the attack time is the time to the peak (the Model D's contour charges to its top), checked to 15 %.
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain(ModelDWave::tri);
        p.aA = 0.2; p.aD = 0.2; p.aS = 0.5;
        m.set(p);
        m.note(noteAt(57, 0, static_cast<int>(FS * 1.0)));
        const std::vector<float> x = run(m, static_cast<int>(FS * 2));
        // the envelope from 5 ms blocks
        std::vector<double> e;
        for (size_t at = 0; at + 240 <= x.size(); at += 240) e.push_back(rms(x, at, at + 240));
        const size_t top = static_cast<size_t>(std::max_element(e.begin(), e.end()) - e.begin());
        const double topSec = static_cast<double>(top) * 0.005;
        const double sustain = e[static_cast<size_t>(0.9 / 0.005)] / e[top];
        std::printf("contour: peak at %.3f s (attack 0.2), sustain %.2f of the peak (0.5)\n", topSec, sustain);
        CHECK(std::fabs(topSec - 0.2) <= 0.03 && std::fabs(sustain - 0.5) <= 0.05);
        // release = decay: rings out with the decay time; off: below -60 dB after 30 ms
        for (const bool rd : { true, false }) {
            ModelD r;
            r.prepare(FS);
            ModelDParams q = plain(ModelDWave::tri);
            q.aD = 0.5; q.aS = 1.0; q.releaseIsDecay = rd;
            r.set(q);
            r.note(noteAt(57, 0, static_cast<int>(FS * 0.5)));
            const std::vector<float> y = run(r, static_cast<int>(FS * 1.5));
            const double before = rms(y, static_cast<size_t>(FS * 0.4), static_cast<size_t>(FS * 0.5));
            const double after30 = rms(y, static_cast<size_t>(FS * 0.53), static_cast<size_t>(FS * 0.54));
            const double after250 = rms(y, static_cast<size_t>(FS * 0.75), static_cast<size_t>(FS * 0.76));
            std::printf("release (release = decay %s): 30 ms %.1f dB, 250 ms %.1f dB\n", rd ? "on" : "off", 20 * std::log10(after30 / before + 1e-12), 20 * std::log10(after250 / before + 1e-12));
            if (rd) CHECK(after250 / before > 0.05 && after250 / before < 0.7);
            else CHECK(after30 / before < 0.001);
        }
        // a new note during the release starts without a jump (the contour goes on from where it is)
        ModelD again;
        again.prepare(FS);
        ModelDParams q = plain(ModelDWave::tri);
        q.cutoffHz = 400;
        q.aA = 0.05; q.aD = 0.5; q.aS = 1.0;
        again.set(q);
        again.note(noteAt(57, 0, static_cast<int>(FS * 0.3)));
        again.note(noteAt(57, static_cast<int>(FS * 0.35), static_cast<int>(FS * 0.3)));
        const std::vector<float> y = run(again, static_cast<int>(FS * 0.8));
        double step = 0, before = 0;
        for (size_t i = 1; i < y.size(); ++i) {
            const double d = std::fabs(y[i] - y[i - 1]);
            if (i < static_cast<size_t>(FS * 0.3)) before = std::max(before, d);
            else if (i >= static_cast<size_t>(FS * 0.35) && i < static_cast<size_t>(FS * 0.36)) step = std::max(step, d);
        }
        CHECK(step <= before * 1.05);
    }
    // ---------- glide ----------
    {
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain(ModelDWave::tri);
        p.glideOn = true;
        p.glideSec = 0.3;
        m.set(p);
        m.note(noteAt(45, 0, static_cast<int>(FS * 0.5)));     // A2: no glide on the first note
        m.note(noteAt(57, static_cast<int>(FS * 0.5), static_cast<int>(FS * 1.0)));
        const std::vector<float> x = run(m, static_cast<int>(FS * 1.5));
        const auto at = [&](double sec, double len) { std::vector<float> part(x.begin() + static_cast<long>(sec * FS), x.begin() + static_cast<long>((sec + len) * FS)); return pitchOf(part, FS, 0); };
        const double first = at(0.02, 0.1), early = at(0.5 + 0.04, 0.02), late = at(0.5 + 0.3, 0.05);
        std::printf("glide: first note %.1f Hz, after 50 ms %.1f Hz, after 300 ms %.1f Hz\n", first, early, late);
        CHECK(std::fabs(cents(first, 110.0)) < 5);
        CHECK(std::fabs(cents(late, 220.0)) < 100 && std::fabs(cents(early, 220.0)) > 600);
    }
    { // a sequence's tone reaches its pitch within a third of its length, however long the glide
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain(ModelDWave::tri);
        p.glideOn = true;
        p.glideSec = 0.75; // the classic lead's
        m.set(p);
        const double step = 0.15;
        for (int k = 0; k < 8; ++k) { ModelDNote n = noteAt(k % 2 ? 69 : 57, static_cast<int>(FS * step * k), static_cast<int>(FS * step * 0.8)); n.quick = true; m.note(n); }
        const std::vector<float> x = run(m, static_cast<int>(FS * step * 8));
        double off = 0;
        for (int k = 1; k < 8; ++k) {
            const std::vector<float> part(x.begin() + static_cast<long>((k + 0.3) * step * FS), x.begin() + static_cast<long>((k + 0.8) * step * FS));
            off = std::max(off, std::fabs(cents(pitchOf(part, FS, 0), k % 2 ? 440.0 : 220.0)));
        }
        std::printf("quick glide: at most %.0f cents off after a third of the tone\n", off);
        CHECK(off < 40);
    }
    // ---------- legato and the older note's end; the same at block sizes 1, 64, 256 ----------
    {
        std::vector<float> ref;
        bool same = true;
        for (const int block : { 256, 64, 1 }) {
            ModelD m;
            m.prepare(FS);
            ModelDParams p = plain(ModelDWave::tri);
            p.aA = 0.05; p.aD = 0.05; p.aS = 0.3;
            m.set(p);
            const int a = static_cast<int>(FS * 0.3), five = static_cast<int>(FS * 0.005);
            m.note(noteAt(57, 0, a + five));          // overlaps the next by 5 ms: legato
            m.note(noteAt(59, a, a));                 // ends exactly where the third starts: a new attack
            m.note(noteAt(60, 2 * a, a));
            const std::vector<float> x = run(m, static_cast<int>(FS * 1.0), block);
            if (ref.empty()) {
                ref = x;
                // legato: after the second (overlapped) start the contour stays on its sustain (0.3); after the third (adjacent) one it
                // attacks again, up towards the peak (1.0), from where it stands
                const double sustain = rms(x, static_cast<size_t>(a - FS * 0.04), static_cast<size_t>(a - FS * 0.03));
                const double held = rms(x, static_cast<size_t>(a + FS * 0.04), static_cast<size_t>(a + FS * 0.05));
                const double again = rms(x, static_cast<size_t>(2 * a + FS * 0.04), static_cast<size_t>(2 * a + FS * 0.05));
                std::printf("legato: sustain %.3f, 40 ms after the overlapped start %.3f, 40 ms after the adjacent start %.3f\n", sustain, held, again);
                CHECK(held < 1.25 * sustain && again > 2.0 * sustain);
            } else if (x != ref) same = false;
        }
        CHECK(same);
        // the older note's end does not release a newer one
        ModelD m;
        m.prepare(FS);
        m.set(plain(ModelDWave::tri));
        m.note(noteAt(57, 0, static_cast<int>(FS * 0.5)));
        m.note(noteAt(60, static_cast<int>(FS * 0.2), static_cast<int>(FS * 1.0)));
        const std::vector<float> x = run(m, static_cast<int>(FS * 1.0));
        CHECK(rms(x, static_cast<size_t>(FS * 0.7), static_cast<size_t>(FS * 0.8)) > 0.5 * rms(x, static_cast<size_t>(FS * 0.3), static_cast<size_t>(FS * 0.4)));
    }
    // ---------- extremes: everything up, a high note far above the cutoff's range, then silence ----------
    {
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain(ModelDWave::saw);
        for (auto& o : p.osc) { o.on = true; o.level = 1.0; }
        p.noiseOn = true; p.noiseLevel = 1.0;
        p.drive = 1.0; p.driveOn = true;
        p.emphasis = 1.0; p.contourOct = 4.0; p.kbd1 = p.kbd2 = true;
        p.fA = 0.001; p.fD = 2.0; p.fS = 1.0;
        p.oscMod = p.filterMod = true; p.modAmount = 1.0; p.modMix = 0.5;
        m.set(p);
        m.note(noteAt(96, 0, static_cast<int>(FS * 10)));
        const std::vector<float> x = run(m, static_cast<int>(FS * 20));
        const std::vector<float> tail(x.end() - static_cast<long>(FS * 2), x.end());
        std::printf("extremes: peak %.2f, finite %s, last 2 s silent %s\n", peak(x), finite(x) ? "yes" : "no", peak(tail) == 0 ? "yes" : "no");
        CHECK(peak(x) <= 2.0 && finite(x) && peak(tail) == 0.0 && !m.busy());
    }
    // ---------- short notes ----------
    {
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain(ModelDWave::saw);
        p.aA = 0.1;
        m.set(p);
        m.note(noteAt(57, 0, 0));
        m.note(noteAt(57, 100, 200));
        m.note(noteAt(60, 1000, 4800));
        m.note(noteAt(60, 2000, 4800));
        run(m, static_cast<int>(FS * 6)); // the release rings with the decay (1 s): 5 s and more to silence
        CHECK(!m.busy());
    }
    // ---------- smoothing: continuous values (difference signal), switches (a short duck) ----------
    {
        const auto play = [&](bool change, bool discrete) {
            ModelD m;
            m.prepare(FS);
            ModelDParams p = plain(ModelDWave::tri);
            p.cutoffHz = 3000;
            m.set(p);
            m.note(noteAt(57, 0, 1 << 30));
            std::vector<float> a = run(m, static_cast<int>(FS * 0.5));
            if (change) {
                if (discrete) { p.osc[0].wave = ModelDWave::narrow; p.osc[0].footage = 16; p.osc[1] = { 4, ModelDWave::saw, 3.0, 0.2, true }; p.kbd1 = true; }
                else { p.cutoffHz = 800; p.osc[0].level = 0.12; p.volume = 0.6; }
                m.set(p);
            }
            const std::vector<float> b = run(m, static_cast<int>(FS * 0.1));
            a.insert(a.end(), b.begin(), b.end());
            return a;
        };
        const std::vector<float> ref = play(false, false), cont = play(true, false), disc = play(true, true);
        const size_t at = static_cast<size_t>(FS * 0.5), ms = static_cast<size_t>(FS * 0.001);
        double jump = 0;
        for (size_t i = at; i < at + ms; ++i) jump = std::max(jump, static_cast<double>(std::fabs((cont[i] - ref[i]) - (cont[i - 1] - ref[i - 1]))));
        std::printf("smooth: continuous change, largest step of the difference in 1 ms %.4f of the peak\n", jump / peak(ref));
        CHECK(jump <= 0.01 * peak(ref));
        // Ruling (Task 1): a switch, wave or range cannot glide; it ducks: within 10 ms the level dips below -20 dB and comes back, never
        // above the peak (the difference criterion does not fit a waveform that jumps by itself).
        double low = 1e9;
        for (size_t i = at; i + 48 < at + 10 * ms; i += 48) low = std::min(low, rms(disc, i, i + 48));
        const double back = rms(disc, at + 20 * ms, at + 60 * ms);
        std::printf("smooth: switch, lowest 1 ms level %.4f against %.4f before, %.4f after\n", low, rms(ref, at - 40 * ms, at), back);
        double around = 0;
        for (size_t i = at; i < at + 10 * ms; ++i) around = std::max(around, static_cast<double>(std::fabs(disc[i])));
        double settled = 0;
        for (size_t i = at + 20 * ms; i < at + 60 * ms; ++i) settled = std::max(settled, static_cast<double>(std::fabs(disc[i])));
        CHECK(low < 0.1 * rms(ref, at - 40 * ms, at) && back > 0.01 && around <= 1.1 * std::max(peak(ref), settled));
    }
    // ---------- choke and cancelling ----------
    {
        ModelD m;
        m.prepare(FS);
        m.set(plain(ModelDWave::saw));
        m.note(noteAt(57, 0, 1 << 30));
        run(m, 4800);
        m.choke();
        const std::vector<float> x = run(m, 4800);
        CHECK(rms(x, 480, 960) < 0.001 && !m.busy());
        m.note(noteAt(57, 600, 4800));
        m.cancelPending();
        const std::vector<float> y = run(m, 9600);
        CHECK(peak(y) == 0.0);
    }
    // ---------- determinism: the same twice, and in pieces of 1, 64, 256 frames ----------
    {
        const auto play = [&](int block) {
            ModelD m;
            m.prepare(FS);
            ModelDParams p = plain(ModelDWave::saw);
            p.noiseOn = true; p.noiseLevel = 0.2; p.emphasis = 0.6; p.cutoffHz = 900; p.contourOct = 2; p.fD = 0.2;
            p.oscMod = true; p.modAmount = 0.3; p.modMix = 1.0;
            m.set(p);
            for (int i = 0; i < 8; ++i) m.note(noteAt(45 + i, i * 6000, 5000));
            return run(m, 60000, block);
        };
        const std::vector<float> a = play(256);
        CHECK(a == play(256) && a == play(64) && a == play(1) && peak(a) > 0.01);
    }
    // ---------- after silence: a note handed over early, its start in a later block, sounds the same whatever the blocks (the engine renders a
    // slot in blocks of its own size from the block where it hands the note over; found 2026-12-20 with the funk bass) ----------
    {
        const auto play = [&](int block) {
            ModelD m;
            m.prepare(FS);
            ModelDParams p = plain(ModelDWave::saw);
            p.noiseOn = true; p.noiseLevel = 0.1; p.aD = 0.05; p.aS = 0.0; p.releaseIsDecay = false;
            m.set(p);
            m.note(noteAt(45, 0, 2000));
            const int start = 12100, handed = start / block * block; // as the engine: handed over at the start of the block it starts in
            std::vector<float> out = run(m, handed, block);  // the first note rings out and falls silent
            m.note(noteAt(52, start - handed, 2000));
            const std::vector<float> next = run(m, 21000 - handed, block);
            out.insert(out.end(), next.begin(), next.end());
            return out;
        };
        const std::vector<float> a = play(256), b = play(64);
        size_t at = a.size();
        for (size_t i = 0; i < a.size(); ++i) if (a[i] != b[i]) { at = i; break; }
        std::printf("after silence: blocks of 256 and 64 differ from frame %zu (%zu: none)\n", at, a.size());
        CHECK(at == a.size() && peak(a) > 0.01);
    }
    // ---------- several tones at once (chords and pad; docs/superpowers/plans/2026-12-25-poly-synth.md) ----------
    const auto soft = [] { // three triangles below a closed filter: no edges of their own, so that a click stands out
        ModelDParams p = plain(ModelDWave::tri);
        for (int i = 0; i < 3; ++i) p.osc[static_cast<size_t>(i)] = { 8, ModelDWave::tri, i * 0.04, 0.5, true };
        p.cutoffHz = 900.0; p.aA = 0.02; p.aD = 0.3; p.aS = 0.7;
        return p;
    };
    const auto poly = [&](const ModelDParams& p, bool tied) { auto m = std::make_unique<ModelD>(); m->prepare(FS); m->setPoly(true, tied); m->set(p); return m; };
    const auto stepIn = [](const std::vector<float>& x, double from, double to) {
        double m = 0;
        for (size_t i = static_cast<size_t>(from * 48000); i < static_cast<size_t>(to * 48000); ++i) m = std::max(m, static_cast<double>(std::fabs(x[i] - x[i - 1])));
        return m;
    };
    {
        // each of four tones on its pitch: the phase of its first partial over one second
        ModelDParams p = plain(ModelDWave::tri);
        auto m = poly(p, false);
        const double chord[] = { 57, 60, 64, 67 };
        for (const double midi : chord) m->note(noteAt(midi, 0, 1 << 30));
        const std::vector<float> x = run(*m, static_cast<int>(FS * 3));
        double worst = 0, low = 1e9, high = -1e9;
        for (const double midi : chord) {
            const double f = 440.0 * std::pow(2.0, (midi - 69) / 12.0);
            const auto at = [&](double from) {
                std::complex<double> sum = 0;
                const size_t n = 24000, start = static_cast<size_t>(from * FS);
                for (size_t i = 0; i < n; ++i) sum += static_cast<double>(x[start + i]) * (0.5 - 0.5 * std::cos(2 * PI * static_cast<double>(i) / n)) * std::polar(1.0, -2 * PI * f * static_cast<double>(start + i) / FS);
                return sum;
            };
            const std::complex<double> a = at(1.0), b = at(2.0);
            worst = std::max(worst, std::fabs(cents(f + std::arg(b / a) / (2 * PI), f)));
            low = std::min(low, 20 * std::log10(std::abs(a)));
            high = std::max(high, 20 * std::log10(std::abs(a)));
        }
        std::printf("four tones: worst %.3f cents, levels within %.1f dB\n", worst, high - low);
        CHECK(worst <= 1.0 && high - low < 3.0);
        // aliasing: four saws in octaves up to C8, every partial a multiple of the lowest
        auto h = poly(plain(ModelDWave::saw), false);
        for (const double midi : { 72.0, 84.0, 96.0, 108.0 }) h->note(noteAt(midi, 0, 1 << 30));
        const std::vector<float> y = run(*h, static_cast<int>(FS * 1.5));
        const double f0 = 440.0 * std::pow(2.0, (72 - 69) / 12.0), below = worstAlias(y, FS, f0, 40, 10000), mid = worstAlias(y, FS, f0, 10000, 16000);
        std::printf("aliasing of four saws up to C8: below 10 kHz %.1f dB, 10-16 kHz %.1f dB\n", below, mid);
        CHECK(below <= -60 && mid <= -45);
    }
    {
        // four tones in one saturating filter stay a chord: little beside their own partials
        ModelDParams p = plain();
        p.osc[0].level = 0.7; p.cutoffHz = 1500.0; p.emphasis = 0.6;
        auto m = poly(p, false);
        const int hz[] = { 202, 254, 298, 402 };
        for (const int f : hz) m->note(noteAt(69 + 12 * std::log2(f / 440.0), 0, 1 << 30));
        const std::vector<float> x = run(*m, 48000);
        double on = 0, off = 0;
        for (int f = 30; f < 3000; f += 2) {
            std::complex<double> sum = 0, z = 1;
            const std::complex<double> w = std::polar(1.0, -2 * PI * f / FS);
            for (size_t i = 24000; i < 48000; ++i) { sum += static_cast<double>(x[i]) * z; z *= w; }
            (std::any_of(std::begin(hz), std::end(hz), [&](int tone) { return f % tone == 0; }) ? on : off) += std::norm(sum);
        }
        std::printf("a chord's growl: %.1f dB beside its partials\n", 10 * std::log10(off / on));
        CHECK(off < on * 0.004);
    }
    {
        // tones that come, go and glide make no click: Am, then F over its common tones, then silence
        for (const bool tied : { false, true }) for (const double glide : { 0.0, 0.15 }) {
            ModelDParams p = soft();
            p.glideOn = glide > 0; p.glideSec = glide;
            auto m = poly(p, tied);
            for (const double midi : { 57.0, 60.0, 64.0 }) m->note(noteAt(midi, 0, 48000));
            for (const double midi : { 57.0, 60.0, 65.0, 69.0 }) m->note(noteAt(midi, 48000, 48000));
            const std::vector<float> x = run(*m, static_cast<int>(FS * 3));
            const double calm = stepIn(x, 0.5, 0.9), change = stepIn(x, 0.98, 1.2), end = stepIn(x, 1.98, 2.3);
            std::printf("steps (%s, glide %.2f): held %.5f, change %.5f, end %.5f\n", tied ? "pad" : "chords", glide, calm, change, end);
            CHECK(finite(x) && change <= 2.0 * calm && end <= 2.0 * calm && peak(x) > 0.01);
        }
    }
    {
        // a pad's common tone sounds on, a chord's strike starts it anew
        const auto around = [&](bool tied) {
            ModelDParams p = soft();
            p.aS = 0.3;
            auto m = poly(p, tied);
            m->note(noteAt(57, 0, 48000));
            m->note(noteAt(57, 48000, 48000));
            const std::vector<float> x = run(*m, static_cast<int>(FS * 1.5));
            return rms(x, static_cast<size_t>(FS * 1.03), static_cast<size_t>(FS * 1.08)) / rms(x, static_cast<size_t>(FS * 0.9), static_cast<size_t>(FS * 0.95));
        };
        const double lying = around(true), struck = around(false);
        std::printf("the same tone again: pad %.2f of its level, chord %.2f\n", lying, struck);
        CHECK(std::fabs(lying - 1) < 0.1 && struck > 1.8);
        // a jump lets it go: the same tone that comes back while it rings out begins anew, however long its note was
        {
            ModelDParams p = soft();
            p.aS = 0.3; p.aD = 2.0;
            auto m = poly(p, true);
            m->note(noteAt(57, 0, 480000));
            run(*m, 48000 * 5);
            m->release();
            run(*m, 9600);
            m->note(noteAt(57, 0, 48000));
            const std::vector<float> back = run(*m, 9600);
            const double again = rms(back, 2400, 4800) / rms(back, 0, 48);
            std::printf("back after a jump: %.2f of what still rang\n", again);
            CHECK(again > 1.8);
        }
        // a factory pad's tone stands with the chord that changes: a second's slide under it blurred the change
        for (const Json& pr : synthData().at("presets")) if (pr.at("kind") == "pad") {
            const ModelDParams d = modelDParams(parseTuning(Json::object({ { "synth/pad", synthTuningValues(pr.at("values")) } }).dump()).at("synth/pad"));
            CHECK(!d.glideOn || d.glideSec <= 0.125);
        }
        // with glide a pad's changed tone moves over; without, it is on its new pitch at once
        ModelDParams p = plain(ModelDWave::tri);
        p.glideOn = true; p.glideSec = 0.3;
        auto m = poly(p, true);
        m->note(noteAt(57, 0, 48000));
        m->note(noteAt(59, 48000, 96000));
        const std::vector<float> x = run(*m, static_cast<int>(FS * 3));
        const std::vector<float> early(x.begin() + 48500, x.begin() + 52000);
        const double soon = pitchOf(early, FS, 0), late = pitchOf(x, FS, static_cast<size_t>(FS * 2.2));
        CHECK(soon < 440.0 * std::pow(2.0, (58.5 - 69) / 12.0) && std::fabs(cents(late, 440.0 * std::pow(2.0, (59 - 69) / 12.0))) < 5);
    }
    {
        // the same at any block size, also with more notes than it has tones
        const auto play = [&](int block) {
            ModelDParams p = soft();
            p.noiseOn = true; p.noiseLevel = 0.05; p.filterMod = true; p.modAmount = 0.2; p.modMix = 1.0; p.aD = 1.0;
            auto m = poly(p, false);
            std::vector<float> out;
            for (int k = 0; k < 6; ++k) {
                // strummed, each note handed over in the block it starts in, as the engine does; 53 + k comes again in the next chord
                for (int at = 0; at < 12800; at += block) {
                    for (int j = 0; j < 4; ++j) if (const int start = 100 + 70 * j; start >= at && start < at + block) m->note(noteAt(50 + 3 * j + k, start - at, 9000));
                    const std::vector<float> x = run(*m, block, block);
                    out.insert(out.end(), x.begin(), x.end());
                }
            }
            return out;
        };
        const std::vector<float> a = play(256), b = play(64);
        CHECK(a == b && finite(a) && peak(a) > 0.01);
        auto m = poly(soft(), false);
        for (int j = 0; j < 12; ++j) m->note(noteAt(45 + 4 * j, 0, 24000));
        const std::vector<float> x = run(*m, 96000);
        CHECK(finite(x) && peak(x) > 0.01 && rms(x, 90000, 96000) == 0.0);
        m->note(noteAt(57, 0, 1 << 30));
        run(*m, 4800);
        m->choke();
        const std::vector<float> gone = run(*m, 4800);
        CHECK(rms(gone, 1000, 4800) < 1e-4 && !m->busy());
    }
    // ---------- cost ----------
    {
        ModelD m;
        m.prepare(FS);
        ModelDParams p = plain(ModelDWave::saw);
        for (auto& o : p.osc) { o.on = true; o.level = 0.3; }
        p.driveOn = true; p.drive = 0.5; p.emphasis = 0.5;
        m.set(p);
        m.note(noteAt(45, 0, 1 << 30));
        const auto t0 = std::chrono::steady_clock::now();
        run(m, static_cast<int>(FS * 10));
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("cost: 10 s of sound in %.1f ms (%.2f %% of one core)\n", sec * 1000, sec * 10);
        for (const int tones : { 4, 8 }) {
            auto many = poly(p, false);
            for (int j = 0; j < tones; ++j) many->note(noteAt(48 + 3 * j, 0, 1 << 30));
            const auto from = std::chrono::steady_clock::now();
            run(*many, static_cast<int>(FS * 10));
            std::printf("cost of %d tones: %.2f %% of one core\n", tones, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() * 10);
        }
    }
    // ---------- the front's values (Task 2): laws, defaults, the way to the player as numbers ----------
    {
        const Json& specs = synthData().at("values");
        const std::vector<std::string> keys { "tune", "octave", "glide", "glideOn", "modMix", "modLeft", "modRight", "lfoRate", "lfoShape", "modAmount", "oscMod",
            "filterMod", "osc1Range", "osc1Wave", "osc2Range", "osc2Freq", "osc2Wave", "osc3Range", "osc3Freq", "osc3Wave", "osc3Kbd", "mix1", "mix1On", "mix2",
            "mix2On", "mix3", "mix3On", "noise", "noiseOn", "noisePink", "drive", "driveOn", "cutoff", "emphasis", "contour", "kbd1", "kbd2", "fAttack", "fDecay",
            "fSustain", "aAttack", "aDecay", "aSustain", "decayOn", "volume", "chorus", "trim" };
        std::vector<std::string> named;
        bool complete = true;
        for (const Json& v : specs) {
            named.push_back(v.at("key").get<std::string>());
            const bool choice = v.contains("choices"), sw = v.contains("switch"), law = v.contains("law");
            if (!v.contains("default") || (choice + sw + law) != 1 || (law && !(v.contains("min") && v.contains("max")))) complete = false;
        }
        CHECK(named == keys && complete);
        // as numbers: every key a number, and parseTuning keeps them all
        Json values = Json::object({ { "osc1Wave", "narrow" }, { "modLeft", "filterEg" }, { "noisePink", true }, { "osc2Range", "lo" }, { "cutoff", 2.5 }, { "fAttack", 200 } });
        const Json numbers = synthTuningValues(values);
        bool allNumbers = numbers.size() == keys.size();
        for (const auto& [k, n] : numbers.items()) if (!n.is_number()) allNumbers = false;
        const Tuning tuned = parseTuning(Json::object({ { "synth/bass", numbers } }).dump());
        CHECK(allNumbers && tuned.count("synth/bass") && tuned.at("synth/bass").size() == keys.size());
        const ModelDParams p = modelDParams(tuned.at("synth/bass"));
        CHECK(p.osc[0].wave == ModelDWave::narrow && p.modLeftFilterEg && p.noisePink && p.osc[1].footage == -1 && std::fabs(p.fA - 0.2) < 1e-9);
        CHECK(std::fabs(p.cutoffHz / (20.0 * std::pow(1000.0, 0.75)) - 1) < 1e-9);
        // the defaults; out of range and wrong values
        const ModelDParams d = modelDParams({});
        CHECK(d.osc[0].wave == ModelDWave::saw && d.osc[0].footage == 8 && d.osc[0].on && std::fabs(d.osc[0].level - 1.0) < 1e-9 && !d.osc[1].on && d.osc3Kbd);
        CHECK(std::fabs(d.cutoffHz / 630.0 - 1) < 0.05 && std::fabs(d.volume - 0.49 * 8.0) < 1e-9 && d.releaseIsDecay && std::fabs(d.aS - 1.0) < 1e-9);
        CHECK(std::fabs(modelDParams({ { "cutoff", 99.0 } }).cutoffHz - 20000.0) < 1e-6 && std::fabs(modelDParams({ { "cutoff", -5.0 } }).cutoffHz - 20.0) < 1e-6);
        CHECK(modelDParams({ { "osc1Wave", 99.0 } }).osc[0].wave == ModelDWave::saw && modelDParams({ { "osc3Wave", 1.0 } }).osc[2].wave == ModelDWave::revSaw);
        CHECK(synthTuningValues(Json::object({ { "cutoff", "x" }, { "osc1Wave", "foo" } })).at("osc1Wave") == 2 && synthTuningValues(Json::object({ { "cutoff", "x" } })).at("cutoff") == 0);
        bool marks = true;
        for (const double ms : { 10.0, 200.0, 600.0, 1000.0, 5000.0, 10000.0 }) if (std::fabs(modelDParams({ { "aDecay", ms } }).aD - ms / 1000) > 1e-12) marks = false;
        CHECK(marks);
        bool presetsComplete = true;
        for (const Json& pr : synthData().at("presets")) for (const std::string& k : keys) if (!pr.at("values").contains(k)) presetsComplete = false;
        CHECK(presetsComplete && synthData().at("presets").size() >= 2);
    }
    // ---------- the ear's weighting: the standard's own numbers (BS.1770-4: a 997 Hz sine reads 0.69 dB high, 48 kHz) and the same curve at 44.1 kHz ----------
    {
        const auto gain = [](double hz, double fs) {
            std::vector<float> x(static_cast<size_t>(fs));
            for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(std::sin(2 * PI * hz * static_cast<double>(i) / fs));
            return kLevelDb(x.data(), x.size(), fs, x.size() / 2) + 10 * std::log10(2.0);
        };
        CHECK(std::fabs(gain(997, 48000) - 0.691) < 0.02 && std::fabs(gain(10000, 48000) - 4.0) < 0.1 && gain(20, 48000) < -10);
        CHECK(std::fabs(gain(997, 44100) - gain(997, 48000)) < 0.02 && std::fabs(gain(40, 44100) - gain(40, 48000)) < 0.02);
    }
    // ---------- every bass of the factory sounds on a short note (funk: 150 ms) as it does on a long one, and none is lost beside the others ----------
    {
        std::vector<double> shorts;
        for (const Json& pr : synthData().at("presets")) {
            if (pr.at("kind") != "bass") continue;
            const ModelDParams p = modelDParams(parseTuning(Json::object({ { "synth/bass", synthTuningValues(pr.at("values")) } }).dump()).at("synth/bass"));
            const auto heard = [&](double seconds) { // the note's own time, over the low strings
                double sum = 0;
                for (const double midi : { 28.0, 33.0, 40.0 }) {
                    ModelD m;
                    m.prepare(FS);
                    m.set(p);
                    m.note(noteAt(midi, 0, static_cast<int>(FS * seconds)));
                    const std::vector<float> x = run(m, static_cast<int>(FS * seconds));
                    sum += std::pow(10.0, kLevelDb(x.data(), x.size(), FS) / 10);
                }
                return 10 * std::log10(sum / 3);
            };
            const double brief = heard(0.15), held = heard(1.0);
            std::printf("bass preset %-12s 150 ms %6.1f dB, 1 s %6.1f dB\n", pr.at("id").get<std::string>().c_str(), brief, held);
            CHECK(brief > held - 4);
            shorts.push_back(brief);
            // two low oscillators a little apart, or one against the other, take the root away for a bar at a time: an even line stays even
            double most = -200, least = 200;
            {
                ModelD m;
                m.prepare(FS);
                m.set(p);
                const int step = static_cast<int>(FS / 4);
                std::vector<float> x;
                for (int k = 0; k < 40; ++k) {
                    m.note(noteAt(33, 0, step));
                    const std::vector<float> one = run(m, step);
                    x.insert(x.end(), one.begin(), one.end());
                }
                for (size_t bar = 0; bar < 5; ++bar) {
                    const double level = kLevelDb(x.data() + bar * 8 * static_cast<size_t>(step), 8 * static_cast<size_t>(step), FS);
                    most = std::max(most, level);
                    least = std::min(least, level);
                }
            }
            std::printf("bass preset %-12s five bars of eighths within %.1f dB\n", pr.at("id").get<std::string>().c_str(), most - least);
            CHECK(most - least < 4);
        }
        std::vector<double> sorted = shorts;
        std::sort(sorted.begin(), sorted.end());
        const double middle = sorted[sorted.size() / 2];
        CHECK(shorts.size() == 10);
        for (const double x : shorts) CHECK(std::fabs(x - middle) < 8); // the sub bass, all below 100 Hz, stays the quietest (7.4); the lost ones lay 18 and 29 below the finger bass
    }
    std::printf("modeld: %d of %d checks wrong\n", failures, checks);
    return failures == 0 ? 0 : 1;
}
