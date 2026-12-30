// The keys' and the pad's plan, see keys.h. The rules and their weights: docs/superpowers/plans/2026-12-24-band-keys.md, task 2; the songs they were counted from:
// docs/superpowers/specs/2026-12-24-band-keys-design.md.
#include "keys.h"

#include "articulation_internal.h"
#include "band_internal.h"

namespace btg::detail {

namespace {

enum class Style { funk, blues, rock, popPunk, country, reggae, psych, dreamy, ballad, lofi, sleepy, metal, jazz, cruising, galloping, machine }; // rock: hard rock too, its keys have the same ways

struct Register { int low, high; }; // MIDI
const Register EPIANO { 48, 69 }, ORGAN { 65, 79 }, FULL_ORGAN { 53, 67 }, SYNTH { 57, 69 }, SKANK_SYNTH { 62, 76 }, PAD { 60, 72 }, PAD_OVER_SYNTH { 64, 76 };
// FULL_ORGAN: the gospel sound pulls the highest drawbars too, up there it has 6 dB more above 2 kHz (measured)
const int LEFT_HAND = 57; // the lowest tone of the bubble's left hand
int ladderOf(const std::string& instrument, const Register& in, bool power) { // the lowest place of the single tones; a power chord has too few of them in one octave
    if (instrument == "epiano") return 52;
    if (instrument == "organ") return power ? FULL_ORGAN.low : in.low;
    return power ? 52 : 57;
}

// where a player puts strikes of its own
const Weights EVEN { { 2, 0.35 }, { 4, 0.45 }, { 6, 0.45 }, { 8, 0.45 }, { 10, 0.4 }, { 12, 0.35 }, { 14, 0.4 } };
const Weights FUNKY { { 2, 0.25 }, { 3, 0.15 }, { 4, 0.3 }, { 6, 0.25 }, { 7, 0.15 }, { 8, 0.3 }, { 9, 0.15 }, { 10, 0.3 }, { 11, 0.15 }, { 12, 0.3 }, { 13, 0.1 }, { 14, 0.3 } };
const Weights LIGHT { { 6, 0.3 }, { 8, 0.6 }, { 10, 1 }, { 12, 0.7 }, { 14, 0.8 } }; // beside a held chord
// the ladder of four chord tones: where a riff starts and how it goes on
const std::vector<std::pair<int, double>> FIRST_RUNG { { 0, 3 }, { 1, 3 }, { 2, 2 } }, RUNG_MOVES { { 0, 3 }, { 1, 4 }, { -1, 4 }, { 2, 1.5 }, { -2, 1.5 } };

std::string instrumentOf(const Track& track) {
    const std::string& id = track.voice("chords").id;
    return playsElectricPiano(track) ? "epiano" : id == "modeld" ? "synth" : id == "organ" || id == "synth" ? id : "";
}

Style styleOf(const Track& track, const BandBar& any) {
    if (!any.hasWay()) return profileOf(track) == "funk" ? Style::funk : Style::blues;
    if (any.funk() || any.blues()) return any.funk() ? Style::funk : Style::blues;
    if (any.synthwave()) return any.way == BandWay::cruising ? Style::cruising : any.way == BandWay::galloping ? Style::galloping : Style::machine;
    if (any.metal()) return Style::metal;
    if (any.jazz()) return Style::jazz;
    if (any.ballad()) return Style::ballad;
    if (any.lofi()) return any.way == BandWay::sleepy ? Style::sleepy : Style::lofi;
    if (any.soft()) return any.way < BandWay::halfTime ? Style::psych : Style::dreamy;
    return any.reggae() ? Style::reggae : any.country() ? Style::country : any.way > BandWay::hardDriving ? Style::popPunk : Style::rock;
}

std::vector<std::pair<KeyWay, double>> waysOf(const std::string& instrument, Style style) {
    using W = KeyWay;
    if (style == Style::reggae) return { { instrument == "organ" ? W::bubble : W::skank, 1 } };
    if (instrument == "epiano") switch (style) {
        case Style::funk: return { { W::figure, 0.75 }, { W::hold, 0.25 } };
        case Style::blues: return { { W::figure, 0.65 }, { W::hold, 0.1 }, { W::through, 0.25 } };
        case Style::popPunk: return { { W::figure, 0.5 }, { W::through, 0.5 } };
        case Style::country: return { { W::figure, 0.65 }, { W::hold, 0.15 }, { W::through, 0.2 } };
        case Style::dreamy: return { { W::hold, 0.5 }, { W::broken, 0.3 }, { W::figure, 0.2 } };
        case Style::ballad: return { { W::figure, 0.45 }, { W::through, 0.25 }, { W::broken, 0.2 }, { W::hold, 0.1 } };
        case Style::cruising: case Style::sleepy: return { { W::hold, 1 } };
        case Style::galloping: case Style::machine: case Style::lofi: case Style::metal: case Style::jazz: return { { W::figure, 1 } };
        default: return { { W::figure, 0.6 }, { W::hold, 0.15 }, { W::through, 0.25 } };
    }
    if (instrument == "organ") switch (style) {
        case Style::funk: case Style::psych: return { { W::lie, 0.4 }, { W::stabs, 0.6 } };
        case Style::popPunk: case Style::ballad: return { { W::lie, 0.8 }, { W::stabs, 0.2 } };
        case Style::country: case Style::dreamy: return { { W::lie, 0.7 }, { W::stabs, 0.3 } };
        case Style::cruising: case Style::lofi: case Style::sleepy: case Style::metal: case Style::jazz: return { { W::lie, 1 } };
        default: return { { W::lie, 0.6 }, { W::stabs, 0.4 } };
    }
    if (style == Style::funk) return { { W::riff, 0.6 }, { W::chords, 0.4 } };
    if (style == Style::blues) return { { W::riff, 0.6 }, { W::lie, 0.4 } };
    if (style == Style::dreamy) return { { W::broken, 0.6 }, { W::lie, 0.4 } };
    if (style == Style::ballad) return { { W::broken, 0.4 }, { W::lie, 0.6 } };
    if (style == Style::metal) return { { W::figure, 0.5 }, { W::lie, 0.5 } };
    if (style == Style::cruising || style == Style::lofi || style == Style::sleepy || style == Style::jazz) return { { W::lie, 1 } }; // where the arpeggio plays is the band's plan's to say
    if (style == Style::galloping) return { { W::figure, 1 } };
    if (style == Style::machine) return { { W::riff, 0.4 }, { W::figure, 0.6 } };
    return { { W::riff, 0.45 }, { W::broken, 0.55 } };
}

// ---------- the strikes ----------

struct Stroke { int step; bool strong; int rung = 0; }; // `rung`: of the ladder

struct Hand { // a bar of a figure: strikes that are always there, and an order of others, of which it plays the first `own`
    std::vector<Stroke> fixed;
    Steps ranks;
    size_t own = 0;
    std::vector<Stroke> played(double density) const { // no bar goes silent
        std::vector<Stroke> out = fixed;
        for (const int s : firstOf(ranks, std::max<size_t>(byDensity(own, density), fixed.empty()))) out.push_back({ s, false });
        std::sort(out.begin(), out.end(), [](const Stroke& x, const Stroke& y) { return x.step < y.step; });
        return out;
    }
};

// `band`: the figure's two bars as the band plays them
std::array<Hand, 2> figureOf(KeyWay way, Style style, int id, const std::array<const BandBar*, 2>& band, double complexity, const Rng& song) {
    Rng rng = song.fork(std::to_string(id));
    const int chorus = id == 1;
    std::array<Hand, 2> f;
    size_t total = 0;
    bool again = false;
    int rung = 0;
    std::array<int, 4> order {};
    Steps gaps;
    if (way == KeyWay::riff) {
        total = style == Style::machine ? more(11, 14, complexity, rng) : more(6 + 2 * chorus, 8 + 2 * chorus, complexity, rng); // the rough synthwave runs on nearly every eighth
        again = rng.next() < 0.5;
        rung = weighted(rng, FIRST_RUNG);
    }
    if (way == KeyWay::broken) {
        Rng once = song.fork("order");
        order = weighted(once, ORDERS);
        const Steps ranks = ranked(evenly({ 2, 4, 6, 8, 10, 12, 14 }), {}, rng);
        const auto rungsWithout = [&](int a, int b) { Steps out; for (int s = 0; s < 16; s += 2) if (s != a && s != b) insert(out, order[static_cast<size_t>(s / 2 % 4)]); return out.size(); };
        gaps = { ranks[0] };
        if (!chorus) gaps.push_back(rungsWithout(ranks[0], ranks[1]) < 3 ? ranks[2] : ranks[1]); // two gaps can take a rung away: two tones are no broken chord
        if (style >= Style::cruising) gaps.clear(); // synthwave's arpeggio has none
    }
    for (size_t h = 0; h < 2; ++h) {
        const BandBar& b = *band[h];
        Hand& hand = f[h];
        Weights free = style == Style::funk ? FUNKY : EVEN; // rather where the bass rests, in country where the guitar has its accents
        for (auto& [step, weight] : free) {
            if (std::none_of(b.bass.begin(), b.bass.end(), [s = step](const BassStep& x) { return x.step == s; })) weight *= 2;
            if (style == Style::country && has(b.strong, step)) weight *= 2;
        }
        const auto shares = [&](const Steps& shared) { for (const int s : shared) hand.fixed.push_back({ s, true }); };
        const auto fillUp = [&](size_t count) { hand.own = count - std::min(count, hand.fixed.size()); };
        const auto sharedHits = [&] { return firstOf(ranked(evenly(b.shared), {}, rng), 3); };
        switch (way) {
        case KeyWay::figure: {
            const Steps shared = sharedHits();
            shares(shared);
            hand.ranks = ranked(free, shared, rng);
            fillUp(more(2, 4, complexity, rng) + static_cast<size_t>(chorus));
            break;
        }
        case KeyWay::hold:
            hand.fixed = { { 0, true } };
            for (const int s : firstOf(ranked(LIGHT, {}, rng), chorus ? 2 : 1)) hand.fixed.push_back({ s, false });
            break;
        case KeyWay::through:
            for (int s = 0; s < 16; s += chorus ? 2 : 4) hand.fixed.push_back({ s, s == 4 || s == 12 });
            break;
        case KeyWay::stabs: case KeyWay::chords: { // never on a beat
            std::erase_if(free, [](const auto& place) { return place.first % 4 == 0; });
            Steps shared;
            for (const int s : b.shared) if (s % 4) shared.push_back(s);
            hand.ranks = ranked(free, shared, rng);
            const size_t count = more(chorus ? 2 : 1, 3, complexity, rng);
            shares(firstOf(shared, count));
            fillUp(count);
            break;
        }
        case KeyWay::riff: {
            Steps steps;
            if (h && again) for (const Stroke& s : f[0].fixed) steps.push_back(s.step);
            else {
                steps = sharedHits();
                const Steps ranks = ranked(free, steps, rng);
                for (const int s : firstOf(ranks, (total + 1 - h) / 2 - steps.size())) steps.push_back(s);
                std::sort(steps.begin(), steps.end());
            }
            for (const int s : steps) {
                hand.fixed.push_back({ s, has(b.shared, s), rung });
                const int move = weighted(rng, RUNG_MOVES);
                rung += rung + move >= 0 && rung + move <= 3 ? move : -move;
            }
            break;
        }
        case KeyWay::broken:
            for (int s = 0, apart = style == Style::cruising ? 1 : 2; s < 16; s += apart) if (!has(gaps, s)) hand.fixed.push_back({ s, s % 4 == 0, order[static_cast<size_t>(s / apart % 4)] });
            break;
        default: break; // lying follows the chords, skank and bubble the band's guitar
        }
    }
    return f;
}

double longest(KeyWay way, bool strong, bool funk) { // steps; a strike ends where the next one starts
    switch (way) {
    case KeyWay::figure: return funk ? 1.5 : strong ? 4 : 2;
    case KeyWay::stabs: case KeyWay::chords: return strong ? 2 : 1.5;
    case KeyWay::riff: return funk ? 2 : 4;
    case KeyWay::broken: return 2;
    case KeyWay::skank: case KeyWay::bubble: return 0.5;
    default: return 16;
    }
}

// The place so many beats after a step of a bar with this shuffle, as playKeys turns places into times.
double after(int step, double beats, double shuffle) {
    Bar grid;
    grid.sub = 4;
    grid.stepSec = 1;
    grid.shuffle = shuffle;
    const auto on = [&](int s) { return s + stepShift(grid, s, 0); };
    const double to = on(step) + 4 * beats;
    while (on(step + 1) <= to) ++step;
    return step + (to - on(step)) / (on(step + 1) - on(step));
}

// ---------- the tones ----------

// a chord's pitch classes, first what tells most of it: the third (or what stands for it), an altered fifth, seventh or sixth, ninth, root, fifth
Steps tellingOf(const Chord& chord, bool rootless) {
    const std::vector<int> t = chordTones(chord, 3); // root, third, fifth, then the others
    Steps out(t.begin(), t.end());
    if (t.size() > 2) {
        const bool altered = t[2] - t[0] != 7;
        out = { t[1] };
        if (altered) out.push_back(t[2]);
        out.insert(out.end(), t.begin() + 3, t.end());
        out.push_back(t[0]);
        if (!altered) out.insert(out.end() - (rootless && t.size() > 3), t[2]);
    }
    for (int& m : out) m %= 12;
    return out;
}
Steps padOf(const Chord& chord, bool lying) { // two of them beside the chords, where those lie only the fifth
    const std::vector<int> t = chordTones(chord, 3);
    const int fifth = t.size() > 2 ? t[2] : t[1];
    if (lying) return { fifth % 12 };
    return t.size() > 2 ? Steps { t[1] % 12, (t.size() > 3 ? t[3] : fifth) % 12 } : Steps { t[0] % 12, fifth % 12 };
}
int rungOf(const Chord& chord, int rung, const std::string& instrument, const Register& in, bool seventh) { // `seventh`: funk's riff plays the minor seventh over a triad too
    Steps classes;
    for (const int m : chordTones(chord, 3)) insert(classes, m % 12);
    if (seventh && (chord.quality == "maj" || chord.quality == "min")) insert(classes, (noteToPc(chord.root) + 10) % 12);
    int m = ladderOf(instrument, in, classes.size() < 3);
    while (!has(classes, m % 12) || rung-- > 0) ++m;
    return m;
}

// the inversion of these tones that moves least from the one before; without one the one nearest to the register's middle
std::vector<int> nearest(const Steps& classes, const Register& in, const std::vector<int>& before) {
    const auto from = [&](int low) { Steps out; for (const int c : classes) insert(out, low + (c - low % 12 + 12) % 12); return out; };
    const auto way = [](const std::vector<int>& a, const std::vector<int>& b) { // of every tone of `a` to the nearest of `b`
        int sum = 0;
        for (const int x : a) { int least = 128; for (const int y : b) least = std::min(least, std::abs(x - y)); sum += least; }
        return sum;
    };
    std::vector<int> best;
    double least = 0;
    for (int low = in.low; low <= in.high; ++low) {
        const std::vector<int> tones = from(low);
        if (!has(classes, low % 12) || tones.back() > in.high) continue;
        double sum = 0;
        for (const int m : tones) sum += m;
        const double moves = before.empty() ? std::abs(sum / static_cast<double>(tones.size()) - (in.low + in.high) / 2.0) : way(tones, before) + way(before, tones);
        if (best.empty() || moves < least) { best = tones; least = moves; }
    }
    return best.empty() ? from(in.low) : best;
}

struct Voicing { Steps telling; std::vector<int> tones; };

// the song's fullness: left of the middle a strike loses tones, last those that tell most, right of it more and more double their highest tone an octave below
std::vector<int> withFullness(const Voicing& chord, double fullness, bool strong, Rng rng) {
    std::vector<int> out = chord.tones;
    const double x = rng.next();
    const int loses = static_cast<int>(std::max(0.0, 1 - 2 * fullness) * (strong ? 0.5 : 1.5) + x);
    for (int k = 0; k < loses && out.size() > 1; ++k) std::erase_if(out, [&](int m) { return m % 12 == chord.telling[chord.telling.size() - 1 - static_cast<size_t>(k)]; });
    if (x < 2 * fullness - 1) insert(out, out.back() - 12);
    return out;
}

void strike(std::vector<KeyNote>& bar, int step, double until, const std::vector<int>& tones, double level) {
    for (size_t k = 0; k < tones.size(); ++k) bar.push_back({ step, until, tones[k], level, static_cast<int>(k), static_cast<int>(tones.size()) });
}

// Jazz over a walking bass, counted in 76 songs of 18 pianists (C:/dev/song-study, results/jazz-piano.txt): beside the hand's three tones one on top that sings, a strike held where there is room
// for it, and accents that rise and fall instead of jumping.
struct Pianist {
    int top = 0;
    double accent = 0;
    // The top tone of a strike: of the chord, over the hand; mostly beside the one before it.
    int sing(const Voicing& chord, Rng& rng) {
        std::vector<std::pair<int, double>> tones;
        for (int m = std::max(63, chord.tones.back() + 3); m <= 77 || tones.empty(); ++m) if (has(chord.telling, m % 12)) {
            const int far = std::abs(m - (top ? top : 70));
            tones.emplace_back(m, (far == 0 ? 1.0 : far <= 2 ? 1.5 : far <= 5 ? 0.8 : far <= 8 ? 0.1 : 0.01) * (std::abs(m - 70) > 5 ? 0.6 : 1));
        }
        return top = weighted(rng, tones);
    }
    double strength(Rng& rng) { // 0.12 of the strength up or down, and 0.42 of it still in the next strike
        accent = 0.42 * accent + 1.8 * (rng.next() + rng.next() + rng.next() - 1.5);
        return 1 + 0.12 * accent;
    }
    static double beats(int step, double room, Rng& rng) { // how long it sounds, with so many steps to the next one
        const bool on = step % 4 == 0 || step == 14; // ahead of the bar it stands for the one
        const double x = rng.next();
        return room >= 6 && x < (step == 0 ? 0.58 : step == 14 ? 0.5 : on ? 0.45 : 0.35) ? std::min(0.2 * room, 2.2) : on ? 0.5 : 0.35;
    }
};

struct Lying { // the tones that sound on, by bar and place in it
    std::vector<std::pair<int, size_t>> open;
    std::vector<int> tones(const KeysPlan& plan) const { std::vector<int> out; for (const auto& [bar, k] : open) insert(out, plan.chords[static_cast<size_t>(bar)][k].midi); return out; }
    void end(KeysPlan& plan, int bar, int step, const std::vector<int>& staying = {}) { // all but those that stay
        std::erase_if(open, [&](const auto& at) {
            KeyNote& note = plan.chords[static_cast<size_t>(at.first)][at.second];
            if (has(staying, note.midi)) return false;
            note.until = (bar - at.first) * 16 + step;
            return true;
        });
    }
};

} // namespace

KeysPlan planKeys(const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const BandPlan& band, const Rng& rng) {
    KeysPlan plan;
    plan.chords.resize(bars.size());
    plan.pad.resize(bars.size());
    plan.shapes.resize(bars.size());
    plan.instrument = instrumentOf(track);
    const Style style = styleOf(track, band.bars.front());
    const bool plays = !plan.instrument.empty(), funk = style == Style::funk, jazz = style == Style::jazz, synth = plan.instrument == "synth", skankSynth = synth && style == Style::reggae;
    const bool alone = !track.layer("drums") && !track.layer("bass"); // the preview of a progression
    const double fullness = track.fullness.value_or(0.5);
    const Register& in = skankSynth ? SKANK_SYNTH : synth ? SYNTH : plan.instrument == "organ" ? (track.voice("chords").variant == "gospel" ? FULL_ORGAN : ORGAN) : EPIANO;
    plan.high = in.high;
    const Rng own = rng.fork(plan.instrument);
    const bool synthwave = band.bars.front().synthwave(), soft = band.bars.front().picksItself();
    std::array<Hand, 2> figures[3], broken[3], struck[3]; // broken: for the parts the band's plan picks; struck: for those set to strike in a way of single tones
    const KeyWay chordal = plan.instrument == "synth" ? KeyWay::lie : KeyWay::hold;
    if (plays) {
        Rng wayDraw = own.fork("way");
        plan.way = weighted(wayDraw, waysOf(plan.instrument, style));
        for (int id = 0; id < 3; ++id) {
            std::array<const BandBar*, 2> two {}; // the first two that play the figure alone
            const auto plain = [](const BandBar& b) { return b.end.empty() && !b.turnaround; };
            for (const BandBar& b : band.bars) if (const BandBar*& known = two[static_cast<size_t>(b.half)]; b.figure == id && (!known || (!plain(*known) && plain(b)))) known = &b;
            for (const BandBar*& b : two) if (!b) b = &band.bars.front();
            figures[id] = figureOf(plan.way, style, id, two, track.complexity.value_or(0.5), own);
            if (soft) broken[id] = figureOf(KeyWay::broken, style, id, two, track.complexity.value_or(0.5), own);
            if (soft) struck[id] = figureOf(chordal, style, id, two, track.complexity.value_or(0.5), own);
        }
    }

    std::map<std::string, int> seen;
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        const int rep = seen[sec.kind]++, id = figureId(sec.kind), last = sec.start + sec.bars - 1;
        const std::string occurrence = sec.kind + ":" + std::to_string(rep);
        const bool picked = soft && std::any_of(band.bars.begin() + sec.start, band.bars.begin() + last + 1, [](const BandBar& b) { return !b.picks.empty(); });
        const bool strikesHere = plays && sec.plays("chords") && (soft ? sec.resolved.attack != "mix" : strikes(sec.resolved.attack, params.arp)); // `mix`: the whole chord, then picked, as every instrument
        const bool strummed = soft && !picked && sec.resolved.attack == "strum" && (plan.way == KeyWay::riff || plan.way == KeyWay::broken);
        const KeyWay way = picked ? KeyWay::broken : strummed ? chordal : plan.way;
        const bool lies = strikesHere && way == KeyWay::lie, single = way == KeyWay::riff || way == KeyWay::broken, off = way == KeyWay::stabs || way == KeyWay::chords;
        // measured: as loud as the chords were before, one tone alone, held ones or the lying synth of a quiet song
        const double loud = single ? 1.17 : way == KeyWay::hold ? 0.9 : soft && lies && plan.instrument == "synth" ? 0.8 : 1;
        std::array<Hand, 2> f = picked ? broken[id] : strummed ? struck[id] : figures[id];
        if (rep > 0) {
            Rng move = own.fork(std::to_string(id) + ":rep:" + occurrence);
            for (Hand& hand : f) moveOwn(hand.ranks, hand.own, {}, 0.4 * track.randomness, move);
        }
        const bool stopAfter = n + 1 < sections.size() && sections[n + 1].resolved.transition == "stop"; // postProcess silences the last beats
        const bool intoChorus = n + 1 < sections.size() && sections[n + 1].kind == "chorus" && sec.kind != "chorus";
        std::vector<int> before, padBefore; // a part starts anew
        Pianist pianist;
        Lying lying;
        for (int i = sec.start; i <= last; ++i) {
            const size_t at = static_cast<size_t>(i);
            const Bar& b = bars[at];
            const BandBar& out = band.bars[at];
            const int bar = i - sec.start, change = b.changeStep;
            std::vector<int> starts { 0 };
            if (change >= 0) starts.push_back(change);

            std::array<Voicing, 2> chords;
            for (size_t k = 0; k < 2; ++k) {
                if (k == starts.size()) { chords[1] = chords[0]; break; }
                chords[k].telling = firstOf(tellingOf(chordAt(b, starts[k]), funk || jazz), skankSynth ? 2 : 3);
                before = chords[k].tones = nearest(chords[k].telling, in, before);
                if (plays) plan.shapes[at][k] = before;
                padBefore = nearest(padOf(chordAt(b, starts[k]), lies), synth ? PAD_OVER_SYNTH : PAD, padBefore);
                if (!sec.plays("pad") || (out.end == "pause" && out.pause == "pad")) continue;
                std::vector<int> pad = padBefore;
                if (params.padWidth > 0.6) pad.insert(soft ? pad.begin() : pad.end(), soft ? pad.front() - 12 : pad.back() + 12); // where the pad carries the sound it reaches down, not up
                strike(plan.pad[at], starts[k], k == 0 && change >= 0 ? change : 16, pad, lies ? 1.55 : soft ? 1.4 : 1.1); // the same for fewer tones of the pad, more where they lie lower
            }
            if (plays && change < 0) plan.shapes[at][1] = plan.shapes[at][0];
            if (!strikesHere) continue;

            std::vector<KeyNote>& notes = plan.chords[at];
            if (out.end == "pause" && out.pause == "chords") { lying.end(plan, i, 0); continue; }
            if (lies) {
                const int silent = out.end == "stop" ? 12 : i == last && stopAfter ? 16 - 4 * (track.pauses >= 0.6 ? 2 : 1) : 16;
                for (size_t k = 0; k < starts.size() && starts[k] < silent; ++k) {
                    const std::vector<int> tones = withFullness(chords[k], fullness, true, own.fork("tones:" + std::to_string(id))), held = lying.tones(plan);
                    const bool whole = held.empty() || (starts[k] == 0 && (bar % 2 == 0 || (i == last && intoChorus))); // after a jump in the song the engine starts no tone that began before; and the organ's pedal and speaker move with a strike only
                    if (!whole && tones == held) continue;
                    const Steps fresh = whole || id == 1 ? tones : without(tones, held);
                    lying.end(plan, i, starts[k], without(tones, fresh));
                    for (size_t j = 0; j < fresh.size(); ++j) lying.open.push_back({ i, notes.size() + j });
                    strike(notes, starts[k], 0, fresh, loud);
                }
                if (silent < 16 || i == last) lying.end(plan, i, silent);
                continue;
            }

            std::vector<Stroke> strokes = f[static_cast<size_t>(out.half)].played(densityOf(track, sec, bar));
            const auto rests = [&](int from) { std::erase_if(strokes, [&](const Stroke& s) { return s.step >= from; }); };
            const bool lofi = out.lofi() && way != KeyWay::broken, metal = out.metal() && way == KeyWay::figure, comps = jazz && way == KeyWay::figure, bands = lofi || metal || comps || (synthwave && synth && way == KeyWay::figure); // the band's own figure
            if (bands) strokes.clear();
            if (bands || way == KeyWay::skank || way == KeyWay::bubble) for (const int s : out.chords) { if ((way != KeyWay::bubble || s % 4 == 2) && !has(out.muted, s)) strokes.push_back({ s, out.stressed(s) }); }
            else {
                if (out.end == "chords" && way != KeyWay::hold && way != KeyWay::through && way != KeyWay::broken) { // the end of a phrase
                    rests(12);
                    Steps end;
                    for (const int s : out.chords) if (s >= 12) end.push_back(s);
                    if (way == KeyWay::stabs && end.size() > 2) end.erase(end.begin(), end.end() - 2);
                    for (const int s : end) strokes.push_back({ s, true, 2 });
                }
                if (out.end == "stop") rests(12);
                if (out.turnaround && way != KeyWay::riff) {
                    strokes.clear();
                    for (const int s : out.chords) if (s || !off) strokes.push_back({ s, true });
                }
                const auto strikeAt = [&](int step) -> Stroke& {
                    const auto place = std::find_if(strokes.begin(), strokes.end(), [&](const Stroke& s) { return s.step >= step; });
                    return place != strokes.end() && place->step == step ? *place : *strokes.insert(place, Stroke { step, true });
                };
                if (alone) strikeAt(0);
                if (change >= 0) strikeAt(change) = { change, true };
            }
            const bool freely = comps && compsFreely(out);
            Rng touch = own.fork("touch:" + occurrence + ":" + std::to_string(bar));
            for (size_t k = 0; k < strokes.size(); ++k) {
                const auto& [step, strong, rung] = strokes[k];
                double most = comps ? after(step, jazzHold(out), band.shuffle) - step : lofi || (metal && out.figure == 1) || (soft && way == KeyWay::broken) ? 16 : bands && out.stopped ? 1.5 : longest(way, strong, funk); // there a tone rings until the next one
                double next = k + 1 < strokes.size() ? strokes[k + 1].step : out.end == "stop" ? 12 : 16;
                Voicing chord = chords[change >= 0 && step >= change];
                if (comps && step < change) next = std::min<double>(next, change);
                if (comps && out.push && step == 14) { // the next bar's chord, as that bar will strike it
                    chord.telling = firstOf(tellingOf(bars[at + 1].chord, true), 3);
                    chord.tones = nearest(chord.telling, in, before);
                    next = 16 + pushEnd(band.bars[at + 1], bars[at + 1].changeStep);
                }
                if (freely) most = after(step, Pianist::beats(step, next - step, touch), band.shuffle) - step;
                const bool whole = alone && way == KeyWay::riff && (step == 0 || step == change); // without the band the riff names each chord first
                if (single && !whole) { chord.tones = { rungOf(chordAt(b, step), rung, plan.instrument, in, funk && way == KeyWay::riff) }; chord.telling = { chord.tones[0] % 12 }; }
                std::vector<int> tones = withFullness(chord, picked ? 0.5 : fullness, strong, own.fork("tones:" + out.key(step)));
                if (freely) insert(tones, pianist.sing(chord, touch));
                strike(notes, step, std::min(step + most, next - (way == KeyWay::through ? 0.4 : 0)), tones, (whole ? 1 : strong ? loud : loud * BAND_SOFT) * (comps ? 0.7 * out.level : 1) * (freely ? pianist.strength(touch) : 1)); // comping lies under the bass
            }
            if (way == KeyWay::broken && plan.instrument == "epiano") for (KeyNote& note : notes) { // the pedal: until the chord ends or the tone comes again
                note.until = change > note.step ? change : 16;
                for (const KeyNote& again : notes) if (again.step > note.step && again.midi == note.midi) note.until = std::min<double>(note.until, again.step);
            }
            if (way == KeyWay::bubble) { // the left hand between them
                for (int s = 1; s < (out.end == "chords" ? 12 : 16); s += 2) {
                    const Steps& telling = chords[change >= 0 && s >= change].telling;
                    int low = LEFT_HAND;
                    while (low % 12 != telling[0] && low % 12 != telling[1]) ++low;
                    if (low >= chords[change >= 0 && s >= change].tones.front()) low -= 12; // the gospel organ's right hand lies there
                    strike(notes, s, s + 0.5, { low }, LEFT_HAND_LEVEL);
                }
                std::stable_sort(notes.begin(), notes.end(), [](const KeyNote& x, const KeyNote& y) { return x.step < y.step; });
            }
        }
    }
    return plan;
}

} // namespace btg::detail
