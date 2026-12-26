// The band's plan for synthwave, see band.h. The rules, their weights and what real songs do: docs/superpowers/plans/2026-12-26-synthwave.md.
#include "band_internal.h"

namespace btg::detail {

namespace {

const std::vector<std::pair<BandWay, double>> WAYS { { BandWay::cruising, 0.4 }, { BandWay::galloping, 0.35 }, { BandWay::machine, 0.25 } };
const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 }, OFFBEATS { 2, 6, 10, 14 }, SIXTEENTHS { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };

// what keeps the time; `open`: the hi-hat is open on the off-beats
struct Time { Steps steps; bool open = false; };
struct Way {
    std::vector<std::pair<Steps, double>> kicks;
    std::vector<std::pair<Time, double>> times;
};
const Way CRUISING { { { { 0, 8 }, 4 }, { { 0, 6, 8 }, 2.5 }, { { 0, 8, 10 }, 2 }, { QUARTERS, 3 } }, { { { EIGHTHS }, 0.6 }, { { SIXTEENTHS }, 0.25 }, { { QUARTERS }, 0.15 } } };
const Way GALLOPING { { { QUARTERS, 1 } }, { { { EIGHTHS }, 0.4 }, { { SIXTEENTHS }, 0.3 }, { { OFFBEATS, true }, 0.3 } } };
const Way MACHINE { { { QUARTERS, 4 }, { { 0, 6, 10 }, 1 }, { { 0, 3, 8, 10 }, 1 } }, { { { EIGHTHS }, 0.5 }, { { OFFBEATS, true }, 0.5 } } };
// where the chords strike beside the one: on the eighths, the sixteenths are the bass's
const Weights FIGURE { { 4, 0.4 }, { 6, 1 }, { 8, 0.5 }, { 10, 0.9 }, { 12, 0.6 }, { 14, 0.7 } }, STABS { { 2, 0.4 }, { 4, 0.6 }, { 6, 1 }, { 8, 0.5 }, { 10, 1 }, { 12, 0.6 }, { 14, 0.7 } };

} // namespace

BandWay synthwaveWay(uint32_t seed) {
    Rng draw = Rng(seed).fork("band").fork("way");
    return weighted(draw, WAYS);
}

void planSynth(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng) {
    const double complexity = track.complexity.value_or(0.5);
    const BandWay way = synthwaveWay(track.seed);
    const bool cruising = way == BandWay::cruising, galloping = way == BandWay::galloping;
    const Way& rules = cruising ? CRUISING : galloping ? GALLOPING : MACHINE;
    Rng kickDraw = rng.fork("kick"), timeDraw = rng.fork("cymbal"), pickDraw = rng.fork("order");
    const Steps& kick = weighted(kickDraw, rules.kicks);
    const Steps& chorusKick = kickDraw.next() < 0.25 || way == BandWay::machine ? QUARTERS : kick;
    Time time = weighted(timeDraw, rules.times);
    if (time.steps == SIXTEENTHS && track.bpm > 120) time.steps = EIGHTHS; // at most eight strikes a second
    const bool opens = timeDraw.next() < 0.5 && !time.open && has(time.steps, 14);
    const std::array<int, 4> order = weighted(pickDraw, ORDERS);
    const bool arpeggio = params.arp && way != BandWay::machine && (cruising || pickDraw.next() < 0.5), everywhere = cruising && pickDraw.next() < 0.4;
    const int apart = cruising && !guitarChords(track) ? 1 : 2; // steps between two picked tones: a guitar picks eighths
    struct { Steps ranks[2]; size_t own[2]; } figures[3];
    for (int id = 0; id < 3; ++id) for (int h = 0; h < 2; ++h) {
        Rng draw = rng.fork(std::to_string(id));
        if (h && draw.next() < 0.5) draw = draw.fork("answer"); // else both bars are the same
        else if (!h) draw.next();
        figures[id].ranks[h] = ranked(galloping ? FIGURE : STABS, {}, draw);
        figures[id].own[h] = cruising ? 0 : more(2, 4, complexity, draw);
    }

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, last = sec.start + sec.bars - 1, id = figureId(sec.kind);
        const std::string occurrence = sec.kind + ":" + std::to_string(rep), &attack = sec.resolved.attack;
        const bool picked = !attack.empty() ? attack != "strum" : arpeggio && (id != 1 || everywhere);
        auto figure = figures[id];
        if (rep > 0) {
            Rng move = rng.fork(std::to_string(id) + ":rep:" + occurrence);
            for (int h = 0; h < 2; ++h) moveOwn(figure.ranks[h], figure.own[h], {}, 0.4 * track.randomness, move);
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2, change = b.changeStep;
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = id == 1 ? chorusKick : kick;
            out.cymbal = "hat";
            out.cymbals = time.steps;
            if (time.open) out.open = time.steps;
            else if (opens && h) out.open = { 14 };
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part

            // the line of a song without the sequence: eighths, in the gallop with the octave between the beats
            for (const int s : EIGHTHS) out.bass.push_back({ s, galloping && s % 4 && s != change ? "o" : "r", 1.7 });

            out.stopped = way == BandWay::machine;
            out.strong = { 0 };
            if (change >= 0) insert(out.strong, change);
            if (picked) {
                for (int s = 0; s < 16; s += apart) out.picks.push_back({ s, s == change ? 0 : order[static_cast<size_t>(s / apart % 4)] });
            } else {
                out.chords = { 0 };
                if (!cruising) for (const int s : firstOf(figure.ranks[h], byDensity(figure.own[h], densityOf(track, sec, bar)))) insert(out.chords, s);
                if (change >= 0) insert(out.chords, change);
            }
        }

        phraseEnds(plan, track, sections, n, false, false, !picked, occurrence, rng, false);
        for (int i = sec.start; i <= last; ++i) {
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            if (out.end == "bass" || out.end == "chords") out.end.clear(); // nobody fills but the drums, at the end of a part
            for (const BassStep& s : out.bass) if (has(out.kick, s.step)) insert(out.shared, s.step);
            onlyWhoPlays(out, track);
        }
    }
}

} // namespace btg::detail
