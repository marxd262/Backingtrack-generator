// The band's plans for reggae and country, see band.h. The rules and their weights: docs/superpowers/plans/2026-12-24-band-reggae-country.md, task 2; the songs they were counted
// from: docs/superpowers/specs/2026-12-24-band-reggae-country-design.md. Only reggae's bass, its doubled skank and the train's ghost notes leave the eighths.
#include "band_internal.h"

#include "articulation_internal.h"

namespace btg::detail {

namespace {

using Tones = std::vector<std::pair<int, std::string>>; // the bass by step and degree

const Steps EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 }, QUARTERS { 0, 4, 8, 12 }, SKANK { 2, 6, 10, 14 };

Steps stepsOf(const Tones& tones) { Steps out; for (const auto& [step, degree] : tones) out.push_back(step); return out; }
Steps together(Steps list, const Steps& more) { for (const int s : more) insert(list, s); return list; }
void put(Tones& tones, int step, const std::string& degree) {
    const auto at = std::lower_bound(tones.begin(), tones.end(), step, [](const auto& tone, int s) { return tone.first < s; });
    if (at != tones.end() && at->first == step) at->second = degree;
    else tones.insert(at, { step, degree });
}
size_t more(int low, int high, double complexity, Rng& rng) { int n = low; for (int k = low; k < high; ++k) n += rng.next() < complexity; return static_cast<size_t>(n); }
// a thinner part plays one of its own strikes less, a denser one one more
size_t byDensity(size_t own, double density) { return density > 0.5 ? own + 1 : density < -0.4 && own > 0 ? own - 1 : own; }
double densityOf(const Track& track, const Section& sec, int bar) { return track.hasForm ? densityAt(sec.resolved, bar) : 0; }

// ---------- reggae ----------

// The half bars the counted basses play, by the number of artists: none that only one plays. A bar is two of them.
const std::vector<std::pair<Steps, double>> CELLS { { { 0, 4 }, 7 }, { { 0, 3, 4, 7 }, 5 }, { { 0, 2, 4, 6 }, 6 }, { { 0 }, 6 }, { { 0, 3, 4, 6 }, 5 }, { { 0, 2 }, 4 },
                                                    { { 0, 2, 3, 4, 5, 6 }, 3 }, { { 0, 1, 2, 3, 4, 6 }, 4 }, { { 0, 2, 4 }, 3 }, { { 0, 6 }, 3 }, { { 0, 3, 6 }, 2 }, { { 0, 3, 5, 6 }, 2 },
                                                    { { 0, 3 }, 2 }, { { 0, 3, 4, 5, 6 }, 2 }, { { 0, 1, 2 }, 2 }, { { 0, 1, 3, 4, 6 }, 2 }, { { 0, 2, 3, 4, 5, 6, 7 }, 2 } };
// ... which degree follows which
const std::map<std::string, std::vector<std::pair<std::string, double>>> NEXT { { "r", { { "r", 0.45 }, { "5", 0.27 }, { "3", 0.16 }, { "6", 0.12 } } },
                                                                                { "5", { { "5", 0.3 }, { "r", 0.35 }, { "3", 0.15 }, { "6", 0.2 } } },
                                                                                { "3", { { "r", 0.4 }, { "5", 0.5 }, { "3", 0.1 } } }, { "6", { { "5", 0.6 }, { "r", 0.4 } } } };
// ... and how often they strike each sixteenth
const Weights BASS_GRID { { 1, 0.18 }, { 2, 0.51 }, { 3, 0.54 }, { 4, 0.61 }, { 5, 0.37 }, { 6, 0.65 }, { 7, 0.28 }, { 8, 0.92 }, { 9, 0.17 }, { 10, 0.4 }, { 11, 0.34 }, { 12, 0.67 }, { 13, 0.31 }, { 14, 0.6 }, { 15, 0.28 } };
const int REST = 4; // the bass leaves one gap of a beat in every bar: there the others are heard

struct Line { // a bar of reggae's bass
    Tones tones;
    Steps spare, free; // the order in which tones go and new ones come
};

bool rests(const Tones& tones) {
    for (size_t k = 0; k < tones.size(); ++k) if ((k + 1 < tones.size() ? tones[k + 1].first : 16) - tones[k].first >= REST) return true;
    return false;
}
void drop(Line& line) { std::erase_if(line.tones, [&](const auto& tone) { return tone.first == line.spare.front(); }); line.spare.erase(line.spare.begin()); }
bool add(Line& line) { // a root on the first free step that leaves the rest open
    for (const int s : line.free) {
        Tones tones = line.tones;
        put(tones, s, "r");
        if (!rests(tones)) continue;
        line.tones = tones;
        std::erase(line.free, s);
        return true;
    }
    return false;
}

Line lineOf(BandWay way, bool late, size_t count, Rng& rng) {
    Steps steps;
    do {
        steps = weighted(rng, CELLS);
        for (const int s : weighted(rng, CELLS)) steps.push_back(8 + s);
        if (late) steps.erase(steps.begin());
        Tones shape;
        for (const int s : steps) shape.push_back({ s, "" });
        if (steps.size() == count && rests(shape) && (way != BandWay::oneDrop || has(steps, 12)) && steps[0] <= 4) break;
    } while (true);
    Line line;
    for (const int s : steps) line.tones.push_back({ s, "" });
    return line;
}
void sing(Line& line, Rng& rng) { // the degrees
    std::string last = "r";
    for (auto& [step, degree] : line.tones) {
        const bool root = rng.next() < 0.7;
        const std::string next = weighted(rng, NEXT.at(last));
        last = degree = &degree == &line.tones.front().second || (step == 8 && root) ? "r" : next;
    }
}

// ---------- country ----------

const std::vector<std::pair<Steps, double>> ROCK_KICKS { { { 0, 6, 8 }, 5 }, { { 0, 8, 10 }, 4 }, { { 0, 8, 10, 14 }, 3 } };
const std::vector<std::pair<std::vector<std::string>, double>> WALKING { { { "r", "3", "5", "3" }, 5 }, { { "r", "3", "5", "6" }, 4 }, { { "r", "r", "r", "r" }, 4 }, { { "r", "3", "5", "r" }, 3 } };
// how often the counted guitars strum each eighth: with a rhythm of their own, with the kick, and between the chords of the boom-chick and of honky-tonk
const Weights STRUM { { 2, 0.52 }, { 4, 0.76 }, { 6, 0.7 }, { 8, 0.78 }, { 10, 0.67 }, { 12, 0.77 }, { 14, 0.7 } };
const Weights WITH_KICK { { 2, 0.53 }, { 4, 0.62 }, { 6, 0.68 }, { 8, 0.59 }, { 10, 0.62 }, { 12, 0.58 }, { 14, 0.54 } }, LATE_WITH_KICK { WITH_KICK.begin() + 2, WITH_KICK.end() };
const Weights CHICK { { 2, 0.53 }, { 6, 0.6 }, { 10, 0.59 }, { 14, 0.53 } }, HONKY { { 2, 0.34 }, { 6, 0.54 }, { 10, 0.52 }, { 14, 0.48 } };

struct Hand { // a bar of the guitar: strokes that are always there, and an order of others, of which it plays the first `own`
    Steps fixed, ranks;
    size_t own = 0;
    Steps played(double density) const { return together(fixed, firstOf(ranks, byDensity(own, density))); }
};
struct Bars { Steps kick[2]; Tones bass[2]; Hand hand[2]; };

Tones line(const Steps& steps, const std::vector<std::string>& degrees) { Tones out; for (size_t k = 0; k < steps.size(); ++k) out.push_back({ steps[k], degrees[k] }); return out; }

// what a country song has once: its kick, where its bass ends a bar, whether its bass alternates with the fifth, whether its guitar plays the same in both bars
struct Habits { Steps kick; bool kickBefore3; int last; bool fifth, sameHand; };

Bars barsOf(BandWay way, int id, const Habits& song, const Bars& verse, double complexity, Rng rng) {
    const bool chorus = id == 1;
    Bars f;
    for (int h = 0; h < 2; ++h) {
        const double a = rng.next(), b = rng.next(), c = rng.next();
        Hand& hand = f.hand[h];
        const bool repeats = h == 1 && song.sameHand && (way == BandWay::countryRock || way == BandWay::withKick);
        const auto strokes = [&](const Steps& fixed, const Weights& weights, int low, int high) { hand.fixed = fixed; hand.ranks = ranked(weights, fixed, rng); hand.own = more(low, high, complexity, rng); };
        const auto fillUp = [&](const Steps& fixed, const Weights& weights, size_t total) { hand.fixed = fixed; hand.own = total + (rng.next() < complexity) - fixed.size(); hand.ranks = ranked(weights, fixed, rng); };
        f.kick[h] = { 0, 8 };
        switch (way) {
        case BandWay::honkyTonk:
            f.bass[h] = chorus ? line(QUARTERS, weighted(rng, WALKING)) : line({ 0, 8 }, { "r", "5" });
            if (chorus) strokes(QUARTERS, HONKY, 0, 2);
            else { Rng light = rng.fork("light:" + std::to_string(h)); hand = { { 4, 12 }, ranked(HONKY, {}, light), 0 }; } // for a dense part only
            break;
        case BandWay::countryRock:
            if (a < 0.7) f.kick[h] = song.kick;
            f.bass[h] = line(EIGHTHS, std::vector<std::string>(8, "r"));
            if (a >= 0.4) f.bass[h][1 + static_cast<size_t>(b * 7)].second = c < 0.6 ? "5" : "3";
            if (repeats) break;
            if (chorus) { const Steps fixed = together({ 0, 4, 12 }, verse.hand[h].played(0)); fillUp(fixed, STRUM, std::max<size_t>(6, fixed.size() + 1)); }
            else strokes({ 0 }, STRUM, 4, 5);
            break;
        case BandWay::withKick:
            f.kick[h] = { 0, 6, 8 };
            f.bass[h] = line({ 0, 6, 8, song.last }, { "r", "r", a < 0.6 ? "r" : "5", b < 0.6 ? "5" : "r" });
            if (repeats) break;
            if (chorus) fillUp({ 0, 4, 12 }, WITH_KICK, 6);
            else strokes({ 0 }, LATE_WITH_KICK, 1, 2);
            break;
        case BandWay::boomChick:
            if (h == 1 && song.kickBefore3) f.kick[h] = { 0, 6, 8 };
            f.bass[h] = line({ 0, 8 }, { "r", song.fifth ? "5" : "r" });
            strokes({ 4, 12 }, CHICK, chorus ? 1 : 0, chorus ? 3 : 1);
            break;
        default: // the train
            f.kick[h] = QUARTERS;
            f.bass[h] = line(QUARTERS, { "r", "5", "r", "5" });
            hand.fixed = SKANK;
        }
        if (repeats) hand = f.hand[0];
        hand.own = std::min(hand.own, hand.ranks.size());
    }
    return f;
}

} // namespace

