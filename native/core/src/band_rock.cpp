// The band's plan for rock, hard rock and pop-punk, see band.h. The rules and their weights: docs/superpowers/plans/2026-12-24-band-rock.md, task 2; the songs they were counted
// from: docs/superpowers/specs/2026-12-24-band-rock-design.md. Kick, bass and guitar play eighths only.
#include "band_internal.h"

#include "articulation_internal.h"
#include "profiles.h"

namespace btg::detail {

namespace {

const Steps ALL { 0, 2, 4, 6, 8, 10, 12, 14 };

struct Style {
    std::vector<std::pair<RockWay, double>> ways;  // with their shares
    std::vector<std::pair<Steps, double>> kicks;   // the patterns of a bar, by the number of artists who play them
    double repeat;                                 // the chance that a figure's second bar is its first again
    Weights own;                                   // how often a rhythm guitar strikes each eighth: where a player puts strikes of its own
};
const Style ROCK { { { RockWay::straight, 0.4 }, { RockWay::driving, 0.3 }, { RockWay::figure, 0.3 } },
                   { { { 0, 8 }, 41 }, { { 0, 8, 10 }, 38 }, { { 0, 6, 8 }, 27 }, { { 0, 2, 8, 10 }, 22 }, { { 0, 6, 8, 14 }, 21 } },
                   0.4, { { 2, 0.46 }, { 4, 0.66 }, { 6, 0.59 }, { 8, 0.57 }, { 10, 0.59 }, { 12, 0.65 }, { 14, 0.6 } } };
const Style HARD_ROCK { { { RockWay::stops, 0.4 }, { RockWay::riff, 0.4 }, { RockWay::hardDriving, 0.2 } },
                        { { { 0, 8 }, 14 }, { { 0, 8, 10 }, 13 }, { { 0, 6, 8 }, 8 } },
                        0.25, { { 2, 0.45 }, { 4, 0.52 }, { 6, 0.48 }, { 8, 0.51 }, { 10, 0.48 }, { 12, 0.49 }, { 14, 0.52 } } };
const Style POP_PUNK { { { RockWay::popRiff, 0.45 }, { RockWay::punk, 0.4 }, { RockWay::four, 0.15 } },
                       { { { 0, 2, 8, 10 }, 4 }, { { 0, 8, 10 }, 4 }, { { 0, 8, 10, 14 }, 3 } },
                       0.6, { { 2, 0.66 }, { 4, 0.77 }, { 6, 0.69 }, { 8, 0.83 }, { 10, 0.74 }, { 12, 0.77 }, { 14, 0.72 } } };
const Weights CHORUS_BEATS { { 4, 1 }, { 8, 1.5 }, { 12, 1 } };
const std::map<int, double> KICK_WEIGHTS { { 2, 0.5 }, { 4, 0.05 }, { 6, 1 }, { 8, 1.6 }, { 10, 1 }, { 12, 0.05 }, { 14, 0.7 } }; // which strikes of a figure the kick takes

template <typename T> const T& weighted(Rng& rng, const std::vector<std::pair<T, double>>& items) {
    double sum = 0;
    for (const auto& [value, weight] : items) sum += weight;
    double x = rng.next() * sum;
    for (const auto& [value, weight] : items) if ((x -= weight) < 0) return value;
    return items.back().first;
}

bool offBeat(int step) { return step % 4 == 2; }
Steps without(const Steps& list, const Steps& others) { Steps out; for (const int s : list) if (!has(others, s)) out.push_back(s); return out; }

// A figure: two bars. `bass` and `chords` are the players' own strikes as ranks, as in band.cpp; in the ways that start from a figure `chords` are its strikes beside the kick.
struct Figure {
    Steps kick[2], shared[2], bass[2], chords[2], ghosts[2];
    size_t bassOwn[2] {}, chordsOwn[2] {};
    std::string degree[2]; // the one bass tone of the bar that is not the root, empty: none ...
    double place[2] {};    // ... and which of the tones off the shared hits it is
    bool bassFirst = false;
};

// bass and guitar play one figure, and the kick a part of it
bool shaped(RockWay way, int id) { return way == RockWay::figure || way == RockWay::riff || (way == RockWay::popRiff && id != 1); }

Figure figureOf(const Style& style, RockWay way, int id, const Steps (&home)[2], double complexity, Rng rng) {
    const auto more = [&](int low, int high) { int n = low; for (int k = low; k < high; ++k) n += rng.next() < complexity; return static_cast<size_t>(n); };
    Figure f;
    Steps figure[2];
    const bool one = shaped(way, id);
    const size_t strikes = !one ? 0 : way == RockWay::figure ? more(4, 6) : way == RockWay::riff ? more(4, 5) : more(5, 6);
    const bool repeats = rng.next() < style.repeat;
    bool same = false;
    for (int h = 0; h < 2 && !same; ++h) {
        if (one) {
            do { // at least three strikes that are not the snare's, one of them off the beat
                figure[h] = { 0 };
                for (const int s : firstOf(ranked(style.own, {}, rng), strikes - 1)) insert(figure[h], s);
            } while (without(figure[h], { 4, 12 }).size() < 3 || std::none_of(figure[h].begin(), figure[h].end(), offBeat));
            Weights weights, off;
            for (const int s : figure[h]) if (s) { weights.push_back({ s, KICK_WEIGHTS.at(s) }); if (offBeat(s)) off.push_back(weights.back()); }
            Steps kick = firstOf(ranked(weights, {}, rng), more(3, 4) - 1);
            if (std::none_of(kick.begin(), kick.end(), offBeat)) kick.back() = ranked(off, {}, rng).front();
            f.kick[h] = { 0 };
            for (const int s : kick) insert(f.kick[h], s);
        } else if (way == RockWay::four) f.kick[h] = { 0, 4, 8, 12 };
        else {
            f.kick[h] = home[rng.next() < 0.7 ? 0 : 1];
            const double knob = rng.next();
            Weights off;
            for (const int s : { 2, 6, 10, 14 }) off.push_back({ s, KICK_WEIGHTS.at(s) });
            const Steps added = ranked(off, f.kick[h], rng);
            if (knob < 2 * complexity - 1) insert(f.kick[h], added.front());
            else if (knob < 1 - 2 * complexity) f.kick[h] = { 0, 8 };
        }
        same = h == 0 && repeats && std::any_of(f.kick[0].begin(), f.kick[0].end(), offBeat);
    }
    if (same) { f.kick[1] = f.kick[0]; figure[1] = figure[0]; }
    const auto offs = [&](int h) { return std::any_of(f.kick[h].begin(), f.kick[h].end(), offBeat); };
    if (way != RockWay::four && !offs(0) && !offs(1)) insert(f.kick[1], 10); // the figure needs its face

    for (int h = 0; h < 2; ++h) {
        if (h && same) { f.shared[1] = f.shared[0]; f.bass[1] = f.bass[0]; f.chords[1] = f.chords[0]; f.bassOwn[1] = f.bassOwn[0]; f.chordsOwn[1] = f.chordsOwn[0]; break; }
        f.shared[h] = { 0 };
        if (way == RockWay::four) insert(f.shared[h], 8);
        else if (offs(h)) { Steps off; for (const int s : f.kick[h]) if (offBeat(s)) off.push_back(s); insert(f.shared[h], rng.pick(off)); }
        f.bass[h] = ranked(style.own, f.kick[h], rng);
        f.bassOwn[h] = more(1, 2);
        if (one) {
            f.chords[h] = without(figure[h], f.kick[h]);
            f.chordsOwn[h] = f.chords[h].size();
            for (const int s : ranked(style.own, figure[h], rng)) f.chords[h].push_back(s);
        } else if (way == RockWay::stops) {
            f.chords[h] = ranked(style.own, f.kick[h], rng);
            f.chordsOwn[h] = more(3, 4);
            f.chordsOwn[h] -= std::min(f.chordsOwn[h], f.kick[h].size());
        } else {
            f.chords[h] = ranked(id == 1 ? CHORUS_BEATS : style.own, f.shared[h], rng);
            f.chordsOwn[h] = more(3, 5) - f.shared[h].size();
        }
    }
    const bool punk = &style == &POP_PUNK;
    const double chance = rng.next();
    const int which = rng.integer(0, 1);
    for (int h = 0; h < 2; ++h) {
        const double other = rng.next(), d = rng.next();
        if (punk ? chance < 0.5 && h == which : other < 0.6) f.degree[h] = punk ? (d < 0.5 ? "5" : "o") : &style == &ROCK ? (d < 0.5 ? "5" : d < 0.8 ? "o" : "b7") : d < 0.5 ? "o" : "b7";
        f.place[h] = rng.next();
        f.ghosts[h] = ranked(GHOSTS, f.kick[h], rng);
    }
    f.bassFirst = rng.next() < 0.5;
    return f;
}

} // namespace

int cymbalPace(double bpm) { return bpm > 180 ? 2 : bpm >= 140 ? 1 : 0; }

std::string rockPlanKey(const Json& track) {
    const Json* band = member(track, "band");
    if (band == nullptr || !band->is_number() || *band < 2) return "";
    const Json* tags = member(track, "tags");
    const Json* mood = tags == nullptr ? nullptr : member(*tags, "mood");
    const Json* layers = member(track, "layers");
    const Json* drums = layers == nullptr ? nullptr : member(*layers, "drums");
    const Json* bpm = member(track, "bpm");
    const bool hard = mood != nullptr && std::find(mood->begin(), mood->end(), "dark") != mood->end();
    const bool off = track.contains("drumsOff") || (drums != nullptr && !truthy(*drums));
    return std::string(hard ? "hard" : "rock") + std::to_string(bpm != nullptr && bpm->is_number() ? cymbalPace(bpm->get<double>()) : 0) + (hard && off ? "off" : "");
}

void planRock(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng) {
    const Style& style = track.tag("mood", "dark") ? HARD_ROCK : track.tag("bass", "bouncy") ? POP_PUNK : ROCK;
    const bool hard = &style == &HARD_ROCK, punk = &style == &POP_PUNK;
    Rng wayDraw = rng.fork("way"), kickDraw = rng.fork("kick"), cymbalDraw = rng.fork("cymbal");
    const RockWay way = weighted(wayDraw, style.ways);
    Steps home[2]; // the song's kick patterns, the first is the usual one
    home[0] = weighted(kickDraw, style.kicks);
    auto rest = style.kicks;
    std::erase_if(rest, [&](const auto& kick) { return kick.first == home[0]; });
    home[1] = weighted(kickDraw, rest);
    const double complexity = track.complexity.value_or(0.5);
    Figure figures[3];
    for (int k = 0; k < 3; ++k) figures[k] = figureOf(style, way, k, home, complexity, rng.fork(std::to_string(k)));
    if (way == RockWay::stops) figures[1] = figures[0]; // the chorus is the verse's figure left to ring

    // what keeps the time: at most six strikes a second, and no more in the chorus than in the verse
    const bool quarters = cymbalDraw.next() < 0.5, ride = cymbalDraw.next() < (hard ? 0.6 : 0.67), busy = cymbalDraw.next() < (punk ? 0.4 : 0.3);
    const int pace = cymbalPace(track.bpm);
    const bool eighths = pace == 0 || (pace == 1 && !(hard && quarters));
    const std::string open = punk ? "hatHalf" : ride ? "ride" : hard ? "crash" : "hatHalf";
    const bool openEighths = eighths && busy && open != "crash";

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, id = figureId(sec.kind), last = sec.start + sec.bars - 1;
        const bool chorus = id == 1, strums = strikes(sec.resolved.attack, params.arp);
        const std::string occurrence = sec.kind + ":" + std::to_string(rep);
        Figure f = figures[id];
        if (rep > 0) {
            Rng move = rng.fork(std::to_string(id) + ":rep:" + occurrence);
            for (int h = 0; h < 2; ++h) {
                moveOwn(f.bass[h], f.bassOwn[h], {}, 0.4 * track.randomness, move);
                moveOwn(f.chords[h], f.chordsOwn[h], {}, 0.4 * track.randomness, move);
            }
        }
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2;
            const Params p = track.hasForm ? withSection(params, sec.resolved, bar, 0.5) : params;
            const double density = track.hasForm ? densityAt(sec.resolved, bar) : 0;
            const auto own = [&](const Steps& ranks, size_t count) { // a thin part plays one strike of its own less, a dense one one more
                Steps sorted;
                for (const int s : firstOf(ranks, density > 0.5 ? count + 1 : density < -0.4 && count > 0 ? count - 1 : count)) insert(sorted, s);
                return sorted;
            };
            out.way = way;
            out.figure = id;
            out.half = h;
            out.kick = f.kick[h];
            out.shared = f.shared[h];
            for (const int s : firstOf(f.ghosts[h], static_cast<size_t>(jsRound(3 * 0.6 * p.syncopation)))) insert(out.ghosts, s);

            Steps bass = ALL, chords = ALL;
            if (shaped(way, id)) {
                bass = f.kick[h];
                for (const int s : firstOf(f.chords[h], f.chordsOwn[h])) insert(bass, s);
                chords = bass;
                if (way == RockWay::riff && chorus) chords = f.shared[h];
                else if (way == RockWay::riff) out.muted = without(bass, f.kick[h]);
            } else if (way == RockWay::straight) {
                bass = f.kick[h];
                for (const int s : own(f.bass[h], f.bassOwn[h])) insert(bass, s);
                chords = f.shared[h];
                for (const int s : own(f.chords[h], f.chordsOwn[h])) insert(chords, s);
            } else if (way == RockWay::stops) {
                chords = f.kick[h];
                for (const int s : own(f.chords[h], f.chordsOwn[h])) insert(chords, s);
                out.stopped = !chorus;
            } else if (way == RockWay::hardDriving && chorus) chords = f.shared[h];
            else if (way == RockWay::four && !chorus) std::erase(chords, 2);
            if (!chorus && (way == RockWay::driving || way == RockWay::punk || way == RockWay::four || way == RockWay::hardDriving || way == RockWay::straight)) out.muted = without(chords, f.shared[h]);
            if (&style == &ROCK && id == 2) out.muted.clear(); // rock's bridge is open
            if (b.changeStep >= 0) { insert(bass, b.changeStep); insert(chords, b.changeStep); std::erase(out.muted, b.changeStep); } // a half-bar chord is struck where it starts, and open

            out.cymbal = chorus ? open : "hat";
            out.cymbals = (chorus ? openEighths : eighths) ? ALL : Steps { 0, 4, 8, 12 };
            if (i == sec.start && i > 0 && sec.resolved.crash) std::erase(out.cymbals, 0); // the crash that starts the part

            std::vector<std::pair<int, std::string>> tones;
            const Steps loose = without(bass, f.shared[h]);
            const int other = f.degree[h].empty() || loose.empty() ? -1 : loose[static_cast<size_t>(f.place[h] * static_cast<double>(loose.size()))];
            for (const int s : bass) tones.push_back({ s, s == other ? f.degree[h] : "r" });
            const std::string& root = chordAt(b, 15).root;
            const bool moves = b.next.root != root;
            if (moves && bass.back() == 14 && rng.fork("approach:" + occurrence + ":" + std::to_string(bar)).next() < 0.3) tones.back().second = "ap";
            out.bass = patternOf(tones, 16);
            if (way == RockWay::riff) for (BassStep& s : out.bass) if (has(out.muted, s.step)) s.len = 2;
            out.chords = chords;
        }

