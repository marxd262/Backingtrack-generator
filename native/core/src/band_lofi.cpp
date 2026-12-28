// The band's plan for LoFi, see band.h. The rules, their weights and what loops and drummers do: docs/superpowers/plans/2026-12-28-lofi.md, task 3.
#include "band_internal.h"

namespace btg::detail {

namespace {

const std::vector<std::pair<BandWay, double>> WAYS { { BandWay::dusty, 0.4 }, { BandWay::sleepy, 0.3 }, { BandWay::jazzy, 0.3 } };
const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 }, OFFBEATS { 6, 10, 14 };
using Kicks = std::vector<std::pair<Steps, double>>;
const Kicks DUSTY { { { 0, 10 }, 8 }, { { 0, 7, 8, 10 }, 4 }, { { 0, 7, 8 }, 3 }, { { 0, 8, 10 }, 3 }, { { 0, 10, 15 }, 3 } }, SLEEPY { { { 0, 8 }, 3 }, { { 0, 10 }, 3 }, { { 0 }, 1 } },
            JAZZY { { { 0, 10 }, 3 }, { { 0, 7, 10 }, 2 }, { { 0, 8 }, 2 } };
const Weights DUSTY_BASS { { 3, 0.3 }, { 6, 0.6 }, { 11, 0.6 }, { 12, 0.5 }, { 14, 0.8 } }, SECOND { { 7, 0.6 }, { 9, 0.4 } }, JAZZ_CHORDS { { 6, 0.7 }, { 8, 0.5 }, { 10, 0.8 }, { 12, 0.4 }, { 14, 0.5 } };
const std::vector<std::pair<std::string, double>> OTHER { { "5", 0.5 }, { "3", 0.25 }, { "o", 0.25 } }; // the dusty bass's own tones
const double PICKUPS_TO = 100; // bpm: the hi-hat's sixteenths; planKey knows it too

struct Hand { Steps chords, bass, ghosts; size_t own = 0, bassOwn = 0; std::string tone[16]; }; // ranks of the players' own steps, and the bass's tone on each

} // namespace

BandWay lofiWay(uint32_t seed) {
    Rng draw = Rng(seed).fork("band").fork("way");
    return weighted(draw, WAYS);
}