void planReggae(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng) {
    Rng wayDraw = rng.fork("way"), kickDraw = rng.fork("kick"), cymbalDraw = rng.fork("cymbal");
    const BandWay way = weighted(wayDraw, std::vector<std::pair<BandWay, double>> { { BandWay::onTheOne, 0.5 }, { BandWay::oneDrop, 0.3 }, { BandWay::steppers, 0.2 } });
    const bool plainKick = kickDraw.next() < 0.5, before3 = kickDraw.next() < 0.5, late = kickDraw.next() < 0.25, doubled = kickDraw.next() < 1.0 / 6;
    const Steps kick = way == BandWay::oneDrop ? Steps { 4, 12 } : way == BandWay::steppers ? QUARTERS : plainKick ? Steps { 0, 8 } : before3 ? Steps { 0, 6, 8 } : Steps { 0, 8, 14 };
    const double complexity = track.complexity.value_or(0.5);

    Line figures[3][2];
    bool bassFirst[3] {};
    for (int k = 0; k < 3; ++k) {
        Rng figure = rng.fork(std::to_string(k));
        const auto tones = [&] { return more(5, 8, complexity, figure); };
        Line (&f)[2] = figures[k];
        const size_t first = tones();
        f[0] = lineOf(way, late, first, figure);
        const bool repeats = figure.next() < 0.33;
        if (!repeats) { const size_t second = tones(); f[1] = lineOf(way, late, second, figure); }
        sing(f[0], figure);
        if (repeats) f[1] = f[0]; else sing(f[1], figure);
        for (Line& bar : f) {
            for (const int s : ranked(BASS_GRID, {}, figure)) {
                const Steps steps = stepsOf(bar.tones);
                if (s <= steps[0]) continue; // a late start stays one
                if (!has(steps, s)) bar.free.push_back(s);
                else if (s != 8 && (s != 12 || way != BandWay::oneDrop)) bar.spare.push_back(s);
            }
        }
        bassFirst[k] = figure.next() < 0.5;
    }

    // the time: eighths, in the chorus two sixteenths more than in the verse, as long as that makes no more than six strikes a second
    const bool busy = cymbalDraw.next() < 1.0 / 3;
    Weights between;
    for (int s = 1; s < 16; s += 2) between.push_back({ s, 1 });
    const Steps sixteenths = ranked(between, {}, cymbalDraw);

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, id = figureId(sec.kind), last = sec.start + sec.bars - 1;
        const bool chorus = id == 1, strums = strikes(sec.resolved.attack, params.arp);
        const std::string occurrence = sec.kind + ":" + std::to_string(rep);
        Line f[2] = { figures[id][0], figures[id][1] };
        if (rep > 0) { // a part that returns: a tone goes and another comes
            Rng move = rng.fork(std::to_string(id) + ":rep:" + occurrence);
            for (Line& bar : f) {
                Line other = bar;
                if (move.next() < 0.4 * track.randomness && !other.spare.empty()) { drop(other); if (add(other)) bar = other; }
            }
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2;
            const double density = densityOf(track, sec, bar);
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = kick;
            Line tones = f[h];
            if (density > 0.5) add(tones);
            else if (density < -0.4 && !tones.spare.empty()) drop(tones);
            if (b.changeStep >= 0) put(tones.tones, b.changeStep, "r");
            out.bass = patternOf(tones.tones, 16);
            for (BassStep& s : out.bass) s.len = std::min(2.0, s.len * 2 / 3);
            out.chords = out.strong = SKANK;
            if (doubled && chorus) out.chords = together(SKANK, { 3, 7, 11, 15 });
            out.cymbal = "hat";
            out.cymbals = track.bpm > 180 ? QUARTERS : track.bpm > 120 ? EIGHTHS : together(EIGHTHS, firstOf(sixteenths, (busy ? 2u : 0u) + (chorus ? 2u : 0u)));
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part
        }

        phraseEnds(plan, track, sections, n, false, bassFirst[id], strums, occurrence, rng, false);
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            if (out.end == "bass") {
                std::erase_if(out.bass, [](const BassStep& s) { return s.step >= 12; });
                out.bass.back().len = std::min(out.bass.back().len, (12 - out.bass.back().step) * 2 / 3.0);
                out.bass.push_back({ 12, "5", 4.0 / 3 });
                out.bass.push_back({ 14, b.next.root != chordAt(b, 15).root ? "ap" : "o", 4.0 / 3 });
            }
            if (out.end == "chords") for (Steps* steps : { &out.chords, &out.strong }) std::erase_if(*steps, [](int s) { return s >= 12; });
            if (!strums) { out.chords.clear(); out.strong.clear(); } // picked: the pattern of before
            for (const BassStep& s : out.bass) if (has(out.kick, s.step)) insert(out.shared, s.step);
            onlyWhoPlays(out, track);
        }
    }
}

