// The layer effects alone (guitar_fx.h; Task 19: mod_fx.h): Chromium's nodes as the web app's chains use them (phase-4-design.md 4, 5).
#include "../src/guitar_fx.h"
#include "../src/mod_fx.h"
#include "../src/simd.h"
#include "../src/tape.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>
#include <vector>

static int failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

using namespace btg::detail;

// The tape and the crackle on the sum (tape.h; docs/superpowers/plans/2026-12-28-lofi.md, task 1).
struct Stereo { std::vector<float> l, r; };
static Stereo sine(double hz, double amp, double seconds, double sr) {
    Stereo s { std::vector<float>(static_cast<size_t>(seconds * sr)), {} };
    for (size_t i = 0; i < s.l.size(); ++i) s.l[i] = static_cast<float>(amp * std::sin(2 * 3.14159265358979 * std::fmod(hz * static_cast<double>(i) / sr, 1.0)));
    s.r = s.l;
    return s;
}
static void play(Tape& tape, Stereo& s, size_t from, size_t to, const TapeParams& p, bool sounding, size_t chunk = 256) {
    for (size_t at = from; at < to; at += chunk) {
        const size_t n = std::min(chunk, to - at);
        tape.process(s.l.data() + at, s.r.data() + at, static_cast<int>(n), p, sounding);
    }
}
static double rms(const std::vector<float>& x, size_t from, size_t to) {
    double sum = 0;
    for (size_t i = from; i < to; ++i) sum += static_cast<double>(x[i]) * x[i];
    return std::sqrt(sum / static_cast<double>(to - from));
}
static double dB(double x) { return 20 * std::log10(x + 1e-30); }
static double largestStep(const std::vector<float>& x, size_t from, size_t to) {
    double top = 0;
    for (size_t i = std::max<size_t>(from, 1); i < to; ++i) top = std::max(top, std::fabs(static_cast<double>(x[i]) - x[i - 1]));
    return top;
}
static void tapeChecks() {
    const double sr = 48000;
    const auto at = [&](double seconds) { return static_cast<size_t>(seconds * sr); };
    { // off is the input, bit for bit
        Tape tape;
        tape.prepare(sr);
        Stereo s { std::vector<float>(at(1)), std::vector<float>(at(1)) };
        unsigned seed = 7;
        for (size_t i = 0; i < s.l.size(); ++i) { seed = seed * 1664525u + 1013904223u; s.l[i] = static_cast<float>(seed >> 8) / 8388608.0f - 1.0f; s.r[i] = -0.5f * s.l[i]; }
        const Stereo before = s;
        tape.start();
        play(tape, s, 0, s.l.size(), {}, true);
        CHECK(s.l == before.l && s.r == before.r);
    }
    for (const auto& [knob, low, high] : { std::tuple(0.25, 4.0, 6.0), std::tuple(1.0, 16.0, 25.0) }) { // the pitch in cents, from the rising zero crossings of 1 kHz
        Tape tape;
        tape.prepare(sr);
        Stereo s = sine(1000, 0.25, 20, sr);
        tape.start();
        play(tape, s, 0, s.l.size(), { knob, 0 }, true);
        std::vector<double> crossings;
        for (size_t i = 1; i < s.l.size(); ++i) if (s.l[i - 1] < 0 && s.l[i] >= 0) crossings.push_back(static_cast<double>(i) - s.l[i] / (static_cast<double>(s.l[i]) - s.l[i - 1]));
        double top = 0, sum = 0;
        int n = 0;
        for (size_t i = 10; i + 10 < crossings.size(); i += 10, ++n) { // ten periods: 10 ms
            const double cents = 1200 * std::log2(10 * sr / 1000 / (crossings[i + 10] - crossings[i]));
            top = std::max(top, std::fabs(cents));
            sum += cents;
        }
        CHECK(top > low && top <= high && std::fabs(sum / n) < 0.5);
        std::printf("tape %.2f: at most %.2f cents, %.3f on average\n", knob, top, sum / n);
    }
    const auto change = [&](double hz, double knob) { // of the level in dB
        Tape tape;
        tape.prepare(sr);
        Stereo s = sine(hz, 0.25, 3, sr);
        const double before = rms(s.l, at(1), at(3));
        tape.start();
        play(tape, s, 0, s.l.size(), { knob, 0 }, true);
        return dB(rms(s.l, at(1), at(3))) - dB(before);
    };
    CHECK(std::fabs(change(1000, 0.25)) < 0.5);
    CHECK(change(12000, 0.25) < -3);
    CHECK(change(8000, 1) < -9);
    { // turning it, with jumps from one end to the other, does not click; and back at 0 it is the input again
        Tape tape;
        tape.prepare(sr);
        Stereo s = sine(100, 0.5, 6, sr);
        const Stereo before = s;
        const double step = largestStep(s.l, 0, at(1));
        tape.start();
        for (int k = 0; k < 6; ++k) play(tape, s, at(0.5 * k), at(0.5 * (k + 1)), { k % 2 ? 1.0 : 0.0, 0 }, true);
        play(tape, s, at(3), s.l.size(), {}, true);
        CHECK(largestStep(s.l, 0, s.l.size()) < 1.5 * step);
        CHECK(std::equal(s.l.begin() + static_cast<long>(at(5.5)), s.l.end(), before.l.begin() + static_cast<long>(at(5.5))));
        CHECK(rms(s.l, at(1), at(3)) > 0);
        Stereo twin = before; // the cut of the blocks changes nothing
        Tape other;
        other.prepare(sr);
        other.start();
        for (int k = 0; k < 6; ++k) play(other, twin, at(0.5 * k), at(0.5 * (k + 1)), { k % 2 ? 1.0 : 0.0, 0 }, true, 77);
        play(other, twin, at(3), twin.l.size(), {}, true, 77);
        CHECK(twin.l == s.l && twin.r == s.r);
    }
    { // a new start in the middle of a tone does not click, and soon sounds as a fresh one
        Tape tape, fresh;
        tape.prepare(sr);
        fresh.prepare(sr);
        Stereo s = sine(100, 0.5, 4, sr), t = s;
        const double step = largestStep(s.l, 0, at(1));
        tape.start();
        play(tape, s, 0, at(2.3), { 1, 0 }, true);
        tape.start();
        play(tape, s, at(2.3), s.l.size(), { 1, 0 }, true);
        CHECK(largestStep(s.l, 0, s.l.size()) < 1.5 * step);
        fresh.start();
        play(fresh, t, at(2.3), t.l.size(), { 1, 0 }, true);
        double off = 0;
        for (size_t i = at(2.36); i < s.l.size(); ++i) off = std::max(off, std::fabs(static_cast<double>(s.l[i]) - t.l[i]));
        CHECK(off < 1e-5);
    }
    { // after a stop the next song has its own tape from its first frame, and after another sample rate its own filter
        const auto song = [&](Tape& tape, double rate, const TapeParams& p) {
            Stereo s = sine(3000, 0.5, 2, rate);
            tape.start();
            play(tape, s, 0, s.l.size(), p, true);
            return s.l;
        };
        const auto alone = [&](double rate, const TapeParams& p) { Tape tape; tape.prepare(rate); return song(tape, rate, p); };
        for (const auto& [before, now] : { std::pair(1.0, 0.0), std::pair(0.0, 1.0), std::pair(1.0, 0.25) }) {
            Tape tape;
            tape.prepare(sr);
            song(tape, sr, { before, before });
            tape.clear();
            CHECK(song(tape, sr, { now, now }) == alone(sr, { now, now }));
        }
        Tape tape;
        tape.prepare(96000);
        song(tape, 96000, { 0.5, 0 });
        tape.prepare(sr);
        CHECK(song(tape, sr, { 0.5, 0 }) == alone(sr, { 0.5, 0 }));
    }
    { // the crackle: only while the song plays, louder with the knob, never the same again but the same at every start
        const auto noise = [&](Tape& tape, double knob, double seconds, bool sounding) {
            Stereo s { std::vector<float>(at(seconds)), std::vector<float>(at(seconds)) };
            play(tape, s, 0, s.l.size(), { 0, knob }, sounding);
            return s;
        };
        Tape tape;
        tape.prepare(sr);
        tape.start();
        const Stereo first = noise(tape, 0.35, 60, true), second = noise(tape, 0.35, 60, true), after = noise(tape, 0.35, 1, false);
        CHECK(first.l != second.l && first.l != first.r);
        CHECK(std::all_of(after.l.begin() + static_cast<long>(at(0.02)), after.l.end(), [](float x) { return x == 0.0f; }));
        CHECK(largestStep(after.l, 0, after.l.size()) < 0.05);
        const double level = dB(rms(first.l, 0, first.l.size())), peak = dB(*std::max_element(first.l.begin(), first.l.end()));
        CHECK(level > -72 && level < -52 && peak > -45 && peak < -30);
        std::printf("crackle 0.35: %.1f dBFS, peak %.1f\n", level, peak);
        tape.start();
        const Stereo again = noise(tape, 0.35, 60, true);
        CHECK(std::equal(first.l.begin() + static_cast<long>(at(0.1)), first.l.end(), again.l.begin() + static_cast<long>(at(0.1))));
        double before = -200;
        for (const double knob : { 0.1, 0.35, 0.7, 1.0 }) {
            Tape one;
            one.prepare(sr);
            one.start();
            const double now = dB(rms(noise(one, knob, 20, true).l, 0, at(20)));
            CHECK(now > before + 4);
            before = now;
        }
        CHECK(before < -38);
    }
}

