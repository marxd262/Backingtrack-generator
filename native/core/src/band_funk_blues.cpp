// The band's plan for funk (four ways) and blues (five) by the rules 5, see band.h. The rules and their weights: docs/superpowers/plans/2026-12-25-band-funk-blues.md, task 2.
#include "articulation_internal.h"
#include "band_internal.h"

#include <sstream>

namespace btg::detail {

namespace {

const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 }, BACKBEAT { 4, 12 };

// Half bars of eight sixteenths, weighted by the number of artists of the counted songs that play them; a bar is one of the first list and one of the second.
using Cells = std::vector<std::pair<Steps, double>>;
using Halves = std::array<Cells, 2>;
Cells cells(const char* text) { // "X.....X. 11 ...": where it strikes, and the weight
    Cells out;
    std::istringstream in(text);
    std::string steps;
    for (double weight = 0; in >> steps >> weight;) {
        out.push_back({ {}, weight });
        for (int s = 0; s < 8; ++s) if (steps[static_cast<size_t>(s)] == 'X') out.back().first.push_back(s);
    }
    return out;
}
const Halves KICK_SYNCOPATED { cells("X....... 20 X......X 13 X.....X. 11 X.X....X 5 X.X..... 4"),
    cells("X....... 19 X.....X. 7 X.X...X. 6 X.X..... 5 X......X 3") };
const Halves KICK_BUSY { cells("X....... 15 X.X..... 6 X......X 6 X..X..X. 5 X.....X. 4"),
    cells("X....... 14 X.X..... 7 X.X...X. 5 X.....X. 3 X.X....X 3") };
const Halves KICK_SPARSE { cells("X....... 7 X.....X. 4 X......X 4"),
    cells("X....... 8 X.X..... 3") };
const Halves KICK_RIFF { cells("X....... 13 X.....X. 8 X...X... 5 X.X..... 2 X.X...X. 2"),
    cells("........ 10 X....... 7 X...X... 6 X.X...X. 6 X.X..... 4 ..X..... 4 ..X...X. 3") };
const Halves BASS_SPARSE { cells("X.....X. 6 X....... 6 X......X 6 X..X..X. 3"),
    cells("X....... 7 X...X... 5 ........ 4 X......X 3 ..X.X... 2 ......X. 2") };
const Halves BASS_SYNCOPATED { cells("X.....X. 11 X......X 11 X...X... 9 X.X.X.X. 9 X.X..... 7 X...X.X. 6 X...X..X 5 X....... 5 X.X...X. 4 X..X..X. 4 X..XX..X 3 X....XX. 3 X.....XX 3 X.X....X 3"),
    cells("X.X.X.X. 15 ..X.X.X. 8 X....... 6 X.....X. 5 ........ 5 .XX.X.X. 5 X...X.X. 5 X...X... 4 X..XX.X. 4 X..X..X. 4 ..X...X. 4 X.X..... 4 ..X.XXX. 3 X..XX..X 3 X.X...X. 3 X..X.XX. 3") };
const Halves BASS_BUSY { cells("X.X.X.X. 8 X...X... 5 X.X.X..X 4 X...X..X 4 X......X 4 X.XXX.XX 3 X.X.X.XX 2 XXXXXXXX 2 X...XXXX 2 X..XXXXX 2 X...X.XX 2 X..XX..X 2 X..XX.XX 2 X.XX.XX. 2"),
    cells("X.X.X.X. 12 XXXXXXXX 3 .XX.XXX. 3 XXX.X.X. 3 X.X.X... 3 .X.XXXXX 3 XXX...X. 2 .XX.X.X. 2 .X.XX.X. 2 .X.X.XXX 2 .XXX.XXX 2 XX.X..X. 2 XXXX.XXX 2 X.X.XXX. 2") };
const Halves BASS_DISCO { cells("X...X..X 10 X.X.X.X. 8 X...X... 7 X..X..X. 7 X......X 5 X.....X. 4 X..XX.X. 3 X.....XX 3 X.X.X.XX 3 X.XXX.X. 2 X.XXX.XX 2 X...X.X. 2 XXX.X.XX 2"),
    cells("X.X.X.X. 13 X...X... 6 X..X..X. 6 ..X.X.X. 5 X.X.X.XX 5 X.XXX.X. 4 X...X.X. 4 X.....X. 3 X..XX.X. 3 X.....XX 3 .XX.X.X. 2 X..X..XX 2 X.X..X.. 2") };
const Halves BASS_RIFF { cells("X.....X. 11 X.X.X.X. 8 X....... 7 X...X... 4 X.X...X. 3 X.X..... 3 X...X.X. 3"),
    cells("........ 11 X.X.X.X. 10 ..X...X. 8 X...X... 7 X....... 5 X...X.X. 4 ..X.X.X. 4 X.X...X. 3 X.X..... 2") };
const Halves SCRATCH { cells("X.X.X.XX 4 X.XX.XX. 4 X....... 4 X.XXX.XX 4 X.XXX.X. 3 XXX.X.X. 3 X..X.XX. 3 X.X.X.X. 2 X...X.XX 2 X...X.X. 2 XX.X..XX 2 X...X... 2 ..X.X.X. 2 X.XX..X. 2 X.X..X.X 2"),
    cells("X.X.X.X. 5 X.XXX.XX 4 X.XX.XX. 3 X.XXXX.. 3 XXX.X.X. 3 XXX.X.XX 3 .XX.X.XX 2 XXX.XXX. 2 ..X...X. 2 XX.X..X. 2 XXXXX... 2 XXXX.XX. 2 .XXXX.XX 2") };
const Halves LINE { cells("X....... 10 XXXX.XXX 4 X.X.X.X. 3 X..X..XX 2 ..XXXX.. 2 X.X.X.XX 2 X.X.XX.X 2 ..XXX.X. 2 .XX..... 2 X..XX..X 2 ..X.X.X. 2 .XXX.XXX 2"),
    cells("X..X..X. 4 X.X.X.X. 3 XXXX.... 2 XXX.X.X. 2 X...X.X. 2 X.X.X... 2 ..XXXXXX 2 ..XXXX.X 2 X.XXXXXX 2 .X.XXXXX 2 X.XX.XX. 2") };
const Halves STRUM_RIFF { cells("X....... 13 X.X.X.X. 8 X...X... 6 X.....X. 5 X...X.X. 4 ..X...X. 3 ..X.X.X. 3 ....X... 2"),
    cells("........ 12 X....... 9 X...X... 8 X.X.X.X. 6 ..X...X. 4 ..X..... 4 ..X.X.X. 4 X...X.X. 3 ....X... 3 X.X.X... 3 X.X...X. 2") };

// which degree follows which
using Next = std::map<std::string, std::vector<std::pair<std::string, double>>>;
const Next FUNK_NEXT { { "r", { { "r", 56 }, { "5", 12 }, { "b7", 11 }, { "o", 8 }, { "3", 7 }, { "6", 6 } } }, { "5", { { "r", 30 }, { "b7", 25 }, { "5", 20 }, { "6", 15 }, { "o", 10 } } },
    { "b7", { { "b7", 35 }, { "r", 35 }, { "5", 15 }, { "o", 15 } } }, { "3", { { "5", 35 }, { "3", 35 }, { "r", 30 } } }, { "6", { { "5", 40 }, { "r", 30 }, { "6", 30 } } },
    { "o", { { "o", 30 }, { "r", 30 }, { "b7", 20 }, { "5", 20 } } } };
const Next RIFF_NEXT { { "r", { { "r", 60 }, { "5", 15 }, { "b7", 13 }, { "3", 12 } } }, { "5", { { "b7", 40 }, { "5", 20 }, { "6", 15 }, { "o", 15 }, { "r", 10 } } },
    { "b7", { { "r", 35 }, { "b7", 30 }, { "5", 25 }, { "6", 10 } } }, { "3", { { "5", 60 }, { "3", 20 }, { "b7", 20 } } }, { "6", { { "5", 55 }, { "r", 25 }, { "b7", 20 } } },
    { "o", { { "b7", 50 }, { "5", 50 } } } };
const Next LINE_NEXT { { "r", { { "r", 60 }, { "b7", 16 }, { "5", 14 }, { "3", 10 } } }, { "5", { { "5", 50 }, { "r", 20 }, { "b7", 15 }, { "6", 15 } } },
    { "b7", { { "b7", 50 }, { "r", 30 }, { "5", 10 }, { "6", 10 } } }, { "3", { { "3", 50 }, { "r", 30 }, { "5", 20 } } }, { "6", { { "5", 50 }, { "r", 30 }, { "b7", 20 } } } };
const Weights STRUMMED { { 2, 0.6 }, { 4, 1 }, { 6, 0.8 }, { 8, 1.1 }, { 10, 0.7 }, { 12, 1 }, { 14, 0.8 } }; // what the riff's chorus adds
const std::vector<std::pair<std::array<int, 6>, double>> TRIPLET_ORDERS { { { 0, 1, 2, 3, 2, 1 }, 0.6 }, { { 0, 2, 3, 1, 3, 2 }, 0.4 } }; // of the four tones of a broken chord, half a bar

struct Way { // what a way of the song's table says
    double share;
    size_t kicks[2]; const Halves* kickCells;   // how many, from which cells; none: `kicksOf`
    int tones[2]; const Halves* bassCells;      // the bass the same; none: a line in quarters or eighths
    double length;                              // of a bass tone, by the way to the next one
};
const std::vector<std::pair<BandWay, Way>> FUNK { { BandWay::syncopated, { 0.35, { 3, 4 }, &KICK_SYNCOPATED, { 5, 6 }, &BASS_SYNCOPATED, 0.75 } }, { BandWay::busy, { 0.25, { 3, 5 }, &KICK_BUSY, { 7, 9 }, &BASS_BUSY, 0.67 } },
    { BandWay::discoFunk, { 0.25, {}, nullptr, { 6, 8 }, &BASS_DISCO, 0.7 } }, { BandWay::sparse, { 0.15, { 2, 3 }, &KICK_SPARSE, { 3, 4 }, &BASS_SPARSE, 0.8 } } };
const std::vector<std::pair<BandWay, Way>> BLUES { { BandWay::shuffle, { 0.3, {}, nullptr, {}, nullptr, 0.68 } }, { BandWay::walking, { 0.15, {}, nullptr, {}, nullptr, 0.86 } },
    { BandWay::twelve, { 0.15, {}, nullptr, {}, nullptr, 0.88 } }, { BandWay::bluesRiff, { 0.25, { 2, 4 }, &KICK_RIFF, { 4, 6 }, &BASS_RIFF, 0.73 } }, { BandWay::boogie, { 0.15, {}, nullptr, {}, nullptr, 0.92 } } };
std::vector<std::pair<Steps, double>> kicksOf(BandWay way) {
    switch (way) {
    case BandWay::shuffle: return { { QUARTERS, 0.3 }, { { 0, 8 }, 0.35 }, { { 0, 8, 14 }, 0.2 }, { { 0, 6, 8 }, 0.15 } };
    case BandWay::walking: return { { { 0, 8 }, 0.6 }, { { 0, 8, 14 }, 0.25 }, { { 0, 6, 8 }, 0.15 } };
    case BandWay::twelve: return { { { 0, 2, 6, 8, 10, 14 }, 0.5 }, { { 0, 6, 8, 14 }, 0.25 }, { { 0, 8, 14 }, 0.25 } };
    case BandWay::boogie: return { { { 0, 8, 10 }, 0.4 }, { { 0, 8, 10, 14 }, 0.3 }, { { 0, 2, 8, 10 }, 0.3 } };
    default: return { { QUARTERS, 1 } };
    }
}

Steps stepsOf(const Tones& tones) { Steps out; for (const auto& [step, degree] : tones) out.push_back(step); return out; }
Steps barOf(const Halves& halves, Rng& rng) {
    Steps out = weighted(rng, halves[0]);
    for (const int s : weighted(rng, halves[1])) out.push_back(8 + s);
    return out;
}
// Draws bars until one has nothing `against` it; of 400 at most the best one, so it always ends.
template <typename F> Steps drawn(const Halves& halves, Rng& rng, F against) {
    Steps best;
    for (int tries = 0, least = 1 << 20; tries < 400 && least > 0; ++tries) {
        const Steps bar = barOf(halves, rng);
        if (const int wrong = against(bar); wrong < least) { least = wrong; best = bar; }
    }
    return best;
}
int off(size_t n, size_t low, size_t high) { return 2 * static_cast<int>(n < low ? low - n : n > high ? n - high : 0); }
int missed(const Steps& kick, const Steps& bass) { return 3 * std::max(0, static_cast<int>(without(kick, bass).size()) - 1); } // one kick may stand alone; another weighs more than a tone too many
bool rests(const Steps& bass) { for (size_t k = 0; k < bass.size(); ++k) if ((k + 1 < bass.size() ? bass[k + 1] : 16) - bass[k] >= 4) return true; return false; }
Tones sing(const Steps& steps, const Next& next, Rng& rng) {
    Tones out;
    std::string last = "r";
    for (const int s : steps) {
        const std::string degree = weighted(rng, next.at(last));
        last = out.empty() ? "r" : degree;
        out.push_back({ s, last });
    }
    return out;
}

enum class Hand { scratch, stabs, line }; // the ways of a funk guitar
struct Song { // what a song keeps
    BandWay way {};
    const Way* table = nullptr;
    Hand hand {};
    Steps kick[2];
    bool octaves = false, open = false, ride = false, busyHat = false; // the bass leaps by octaves, the hi-hat is open between the beats, the ride from the start, more sixteenths
    bool eighths = false, broken = false, doubled = false, through = false; // blues: the bass's eighths (or a walk's upbeat), the chorus in triplets, the guitar plays the riff too, the boogie in all eighths
    std::array<int, 6> order {};
    bool funk() const { return way <= BandWay::sparse; }
};
struct Figure { // two bars; ranks are an order of which a part takes the first `own`
    Steps kick[2], ghosts[2], spare[2], free[2]; // the bass's tones a thinner part leaves out, the places a denser one adds
    Tones bass[2], line[2];
    Steps fixed[2], ranks[2], chucks[2];
    size_t own[2] { 0, 0 };
    int face[2] { -1, -1 }; // the kick off the beat that bass and chords share
    bool bassFirst = false;
};

void bassOf(Figure& f, const Song& song, int id, const Figure* verse, double complexity, Rng rng) {
    const Way& way = *song.table;
    if (song.way == BandWay::bluesRiff && verse) { for (int h = 0; h < 2; ++h) { f.bass[h] = verse->bass[h]; f.spare[h] = verse->spare[h]; } return; } // the riff stays
    if (!way.bassCells) {
        size_t line = static_cast<size_t>(rng.integer(0, 3));
        if (song.way == BandWay::walking && line == 1) line = 0; // it says every tone twice
        const bool all = song.way == BandWay::shuffle || song.way == BandWay::boogie || (song.way == BandWay::twelve && song.eighths);
        for (int h = 0; h < 2; ++h) {
            const auto tone = [&](int step) { return BLUES_LINES[line][static_cast<size_t>(4 * h + step / 4)]; };
            for (const int s : all ? EIGHTHS : QUARTERS) f.bass[h].push_back({ s, tone(s) });
            if (!all && (song.way == BandWay::twelve || (song.eighths && h == 1))) put(f.bass[h], 14, tone(14));
        }
        return;
    }
    const bool riff = song.way == BandWay::bluesRiff, again = rng.next() < (riff ? 0.45 : 0.5);
    for (int h = 0; h < 2; ++h) {
        const size_t n = more(way.tones[0], way.tones[1], complexity, rng);
        Steps steps;
        if (h == 0 && verse && id == 1) steps = stepsOf(verse->bass[0]); // funk's chorus: the verse's rhythm with tones of its own, then another bar
        else if (h == 1 && again && missed(f.kick[1], stepsOf(f.bass[0])) == 0) { if (riff) { f.bass[1] = f.bass[0]; f.spare[1] = f.spare[0]; continue; } steps = stepsOf(f.bass[0]); }
        else steps = drawn(*way.bassCells, rng, [&](const Steps& bar) { return off(bar.size(), n, n) + missed(f.kick[h], bar) + (riff && !rests(bar) ? 10 : 0); });
        f.bass[h] = sing(steps, riff ? RIFF_NEXT : FUNK_NEXT, rng);
        if (song.octaves) for (auto& [step, degree] : f.bass[h]) degree = step % 4 ? "o" : "r";
        f.spare[h] = ranked(evenly(without(steps, f.kick[h])), { 0 }, rng);
        if (!riff && song.way != BandWay::discoFunk) f.free[h] = ranked(FUNK_BASS, steps, rng);
    }
}

void guitarOf(Figure& f, const Song& song, int id, const Figure* verse, double complexity, Rng rng) {
    const bool chorus = id == 1;
    for (int h = 0; h < 2; ++h) {
        const Steps bass = stepsOf(f.bass[h]);
        f.chucks[h] = ranked(evenly({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }), {}, rng);
        const auto hand = [&](const Steps& fixed, const Weights& weights, size_t own) { f.fixed[h] = fixed; f.ranks[h] = ranked(weights, fixed, rng); f.own[h] = own; };
        // a figure from cells: one of its strikes is the first a thinner part leaves out
        const auto figure = [&](const Steps& steps, const Weights& weights) {
            const Steps loose = ranked(evenly(without(steps, f.kick[h])), { 0 }, rng);
            hand(loose.empty() ? steps : without(steps, { loose[0] }), weights, 0);
            if (loose.empty()) return;
            std::erase(f.ranks[h], loose[0]);
            f.ranks[h].insert(f.ranks[h].begin(), loose[0]);
            f.own[h] = 1;
        };
        if (song.funk() && song.hand != Hand::stabs) {
            const bool scratch = song.hand == Hand::scratch, again = rng.next() < (scratch ? 0.6 : 0.3);
            const size_t n = more(6, scratch ? 8 : 7, complexity, rng) + (scratch && chorus ? 1 : 0);
            Steps best;
            size_t least = 99;
            for (int k = 0; k < 2; ++k) { // of two the one that leaves the bass more room
                const Steps bar = drawn(scratch ? SCRATCH : LINE, rng, [&](const Steps& steps) { return off(steps.size(), n, n); });
                if (const size_t meets = bar.size() - without(bar, bass).size(); meets < least) { least = meets; best = bar; }
            }
            if (scratch) { if (h == 1 && again) { f.fixed[1] = f.fixed[0]; f.ranks[1] = f.ranks[0]; f.own[1] = f.own[0]; } else figure(best, FUNK_GUITAR); }
            else f.line[h] = h == 1 && again ? f.line[0] : sing(best, LINE_NEXT, rng);
        } else if (song.funk()) {
            Steps fixed { 0 }, taken = bass; // it strikes where the bass rests
            if (f.face[h] >= 0) insert(fixed, f.face[h]);
            const size_t own = (chorus ? 3 : 2) + (fixed.size() < 2 ? 1 : 0);
            for (const int s : fixed) insert(taken, s);
            f.fixed[h] = fixed;
            f.ranks[h] = ranked(FUNK_GUITAR, taken, rng);
            f.own[h] = own;
        } else switch (song.way) {
            case BandWay::shuffle:
            case BandWay::boogie:
                if (chorus && song.way == BandWay::shuffle) hand(BACKBEAT, OFF_EIGHTHS, more(1, 3, complexity, rng));
                else if (chorus || song.through) hand(EIGHTHS, {}, 0);
                else hand(QUARTERS, OFF_EIGHTHS, more(1, 3, complexity, rng));
                break;
            case BandWay::walking: hand(chorus ? QUARTERS : BACKBEAT, OFF_EIGHTHS, more(0, chorus ? 2 : 1, complexity, rng)); break;
            case BandWay::twelve: hand({ 0, 8 }, { { 6, 1 }, { 14, 1 } }, chorus ? 1 : 0); break;
            default: { // the riff
                if (chorus && verse) {
                    Steps strikes = verse->fixed[h];
                    for (const int s : firstOf(verse->ranks[h], verse->own[h])) insert(strikes, s);
                    hand(strikes, STRUMMED, more(1, 2, complexity, rng));
                    break;
                }
                const size_t n = more(4, 5, complexity, rng);
                const Steps bar = drawn(STRUM_RIFF, rng, [&](const Steps& steps) { return off(steps.size(), n, n); });
                if (h == 1 && rng.next() < 0.5) { f.fixed[1] = f.fixed[0]; f.ranks[1] = f.ranks[0]; f.own[1] = f.own[0]; } else figure(bar, STRUMMED);
            }
        }
    }
}

// Every player draws from a fork of its own, the guitar last: so another guitar or its knobs change no note of drums and bass.
Figure figureOf(const Song& song, int id, const Figure* verse, double complexity, const Rng& rng) {
    Figure f;
    const Way& way = *song.table;
    Rng kick = rng.fork("kick"), hits = rng.fork("hits");
    for (int h = 0; h < 2; ++h) f.kick[h] = song.kick[h];
    if (song.funk() && way.kickCells && id == 1) f.kick[1] = drawn(*way.kickCells, kick, [&](const Steps& bar) { return off(bar.size(), way.kicks[0], way.kicks[1]); });
    bassOf(f, song, id, verse, complexity, rng.fork("bass"));
    f.bassFirst = hits.next() < 0.5;
    for (int h = 0; h < 2; ++h) {
        const double which = hits.next();
        Steps loose;
        for (const int s : f.kick[h]) if (s % 4 && has(stepsOf(f.bass[h]), s)) loose.push_back(s);
        if (!loose.empty()) f.face[h] = loose[static_cast<size_t>(which * static_cast<double>(loose.size()))];
        f.ghosts[h] = ranked(GHOSTS, f.kick[h], hits);
    }
    guitarOf(f, song, id, verse, complexity, rng.fork("guitar"));
    return f;
}

} // namespace