void planCountry(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng) {
    std::vector<std::pair<BandWay, double>> ways { { BandWay::honkyTonk, 0.3 }, { BandWay::countryRock, 0.25 }, { BandWay::withKick, 0.2 }, { BandWay::boomChick, 0.15 }, { BandWay::train, 0.1 } };
    if (track.tag("rhythm", "swing")) ways.resize(1);
    else if (track.tag("rhythm", "straight")) ways.erase(ways.begin());
    Rng wayDraw = rng.fork("way"), kickDraw = rng.fork("kick");
    const BandWay way = weighted(wayDraw, ways);
    plan.swung = way == BandWay::honkyTonk;
    Habits song;
    song.kick = weighted(kickDraw, ROCK_KICKS);
    song.kickBefore3 = kickDraw.next() < 0.45;
    song.last = kickDraw.next() < 0.5 ? 12 : 14;
    song.fifth = kickDraw.next() < 0.5;
    song.sameHand = kickDraw.next() < 0.6;
    const double complexity = track.complexity.value_or(0.5);
    Bars figures[3];
    for (int k = 0; k < 3; ++k) figures[k] = barsOf(way, k, song, figures[0], complexity, rng.fork(std::to_string(k)));

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, id = figureId(sec.kind), last = sec.start + sec.bars - 1;
        const bool chorus = id == 1, strums = strikes(sec.resolved.attack, params.arp);
        const std::string occurrence = sec.kind + ":" + std::to_string(rep);
        const Bars& f = figures[id];
        Hand hands[2] = { f.hand[0], f.hand[1] };
        if (rep > 0) {
            const bool same = f.hand[0].played(0) == f.hand[1].played(0);
            Rng move = rng.fork(std::to_string(id) + ":rep:" + occurrence);
            for (Hand& hand : hands) moveOwn(hand.ranks, hand.own, {}, 0.4 * track.randomness, move);
            if (same) hands[1] = hands[0];
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2;
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = f.kick[h];
            if (way == BandWay::train) { out.snare = SKANK; for (int s = 0; s < 16; ++s) if (!has(SKANK, s)) out.ghosts.push_back(s); }
            else {
                out.cymbal = "hat";
                out.cymbals = track.bpm > 180 ? QUARTERS : EIGHTHS;
                if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part
            }

            Tones bass = f.bass[h];
            const int change = b.changeStep;
            if (change >= 0) put(bass, change, "r");
            const bool moves = b.next.root != chordAt(b, 15).root;
            if (moves && rng.fork("approach:" + occurrence + ":" + std::to_string(bar)).next() < (way == BandWay::honkyTonk ? 0.5 : 0.2)) { // the bass walks to the next root
                if (way == BandWay::countryRock || way == BandWay::withKick) { if (bass.back().first != change) bass.back().second = "w1"; }
                else if (change != 12) {
                    if (way == BandWay::honkyTonk && change < 0) put(bass, 8, "w2");
                    put(bass, 12, "w1");
                }
            }
            out.bass = patternOf(bass, 16);
            for (BassStep& s : out.bass) s.len *= way == BandWay::countryRock ? 0.75 : 0.92;
            for (const int s : out.kick) if (has(stepsOf(bass), s)) out.shared.push_back(s);
            if (!strums) continue; // picked: the pattern of before

            out.chords = hands[h].played(densityOf(track, sec, bar));
            if (way == BandWay::train) out.low = { { 0, "r", 4 }, { 4, "5", 4 }, { 8, "r", 4 }, { 12, "5", 4 } };
            else if (way == BandWay::boomChick || (way == BandWay::honkyTonk && !chorus)) out.low = { { 0, "r", 4 }, { 8, "5", 4 } };
            out.strong = way == BandWay::train ? (chorus ? SKANK : Steps {}) : chorus || !out.low.empty() ? Steps { 4, 12 } : Steps { 0 };
            if (change >= 0) {
                const auto low = std::find_if(out.low.begin(), out.low.end(), [&](const BassStep& s) { return s.step == change; });
                if (low != out.low.end()) low->degree = "r"; else insert(out.chords, change);
            }
        }

        phraseEnds(plan, track, sections, n, false, false, strums, occurrence, rng, false);
        for (int i = sec.start; i <= last; ++i) {
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            if (out.end == "bass" || out.end == "chords") out.end.clear(); // nobody fills but the drums, at the end of a part
            onlyWhoPlays(out, track);
        }
    }
}

} // namespace btg::detail
