// The band's plans for psychedelic and dreamy, see band.h. The rules and their weights: docs/superpowers/plans/2026-12-25-band-soft.md, task 2; what real songs do:
// docs/superpowers/specs/2026-12-24-band-keys-design.md. The three ways of each style are a choice, the models its hint names are not among the counted songs.
#include "band_internal.h"

#include "articulation_internal.h"

namespace btg::detail {

namespace {

using Ways = std::vector<std::pair<BandWay, double>>;
const Ways PSYCHEDELIC { { BandWay::onward, 0.4 }, { BandWay::circling, 0.35 }, { BandWay::pulsing, 0.25 } }, DREAMY { { BandWay::halfTime, 0.5 }, { BandWay::calmBeat, 0.3 }, { BandWay::floating, 0.2 } };

const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 };
const Weights RIFF { { 2, 0.6 }, { 4, 0.6 }, { 10, 1 }, { 12, 0.9 }, { 14, 1 } }; // where the circling bass strikes beside the kick on 0, 6 and 8
const std::vector<std::pair<std::string, double>> RIFF_DEGREES { { "r", 0.3 }, { "5", 0.3 }, { "6", 0.2 }, { "3", 0.1 }, { "o", 0.1 } };
const Weights OPEN { { 2, 0.3 }, { 4, 0.5 }, { 6, 0.8 }, { 8, 0.8 }, { 10, 0.6 }, { 12, 0.6 }, { 14, 0.7 } }; // open chords beside the one
const Weights RINGING { { 6, 0.4 }, { 8, 1 }, { 10, 0.7 }, { 12, 0.5 }, { 14, 0.6 } };                       // ... beside one that rings
const std::vector<std::pair<int, double>> SECOND_KICK { { 6, 3 }, { 10, 3 }, { 14, 2 } }, LATE_KICK { { 3, 1 }, { 7, 3 }, { 11, 3 }, { 15, 2 } }; // of a dreamy song, eighths or sixteenths

struct Hand { // a bar of the struck guitar: the one, and an order of others, of which it plays the first `own`
    Steps ranks;
    size_t own = 0;
};
struct Figure { Steps kick[2], gaps; Tones bass[2]; Hand hand[2]; bool bassFirst = false; };

// what a song has once
struct Song {
    BandWay way;
    Steps kick, rests; // psychedelic: its kick, and the eighths the driving bass leaves out
    Tones riff[2];     // the circling bass, one tone more for the chorus than for the others
    bool late, answers; // dreamy: the second kick on a sixteenth; the long chords have a second strike in every other bar
};

Figure figureOf(const Song& song, int id, double complexity, Rng rng) {
    const bool chorus = id == 1, dreamy = song.way >= BandWay::halfTime;
    Figure f;
    const Steps gaps = ranked(evenly({ 2, 4, 6, 8, 10, 12, 14 }), {}, rng);
    f.gaps = firstOf(gaps, more(1, dreamy ? 3 : 2, 1 - complexity, rng));
    f.bassFirst = rng.next() < 0.5;
    const auto& places = song.late ? LATE_KICK : SECOND_KICK;
    const int first = weighted(rng, places), other = weighted(rng, places), second[] = { first, rng.next() < 0.5 ? first : other };
    const bool withKick = rng.next() < 0.8;
    for (int h = 0; h < 2; ++h) {
        const bool moves = rng.next() < 0.5 + 0.5 * complexity;
        Hand& hand = f.hand[h];
        hand.ranks = ranked(dreamy ? RINGING : OPEN, {}, rng);
        hand.own = dreamy ? more(0, 1, complexity, rng) + static_cast<size_t>(chorus) : more(3, 5, complexity, rng);
        f.kick[h] = song.kick;
        switch (song.way) {
        case BandWay::onward: for (const int s : EIGHTHS) if (!has(song.rests, s)) f.bass[h].push_back({ s, "r" }); break;
        case BandWay::pulsing: for (const int s : EIGHTHS) f.bass[h].push_back({ s, s % 4 ? "o" : "r" }); break;
        case BandWay::circling:
            f.bass[h] = song.riff[h];
            if (!chorus) f.bass[h].pop_back();
            std::sort(f.bass[h].begin(), f.bass[h].end());
            if (chorus) break;
            hand.own = 0; // long chords
            if (h == 1 && song.answers) { hand.own = 1; hand.ranks = ranked({ { 8, 2 }, { 12, 1 }, { 14, 1 } }, {}, rng); }
            break;
        case BandWay::calmBeat:
            if (song.late && h == 1) insert(f.kick[h], first);
            for (const int s : f.kick[h]) f.bass[h].push_back({ s, s > 8 || (s == 8 && moves) ? "5" : "r" });
            break;
        default: // half time, and floating in the chorus
            f.bass[h] = { { 0, "r" } };
            if (song.way == BandWay::floating && !chorus) break;
            insert(f.kick[h], second[h]);
            if (song.way == BandWay::halfTime && moves) f.bass[h].push_back({ withKick ? second[h] : 8, "r" });
        }
    }
    return f;
}

} // namespace

