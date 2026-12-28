#include "harmony.h"
#include "generator_internal.h" // Rng (createRng), jsRound and r6 (Math.round)

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <vector>

extern const unsigned char btg_music_json[]; // native/core/data/music.json, embedded by CMake
extern const unsigned int btg_music_json_size;

namespace btg::detail {
namespace {

// ---------- the tables (music.json; the file is the source now, it was written by native/tools/export-events.mjs --data at the tag web-final) ----------

struct ChordInfo { std::vector<int> intervals; std::vector<std::string> on; std::string group; }; // CHORDS (chords.js)
struct StyleColors { std::string chordColor, chordColorAlt; };                   // a style's own; empty = it has none
struct Data {
    std::map<std::string, ChordInfo> chords;
    std::map<std::string, int> dominant;                                         // MODES[mode].dominant (music.js)
    struct Template { std::vector<std::vector<int>> degrees; std::map<std::string, double> styles; std::string name; }; // a step of two degrees: a bar split in the middle
    std::map<std::string, std::vector<Template>> progressions;                   // PROGRESSION_TEMPLATES: mode -> the degrees of each template, its weights per style
    Json blocks;                                                                 // the layouts, endings and spices of a progression, their chances (music.json blocks)
    std::map<std::string, std::map<std::string, std::string>> colors;            // TABLE (harmony.js): colour -> base -> quality
    std::map<std::string, std::string> dominantColors;                           // DOMINANT: colour -> quality of the dominant
    std::map<std::string, StyleColors> styles;                                   // STYLE_PRESETS' chordColor and chordColorAlt
    std::map<std::string, std::vector<int>> scales;                              // SCALES (music.js)
    std::vector<double> standardTuning;                                          // STANDARD_TUNING (fretboard.js)
    double frets = 0;                                                            // FRETS
    std::vector<std::string> degrees, roman;                                     // DEGREES, ROMAN
};

const Data& data() {
    static const Data table = [] {
        // a bad embedded file throws: that is a build error, not a user error
        const Json j = Json::parse(btg_music_json, btg_music_json + btg_music_json_size);
        Data d;
        for (const auto& [id, c] : j.at("chords").items()) d.chords[id] = { c.at("intervals").get<std::vector<int>>(), c.at("on").get<std::vector<std::string>>(), c.at("group").get<std::string>() };
        for (const auto& [id, m] : j.at("modes").items()) d.dominant[id] = m.at("dominant").get<int>();
        for (const auto& [mode, templates] : j.at("progressions").items())
            for (const auto& t : templates)
            {
                Data::Template one { {}, t.value("styles", std::map<std::string, double>()), t.at("name").get<std::string>() };
                for (const Json& step : t.at("degrees")) one.degrees.push_back(step.is_array() ? step.get<std::vector<int>>() : std::vector<int> { step.get<int>() });
                d.progressions[mode].push_back(std::move(one));
            }
        d.blocks = j.at("blocks");
        for (const auto& [color, row] : j.at("chordColors").at("table").items()) d.colors[color] = row.get<std::map<std::string, std::string>>();
        d.dominantColors = j.at("chordColors").at("dominant").get<std::map<std::string, std::string>>();
        for (const auto& [id, s] : j.at("styleColors").items())
            d.styles[id] = { s.value("chordColor", std::string()), s.value("chordColorAlt", std::string()) };
        for (const auto& [id, steps] : j.at("scales").items()) d.scales[id] = steps.get<std::vector<int>>();
        const Json& fretboard = j.at("fretboard");
        d.standardTuning = fretboard.at("standardTuning").get<std::vector<double>>();
        d.frets = fretboard.at("frets").get<double>();
        d.degrees = fretboard.at("degrees").get<std::vector<std::string>>();
        d.roman = fretboard.at("roman").get<std::vector<std::string>>();
        return d;
    }();
    return table;
}

// ---------- JavaScript's values ----------

const Json* own(const Json& object, const char* key) { // an own property of what was parsed from JSON; only an object has them
    if (!object.is_object()) return nullptr;
    const auto found = object.find(key);
    return found == object.end() ? nullptr : &*found;
}
const Json* own(const Json* object, const char* key) { return object == nullptr ? nullptr : own(*object, key); }
Json valueOf(const Json* v) { return v == nullptr ? Json() : *v; } // undefined as null

bool isIntegerNumber(double d) { return std::isfinite(d) && std::floor(d) == d; } // Number.isInteger
bool isInteger(const Json& v) { return v.is_number() && isIntegerNumber(v.get<double>()); }
double jsMod(double a, double b) { return std::fmod(a, b); }                        // a % b: the sign of a
double mod12(double n) { return jsMod(jsMod(n, 12) + 12, 12); }
double jsMax(double a, double b) { return std::isnan(a) || std::isnan(b) ? NAN : std::max(a, b); } // Math.max

[[noreturn]] void thrown(const char* what) { throw std::invalid_argument(what); } // where the web app throws a TypeError or an Error

} // namespace

// createRng(seed): the seed as an unsigned 32-bit integer (seed >>> 0); a missing seed or null counts as 0, as in the web app (declared in harmony.h: form_roll.cpp reads it too).
// shortcut: the coercions of JavaScript are not rebuilt for values no caller sends (a text, true or a list as seed: `>>> 0` makes 5, 1, 5 of them); they throw
// std::invalid_argument instead of differing silently. Upgrade: when a track from a file with other types in `seed` is loaded (validateTrack does not check it).
uint32_t seedBase(const Json& seed) {
    if (seed.is_null()) return 0;
    if (!seed.is_number()) thrown("the seed is a number");
    const double d = seed.get<double>();
    if (!std::isfinite(d)) return 0;
    const double m = jsMod(std::trunc(d), 4294967296.0);
    return static_cast<uint32_t>(m < 0 ? m + 4294967296.0 : m);
}

namespace {

const ChordInfo* chordSpec(const std::string& quality) { // Object.hasOwn(CHORDS, quality): the key is the quality as a text
    const auto found = data().chords.find(quality);
    return found == data().chords.end() ? nullptr : &found->second;
}

// music.js noteToPc(chord.root); `chord` null or undefined throws, anything but an object has no root
int rootPc(const Json* chord) {
    if (chord == nullptr || chord->is_null()) thrown("Cannot read properties of undefined");
    return noteToPcOf(valueOf(own(*chord, "root")));
}

// a.quality === b.quality: objects and lists are the same only if they are the same object
bool strictEqual(const Json* a, const Json* b) {
    if (a == nullptr || b == nullptr) return a == b;
    if (a->is_structured() || b->is_structured()) return a == b;
    return *a == *b;
}
// fretboard.js sameChord
bool sameChord(const Json* a, const Json* b) { return rootPc(a) == rootPc(b) && strictEqual(own(a, "quality"), own(b, "quality")); }

} // namespace

// ---------- form.js: chordIndex and sectionAt on JSON ----------

std::optional<SectionHit> sectionAt(const Json& form, double bar) {
    const Json* sections = own(form, "sections");
    if (sections == nullptr || !sections->is_array() || !isIntegerNumber(bar) || bar < 0) return std::nullopt;
    double start = 0;
    for (size_t index = 0; index < sections->size(); ++index) {
        const Json* bars = own((*sections)[index], "bars");
        if (bars == nullptr || !isInteger(*bars) || bars->get<double>() < 1) return std::nullopt;
        if (bar < start + bars->get<double>()) return SectionHit { index, bar - start };
        start += bars->get<double>();
    }
    return std::nullopt;
}

ChordIndex::ChordIndex(const Json& bars, const Json& form, const Json& progressions) : count_(static_cast<double>(bars.size())) {
    if (isValidProgressions(progressions, bars.size()))
        for (const Json& p : progressions) spans_.emplace_back(p.at("start").get<double>(), p.at("length").get<double>());
    if (!isValidFormValue(form)) return;
    double start = 0; // a valid form's parts all have whole bars of at least 1, so sectionAt meets no part that stops it
    for (const Json& section : form.at("sections")) {
        ends_.push_back(start += section.at("bars").get<double>());
        const Json* progression = own(section, "progression");
        parts_.push_back(progression != nullptr && isInteger(*progression) && progression->get<double>() >= 0 && progression->get<double>() < static_cast<double>(spans_.size())
                             ? static_cast<size_t>(progression->get<double>()) : 0);
    }
}

double ChordIndex::inProgression(size_t progression, double bar) const {
    if (spans_.empty()) return jsMod(bar, count_); // one progression over all bars, as before there were several
    return spans_[progression].first + jsMod(bar, spans_[progression].second);
}

double ChordIndex::operator()(double barIndex) const {
    if (ends_.empty()) return inProgression(0, barIndex); // no valid form (a valid one has at least one part)
    const double bar = jsMod(barIndex, ends_.back()); // formLength: the end of the last part
    if (isIntegerNumber(bar) && bar >= 0)              // sectionAt: none for what is no index
        for (size_t i = 0; i < ends_.size(); ++i) if (bar < ends_[i]) return inProgression(parts_[i], bar - (i ? ends_[i - 1] : 0));
    return inProgression(0, barIndex);
}

namespace {

// bars[i], or none where that is undefined
const Json* barAt(const Json& bars, double i) { return isIntegerNumber(i) && i >= 0 && i < static_cast<double>(bars.size()) ? &bars[static_cast<size_t>(i)] : nullptr; }
// bars[chordIndex(track, i)].chord, where bars[...] must exist (the web app's TypeError otherwise); the chord itself may be undefined
const Json* chordOfBar(const Json& bars, const ChordIndex& index, double i) {
    const Json* bar = barAt(bars, index(i));
    if (bar == nullptr || bar->is_null()) thrown("Cannot read properties of undefined (reading 'chord')");
    return own(*bar, "chord");
}

// the track's bars (an array, or the web app's TypeError) and form (missing is null)
const Json& barsOf(const Json& track) {
    const Json* bars = own(track, "bars");
    if (bars == nullptr || !bars->is_array()) thrown("bars is not a list");
    return *bars;
}
Json formOf(const Json& track) { return valueOf(own(track, "form")); }

} // namespace

// ---------- progressions.js ----------

int patternFor(const std::string& mode, uint32_t seed, const std::string& id, const std::vector<int>& others) {
    Rng rng(seed);
    const auto templates = data().progressions.find(mode);
    if (templates == data().progressions.end()) thrown("no progression for the mode");
    const auto weightOf = [&](const Data::Template& t) {
        const auto own = t.styles.find(id), every = t.styles.find("*");
        return !id.empty() && own != t.styles.end() ? own->second : every != t.styles.end() ? every->second : 1.0;
    };
    std::vector<const Data::Template*> pool;
    double total = 0;
    bool even = true;
    for (const Data::Template& t : templates->second)
        if (const double w = weightOf(t); w > 0) { even = even && (pool.empty() || w == weightOf(*pool.front())); pool.push_back(&t); total += w; }
    const bool plain = pool.empty();
    if (plain) // no template for this style in this mode: the plain choice
        for (const Data::Template& t : templates->second) { const auto every = t.styles.find("*"); if (every == t.styles.end() || every->second > 0) pool.push_back(&t); }
    if (pool.empty()) thrown("no progression for the mode");
    const auto placeOf = [&](const Data::Template* t) { return static_cast<int>(t - templates->second.data()); };
    if (!others.empty()) { // another progression: the others' patterns drop out (unless none is left), one on the first chord of the first one's weighs sameStart
        const auto taken = [&](const Data::Template* t) { return std::find(others.begin(), others.end(), placeOf(t)) != others.end(); };
        const bool left = !std::all_of(pool.begin(), pool.end(), taken);
        const int start = others[0] >= 0 && static_cast<size_t>(others[0]) < templates->second.size() ? templates->second[static_cast<size_t>(others[0])].degrees[0][0] : -1;
        const double sameStart = data().blocks.at("sameStart").get<double>();
        std::vector<double> weights;
        double sum = 0;
        for (const Data::Template* t : pool) sum += weights.emplace_back((plain ? 1.0 : weightOf(*t)) * (left && taken(t) ? 0 : 1) * (t->degrees[0][0] == start ? sameStart : 1));
        size_t k = 0;
        for (double r = rng.next() * sum; k + 1 < pool.size() && (r -= weights[k]) >= 0;) ++k;
        while (k > 0 && weights[k] == 0) --k; // past the last weight by rounding: the last that counts
        return placeOf(pool[k]);
    }
    for (const Data::Template* t : pool) even = even && weightOf(*t) == weightOf(*pool.front());
    // equal weights draw as before the styles had their own (rng.pick), so a style without own weights keeps its progressions
    const Data::Template* chosen = pool.front();
    if (even) chosen = rng.pick(pool);
    else for (double r = rng.next() * total; const Data::Template* t : pool) { chosen = t; if ((r -= weightOf(*t)) < 0) break; }
    return static_cast<int>(chosen - templates->second.data());
}

Json progressionFor(const Json& key, const Json& seed, const Json& style) {
    const Json& chords = allowedChords(key);
    const uint32_t base = seedBase(seed); // throws before the mode is looked up, as it did
    const std::string mode = jsStringOf(own(key, "mode"));
    const int index = patternFor(mode, base, style.is_string() ? style.get<std::string>() : "");
    const Data::Template* chosen = &data().progressions.at(mode)[static_cast<size_t>(index)];
    const auto chordOf = [&](int i) { return static_cast<size_t>(i) < chords.size() ? chords[static_cast<size_t>(i)] : Json::object(); }; // {...undefined} is {}
    Json out = Json::array();
    for (const std::vector<int>& step : chosen->degrees) { // a split bar: its two chords as a list
        if (step.size() == 1) { out.push_back(chordOf(step[0])); continue; }
        Json two = Json::array();
        for (const int i : step) two.push_back(chordOf(i));
        out.push_back(std::move(two));
    }
    return out;
}

// ---------- progressions from blocks (docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md) ----------

namespace {

// a chord of the key: on a step of its root its quality may sit (chords[quality].on); an E7 in C major, an E in A dorian are none. Throws for a root that is no note name.
bool inKey(const Json& chord, const Json& key) {
    const ChordInfo* spec = chordSpec(jsStringOf(own(chord, "quality")));
    if (spec == nullptr) return false;
    for (const Json& step : allowedChords(key))
        if (noteToPcOf(step.at("root")) == rootPc(&chord) && std::find(spec->on.begin(), spec->on.end(), step.at("quality").get<std::string>()) != spec->on.end()) return true;
    return false;
}

struct ChordBar {
    Json chord, change; // change: the chord of the second half; null in a bar that is not split
    bool operator==(const ChordBar& other) const { return chord == other.chord && change == other.change; }
};
using Bars = std::vector<ChordBar>;
using Code = std::array<int, 4>;

Bars merged(Bars bars) { // a split bar with two equal chords is one chord
    for (ChordBar& bar : bars) if (bar.change == bar.chord) bar.change = Json();
    return bars;
}

// a chord of a block: { degree } (allowedChords(key)[degree]) or { semis, quality } (`semis` above the pitch class `fromPc`, in the key's spelling)
Json blockChord(const Json& spec, const Json& key, int fromPc) {
    if (const Json* degree = own(spec, "degree")) return allowedChords(key).at(degree->get<size_t>());
    return Json::object({ { "root", spelledNames(key)[static_cast<size_t>(mod12(fromPc + spec.at("semis").get<int>()))] }, { "quality", spec.at("quality") } });
}
// the chord is the { degree } of the key, by root and step base, as the colour may have changed its quality; a chord outside the key is none
bool isDegree(const Json& chord, const Json& spec, const Json& key) {
    const Json& step = allowedChords(key).at(spec.at("degree").get<size_t>());
    return inKey(chord, key) && rootPc(&chord) == noteToPcOf(step.at("root")) && stepBase(chord, key) == step.at("quality").get<std::string>();
}
int keyPc(const Json& key) { return noteToPcOf(key.at("root")); }

// the spice kinds: `quality` gives every chord on the step `on` the quality `to`
Bars spiceQuality(Bars bars, const Json& spice, const Json& key) {
    for (ChordBar& bar : bars)
        for (Json* chord : { &bar.chord, &bar.change })
            if (!chord->is_null() && isDegree(*chord, spice.at("on"), key)) (*chord)["quality"] = spice.at("to");
    return bars;
}
// `approach`: the first change from a bar that is not split to another chord of the base `target` that is not the home chord, and every same change after it,
// gets the chord { semis, quality } above the next chord's root in the bar's second half
Bars spiceApproach(Bars bars, const Json& spice, const Json& key) {
    const Json home = Json::object({ { "degree", 0 } });
    std::optional<std::pair<Json, Json>> found;
    for (size_t i = 0; i + 1 < bars.size(); ++i) {
        const Json &from = bars[i].chord, &to = bars[i + 1].chord;
        if (!bars[i].change.is_null()) continue;
        if (!found && to != from && inKey(to, key) && stepBase(to, key) == spice.at("target").get<std::string>() && !isDegree(to, home, key)) found.emplace(from, to);
        if (found && from == found->first && to == found->second) bars[i].change = blockChord(spice, key, rootPc(&to));
    }
    return bars;
}
// `follow`: every bar that is not split, on the chord `on` and followed by the chord `before` (the last bar by the first), gets `add` in its second half
Bars spiceFollow(Bars bars, const Json& spice, const Json& key) {
    for (size_t i = 0; i < bars.size(); ++i)
        if (bars[i].change.is_null() && isDegree(bars[i].chord, spice.at("on"), key) && isDegree(bars[(i + 1) % bars.size()].chord, spice.at("before"), key))
            bars[i].change = blockChord(spice.at("add"), key, keyPc(key));
    return bars;
}
// a new spice kind is added here
const std::map<std::string, Bars (*)(Bars, const Json&, const Json&)> spiceKinds = { { "quality", spiceQuality }, { "approach", spiceApproach }, { "follow", spiceFollow } };

bool forMode(const Json& entry, const std::string& mode) { // an entry with `modes` holds in those only
    const Json* modes = own(entry, "modes");
    return modes == nullptr || std::find(modes->begin(), modes->end(), Json(mode)) != modes->end();
}
double blockWeight(const Json& entry, const std::string& style) { // as a pattern's: the style's, else "*", else 1
    const Json* styles = own(entry, "styles");
    if (const Json* mine = own(styles, style.c_str()); mine != nullptr && !style.empty()) return mine->get<double>();
    if (const Json* every = own(styles, "*")) return every->get<double>();
    return 1;
}

// where a split bar changes: in the middle of an even bar of four beats or more (session.cpp halfOf); 0 where there is no half
int halfOfBeats(const Json& beats) {
    if (!isInteger(beats) || beats.get<double>() < 1) thrown("beats is a whole number of at least 1");
    const double n = beats.get<double>();
    return n >= 4 && jsMod(n, 2) == 0 ? static_cast<int>(n / 2) : 0;
}

// took: whether the layout, the ending, the spice fit (and so changed the progression); why: the reason one that is set does not fit, at the step where it is left out
struct Chain { Bars bars; bool took[3] = {}; const char* why[3] = {}; };

// the chain of a full code: pattern, layout, ending, colour, spice; after each step a split bar with two equal chords is one, and a block that does not fit is left out
Chain chainOf(const Code& code, const Json& key, bool hasHalf, const Json& color) {
    const std::string mode = jsStringOf(own(key, "mode"));
    const Json& chords = allowedChords(key);
    const Data::Template& pattern = data().progressions.at(mode).at(static_cast<size_t>(code[0] - 1));
    const Json& blocks = data().blocks;
    Chain c;
    const auto take = [&](size_t place, bool same, const Bars& after) { // the block of `place` changes the bars to `after`, unless it changes nothing or does not fit
        c.why[place] = same ? "same" : after.size() > MAX_PROGRESSION_BARS ? "tooLong"
                     : !hasHalf && !std::all_of(after.begin(), after.end(), [](const ChordBar& bar) { return bar.change.is_null(); }) ? "needsHalf" : nullptr;
        if (c.why[place] == nullptr) { c.bars = after; c.took[place] = true; }
    };
    bool patternSplit = false;
    for (const std::vector<int>& step : pattern.degrees) { // a meter without a half keeps the first chord of a split step, as the session's derivedBars does
        patternSplit = patternSplit || step.size() > 1;
        c.bars.push_back({ chords.at(static_cast<size_t>(step[0])), step.size() > 1 && hasHalf ? chords.at(static_cast<size_t>(step[1])) : Json() });
    }
    c.bars = merged(c.bars);
    if (code[1] > 0) {
        const Json& layout = blocks.at("layouts").at(static_cast<size_t>(code[1] - 1));
        if (patternSplit) c.why[0] = "patternSplit";
        else if (layout.at("steps") != pattern.degrees.size()) c.why[0] = "steps";
        else if (!forMode(layout, mode)) c.why[0] = "mode";
        else {
            Bars after;
            for (const Json& bar : layout.at("bars")) after.push_back({ c.bars.at(bar.at(0).get<size_t>()).chord, bar.size() > 1 ? c.bars.at(bar.at(1).get<size_t>()).chord : Json() });
            after = merged(after);
            take(0, after == c.bars, after);
        }
    }
    if (code[2] > 0) {
        const Json& ending = blocks.at("endings").at(static_cast<size_t>(code[2] - 1));
        const Json* last = own(ending, "byMode") != nullptr ? own(ending.at("byMode"), mode.c_str()) : own(ending, "last");
        if (last == nullptr || !forMode(ending, mode)) c.why[1] = "mode";
        else {
            Bars second = c.bars; // the second pass, its last bar changed
            const ChordBar& before = c.bars.size() > 1 ? c.bars[c.bars.size() - 2] : c.bars.back(); // a progression of one bar: the first pass's
            const Json held = before.change.is_null() ? before.chord : before.change;
            const auto chordFor = [&](const Json& entry, const Json& kept) { return entry.is_null() ? kept : entry == "hold" ? held : blockChord(entry, key, keyPc(key)); };
            const ChordBar end = second.back();
            second.back() = last->size() == 1 ? ChordBar { chordFor(last->at(0), Json()), Json() }
                                              : ChordBar { chordFor(last->at(0), end.chord), chordFor(last->at(1), end.change.is_null() ? end.chord : end.change) };
            second = merged(second);
            Bars after = c.bars;
            after.insert(after.end(), second.begin(), second.end());
            take(1, second == c.bars, after);
        }
    }
    for (ChordBar& bar : c.bars) {
        bar.chord = colorChord(bar.chord, color, key);
        if (!bar.change.is_null()) bar.change = colorChord(bar.change, color, key);
    }
    c.bars = merged(c.bars);
    if (code[3] > 0) {
        const Json& spice = blocks.at("spices").at(static_cast<size_t>(code[3] - 1));
        const auto kind = spiceKinds.find(spice.at("kind").get<std::string>());
        if (kind == spiceKinds.end() || !forMode(spice, mode)) c.why[2] = "mode";
        else {
            const Bars after = merged(kind->second(c.bars, spice, key));
            take(2, after == c.bars, after);
        }
    }
    return c;
}

Code codeOf(const Json& full) { return { full[0].get<int>(), full[1].get<int>(), full[2].get<int>(), full[3].get<int>() }; }
const char* const blockLists[3] = { "layouts", "endings", "spices" }; // the places 1 to 3 of a code
const char* const blockKinds[3] = { "layout", "ending", "spice" };

} // namespace

bool knowsSpiceKind(const std::string& kind) { return spiceKinds.count(kind) > 0; }

Json normalizeCode(const Json& code, const Json& key) {
    const auto patterns = data().progressions.find(jsStringOf(own(key, "mode")));
    if (!code.is_array() || code.empty() || code.size() > 4 || patterns == data().progressions.end()) return Json();
    const Json& blocks = data().blocks;
    const size_t sizes[4] = { patterns->second.size(), blocks.at("layouts").size(), blocks.at("endings").size(), blocks.at("spices").size() };
    Json out = Json::array();
    for (size_t i = 0; i < 4; ++i) {
        const Json place = i < code.size() ? code[i] : Json(0);
        if (!isInteger(place) || place.get<double>() < (i == 0 ? 1 : 0) || place.get<double>() > static_cast<double>(sizes[i])) return Json();
        out.push_back(place.get<int>());
    }
    return out;
}

Json barsFor(const Json& code, const Json& key, const Json& beats, const Json& color) {
    const Json full = normalizeCode(code, key);
    if (full.is_null()) thrown("no progression has this code");
    const int half = halfOfBeats(beats);
    Json out = Json::array();
    for (const ChordBar& bar : chainOf(codeOf(full), key, half > 0, color).bars) {
        Json one = Json::object({ { "chord", bar.chord }, { "beats", beats } });
        if (!bar.change.is_null()) one["change"] = Json::object({ { "at", half }, { "chord", bar.change } });
        out.push_back(std::move(one));
    }
    return out;
}

Json rollCode(const Json& key, const Json& beats, const Json& color, double roll, const Json& style, double richness, const Json& keep, const Json& others) {
    const bool hasHalf = halfOfBeats(beats) > 0;
    const std::string mode = jsStringOf(own(key, "mode")), id = style.is_string() ? style.get<std::string>() : "";
    const Rng base(seedBase(Json(roll)));
    // a held place keeps its number; each place draws from its own fork, so holding one leaves the draws of the others as they were
    const auto held = [&](size_t place) { return keep.is_array() && !keep.at(place).is_null(); };
    Rng patternRng = base.fork("pattern:" + id);
    std::vector<int> taken; // the others' patterns, from 0; -1 for one without a code
    if (others.is_array()) for (const Json& c : others) taken.push_back(c.is_array() && !c.empty() ? c.at(0).get<int>() - 1 : -1);
    Code code { held(0) ? keep.at(0).get<int>() : patternFor(mode, static_cast<uint32_t>(patternRng.next() * 4294967296.0), id, taken) + 1, 0, 0, 0 };
    const Json& blocks = data().blocks;
    const double maxBars = blocks.at("rollMaxBars").get<double>();
    const double patternBars = static_cast<double>(chainOf(code, key, hasHalf, color).bars.size());
    for (size_t place = 1; place <= 3; ++place) if (held(place)) code[place] = keep.at(place).get<int>();
    for (size_t place = 1; place <= 3; ++place) {
        const std::string kind = blockKinds[place - 1];
        if (held(place) || !(base.fork("on:" + kind + ":" + id).next() < richness * blocks.at("chance").at(kind).get<double>())) continue;
        const double before = static_cast<double>(chainOf(code, key, hasHalf, color).bars.size());
        std::vector<std::pair<int, double>> pool;
        double total = 0;
        const Json& entries = blocks.at(blockLists[place - 1]);
        for (size_t n = 1; n <= entries.size(); ++n) {
            const double weight = blockWeight(entries[n - 1], id);
            if (weight <= 0) continue;
            Code with = code;
            with[place] = static_cast<int>(n);
            const Chain chain = chainOf(with, key, hasHalf, color);
            const double bars = static_cast<double>(chain.bars.size());
            // longer than rollMaxBars only where the pattern alone is that long and the entry does not lengthen it
            if (!chain.took[place - 1] || (bars > maxBars && !(patternBars >= maxBars && bars <= before))) continue;
            pool.emplace_back(static_cast<int>(n), weight);
            total += weight;
        }
        if (pool.empty()) continue;
        Rng pick = base.fork("pick:" + kind + ":" + id);
        for (double r = pick.next() * total; const auto& [n, weight] : pool) { code[place] = n; if ((r -= weight) < 0) break; }
    }
    return Json::array({ code[0], code[1], code[2], code[3] });
}

Json codeOptions(const Json& code, const Json& key, const Json& beats, const Json& color) {
    const bool hasHalf = halfOfBeats(beats) > 0;
    const Json full = normalizeCode(code, key);
    const auto patterns = data().progressions.find(jsStringOf(own(key, "mode")));
    if (patterns == data().progressions.end()) thrown("no progression for the mode");
    const auto chainWith = [&](const Code& from, size_t place, int n) { Code with = from; with[place] = n; return chainOf(with, key, hasHalf, color); };
    const auto names = [](const Bars& bars) { // as position().progression[].name: a split bar "G E7"
        Json out = Json::array();
        for (const ChordBar& bar : bars) out.push_back(bar.change.is_null() ? chordName(bar.chord) : Json(chordName(bar.chord).get<std::string>() + " " + chordName(bar.change).get<std::string>()));
        return out;
    };
    const Code base = full.is_null() ? Code {} : codeOf(full); // without a code a pattern gives the pattern alone
    Json out = Json::object({ { "pattern", Json::array() } });
    for (size_t i = 0; i < patterns->second.size(); ++i)
        out["pattern"].push_back(Json::object({ { "n", i + 1 }, { "name", patterns->second[i].name }, { "names", names(chainWith(base, 0, static_cast<int>(i + 1)).bars) } }));
    for (size_t place = 1; place <= 3; ++place) {
        Json list = Json::array();
        const Json& entries = data().blocks.at(blockLists[place - 1]);
        for (size_t n = 0; n <= entries.size(); ++n) {
            Json o = Json::object({ { "n", n }, { "id", n == 0 ? Json("plain") : entries[n - 1].at("id") }, { "applies", false }, { "why", Json() }, { "names", Json() } });
            if (!full.is_null()) {
                const Chain chain = chainWith(base, place, static_cast<int>(n));
                o["applies"] = n == 0 || chain.took[place - 1];
                if (chain.why[place - 1] != nullptr) o["why"] = chain.why[place - 1];
                if (o["applies"] == true) o["names"] = names(chain.bars);
            }
            list.push_back(std::move(o));
        }
        out[blockKinds[place - 1]] = std::move(list);
    }
    return out;
}

std::string codeText(const Json& code) {
    std::string out;
    for (const Json& place : code) out += (out.empty() ? "" : ".") + std::to_string(place.get<int>());
    return out;
}

Json parseCode(const std::string& text) {
    const char* const space = " \t\n\r\f\v";
    const size_t from = text.find_first_not_of(space);
    if (from == std::string::npos) return Json();
    const std::string codes = text.substr(from, text.find_last_not_of(space) - from + 1) + "-";
    Json out = Json::array(), code = Json::array();
    std::string group;
    for (const char c : codes) {
        if (c == '.' || c == '-') {
            if (group.empty() || group.size() > 4 || code.size() == 4) return Json();
            code.push_back(std::stoi(group));
            group.clear();
            if (c == '.') continue;
            if (out.size() == MAX_PROGRESSIONS) return Json();
            out.push_back(std::move(code));
            code = Json::array();
        } else if (c >= '0' && c <= '9') group += c;
        else return Json();
    }
    return out;
}

// ---------- harmony.js ----------

std::optional<std::string> stepBase(const Json& chord, const Json& key) {
    if (chord.is_null()) thrown("Cannot read properties of null (reading 'quality')");
    const ChordInfo* spec = chordSpec(jsStringOf(own(chord, "quality")));
    if (spec == nullptr) return std::nullopt;
    const int pc = rootPc(&chord);
    // diatonicChords(key).find: allowedChords adds the major dominant in minor at the end, with the root of the fifth step, which `find` meets first
    for (const Json& step : allowedChords(key))
        if (noteToPcOf(step.at("root")) == pc) return spec->on.size() == 1 ? spec->on[0] : step.at("quality").get<std::string>();
    return std::nullopt;
}

Json colorChord(const Json& chord, const Json& color, const Json& key) {
    const std::string colorName = jsStringOf(&color);
    const auto table = data().colors.find(colorName);
    if (table == data().colors.end()) return spreadValue(chord);
    try {
        const std::optional<std::string> base = stepBase(chord, key);
        if (!base || !inKey(chord, key)) return spreadValue(chord); // a chord outside the key (an E7 in C major, an E in A dorian) keeps its quality
        bool dominant = false;
        if (*base == "maj" && data().dominantColors.count(colorName)) {
            const std::string mode = jsStringOf(own(key, "mode"));
            dominant = rootPc(&chord) == noteToPcOf(allowedChords(key).at(static_cast<size_t>(data().dominant.at(mode))).at("root"));
            // The VII of natural minor leads to the III as a dominant: its major seventh is not in the scale (G7 in A minor). Not in the colour sevenths: what a
            // shared number builds with it stays.
            dominant = dominant || (mode == "minor" && colorName.rfind("jazz", 0) == 0 && (rootPc(&chord) - noteToPcOf(own(key, "root")->get<std::string>()) + 12) % 12 == 10);
        }
        return Json::object({ { "root", valueOf(own(chord, "root")) }, { "quality", dominant ? data().dominantColors.at(colorName) : table->second.at(*base) } });
    } catch (const std::exception&) { // the web's guards: whatever the lookups throw leaves the chord as it is
        return spreadValue(chord);
    }
}

// shortcut: the keys of a bar (and of a chord) keep the order of the input, where the web's spread puts integer-like keys first; bars carry named fields only,
// upgrade: when an object with integer-like keys is passed and a caller reads the order of its keys.
Json colorProgression(const Json& bars, const Json& color, const Json& key) {
    if (!bars.is_array()) thrown("bars.map is not a function");
    Json out = Json::array();
    for (const Json& bar : bars) {
        if (bar.is_null()) thrown("Cannot read properties of null (reading 'chord')");
        Json colored = spreadValue(bar);
        colored["chord"] = colorChord(valueOf(own(bar, "chord")), color, key);
        if (const Json* change = own(bar, "change"); change != nullptr && change->is_object() && own(*change, "chord") != nullptr) // a half-bar chord takes the colour too
            colored["change"]["chord"] = colorChord(valueOf(own(*change, "chord")), color, key);
        out.push_back(std::move(colored));
    }
    return out;
}

Json transposeBars(const Json& bars, const Json& fromKey, const Json& toKey) {
    const int shift = keyPc(toKey) - keyPc(fromKey);
    const char* const* names = spelledNames(toKey);
    const auto move = [&](Json& chord) { chord["root"] = names[static_cast<size_t>(mod12(noteToPcOf(chord.at("root")) + shift))]; };
    Json out = bars;
    for (Json& bar : out) {
        move(bar.at("chord"));
        if (bar.contains("change")) move(bar.at("change").at("chord"));
    }
    return out;
}

// ---------- tags.js ----------

// shortcut: takes the style's id and looks the colours up in the built-in table (music.json), not a preset object; a chordColor of "" counts as none (the web's `??` keeps it),
// upgrade: when a style can come from outside STYLE_PRESETS (then pass its colours in).
std::string styleChordColor(const Json& style, const Json& seed, bool variety) {
    const StyleColors* preset = nullptr;
    if (style.is_string()) {
        const auto found = data().styles.find(style.get<std::string>());
        if (found != data().styles.end()) preset = &found->second;
    }
    const std::string color = preset != nullptr && !preset->chordColor.empty() ? preset->chordColor : "triads";
    if (variety && preset != nullptr && !preset->chordColorAlt.empty() && Rng(seedBase(seed)).fork("chordColor").next() < 0.25) return preset->chordColorAlt;
    return color;
}

// ---------- timeline.js ----------

Json chordTimeline(const Json& input) {
    const Json track = normalizedTrack(input);
    // shortcut: the exception carries no list of errors (the web's has `.errors`), upgrade: when a caller shows them (it can call validateTrack itself now)
    if (!trackErrors(track).empty()) thrown("Invalid track"); // checkedTrack
    // barTimeline also holds the meter's grid, the next chord, the steps and the end of each bar; chordTimeline reads none of them
    const Json& bars = track.at("bars");
    const Json form = formOf(track);
    const double bpm = track.at("bpm").get<double>(), length = track.at("length").get<double>();
    const ChordIndex chordIndex(bars, form, valueOf(own(track, "progressions")));
    double startBeat = 0;
    Json out = Json::array();
    for (double index = 0; index < length; ++index) {
        const Json& bar = *barAt(bars, chordIndex(index));
        const double beats = bar.at("beats").get<double>();
        out.push_back(Json::object({ { "time", r6((startBeat * 60) / bpm) }, { "bar", static_cast<size_t>(index) },{ "chord", spreadValue(bar.at("chord")) }, { "durationSec", r6((beats * 60) / bpm) } }));
        startBeat += beats;
    }
    return out;
}

// ---------- fretboard.js ----------

namespace {

// the pitch classes of the chord's tones; no, an invalid or an unknown chord gives none
std::vector<double> chordPcs(const Json& chord) {
    if (!chord.is_object()) return {}; // what is no object has no root: noteToPc throws in the web app, and the catch gives []
    const ChordInfo* spec = chordSpec(jsStringOf(own(chord, "quality")));
    int pc = 0;
    try { pc = rootPc(&chord); } catch (const std::invalid_argument&) { return {}; }
    if (spec == nullptr) return {};
    std::vector<double> out;
    for (const int interval : spec->intervals) out.push_back((12 * (3 + 1) + pc + interval) % 12); // chordMidi(chord, 3).map((m) => m % 12)
    return out;
}
bool includes(const std::vector<double>& list, double pc) { return std::find(list.begin(), list.end(), pc) != list.end(); }

} // namespace

std::string degreeLabel(const Json& key, double pc) {
    const double index = mod12(pc - noteToPcOf(valueOf(own(key, "root"))));
    // shortcut: a pitch class that is no integer throws (the web app answers undefined, which no JSON can hold), upgrade: when a caller has pitch classes that are no integers
    if (!isIntegerNumber(index)) thrown("no degree for a pitch class that is no integer");
    return data().degrees.at(static_cast<size_t>(index));
}

Json fretboardNotes(const Json& options) {
    if (options.is_null()) thrown("Cannot destructure"); // fretboardNotes(undefined)
    const Json key = valueOf(own(options, "key"));
    if (!isValidKeyValue(key)) return Json::array();
    const auto scale = data().scales.find(jsStringOf(own(options, "scale")));
    if (scale == data().scales.end()) return Json::array(); // SCALES[scale].map is not a function: the web app's catch
    std::vector<double> scaleSet;
    for (const int step : scale->second) scaleSet.push_back((noteToPcOf(key.at("root")) + step) % 12);
    const Json current = valueOf(own(options, "current"));
    const std::vector<double> cur = chordPcs(current), nxt = chordPcs(valueOf(own(options, "next")));
    const double curRoot = cur.empty() ? NAN : cur[0]; // the root is the first tone (undefined without a chord: nothing equals it)
    // the seventh: 10 or 11 semitones above the root; with 9 in seventh chords (dim7: the diminished one), where in sixth chords the 9 is the sixth
    const ChordInfo* currentSpec = chordSpec(jsStringOf(own(current, "quality")));
    const bool seventhAt9 = currentSpec != nullptr && currentSpec->group == "seventh";

    // the defaults apply to a missing value only: a tuning that is null has no forEach
    // shortcut: a tuning entry that is no number, and frets that is neither a number nor null, throw (the web's `open + fret` and `fret <= frets` coerce them),
    // upgrade: when a tuning or a fret count from a file with other types is loaded; the web UI (at the tag web-final) never passed either.
    std::vector<double> tuning = data().standardTuning;
    if (const Json* given = own(options, "tuning")) {
        if (!given->is_array()) thrown("tuning.forEach is not a function");
        tuning.clear();
        for (const Json& open : *given) {
            if (!open.is_number()) thrown("the open strings are numbers");
            tuning.push_back(open.get<double>());
        }
    }
    double frets = data().frets;
    if (const Json* given = own(options, "frets")) {
        if (given->is_null()) frets = 0; // fret <= null compares with 0
        else if (given->is_number()) frets = given->get<double>();
        else thrown("frets is a number");
    }

    const char* const* names = spelledNames(key);
    Json notes = Json::array();
    for (size_t string = 0; string < tuning.size(); ++string) {
        for (int fret = 0; fret <= frets; ++fret) {
            const double pc = mod12(tuning[string] + fret);
            const bool inScale = includes(scaleSet, pc), isCur = includes(cur, pc), isNext = includes(nxt, pc);
            if (!inScale && !isCur && !isNext) continue;
            std::string degree = degreeLabel(key, pc); // throws for a pitch class that is no whole number, so `pc` below is one
            const double iv = mod12(pc - curRoot);
            // built in place (as ObjectBuilder::build does), not with Json::object({ ... }), which is several times slower: the session asks for the notes 30 times a second
            Json note = Json::object();
            auto& members = static_cast<std::vector<std::pair<const std::string, Json>>&>(*note.get_ptr<Json::object_t*>());
            members.reserve(11);
            members.emplace_back("string", string);
            members.emplace_back("fret", fret);
            members.emplace_back("pc", static_cast<int>(pc)); // whole: a text of the notes writes it without a fraction
            members.emplace_back("name", names[static_cast<size_t>(pc)]);
            members.emplace_back("degree", std::move(degree));
            members.emplace_back("scale", inScale);
            members.emplace_back("current", isCur);
            members.emplace_back("next", isNext);
            members.emplace_back("root", isCur && iv == 0);
            members.emplace_back("third", isCur && (iv == 3 || iv == 4));
            members.emplace_back("seventh", isCur && (iv == 10 || iv == 11 || (iv == 9 && seventhAt9)));
            notes.push_back(std::move(note));
        }
    }
    return notes;
}

Json progressionRoles(const Json& track, const Json& bar) {
    if (track.is_null()) thrown("Cannot destructure");
    const Json& bars = barsOf(track);
    const Json form = formOf(track);
    // shortcut: a `bar` that is a text or other non-number, and a `length` that is neither a number nor null, throw (the web's `from + step` and Math.max coerce them),
    // upgrade: when a track from a file with other types is shown; the web UI (at the tag web-final) handed null or an integer bar and a numeric length.
    if (!bar.is_null() && !bar.is_number()) thrown("bar is a number or null");
    const double from = bar.is_null() ? 0 : bar.get<double>();
    std::vector<std::string> roles(bars.size(), "later");
    const ChordIndex chordIndex(bars, form, valueOf(own(track, "progressions")));
    const double nowIdx = chordIndex(from);
    if (barAt(bars, nowIdx) != nullptr) roles[static_cast<size_t>(nowIdx)] = "now"; // another property of the array is no entry of the list
    const Json* length = own(track, "length");
    if (length != nullptr && !length->is_null() && !length->is_number()) thrown("length is a number");
    const double total = length == nullptr ? NAN : length->is_null() ? 1 : jsMax(length->get<double>(), 1);
    for (double step = 1; step < total; ++step) {
        const double i = chordIndex(jsMod(from + step, total));
        if (i == nowIdx) continue; // the same entry (a single chord): stays now
        if (barAt(bars, i) == nullptr || barAt(bars, nowIdx) == nullptr) thrown("Cannot read properties of undefined (reading 'chord')");
        if (!sameChord(own(*barAt(bars, i), "chord"), own(*barAt(bars, nowIdx), "chord"))) {
            if (roles[static_cast<size_t>(i)] == "later") roles[static_cast<size_t>(i)] = "next";
            break;
        }
        roles[static_cast<size_t>(i)] = "hold";
    }
    return Json(roles);
}

std::string romanDegree(const Json& key, const Json& chord) {
    const int pc = rootPc(&chord);
    const double index = mod12(pc - noteToPcOf(valueOf(own(key, "root"))));
    std::string numeral = data().roman.at(static_cast<size_t>(index));
    const std::string quality = jsStringOf(own(chord, "quality"));
    const ChordInfo* spec = chordSpec(quality);
    if (spec == nullptr && isObjectPrototypeNameOf(quality)) thrown("Cannot read properties of undefined (reading 'includes')"); // CHORDS['toString'].intervals
    if (spec != nullptr && std::find(spec->intervals.begin(), spec->intervals.end(), 3) != spec->intervals.end())
        for (char& c : numeral) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c | 0x20); // ASCII only: std::tolower follows the C locale
    return numeral;
}

} // namespace btg::detail
