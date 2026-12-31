// The band's plan for the ballad, see band.h. The rules, their weights and what real songs do: docs/superpowers/plans/2026-12-26-ballad.md; the laid chord (the rules 11):
// 2026-12-31-hall-je-instrument.md.
#include "band_internal.h"

namespace btg::detail {

namespace {

const std::vector<std::pair<BandWay, double>> WAYS_7 { { BandWay::plucked, 0.4 }, { BandWay::strummed, 0.3 }, { BandWay::grand, 0.3 } };
const std::vector<std::pair<BandWay, double>> WAYS { { BandWay::laid, 0.4 }, { BandWay::plucked, 0.2 }, { BandWay::strummed, 0.2 }, { BandWay::grand, 0.2 } };
// The laid chord: its tones put down from below in the first half of the bar, then left to ring; in every fourth bar two more lead on.
const std::vector<std::pair<int, int>> LAID { { 0, 0 }, { 2, 1 }, { 3, 2 }, { 3, 3 }, { 5, 1 }, { 6, 2 }, { 7, 3 } },
                                       LAID_FOURTH { { 0, 0 }, { 2, 1 }, { 3, 2 }, { 3, 3 }, { 6, 1 }, { 7, 2 }, { 12, 3 }, { 14, 2 } };
const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 }, SIXTEENTHS { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
const Steps PLAIN { 0, 8 };
const std::vector<std::pair<Steps, double>> KICKS { { PLAIN, 21 }, { { 0, 6, 8 }, 12 }, { { 0, 7, 8 }, 11 }, { { 0, 8, 10 }, 9 }, { { 0, 7, 8, 10 }, 7 }, { { 0, 8, 14 }, 5 } }; // by the number of artists
const std::vector<std::pair<Steps, double>> TIMES { { EIGHTHS, 0.7 }, { SIXTEENTHS, 0.2 }, { QUARTERS, 0.1 } };
const std::vector<std::pair<std::string, double>> OTHER { { "5", 0.5 }, { "3", 0.25 }, { "o", 0.25 } }; // the bass's tone that is not the root
const Weights STRUM { { 6, 0.6 }, { 7, 1 }, { 10, 1 }, { 14, 1 }, { 15, 0.4 } }, RINGING { { 6, 0.4 }, { 10, 0.6 }, { 12, 0.5 }, { 14, 1 } }; // strikes beside the beats, and beside chords that ring

struct Hand { Steps ranks; size_t own = 0; };

} // namespace

void planBallad(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng) {
    const double complexity = track.complexity.value_or(0.5);
    Rng wayDraw = rng.fork("way"), kickDraw = rng.fork("kick"), timeDraw = rng.fork("cymbal"), pickDraw = rng.fork("order"), once = rng.fork("song");
    const bool guitar = guitarChords(track);
    BandWay way = weighted(wayDraw, track.band == 7 ? WAYS_7 : WAYS);
    if (way == BandWay::laid && !guitar) way = BandWay::plucked; // laid by a guitar only: the others would play four tones and rest
    const bool grand = way == BandWay::grand; // the way says where a guitar picks; the keys have ways of their own (keys.cpp)
    auto kicks = KICKS;
    if (grand) kicks.erase(kicks.begin()); // its chorus has more than its verse
    const Steps& kick = weighted(kickDraw, kicks);
    Steps time = weighted(timeDraw, TIMES);
    if (time == SIXTEENTHS && track.bpm > 80) time = EIGHTHS;
    const Steps& open = time == QUARTERS ? QUARTERS : EIGHTHS; // of the chorus
    const std::string bigger = timeDraw.next() < (grand ? 0.6 : 0.4) ? "ride" : grand ? "hatHalf" : "hat";
    const std::array<int, 4> order = weighted(pickDraw, ORDERS);
    const bool fine = pickDraw.next() < 0.4 && way == BandWay::plucked && guitar && track.bpm <= 90, everywhere = pickDraw.next() < 0.35; // in sixteenths; in the chorus too
    const bool runs = once.next() < 0.5; // the grand chorus: the bass in eighths
    Hand hands[3][2];
    std::string other[3][2]; // the bass's last tone of the bar, empty: the root
    for (int id = 0; id < 3; ++id) for (int h = 0; h < 2; ++h) {
        Rng draw = rng.fork(std::to_string(id));
        if (h && draw.next() < 0.5) draw = draw.fork("answer"); // else both bars are the same
        else if (!h) draw.next();
        hands[id][h].ranks = ranked(grand ? RINGING : STRUM, {}, draw);
        hands[id][h].own = grand ? more(0, 1, complexity, draw) : more(1, 2, complexity, draw) + static_cast<size_t>(id == 1);
        Rng tone = rng.fork("bass:" + std::to_string(id) + ":" + std::to_string(h));
        if (tone.next() < 0.5) other[id][h] = weighted(tone, OTHER);
    }

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        // without a form the song is one long verse: the grand way, whose verse waits for the chorus, plays its chorus then
        const int rep = seen[sec.kind]++, last = sec.start + sec.bars - 1, id = sec.kind.empty() && grand ? 1 : figureId(sec.kind);
        const bool chorus = id == 1, waits = grand && !chorus;
        const std::string occurrence = sec.kind + ":" + std::to_string(rep), &attack = sec.resolved.attack;
        const bool picked = !attack.empty() ? attack != "strum" : params.arp || (guitar && (way == BandWay::laid || (way == BandWay::plucked ? !chorus || everywhere : waits)));
        Hand hand[2] { hands[id][0], hands[id][1] };
        if (rep > 0) {
            Rng move = rng.fork(std::to_string(id) + ":rep:" + occurrence);
            for (Hand& h : hand) moveOwn(h.ranks, h.own, {}, 0.4 * track.randomness, move);
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2, change = b.changeStep;
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = waits ? PLAIN : kick;
            out.cymbal = chorus ? bigger : "hat";
            out.cymbals = out.cymbal == "hat" ? time : open;
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part

            // the bass lies on the kick's strikes
            Tones bass { { 0, "r" } };
            if (chorus && grand && runs) for (const int s : EIGHTHS) put(bass, s, "r");
            else if (!waits) for (const int s : out.kick) put(bass, s, "r");
            if (bass.size() > 1 && bass.back().first > change && !other[id][h].empty()) bass.back().second = other[id][h];
            if (change >= 0) {
                std::erase_if(bass, [&](const auto& tone) { return tone.first == change - 1; }); // no tone of the old chord a sixteenth before
                put(bass, change, "r");
            }
            if (b.next.root != chordAt(b, 15).root && rng.fork("approach:" + occurrence + ":" + std::to_string(bar)).next() < 0.3) put(bass, 14, "ap");
            out.bass = patternOf(bass, 16);
            for (BassStep& s : out.bass) s.len *= 0.95;

            out.strong = chorus ? PLAIN : Steps { 0 };
            if (change >= 0) insert(out.strong, change);
            if (picked && way == BandWay::laid) {
                for (const auto& tone : bar % 4 == 3 ? LAID_FOURTH : LAID) if (change < 0 || tone.first < change) out.picks.push_back(tone);
                if (change >= 0) for (int k = 0; k < 4 && change + k < 16; ++k) out.picks.push_back({ change + k, k });
            } else if (picked) {
                const int apart = fine ? 1 : 2;
                for (int s = 0; s < 16; s += apart) out.picks.push_back({ s, s == change ? 0 : order[static_cast<size_t>(s / apart % 4)] });
            } else {
                out.chords = grand ? PLAIN : QUARTERS;
                for (const int s : firstOf(hand[h].ranks, byDensity(hand[h].own, densityOf(track, sec, bar)))) insert(out.chords, s);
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