void planLofi(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params&, const Rng& rng) {
    const double complexity = track.complexity.value_or(0.5);
    const BandWay way = lofiWay(track.seed);
    const bool dusty = way == BandWay::dusty, sleepy = way == BandWay::sleepy, jazzy = way == BandWay::jazzy;
    Rng kickDraw = rng.fork("kick"), timeDraw = rng.fork("cymbal"), pickDraw = rng.fork("order"), swingDraw = rng.fork("swing");
    // the first sixteenth takes 0.58 to 0.66 of an eighth (stepShift moves the second by a third of `swing`)
    plan.swing = track.tag("rhythm", "straight") ? 0 : 3 * (2 * (0.58 + 0.08 * swingDraw.next()) - 1);
    const Steps& kick = weighted(kickDraw, dusty ? DUSTY : sleepy ? SLEEPY : JAZZY);
    const std::array<int, 4> order = weighted(pickDraw, ORDERS);
    Steps time = sleepy && timeDraw.next() < 0.4 ? QUARTERS : EIGHTHS;
    if (dusty && timeDraw.next() < 1.0 / 3 && track.bpm <= PICKUPS_TO) {
        const size_t pickups = more(1, 2, complexity, timeDraw);
        for (const int s : firstOf(ranked(evenly({ 3, 7, 11, 15 }), {}, timeDraw), pickups)) insert(time, s);
    }
    Hand hands[3][2];
    for (int id = 0; id < 3; ++id) for (int h = 0; h < 2; ++h) {
        Rng draw = rng.fork(std::to_string(id));
        if (h && draw.next() < 0.5) draw = draw.fork("answer"); // else both bars are the same
        else if (!h) draw.next();
        Hand& hand = hands[id][h];
        hand.chords = dusty ? ranked(SECOND, {}, draw) : sleepy ? Steps { 8 } : ranked(JAZZ_CHORDS, {}, draw); // the sleepy one strikes again in a dense part only
        hand.own = dusty ? 1 : sleepy ? 0 : more(1, 2, complexity, draw);
        hand.bass = dusty ? ranked(DUSTY_BASS, {}, draw) : sleepy ? ranked(evenly({ 8, 10, 11 }), {}, draw) : Steps { 8 };
        hand.bassOwn = dusty ? more(1, 2, complexity, draw) : 1;
        for (std::string& tone : hand.tone) tone = dusty ? weighted(draw, OTHER) : draw.next() < 0.5 ? "5" : "r";
        if (jazzy) { const size_t ghosts = more(1, 2, complexity, draw); hand.ghosts = firstOf(ranked(GHOSTS, kick, draw), ghosts); }
    }

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, last = sec.start + sec.bars - 1, id = figureId(sec.kind);
        const std::string occurrence = sec.kind + ":" + std::to_string(rep), &attack = sec.resolved.attack;
        const bool picked = !attack.empty() && attack != "strum"; // the tag arpeggio does not break LoFi's chords
        Hand hand[2] { hands[id][0], hands[id][1] };
        if (rep > 0) {
            Rng move = rng.fork(std::to_string(id) + ":rep:" + occurrence);
            for (Hand& h : hand) {
                moveOwn(h.chords, h.own, {}, 0.4 * track.randomness, move);
                moveOwn(h.bass, h.bassOwn, {}, 0.4 * track.randomness, move);
            }
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2, change = b.changeStep;
            const Hand& own = hand[h];
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = kick;
            for (const int s : own.ghosts) insert(out.ghosts, s);
            out.cymbal = jazzy && id > 0 ? "ride" : "hat";
            out.cymbals = time;
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part

            Tones bass { { 0, "r" } };
            if (dusty) for (const int s : kick) put(bass, s, "r");
            for (const int s : firstOf(own.bass, own.bassOwn)) put(bass, s, own.tone[s]);
            if (change >= 0) {
                std::erase_if(bass, [&](const auto& tone) { return tone.first == change - 1; }); // no tone of the old chord a sixteenth before
                put(bass, change, "r");
            }
            if (jazzy && b.next.root != chordAt(b, 15).root && rng.fork("approach:" + occurrence + ":" + std::to_string(bar)).next() < 0.6) put(bass, 14, "ap");
            out.bass = patternOf(bass, 16);
            for (BassStep& s : out.bass) s.len *= dusty ? 0.9 : 0.95;

            out.strong = { 0 };
            if (change >= 0) insert(out.strong, change);
            if (picked) for (int s = 0; s < 16; s += 2) out.picks.push_back({ s, s == change ? 0 : order[static_cast<size_t>(s / 2 % 4)] });
            else {
                Steps strikes = firstOf(own.chords, byDensity(own.own, densityOf(track, sec, bar)));
                if (jazzy && !strikes.empty() && without(OFFBEATS, strikes).size() == OFFBEATS.size()) // one of them lies between the beats
                    strikes.back() = *std::find_if(own.chords.begin(), own.chords.end(), [](int s) { return has(OFFBEATS, s); });
                out.chords = { 0 };
                for (const int s : strikes) if (change < 0 || std::abs(s - change) != 1) insert(out.chords, s); // neither the old chord just before a change nor the new one twice
                if (change >= 0) insert(out.chords, change);
            }
        }

        phraseEnds(plan, track, sections, n, false, false, !picked, occurrence, rng, false);
        for (int i = sec.start; i <= last; ++i) {
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            if (out.end == "drums") { // no fill: the drums rest on the four, or the snare alone plays it
                for (Steps* steps : { &out.kick, &out.cymbals, &out.ghosts }) std::erase_if(*steps, [](int s) { return s >= 12; });
                out.snare = rng.fork("close:" + occurrence).next() < 0.5 ? Steps { 4 } : Steps { 4, 12, 15 };
                out.fillBeats = 0;
            }
            if (out.end != "pause") out.end.clear();
            for (const BassStep& s : out.bass) if (has(out.kick, s.step)) insert(out.shared, s.step);
            onlyWhoPlays(out, track);
        }
    }
}

} // namespace btg::detail