        phraseEnds(plan, track, sections, n, false, f.bassFirst, strums, occurrence, rng);
        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const auto clear = [](Steps& steps) { std::erase_if(steps, [](int s) { return s >= 12; }); };
            if (hard && (out.end == "bass" || out.end == "chords")) // everybody but the drums stops, so not without them, and not on a chord that starts there
                out.end = strums && sec.plays("drums") && track.layer("drums") && !track.drumsOff && b.changeStep < 12 ? "stop" : "";
            if (out.end == "bass" || out.end == "stop") {
                std::erase_if(out.bass, [](const BassStep& s) { return s.step >= 12; });
                out.bass.back().len = std::min(out.bass.back().len, 12.0 - out.bass.back().step);
            }
            if (out.end == "bass") {
                const bool moves = b.next.root != chordAt(b, 15).root;
                out.bass.push_back({ 12, "5", 2 });
                out.bass.push_back({ 14, moves ? "ap" : "o", 2 });
            }
            if (out.end == "chords" || out.end == "stop") { clear(out.chords); clear(out.muted); }
            if (out.end == "chords") { out.chords.push_back(12); out.chords.push_back(14); }
            if (!strums) { out.chords.clear(); out.muted.clear(); out.stopped = false; } // picked: the pattern of before
            // a layer that is switched off ends nothing
            const std::string& player = out.end == "pause" ? out.pause : out.end;
            if (!player.empty() && player != "stop" && !track.layer(player)) { out.end.clear(); out.pause.clear(); out.fillBeats = 0; }
        }
    }
}

} // namespace btg::detail
