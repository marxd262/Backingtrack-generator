// The band's plan for Metal, see band.h. The rules, their weights and what real songs do: docs/superpowers/plans/2026-12-28-metal.md, task 3.
#include "band_internal.h"

namespace btg::detail {

namespace {

const std::vector<std::pair<BandWay, double>> WAYS { { BandWay::chug, 0.3 }, { BandWay::groove, 0.3 }, { BandWay::gallop, 0.2 }, { BandWay::thrash, 0.2 } };
const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 }, BACKBEAT { 4, 12 }, GALLOP_KICK { 0, 2, 3, 8, 10, 11 }, THRASH_KICK { 0, 2, 6, 8, 10, 14 };
using Cells = std::vector<std::pair<Steps, double>>; // the strikes of half a bar
const Cells CHUG { { { 0, 2, 4, 6 }, 3 }, { { 0, 2, 3, 4, 6 }, 2 }, { { 0, 4, 6 }, 3 }, { { 0, 3, 6 }, 3 }, { { 0, 2, 6 }, 2 } }, GROOVE { { { 0, 6 }, 3 }, { { 0, 3, 6 }, 3 }, { { 0, 4 }, 2 }, { { 0, 2, 4 }, 1 } };
const Weights ACCENTS { { 1, .22 }, { 2, .29 }, { 3, .19 }, { 4, .36 }, { 5, .28 }, { 6, .35 }, { 7, .22 }, { 8, .31 }, { 9, .22 }, { 10, .32 }, { 11, .15 }, { 12, .42 }, { 13, .29 }, { 14, .45 }, { 15, .18 } },
              OPEN_BEATS { { 4, 0.3 }, { 8, 0.2 }, { 12, 0.5 } }, CHORUS { { 6, 0.6 }, { 8, 0.5 }, { 10, 0.4 }, { 14, 0.3 } };
const std::vector<std::pair<std::string, double>> TONES { { "s1", 0.30 }, { "s2", 0.20 }, { "o", 0.16 }, { "s4", 0.14 }, { "s3", 0.13 }, { "s5", 0.04 }, { "s6", 0.03 } };
const double SIXTEENTHS_TO = 165, FEET_TO = 200; // bpm, the guitar's and the double bass drum's; planKey knows them too
const size_t CHUG_KICKS = 6;

struct Bar2 { // one of the two bars of a riff or of a chorus
    Steps strikes, accents, kicks; // accents and kicks: ranks, the kick's without the one
    size_t own = 0, kicksOwn = 0;  // how many of `accents` a bar plays, and of the chorus's kicks beside the guitar
    std::string tone[16];
    bool power[16] = {};
};
struct Riff { Bar2 bars[2]; };

// `cells`: none, all eighths. The second bar begins with the strikes of the first; `most`: the chug's rule, 6 to 9 strikes and an eighth left out.
void strikesOf(Riff& riff, const Cells* cells, bool chug, Rng& rng) {
    for (int h = 0; h < 2; ++h) {
        Steps& strikes = riff.bars[h].strikes;
        if (cells == nullptr) { strikes = EIGHTHS; continue; }
        do {
            strikes = h ? riff.bars[0].strikes : weighted(rng, *cells);
            std::erase_if(strikes, [](int s) { return s >= 8; });
            for (const int s : weighted(rng, *cells)) strikes.push_back(s + 8);
        } while (chug && (strikes.size() < 6 || strikes.size() > 9 || without(EIGHTHS, strikes).empty()));
    }
}
// Every beat short-short-long, one or two of them open: two eighths, the accents.
void gallopOf(Riff& riff, double complexity, Rng& rng) {
    bool opened = false; // the second beat, in both bars alike
    for (int h = 0; h < 2; ++h) {
        Bar2& bar = riff.bars[h];
        const size_t count = more(1, 2, complexity, rng);
        Steps beats = ranked(OPEN_BEATS, {}, rng);
        if (h) { std::erase(beats, 4); if (opened) beats.insert(beats.begin(), 4); }
        beats = firstOf(beats, count);
        opened = has(beats, 4);
        for (const int beat : QUARTERS) {
            const bool open = has(beats, beat);
            for (const int s : open ? Steps { beat, beat + 2 } : Steps { beat, beat + 2, beat + 3 }) {
                bar.strikes.push_back(s);
                if (open) bar.accents.push_back(s);
            }
        }
        bar.own = bar.accents.size();
    }
}
Riff riffOf(BandWay way, bool eighths, bool fast, const Steps& snare, double complexity, Rng rng) {
    Riff riff;
    if (way == BandWay::gallop) gallopOf(riff, complexity, rng);
    else strikesOf(riff, eighths || way == BandWay::thrash ? nullptr : way == BandWay::groove ? &GROOVE : &CHUG, way == BandWay::chug, rng);
    for (Bar2& bar : riff.bars) {
        if (fast) for (Steps* steps : { &bar.strikes, &bar.accents }) std::erase_if(*steps, [](int s) { return s % 2; });
        if (way != BandWay::gallop) {
            Steps rests;
            for (int s = 0; s < 16; ++s) if (!has(bar.strikes, s)) rests.push_back(s);
            bar.accents = ranked(ACCENTS, rests, rng);
            bar.own = more(2, 3, complexity, rng);
        }
        for (std::string& tone : bar.tone) tone = weighted(rng, TONES);
        for (bool& power : bar.power) power = rng.next() < 0.5;
        Steps taken = snare;
        taken.push_back(0);
        bar.kicks = ranked(evenly(without(bar.strikes, taken)), {}, rng);
    }
    return riff;
}
// The chorus: two or three chords left to ring over the bass's pedal.
Riff chorusOf(const Steps& pedal, const Steps& snare, double complexity, Rng rng) {
    Riff out;
    for (Bar2& bar : out.bars) {
        bar.accents = ranked(CHORUS, {}, rng);
        bar.own = more(1, 2, complexity, rng);
        Steps taken = snare;
        taken.push_back(0);
        for (const int s : firstOf(bar.accents, bar.own + 1)) taken.push_back(s);
        bar.kicks = ranked(evenly(without(pedal, taken)), {}, rng);
        bar.kicksOwn = more(1, 2, complexity, rng);
    }
    return out;
}

} // namespace

