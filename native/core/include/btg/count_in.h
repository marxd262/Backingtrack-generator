#pragma once

#include "btg/transport.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace btg {

// The clicks before a start: they fill the transport's lead, while the clock stands, and are counted back from where the song begins, so the
// song comes in on the beat after the last one whatever stands before the first.
struct CountIn {
    int clicks = 0;     // 0: none
    double every = 0.0; // seconds from one to the next
    double last = 0.0;  // seconds from the last one to the song
    double lead() const { return clicks > 0 ? last + (clicks - 1) * every : 0.0; } // what play() needs in front of the song for all of them
};

// So many whole bars that there are at least three clicks: one of 4/4, 3/4, 12/8 or 5/4, two of 6/8 (two beats to the bar).
inline CountIn countIn(double beatSeconds, int beatsPerBar) {
    if (!(beatSeconds > 0) || beatsPerBar < 1) return {};
    return { beatsPerBar * ((3 + beatsPerBar - 1) / beatsPerBar), beatSeconds, beatSeconds };
}

// For the user's own song from second `from` on, by its beats (seconds, ascending): in the tempo of the next beats, the last click on the beat before
// `from`, so also a start between two beats comes in in time. Up to a quarter of a beat behind one it is that beat's start (a click a little beside a
// bar line), so the last click is never cut off by the song. Before the first beat and behind the last one the beats are thought on. None without a tempo.
inline CountIn countIn(const std::vector<double>& beats, int beatsPerBar, double from) {
    if (beats.size() < 2) return {};
    const auto after = [&](double place) { return static_cast<size_t>(std::lower_bound(beats.begin(), beats.end(), place) - beats.begin()); };
    const size_t span = std::min<size_t>(4, beats.size() - 1), first = std::min(after(from - 0.02), beats.size() - 1 - span);
    CountIn count = countIn((beats[first + span] - beats[first]) / static_cast<double>(span), beatsPerBar);
    if (count.clicks == 0) return {};
    const double every = count.every, on = every / 4;
    const size_t next = after(from - on);
    if (next == 0) count.last = every * std::ceil((beats[0] - from + on) / every) - (beats[0] - from);
    else {
        count.last = from - beats[next - 1];
        if (count.last > 1.5 * every) count.last -= every * std::floor((count.last - on) / every);
    }
    return count;
}

// The same by the song's bars as the analysis gives them (the seconds of each one's beats). In 6/8 and 12/8 those are the eighths: a click is three of them.
inline CountIn countIn(const std::vector<std::vector<double>>& bars, const std::string& metre, int beatsPerBar, double from) {
    const size_t step = metre.size() > 2 && metre.compare(metre.size() - 2, 2, "/8") == 0 && beatsPerBar % 3 == 0 ? 3 : 1;
    std::vector<double> beats;
    for (const auto& bar : bars) for (size_t i = 0; i < bar.size(); i += step) beats.push_back(bar[i]);
    return countIn(beats, beatsPerBar / static_cast<int>(step), from);
}

// the same count-in for a song that plays at `speed` (1 = as recorded)
inline CountIn atSpeed(CountIn count, double speed) {
    count.every /= speed;
    count.last /= speed;
    return count;
}

// Audio thread: adds the clicks that sound in this block of a lead (`block` as the transport gave it) to left and right. A short, low wooden knock.
inline void addClicks(float* left, float* right, const Transport::Block& block, const CountIn& count, double sampleRate, float gain) {
    if (!block.lead || count.clicks <= 0) return;
    for (int i = 0; i < block.frames; ++i) {
        const double before = static_cast<double>(block.leadLeft - i) / sampleRate; // seconds until the song
        const double back = std::max(0.0, std::ceil((before - count.last) / count.every - 1e-9)); // which click sounds: 0 the last one
        const double t = count.last + back * count.every - before; // seconds since it began
        if (back >= count.clicks || t > 0.08) continue;
        const float x = gain * static_cast<float>(std::sin(2 * 3.141592653589793 * 900 * t) * std::exp(-t / 0.012));
        left[i] += x;
        right[i] += x;
    }
}

} // namespace btg
