// The band's plan for Jazz, see band.h. The rules, their weights and what real songs and drummers do: docs/superpowers/plans/2026-12-29-jazz.md, tasks 2 and 3.
#include "band_internal.h"

namespace btg::detail {

namespace {

const std::vector<std::pair<BandWay, double>> WAYS { { BandWay::jazzSwing, 0.4 }, { BandWay::bebop, 0.2 }, { BandWay::jazzBallad, 0.2 }, { BandWay::bossa, 0.2 } };
const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 }, RIDE { 0, 4, 6, 8, 12, 14 }, FOOT { 4, 12 };
using Figures = std::vector<std::pair<Steps, double>>;
const Figures SWING_TIME { { RIDE, 0.65 }, { QUARTERS, 0.15 }, { { 0, 4, 8, 12, 14 }, 0.1 }, { { 0, 4, 6, 8, 12 }, 0.1 } }, BEBOP_TIME { { RIDE, 0.55 }, { QUARTERS, 0.3 }, { { 0, 4, 8, 12, 14 }, 0.075 }, { { 0, 4, 6, 8, 12 }, 0.075 } },
              COMPING { { { 0 }, 8 }, { { 0, 8 }, 6 }, { { 2, 8 }, 5 }, { { 0, 6 }, 4 }, { { 0, 6, 10 }, 4 }, { { 0, 6, 14 }, 4 }, { { 2, 8, 14 }, 4 }, { { 0, 10, 14 }, 4 }, { { 8 }, 3 }, { { 8, 14 }, 2 }, { { 14 }, 2 }, { { 6 }, 2 },
                        { { 0, 10 }, 2 }, { { 10 }, 2 }, { { 2, 10 }, 2 }, { { 0, 14 }, 2 } },
              BALLAD_COMPING { { { 0 }, 5 }, { { 0, 8 }, 4 }, { { 0, 10 }, 1 }, { { 0, 14 }, 1 } }, CLOSES { { { 12, 14 }, 1 }, { { 10, 12, 14 }, 1 }, { { 8, 10, 12, 14 }, 1 } };
const std::vector<std::pair<std::array<Steps, 2>, double>> BOSSA_COMPING { { { Steps { 0, 6, 12 }, Steps { 4, 10 } }, 1 }, { { Steps { 0, 6, 10 }, Steps { 2, 8, 14 } }, 1 }, { { Steps { 0, 8, 14 }, Steps { 4, 10 } }, 1 } };
const Steps BOSSA_SNARE[2] { { 0, 6, 12 }, { 4, 10 } }, BOSSA_KICK { 0, 6, 8, 14 };
// the kick's chance on each step; the soft strokes of the snare by weight
const Weights SWING_KICK { { 0, .75 }, { 2, .19 }, { 4, .18 }, { 6, .4 }, { 8, .43 }, { 10, .24 }, { 12, .18 }, { 14, .36 } }, BEBOP_KICK { { 0, .35 }, { 4, .12 }, { 6, .13 }, { 8, .12 }, { 10, .06 }, { 12, .12 }, { 14, .14 } },
              BALLAD_KICK { { 0, .8 }, { 6, .22 }, { 8, .67 }, { 14, .3 } }, SOFT_STROKES { { 2, .17 }, { 4, .21 }, { 6, .12 }, { 8, .13 }, { 10, .15 }, { 12, .24 }, { 14, .17 } };
const double KEEPS_TO = 165, SHORT_NOTE = 0.115; // bpm, seconds
const int TWO_BARS = 32, TWO_FROM = 64;

// ---------- the bass: tones instead of degrees, since each hangs on the one before and on the one it leads to ----------

const int LOWEST = 28, HIGHEST = 48, MIDDLE = 40, LEAP = 12; // E1 to C3
const Weights ORNAMENTS { { 6, 6 }, { 14, 6 }, { 2, 4 }, { 10, 3 } };

int classOf(int tone) { return (tone % 12 + 12) % 12; }
Steps classesOf(const Chord& chord) {
    Steps out = chordTones(chord, 3);
    for (int& tone : out) tone = classOf(tone);
    return out;
}
bool reaches(int from, int to) { return std::abs(from - to) <= LEAP; }
// Of the octaves of a pitch class the one next to `from`, drawn a little to the middle of the neck.
int nearest(int pitchClass, int from) {
    int best = MIDDLE;
    double least = 1e9;
    for (int m = LOWEST; m <= HIGHEST; ++m) if (const double far = std::abs(m - from) + 0.35 * std::abs(m - MIDDLE); classOf(m - pitchClass) == 0 && far < least) { least = far; best = m; }
    return best;
}
// The chord's root, third or fifth as a pitch class; an open chord has its fifth for the third.
int lowTone(const Chord& chord, int which) {
    const int root = noteToPc(chord.root), fifth = ownChordBass(chord.quality).first, up = classOf(chordTones(chord, 3)[1] - root);
    return which == 0 ? root : (root + (which == 1 && (up == 3 || up == 4) ? up : fifth)) % 12;
}
// The tone that leads from `from` to `to`: beside it, a whole tone away in the scale, its dominant, or a tone of the chord close to it.
int leadInto(int from, int to, const Steps& chord, const Steps& scale, Rng& rng) {
    std::array<std::vector<int>, 4> ways;
    const auto known = [&](int m) { return has(scale, classOf(m)) || has(chord, classOf(m)); };
    for (int m = LOWEST; m <= HIGHEST; ++m) {
        if (m == from || m == to || !reaches(from, m) || !reaches(m, to)) continue;
        const int away = m - to;
        if (std::abs(away) == 1) ways[0].push_back(m);
        if (std::abs(away) == 2 && has(scale, classOf(m))) ways[1].push_back(m);
        if ((away == 7 || away == -5) && known(m)) ways[2].push_back(m);
        if (std::abs(away) <= 7 && has(chord, classOf(m))) ways[3].push_back(m);
    }
    const double x = rng.next();
    for (const size_t way : { size_t(x < 0.45 ? 0 : x < 0.63 ? 1 : x < 0.8 ? 2 : 3), size_t(3), size_t(0) }) if (!ways[way].empty()) return rng.pick(ways[way]);
    return to > LOWEST ? to - 1 : to + 1;
}
// The second and third tone of a bar between its first and the ones that follow: a way without wide steps that seldom turns, never the one in `before` again.
// `after`: the fourth tone and the next bar's first; empty where a part ends, then the third is a tone of the chord, from which every tone can be led to.
std::pair<int, int> between(int first, const std::vector<int>& after, const Steps& chord, const Steps& scale, const std::pair<int, int>& before, Rng& rng) {
    std::vector<int> tones;
    const auto in = [&](int up) { return has(chord, classOf(chord.front() + up)); };
    for (int m = LOWEST; m <= HIGHEST; ++m) {
        const int up = classOf(m - chord.front());
        const bool clashes = std::any_of(chord.begin(), chord.end(), [&](int c) { return !has(scale, c) && (classOf(m - c) == 1 || classOf(c - m) == 1); })
            || ((up == 3 || up == 10) && in(up + 1)) || ((up == 4 || up == 11) && in(up - 1)); // the other third or seventh: Ab7 over Abm7
        if (has(chord, classOf(m)) || (has(scale, classOf(m)) && !clashes)) tones.push_back(m);
    }
    std::vector<int> line { first, 0, 0 };
    line.insert(line.end(), after.begin(), after.end());
    std::pair<int, int> best { first, first };
    double least = 1e9;
    for (const int x : tones) for (const int y : tones) {
        const bool home = has(chord, classOf(y));
        double cost = 2 * rng.next() + !home;
        if (after.empty() && !home) continue;
        line[1] = x;
        line[2] = y;
        for (size_t k = 0; k + 1 < line.size(); ++k) {
            const int step = line[k + 1] - line[k];
            if (step == 0 || std::abs(step) > LEAP) cost = 1e9;
            cost += 0.5 * std::max(0, std::abs(step) - 5);
            if (k > 0 && (step > 0) != (line[k] > line[k - 1])) cost += 1.5;
        }
        if (const std::pair bar(x, y); cost < least && bar != before) { least = cost; best = bar; }
    }
    return best;
}

// Sets `bass` and `walk` of every bar. The first tones come first, part by part, so that every bar knows where it leads and an edit of one part leaves the others alone.
void playLine(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, int twoUntil, const Rng& rng) {
    const Steps scale = modePcs(track.keyRoot, track.keyMode);
    const double ornaments = 0.2 + 0.3 * track.complexity.value_or(0.5);
    const int end = static_cast<int>(bars.size()) - 1;
    const auto walks = [&](int i) { const BandWay w = plan.bars[static_cast<size_t>(i)].way; return (w == BandWay::jazzSwing || w == BandWay::bebop) && i >= twoUntil && i < end; };
    std::vector<int> ones(bars.size());
    std::vector<Rng> draws(bars.size(), rng);
    std::vector<bool> closes(bars.size()); // the last bar of a part
    std::map<std::string, int> seen;
    for (const Section& sec : sections) {
        const std::string occurrence = sec.kind + ":" + std::to_string(seen[sec.kind]++) + ":";
        int from = MIDDLE;
        for (int i = sec.start; i < sec.start + sec.bars; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            draws[static_cast<size_t>(i)] = rng.fork("bass:" + occurrence + std::to_string(i - sec.start));
            const double x = draws[static_cast<size_t>(i)].next();
            const bool stays = i > sec.start && walks(i) && chordAt(bars[static_cast<size_t>(i - 1)], 15) == b.chord;
            closes[static_cast<size_t>(i)] = i + 1 == sec.start + sec.bars;
            ones[static_cast<size_t>(i)] = from = nearest(lowTone(b.chord, !stays || x < 0.5 ? 0 : x < 0.75 ? 1 : 2), from);
        }
    }
    std::pair<int, int> before;
    for (int i = 0; i <= end; ++i) {
        const Bar& b = bars[static_cast<size_t>(i)];
        BandBar& out = plan.bars[static_cast<size_t>(i)];
        Rng& draw = draws[static_cast<size_t>(i)];
        const int one = ones[static_cast<size_t>(i)], next = i < end ? ones[static_cast<size_t>(i + 1)] : one;
        const Steps chord = classesOf(b.chord), late = classesOf(chordAt(b, 15));
        const bool split = b.changeStep >= 0; // shortcut: a second chord on beat 2 or 4 (only a file edited by hand has one) has its root on 3, change it when the builder allows other beats than the half
        std::map<int, int> line { { 0, one } };
        if (walks(i)) {
            std::array<int, 4> four;
            if (split) {
                const int second = nearest(lowTone(b.second, 0), one);
                four = { one, leadInto(one, second, chord, scale, draw), second, leadInto(second, next, late, scale, draw) };
            } else {
                const bool open = closes[static_cast<size_t>(i)];
                const int last = open ? 0 : leadInto(next, next, chord, scale, draw);
                const auto [second, third] = between(one, open ? std::vector<int> {} : std::vector<int> { last, next }, chord, scale, before, draw);
                four = { one, second, third, open ? leadInto(third, next, chord, scale, draw) : last };
            }
            for (int k = 0; k < 4; ++k) line[4 * k] = four[static_cast<size_t>(k)];
            const bool ornament = draw.next() < ornaments;
            if (const int step = weighted(draw, ORNAMENTS); ornament) line[step] = four[static_cast<size_t>(step / 4)];
            before = closes[static_cast<size_t>(i)] ? std::pair(0, 0) : std::pair(four[1], four[2]); // a part starts anew: an edit of the one before it changes nothing in it
        } else if (i < end && out.way == BandWay::bossa) {
            const int fifth = nearest(lowTone(b.chord, 2), one), third = split ? nearest(lowTone(b.second, 0), fifth) : fifth;
            const Chord& to = bars[static_cast<size_t>(i + 1)].chord;
            int ahead = next;
            if (draw.next() < 0.3) ahead = nearest(lowTone(to, 2), next);
            if (!reaches(third, ahead) || !reaches(ahead, next)) ahead = reaches(third, next) ? next : next + (third > next ? 12 : -12);
            line[6] = fifth;
            line[8] = third;
            line[14] = ahead;
        } else if (i < end || split) {
            const double x = draw.next(), y = draw.next();
            const int third = nearest(split ? lowTone(b.second, 0) : lowTone(b.chord, x < 0.7 ? 2 : 1), one);
            line[8] = third;
            if (i < end && (y < 0.3 || !reaches(third, next))) line[14] = leadInto(third, next, late, scale, draw);
        }
        Tones steps;
        out.walk.clear();
        for (const auto& [step, tone] : line) { steps.emplace_back(step, "r"); out.walk.push_back(tone); }
        out.bass = patternOf(steps, 16);
    }
}

} // namespace