void planFunkBlues(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng) {
    const bool funk = profileOf(track) == "funk", guitar = guitarChords(track), alone = !track.layer("drums") && !track.layer("bass"); // alone: the preview of a progression
    const double complexity = track.complexity.value_or(0.5);
    Rng wayDraw = rng.fork("way"), handDraw = rng.fork("guitar"), once = rng.fork("song"), kickDraw = rng.fork("kick"), cymbalDraw = rng.fork("cymbal");
    Song song;
    std::vector<std::pair<BandWay, double>> ways;
    for (const auto& [way, table] : funk ? FUNK : BLUES) {
        const bool swings = way >= BandWay::shuffle && way <= BandWay::twelve;
        if (funk || (track.tag("rhythm", "swing") ? swings : !track.tag("rhythm", "straight") || !swings)) ways.push_back({ way, table.share });
    }
    const BandWay way = song.way = weighted(wayDraw, ways);
    for (const auto& [id, table] : funk ? FUNK : BLUES) if (id == way) song.table = &table;
    const bool swung = plan.swung = way >= BandWay::shuffle && way <= BandWay::twelve;
    song.hand = weighted(handDraw, std::vector<std::pair<Hand, double>> { { Hand::scratch, 0.35 }, { Hand::stabs, 0.35 }, { Hand::line, 0.3 } });
    if ((!guitar || alone) && song.hand == Hand::line) song.hand = Hand::stabs; // single tones are the guitar's, and alone they are no chord
    const auto draw = [&](double chance) { return once.next() < chance; };
    song.octaves = draw(1 / 3.0) && way == BandWay::discoFunk;
    song.open = draw(1 / 3.0) && way == BandWay::discoFunk;
    song.eighths = draw(way == BandWay::twelve ? 0.6 : 0.5);
    song.broken = draw(0.5) && way == BandWay::twelve;
    song.doubled = draw(1 / 3.0) && way == BandWay::bluesRiff && guitar && !alone;
    song.through = draw(0.5);
    song.order = weighted(once, TRIPLET_ORDERS);
    song.ride = cymbalDraw.next() < 1 / 3.0 && (way == BandWay::shuffle || way == BandWay::walking);
    song.busyHat = cymbalDraw.next() < 1 / 3.0;
    if (const Way& table = *song.table; table.kickCells) {
        for (Steps& kick : song.kick) kick = drawn(*table.kickCells, kickDraw, [&](const Steps& bar) { return off(bar.size(), table.kicks[0], table.kicks[1]); });
        if (kickDraw.next() < 0.5) song.kick[1] = song.kick[0];
    } else song.kick[0] = song.kick[1] = weighted(kickDraw, kicksOf(way));

    Bar grid; // a shuffle's eighths are long and short: the bass holds by the time, not by the steps
    grid.sub = 4;
    grid.stepSec = 1;
    grid.shuffle = swung ? BAND_SHUFFLE : 0;
    const auto place = [&](int s) { return s + stepShift(grid, s, 0); };

    Figure figures[3];
    for (int k = 0; k < 3; ++k) figures[k] = figureOf(song, k, k ? &figures[0] : nullptr, complexity, rng.fork(std::to_string(k)));
    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, id = figureId(sec.kind), last = sec.start + sec.bars - 1;
        const bool chorus = id == 1, strums = strikes(sec.resolved.attack, params.arp), waves = song.broken && chorus && strums && sec.resolved.attack.empty(), broken = waves && guitar;
        const std::string occurrence = sec.kind + ":" + std::to_string(rep);
        const size_t progression = sec.hasResolved ? static_cast<size_t>(track.parts[static_cast<size_t>(sec.index)].progression) : 0;
        const int length = track.spans.empty() ? static_cast<int>(track.bars.size()) : track.spans[progression].second;
        const bool twelve = !funk && length == 12 && sec.bars % 12 == 0;
        Figure f = figures[id];
        if (rep > 0) { // a part that returns: bass and guitar move a place of their own
            const double share = 0.4 * track.randomness;
            Rng bass = rng.fork(std::to_string(id) + ":rep:" + occurrence), hand = rng.fork(std::to_string(id) + ":hand:" + occurrence);
            for (int h = 0; h < 2; ++h) {
                moveOwn(f.ranks[h], f.own[h], {}, share, hand);
                if (bass.next() >= share || f.spare[h].empty() || f.free[h].empty()) continue;
                const int from = f.spare[h][0], to = f.free[h][0];
                std::erase_if(f.bass[h], [&](const auto& tone) { return tone.first == from; });
                put(f.bass[h], to, "r");
                f.spare[h][0] = to;
                f.free[h][0] = from;
            }
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2, change = b.changeStep;
            const double density = densityOf(track, sec, bar);
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = f.kick[h];
            out.turnaround = twelve && bar % 12 >= 10;

            Tones bass = f.bass[h];
            if (density > 0.5 && !f.free[h].empty()) put(bass, f.free[h][0], "r");
            if (density < -0.4 && !f.spare[h].empty()) std::erase_if(bass, [&](const auto& tone) { return tone.first == f.spare[h][0]; });
            if (out.turnaround) bass = bar % 12 == 10 ? Tones { { 0, "r" }, { 4, "3" }, { 8, "5" } } : Tones { { 0, "r" }, { 4, "r" }, { 8, "5" }, { 12, "5" } };
            if (i == 0 || !(chordAt(bars[static_cast<size_t>(i) - 1], 16) == b.chord)) for (auto& [step, degree] : bass) if (step < 4 && !song.table->bassCells) degree = "r"; // a new chord starts on its root
            if (change >= 0) {
                std::erase_if(bass, [&](const auto& tone) { return tone.first == change - 1; }); // no tone of the old chord a sixteenth before
                put(bass, change, "r");
            }

            for (const int s : out.kick) if (has(stepsOf(bass), s) && (s == 0 || s == f.face[h] || (out.kick == QUARTERS && s % 4 == 0))) insert(out.shared, s); // on four beats all of them
            const Params p = track.hasForm ? withSection(params, sec.resolved, bar, 0.5) : params;
            if (way < BandWay::bluesRiff) for (const int s : firstOf(f.ghosts[h], static_cast<size_t>(jsRound(3 * 0.6 * p.syncopation)))) insert(out.ghosts, s);
            out.cymbal = song.ride ? "ride" : "hat";
            out.cymbals = cymbalPace(track.bpm) == 2 ? QUARTERS : EIGHTHS;
            if (funk) {
                static const Steps SIXTEENTHS { 15, 7, 3, 11, 13, 5 };
                for (const int s : firstOf(SIXTEENTHS, static_cast<size_t>(std::min((song.busyHat ? 4 : 0) + (chorus ? 4 : 0), sixteenthsAt(track.bpm))))) insert(out.cymbals, s);
                if (song.open && out.cymbals.size() >= EIGHTHS.size()) out.open = { 2, 6, 10, 14 };
            }
            if (way == BandWay::twelve && track.bpm <= 120) for (const int s : { 1, 5, 9, 13 }) insert(out.cymbals, s); // all triplets: the steps 0, 1 and 2 of a beat (stepShift)
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part

            // the guitar
            Tones line = song.doubled && !chorus ? bass : f.line[h];
            Steps& chords = out.chords;
            chords = f.fixed[h];
            for (const int s : firstOf(f.ranks[h], byDensity(f.own[h], density))) insert(chords, s);
            out.level = funk ? (song.hand == Hand::scratch ? 0.82 : 0.9) : way == BandWay::boogie ? 0.75 : way == BandWay::bluesRiff ? 1.25 : 1; // measured: about as loud as before the ways
            out.boogie = way == BandWay::boogie || (way == BandWay::shuffle && !chorus);
            out.stopped = way == BandWay::walking;
            out.strong = funk || way == BandWay::bluesRiff || (out.boogie && !chorus) ? out.shared : way == BandWay::twelve ? Steps { 0, 8 } : BACKBEAT;
            if (out.turnaround) {
                out.boogie = out.stopped = false;
                line.clear();
                chords = bar % 12 == 10 ? Steps { 0, 4, 8 } : Steps { 0, 4, 12 };
                out.strong = { 0 };
            } else if (broken) {
                for (int s = 0; s < 16; ++s) if (s % 4 == 0 || s % 4 == 2 || (s % 4 == 1 && track.bpm <= 120) || s == change) out.picks.push_back({ s, s == change || s % 4 == 3 ? 0 : song.order[static_cast<size_t>(s / 4 % 2 * 3 + s % 4)] });
                chords.clear();
            }
            if (!line.empty()) {
                chords.clear();
                if (change >= 0) { std::erase_if(line, [&](const auto& tone) { return tone.first == change - 1; }); put(line, change, "r"); }
            } else if (!broken || out.turnaround) {
                if (change >= 0) insert(chords, change);
                if (funk) for (const int s : f.chucks[h]) {
                    if (out.chucks.size() >= (16 - chords.size()) / 2) break;
                    if (!has(chords, s)) insert(out.chucks, s);
                }
            }
            if (change >= 0) insert(out.strong, change);
            out.bass = patternOf(bass, way == BandWay::sparse ? 6 : 4);
            out.line = patternOf(line, funk ? 2 : 4);
        }

        phraseEnds(plan, track, sections, n, twelve, f.bassFirst, strums && !waves, occurrence, rng);
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const auto late = [](const auto& tone) { return tone.step >= 12; };
            const auto held = [](std::vector<BassStep>& tones) { if (!tones.empty()) tones.back().len = std::min(tones.back().len, 12.0 - tones.back().step); }; // the run follows
            if (out.end == "bass") { // the last beat's own strikes give way to the run
                std::erase_if(out.bass, late);
                held(out.bass);
                Tones run = funk ? Tones { { 13, "5" }, { 14, "b7" }, { 15, "ap" } } : swung ? Tones { { 12, "5" }, { 13, "6" }, { 14, "ap" } } : Tones { { 12, "5" }, { 14, "ap" } };
                if (b.changeStep >= 12) put(run, b.changeStep, "r");
                for (const BassStep& tone : patternOf(run, 4)) out.bass.push_back(tone);
            }
            if (out.end == "chords") {
                std::erase_if(out.chords, [](int s) { return s >= 12; });
                std::erase_if(out.chucks, [](int s) { return s >= 12; });
                std::erase_if(out.line, late);
                held(out.line);
                for (const int s : funk ? Steps { 13, 14, 15 } : swung ? Steps { 12, 13, 14 } : Steps { 12, 14 }) { insert(out.chords, s); insert(out.strong, s); }
                if (b.changeStep >= 12) { insert(out.chords, b.changeStep); std::erase(out.chucks, b.changeStep); }
            }
            for (std::vector<BassStep>* tones : { &out.bass, &out.line }) for (BassStep& tone : *tones) tone.len = (place(tone.step + static_cast<int>(tone.len)) - place(tone.step)) * song.table->length;
            if (funk) for (const BassStep& tone : out.line) out.muted.push_back(tone.step);
            if (!strums) { out.chords.clear(); out.chucks.clear(); out.line.clear(); out.muted.clear(); out.strong.clear(); } // picked: the pattern of before
            // an accent is a strike of the guitar
            std::erase_if(out.strong, [&](int s) { return !has(out.chords, s) && std::none_of(out.line.begin(), out.line.end(), [&](const BassStep& tone) { return tone.step == s; })
                && std::none_of(out.picks.begin(), out.picks.end(), [&](const auto& pick) { return pick.first == s; }); });
            std::erase_if(out.shared, [&](int s) { return std::none_of(out.bass.begin(), out.bass.end(), [&](const BassStep& tone) { return tone.step == s; }); });
            onlyWhoPlays(out, track);
        }
    }
}

} // namespace btg::detail
