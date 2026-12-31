// The band's plan, see band.h. The rules and their weights: docs/superpowers/plans/2026-12-23-band-zusammenspiel-stufe-1.md, task 2.
#include "band_internal.h"

#include "articulation_internal.h"

namespace btg::detail {

const Weights GHOSTS { { 7, 1 }, { 9, 1 }, { 15, 1 } };
const std::vector<std::pair<std::array<int, 4>, double>> ORDERS { { { 0, 1, 2, 3 }, 2 }, { { 0, 2, 1, 3 }, 2 }, { { 0, 1, 2, 1 }, 2 }, { { 0, 2, 1, 2 }, 2 }, { { 3, 2, 1, 0 }, 1 }, { { 0, 3, 1, 2 }, 1 }, { { 0, 2, 3, 2 }, 1 }, { { 1, 0, 2, 0 }, 1 } };

bool has(const Steps& list, int step) { return std::find(list.begin(), list.end(), step) != list.end(); }
void insert(Steps& list, int step) { if (!has(list, step)) list.insert(std::upper_bound(list.begin(), list.end(), step), step); }
Weights evenly(const Steps& steps) { Weights out; for (const int s : steps) out.push_back({ s, 1 }); return out; }
void put(Tones& tones, int step, const std::string& degree) {
    const auto at = std::lower_bound(tones.begin(), tones.end(), step, [](const auto& tone, int s) { return tone.first < s; });
    if (at != tones.end() && at->first == step) at->second = degree;
    else tones.insert(at, { step, degree });
}
Steps ranked(const Weights& weights, const Steps& without, Rng& rng) {
    std::vector<std::pair<double, int>> keys;
    for (const auto& [step, weight] : weights) {
        const double key = std::pow(rng.next(), 1 / weight);
        if (!has(without, step)) keys.push_back({ key, step });
    }
    std::sort(keys.begin(), keys.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    Steps out;
    for (const auto& [key, step] : keys) out.push_back(step);
    return out;
}
Steps without(const Steps& list, const Steps& others) { Steps out; for (const int s : list) if (!has(others, s)) out.push_back(s); return out; }
Steps firstOf(const Steps& ranks, size_t n) { return { ranks.begin(), ranks.begin() + static_cast<std::ptrdiff_t>(std::min(n, ranks.size())) }; }

void moveOwn(Steps& ranks, size_t used, const Steps& blocked, double share, Rng& rng) {
    for (size_t k = 0; k < std::min(used, ranks.size()); ++k) {
        const bool moves = rng.next() < share;
        const double which = rng.next();
        if (!moves) continue;
        std::vector<size_t> free;
        for (size_t j = used; j < ranks.size(); ++j) if (!has(blocked, ranks[j])) free.push_back(j);
        if (free.empty()) continue;
        std::swap(ranks[k], ranks[free[static_cast<size_t>(which * static_cast<double>(free.size()))]]);
    }
}
int figureId(const std::string& kind) { return kind == "chorus" ? 1 : kind == "bridge" || kind == "break" ? 2 : 0; }

std::vector<BassStep> patternOf(const Tones& tones, int longest) {
    std::vector<BassStep> out;
    for (size_t k = 0; k < tones.size(); ++k) {
        const int next = k + 1 < tones.size() ? tones[k + 1].first : 16;
        out.push_back({ tones[k].first, tones[k].second, static_cast<double>(std::min(longest, next - tones[k].first)) });
    }
    return out;
}

// where a player may put strikes of its own; the funk bass after the strike grid of the real basses (study-generator/real-rhythm.json), never on the backbeat
const Weights FUNK_BASS { { 2, 0.8 }, { 3, 0.8 }, { 5, 0.4 }, { 6, 1.7 }, { 7, 0.6 }, { 8, 1.7 }, { 9, 0.5 }, { 10, 1.1 }, { 11, 0.4 }, { 13, 0.5 }, { 14, 1.7 }, { 15, 0.8 } };
const Weights FUNK_GUITAR { { 2, 1 }, { 3, 1 }, { 4, 0.6 }, { 6, 1.3 }, { 7, 0.8 }, { 8, 1 }, { 10, 1.2 }, { 11, 0.8 }, { 12, 0.6 }, { 14, 1 }, { 15, 0.8 } };
const Weights OFF_EIGHTHS { { 2, 1 }, { 6, 1 }, { 10, 1 }, { 14, 1 } };

// the blues bass's lines over two bars, a tone a beat
const std::array<std::array<const char*, 8>, 4> BLUES_LINES { { { "r", "3", "5", "6", "b7", "6", "5", "3" }, { "r", "r", "5", "5", "6", "6", "5", "5" },
                                                               { "r", "5", "6", "5", "b7", "5", "6", "5" }, { "r", "3", "5", "6", "o", "6", "5", "3" } } };

namespace {

const size_t BASS_OWN = 3, CHORDS_OWN = 3; // the most strikes of its own a player adds in a bar

// A figure: two bars. A list of ranks is an order: a part takes the first ones, so a thinner part plays a selection of the same figure.
struct Figure {
    Steps kick[2], shared[2];
    Steps bass[2], chords[2], ghosts[2], chucks[2]; // ranks
    std::vector<std::string> degrees[2];            // funk bass, per step
    size_t line = 0;                                // blues bass
    bool bassFirst = false;                         // the bass ends a phrase before the chords do
};

Figure figureOf(bool funk, const Params& usual, const Groove& g, Rng rng) {
    Figure f;
    const int tier = levelOf(usual.drive, g.drumThresholds);
    std::vector<Steps> kicks = g.drumTiers[tier].kicks;
    kicks.insert(kicks.end(), g.extraKicks[tier].begin(), g.extraKicks[tier].end());
    for (Steps& kick : f.kick) kick = rng.pick(kicks);
    const bool extra = rng.next() < 0.6 * usual.syncopation;
    const int bar = rng.integer(0, 1), step = rng.pick(g.offbeatKicks);
    if (extra) insert(f.kick[bar], step);
    if (!funk) for (Steps& kick : f.kick) { // the shuffle has no place between its eighths
        Steps even;
        for (const int s : kick) insert(even, s - s % 2);
        kick = even;
    }
    // the shared hits: the one, and one unaccented kick that gives the figure its face
    std::vector<std::pair<int, int>> off;
    for (int half = 0; half < 2; ++half) for (const int s : f.kick[half]) if (s % 4) off.push_back({ half, s });
    if (off.empty()) { insert(f.kick[1], 10); off.push_back({ 1, 10 }); }
    const auto [half, face] = rng.pick(off);
    insert(f.shared[0], 0);
    insert(f.shared[half], face);

    bool coloured = false;
    for (int h = 0; h < 2; ++h) {
        f.bass[h] = ranked(funk ? FUNK_BASS : OFF_EIGHTHS, f.kick[h], rng);
        Steps taken = f.kick[h];
        if (funk) for (const int s : firstOf(f.bass[h], BASS_OWN)) taken.push_back(s); // the guitar strikes where the bass rests, in a dense part too
        f.chords[h] = ranked(funk ? FUNK_GUITAR : OFF_EIGHTHS, taken, rng);
        f.ghosts[h] = ranked(GHOSTS, f.kick[h], rng);
        Weights all;
        for (int s = 0; s < 16; ++s) all.push_back({ s, 1 });
        f.chucks[h] = ranked(all, {}, rng);
        for (int s = 0; s < 16; ++s) {
            const double d = rng.next();
            std::string degree = d < 0.35 ? "r" : d < 0.55 ? "o" : d < 0.7 ? "5" : d < 0.9 ? "b7" : "c";
            const bool colour = degree == "c" && !coloured && !has(f.shared[h], s) && (has(f.kick[h], s) || has(firstOf(f.bass[h], BASS_OWN), s)); // one colour a figure
            coloured = coloured || colour;
            f.degrees[h].push_back(s == 0 || has(f.shared[h], s) || (degree == "c" && !colour) ? "r" : degree);
        }
    }
    f.line = static_cast<size_t>(rng.integer(0, static_cast<int>(BLUES_LINES.size()) - 1));
    f.bassFirst = rng.next() < 0.5;
    return f;
}

// A part that returns: the players move some places of their own (moveOwn). Kick and shared hits stay.
// In the blues bass and guitar may share the few eighths between the beats, as in the figure itself; half the moves find none free there, so the chance is twice as high.
void vary(Figure& f, bool funk, double share, Rng rng) {
    for (int h = 0; h < 2; ++h) {
        moveOwn(f.bass[h], funk ? BASS_OWN : 1, funk ? firstOf(f.chords[h], CHORDS_OWN) : Steps {}, share, rng);
        moveOwn(f.chords[h], funk ? CHORDS_OWN : 2, funk ? firstOf(f.bass[h], BASS_OWN) : Steps {}, share, rng);
        moveOwn(f.ghosts[h], 2, {}, share, rng);
        moveOwn(f.chucks[h], 8, {}, share, rng);
    }
}

} // namespace

const char* wayName(int band, uint32_t seed) {
    const BandWay way = band == 6 ? synthwaveWay(seed) : band == 8 ? lofiWay(seed) : band == 9 ? metalWay(seed) : band == 10 ? jazzWay(seed) : BandWay::none;
    switch (way) {
    case BandWay::cruising: return "cruising";
    case BandWay::galloping: return "galloping";
    case BandWay::machine: return "machine";
    case BandWay::dusty: return "dusty";
    case BandWay::sleepy: return "sleepy";
    case BandWay::jazzy: return "jazzy";
    case BandWay::chug: return "chug";
    case BandWay::groove: return "groove";
    case BandWay::gallop: return "gallop";
    case BandWay::thrash: return "thrash";
    case BandWay::jazzSwing: return "swing";
    case BandWay::bebop: return "bebop";
    case BandWay::jazzBallad: return "ballad";
    case BandWay::bossa: return "bossa";
    default: return "";
    }
}

bool playsBand(const Track& track, const std::vector<Bar>& bars) {
    const std::string profile = profileOf(track);
    return track.band && grooveIdFor(track) == "straight" && (track.band >= 6 || profile == "funk" || profile == "shuffle" || (profile == "rock" && track.band >= 2)
        || ((profile == "reggae" || profile == "country") && track.band >= 3) || !softMood(track).empty())
        && std::all_of(bars.begin(), bars.end(), [](const Bar& b) { return b.steps == 16 && b.sub == 4; });
}

// The parts decide, not the layers' switches: the others play the same whether a layer sounds or not.
void phraseEnds(BandPlan& plan, const Track& track, const std::vector<Section>& sections, size_t n, bool twelve, bool bassFirst, bool strums, const std::string& occurrence, const Rng& rng,
                bool drumsInside) {
    const Section& sec = sections[n];
    const int last = sec.start + sec.bars - 1;
    const std::string after = n + 1 < sections.size() ? sections[n + 1].resolved.transition : "";
    const auto fixed = [&](int i) -> std::string {
        if (i == last && sec.fillAtEnd && sec.plays("drums")) return "drums";
        if (i == last && (n + 1 == sections.size() || after == "stop" || after == "roll")) return "-"; // nobody
        return twelve && (i - sec.start) % 12 == 11 && sec.plays("bass") ? "bass" : "";
    };
    std::string before;
    bool bassNext = bassFirst;
    for (int start = sec.start; start <= last; start += 4) {
        const int i = std::min(start + 3, last), phrase = (start - sec.start) / 4;
        BandBar& out = plan.bars[static_cast<size_t>(i)];
        out.end = fixed(i);
        if (out.end == "drums") out.fillBeats = 2;
        if (out.end.empty() && i == start + 3) {
            Rng pause = rng.fork("pause:" + occurrence + ":" + std::to_string(phrase));
            std::vector<std::string> resting;
            for (const char* layer : { "chords", "pad" }) if (sec.plays(layer)) resting.push_back(layer);
            const std::string next = i < last ? fixed(std::min(i + 4, last)) : "";
            const auto may = [&](const char* player) { return sec.plays(player) && before != player && next != player; };
            if (pause.next() < track.pauses * pauseFactor(sec.kind) && !resting.empty()) {
                out.end = "pause";
                out.pause = pause.pick(resting);
            } else if (drumsInside && sec.bars >= 8 && phrase % 4 == 0 && may("drums")) {
                out.end = "drums";
                out.fillBeats = 1;
            } else {
                const bool bass = may("bass"), chords = may("chords") && strums;
                if (bass && (bassNext || !chords)) out.end = "bass";
                else if (chords) out.end = "chords";
                if (!out.end.empty()) bassNext = out.end == "chords";
            }
        }
        if (out.end == "-") out.end = "";
        before = out.end;
    }
}

void onlyWhoPlays(BandBar& bar, const Track& track) {
    const std::string& player = bar.end == "pause" ? bar.pause : bar.end;
    if (!player.empty() && player != "stop" && !track.layer(player)) { bar.end.clear(); bar.pause.clear(); bar.fillBeats = 0; }
}

BandPlan planBand(const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Groove& g, const Rng& rng) {
    BandPlan plan;
    plan.bars.resize(bars.size());
    const std::string profile = profileOf(track);
    if (track.band == 6) { planSynth(plan, track, bars, sections, params, rng); return plan; }
    if (track.band == 7 || track.band == 11) { planBallad(plan, track, bars, sections, params, rng); return plan; }
    if (track.band == 8) { planLofi(plan, track, bars, sections, params, rng); return plan; }
    if (track.band == 9) { planMetal(plan, track, bars, sections, params, rng); return plan; }
    if (track.band == 10) { planJazz(plan, track, bars, sections, params, rng); return plan; }
    if (!softMood(track).empty()) { planSoft(plan, track, bars, sections, params, rng); return plan; }
    if (profile == "rock") { planRock(plan, track, bars, sections, params, rng); return plan; }
    if (profile == "reggae") { planReggae(plan, track, bars, sections, params, rng); return plan; }
    if (profile == "country") { planCountry(plan, track, bars, sections, params, rng); return plan; }
    if (track.band >= 5) { planFunkBlues(plan, track, bars, sections, params, rng); return plan; }
    const bool funk = profile == "funk";
    // a song's knob `randomness` counts for a part that returns only: the figure itself is made and thinned with the middle
    const auto at = [&](const Resolved& r, int bar) { return track.hasForm ? withSection(params, r, bar, 0.5) : params; };
    Figure figures[3];
    for (int k = 0; k < 3; ++k) {
        static const char* const KINDS[] = { "verse", "chorus", "bridge" };
        Part usual;
        usual.type = KINDS[k];
        usual.bars = 4;
        figures[k] = figureOf(funk, at(resolveSection(usual, track.dynamics), 0), g, rng.fork(std::to_string(k)));
    }
    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, id = figureId(sec.kind), last = sec.start + sec.bars - 1;
        const std::string occurrence = sec.kind + ":" + std::to_string(rep);
        Figure f = figures[id];
        if (rep > 0) vary(f, funk, (funk ? 0.4 : 0.8) * track.randomness, rng.fork(std::to_string(id) + ":rep:" + occurrence));
        const bool strums = strikes(sec.resolved.attack, params.arp);
        const size_t progression = sec.hasResolved ? static_cast<size_t>(track.parts[static_cast<size_t>(sec.index)].progression) : 0;
        const int length = track.spans.empty() ? static_cast<int>(track.bars.size()) : track.spans[progression].second;
        const bool twelve = !funk && length == 12 && sec.bars % 12 == 0;

        for (int i = sec.start; i <= last; ++i) {
            const Bar& b = bars[static_cast<size_t>(i)];
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            const int bar = i - sec.start, h = bar % 2;
            const Params p = at(sec.resolved, bar);
            out.figure = id;
            out.half = h;
            out.kick = f.kick[h];
            out.shared = f.shared[h];
            for (const int s : firstOf(f.ghosts[h], static_cast<size_t>(jsRound(3 * 0.6 * p.syncopation)))) insert(out.ghosts, s);

            std::vector<std::pair<int, std::string>> bass;
            if (funk) {
                Steps steps = f.kick[h];
                insert(steps, 0);
                const int own = static_cast<int>(clamp((p.bassMovement < 0.6 ? 5 : 6) - static_cast<double>(steps.size()), 1, static_cast<double>(BASS_OWN)));
                for (const int s : firstOf(f.bass[h], static_cast<size_t>(own))) insert(steps, s);
                for (const int s : steps) bass.push_back({ s, f.degrees[h][static_cast<size_t>(s)] });
            } else {
                Steps steps { 0, 4, 8, 12 };
                for (const int s : f.kick[h]) insert(steps, s);
                for (const int s : firstOf(f.bass[h], p.bassMovement < 0.6 ? 1 : 2)) insert(steps, s);
                const bool fresh = i == 0 || !(chordAt(bars[static_cast<size_t>(i) - 1], 16) == b.chord); // a new chord starts on its root
                for (const int s : steps) bass.push_back({ s, s < 4 && fresh ? "r" : BLUES_LINES[f.line][static_cast<size_t>(4 * h + s / 4)] });
            }

            out.boogie = !funk && id != 1;
            Steps chords = out.shared;
            const size_t own = p.drive < 0.5 ? 2 : CHORDS_OWN;
            if (out.boogie) { chords = { 0, 4, 8, 12 }; for (const int s : f.kick[h]) insert(chords, s); }
            if (funk || out.boogie) { for (const int s : firstOf(f.chords[h], own)) insert(chords, s); }
            else { insert(chords, 4); insert(chords, 12); }

            out.turnaround = twelve && bar % 12 >= 10;
            if (out.turnaround) {
                out.boogie = false;
                if (bar % 12 == 10) {
                    bass = { { 0, "r" }, { 4, "3" }, { 8, "5" } };
                    chords = { 0, 4, 8 };
                } else {
                    bass = { { 0, "r" }, { 4, "r" }, { 8, "5" }, { 12, "5" } };
                    chords = out.shared;
                    insert(chords, 4);
                    insert(chords, 12);
                }
            }
            out.bass = patternOf(bass, funk ? 4 : 16);
            out.chords = chords;
            if (funk)
                for (const int s : f.chucks[h]) {
                    if (out.chucks.size() >= (16 - chords.size()) / 2) break;
                    if (!has(chords, s)) insert(out.chucks, s);
                }
        }

        phraseEnds(plan, track, sections, n, twelve, f.bassFirst, strums, occurrence, rng);
        for (int i = sec.start; i <= last; ++i) {
            BandBar& out = plan.bars[static_cast<size_t>(i)];
            // the run: the last beat's own strikes give way to it
            if (out.end == "bass") {
                std::erase_if(out.bass, [](const BassStep& s) { return s.step >= 12; });
                std::vector<std::pair<int, std::string>> bass;
                for (const BassStep& s : out.bass) bass.push_back({ s.step, s.degree });
                if (funk) for (const auto& tone : { std::pair<int, std::string> { 13, "5" }, { 14, "b7" }, { 15, "ap" } }) bass.push_back(tone);
                else for (const auto& tone : { std::pair<int, std::string> { 12, "5" }, { 13, "6" }, { 14, "ap" } }) bass.push_back(tone); // a triplet
                out.bass = patternOf(bass, funk ? 4 : 16);
            }
            if (out.end == "chords") {
                std::erase_if(out.chords, [](int s) { return s >= 12; });
                std::erase_if(out.chucks, [](int s) { return s >= 12; });
                for (const int s : funk ? Steps { 13, 14, 15 } : Steps { 12, 13, 14 }) out.chords.push_back(s);
            }
            if (const int change = bars[static_cast<size_t>(i)].changeStep; change >= 0) { insert(out.chords, change); std::erase(out.chucks, change); } // a half-bar chord is struck where it starts
            if (!strums) { out.chords.clear(); out.chucks.clear(); } // picked: the pattern of before
            // a layer that is switched off ends nothing
            const std::string& player = out.end == "pause" ? out.pause : out.end;
            if (!player.empty() && !track.layer(player)) { out.end.clear(); out.pause.clear(); out.fillBeats = 0; }
        }
    }
    return plan;
}

} // namespace btg::detail