int main() {
    tapeChecks();
    // Fir runs a block at once and gives the bits of its definition, y[n] = sum k[j]·x[n - j] in float from the oldest term to the newest, however the input is
    // cut, with the wide instructions and without. Red when the terms are added in another order or fused.
    {
        std::vector<float> kernel(Fir::K), x(3000), y(x.size()), expected(x.size());
        unsigned seed = 1;
        const auto noise = [&] { seed = seed * 1664525u + 1013904223u; return static_cast<float>(seed >> 8) / 8388608.0f - 1.0f; };
        for (float& v : kernel) v = noise();
        for (float& v : x) v = noise();
        for (size_t n = 0; n < x.size(); ++n) {
            volatile float sum = 0.0f; // each step rounded to float
            for (size_t j = Fir::K; j-- > 0;) { volatile float term = n >= j ? kernel[j] * x[n - j] : 0.0f; sum = sum + term; }
            expected[n] = sum;
        }
        const bool wide = avx2;
        for (const bool on : { wide, false }) {
            avx2 = on;
            for (const size_t cut : { size_t { 1 }, size_t { 7 }, size_t { 64 }, size_t { 100 }, size_t { Fir::RUN } }) {
                Fir fir;
                fir.kernel = kernel.data();
                for (size_t at = 0; at < x.size(); at += cut) {
                    const size_t n = std::min(cut, x.size() - at);
                    std::copy_n(x.begin() + static_cast<long>(at), n, fir.entry());
                    fir.run(y.data() + at, static_cast<int>(n));
                }
#if defined(BTG_X64) // an ARM compiler fuses the portable loop
                CHECK(y == expected);
#endif
            }
        }
        avx2 = wide;
    }
    // Shaper with the curve [-1, 1] (the identity) is the samplers alone: an impulse comes out 128 (2x) or 192 (4x) frames late, a
    // constant passes with the gain of 1 within 1e-5 (the kernels' sums, computed from the formulas of up_sampler.cc and down_sampler.cc, are
    // 1 + 3e-7 and 1 + 2e-7). With the soft curve a constant 0.1 comes out as tanh(0.25) within 1e-5 relative.
    const float line[2] = { -1.0f, 1.0f };
    for (const int factor : { 2, 4 }) {
        Shaper shaper;
        shaper.prepare(line, 2, factor);
        std::vector<float> y(1024);
        y[0] = 0.5f;
        shaper.process(y.data(), static_cast<int>(y.size()));
        const size_t at = static_cast<size_t>(std::max_element(y.begin(), y.end(), [](float a, float b) { return std::fabs(a) < std::fabs(b); }) - y.begin());
        CHECK(at == static_cast<size_t>(Shaper::latency(factor)) && Shaper::latency(factor) == (factor == 2 ? 128 : 192));
        shaper.reset();
        std::vector<float> steady(2000, 0.25f), low(2000, 0.1f);
        shaper.process(steady.data(), 2000);
        const float dc = steady.back();
        Shaper soft;
        soft.prepare(guitarCurve(Curve::soft), CURVE_POINTS, factor);
        soft.process(low.data(), 2000);
        const float shaped = low.back();
        std::printf("shaper %dx: impulse at %zu, dc gain %.6f, soft(0.1) %.6f\n", factor, at, dc / 0.25f, shaped);
        CHECK(std::fabs(dc / 0.25f - 1) < 1e-5 && std::fabs(shaped / std::tanh(0.25f) - 1) < 1e-5);
    }
    // GuitarFx (guitar-fx.js): never built it does not touch the buffer; built at a start every stage at 0.5: the dry path carries the
    // input unchanged for 0.08 s (the creation fade's delay, CREATE), then the chain; any chunk size gives the same output; all knobs back
    // to 0 while built: unchanged again, bit for bit, from 10 time constants (0.2 s) after the change; the first 100 frames after the change
    // and the 50 ms before that point still differ (the dry gain is still 5e-4 short of 1 there). At 44.1, 48 and 96 kHz.
    for (const double sr : { 44100.0, 48000.0, 96000.0 }) {
        std::vector<float> x(static_cast<size_t>(sr)); // a decaying 110 Hz tone for 0.5 s, then silence
        for (size_t i = 0; i < x.size() / 2; ++i) x[i] = static_cast<float>(0.4 * std::sin(2 * 3.14159265358979 * 110 * i / sr) * std::exp(-2.0 * i / sr));
        const FxChainParams off = fxChainParams(0, 0, 0, btg::Engine::chords), on = fxChainParams(0.5, 0.5, 0.5, btg::Engine::chords);
        GuitarFx never;
        never.prepare(btg::Engine::chords, sr);
        never.set(off, true);
        std::vector<float> y = x;
        never.process(y.data(), nullptr, static_cast<int>(y.size()), false);
        CHECK(!never.built() && y == x);
        const auto through = [&](size_t chunk) {
            GuitarFx g;
            g.prepare(btg::Engine::chords, sr);
            g.set(on, true);
            std::vector<float> out = x;
            for (size_t at = 0; at < out.size(); at += chunk) g.process(out.data() + at, nullptr, static_cast<int>(std::min(chunk, out.size() - at)), false);
            return out;
        };
        const std::vector<float> whole = through(x.size());
        for (const size_t chunk : { size_t { 1 }, size_t { 7 }, size_t { 128 }, size_t { 256 } }) CHECK(through(chunk) == whole);
        const size_t hold = static_cast<size_t>(std::lround(0.08 * sr));
        CHECK(std::equal(x.begin(), x.begin() + static_cast<long>(hold), whole.begin()));
        double moved = 0.0;
        for (size_t i = static_cast<size_t>(0.16 * sr); i < static_cast<size_t>(0.4 * sr); ++i) moved = std::max(moved, std::fabs(static_cast<double>(whole[i] - x[i])));
        CHECK(moved > 0.01);
        GuitarFx g;
        g.prepare(btg::Engine::chords, sr);
        g.set(on, true);
        std::vector<float> a = x;
        const size_t change = static_cast<size_t>(0.3 * sr), exact = change + static_cast<size_t>(std::lround(0.2 * sr));
        g.process(a.data(), nullptr, static_cast<int>(change), false);
        g.set(off, false);
        g.process(a.data() + change, nullptr, static_cast<int>(a.size() - change), false);
        CHECK(g.built() && std::equal(x.begin() + static_cast<long>(exact), x.end(), a.begin() + static_cast<long>(exact)));
        CHECK(!std::equal(x.begin() + static_cast<long>(change), x.begin() + static_cast<long>(change + 100), a.begin() + static_cast<long>(change)));
        const size_t before = exact - static_cast<size_t>(0.05 * sr);
        CHECK(!std::equal(x.begin() + static_cast<long>(before), x.begin() + static_cast<long>(exact), a.begin() + static_cast<long>(before)));
        std::printf("guitar %.0f Hz: largest change by the chain %.3f\n", sr, moved);
    }
    // A ramp without an end value (the fuzz bias) goes idle once it has converged (Chromium: at the first render quantum after 10 time
    // constants, here frame 19200 of 48 kHz), so that its frame count stops: it holds the target and no longer counts.
    {
        Ramp bias;
        bias.jump(0.0f);
        bias.to(0.06f, 0.0, 0.04, 48000.0, false);
        float v = 0.0f;
        for (int i = 0; i < 30000; ++i) v = bias.next();
        const int age = bias.age;
        for (int i = 0; i < 1000000; ++i) v = bias.next();
        CHECK(bias.idle && v == 0.06f && age >= 19200 && age <= 19328 && bias.age == age);
    }
    // ModDelay: the ring is 128 + TimeToSampleFrame(0.05 s, rate, up) frames (delay.cc 85 to 95); a delay of 10.25 frames reads 0.75 of
    // an impulse at frame 10 and 0.25 at frame 11 (linear interpolation, the read position in float: within 1e-4).
    for (const double sr : { 44100.0, 48000.0, 96000.0 }) {
        ModDelay d;
        d.prepare(0.05, sr);
        CHECK(d.length() == 128 + static_cast<int>(std::lround(0.05 * sr)));
        std::vector<float> y(20);
        for (size_t i = 0; i < y.size(); ++i) y[i] = d.process(i == 0 ? 1.0f : 0.0f, static_cast<float>(10.25 / sr));
        CHECK(std::fabs(y[10] - 0.75f) < 1e-4f && std::fabs(y[11] - 0.25f) < 1e-4f && y[9] == 0.0f && y[12] == 0.0f);
    }
    // ModFx (mod-fx.js), 48 kHz. Vibrato 1 at 100 bpm (5 Hz, depth 0.744 ms): an impulse comes out at frames 196 and 197 (4 ms plus the
    // LFO's rise from phase 0, sin(2π·5·196.6/48000)·0.744 ms; a phase of pi puts it at 188), also after reset(). Chorus 1 (wet 0.7,
    // norm 0.710669): an impulse at frame 0 comes out times norm on both sides, and copy A (0.6 Hz, pan -0.7, about 873.9 frames late:
    // frames 873 and 874; copy B lies at 877 and 878) with L/R = 0.97237 / 0.23345 (stereo_panner.cc, mono input); a constant 1 comes out
    // as norm·(1 + wet·(0.97237 + 0.23345)) = 1.310526 on each side once the copies are filled (a moving delay scales an impulse's sum by
    // the Doppler factor, a constant not). Never built: both outputs are the input. Back to 0 while built: the input on both sides from
    // 0.2 s after the change on (the input goes on to the end, so the dry gain's return to 1 is proved too). Chunk sizes agree.
    {
        const double sr = 48000.0;
        const auto run = [&](ModFx& fx, const ModParams& p, const std::vector<float>& in) {
            fx.set(p, true);
            std::vector<float> l(in.size()), r(in.size());
            fx.process(in.data(), nullptr, l.data(), r.data(), static_cast<int>(in.size()), false);
            return std::make_pair(l, r);
        };
        std::vector<float> one(1200, 0.0f), dc(1200, 1.0f);
        one[0] = 1.0f;
        const auto argmax = [](const std::vector<float>& v) { return static_cast<size_t>(std::max_element(v.begin(), v.end()) - v.begin()); };
        const auto sum = [](const std::vector<float>& v, size_t from, size_t to) { double s = 0; for (size_t i = from; i < to; ++i) s += v[i]; return s; };
        ModFx fx;
        fx.prepare(sr);
        const auto vib = run(fx, modParams(1, 0, 100), one);
        const size_t at = argmax(vib.first);
        CHECK((at == 196 || at == 197) && vib.first[195] == 0.0f && vib.first[198] == 0.0f && vib.first == vib.second);
        fx.reset();
        CHECK(argmax(run(fx, modParams(1, 0, 100), one).first) == at); // the LFO starts at phase 0 again
        fx.reset();
        const auto chorus = run(fx, modParams(0, 1, 100), one);
        fx.reset();
        const auto level = run(fx, modParams(0, 1, 100), dc);
        const double ratio = sum(chorus.first, 868, 876) / sum(chorus.second, 868, 876);
        std::printf("mod: vibrato impulse at %zu, chorus constant L %.6f R %.6f, copy A L/R %.4f\n", at, level.first[1100], level.second[1100], ratio);
        CHECK(std::fabs(chorus.first[0] - 0.710669f) < 1e-5f && chorus.first[0] == chorus.second[0]);
        CHECK(std::fabs(ratio / (0.97237 / 0.23345) - 1) < 1e-3);
        CHECK(std::fabs(level.first[1100] - 1.310526f) < 1e-5f && std::fabs(level.second[1100] - 1.310526f) < 1e-5f);
        ModFx never;
        never.prepare(sr);
        never.set(modParams(0, 0, 100), true);
        std::vector<float> x(static_cast<size_t>(sr)), l(x.size()), r(x.size());
        for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float>(0.4 * std::sin(2 * 3.14159265358979 * 220 * i / sr)); // goes on past 0.5 s: the compared range below carries signal
        never.process(x.data(), nullptr, l.data(), r.data(), static_cast<int>(x.size()), false);
        CHECK(!never.built() && l == x && r == x);
        const auto through = [&](size_t chunk) {
            ModFx g;
            g.prepare(sr);
            g.set(modParams(0.5, 0.5, 100), true);
            std::vector<float> a(x.size()), b(x.size());
            for (size_t from = 0; from < x.size(); from += chunk) {
                const int n = static_cast<int>(std::min(chunk, x.size() - from));
                g.process(x.data() + from, nullptr, a.data() + from, b.data() + from, n, false);
            }
            return std::make_pair(a, b);
        };
        const auto whole = through(x.size());
        for (const size_t chunk : { size_t { 1 }, size_t { 7 }, size_t { 128 }, size_t { 256 } }) CHECK(through(chunk) == whole);
        ModFx g;
        g.prepare(sr);
        g.set(modParams(1, 1, 100), true);
        const size_t change = static_cast<size_t>(0.3 * sr), exact = change + static_cast<size_t>(std::lround(0.2 * sr));
        g.process(x.data(), nullptr, l.data(), r.data(), static_cast<int>(change), false);
        g.set(modParams(0, 0, 100), false);
        g.process(x.data() + change, nullptr, l.data() + change, r.data() + change, static_cast<int>(x.size() - change), false);
        CHECK(std::equal(x.begin() + static_cast<long>(exact), x.end(), l.begin() + static_cast<long>(exact)) && std::equal(x.begin() + static_cast<long>(exact), x.end(), r.begin() + static_cast<long>(exact)));
    }
    std::printf(failures ? "fx: %d FAILED\n" : "fx: all passed\n", failures);
    return failures ? 1 : 0;
}