BandWay jazzWay(uint32_t seed) {
    Rng draw = Rng(seed).fork("band").fork("way");
    return weighted(draw, WAYS);
}
int swingStep(double bpm) { return bpm <= KEEPS_TO ? 0 : static_cast<int>(std::ceil((bpm - KEEPS_TO) / 5)); }
int pushEnd(const BandBar& next, int changeStep) { return std::min(next.chords.empty() ? 16 : next.chords.front(), changeStep >= 0 ? changeStep : 16); }
double jazzHold(const BandBar& bar) {
    if (bar.way == BandWay::jazzBallad || bar.cymbals.size() == 1) return 8; // a single stroke of the cymbal: the last bar
    return bar.chords == QUARTERS ? 0.55 : bar.way == BandWay::bebop ? 0.6 : bar.way == BandWay::bossa ? 0.75 : 0.9;
}
bool compsFreely(const BandBar& bar) { return (bar.way == BandWay::jazzSwing || bar.way == BandWay::bebop) && bar.level == 1 && bar.cymbals.size() > 1; }
double swingAt(double bpm) { return clamp(1 - SHORT_NOTE * (KEEPS_TO + 5 * swingStep(bpm)) / 60, 0.5, 0.68); }

void planJazz(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params&, const Rng& rng) {
    const double complexity = track.complexity.value_or(0.5);
    const BandWay way = jazzWay(track.seed);
    const bool swing = way == BandWay::jazzSwing, bebop = way == BandWay::bebop, ballad = way == BandWay::jazzBallad, bossa = way == BandWay::bossa;
    Rng song = rng.fork("song");
    const bool onHat = song.next() < 0.3 && swing, stomp = song.next() < 0.1 && swing, inTwo = song.next() < 0.2 && swing && static_cast<int>(bars.size()) >= TWO_FROM, turned = song.next() < 0.5;
    const std::array<int, 4> order = weighted(song, ORDERS);
    plan.swung = true;
    plan.shuffle = bossa || track.tag("rhythm", "straight") ? 0 : 6 * (swingAt(track.bpm) - 0.5);
    plan.swing = 0;
    const bool alone = track.pauses == 0 && !track.layer("drums") && !track.layer("bass"); // the preview of a progression: every chord is heard, on its own one
    const Weights& kicks = swing ? SWING_KICK : ballad ? BALLAD_KICK : BEBOP_KICK;

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int last = sec.start + sec.bars - 1, id = figureId(sec.kind);
        const std::string occurrence = sec.kind + ":" + std::to_string(seen[sec.kind]++), &attack = sec.resolved.attack;
        const bool picked = !attack.empty() && attack != "strum"; // as in LoFi, the tag arpeggio does not break the chords
        Rng part = rng.fork("part:" + occurrence);
        const Steps& ballads = part.next() < 0.5 ? RIDE : QUARTERS;
        const std::array<Steps, 2>& pair = weighted(part, BOSSA_COMPING);
        const Steps& close = weighted(part, CLOSES);
        const bool byItself = part.next() < 0.5 && !ballad && !bossa;
        const auto asked = n + 1 < track.parts.size() ? track.parts[n + 1].transition : std::nullopt; // set by hand: Jazz rolls none
        const bool closes = asked ? *asked == "fill" : byItself;
        Steps idea; // bebop: the figure a part begins with and comes back to in every second bar, the same in every verse; the bars between answer it
        if (Rng own = rng.fork("idea:" + sec.kind); bebop) while (idea.size() < 2) idea = weighted(own, COMPING);
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const BandBar *before = i > 0 ? &out - 1 : nullptr, *earlier = i > 1 ? &out - 2 : nullptr;
            const int bar = i - sec.start, h = bar % 2, change = b.changeStep;
            const bool two = inTwo && i < TWO_BARS, end = i + 1 == static_cast<int>(bars.size());
            Rng draw = rng.fork("bar:" + occurrence + ":" + std::to_string(bar)), comping = draw.fork("chords");
            out.way = way;
            out.figure = id;
            out.half = h;
            out.snare.clear();
            out.cymbal = bossa || (onHat && id == 0) ? "hat" : "ride";
            out.level = stomp ? 0.7 : 1;
            if (end || alone) { // everybody strikes the one and lets it ring
                out.kick = out.cymbals = out.chords = { 0 };
                if (change >= 0) insert(out.chords, change);
                out.strong = out.chords;
                continue;
            }
            // the chords: no part begins without one, no three bars alike; what is struck ahead of the bar is not struck again on the one
            const bool ahead = before != nullptr && before->push, across = i == last || i + 2 == static_cast<int>(bars.size());
            if (picked) for (int s = 0; s < 16; s += 2) out.picks.push_back({ s, s == change ? 0 : order[static_cast<size_t>(s / 2 % 4)] });
            else if (stomp) out.chords = QUARTERS;
            else for (bool drawn = false, again = bebop && h == 0 && (bar == 0 || draw.fork("idea").next() < 0.7); !drawn; again = false) {
                const bool rests = comping.next() < (bebop ? 0.7 : 0.35) * track.pauses && bar > 0 && !bossa && !(bebop && h == 0);
                Steps strikes = again ? idea : bossa ? pair[static_cast<size_t>(h)] : weighted(comping, ballad ? BALLAD_COMPING : COMPING);
                const double less = comping.next(), later = comping.next();
                if (bebop && !again && strikes.size() == 3 && less < 0.5) continue; // half the weight
                if (across) std::erase(strikes, 14);
                if (ahead) std::erase(strikes, 0);
                if (change >= 0 && std::none_of(strikes.begin(), strikes.end(), [&](int s) { return s >= change && s < 14; })) insert(strikes, later < 0.5 ? change : change + 2);
                if (strikes.empty()) continue;
                if (rests) strikes.clear();
                if (!bossa && earlier != nullptr && strikes == before->chords && strikes == earlier->chords) continue;
                out.chords = strikes;
                drawn = true;
            }
            out.strong = out.chords;
            out.push = !stomp && has(out.chords, 14);

            out.cymbals = bossa ? cymbalPace(track.bpm) == 2 ? QUARTERS : EIGHTHS : two ? QUARTERS : ballad ? ballads : weighted(draw, swing ? SWING_TIME : BEBOP_TIME);
            if (bossa || out.cymbal == "ride") out.pedal = FOOT;
            if (bossa) out.kick = BOSSA_KICK;
            else {
                const bool rests = draw.next() < 0.28 && swing;
                for (const auto& [step, chance] : kicks) if (draw.next() < chance && !rests) out.kick.push_back(step);
            }
            if (out.push) { insert(out.kick, 14); out.shared = { 14 }; }
            if (closes && i == last) out.snare = close;
            else if (bossa) out.snare = BOSSA_SNARE[(h + turned) % 2];
            else {
                size_t strokes = more(0, swing ? 2 : 1, complexity, draw);
                if (ballad && draw.next() >= 1.0 / 3) strokes = 0;
                if (!ballad && !onHat && id != 0) ++strokes; // the bridge is busier, unless the ride tells it apart
                Weights places = SOFT_STROKES;
                for (auto& [step, weight] : places) if (has(out.chords, step)) weight *= 0.3;
                for (const int s : firstOf(ranked(places, {}, draw), byDensity(strokes, densityOf(track, sec, bar)))) insert(out.ghosts, s);
            }
        }
    }
    playLine(plan, track, bars, sections, inTwo ? TWO_BARS : 0, rng);
}

} // namespace btg::detail