BandWay metalWay(uint32_t seed) {
    Rng draw = Rng(seed).fork("band").fork("way");
    return weighted(draw, WAYS);
}

void planMetal(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params&, const Rng& rng) {
    const double complexity = track.complexity.value_or(0.5);
    const BandWay way = metalWay(track.seed);
    const bool fast = track.bpm > SIXTEENTHS_TO;
    Rng song = rng.fork("song");
    const bool rootPower = song.next() < 0.5, allEighths = song.next() < 0.5, crashes = song.next() < 0.5, along = song.next() < 0.5, feet = song.next() < 1.0 / 3 && way == BandWay::thrash,
               breakdown = song.next() < 1.0 / 3 && way != BandWay::groove;
    const std::array<int, 4> order = weighted(song, ORDERS);
    const bool alone = !track.layer("drums") && !track.layer("bass"); // the preview of a progression: the chorus, whose chords one can tell apart
    const Steps time = cymbalPace(track.bpm) == 2 ? QUARTERS : EIGHTHS, snare = way == BandWay::groove ? Steps { 8 } : BACKBEAT;
    Steps pedal = EIGHTHS;
    if (way == BandWay::gallop && !fast) for (const int beat : QUARTERS) insert(pedal, beat + 3);
    const BandWay bridge = breakdown ? BandWay::groove : way; // a breakdown is played like the groove, never in plain eighths
    const Steps bridgeSnare = breakdown ? Steps { 8 } : snare;
    const Riff riffs[3] { riffOf(way, way == BandWay::groove && allEighths, fast, snare, complexity, rng.fork("0")), chorusOf(pedal, snare, complexity, rng.fork("1")),
                          riffOf(bridge, way == BandWay::groove && allEighths, fast, bridgeSnare, complexity, rng.fork("2")) };
    const std::vector<int> scale = modePcs(track.keyRoot, track.keyMode);
    const auto inScale = [&](int tone) { return std::find(scale.begin(), scale.end(), tone % 12) != scale.end(); };

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int last = sec.start + sec.bars - 1, id = alone ? 1 : figureId(sec.kind);
        const std::string occurrence = sec.kind + ":" + std::to_string(seen[sec.kind]++), &attack = sec.resolved.attack;
        const bool chorus = id == 1, down = breakdown && id == 2, heavy = way == BandWay::groove || down;
        const bool picked = !attack.empty() && attack != "strum"; // as in LoFi, the tag arpeggio does not break the chords
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2, change = b.changeStep;
            const Bar2& own = riffs[id].bars[h];
            const size_t count = way == BandWay::gallop && !down && !chorus ? own.own : byDensity(own.own, densityOf(track, sec, bar));
            out.way = way;
            out.figure = id;
            out.half = h;
            out.snare = id == 2 ? bridgeSnare : snare;
            out.cymbal = chorus || down ? "crash" : way == BandWay::groove ? (crashes ? "crash" : "hat") : way == BandWay::chug ? "hatHalf" : "hat";
            out.cymbals = chorus || heavy ? QUARTERS : time;
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part

            Steps strikes = own.strikes, accents;
            if (chorus) { strikes = { 0 }; for (const int s : firstOf(own.accents, count)) insert(strikes, s); }
            else for (const int s : firstOf(own.accents, std::min(count, strikes.size() / 2))) insert(accents, s);
            out.strong = accents;
            insert(out.strong, 0);
            if (change >= 0) { insert(strikes, change); insert(out.strong, change); std::erase(accents, change); } // the new chord: open, on its root
            Tones tones;
            for (const int s : chorus ? pedal : strikes) put(tones, s, has(accents, s) ? own.tone[s] : "r");
            if (change >= 0) put(tones, change, "r");
            out.bass = patternOf(tones, 16);
            out.chords = strikes;
            if (!chorus) {
                for (const auto& [step, degree] : tones) {
                    const bool root = degree == "r";
                    if (root && step != change) out.muted.push_back(step);
                    if ((root ? rootPower : own.power[step]) && inScale(riffTone(noteToPc(chordAt(b, step).root), degree, scale) + 7)) out.power.push_back(step);
                }
                for (BassStep& s : out.bass) if (has(out.muted, s.step)) s.len = 0.8 * std::min(s.len, 2.0);
                out.line = out.bass;
            }

            if (chorus && feet) for (int s = 0; s < 16; s += track.bpm > FEET_TO ? 2 : 1) out.kick.push_back(s);
            else if (chorus) { out.kick = without(strikes, snare); for (const int s : firstOf(without(own.kicks, strikes), own.kicksOwn)) insert(out.kick, s); }
            else if (way == BandWay::thrash && !down) out.kick = THRASH_KICK;
            else if (way == BandWay::gallop && !down && !along) { out.kick = GALLOP_KICK; if (fast) std::erase_if(out.kick, [](int s) { return s % 2; }); }
            else { out.kick = { 0 }; for (const int s : firstOf(own.kicks, heavy ? 2 : way == BandWay::chug ? CHUG_KICKS - 1 : own.kicks.size())) insert(out.kick, s); }
            if (change >= 0) insert(out.kick, change);
            for (const int s : out.kick) if (has(strikes, s)) insert(out.shared, s);

            if (sec.kind == "intro" && bar < sec.bars / 2) out.bass.clear(); // the guitar begins alone
            if (picked) {
                for (int s = 0; s < 16; s += 2) out.picks.push_back({ s, s == change ? 0 : order[static_cast<size_t>(s / 2 % 4)] });
                for (Steps* steps : { &out.chords, &out.muted, &out.power }) steps->clear();
                out.line.clear();
            }
        }
        phraseEnds(plan, track, sections, n, false, false, !picked, occurrence, rng, false);
        for (int i = sec.start; i <= last; ++i) {
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            if (out.end != "drums") { out.end.clear(); out.pause.clear(); } // a riff has no gap to fill
            onlyWhoPlays(out, track);
        }
    }
}

} // namespace btg::detail
