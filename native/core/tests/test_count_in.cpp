// The clicks before a start (count_in.h): how many, on which beats, and that the song begins one beat after the last.
#include "btg/count_in.h"

#include <cmath>
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

// the frames at which a click begins, and the frame at which the song does, of a play with this count-in in blocks of `size`
struct Heard { std::vector<long> clicks; long song = 0; };
static Heard hear(const btg::CountIn& count, double before, int size, double rate) {
    btg::Transport t;
    t.play(8.0, 120.0, before + count.lead());
    std::vector<float> all;
    for (;;) {
        std::vector<float> left(static_cast<size_t>(size)), right(left);
        const auto block = t.advance(size, rate);
        if (!block.lead) break;
        btg::addClicks(left.data(), right.data(), block, count, rate, 1.0f);
        CHECK(left == right);
        all.insert(all.end(), left.begin(), left.begin() + block.frames);
    }
    Heard h;
    h.song = static_cast<long>(all.size());
    long quiet = 1 << 20;
    for (size_t i = 0; i < all.size(); ++i) {
        CHECK(std::fabs(all[i]) <= 1.0f);
        if (std::fabs(all[i]) < 1e-4f) { ++quiet; continue; }
        if (quiet > 1000) h.clicks.push_back(static_cast<long>(i));
        quiet = 0;
    }
    return h;
}

int main() {
    using btg::countIn;
    // whole bars, at least three clicks: 4/4, 3/4, 6/8 (two beats to the bar), 5/4
    CHECK(countIn(0.5, 4).clicks == 4 && countIn(0.5, 3).clicks == 3 && countIn(0.5, 2).clicks == 4 && countIn(0.5, 5).clicks == 5 && countIn(0.5, 1).clicks == 3);
    CHECK(near(countIn(0.5, 4).lead(), 2.0) && near(btg::CountIn().lead(), 0.0));
    CHECK(countIn(0.0, 4).clicks == 0 && countIn(0.5, 0).clicks == 0); // no tempo, no metre: none

    // at 120 a click every half second, the song half a second after the last; any block size; a start without a count-in is silent
    for (const int size : { 64, 480, 4096 }) {
        const auto h = hear(countIn(0.5, 4), 0.15, size, 48000);
        CHECK(h.song == 48000 * 2 + 7200 && h.clicks.size() == 4);
        for (size_t i = 0; i < h.clicks.size(); ++i) CHECK(std::labs(h.clicks[i] - (7200 + 24000 * static_cast<long>(i))) <= 3);
        CHECK(hear({}, 0.15, size, 48000).clicks.empty());
    }

    // an own song: its beats a little apart from each other, from a beat on, between two, before the first one, behind the last
    const std::vector<double> beats { 1.0, 1.6, 2.2, 2.8, 3.4, 4.0, 4.6 };
    const auto on = countIn(beats, 4, 2.2);
    CHECK(on.clicks == 4 && near(on.every, 0.6) && near(on.last, 0.6));
    const auto between = countIn(beats, 4, 2.5); // the beat before it, at 2.2, is the last click
    CHECK(between.clicks == 4 && near(between.every, 0.6) && near(between.last, 0.3));
    const auto before = countIn(beats, 3, 0.0); // counted back from the first beat: 1.0, 0.4, -0.2
    CHECK(before.clicks == 3 && near(before.every, 0.6) && near(before.last, 0.2));
    CHECK(near(countIn(beats, 4, 5.0).last, 0.4) && near(countIn(beats, 4, 5.0).every, 0.6));
    CHECK(near(countIn(beats, 4, 2.1995).last, 0.5995)); // a hair before the beat is on it, no click at the start itself
    CHECK(near(countIn(beats, 4, 2.2005).last, 0.6005));
    CHECK(near(countIn(beats, 4, 2.34).last, 0.74)); // a little after the beat: that beat belongs to the song, it is no click right at its start
    CHECK(near(countIn(beats, 4, 2.36).last, 0.16));
    CHECK(countIn(std::vector<double> { 1.0 }, 4, 0.0).clicks == 0 && countIn(std::vector<double> { 1.0, 1.0, 1.0 }, 4, 0.0).clicks == 0);
    // the tempo there, not the song's mean: a ritardando
    CHECK(near(countIn(std::vector<double> { 0, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 6.0 }, 4, 2.0).every, 1.0));
    // by its bars: in 6/8 and 12/8 the analysis has the eighths, a click is three of them, from the bar's first one on
    const std::vector<std::vector<double>> eighths { { 0.5, 0.75, 1.0, 1.25, 1.5, 1.75 }, { 2.0, 2.25, 2.5, 2.75, 3.0, 3.25 }, { 3.5, 3.75, 4.0, 4.25, 4.5, 4.75 } };
    const auto six = countIn(eighths, "6/8", 6, 3.5);
    CHECK(six.clicks == 4 && near(six.every, 0.75) && near(six.last, 0.75));
    CHECK(countIn(eighths, "12/8", 12, 3.5).clicks == 4);
    const auto four = countIn({ { 1.0, 1.6, 2.2, 2.8 }, {}, { 3.4, 4.0, 4.6 } }, "4/4", 4, 3.4);
    CHECK(four.clicks == 4 && near(four.every, 0.6) && near(four.last, 0.6));
    // slower or faster than recorded: the clicks go with it
    CHECK(near(btg::atSpeed(on, 0.5).every, 1.2) && near(btg::atSpeed(on, 0.5).last, 1.2) && btg::atSpeed(on, 0.5).clicks == 4);

    std::printf(failures ? "%d failed\n" : "ok\n", failures);
    return failures != 0;
}