void planSoft(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng) {
    const bool dreamy = softMood(track) == "dreamy";
    const double complexity = track.complexity.value_or(0.5);
    Rng wayDraw = rng.fork("way"), once = rng.fork("song"), cymbalDraw = rng.fork("cymbal"), pickDraw = rng.fork("order");
    Song song;
    song.way = weighted(wayDraw, dreamy ? DREAMY : PSYCHEDELIC);
    const BandWay way = song.way;
    const bool half = once.next() < 0.5;
    song.kick = way == BandWay::onward ? (half ? Steps { 0, 6, 8 } : Steps { 0, 8, 14 }) : way == BandWay::circling ? Steps { 0, 6, 8 } : way == BandWay::pulsing ? QUARTERS : way == BandWay::calmBeat ? Steps { 0, 8 } : Steps { 0 };
    song.late = half;
    song.answers = once.next() < 0.5;
    const Steps rests = ranked(evenly({ 2, 4, 6, 10, 12, 14 }), song.kick, once);
    song.rests = firstOf(rests, more(1, 2, 1 - complexity, once));
    for (Tones& riff : song.riff) { // the kick's tones and more, the last one for the chorus only
        const size_t own = more(4, 5, complexity, once) + 1 - song.kick.size();
        for (const int s : song.kick) riff.push_back({ s, s ? weighted(once, RIFF_DEGREES) : "r" });
        for (const int s : firstOf(ranked(RIFF, {}, once), own)) riff.push_back({ s, weighted(once, RIFF_DEGREES) });
    }
    const bool ringing = dreamy && guitarChords(track) && once.next() < 0.5, ride = cymbalDraw.next() < 0.5; // of the draws the drums and the bass read, none stands behind the guitar's
    const std::array<int, 4> order = weighted(pickDraw, ORDERS);
    Figure figures[3];
    for (int k = 0; k < 3; ++k) figures[k] = figureOf(song, k, complexity, rng.fork(std::to_string(k)));

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        // without a form the song is one long verse: the ways whose verse waits for the chorus (one long chord, no snare) play their chorus then
        const int rep = seen[sec.kind]++, last = sec.start + sec.bars - 1, id = sec.kind.empty() && (way == BandWay::circling || way == BandWay::floating) ? 1 : figureId(sec.kind);
        const bool chorus = id == 1, floats = way == BandWay::floating && !chorus;
        const std::string occurrence = sec.kind + ":" + std::to_string(rep), &attack = sec.resolved.attack;
        const bool here = way == BandWay::pulsing || (way == BandWay::onward ? !chorus : chorus); // where psychedelic picks
        const bool picked = !attack.empty() ? attack != "strum" : dreamy ? params.arp || (guitarChords(track) && !ringing) : params.arp && here;
        Figure f = figures[id];
        if (rep > 0) {
            Rng move = rng.fork(std::to_string(id) + ":rep:" + occurrence);
            for (Hand& hand : f.hand) moveOwn(hand.ranks, hand.own, {}, 0.4 * track.randomness, move);
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2, change = b.changeStep;
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = f.kick[h];
            if (floats) out.snare.clear();
            else if (way == BandWay::halfTime || way == BandWay::floating) out.snare = { 8 };
            const bool open = !dreamy && chorus; // psychedelic's chorus: the ride, or the half open hi-hat on the beats
            out.cymbal = floats || (open && ride) ? "ride" : open ? "hatHalf" : "hat";
            out.cymbals = floats || (open && !ride) || cymbalPace(track.bpm) == 2 ? QUARTERS : EIGHTHS;
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part

            Tones bass = f.bass[h];
            if (change >= 0) {
                std::erase_if(bass, [&](const auto& tone) { return tone.first == change - 1; }); // no tone of the old chord a sixteenth before
                put(bass, change, "r");
            }
            out.bass = patternOf(bass, 16);
            for (BassStep& s : out.bass) s.len *= way == BandWay::onward || way == BandWay::pulsing ? 0.85 : 0.95;

            out.strong = !dreamy && chorus ? Steps { 0, 8 } : Steps { 0 };
            if (change >= 0) insert(out.strong, change);
            if (picked) {
                for (const int s : EIGHTHS) if (!has(f.gaps, s) || s == change) out.picks.push_back({ s, s == change ? 0 : order[static_cast<size_t>(s / 2 % 4)] });
            } else {
                out.chords = { 0 };
                for (const int s : firstOf(f.hand[h].ranks, byDensity(f.hand[h].own, densityOf(track, sec, bar)))) insert(out.chords, s);
                if (change >= 0) insert(out.chords, change);
            }
        }

        phraseEnds(plan, track, sections, n, false, f.bassFirst, !picked, occurrence, rng, !dreamy);
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            if (dreamy && (out.end == "bass" || out.end == "chords")) out.end.clear(); // nobody fills but the drums, at the end of a part
            if (out.end == "bass") {
                std::erase_if(out.bass, [](const BassStep& s) { return s.step >= 12; });
                out.bass.back().len = std::min(out.bass.back().len, 12.0 - out.bass.back().step);
                if (b.changeStep < 12) out.bass.push_back({ 12, "5", 2 }); else out.bass.push_back({ 12, "r", 2 });
                out.bass.push_back({ 14, b.next.root != chordAt(b, 15).root ? "ap" : "o", 2 });
            }
            if (out.end == "chords") {
                std::erase_if(out.chords, [](int s) { return s >= 12; });
                for (const int s : { 12, 14 }) { insert(out.chords, s); insert(out.strong, s); }
            }
            for (const BassStep& s : out.bass) if (has(out.kick, s.step)) insert(out.shared, s.step);
            onlyWhoPlays(out, track);
        }
    }
}

} // namespace btg::detail
