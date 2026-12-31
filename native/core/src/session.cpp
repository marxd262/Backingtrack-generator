// The web app's state and the rules that change it (native/PROTOKOLL.md). The state is the JSON object of src/ui/state.js (the fields of PROTOKOLL.md,
// section 4) plus `touched` of app.js, `selected` of form-strip.js (selectedPart), the web's `errors`, what the profile window holds (`profiles`: selection, open
// folders, message), `resumed` and `legacy`; the tree, what "undo" keeps and the last session are held beside it (Session::Memory). The functions below are state.js's and
// the handlers' with their names, line by line, on that object.
// native/core/tests/test_logic.cpp (function `session`) plays the frozen sequences (golden/logic/session.json), which native/tools/export-logic.mjs wrote from native/tools/session-reference.mjs at the tag web-final.
#include "btg/session.h"

#include "btg/analysis.h"
#include "band.h"
#include "drone.h"
#include "form_internal.h"
#include "generator_internal.h"
#include "guide.h"
#include "harmony.h"
#include "nam_amp.h"
#include "profiles.h"
#include "sound_data.h"
#include "sound_model.h"
#include "synth_values.h"
#include "timbre.h"
#include "track_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <vector>

extern const unsigned char btg_grooves_json[]; // native/core/data/grooves.json, embedded by CMake
extern const unsigned int btg_grooves_json_size;
extern const unsigned char btg_sound_json[]; // native/core/data/sound.json, embedded by CMake
extern const unsigned int btg_sound_json_size;

namespace btg {
namespace {

using detail::convertTempo;
using detail::Json;
using detail::keysOf;
using detail::layerIds;
using detail::meterKey;
using detail::mixNames;
using detail::num;
using detail::numberOf;
using detail::oneOf;
using detail::scaleNames;
using detail::styleIds;
using detail::truthy;
using detail::voiceLayers;
using Change = Session::Change;

// ---------- the tables (music.json, grooves.json, sound.json) ----------

const Json& music() { return detail::musicTable(); }
const Json& grid(const std::string& meterKey) { return music().at("meterGrid").at(meterKey); } // METERS[key]: { beats, sub }
const Json& namProbes() { static const Json p = Json::parse(detail::soundData().namProbes); return p; } // the NAM sound samples (sound.json amps.probes)
const Json& preset(const std::string& id) { // state.js preset(id)
    for (const Json& p : music().at("styles")) if (p.at("id") == id) return p;
    throw std::invalid_argument("no such style");
}
const std::set<std::string>& timbrePaths() { // DEFAULT_TIMBRE as "group.field"
    static const std::set<std::string> paths = [] {
        std::set<std::string> out;
        detail::Timbre t;
        detail::forEachField(t, [&](const char* g, const char* f, double&) { out.insert(std::string(g) + "." + f); });
        return out;
    }();
    return paths;
}
bool isTimbreGroup(const std::string& group) { const auto it = timbrePaths().lower_bound(group + "."); return it != timbrePaths().end() && it->rfind(group + ".", 0) == 0; }
std::vector<std::string> groovesFor(const std::string& key) { // grooves.js: Object.keys(GROOVES).filter((id) => GROOVES[id].meter === key)
    static const Json grooves = Json::parse(btg_grooves_json, btg_grooves_json + btg_grooves_json_size);
    std::vector<std::string> out;
    for (auto it = grooves.begin(); it != grooves.end(); ++it) if (it.value().at("meter") == key) out.push_back(it.key());
    return out;
}
const Json& jobsFor(const std::string& layer) { return music().at("layers").at(layer).at("jobs"); } // layers.js jobsFor (a layer of LAYER_IDS)
// sound.json's fine values in its order (tunables.js TUNABLES, then MIX_TUNABLES): key -> name -> { min, max, step, value }
const Json& tunableTables() { static const Json tables = Json::parse(btg_sound_json, btg_sound_json + btg_sound_json_size).at("tunables"); return tables; }
// A table of the audition's fine values: mix/timing and mix/art shape the event stream (the web's play() hands them to buildEvents), which the core's
// generator does not take, so they are none (the controller's ruling, Task 35a-1)
bool isAuditionTable(const std::string& key) { return key != "mix/timing" && key != "mix/art"; }
const Json* tunableSpec(const Json& key, const Json& name) { // the spec of a fine value, nullptr for a key or a name that is none
    if (!key.is_string() || !name.is_string() || !isAuditionTable(key.get<std::string>())) return nullptr;
    const Json* table = detail::member(tunableTables(), key.get<std::string>());
    return table != nullptr ? detail::member(*table, name.get<std::string>()) : nullptr;
}
// what the audition's slider can send for `spec`: a finite number, on the table's steps from `min` (to the rounding of a decimal step) or outside
// min and max (then held to them, as tunedValue holds it)
bool isTunableValue(const Json& spec, const Json& value) {
    if (!value.is_number() || !std::isfinite(value.get<double>())) return false;
    const double v = value.get<double>(), min = numberOf(spec.at("min")), max = numberOf(spec.at("max")), k = (v - min) / numberOf(spec.at("step"));
    return v < min || v > max || std::fabs(k - std::round(k)) < 1e-9;
}
// what the player gets: the organ's values (organ-panel.js) and the amps' (amp/<layer>, profiles.h ampTuning), the audition's fine values over them
// what of the state the player hears through tuning(): the organ's values and the amps'; a change of it is a change of the sound
// (`settings`: the NAM settings, whose quality is the default of a layer without its own)
bool fullByDefault(const Json& settings) { return settings.is_object() && settings.value("quality", "") == "full"; }
// The Model D synth (docs/superpowers/plans/2026-12-20-synth-model-d.md, Task 4): what a layer that plays it gets, synth/<layer> as numbers
// (synth_values.h); a layer with the voice but no values of its own (a profile that brought only the voices) plays the first preset of its kind.
const std::vector<std::string>& synthLayers() { static const std::vector<std::string> l { "bass", "chords", "pad", "lead" }; return l; }
Json modelDVoice(const std::string& layer) { return Json::object({ { "id", "modeld" }, { "variant", music().at("voices").at(layer).at("modeld").at(0) } }); }
bool playsModelD(const Json& s, const std::string& layer) { return detail::completeVoices(s.at("track").at("voices")).at(layer).at("id") == "modeld"; }
Json synthTuning(const Json& s) {
    Json out = Json::object();
    const Json* synths = detail::member(s, "synths");
    for (const std::string& layer : synthLayers()) {
        if (!playsModelD(s, layer)) continue;
        const Json* l = synths != nullptr ? detail::member(*synths, layer) : nullptr;
        const Json* values = l != nullptr ? detail::member(*l, "values") : nullptr;
        out["synth/" + layer] = detail::synthTuningValues(values != nullptr ? *values : detail::firstSynthPreset(layer).at("values"));
    }
    return out;
}
// a synth layer that has values (setVoice gave it the Model D once); a layer chosen by hand without it carries only its flags
bool hasSynthValues(const Json& s, const Json& layer) {
    const Json* synths = detail::member(s, "synths");
    const Json* l = synths != nullptr && layer.is_string() ? detail::member(*synths, layer.get<std::string>()) : nullptr;
    return l != nullptr && detail::member(*l, "values") != nullptr;
}
// the user's own choice on a synth layer (a preset, a value, a save): kept over new variants until the next style (Task 6)
void handChoice(Json& l) {
    l["hand"] = true;
    l.erase("auto");
    l.erase("before");
    if (l.contains("jobBefore") && l.at("jobBefore") != "line") { l.erase("jobBefore"); l["jobHand"] = true; } // a rolled drone stays with its synth; the bass' part is its way's, whatever its sound
}
// a preset a layer names: { id, source } in the factory's or the user's list (Memory::synthUser), nullptr if it is not there
const Json* synthPresetOf(const Json& user, const Json& id, const Json& source) {
    if (!id.is_string()) return nullptr;
    if (source == "factory") return detail::factorySynthPreset(id.get<std::string>());
    if (source != "user" || !user.is_array()) return nullptr;
    for (const Json& p : user) if (p.value("id", "") == id.get<std::string>()) return &p;
    return nullptr;
}
// a preset's name as the user gave it, trimmed: 1 to 40 characters (counted as UTF-8 code points), else none
std::optional<std::string> synthName(const Json& name) {
    if (!name.is_string()) return std::nullopt;
    std::string n = name.get<std::string>();
    const auto space = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
    while (!n.empty() && space(static_cast<unsigned char>(n.back()))) n.pop_back();
    size_t from = 0;
    while (from < n.size() && space(static_cast<unsigned char>(n[from]))) ++from;
    n = n.substr(from);
    const size_t points = static_cast<size_t>(std::count_if(n.begin(), n.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
    if (points < 1 || points > 40) return std::nullopt;
    return n;
}
// derived(): the user's presets for the page ({ id, kind, name, values }: the window resets a knob to its preset's value); per layer with a synth, whether its values differ from its preset as it is now and
// whether the app still has that preset
Json synthUserView(const Json& user) {
    Json out = Json::array();
    if (user.is_array()) for (const Json& p : user) out.push_back(Json::object({ { "id", p.at("id") }, { "kind", p.at("kind") }, { "name", p.at("name") }, { "values", p.at("values") } }));
    return out;
}
Json synthStateOf(const Json& s, const Json& user) {
    Json out = Json::object();
    const Json* synths = detail::member(s, "synths");
    if (synths == nullptr || !synths->is_object()) return out;
    for (auto it = synths->begin(); it != synths->end(); ++it) {
        const Json& preset = detail::orNull(detail::member(it.value(), "preset"));
        const Json* p = preset.is_object() ? synthPresetOf(user, detail::orNull(detail::member(preset, "id")), detail::orNull(detail::member(preset, "source"))) : nullptr;
        const Json* values = detail::member(it.value(), "values");
        // compared key by key (a profile brings its values in another order than the front's)
        out[it.key()] = Json::object({ { "changed", p != nullptr && values != nullptr && detail::normalizeSynthValues(*values) != detail::normalizeSynthValues(p->at("values")) },
                                       { "missing", p == nullptr } });
    }
    return out;
}
// What the style has for the way of playing the variant rolls (synthwave, LoFi), else null: `ways` of the style (`wish` is `style`) or of one of its synths.
Json ofWay(const Json& wish, const Json& style, const Json& seed) {
    const Json* ways = wish.is_object() ? detail::member(wish, "ways") : nullptr;
    return ways == nullptr ? Json() : ways->value(detail::wayName(style.value("band", 0), static_cast<uint32_t>(numberOf(seed))), Json());
}
bool sampledGuitar(const Json& voices) { // on the chords
    const Json chords = detail::completeVoices(voices).at("chords");
    return chords.at("id") == "sample" && detail::guitarVariant(chords.at("variant").get<std::string>());
}
// Whether the chords' guitar plays twice, one left and one right (amps.chords.double)
bool doubled(const Json& s) {
    const Json* amps = detail::member(s, "amps");
    const Json* chords = amps != nullptr ? detail::member(*amps, "chords") : nullptr;
    return chords != nullptr && detail::orNull(detail::member(*chords, "double")) == true && sampledGuitar(s.at("track").at("voices"));
}
// The levels of the song's style in dB, as mix/style takes them; null without one. `db`: the style's or that of the way of playing its variant rolls; a guitar on the chords adds
// `guitarLevel` (LoFi plays it softly). `drums`: the drums alone, `drumsLevel` (Jazz strikes so softly that they would lie under the bass).
Json levelOf(const Json& s) {
    const Json& p = preset(s.at("style").get<std::string>());
    const Json way = ofWay(p, p, s.at("track").at("seed"));
    const Json level = way.is_object() && way.contains("level") ? way.at("level") : detail::orNull(detail::member(p, "level"));
    if (level.is_null()) return level;
    Json out = Json::object({ { "db", p.contains("guitarLevel") && sampledGuitar(s.at("track").at("voices")) ? Json(numberOf(level) + numberOf(p.at("guitarLevel"))) : level } });
    if (p.contains("drumsLevel")) out["drums"] = p.at("drumsLevel");
    return out;
}
// Fine values the song's style brings (music.json styles[].fine: the ballad's warm, freely ringing guitar and its long hall), key -> name -> value
Json fineOf(const Json& s) { return preset(s.at("style").get<std::string>()).value("fine", Json::object()); }
// ... and what a fine value is without the user's: the style's (`fine`, which outlives the answer), else its table's
const Json& usualValue(const Json& fine, const std::string& key, const std::string& name, const Json& spec) {
    const Json* table = detail::member(fine, key);
    const Json* own = table != nullptr ? detail::member(*table, name) : nullptr;
    return own != nullptr ? *own : spec.at("value");
}
void layOver(Json& tuning, const Json& values) {
    for (auto key = values.begin(); key != values.end(); ++key) for (auto name = key.value().begin(); name != key.value().end(); ++name) tuning[key.key()][name.key()] = name.value();
}
std::string pushedKey(const Json& s, const Json& settings) {
    return detail::organTuning(s.at("organ")).dump() + (detail::member(s, "amps") != nullptr ? detail::ampTuning(s.at("amps"), fullByDefault(settings)).dump() : "")
        + synthTuning(s).dump() + levelOf(s).dump() + fineOf(s).dump();
}
Json tuningOf(const Json& s, const Json& tuned, const Json& settings, bool styled = true) { // not `styled`: without the style's level and fine values
    Json out = detail::organTuning(s.at("organ"));
    if (const Json* amps = detail::member(s, "amps")) {
        const Json ampValues = detail::ampTuning(*amps, fullByDefault(settings));
        for (auto it = ampValues.begin(); it != ampValues.end(); ++it) out[it.key()] = it.value();
    }
    if (const Json level = levelOf(s); styled && !level.is_null()) out["mix/style"] = level;
    const Json synth = synthTuning(s);
    for (auto it = synth.begin(); it != synth.end(); ++it) out[it.key()] = it.value();
    if (styled) layOver(out, fineOf(s));
    layOver(out, tuned);
    return out;
}

// ---------- what the controls can send (session-reference.mjs at the tag web-final: int, oneOf, isDraw, isFrom) ----------

const Json& field(const Json& a, const char* name) { return detail::orNull(detail::member(a, name)); } // null for a field the action does not have (the web's undefined)
bool isNullField(const Json& a, const char* name) { const auto it = a.find(name); return it != a.end() && it->is_null(); } // `=== null`: given as null, not missing
bool isInt(const Json& v, double lo, double hi) { // Number.isInteger(v) && v >= lo && v <= hi
    if (!v.is_number()) return false;
    const double d = v.get<double>();
    return std::isfinite(d) && std::floor(d) == d && d >= lo && d <= hi;
}
bool oneOf(const Json& v, const Json& list) { return v.is_string() && std::find(list.begin(), list.end(), v) != list.end(); }
bool isDraw(const Json& v) { return v.is_number() && v.get<double>() >= 0 && v.get<double>() < 1; } // Math.random()
bool isFrom(const Json& v) { return v == "start" || v == "play"; }
bool isVariant(const Json& v) { return isInt(v, 1, 9999); }
bool isDir(const Json& v) { return v.is_number() && (v.get<double>() == -1 || v.get<double>() == 1); }
const Json& pick(const Json& list, double r) { return list.at(static_cast<size_t>(std::floor(r * static_cast<double>(list.size())))); } // app.js 209 with the draw from the action

// ---------- grooves.js ----------

bool isMeterKey(const std::string& key) { return music().at("meterGrid").contains(key); } // Object.hasOwn(METERS, key)
int subOf(const std::string& key) { return grid(key).at("sub").get<int>(); }

// ---------- core/voices.js ----------

const Json& voiceKinds() { return music().at("voiceKinds"); }
std::string voiceKind(const Json& voices) { // 'sample' when every layer has a sample voice, 'synth' when none, else 'mixed'
    const Json full = detail::completeVoices(voices);
    size_t samples = 0;
    for (const std::string& layer : voiceLayers()) if (voiceKinds().at(layer).at(full.at(layer).at("id").get<std::string>()).at("kind") == "sample") ++samples;
    return samples == voiceLayers().size() ? "sample" : samples == 0 ? "synth" : "mixed";
}
Json setAllVoices(const std::string& kind) { // DEFAULT_VOICES (the first sample variant) or SYNTH per layer
    Json out = Json::object();
    for (const std::string& layer : voiceLayers())
        out[layer] = kind == "sample" ? Json::object({ { "id", "sample" }, { "variant", music().at("voices").at(layer).at("sample").at(0) } }) : Json::object({ { "id", "synth" }, { "variant", "classic" } });
    return out;
}
std::string voiceKeys(const Json& voices) { // voices-panel.js 91: what render compares, `${id}/${variant}` per layer
    const Json full = detail::completeVoices(voices);
    std::string out;
    for (const std::string& layer : voiceLayers()) out += full.at(layer).at("id").get<std::string>() + "/" + full.at(layer).at("variant").get<std::string>() + ",";
    return out;
}

// ---------- ui/tags-ui.js toggleTag ----------

// The choice as { category: [tags] } in the order of TAG_CATEGORIES, empty categories left out. Domain: tags of { category: [list] } (the session's own).
Json toggleTag(const Json& tags, const std::string& category, const std::string& tag) {
    Json out = Json::object();
    for (const Json& c : music().at("tags")) {
        const std::string id = c.at("id");
        const Json* chosen = tags.is_object() && tags.contains(id) && tags.at(id).is_array() ? &tags.at(id) : nullptr; // (tags[c.id] ?? [])
        Json list = Json::array();
        for (const Json& x : c.at("tags")) {
            const bool has = chosen != nullptr && std::find(chosen->begin(), chosen->end(), x) != chosen->end();
            if (has != (id == category && x == tag)) list.push_back(x);
        }
        if (!list.empty()) out[id] = list;
    }
    return out;
}

// ---------- ui/state.js ----------

Json& trackOf(Json& s) { return s.at("track"); }
bool hasForm(const Json& t) { return t.contains("form") && truthy(t.at("form")); }
const Json* formNow(const Json& s) { const Json& t = s.at("track"); return t.contains("form") && detail::isValidFormValue(t.at("form")) ? &t.at("form") : nullptr; } // form-strip.js 39

// where a split bar changes its chord: in the middle of an even meter of four beats or more; others have no half (0)
int halfOf(const Json& beats) { const int n = beats.get<int>(); return n >= 4 && n % 2 == 0 ? n / 2 : 0; }

// The song's progressions (design 2026-12-08-mehrere-folgen, section 2): progressions[i] { code, roll, held } names the i-th (one to three), `code` null where its bars
// came from elsewhere. track.bars holds their bars one after the other, track.progressions where each starts (only with more than one: progressionSpans). A progression
// is untouched while its bars are those its code builds in the key, the meter and the chord colour, else edited by hand. `held`: per place of the code and for the chords
// whether the dice leave it; a place counts only on an entry with a code (one without can hold only its chords); the colour is held while chordColorFromStyle is false
const Json& beatsOf(const Json& t) { return grid(meterKey(t.at("meter"))).at("beats"); }
size_t countOf(const Json& s) { return s.at("progressions").size(); }
const Json& progressionOf(const Json& s, size_t i = 0) { return s.at("progressions").at(i); }
const char* const PLACES[4] = { "pattern", "layout", "ending", "spice" };
Json freeHeld() { return Json::object({ { "pattern", false }, { "layout", false }, { "ending", false }, { "spice", false }, { "chords", false } }); }
bool placeHeld(const Json& entry, size_t place) { return entry.at("held").at(PLACES[place]) == true && !entry.at("code").is_null(); }
bool chordsHeld(const Json& s, size_t i) { return progressionOf(s, i).at("held").at("chords") == true; } // no dice touches such a progression
bool allHeld(const Json& s, size_t i) { // the dice of the progression finds nothing free
    const Json& e = progressionOf(s, i);
    return e.at("held").at("chords") == true || (placeHeld(e, 0) && placeHeld(e, 1) && placeHeld(e, 2) && placeHeld(e, 3));
}
bool heldIn(const Json& entry) { return entry.at("held").at("chords") == true || placeHeld(entry, 0) || placeHeld(entry, 1) || placeHeld(entry, 2) || placeHeld(entry, 3); } // anything of it
bool anyHeld(const Json& s) { // derived().code.held: anything of the block held
    const Json& all = s.at("progressions");
    return s.at("chordColorFromStyle") != true || s.at("held").at("count") == true || std::any_of(all.begin(), all.end(), heldIn);
}
// the dice over all progressions finds something free: the count, or a place of a progression
bool somethingFree(const Json& s) { // the colour does not count: the dice never changes it alone
    if (s.at("held").at("count") != true) return true;
    for (size_t i = 0; i < countOf(s); ++i) if (!allHeld(s, i)) return true;
    return false;
}
// the bars of each progression: its span of track.bars
std::vector<Json> barsList(const Json& s) {
    const Json& bars = s.at("track").at("bars");
    std::vector<Json> out;
    for (const Json& span : detail::progressionSpans(s.at("track"))) {
        const auto from = bars.begin() + span.at("start").get<std::ptrdiff_t>();
        out.emplace_back(from, from + span.at("length").get<std::ptrdiff_t>());
    }
    return out;
}
// the one place that writes the bars: track.bars from the progressions' bars, one after the other, and track.progressions with more than one (with one it has none)
void writeBars(Json& s, const std::vector<Json>& list) {
    Json& t = trackOf(s);
    Json bars = Json::array(), spans = Json::array();
    for (const Json& p : list) {
        spans.push_back(Json::object({ { "start", bars.size() }, { "length", p.size() } }));
        for (const Json& b : p) bars.push_back(b);
    }
    t["bars"] = std::move(bars);
    if (list.size() > 1) t["progressions"] = std::move(spans);
    else t.erase("progressions");
}
// The rule of the parts (design 2026-12-08-mehrere-folgen, section 3): a part plays its own progression while there is one, else A. assignProgressions gives every part
// that is not locked the progression of its type where there is one (music.json form.progressionOf), a locked one keeps its own while there is one (`stored`: every part
// does, a profile that brings the form with the harmony). A is no field: with one progression no part carries one, and a progression that comes back is not given back
size_t playedBy(const Json& s, const Json& part) { // compared as a number first: a stored 1e300 is no size_t
    const Json* p = detail::member(part, "progression");
    return p != nullptr && p->is_number() && p->get<double>() >= 0 && p->get<double>() < static_cast<double>(countOf(s)) ? static_cast<size_t>(p->get<double>()) : 0;
}
size_t ruleFor(const Json& s, const Json& part) { const size_t i = static_cast<size_t>(detail::progressionOfType(part.at("type"))); return i < countOf(s) ? i : 0; }
void assignProgressions(Json& s, bool stored = false) {
    if (formNow(s) == nullptr) return;
    for (Json& part : trackOf(s)["form"]["sections"]) {
        const size_t i = stored || part.value("locked", Json()) == true ? playedBy(s, part) : ruleFor(s, part);
        if (i == 0) part.erase("progression");
        else part["progression"] = num(static_cast<double>(i));
    }
}
// derivedBars: the bars of progression i's code in a chord colour, without changing the state; null where the code is none or no code of the key (a profile brought the bars)
Json derivedBars(const Json& s, const Json& color, size_t i) {
    const Json& t = s.at("track");
    const Json& code = progressionOf(s, i).at("code");
    if (detail::normalizeCode(code, t.at("key")).is_null()) return Json();
    return detail::barsFor(code, t.at("key"), beatsOf(t), color);
}
bool untouched(const Json& s, size_t i) { return barsList(s).at(i) == derivedBars(s, s.at("chordColor"), i); } // ordered_json compares keys in order, as JSON.stringify did
std::vector<bool> untouchedAll(const Json& s) { std::vector<bool> out; for (size_t i = 0; i < countOf(s); ++i) out.push_back(untouched(s, i)); return out; }
// derived().code: the whole code as text, whether anything of the block is held, and per progression its group of the text ("*" where it is edited, so also without
// a code), whether it is edited, what each place of its code can be (bars edited by hand have no code for it), and whether a part plays it (without a form A alone sounds)
Json progressionCode(const Json& s) {
    const Json& t = s.at("track");
    const Json* form = formNow(s);
    const auto sounds = [&](size_t i) { return form == nullptr ? i == 0 : std::any_of(form->at("sections").begin(), form->at("sections").end(), [&](const Json& part) { return playedBy(s, part) == i; }); };
    Json list = Json::array();
    std::string text;
    for (size_t i = 0; i < countOf(s); ++i) {
        const Json& code = progressionOf(s, i).at("code");
        const bool edited = !untouched(s, i);
        const std::string group = edited ? "*" : detail::codeText(code);
        text += (i ? "-" : "") + group;
        list.push_back(Json::object({ { "text", group }, { "edited", edited }, { "options", detail::codeOptions(edited ? Json() : code, t.at("key"), beatsOf(t), s.at("chordColor")) },
                                      { "sounds", sounds(i) } }));
    }
    return Json::object({ { "text", text }, { "held", anyHeld(s) }, { "progressions", std::move(list) } });
}
// what a dice can change that sounds or shows: the codes (so the count), the bars, the spans, the colour and the parts' progressions; not the rolls
Json rolledView(const Json& s) {
    Json codes = Json::array(), parts = Json::array();
    for (const Json& e : s.at("progressions")) codes.push_back(e.at("code"));
    if (const Json* form = formNow(s)) for (const Json& part : form->at("sections")) parts.push_back(part.value("progression", Json()));
    const Json& t = s.at("track");
    return Json::array({ codes, t.at("bars"), t.value("progressions", Json()), s.at("chordColor"), parts });
}
std::string styleColor(const Json& s) { const Json& t = s.at("track"); return detail::styleChordColor(s.at("style"), t.at("seed"), truthy(t.at("variety"))); }

// `built[i]`: progression i is untouched (its bars are those of its code): it is built in the colour, else recoloured
void setChordColorOf(Json& s, const std::string& color, const std::vector<bool>& built) {
    s["chordColor"] = color;
    std::vector<Json> list = barsList(s);
    for (size_t i = 0; i < list.size(); ++i) list[i] = built[i] ? derivedBars(s, Json(color), i) : detail::colorProgression(list[i], Json(color), trackOf(s).at("key"));
    writeBars(s, list);
    s["notice"] = nullptr;
}
void setChordColor(Json& s, const std::string& color) { setChordColorOf(s, color, untouchedAll(s)); }

// progression i's code rolled from `roll` in the state's style and richness, its held places kept (i == countOf(s): a new entry, nothing held), to fit the progressions
// before it (rollCode's others); the colour of the style first where it is free (it follows the variant), as the rolled code depends on it, and every progression
// takes it. The song has one colour: while the chords of any progression are held, a dice leaves it as it is. The caller leaves a progression whose chords are held.
void rollBars(Json& s, double roll, size_t i) {
    const Json& all = s.at("progressions");
    const bool follows = s.at("chordColorFromStyle") == true && std::none_of(all.begin(), all.end(), [](const Json& e) { return e.at("held").at("chords") == true; });
    if (follows && s.at("chordColor") != styleColor(s) && countOf(s) > 0) setChordColorOf(s, styleColor(s), untouchedAll(s));
    s["notice"] = nullptr;
    if (follows) s["chordColor"] = styleColor(s);
    Json entry = i >= countOf(s) ? Json::object({ { "code", nullptr }, { "roll", 0 }, { "held", freeHeld() } }) : progressionOf(s, i);
    Json keep = Json::array();
    for (size_t place = 0; place < 4; ++place) keep.push_back(placeHeld(entry, place) ? entry.at("code").at(place) : Json());
    const Json& t = trackOf(s);
    Json others = Json::array();
    for (size_t k = 0; k < i; ++k) others.push_back(progressionOf(s, k).at("code"));
    // under the style's colour, not the one that stands: the same variant is the same song, whichever colour stood when it was rolled (his choice 2026-12-20)
    entry["code"] = detail::rollCode(t.at("key"), beatsOf(t), styleColor(s), roll, s.at("style"), numberOf(s.at("richness")), keep, others);
    entry["roll"] = num(roll);
    if (i < countOf(s)) s["progressions"][i] = std::move(entry);
    else s["progressions"].push_back(std::move(entry));
    std::vector<Json> list = barsList(s);
    list.resize(countOf(s), Json::array());
    list[i] = derivedBars(s, s.at("chordColor"), i);
    writeBars(s, list);
}
void rollBarsAgain(Json& s, size_t i) { rollBars(s, numberOf(progressionOf(s, i).at("roll")), i); } // with its remembered roll
// The count (design 2026-12-08-mehrere-folgen, section 2, "Die Anzahl, wenn sie frei ist"; "Jede Folge merkt sich ihren Wurf"). What the dice draws for it and for a
// progression that joins comes from A's roll, each purpose from its own fork, so that the same situation gives the same.
double joinRoll(double a, size_t i) { return std::floor(detail::Rng(detail::seedBase(Json(a))).fork("progression:" + std::to_string(i)).next() * 4294967296.0); }
// the count drawn from blocks.count (a style's own table under `styles` where it has one): the chances of 1, 2, 3 at simple, medium and rich, mixed in a straight line
// between the knob's 0, 0.5 and 1
size_t rolledCount(const Json& s, double a) {
    const Json& count = music().at("blocks").at("count");
    const Json* own = detail::member(detail::orNull(detail::member(count, "styles")), s.at("style").get<std::string>());
    const Json& table = own != nullptr ? *own : count;
    const double x = numberOf(s.at("richness")) * 2, w = x <= 1 ? x : x - 1;
    const Json& from = table.at(x <= 1 ? "simple" : "medium"), & to = table.at(x <= 1 ? "medium" : "rich");
    double r = detail::Rng(detail::seedBase(Json(a))).fork("count").next();
    size_t n = 1;
    while (n < detail::MAX_PROGRESSIONS && (r -= (1 - w) * numberOf(from.at(n - 1)) + w * numberOf(to.at(n - 1))) >= 0) ++n;
    return n;
}
void keepFirst(Json& s, size_t n) { // the progressions after the n-th go
    if (n >= countOf(s)) return;
    std::vector<Json> list = barsList(s);
    list.resize(n);
    s["progressions"].erase(s["progressions"].begin() + static_cast<std::ptrdiff_t>(n), s["progressions"].end());
    writeBars(s, list);
}
// The dice over all progressions (section 2, "Was welcher Würfel würfelt"), after the form: the count where it is free (never more than the form plays, never
// removing a progression with something held, Setzungen 4 and 5), then every progression whose chords are not held, then the rule of the parts. `roll`: the dice's
// new roll: A takes it, every other progression one derived from it; none: each rolls with its remembered roll (a style, the richness: there and back gives the
// same) and one that joins with one derived from A's.
void rollAll(Json& s, std::optional<double> roll) {
    const double a = roll ? *roll : numberOf(progressionOf(s).at("roll"));
    s["notice"] = nullptr;
    size_t n = countOf(s);
    if (s.at("held").at("count") != true) {
        size_t kept = 1;
        for (size_t i = 0; i < countOf(s); ++i) if (heldIn(progressionOf(s, i))) kept = i + 1;
        const size_t most = static_cast<size_t>(detail::progressionCap(trackOf(s).value("form", Json())));
        n = std::max(std::min(rolledCount(s, a), most), kept);
        keepFirst(s, n);
    }
    for (size_t i = 0; i < n; ++i) { // in order: each fits those before it; i == countOf(s) joins
        const bool there = i < countOf(s);
        if (there && chordsHeld(s, i)) {
            if (i == 0 && roll) s["progressions"][0]["roll"] = num(a); // A remembers the dice's roll: the count and B come from it (Ruling 23)
            continue;
        }
        rollBars(s, there && !roll ? numberOf(progressionOf(s, i).at("roll")) : i == 0 ? a : joinRoll(a, i), i);
    }
    assignProgressions(s);
}
// setProgressionCount: the count set and held; a progression that joins is rolled as the dice rolls one, the last ones go, also with holds (Setzung 5)
void setCount(Json& s, size_t n) {
    s["held"]["count"] = true;
    if (n == countOf(s)) return; // the count it has: only held, the parts keep what they play
    s["notice"] = nullptr;
    keepFirst(s, n);
    for (size_t i = countOf(s); i < n; ++i) rollBars(s, joinRoll(numberOf(progressionOf(s).at("roll")), i), i);
    assignProgressions(s);
}
// setProgressionCode: a code of the key, filled up, for progression i. Held: the places that change; on edited bars the pattern alone (the blocks are built anew from
// it). The bars are those of the code, so the chords are free.
void chooseCode(Json& s, const Json& code, size_t i) {
    const Json full = detail::normalizeCode(code, trackOf(s).at("key"));
    const bool edited = !untouched(s, i);
    Json& p = s["progressions"][i];
    for (size_t place = 0; place < 4; ++place)
        if (edited ? place == 0 : p.at("code").is_null() || p.at("code").at(place) != full.at(place)) p["held"][PLACES[place]] = true;
    p["held"]["chords"] = false;
    p["code"] = full;
    s["notice"] = nullptr;
    std::vector<Json> list = barsList(s);
    list[i] = derivedBars(s, s.at("chordColor"), i);
    writeBars(s, list);
}
// enterProgressionCode: as many progressions as `codes` (codes of the key), each with its code and every place held, and the count held (design section 2: "tippt
// oder fügt eine Zahl ein"); an entry keeps its roll, a new one takes one derived from A's, as one the dice adds
void enterCodes(Json& s, const Json& codes) {
    const Json& t = trackOf(s);
    Json entries = Json::array();
    std::vector<Json> list;
    for (size_t i = 0; i < codes.size(); ++i) {
        const Json full = detail::normalizeCode(codes[i], t.at("key"));
        entries.push_back(Json::object({ { "code", full }, { "roll", i < countOf(s) ? progressionOf(s, i).at("roll") : num(joinRoll(numberOf(progressionOf(s).at("roll")), i)) },
                                         { "held", Json::object({ { "pattern", true }, { "layout", true }, { "ending", true }, { "spice", true }, { "chords", false } }) } }));
        list.push_back(detail::barsFor(full, t.at("key"), beatsOf(t), s.at("chordColor")));
    }
    s["progressions"] = std::move(entries);
    s["held"]["count"] = true;
    s["notice"] = nullptr;
    writeBars(s, list);
    assignProgressions(s); // the count may have changed
}

Json formChoice(const Json& t) { return hasForm(t) ? (truthy(t.at("form").value("auto", Json())) ? Json("auto") : t.at("form").value("template", Json())) : Json("off"); }
Json feelNow(const Json& s) { // state.track.form?.feel ?? state.formFeel
    const Json& t = s.at("track");
    return hasForm(t) && t.at("form").contains("feel") && !t.at("form").at("feel").is_null() ? t.at("form").at("feel") : s.at("formFeel");
}

void roll(Json& s, const Json& choice, const Json* previous, double salt) {
    Json& t = trackOf(s);
    Json args = Json::object({ { "template", choice }, { "style", s.at("style") }, { "targetBars", s.at("formTarget") }, { "feel", feelNow(s) },
                               { "seed", num(numberOf(t.at("seed")) + salt * 10000) }, { "tags", t.at("tags") } });
    if (previous != nullptr) args["previous"] = *previous;
    const Json form = detail::rollForm(args);
    s["formSalt"] = num(salt);
    t["form"] = form;
    t["length"] = num(detail::formLengthOf(form));
    assignProgressions(s); // the one place that rolls a form: the count and the progressions stay (Setzung 20)
}

void rollNewForm(Json& s, bool reroll) {
    Json& t = trackOf(s);
    if (!hasForm(t)) return;
    const Json previous = t.at("form"), choice = formChoice(t);
    if (!reroll) return roll(s, choice, &previous, 0);
    // a roll that gives the form as it stands is none: after a resume the count of the rolls begins again (a form without another one stops the search)
    for (int tries = 0; tries < 8 && detail::normalizeForm(trackOf(s).at("form")) == detail::normalizeForm(previous); ++tries) roll(s, choice, &previous, numberOf(s.at("formSalt")) + 1);
}

void setFormTemplate(Json& s, const std::string& choice) {
    if (choice == "off") {
        trackOf(s).erase("form");
        trackOf(s)["length"] = s.at("formTarget");
    } else roll(s, Json(choice), nullptr, 0);
}

void setFormTarget(Json& s, double bars) {
    s["formTarget"] = num(bars);
    if (hasForm(trackOf(s))) roll(s, formChoice(trackOf(s)), nullptr, 0);
    else trackOf(s)["length"] = num(bars);
}

void setFormFeel(Json& s, const std::string& name, double value) {
    Json feel = feelNow(s);
    feel[name] = num(value);
    s["formFeel"] = feel;
    if (hasForm(trackOf(s))) trackOf(s)["form"]["feel"] = feel;
}

// the colour of the style where it is free (design 2026-12-08-mehrere-folgen, Setzung 8): every progression in it, also one with held chords, then the dice over all
// progressions with their remembered rolls (Setzung 21)
void restyleProgressions(Json& s) {
    if (s.at("chordColorFromStyle") == true) setChordColorOf(s, styleColor(s), untouchedAll(s));
    rollAll(s, std::nullopt);
}
Json styleLayers(const std::string& style) { // the layers as the style sets them: music.json's defaults and the style's own
    Json layers = Json::object();
    for (auto it = music().at("layers").begin(); it != music().at("layers").end(); ++it) layers[it.key()] = it.value().at("defaultOn");
    const Json& p = preset(style);
    if (p.contains("layers")) for (auto it = p.at("layers").begin(); it != p.at("layers").end(); ++it) layers[it.key()] = it.value();
    return layers;
}
// A newly rolled variant plays by the band's plan and with the keys' own ways where the style has them. Stepping to a number and typing one do not call it: they have to sound as that number did.
void bringBand(Json& s) {
    const Json& style = preset(s.at("style").get<std::string>());
    for (const char* field : { "band", "keys" }) if (style.contains(field)) trackOf(s)[field] = style.at(field);
}
// Another chord instrument plays in its own way at once, also in a song from before the field: with the way of the one before only the sound would change.
void bringKeys(Json& s, const Json& voices) { // the voices before
    Json& t = trackOf(s);
    if (t.contains("band") && detail::completeVoices(t.at("voices")).at("chords") != detail::completeVoices(voices).at("chords")) t["keys"] = 1;
}
// The style's tempo in the song's meter: a quarter tempo, in 6/8 and 12/8 the same speed of eighths holds.
Json styleTempo(const Json& s) {
    const Json& p = preset(s.at("style").get<std::string>());
    const Json way = ofWay(p, p, s.at("track").at("seed"));
    return num(convertTempo(numberOf((way.is_object() ? way : p).at("bpm")), "4/4", meterKey(s.at("track").at("meter"))));
}
// After another variant: a tempo that is the style's (tempoFromStyle: not set by hand, not rolled) is that of its way of playing.
void followWay(Json& s) {
    if (s.value("tempoFromStyle", false) && preset(s.at("style").get<std::string>()).contains("ways")) trackOf(s)["bpm"] = styleTempo(s);
}
// The style's instruments, over them those of the way its variant rolls.
Json styleVoices(const Json& p, const Json& seed) {
    Json voices = p.at("voices");
    const Json way = ofWay(p, p, seed);
    if (way.is_object() && way.contains("voices")) voices.update(way.at("voices"));
    return voices;
}
bool waysBringVoices(const Json& p) { return p.contains("ways") && std::any_of(p.at("ways").begin(), p.at("ways").end(), [](const Json& way) { return way.contains("voices"); }); }
// `progression` false: the caller sees to the colour and the progressions after it (surprise), so that they are rolled once, after the form
void applyStyle(Json& s, const std::string& id, bool progression = true) {
    const Json& p = preset(id);
    s["style"] = id;
    if (p.contains("ways")) s["tempoFromStyle"] = true; else s.erase("tempoFromStyle"); // before the reference below: a new key moves the others
    s.erase("voicesFromStyle");
    if (waysBringVoices(p)) for (const auto& [layer, voice] : p.at("voices").items()) s["voicesFromStyle"].push_back(layer); // the layers whose instrument goes with the way (Step::followVoices)
    Json& t = trackOf(s);
    t["bpm"] = styleTempo(s);
    t["tags"] = p.at("tags");
    // a synth the last style rolled gives its layer back, and hand choices end with the style (Task 6): the new style rolls again (pickSynths)
    if (s.contains("synths") && s.at("synths").is_object())
        for (auto it = s["synths"].begin(); it != s["synths"].end(); ++it) {
            Json& l = it.value();
            if (l.value("auto", false) && l.contains("before")) t["voices"][it.key()] = l.at("before");
            if (l.contains("jobBefore")) t["jobs"][it.key()] = l.at("jobBefore");
            for (const char* flag : { "auto", "before", "hand", "jobBefore", "jobHand" }) l.erase(flag);
        }
    Json voices = t.at("voices"); // { ...state.track.voices, ...p.voices }
    voices.update(styleVoices(p, t.at("seed")));
    t["voices"] = detail::completeVoices(voices);
    t["jobs"]["bass"] = "line";
    t["timbre"] = Json::object();
    if (p.contains("layers")) for (auto it = p.at("layers").begin(); it != p.at("layers").end(); ++it) t["layers"][it.key()] = it.value(); // the style's band
    s["amps"] = detail::styleAmps(id, t.at("voices")); // the style's amps, as it sets its voices
    if (p.contains("fullness")) t["fullness"] = p.at("fullness"); else t.erase("fullness"); // the knob's start value; without one the middle
    for (const char* field : { "band", "keys" }) if (p.contains(field)) t[field] = p.at(field); else t.erase(field); // whether the style plays by the band's plan (band.h), the keys in their own ways (keys.h)
    if (hasForm(t) && truthy(t.at("form").value("auto", Json()))) rollNewForm(s, false);
    if (progression) restyleProgressions(s); // after the form: the count reads it
}

bool setMeter(Json& s, const std::string& key) {
    Json& t = trackOf(s);
    const std::string prev = meterKey(t.at("meter"));
    if (!isMeterKey(key) || key == prev) return false;
    const std::vector<bool> derived = untouchedAll(s); // a code's bars follow the meter (a split comes back with an even one)
    const Json& ref = s.at("tempoRef");
    const bool untouched = ref.is_object() && ref.at("key") == prev && numberOf(ref.at("shown")) == numberOf(t.at("bpm"));
    const double quarter = untouched ? numberOf(ref.at("quarter")) : numberOf(t.at("bpm")) * (subOf(prev) == 3 ? 3.0 / 2.0 : 1);
    const double bpm = std::min(200.0, std::max(40.0, detail::jsRound(quarter * (subOf(key) == 3 ? 2.0 / 3.0 : 1))));
    s["tempoRef"] = Json::object({ { "key", key }, { "quarter", num(quarter) }, { "shown", num(bpm) } });
    const size_t slash = key.find('/');
    t["meter"] = Json::array({ std::stoi(key.substr(0, slash)), std::stoi(key.substr(slash + 1)) }); // key.split('/').map(Number)
    t.erase("groove");
    t["bpm"] = num(bpm);
    for (Json& bar : t["bars"]) {
        bar["beats"] = grid(key).at("beats");
        if (!bar.contains("change")) continue;
        if (const int half = halfOf(bar.at("beats"))) bar["change"]["at"] = half; // the half-bar chord moves to the new meter's half, or goes
        else bar.erase("change");
    }
    std::vector<Json> list = barsList(s); // edited bars as above, untouched ones built anew
    for (size_t i = 0; i < list.size(); ++i) if (derived[i]) list[i] = derivedBars(s, s.at("chordColor"), i);
    writeBars(s, list);
    return true;
}

// key-scale.js; the progression after the key (design 2026-12-08-mehrere-folgen, section 2, rows "Grundton" and "Skala"): a root builds the code's bars in the new
// key, and edited bars (also those without a code) move with it, their holds kept; a scale of the same mode leaves them; another mode rolls the pattern anew
const Json& modeOf(const Json& scale) { return music().at("scaleModes").at(scale.get<std::string>()); }
// another mode (the patterns are the mode's): the free places and the pattern roll from the remembered roll, the holds of the pattern and the chords go (edited bars
// are lost, Setzung 10), the other held places keep their numbers; where a hold went or edited bars were lost (`edited`, in the old key) a notice says so
void rollForMode(Json& s, const std::vector<bool>& built) {
    bool told = false;
    for (size_t i = 0; i < countOf(s); ++i) {
        Json& held = s["progressions"][i]["held"];
        told = told || !built[i] || held.at("pattern") == true || held.at("chords") == true;
        held["pattern"] = false;
        held["chords"] = false;
    }
    for (size_t i = 0; i < countOf(s); ++i) rollBarsAgain(s, i); // each progression with its remembered roll
    if (!told) return;
    s["notice"] = "ui.modeRerolled";
    s["refusals"] = num(numberOf(s.at("refusals")) + 1); // the page says the notice again
}
// `progression` false: the caller rolls the progression anew after it (surprise)
void chooseRoot(Json& s, const std::string& root, bool progression = true) {
    const Json from = trackOf(s).at("key");
    const std::vector<bool> built = progression ? untouchedAll(s) : std::vector<bool>();
    trackOf(s)["key"] = Json::object({ { "root", root }, { "mode", modeOf(s.at("scale")) } });
    if (!progression) return;
    if (from.at("mode") != trackOf(s).at("key").at("mode")) return rollForMode(s, built);
    s["notice"] = nullptr;
    std::vector<Json> list = barsList(s);
    for (size_t i = 0; i < list.size(); ++i) list[i] = built[i] ? derivedBars(s, s.at("chordColor"), i) : detail::transposeBars(list[i], from, trackOf(s).at("key"));
    writeBars(s, list);
}
void chooseScale(Json& s, const std::string& scale) {
    const std::vector<bool> built = untouchedAll(s);
    s["scale"] = scale;
    const Json root = trackOf(s).at("key").at("root"), mode = trackOf(s).at("key").at("mode");
    trackOf(s)["key"] = Json::object({ { "root", root }, { "mode", modeOf(s.at("scale")) } });
    if (mode != trackOf(s).at("key").at("mode")) rollForMode(s, built);
}

// progression-editor.js; the limit holds per progression (state.js 22 had 8, the twelve-bar blues 12; progressions from blocks are up to 32 bars)
constexpr size_t MAX_CHORDS = detail::MAX_PROGRESSION_BARS;
bool addChord(Json& s, const Json& root, const Json& quality, size_t i) {
    std::vector<Json> list = barsList(s);
    if (list.at(i).size() >= MAX_CHORDS) {
        s["notice"] = "ui.progressionFull";
        s["refusals"] = num(numberOf(s.at("refusals")) + 1); // refusals++: the page says the notice again
        return false;
    }
    list[i].push_back(Json::object({ { "chord", Json::object({ { "root", root }, { "quality", quality } }) }, { "beats", beatsOf(trackOf(s)) } }));
    writeBars(s, list);
    s["notice"] = nullptr;
    return true;
}
// the field `progression` of an action: the index of one of the progressions; missing (or null) is 0
bool isProgression(const Json& s, const Json& a) { const Json& p = field(a, "progression"); return p.is_null() || isInt(p, 0, static_cast<double>(countOf(s)) - 1); }
size_t progressionIn(const Json& a) { const Json& p = field(a, "progression"); return p.is_null() ? 0 : static_cast<size_t>(numberOf(p)); }
// wheel.js 9: the same chord on the wheel, by pitch class and quality
bool sameChord(const Json& a, const Json& b) { return detail::noteToPcOf(a.at("root")) == detail::noteToPcOf(b.at("root")) && a.at("quality") == b.at("quality"); }
// the chord an action or a request names (addChord, replaceChord, the preview's `chord`): its root and quality
Json chordIn(const Json& a) { return Json::object({ { "root", a.at("root") }, { "quality", a.at("quality") } }); }
// a chord valid at a place (replaceChord, the preview): a candidate of the guided chord choice in the key, or the chord that stands there (`here`, null where appended)
bool offeredOrHere(const Json& key, const Json& chord, const Json& here) { return detail::guideOffers(key, chord) || (!here.is_null() && sameChord(chord, here)); }
// the chord at a place of a progression's bars (replaceChord, chordGuide): bar `index` whole, or with `half` (0, 1) one half of a split bar; a split bar needs the half,
// another has none. Null for a place that is none
Json chordAt(const Json& bars, const Json& index, const Json& half) {
    if (!isInt(index, 0, static_cast<double>(bars.size()) - 1)) return Json();
    const Json& bar = bars.at(static_cast<size_t>(numberOf(index)));
    if (!bar.contains("change")) return half.is_null() ? bar.at("chord") : Json();
    return !isInt(half, 0, 1) ? Json() : numberOf(half) == 0 ? bar.at("chord") : bar.at("change").at("chord");
}
const Json& lastChordOf(const Json& bar) { return bar.contains("change") ? bar.at("change").at("chord") : bar.at("chord"); } // the second of a split bar
// the place a request names (chordGuide, previewTrack): `progression`, `at` (null: appended; with `addHalf` into the last bar's second half, if it has one and is not
// split), at a split bar `half`. False where there is no such place; `here` is the chord that stands there (null where appended)
bool placeOf(const Json& s, const Json& r, Json& here) {
    if (!r.is_object() || !isProgression(s, r)) return false;
    const Json bars = barsList(s).at(progressionIn(r));
    const Json &at = field(r, "at"), &half = field(r, "half"), &addHalf = field(r, "addHalf");
    if (!addHalf.is_null() && !addHalf.is_boolean()) return false;
    if (at.is_null()) {
        const Json& last = bars.back();
        here = Json();
        return half.is_null() && !(addHalf == true && (last.contains("change") || halfOf(last.at("beats")) == 0));
    }
    here = chordAt(bars, at, half);
    return !here.is_null() && addHalf != true;
}

// ---------- ui/mix-state.js: the mixer's memory (mix.json, the web's backingtrack.mix) ----------

double defaultPan(const std::string& layer) { return detail::soundData().tunables.at("mix/pan").at(layer).value; } // DEFAULT_PAN: the fine values mix/pan
// sanitize: per name a number in 0..1 stays, anything else is 1; sanitizePan: per layer a number in -1..1 stays, anything else is the default
Json sanitizeMix(const Json& raw) {
    Json out = Json::object();
    for (const std::string& name : mixNames()) {
        const Json& v = detail::orNull(detail::member(raw, name));
        out[name] = v.is_number() && v.get<double>() >= 0 && v.get<double>() <= 1 ? v : Json(1);
    }
    return out;
}
Json sanitizePan(const Json& raw) {
    Json out = Json::object();
    for (const std::string& layer : layerIds()) {
        const Json& v = detail::orNull(detail::member(raw, layer));
        out[layer] = v.is_number() && v.get<double>() >= -1 && v.get<double>() <= 1 ? v : num(defaultPan(layer));
    }
    return out;
}
// saveMix(storage, state.mix, state.pan): { ...sanitize(mix), pan: sanitizePan(pan) } (the pan is always given: state.pan)
void saveMix(Storage& storage, const Json& s) {
    Json stored = sanitizeMix(s.at("mix"));
    stored["pan"] = sanitizePan(s.at("pan"));
    if (doubled(s) && stored["pan"]["chords"] == 0) stored["pan"]["chords"] = num(defaultPan("chords")); // the middle is the doubled guitar's own (settlePan)
    storage.write(detail::MIX_NAME, detail::stringify(stored)); // a failing write is ignored: without storage the mixer holds until the page is loaded again
}

// The start state of the web app for a variant: the literal of state.js 58-90 (seed: the variant for rollVariant()), then app.js 484-485 with the progression rolled from
// the variant
Json startState(double variant) {
    const Json& funk = preset("funk");
    const Json layers = styleLayers("funk");
    Json track = Json::object({ { "key", Json::object({ { "root", "A" }, { "mode", "minor" } }) }, { "bpm", funk.at("bpm") }, { "bars", Json::array() }, { "tags", funk.at("tags") },
                                { "voices", detail::completeVoices(funk.at("voices")) }, { "timbre", Json::object() }, { "layers", layers }, { "jobs", detail::completeJobs(Json()) },
                                { "seed", num(variant) }, { "variety", true }, { "length", 96 }, { "meter", Json::array({ 4, 4 }) } });
    if (funk.contains("fullness")) track["fullness"] = funk.at("fullness");
    for (const char* field : { "band", "keys" }) if (funk.contains(field)) track[field] = funk.at(field);
    Json mix = Json::object(), pan = Json::object(); // loadMix and loadPan of an empty storage: DEFAULT_MIX (all 1), DEFAULT_PAN (the fine values mix/pan)
    for (const std::string& name : mixNames()) mix[name] = 1;
    for (const std::string& layer : layerIds()) pan[layer] = num(detail::soundData().tunables.at("mix/pan").at(layer).value);
    Json s = Json::object({ { "track", track }, { "formTarget", 96 }, { "formSalt", 0 }, { "formFeel", music().at("form").at("feelDefaults") }, { "scale", "minorPentatonic" },
                            { "chordColor", "triads" }, { "chordColorFromStyle", true }, { "style", "funk" },
                            { "progressions", Json::array() }, { "held", Json::object({ { "count", false } }) }, // the progression is rolled below
                            { "richness", 0.5 }, // the design's "Die Sitzung"
                            { "mix", mix }, { "pan", pan },
                            { "organ", music().at("organ").at("default") }, { "amps", detail::styleAmps("funk", preset("funk").at("voices")) }, { "tempoRef", nullptr },
                            { "touched", Json::object({ { "key", false }, { "style", false }, { "tempo", false }, { "variant", false } }) },
                            { "selectedPart", 0 }, // form-strip.js 35: `selected`
                            { "errors", Json::array() }, { "resumed", nullptr }, { "legacy", nullptr }, // state.js 88; no resume, no take-over
                            { "notice", nullptr }, { "refusals", 0 }, { "rollNote", false } }); // state.js 89; progression-editor.js 11; form-strip.js 37
    setFormTemplate(s, "auto"); // the form first: the count reads it (the form reads no progression)
    rollAll(s, variant);
    return s;
}

// ---------- reading the storage (PROTOKOLL.md sections 2 and 3a) ----------

// What the constructor and reloadProfiles read of a name: nothing stored, unreadable (the storage threw, or the text is above 20,000,000 bytes: it is not parsed), or a text
constexpr size_t STORED_LIMIT = 20000000;
struct Stored { std::optional<std::string> text; bool unreadable = false; };
Stored readStored(Storage& storage, const char* name) {
    try {
        std::optional<std::string> text = storage.read(name);
        if (text && text->size() > STORED_LIMIT) return { std::nullopt, true };
        return { std::move(text), false };
    } catch (...) { return { std::nullopt, true }; }
}
// Where the web's loadTree calls defaultMakeId: "1", "2", ..., each no `id` of an object anywhere in the stored value (PROTOKOLL.md section 2). shortcut: the one place where
// the core names ids itself, the constructor having no action that could bring them; the ids of repaired stored nodes are predictable, upgrade: if the shell should name them
detail::MakeId freeIds(const Json& raw) {
    const auto used = std::make_shared<std::set<std::string>>();
    const std::function<void(const Json&)> walk = [&](const Json& v) {
        if (v.is_array()) for (const Json& x : v) walk(x);
        if (!v.is_object()) return;
        if (const Json* id = detail::member(v, "id"); id != nullptr && id->is_string()) used->insert(id->get<std::string>());
        for (auto it = v.begin(); it != v.end(); ++it) walk(it.value());
    };
    walk(raw);
    const auto k = std::make_shared<long long>(0);
    return [used, k] { std::string id; do id = std::to_string(++*k); while (used->count(id)); return id; };
}
// profiles.json as read, parsed once: the tree and what state().storage names; a damaged or newer text is kept for profiles.damaged.json or profiles.newer.json, `version`
// is that of a newer tree. Throws where treeOf throws (no input is known).
// shortcut: a text nested deeper than 64 levels counts as no JSON, so as damaged (track.cpp's reader), where the web reads it, upgrade: with the reader's limit
struct LoadedTree { Json tree; Json problem; std::string keep; Json version; };
LoadedTree loadProfiles(const Stored& stored) {
    if (stored.unreadable) return { detail::newTree(), "unreadable", "", Json() };
    if (!stored.text) return { detail::newTree(), Json(), "", Json() };
    const Json raw = detail::parsedText(*stored.text);
    std::optional<Json> tree = detail::treeOf(raw, freeIds(raw));
    // The user's decision of 2026-11-24 ("sichern, melden und dann überschreiben klingt gut"), against the web, which writes over it in silence: a tree whose version is
    // a number above the one saveTree writes is read as far as this version knows it, named with its version and kept before the first write over it; also one in a shape
    // this version cannot read (an empty tree; "Die App soll melden, wenn das Profil aus einer neueren Version stammt"). profiles.json carries no format name.
    const Json* version = detail::member(raw, "version");
    const bool newer = version != nullptr && version->is_number() && version->get<double>() > detail::STORED_VERSION;
    if (newer) return { tree ? std::move(*tree) : detail::newTree(), "newer", *stored.text, *version };
    if (!tree) return { detail::newTree(), "damaged", *stored.text, Json() };
    return { std::move(*tree), Json(), "", Json() };
}
// where a damaged profiles.json and one of a newer version are kept (PROTOKOLL.md section 3a). shortcut: a later session keeps a second damaged or newer text over the
// first (the shell's .bak holds that one until the next write), upgrade: if the user wants every one kept
constexpr const char* DAMAGED_NAME = "profiles.damaged.json";
constexpr const char* NEWER_NAME = "profiles.newer.json";

// the tempo a dice gives the state's style, or the way of playing its variant has: in the style's own span where it has one (the tempi its songs play eighths at), else ten percent around its tempo
Json rolledTempo(const Json& s, double draw) {
    const Json& own = preset(s.at("style"));
    const Json way = ofWay(own, own, s.at("track").at("seed"));
    const Json& style = way.is_object() ? way : own;
    const std::string meter = meterKey(s.at("track").at("meter"));
    double rolled = convertTempo(numberOf(style.at("bpm")), "4/4", meter) * (0.9 + draw * 0.2);
    if (style.contains("tempo")) {
        const double low = numberOf(style.at("tempo").at(0)), high = numberOf(style.at("tempo").at(1));
        rolled = convertTempo(low + draw * (high - low), "4/4", meter);
    }
    return num(std::min(200.0, std::max(40.0, detail::jsRound(rolled))));
}

// ---------- "Weiterwürfeln" (docs/superpowers/plans/2026-12-26-weiterwuerfeln.md): when a song ends, a newly rolled one begins ----------

// state().rollOn = { on, keep, without }: `keep`, what the next song takes over from this one; `without`, the styles that do not come. Missing until someone sets it:
// off, nothing listed. The lists name what is out, so that a part or a style a later version adds takes part. They are stored (rollon.json), `on` is not.
constexpr const char* ROLL_ON_NAME = "rollon.json";
const std::vector<std::string> ROLL_PARTS { "style", "progression", "key", "tempo", "instruments" };
Json rollOnOf(const Json& s) { return s.contains("rollOn") ? s.at("rollOn") : Json::object({ { "on", false }, { "keep", Json::array() }, { "without", Json::array() } }); }
Json knownOf(const Json& list, const std::vector<std::string>& names) { // the names of the list that exist, each once, in the order of `names`
    Json out = Json::array();
    if (list.is_array()) for (const std::string& name : names) if (oneOf(Json(name), list)) out.push_back(name);
    return out;
}
bool isListOf(const Json& list, const std::vector<std::string>& names) { return list.is_array() && knownOf(list, names).size() == list.size(); }

// ---------- the handlers (app.js and the panels; session-reference.mjs at the tag web-final names their lines) ----------

// A doubled guitar stands around the middle, a single one at the chords' own place: their pan goes along when one becomes the other, unless a hand moved it.
// shortcut: a pan put to exactly the other one's place by hand goes along too, upgrade: a mark that the hand set it
bool settlePan(const Json& before, Json& s) {
    const bool was = doubled(before), is = doubled(s);
    Json& pan = s["pan"]["chords"];
    if (was == is || pan != (was ? Json(0) : num(defaultPan("chords")))) return false;
    pan = is ? Json(0) : num(defaultPan("chords"));
    return true;
}
// What a step writes, held until the whole action is done (Session::apply writes it then, in order): the functions of profiles.h write through a Storage
struct Pending : Storage {
    std::vector<std::pair<std::string, std::string>> texts;
    std::optional<std::string> read(const std::string&) override { return std::nullopt; }
    bool write(const std::string& name, const std::string& text) override { texts.emplace_back(name, text); return true; }
};

Json songParts(const Json& s) { return detail::captureParts(detail::readSession(s), Json()); } // what session.json holds of a song
Json withoutMix(Json parts) { parts.erase("mixer"); return parts; } // the mixer is the user's for every song (mix.json): a level alone makes no other song
bool sameParts(const Json& a, const Json& b) { return nlohmann::json(a) == nlohmann::json(b); } // without the order of the keys: a song read from session.json has another
bool among(const std::vector<nlohmann::json>& songs, const Json& parts) { return std::find(songs.begin(), songs.end(), nlohmann::json(parts)) != songs.end(); }

struct Step {
    Json& s;
    const Json& a;
    Change& c;
    std::string& pushed; // organ-panel.js 46: the tuning last handed to the player
    const Json playerLength;        // the track the player plays: every action that changes the length or the meter restarts it, so it is the state's before the action
    const std::string playerMeter;
    const Json& tree;               // the profiles before the action
    const Json& undo;               // what "Rückgängig" keeps: null or { tree, selection, message }
    Json& last;                     // the last session: null or { parts, bar, at }
    Json& tuned;                    // the audition's fine values: { key: { name: value } }
    Storage& shell;                 // the shell's storage: reloadProfiles reads it
    const Json& problems;           // state().storage before the action
    Json& nams;                     // the NAM profiles' origins (Memory::nams), taken when the action's writes hold
    Json& library;                  // the shell's collection (Memory::library)
    Json& namSettings;              // the NAM settings (Memory::namSettings), taken when the action's writes hold
    Json& synthUser;                // the user's synth presets (Memory::synthUser), taken when the action's writes hold
    int& synthNext;                 // Memory::synthNext, taken with it
    Json& before;                   // Memory::before
    Json& byHandOn;                 // Memory::byHandOn
    const std::vector<nlohmann::json>& fresh; // Memory::fresh
    const std::vector<Json>& back;  // the song's states before its last changes (Memory::back)
    const std::vector<Json>& forth; // ... and those undo took back (Memory::forth)
    void writeNams() { if (problems.value("nam", Json()) != "unreadable") pending.write("nam.json", detail::stringify(Json::object({ { "profiles", nams }, { "settings", namSettings } }))); } // nam.json: { profiles, settings }; one that could not be read stays as it is, the change holds for the session
    void writeSynths() { pending.write("synth.json", detail::stringify(Json::object({ { "presets", synthUser }, { "next", synthNext } }))); } // synth.json: { presets, next }
    Pending pending {};
    std::optional<Json> newTree {}, newUndo {}; // a commit's tree and undo, taken when its write holds
    std::optional<LoadedTree> reloaded {};      // what reloadProfiles read, or the tree importLegacy took (its tree is newTree)
    Json& t() { return trackOf(s); }
    Json& win() { return s["profiles"]; } // what profiles.js holds: selection, open, message
    void restartIfPlaying(bool inPlace) { c.restart = true; c.inPlace = inPlace; } // app.js 173-181
    // app.js 186-195 while a player runs: setTimbre always, setTempo with tempo, setTrack with patterns. play.js 172-178: setTrack refuses (false) a track of another
    // length, duration or meter than the player's, and the web restarts in place. Every bar has the meter's beats (derivedBars, setMeter, addChord), so the duration
    // follows the length and the meter.
    void applyLive(bool patterns, bool tempo = false) {
        c.sound = true;
        c.tempo = c.tempo || tempo;
        if (!patterns) return;
        if (t().at("length") == playerLength && meterKey(t().at("meter")) == playerMeter) c.events = true;
        else restartIfPlaying(true);
    }
    void renderOrgan() { const std::string key = pushedKey(s, namSettings); if (key != pushed) { pushed = key; c.sound = true; } } // organ-panel.js 62-64, and the amps
    // app.js 340-346; the free places of all progressions and the count follow the variant, held ones stay (the variant is all else): first the form, then the dice
    // After another variant: the instruments that are still the style's (voicesFromStyle: not chosen by hand, not kept) are those of its way of playing.
    void followVoices() {
        const Json& p = preset(s.at("style").get<std::string>());
        if (!s.contains("voicesFromStyle") || !waysBringVoices(p)) return;
        const Json before = t().at("voices"), wish = styleVoices(p, t().at("seed"));
        for (const Json& layer : s.at("voicesFromStyle")) if (const Json* voice = detail::member(wish, layer.get<std::string>().c_str())) t()["voices"][layer.get<std::string>()] = *voice;
        ampFollowsVoice(before);
    }
    void setVariant(const Json& seed) { t()["seed"] = seed; followWay(s); followVoices(); rollNewForm(s, false); rollAll(s, numberOf(seed)); pickSynths(); pickAmps(); restartIfPlaying(true); }
    // The style chooses a synth (docs/superpowers/plans/2026-12-20-synth-model-d.md, Task 6): per synth layer the style's chance (music.json styles[].synth),
    // rolled with the song's variant in its own fork (the song's other rolls stay as they were); a hit plays the Model D with one of the style's presets and
    // keeps the voice it replaced (`before`), a miss on a layer the style rolled gives that voice back. A hand choice (`hand`) holds until the next style;
    // the setting of the automatic choice (nam.json settings.auto) is the amps' and the synth's.
    void pickSynths(const std::string& only = "") { // `only`: that layer alone
        const Json& p = preset(s.at("style").get<std::string>());
        const Json wish = detail::orNull(detail::member(p, "synth"));
        const uint32_t seed = static_cast<uint32_t>(numberOf(t().at("seed")));
        const auto wayOf = [&](const Json& w) { return ofWay(w, p, t().at("seed")); }; // a style may have its own sounds and the bass' job for each of its ways of playing
        if (only.empty()) { // the bass' job with every variant, until one is chosen by hand (setJob); the line is back once the song has another style
            const Json bass = wayOf(wish.is_object() ? wish.value("bass", Json()) : Json()), known = s.value("synths", Json::object()).value("bass", Json::object());
            if (!known.value("jobHand", false) && bass.is_object()) {
                t()["jobs"]["bass"] = bass.at("job");
                s["synths"]["bass"]["jobBefore"] = "line";
            } else if (known.contains("jobBefore")) {
                t()["jobs"]["bass"] = known.at("jobBefore");
                s["synths"]["bass"].erase("jobBefore");
            }
        }
        if (!namSettings.value("auto", true)) return;
        for (const std::string& layer : synthLayers()) {
            if (!only.empty() && layer != only) continue;
            Json* l = s.contains("synths") && s.at("synths").contains(layer) ? &s["synths"][layer] : nullptr;
            if (l != nullptr && l->value("hand", false)) continue;
            const Json w = wish.is_object() ? detail::orNull(detail::member(wish, layer)) : Json();
            const Json way = wayOf(w);
            const double chance = way.is_object() && way.contains("chance") ? way.at("chance").get<double>() : w.is_object() ? w.value("chance", 0.0) : 0.0;
            const Json list = way.is_object() && way.contains("presets") ? way.at("presets") : w.is_object() ? w.value("presets", Json::array()) : Json::array();
            detail::Rng rng = detail::Rng(seed).fork("synth:" + layer);
            const double draw = rng.next(), which = rng.next();
            const Json* pick = chance > 0 && draw < chance && !list.empty()
                ? detail::factorySynthPreset(list.at(static_cast<size_t>(std::floor(which * static_cast<double>(list.size())))).get<std::string>()) : nullptr;
            const bool automatic = l != nullptr && l->value("auto", false);
            Json voices = t().at("voices");
            const Json held = voices;
            if (pick != nullptr) {
                const Json before = automatic && l->contains("before") ? l->at("before") : detail::completeVoices(voices).at(layer);
                voices[layer] = modelDVoice(layer);
                t()["voices"] = detail::completeVoices(voices);
                Json now = Json::object({ { "values", pick->at("values") }, { "preset", Json::object({ { "id", pick->at("id") }, { "source", "factory" }, { "name", pick->at("name") } }) },
                                          { "auto", true }, { "before", before } });
                if (l != nullptr) for (const char* flag : { "jobBefore", "jobHand" }) if (l->contains(flag)) now[flag] = l->at(flag); // the pad's job (pickDrone)
                s["synths"][layer] = std::move(now);
            } else if (automatic) {
                if (l->contains("before")) { voices[layer] = l->at("before"); t()["voices"] = detail::completeVoices(voices); }
                l->erase("auto");
                l->erase("before");
            }
            if (layer == "chords" && t().at("voices") != held) { bringKeys(s, held); ampFollowsVoice(held); } // as choosing the voice (setVoice)
        }
        pickDrone(wish.is_object() ? detail::orNull(detail::member(wish, "pad")) : Json(), seed);
    }
    // A synth the style rolled for the pad plays a drone at times (docs/superpowers/plans/2026-12-26-pad-drone.md), with a preset made for it. What the pad played
    // before comes back with the next miss (`jobBefore`); a job chosen by hand (`jobHand`) holds until the next style.
    void pickDrone(const Json& wish, uint32_t seed) {
        Json* l = s.contains("synths") && s.at("synths").contains("pad") ? &s["synths"]["pad"] : nullptr;
        if (l == nullptr || l->value("jobHand", false)) return;
        const Json way = ofWay(wish, preset(s.at("style").get<std::string>()), t().at("seed")), drone = way.is_object() && way.contains("drone") ? way.at("drone") : wish.is_object() ? wish.value("drone", Json()) : Json();
        detail::Rng rng = detail::Rng(seed).fork("synth:drone");
        const double draw = rng.next(), which = rng.next();
        Json& job = t()["jobs"]["pad"];
        if (l->value("auto", false) && drone.is_object() && draw < drone.at("chance").get<double>()) {
            const Json& list = drone.at("presets");
            const Json& p = *detail::factorySynthPreset(list.at(static_cast<size_t>(std::floor(which * static_cast<double>(list.size())))).get<std::string>());
            (*l)["values"] = p.at("values");
            (*l)["preset"] = Json::object({ { "id", p.at("id") }, { "source", "factory" }, { "name", p.at("name") } });
            if (!l->contains("jobBefore")) (*l)["jobBefore"] = job.is_string() ? job : Json("pad");
            job = "follow";
        } else if (l->contains("jobBefore")) {
            job = l->at("jobBefore");
            l->erase("jobBefore");
        }
    }
    void setRollOn(const Json& settings, bool lists) { // lists: they are stored
        s["rollOn"] = settings;
        if (lists && problems.value("rollOn", Json()) != "unreadable") pending.write(ROLL_ON_NAME, detail::stringify(Json::object({ { "keep", settings.at("keep") }, { "without", settings.at("without") } })));
    }
    // The next song of "Weiterwürfeln": what the settings keep stays, the rest is rolled as "Überrasch mich" rolls it; the variant is always a new one. Unlike there the
    // holds stay: held chords keep the mode too, as another one would lose them.
    void rollOn() {
        const Json was = s, settings = rollOnOf(s);
        const auto anew = [&](const char* part) { return !oneOf(Json(part), settings.at("keep")); };
        const auto draw = [&](const char* name) { return numberOf(a.at(name)); };
        Json pot = Json::array();
        for (const std::string& id : styleIds()) if (Json(id) != was.at("style") && !oneOf(Json(id), settings.at("without"))) pot.push_back(id);
        if (anew("style") && !pot.empty()) {
            const Json& old = was.at("track");
            applyStyle(s, pick(pot, draw("style")), false);
            for (auto it = byHandOn.begin(); it != byHandOn.end(); ++it) // a layer switched by hand stays so; one a style or a profile has set since is no longer the hand's
                if (old.at("layers").at(it.key()) == it.value()) t()["layers"][it.key()] = it.value();
            if (!anew("instruments")) {
                for (const char* field : { "voices", "timbre", "layers" }) t()[field] = old.at(field);
                for (const char* field : { "amps", "synths" }) if (was.contains(field)) s[field] = was.at(field); else s.erase(field);
                if (old.at("jobs").contains("pad")) t()["jobs"]["pad"] = old.at("jobs").at("pad"); // a drone's sound goes on as a drone
                // the style's words set the knobs too: where the new ones say otherwise, the song keeps the old value as its own
                const Json had = detail::resolveTimbre(old.at("tags")), has = detail::resolveTimbre(t().at("tags"));
                for (const auto& [group, fields] : had.items())
                    for (const auto& [field, value] : fields.items())
                        if (value != has.at(group).at(field) && !(old.at("timbre").contains(group) && old.at("timbre").at(group).contains(field))) t()["timbre"][group][field] = value;
            }
        }
        t()["seed"] = num(draw("variant"));
        t()["bpm"] = anew("tempo") ? rolledTempo(s, draw("tempo")) : was.at("track").at("bpm");
        s.erase("tempoFromStyle"); // rolled, or kept by the user's choice
        bringBand(s);
        if (anew("instruments")) followVoices(); else s.erase("voicesFromStyle");
        const Json& entries = s.at("progressions");
        const bool harmony = anew("progression");
        const bool free = harmony && std::none_of(entries.begin(), entries.end(), [](const Json& e) { return e.at("held").at("pattern") == true || e.at("held").at("chords") == true; });
        if (anew("key")) {
            const Json from = t().at("key");
            Json scales = Json::array(), roots = Json::array();
            for (const std::string& scale : scaleNames()) if (free || modeOf(Json(scale)) == from.at("mode")) scales.push_back(scale);
            for (const Json& root : music().at("roots")) if (root != from.at("root")) roots.push_back(root);
            s["scale"] = pick(scales, draw("scale"));
            chooseRoot(s, pick(roots, draw("root")), modeOf(s.at("scale")) == from.at("mode")); // in another mode the progressions are rolled below
        }
        rollNewForm(s, false);
        if (harmony) rollAll(s, draw("variant"));
        if (anew("instruments")) { pickSynths(); pickAmps(); }
        restartIfPlaying(false);
    }
    void byHand(const std::string& synthLayer) { // the layer's voice is a choice by hand: the style's roll leaves it until the next style
        Json& l = s["synths"][synthLayer];
        l["hand"] = true;
        l.erase("auto");
        l.erase("before");
    }
    // whether the style chose the amp: `auto`, or never touched by hand (no `auto` at all) with no profile and the style's preset; `auto: false` is a hand choice
    static bool styleChose(const Json& l, const Json& preset) { return l.value("auto", false) || (!l.contains("auto") && !l.contains("nam") && detail::orNull(detail::member(l, "preset")) == preset); }
    // The automatic choice (docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md): per amp layer whose voice plays an amp and whose amp the style chose
    // (`auto`, or no profile and the style's own preset: a hand choice is another preset or a profile without `auto`), a profile of the collection with the
    // sound tag of the style's preset, rolled with the song's seed and the layer among those ids (in their order); none: the preset. Not with the setting off.
    void pickAmps(bool onlyEmpty = false, const std::string& only = {}) { // onlyEmpty: only layers without a profile (the first reading of the collection); only: one layer
        if (!namSettings.value("auto", true) || !s.contains("amps") || !s.at("amps").is_object()) return;
        const Json wish = detail::styleAmps(s.at("style").get<std::string>(), t().at("voices"));
        const std::string seed = std::to_string(static_cast<long long>(numberOf(t().at("seed"))));
        for (const std::string& layer : detail::ampLayers()) {
            if ((!only.empty() && layer != only) || !s["amps"].contains(layer) || !detail::playsAmp(t().at("voices"), layer)) continue;
            Json& l = s["amps"][layer];
            const Json& preset = detail::orNull(detail::member(wish.at(layer), "preset"));
            if (!styleChose(l, preset) || (onlyEmpty && l.contains("nam"))) continue;
            l["preset"] = preset; // a song from before a piano and a double bass went without the style's amp
            const auto tag = preset.is_string() ? detail::soundData().presetTags.find(preset.get<std::string>()) : detail::soundData().presetTags.end();
            std::vector<std::pair<std::string, std::string>> candidates; // id, name
            if (tag != detail::soundData().presetTags.end())
                for (const Json& e : library) {
                    const std::string id = e.value("id", "");
                    if (!e.value("playable", false) || std::any_of(candidates.begin(), candidates.end(), [&](const auto& known) { return known.first == id; })) continue;
                    const auto n = std::find_if(nams.begin(), nams.end(), [&](const Json& x) { return x.value("id", "") == id; });
                    const Json tags = n != nams.end() ? n->value("tags", Json::array()) : Json::array();
                    if (std::any_of(tags.begin(), tags.end(), [&](const Json& x) { return x == tag->second; })) candidates.emplace_back(id, e.value("name", ""));
                }
            if (candidates.empty()) { // the preset behind it
                if (l.value("auto", false)) { putNam(layer, nullptr, nullptr); l.erase("auto"); }
                continue;
            }
            std::sort(candidates.begin(), candidates.end());
            uint32_t h = 2166136261u; // FNV-1a over "<seed>/<layer>"
            for (const char ch : seed + "/" + layer) { h ^= static_cast<unsigned char>(ch); h *= 16777619u; }
            const auto& chosen = candidates[h % candidates.size()];
            putNam(layer, chosen.first, chosen.second);
            l["auto"] = true;
        }
    }
    // The chords' or the bass's voice was another one: an amp the style chose goes with it (styleAmps: a piano plays without the guitar's, a double bass without the bass's), a hand choice stays.
    void ampFollowsVoice(const Json& before) {
        if (!s.contains("amps") || !s.at("amps").is_object()) return;
        const Json was = detail::styleAmps(s.at("style").get<std::string>(), before), now = detail::styleAmps(s.at("style").get<std::string>(), t().at("voices"));
        for (const char* layer : { "chords", "bass" }) {
            if (!s.at("amps").contains(layer)) continue;
            Json& l = s["amps"][layer];
            const bool same = was.at(layer).at("preset") == now.at(layer).at("preset");
            if ((same && detail::playsAmp(before, layer)) || !styleChose(l, was.at(layer).at("preset"))) continue;
            const Json held = l;
            if (!same) {
                putNam(layer, nullptr, nullptr);
                l.erase("auto");
                l["preset"] = now.at(layer).at("preset");
            }
            pickAmps(same, layer); // the same preset behind a voice without an amp: no profile was chosen for it yet
            if (l != held) c.sound = true;
        }
    }
    // A layer's profile (null: none, its preset plays). The drive and the treble go to where they start with it, unless a hand moved them: they still stand
    // where they started with the one before, which `start` keeps where it is not the middle (the profile may be gone or tagged otherwise since then).
    void putNam(const std::string& layer, const Json& id, const Json& name) {
        Json& l = s["amps"][layer];
        const Json before = l.value("start", Json::object());
        const detail::AmpKnobs after = detail::namStartKnobs(library, nams, layer, id);
        Json start = Json::object();
        const auto follow = [&](const char* knob, double to) {
            const double from = before.value(knob, 0.5);
            if (from != to && detail::jsRound(l.value(knob, 0.5) * 100) == detail::jsRound(from * 100)) l[knob] = to;
            if (to != 0.5) start[knob] = to;
        };
        follow("gain", after.gain);
        follow("tone", after.tone);
        if (start.empty()) l.erase("start");
        else l["start"] = std::move(start);
        if (id.is_null()) { l.erase("nam"); l.erase("namName"); }
        else { l["nam"] = id; l["namName"] = name; }
    }
    void commitFeel(const Json& before) { if (t().at("length") == before) applyLive(true); else restartIfPlaying(true); } // form-panel.js 19
    void commitPart(const Json& result) { // form-strip.js 49-62
        s["rollNote"] = false;
        if (result.is_null()) return;
        const Json before = t().at("length");
        t()["form"] = result.at("form");
        t()["length"] = num(detail::formLengthOf(result.at("form")));
        s["selectedPart"] = result.at("index");
        if (t().at("length") == before) applyLive(true);
        else restartIfPlaying(true);
    }
};

bool isPartIndex(const Json& s, const Json& v) { const Json* f = formNow(s); return f != nullptr && isInt(v, 0, static_cast<double>(f->at("sections").size()) - 1); }
const Json& selectedPart(const Json& s) { return formNow(s)->at("sections").at(s.at("selectedPart").get<size_t>()); } // the inspector's part: a valid form, `selected` clamped to it
// form-strip.js 233-241, at every render: with a form the strip shows, `selected` is clamped to its parts (without one it stays as it is). The web does it only while
// the play page shows the strip; the session does it after every action, as if it did (the selection is read only there).
void clampSelection(Json& s) {
    const Json* f = formNow(s);
    if (f == nullptr) return;
    const double last = static_cast<double>(f->at("sections").size()) - 1;
    s["selectedPart"] = num(std::min(std::max(numberOf(s.at("selectedPart")), 0.0), last));
}
bool showsPercent(const Json& field, const Json& value) { return detail::jsRound(numberOf(field) * 100) == numberOf(value); } // a knob or fader shows String(Math.round(x * 100))
bool organShown(const Json& s) { return detail::completeVoices(s.at("track").at("voices")).at("chords").at("id") == "organ"; } // organ-panel.js 48-50
double feelMax(const std::string& knob) { return knob == "dynamics" ? music().at("form").at("dynamicsMax").get<double>() : 1; } // form-panel.js 12
bool isFeelKnob(const Json& v) { return oneOf(v, keysOf(music().at("form").at("feelDefaults"))); }
double formLimit(const char* name) { return detail::formLimit(name); }

// `same`: the control shows a plain field of the state, and the web sends no event when it is set to the value it shows; such a repeat changes nothing
// (PROTOKOLL.md, section 1). Missing for the controls that fire again (buttons, chips, cards) and those whose shown value is derived.
struct Handler {
    std::function<bool(const Json& s, const Json& a)> valid;
    std::function<void(Step&)> run;
    std::function<bool(const Json& s, const Json& a)> same = nullptr;
};

const std::map<std::string, Handler>& handlers() {
    static const std::map<std::string, Handler> table {
        // a fresh load keeps the mixer and the panorama: they are stored preferences (loadMix, loadPan), read only by the constructor; the profile window, the tree and
        // the last session stay too (PROTOKOLL.md section 2)
        { "start", { [](const Json&, const Json& a) { return isVariant(field(a, "variant")); },
                     [](Step& x) {
                         const Json mix = x.s.at("mix"), pan = x.s.at("pan"), window = x.s.at("profiles"), rolls = x.s.value("rollOn", Json());
                         x.s = startState(numberOf(x.a.at("variant")));
                         x.s["mix"] = mix;
                         x.s["pan"] = pan;
                         x.s["profiles"] = window;
                         if (rolls.is_object()) { x.s["rollOn"] = rolls; x.s["rollOn"]["on"] = false; } // what it rolls is a preference, that it rolls is not
                         x.pickSynths(); x.pickAmps();
                         x.c.events = x.c.sound = x.c.voices = x.c.tempo = x.c.mix = true;
                     } } },
        { "newVariant", { [](const Json&, const Json& a) { return isVariant(field(a, "variant")); }, [](Step& x) {
            bringBand(x.s);
            x.setVariant(num(numberOf(x.a.at("variant")))); } } },
        { "stepVariant", { [](const Json&, const Json& a) { return isDir(field(a, "dir")); }, [](Step& x) { // variant.js stepVariant: 1..9999, around at the ends
            x.setVariant(num(std::fmod(numberOf(x.t().at("seed")) - 1 + numberOf(x.a.at("dir")) + 9999, 9999) + 1)); } } },
        { "enterVariant", { [](const Json&, const Json& a) { return isVariant(field(a, "variant")); },
                            [](Step& x) { x.s["touched"]["variant"] = true; x.setVariant(num(numberOf(x.a.at("variant")))); } } },
        // the chips of the start page fire again; the selects of the play page do not (key-scale.js 56-57, app.js 418)
        { "setRoot", { [](const Json&, const Json& a) { return oneOf(field(a, "root"), music().at("roots")) && isFrom(field(a, "from")); },
                       [](Step& x) { chooseRoot(x.s, x.a.at("root")); x.restartIfPlaying(false); if (x.a.at("from") == "start") x.s["touched"]["key"] = true; },
                       [](const Json& s, const Json& a) { return a.at("from") == "play" && a.at("root") == s.at("track").at("key").at("root"); } } },
        { "setScale", { [](const Json&, const Json& a) { return oneOf(field(a, "scale"), scaleNames()) && isFrom(field(a, "from")); },
                        [](Step& x) { chooseScale(x.s, x.a.at("scale")); x.restartIfPlaying(false); if (x.a.at("from") == "start") x.s["touched"]["key"] = true; },
                        [](const Json& s, const Json& a) { return a.at("from") == "play" && a.at("scale") == s.at("scale"); } } },
        { "setStyle", { [](const Json&, const Json& a) { return oneOf(field(a, "style"), styleIds()) && isFrom(field(a, "from")); },
                        [](Step& x) { applyStyle(x.s, x.a.at("style")); x.pickSynths(); x.pickAmps(); if (x.a.at("from") == "start") x.s["touched"]["style"] = true; x.applyLive(true, true); },
                        [](const Json& s, const Json& a) { return a.at("from") == "play" && a.at("style") == s.at("style"); } } },
        // both are ranges showing track.bpm (app.js 415, tuning.js 141-142)
        { "setTempo", { [](const Json&, const Json& a) { return isInt(field(a, "bpm"), 40, 200) && isFrom(field(a, "from")); },
                        [](Step& x) { if (x.a.at("from") == "start") x.s["touched"]["tempo"] = true; x.t()["bpm"] = num(numberOf(x.a.at("bpm"))); x.s.erase("tempoFromStyle"); x.c.tempo = true; },
                        [](const Json& s, const Json& a) { return numberOf(a.at("bpm")) == numberOf(s.at("track").at("bpm")); } } },
        { "surprise", { [](const Json&, const Json& a) { return isVariant(field(a, "variant")) && isDraw(field(a, "style")) && isDraw(field(a, "tempo")) && isDraw(field(a, "scale")) && isDraw(field(a, "root")); },
            [](Step& x) { // app.js 210-221
                const Json& touched = x.s.at("touched");
                const bool key = touched.at("key") == true, style = touched.at("style") == true, tempo = touched.at("tempo") == true, variant = touched.at("variant") == true;
                const Json bpm = x.t().at("bpm");
                const Json scale = key ? x.s.at("scale") : pick(Json(scaleNames()), numberOf(x.a.at("scale")));
                // a new variant rolls the count and the progressions anew, also held or edited ones; so does another mode, with A's remembered roll: once, after style,
                // key and form. Then it is a new song: every hold of the block goes first, the colour's and the count's too, so that the style brings its colour (design
                // 2026-12-08-mehrere-folgen, "Entschieden: Überraschung"). Otherwise the holds stay, and another style rolls as a style change does, after the form.
                const bool reroll = !variant || modeOf(scale) != x.t().at("key").at("mode");
                if (reroll) {
                    for (Json& e : x.s["progressions"]) e["held"] = freeHeld();
                    x.s["held"]["count"] = false;
                    x.s["chordColorFromStyle"] = true;
                }
                if (!style) applyStyle(x.s, pick(music().at("styles"), numberOf(x.a.at("style"))).at("id"), false);
                if (!variant) { x.t()["seed"] = num(numberOf(x.a.at("variant"))); bringBand(x.s); }
                x.t()["bpm"] = tempo ? bpm : rolledTempo(x.s, numberOf(x.a.at("tempo"))); // after the variant: its way of playing may have its own
                x.s.erase("tempoFromStyle");
                x.followVoices();
                if (!key) {
                    x.s["scale"] = scale;
                    chooseRoot(x.s, pick(music().at("roots"), numberOf(x.a.at("root"))), !reroll);
                }
                rollNewForm(x.s, false);
                if (reroll) rollAll(x.s, variant ? numberOf(progressionOf(x.s).at("roll")) : numberOf(x.a.at("variant")));
                else if (!style) restyleProgressions(x.s);
                x.pickSynths(); x.pickAmps(); // a new song (and maybe a new style): the automatic layers roll
                x.restartIfPlaying(true);
            } } },
        { "setRollOn", { [](const Json&, const Json& a) {
                const auto fits = [&](const char* name, const std::vector<std::string>& names) { return !a.contains(name) || isListOf(a.at(name), names); };
                return (a.contains("on") || a.contains("keep") || a.contains("without")) && (!a.contains("on") || a.at("on").is_boolean())
                       && fits("keep", ROLL_PARTS) && fits("without", styleIds());
            },
            [](Step& x) {
                Json r = rollOnOf(x.s);
                if (x.a.contains("on")) r["on"] = x.a.at("on");
                if (x.a.contains("keep")) r["keep"] = knownOf(x.a.at("keep"), ROLL_PARTS);
                if (x.a.contains("without")) r["without"] = knownOf(x.a.at("without"), styleIds());
                x.setRollOn(r, x.a.contains("keep") || x.a.contains("without"));
            } } },
        { "toggleRollOn", { [](const Json&, const Json& a) { return a.contains("part") != a.contains("style") && (a.contains("part") ? oneOf(a.at("part"), ROLL_PARTS) : oneOf(a.at("style"), styleIds())); },
                            [](Step& x) {
                                const bool part = x.a.contains("part");
                                const Json& id = x.a.at(part ? "part" : "style");
                                Json r = rollOnOf(x.s), & list = r[part ? "keep" : "without"], other = Json::array();
                                for (const Json& e : list) if (e != id) other.push_back(e);
                                if (other.size() == list.size()) other.push_back(id);
                                list = knownOf(other, part ? ROLL_PARTS : styleIds());
                                x.setRollOn(r, true);
                            } } },
        { "rollOn", { [](const Json&, const Json& a) { return isVariant(field(a, "variant")) && isDraw(field(a, "style")) && isDraw(field(a, "tempo")) && isDraw(field(a, "scale")) && isDraw(field(a, "root")); },
                      [](Step& x) { x.before = x.s; x.rollOn(); } } },
        { "toggleTag", { [](const Json&, const Json& a) {
                const Json& category = field(a, "category");
                if (!category.is_string()) return false;
                for (const Json& c : music().at("tags")) if (c.at("id") == category) return oneOf(field(a, "tag"), c.at("tags"));
                return false; },
            [](Step& x) { // tuning.js 29-34
                const Json before = x.t().at("tags");
                x.t()["tags"] = toggleTag(before, x.a.at("category"), x.a.at("tag"));
                x.applyLive(!detail::isSoundOnlyChange(before, x.t().at("tags")));
            } } },
        // each with the index of a progression (`progression`, missing: 0): its bars are its span of track.bars
        { "addChord", { [](const Json& s, const Json& a) {
                if (!field(a, "root").is_string() || !field(a, "quality").is_string() || !isProgression(s, a)) return false;
                if (const Json& half = field(a, "half"); !half.is_null()) { // half: into the last bar's second half, if it has one and is not split yet
                    const Json last = barsList(s).at(progressionIn(a)).back();
                    if (!half.is_boolean() || (half == true && (last.contains("change") || halfOf(last.at("beats")) == 0))) return false;
                }
                // every candidate of the guided chord choice with each of its kinds, also from outside the key (design 2026-12-09-akkordauswahl, section 3)
                return detail::guideOffers(s.at("track").at("key"), chordIn(a)); },
            [](Step& x) {
                const size_t i = progressionIn(x.a);
                if (field(x.a, "half") == true) {
                    std::vector<Json> list = barsList(x.s);
                    Json& last = list.at(i).back();
                    last["change"] = Json::object({ { "at", halfOf(last.at("beats")) }, { "chord", chordIn(x.a) } });
                    writeBars(x.s, list);
                    x.s["notice"] = nullptr;
                } else if (!addChord(x.s, x.a.at("root"), x.a.at("quality"), i)) return;
                x.s["progressions"][i]["held"]["chords"] = true; // a chord by hand holds the chords
                x.restartIfPlaying(false);
            } } },
        // a chord at its place (design 2026-12-09-akkordauswahl, section 3): `index`, at a split bar `half` (0, 1); valid is what addChord takes and the chord that stands
        // there (by pitch class and quality); the bar keeps its beats and its other half. The chord that stands there changes nothing (`same`: no hold, no restart)
        { "replaceChord", { [](const Json& s, const Json& a) {
                                if (!field(a, "root").is_string() || !field(a, "quality").is_string() || !isProgression(s, a)) return false;
                                // the chord that stands there is valid, but changes nothing (`same`): the answer is the same as to an invalid one
                                const Json here = chordAt(barsList(s).at(progressionIn(a)), field(a, "index"), field(a, "half"));
                                return !here.is_null() && offeredOrHere(s.at("track").at("key"), chordIn(a), here); },
                            [](Step& x) {
                                const size_t i = progressionIn(x.a);
                                std::vector<Json> list = barsList(x.s);
                                Json& bar = list.at(i).at(static_cast<size_t>(numberOf(x.a.at("index"))));
                                const Json chord = chordIn(x.a);
                                if (field(x.a, "half") == 1) bar["change"]["chord"] = chord;
                                else bar["chord"] = chord;
                                writeBars(x.s, list);
                                x.s["notice"] = nullptr;
                                x.s["progressions"][i]["held"]["chords"] = true;
                                x.restartIfPlaying(true); },
                            [](const Json& s, const Json& a) {
                                return sameChord(chordIn(a), chordAt(barsList(s).at(progressionIn(a)), a.at("index"), field(a, "half")));
                            } } },
        // a split bar loses its second chord (also the only bar), or with `half` (0, 1) that half and the other fills the bar; another bar goes (not the only one)
        { "removeChord", { [](const Json& s, const Json& a) {
                               if (!isProgression(s, a)) return false;
                               const Json bars = barsList(s).at(progressionIn(a));
                               const size_t n = bars.size();
                               const Json& half = field(a, "half");
                               return isInt(field(a, "index"), 0, static_cast<double>(n) - 1) && (n > 1 || bars.at(0).contains("change"))
                                   && (half.is_null() || !chordAt(bars, a.at("index"), half).is_null()); },
                           [](Step& x) {
                               const size_t i = progressionIn(x.a), at = static_cast<size_t>(numberOf(x.a.at("index")));
                               std::vector<Json> list = barsList(x.s);
                               Json& bars = list.at(i);
                               if (field(x.a, "half") == 0) bars.at(at)["chord"] = bars.at(at).at("change").at("chord");
                               if (bars.at(at).contains("change")) bars.at(at).erase("change");
                               else bars.erase(bars.begin() + static_cast<std::ptrdiff_t>(at));
                               writeBars(x.s, list);
                               x.s["notice"] = nullptr; // progression-editor.js 27
                               x.s["progressions"][i]["held"]["chords"] = true;
                               x.restartIfPlaying(false); } } },
        // the progression's own controls (the design's "Die Sitzung (Zustand und Regeln)"): the dice, the code, its text field and the knob simple to rich. The dice
        // rolls the free places of the progression `progression`, without one those of all progressions and the count; with nothing free it changes nothing and says
        // so (design 2026-12-08-mehrere-folgen, section 2); a roll whose free places came out as they were says that, and nothing restarts (the rolls are remembered)
        { "rollProgression", { [](const Json& s, const Json& a) { return isVariant(field(a, "roll")) && isProgression(s, a); },
                               [](Step& x) {
                                   const bool all = field(x.a, "progression").is_null();
                                   if (all ? !somethingFree(x.s) : allHeld(x.s, progressionIn(x.a))) {
                                       x.s["notice"] = "ui.allHeld";
                                       x.s["refusals"] = num(numberOf(x.s.at("refusals")) + 1);
                                       return;
                                   }
                                   const Json before = rolledView(x.s);
                                   if (all) rollAll(x.s, numberOf(x.a.at("roll")));
                                   else rollBars(x.s, numberOf(x.a.at("roll")), progressionIn(x.a));
                                   if (rolledView(x.s) != before) return x.restartIfPlaying(true);
                                   x.s["notice"] = "ui.rollUnchanged";
                                   x.s["refusals"] = num(numberOf(x.s.at("refusals")) + 1);
                               } } },
        // the count set and held (design section 2, "Was ein Feld von selbst hält")
        { "setProgressionCount", { [](const Json&, const Json& a) { return isInt(field(a, "count"), 1, static_cast<double>(detail::MAX_PROGRESSIONS)); },
                                   [](Step& x) {
                                       const size_t before = countOf(x.s);
                                       setCount(x.s, static_cast<size_t>(numberOf(x.a.at("count"))));
                                       if (countOf(x.s) != before) x.restartIfPlaying(true);
                                   } } },
        { "setProgressionCode", { [](const Json& s, const Json& a) { return !detail::normalizeCode(field(a, "code"), s.at("track").at("key")).is_null() && isProgression(s, a); },
                                  [](Step& x) { chooseCode(x.s, x.a.at("code"), progressionIn(x.a)); x.restartIfPlaying(true); },
                                  [](const Json& s, const Json& a) {
                                      const size_t i = progressionIn(a);
                                      return detail::normalizeCode(a.at("code"), s.at("track").at("key")) == progressionOf(s, i).at("code") && untouched(s, i); } } },
        // the codes of one to three progressions ("7.3.1.2-4.0.2.0"); a text that is no code of the key is valid and refused with a notice, as a full progression is: the
        // page says it
        { "enterProgressionCode", { [](const Json&, const Json& a) { return field(a, "text").is_string() && detail::utf16Length(a.at("text").get_ref<const std::string&>()) <= 64; },
                                    [](Step& x) {
                                        const Json parsed = detail::parseCode(x.a.at("text").get<std::string>());
                                        const bool codes = parsed.is_array() && std::all_of(parsed.begin(), parsed.end(), [&](const Json& c) { return !detail::normalizeCode(c, x.t().at("key")).is_null(); });
                                        if (!codes) {
                                            x.s["notice"] = "ui.codeInvalid";
                                            x.s["refusals"] = num(numberOf(x.s.at("refusals")) + 1);
                                            return;
                                        }
                                        enterCodes(x.s, parsed);
                                        x.restartIfPlaying(true);
                                    } } },
        // the count and the free places of each progression roll with the remembered rolls; with nothing free (the richness does not touch the colour) only the value,
        // without flags
        { "setRichness", { [](const Json&, const Json& a) { return isInt(field(a, "value"), 0, 100); },
                           [](Step& x) {
                               x.s["richness"] = num(numberOf(x.a.at("value")) / 100);
                               if (!somethingFree(x.s)) return;
                               rollAll(x.s, std::nullopt);
                               x.restartIfPlaying(true);
                           },
                           [](const Json& s, const Json& a) { return showsPercent(s.at("richness"), a.at("value")); } } },
        { "setChordColor", { [](const Json&, const Json& a) { return oneOf(field(a, "color"), keysOf(music().at("chordColors").at("table"))); },
                             [](Step& x) { x.s["chordColorFromStyle"] = false; setChordColor(x.s, x.a.at("color")); x.restartIfPlaying(false); } } },
        // a hold switched by hand, or all let go: nothing that sounds changes (design 2026-12-08-mehrere-folgen, section 2); the colour is held while it does not follow the style
        // a place of an entry without a code is no field to hold: such an entry can hold only its chords
        { "toggleHold", { [](const Json& s, const Json& a) {
                              const Json& f = field(a, "field");
                              if (!oneOf(f, std::vector<std::string> { "color", "count", "pattern", "layout", "ending", "spice", "chords" }) || !isProgression(s, a)) return false;
                              return f == "color" || f == "count" || f == "chords" || !progressionOf(s, progressionIn(a)).at("code").is_null(); },
                          [](Step& x) {
                              const std::string f = x.a.at("field");
                              const size_t i = progressionIn(x.a);
                              if (f == "color") x.s["chordColorFromStyle"] = x.s.at("chordColorFromStyle") != true;
                              else if (f == "count") x.s["held"]["count"] = x.s.at("held").at("count") != true;
                              else x.s["progressions"][i]["held"][f] = progressionOf(x.s, i).at("held").at(f) != true;
                              x.s["notice"] = nullptr;
                          } } },
        { "releaseHolds", { [](const Json&, const Json&) { return true; },
                            [](Step& x) {
                                for (Json& e : x.s["progressions"]) e["held"] = freeHeld();
                                x.s["held"]["count"] = false;
                                x.s["chordColorFromStyle"] = true;
                                x.s["notice"] = nullptr;
                            } } },
        { "setMeter", { [](const Json&, const Json& a) { return field(a, "meter").is_string() && isMeterKey(a.at("meter")); },
                        [](Step& x) { if (setMeter(x.s, x.a.at("meter"))) x.restartIfPlaying(true); } } },
        { "setGroove", { [](const Json& s, const Json& a) { return oneOf(field(a, "groove"), groovesFor(meterKey(s.at("track").at("meter")))); },
                         [](Step& x) { x.t()["groove"] = x.a.at("groove"); x.applyLive(true); } } },
        { "setRhythmKnob", { [](const Json&, const Json& a) { return oneOf(field(a, "knob"), std::vector<std::string> { "complexity", "loose", "ornaments", "fullness" }) && isInt(field(a, "value"), 0, 100); },
                             [](Step& x) { x.t()[x.a.at("knob").get<std::string>()] = num(numberOf(x.a.at("value")) / 100); x.applyLive(true); } } },
        { "setFormTemplate", { [](const Json&, const Json& a) {
                std::vector<std::string> choices { "auto" };
                for (const Json& id : music().at("form").at("templateIds")) choices.push_back(id);
                choices.push_back("off");
                return oneOf(field(a, "template"), choices); },
            [](Step& x) { const Json before = x.t().at("length"); setFormTemplate(x.s, x.a.at("template")); x.commitFeel(before); },
            [](const Json& s, const Json& a) { return a.at("template") == formChoice(s.at("track")); } } }, // form-panel.js 73
        { "setFormTarget", { [](const Json&, const Json& a) {
                const Json& bars = field(a, "bars");
                const Json& sizes = music().at("form").at("targetSizes");
                return bars.is_number() && std::any_of(sizes.begin(), sizes.end(), [&](const Json& n) { return numberOf(n) == numberOf(bars); }); },
            [](Step& x) { const Json before = x.t().at("length"); setFormTarget(x.s, numberOf(x.a.at("bars"))); x.commitFeel(before); },
            [](const Json& s, const Json& a) { return numberOf(a.at("bars")) == numberOf(hasForm(s.at("track")) ? s.at("formTarget") : s.at("track").at("length")); } } }, // form-panel.js 76-77
        { "setFormFeel", { [](const Json& s, const Json& a) {
                return hasForm(s.at("track")) && isFeelKnob(field(a, "knob")) && isInt(field(a, "value"), 0, detail::jsRound(feelMax(a.at("knob")) * 100)); },
            [](Step& x) { setFormFeel(x.s, x.a.at("knob"), numberOf(x.a.at("value")) / 100); if (x.a.at("knob") != "structure") x.applyLive(true); },
            [](const Json& s, const Json& a) { return showsPercent(feelNow(s).at(a.at("knob").get<std::string>()), a.at("value")); } } }, // form-panel.js 79-82
        { "releaseStructure", { [](const Json& s, const Json&) { return hasForm(s.at("track")); },
                                [](Step& x) { const Json before = x.t().at("length"); rollNewForm(x.s, false); x.commitFeel(before); } } },
        // the strip and the inspector stand only with a valid form (form-strip.js 233-240); the inspector edits the selected part (63-64, `selected`)
        { "selectPart", { [](const Json& s, const Json& a) { return isPartIndex(s, field(a, "index")); }, // form-strip.js 66-77, 104-112: a click, or a key that moves the selection
                          [](Step& x) { x.s["rollNote"] = false; x.s["selectedPart"] = num(numberOf(x.a.at("index"))); } } }, // choose, 67
        { "editPart", { [](const Json& s, const Json& a) {
                if (formNow(s) == nullptr) return false;
                const Json& part = selectedPart(s);
                const Json& f = field(a, "field");
                const Json& value = field(a, "value");
                const bool reset = isNullField(a, "value");
                if (f == "type") return oneOf(value, music().at("form").at("partTypes"));
                if (f == "transition") return oneOf(value, music().at("form").at("transitions"));
                if (f == "crash") return value.is_boolean();
                // the way the chords strike in the part; the reset (back to the style) only while the part has one of its own
                if (f == "attack") return reset ? part.contains("attack") && !part.at("attack").is_null() : oneOf(value, music().at("form").at("attacks"));
                // the resets are disabled while the part has no value of its own (s.level == null)
                if (f == "level") return reset ? part.contains("level") && !part.at("level").is_null() : isInt(value, formLimit("levelMin"), formLimit("levelMax"));
                if (f == "density") return reset ? part.contains("density") && !part.at("density").is_null() : isInt(value, formLimit("densityMin") * 100, formLimit("densityMax") * 100);
                if (f == "bars") return isInt(value, 1, formLimit("bars"));
                // the progression the part plays (design 2026-12-08-mehrere-folgen, section 3): one there is; the reset gives it the one of its type
                if (f == "progression") return reset || isInt(value, 0, static_cast<double>(countOf(s)) - 1);
                return false; },
            [](Step& x) {
                const std::string name = x.a.at("field");
                const Json& v = x.a.at("value");
                Json value = v.is_null() ? Json(Json::value_t::discarded) : name == "density" ? num(numberOf(v) / 100) : v; // a discarded value is editPart's undefined: the reset
                if (name == "progression") { // A is no field
                    const size_t i = v.is_null() ? ruleFor(x.s, selectedPart(x.s)) : static_cast<size_t>(numberOf(v));
                    value = i == 0 ? Json(Json::value_t::discarded) : num(static_cast<double>(i));
                }
                x.commitPart(detail::editPart(*formNow(x.s), x.s.at("selectedPart"), Json::object({ { name, value } })));
            },
            // the type select shows the part's type (form-strip.js 195); the grip sends a length only when it differs (94); level, density and transition show derived values
            [](const Json& s, const Json& a) { return (a.at("field") == "type" || a.at("field") == "bars") && a.at("value") == selectedPart(s).at(a.at("field").get<std::string>()); } } },
        { "toggleLock", { [](const Json& s, const Json&) { return formNow(s) != nullptr; },
                          [](Step& x) { x.commitPart(detail::setLocked(*formNow(x.s), x.s.at("selectedPart"), !truthy(selectedPart(x.s).value("locked", Json())))); } } },
        { "deletePart", { [](const Json& s, const Json&) { return formNow(s) != nullptr; }, [](Step& x) { x.commitPart(detail::deletePart(*formNow(x.s), x.s.at("selectedPart"))); } } },
        { "movePart", { [](const Json& s, const Json& a) { return formNow(s) != nullptr && isDir(field(a, "dir")); },
                        [](Step& x) { x.commitPart(detail::movePart(*formNow(x.s), x.s.at("selectedPart"), x.a.at("dir"))); } } },
        { "copyPart", { [](const Json& s, const Json&) { return formNow(s) != nullptr; }, [](Step& x) { x.commitPart(detail::copyPart(*formNow(x.s), x.s.at("selectedPart"))); } } },
        { "addPart", { [](const Json& s, const Json&) { return formNow(s) != nullptr; }, [](Step& x) { x.commitPart(detail::addPart(*formNow(x.s))); } } },
        // the button stands only with a form (form-strip.js 235). Its branch for a form that is not valid (setFormTemplate of its template) is left out: no action makes one,
        // and none can bring one (applyParts refuses a track whose form is not valid, profile-parts.js 269-270, so loadProfile and resume cannot), so it is not valid then
        { "rerollForm", { [](const Json& s, const Json&) { return formNow(s) != nullptr; },
                          [](Step& x) {
                              const Json& sections = formNow(x.s)->at("sections");
                              if (std::all_of(sections.begin(), sections.end(), [](const Json& part) { return truthy(part.value("locked", Json())); })) { x.s["rollNote"] = true; return; } // 133
                              x.s["rollNote"] = false; // 136
                              const Json before = x.t().at("length");
                              rollNewForm(x.s, true);
                              if (x.t().at("length") == before) x.applyLive(true);
                              else x.restartIfPlaying(true);
                          } } },
        { "setLevel", { [](const Json&, const Json& a) { return oneOf(field(a, "channel"), mixNames()) && isInt(field(a, "value"), 0, 100); },
                        [](Step& x) { x.s["mix"][x.a.at("channel").get<std::string>()] = num(numberOf(x.a.at("value")) / 100); saveMix(x.pending, x.s); x.c.mix = true; }, // mixer.js 21, 37
                        [](const Json& s, const Json& a) { return showsPercent(s.at("mix").at(a.at("channel").get<std::string>()), a.at("value")); } } }, // mixer.js 101-103
        { "setPan", { [](const Json&, const Json& a) { return oneOf(field(a, "layer"), layerIds()) && isInt(field(a, "value"), -100, 100); },
                      [](Step& x) { x.s["pan"][x.a.at("layer").get<std::string>()] = num(numberOf(x.a.at("value")) / 100); saveMix(x.pending, x.s); x.c.mix = true; }, // mixer.js 21, 57
                      [](const Json& s, const Json& a) { return showsPercent(s.at("pan").at(a.at("layer").get<std::string>()), a.at("value")); } } }, // mixer.js 111-112
        { "toggleMute", { [](const Json&, const Json& a) { return oneOf(field(a, "layer"), layerIds()); },
                          [](Step& x) {
                              const std::string layer = x.a.at("layer");
                              Json& on = x.t()["layers"][layer];
                              on = !truthy(on);
                              if (truthy(styleLayers(x.s.at("style")).at(layer)) != truthy(on)) x.byHandOn[layer] = on; else x.byHandOn.erase(layer);
                              x.c.mix = true;
                          } } },
        { "toggleAllVoices", { [](const Json&, const Json&) { return true; },
                               [](Step& x) {
                                   const Json before = x.t().at("voices");
                                   x.t()["voices"] = setAllVoices(voiceKind(before) == "sample" ? "synth" : "sample");
                                   bringKeys(x.s, before);
                                   x.ampFollowsVoice(before);
                                   for (const std::string& layer : synthLayers()) x.byHand(layer);
                                   x.s.erase("voicesFromStyle");
                                   x.c.voices = true; } } },
        { "setVoice", { [](const Json&, const Json& a) {
                const Json& layer = field(a, "layer");
                const Json& id = field(a, "id");
                if (!oneOf(layer, voiceLayers()) || !id.is_string() || !voiceKinds().at(layer.get<std::string>()).contains(id.get<std::string>())) return false;
                // Deliberately not the web surface: its voice select never sent a hidden voice (the string models), but `hidden` only keeps the generator's panel from
                // offering one; the audition page chooses it, as a profile or a track may carry it (isVoice, completeVoices, the engine all know it).
                return oneOf(field(a, "variant"), music().at("voices").at(layer.get<std::string>()).at(id.get<std::string>())); },
            [](Step& x) {
                Json voices = x.t().at("voices");
                const std::string layer = x.a.at("layer").get<std::string>();
                voices[layer] = Json::object({ { "id", x.a.at("id") }, { "variant", x.a.at("variant") } });
                const Json before = x.t().at("voices");
                x.t()["voices"] = detail::completeVoices(voices);
                bringKeys(x.s, before);
                x.ampFollowsVoice(before);
                x.c.voices = true;
                // the Model D brings the first preset of its kind, once: values the layer had stay for the way back. A voice chosen for a synth layer is a hand
                // choice (Task 6): the style's roll leaves the layer until the next style
                if (x.a.at("id") == "modeld" && (!x.s.contains("synths") || !x.s.at("synths").contains(layer) || !x.s.at("synths").at(layer).contains("values"))) {
                    const Json& p = detail::firstSynthPreset(layer);
                    x.s["synths"][layer]["values"] = p.at("values");
                    x.s["synths"][layer]["preset"] = Json::object({ { "id", p.at("id") }, { "source", "factory" }, { "name", p.at("name") } });
                }
                if (oneOf(Json(layer), synthLayers())) x.byHand(layer);
                if (x.s.contains("voicesFromStyle")) std::erase(x.s["voicesFromStyle"].get_ref<Json::array_t&>(), Json(layer)); // so does the way (followVoices)
            },
            [](const Json& s, const Json& a) { // voices-panel.js 100: the select shows `${id}/${variant}`
                const Json voice = detail::completeVoices(s.at("track").at("voices")).at(a.at("layer").get<std::string>());
                return voice.at("id") == a.at("id") && voice.at("variant") == a.at("variant"); } } },
        { "setJob", { [](const Json&, const Json& a) { const Json& layer = field(a, "layer"); return oneOf(layer, layerIds()) && !jobsFor(layer).empty() && oneOf(field(a, "job"), jobsFor(layer)); },
                      [](Step& x) {
                          x.t()["jobs"][x.a.at("layer").get<std::string>()] = x.a.at("job");
                          if (x.a.at("layer") == "pad" || x.a.at("layer") == "bass") { // the style's roll leaves it until the next style (pickSynths, pickDrone); a rolled drone's synth gets the pad's sound back
                              Json& l = x.s["synths"][x.a.at("layer").get<std::string>()];
                              l["jobHand"] = true;
                              if (l.erase("jobBefore") > 0 && x.a.at("job") == "pad" && l.value("auto", false)) x.pickSynths("pad");
                          }
                          x.applyLive(true); },
                      [](const Json& s, const Json& a) { return detail::completeJobs(s.at("track").at("jobs")).at(a.at("layer").get<std::string>()) == a.at("job"); } } }, // jobs-panel.js 29-33
        { "setTimbre", { [](const Json& s, const Json& a) {
                const Json& group = field(a, "group");
                const Json& name = field(a, "field");
                if (!group.is_string() || !name.is_string() || !timbrePaths().count(group.get<std::string>() + "." + name.get<std::string>())) return false;
                return isInt(field(a, "value"), 0, 100) && detail::usesTimbreField(s.at("track").at("voices"), Json(group.get<std::string>() + "." + name.get<std::string>())); },
            [](Step& x) { x.t()["timbre"][x.a.at("group").get<std::string>()][x.a.at("field").get<std::string>()] = num(numberOf(x.a.at("value")) / 100); x.c.sound = true; } } },
        { "resetTimbre", { [](const Json& s, const Json& a) {
                const Json& group = field(a, "group");
                if (!group.is_string() || !isTimbreGroup(group)) return false;
                const Json& timbre = s.at("track").at("timbre");
                return timbre.contains(group.get<std::string>()) && timbre.at(group.get<std::string>()).is_object() && !timbre.at(group.get<std::string>()).empty(); },
            [](Step& x) { x.t()["timbre"].erase(x.a.at("group").get<std::string>()); x.c.sound = true; } } },
        { "setLeslie", { [](const Json& s, const Json& a) { return organShown(s) && oneOf(field(a, "mode"), music().at("organ").at("leslieModes")); },
                         [](Step& x) { x.s["organ"]["leslie"] = x.a.at("mode"); },
                         [](const Json& s, const Json& a) { return a.at("mode") == s.at("organ").at("leslie"); } } }, // organ-panel.js 51-52: the knob shows the mode's place
        { "setOrganDrive", { [](const Json& s, const Json& a) { return organShown(s) && (isNullField(a, "value") || isInt(field(a, "value"), 0, 100)); },
            [](Step& x) {
                if (!x.a.at("value").is_null()) { x.s["organ"]["drive"] = num(numberOf(x.a.at("value")) / 100); return; }
                // a double click: first the knob's own (knob.js 103-107: set(min), reported only as a change), then the panel's (organ-panel.js 41-44)
                const Json& drive = x.s.at("organ").at("drive");
                const Json variant = detail::completeVoices(x.t().at("voices")).at("chords").at("variant");
                if (detail::jsRound((drive.is_null() ? detail::presetDrive(variant) : numberOf(drive)) * 100) != 0) { x.s["organ"]["drive"] = 0; x.renderOrgan(); }
                x.s["organ"]["drive"] = nullptr;
            } } },
        // the amps (amp-panel.js, PROTOKOLL.md section 3): a layer's preset ("off" or one of its kind), only while its voice is one an amp plays on;
        // a knob (gain, tone; mix only the bass's) 0..100
        { "setAmp", { [](const Json& s, const Json& a) { const Json& layer = field(a, "layer");
                          return oneOf(layer, detail::ampLayers()) && detail::playsAmp(s.at("track").at("voices"), layer.get<std::string>()) && oneOf(field(a, "preset"), detail::ampChoices(layer.get<std::string>())); },
                      [](Step& x) {
                          Json& l = x.s["amps"][x.a.at("layer").get<std::string>()];
                          // over the style's choice or an earlier hand choice, or not what the style has for the instrument now: marked, so the next song keeps it (it may be what
                          // the style has for the instrument of another way of playing)
                          const bool styles = l.contains("auto") || l.contains("nam")
                                              || detail::styleAmps(x.s.at("style").get<std::string>(), x.t().at("voices")).at(x.a.at("layer").get<std::string>()).at("preset") != x.a.at("preset");
                          l["preset"] = x.a.at("preset");
                          x.putNam(x.a.at("layer").get<std::string>(), nullptr, nullptr);
                          if (styles) l["auto"] = false; else l.erase("auto");
                      },
                      [](const Json& s, const Json& a) { const Json* amps = detail::member(s, "amps"); const Json* l = amps ? detail::member(*amps, a.at("layer").get<std::string>()) : nullptr;
                          return l != nullptr && detail::orNull(detail::member(*l, "preset")) == a.at("preset") && detail::member(*l, "nam") == nullptr; } } },
        // NAM profiles (docs/superpowers/specs/2026-12-18-nam-sammlung-design.md): the shell owns the collection (a folder) and hands its entries after every
        // reading (setNamLibrary, held, not stored); addNam chooses a playable entry for a layer and keeps its origin in nam.json (once); setAmpNam chooses
        // one. A chosen profile the collection no longer has stays chosen (derived().ampMissing; the engine plays the preset). The preset stays beside it.
        { "setNamLibrary", { [](const Json&, const Json& a) {
                                 const Json& entries = field(a, "entries");
                                 if (!entries.is_array() || entries.size() > 5000) return false;
                                 const auto text = [](const Json& e, const char* k, size_t most) { const Json& v = field(e, k); return v.is_string() && v.get<std::string>().size() <= most; };
                                 return std::all_of(entries.begin(), entries.end(), [&](const Json& e) {
                                     const Json& sound = field(e, "sound"); // what the shell measured (Engine::namSound), as three numbers; missing: unknown
                                     return e.is_object() && text(e, "path", 2000) && text(e, "name", detail::NAM_NAME_LIMIT) && text(e, "group", 2000) && text(e, "arch", 100) && field(e, "playable").is_boolean()
                                            && detail::namIdText(field(e, "id"))
                                            && (sound.is_null() || (sound.is_array() && sound.size() == 3 && std::all_of(sound.begin(), sound.end(), [](const Json& n) { return n.is_number(); })));
                                 }); },
                             [](Step& x) {
                                 const auto playing = [](const Json& list) { std::set<std::string> ids; for (const Json& e : list) if (e.at("playable") == true) ids.insert(e.at("id").get<std::string>()); return ids; };
                                 Json entries = Json::array();
                                 for (const Json& e : x.a.at("entries")) {
                                     entries.push_back({ { "path", e.at("path") }, { "id", e.at("id") }, { "name", e.at("name") }, { "group", e.at("group") }, { "arch", e.at("arch") }, { "playable", e.at("playable") } });
                                     if (field(e, "sound").is_array()) entries.back()["sound"] = e.at("sound");
                                 }
                                 if (playing(entries) != playing(x.library)) x.c.sound = true; // the shell hands the player the models anew (or none)
                                 const bool first = playing(x.library).empty() && !playing(entries).empty();
                                 x.library = std::move(entries);
                                 if (first) { x.pickAmps(true); x.c.sound = true; } // the collection is there (the app's start): the automatic layers without a profile roll
                             } } },
        { "addNam", { [](const Json& s, const Json& a) {
                          const Json& layer = field(a, "layer"), & origin = field(a, "origin");
                          return detail::namIdText(field(a, "id")) && (origin.is_null() || origin.is_object()) && (field(a, "tags").is_null() || field(a, "tags").is_array())
                                 && (layer.is_null() || (oneOf(layer, detail::ampLayers()) && detail::playsAmp(s.at("track").at("voices"), layer.get<std::string>()))); },
                      [](Step& x) {
                          const std::string id = x.a.at("id").get<std::string>();
                          const Json* entry = detail::playableNam(x.library, id);
                          if (entry == nullptr) return;
                          if (const Json* origin = detail::member(x.a, "origin"); origin != nullptr && origin->is_object()) {
                              auto known = std::find_if(x.nams.begin(), x.nams.end(), [&](const Json& e) { return e.value("id", "") == id; });
                              if (known == x.nams.end() || !known->contains("origin")) { // texts and numbers, short; an origin stays
                                  Json kept = Json::object();
                                  for (auto it = origin->begin(); it != origin->end() && kept.size() < 12; ++it)
                                      if ((it.value().is_string() && it.value().get<std::string>().size() <= 500) || it.value().is_number()) kept[it.key()] = it.value();
                                  if (known == x.nams.end()) x.nams.push_back({ { "id", id }, { "origin", std::move(kept) } });
                                  else (*known)["origin"] = std::move(kept);
                                  x.writeNams();
                              }
                          }
                          if (const Json* tags = detail::member(x.a, "tags"); tags != nullptr) { // a proposal (TONE3000's tags, the name): only for a profile without tags
                              const Json known = detail::knownNamTags(*tags);
                              auto e = std::find_if(x.nams.begin(), x.nams.end(), [&](const Json& n) { return n.value("id", "") == id; });
                              if (!known.empty() && (e == x.nams.end() || detail::orNull(detail::member(*e, "tags")).empty())) {
                                  if (e == x.nams.end()) x.nams.push_back({ { "id", id }, { "tags", known } });
                                  else (*e)["tags"] = known;
                                  x.writeNams();
                              }
                          }
                          if (const Json* layer = detail::member(x.a, "layer"); layer != nullptr && layer->is_string()) {
                              x.putNam(layer->get<std::string>(), id, entry->at("name"));
                              x.s["amps"][layer->get<std::string>()].erase("auto"); // a hand choice
                          }
                      } } },
        // a profile's sound tags (docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md): known ones, in the list's order, per id (they stay when the file moves)
        { "setNamTags", { [](const Json&, const Json& a) {
                              const Json& tags = field(a, "tags");
                              return detail::namIdText(field(a, "id")) && tags.is_array() && std::all_of(tags.begin(), tags.end(), [](const Json& t) { return t.is_string(); }); },
                          [](Step& x) {
                              const std::string id = x.a.at("id").get<std::string>();
                              auto e = std::find_if(x.nams.begin(), x.nams.end(), [&](const Json& n) { return n.value("id", "") == id; });
                              const bool listed = std::any_of(x.library.begin(), x.library.end(), [&](const Json& n) { return n.value("id", "") == id; });
                              if (e == x.nams.end() && !listed) return;
                              if (e == x.nams.end()) e = x.nams.insert(x.nams.end(), Json::object({ { "id", id } }));
                              (*e)["tags"] = detail::knownNamTags(x.a.at("tags"));
                              x.writeNams();
                          } } },
        // the app-wide NAM settings: the A2 quality by default, the automatic choice, the sound sample; one or more at once
        { "setNamSettings", { [](const Json&, const Json& a) {
                                  const Json &quality = field(a, "quality"), &automatic = field(a, "auto"), &probe = field(a, "probe");
                                  if (quality.is_null() && automatic.is_null() && probe.is_null()) return false;
                                  return (quality.is_null() || quality == "lite" || quality == "full") && (automatic.is_null() || automatic.is_boolean())
                                         && (probe.is_null() || (probe.is_string() && namProbes().contains(probe.get<std::string>()))); },
                              [](Step& x) {
                                  for (const char* k : { "quality", "auto", "probe" })
                                      if (const Json* v = detail::member(x.a, k); v != nullptr && !v->is_null()) x.namSettings[k] = *v;
                                  x.writeNams();
                              } } },
        { "setAmpNam", { [](const Json& s, const Json& a) { const Json& layer = field(a, "layer"), & id = field(a, "id");
                             return oneOf(layer, detail::ampLayers()) && detail::playsAmp(s.at("track").at("voices"), layer.get<std::string>()) && id.is_string(); },
                         [](Step& x) {
                             // any profile on any layer: what it was loaded for does not count
                             const Json* e = detail::playableNam(x.library, x.a.at("id").get<std::string>());
                             if (e == nullptr) return;
                             x.putNam(x.a.at("layer").get<std::string>(), x.a.at("id"), e->at("name"));
                             x.s["amps"][x.a.at("layer").get<std::string>()].erase("auto"); // a hand choice
                         },
                         [](const Json& s, const Json& a) { const Json* amps = detail::member(s, "amps"); const Json* l = amps ? detail::member(*amps, a.at("layer").get<std::string>()) : nullptr;
                             // the profile the style rolled, chosen by hand: no longer the style's (it loses `auto`)
                             return l != nullptr && detail::orNull(detail::member(*l, "nam")) == a.at("id") && detail::orNull(detail::member(*l, "auto")) != true; } } },
        // the size an A2 model plays at: full (about 3.5 times the time) or the small one (the default, Lite); kept per layer, for any model
        { "setAmpQuality", { [](const Json& s, const Json& a) { const Json& layer = field(a, "layer");
                                 return oneOf(layer, detail::ampLayers()) && detail::playsAmp(s.at("track").at("voices"), layer.get<std::string>()) && a.contains("full")
                                        && (field(a, "full").is_boolean() || field(a, "full").is_null()); },
                             // three states: Full, Lite, or none of its own (null: the settings' default)
                             [](Step& x) { Json& l = x.s["amps"][x.a.at("layer").get<std::string>()]; if (x.a.at("full").is_null()) l.erase("full"); else l["full"] = x.a.at("full"); },
                             [](const Json& s, const Json& a) { const Json* amps = detail::member(s, "amps"); const Json* l = amps ? detail::member(*amps, a.at("layer").get<std::string>()) : nullptr;
                                 return l != nullptr && detail::orNull(detail::member(*l, "full")) == a.at("full"); } } },
        // the rhythm guitar once, or twice, one left and one right: the field is there only while it is doubled
        { "setAmpDouble", { [](const Json& s, const Json& a) { return field(a, "layer") == "chords" && field(a, "double").is_boolean() && sampledGuitar(s.at("track").at("voices")); },
                            [](Step& x) { Json& l = x.s["amps"]["chords"]; if (x.a.at("double") == true) l["double"] = true; else l.erase("double"); },
                            [](const Json& s, const Json& a) { return doubled(s) == a.at("double"); } } },
        { "setAmpKnob", { [](const Json& s, const Json& a) { const Json& layer = field(a, "layer"), & knob = field(a, "knob");
                              return oneOf(layer, detail::ampLayers()) && detail::playsAmp(s.at("track").at("voices"), layer.get<std::string>())
                                     && (oneOf(knob, std::vector<std::string> { "gain", "tone", "bass", "mid" }) || (knob == "mix" && layer == "bass")) && isInt(field(a, "value"), 0, 100); },
                          [](Step& x) { x.s["amps"][x.a.at("layer").get<std::string>()][x.a.at("knob").get<std::string>()] = num(numberOf(x.a.at("value")) / 100); },
                          [](const Json& s, const Json& a) { const Json* amps = detail::member(s, "amps"); const Json* l = amps ? detail::member(*amps, a.at("layer").get<std::string>()) : nullptr;
                              const Json* v = l ? detail::member(*l, a.at("knob").get<std::string>()) : nullptr;
                              return v != nullptr && v->is_number() && detail::jsRound(v->get<double>() * 100) == numberOf(a.at("value")); } } },
        // The Model D synth (Task 4): a preset (the factory's or the user's) brings all its values; one value at a time, checked against sound.json synth.values;
        // the preset back, as it is now (refused when the app no longer has it). Only a layer that has a synth (setVoice gave it one).
        { "setSynthPreset", { [](const Json&, const Json& a) { return oneOf(field(a, "layer"), synthLayers()) && field(a, "id").is_string() && (field(a, "source") == "factory" || field(a, "source") == "user"); },
                              [](Step& x) {
                                  const Json* p = synthPresetOf(x.synthUser, x.a.at("id"), x.a.at("source"));
                                  if (p == nullptr) return;
                                  Json& l = x.s["synths"][x.a.at("layer").get<std::string>()];
                                  l["values"] = p->at("values");
                                  l["preset"] = Json::object({ { "id", p->at("id") }, { "source", x.a.at("source") }, { "name", p->at("name") } });
                                  handChoice(l);
                              } } },
        { "setSynthValue", { [](const Json& s, const Json& a) {
                                 const Json& layer = field(a, "layer"), &key = field(a, "key");
                                 const Json* synths = detail::member(s, "synths");
                                 return oneOf(layer, synthLayers()) && hasSynthValues(s, layer) && key.is_string() && detail::validSynthValue(key.get<std::string>(), field(a, "value")); },
                             [](Step& x) {
                                 Json& l = x.s["synths"][x.a.at("layer").get<std::string>()];
                                 l["values"][x.a.at("key").get<std::string>()] = x.a.at("value");
                                 handChoice(l); // a value turned on a synth the style chose: the user's now, kept over new variants
                             } } },
        { "resetSynth", { [](const Json& s, const Json& a) { return oneOf(field(a, "layer"), synthLayers()) && hasSynthValues(s, field(a, "layer")); },
                          [](Step& x) {
                              Json& l = x.s["synths"][x.a.at("layer").get<std::string>()];
                              const Json& preset = detail::orNull(detail::member(l, "preset"));
                              const Json* p = preset.is_object() ? synthPresetOf(x.synthUser, detail::orNull(detail::member(preset, "id")), detail::orNull(detail::member(preset, "source"))) : nullptr;
                              if (p == nullptr) return;
                              l["values"] = p->at("values");
                              handChoice(l);
                          } } },
        // The user's synth presets (Task 5), app-wide in synth.json: saved from a layer's values under a name (new, or over one of the user's own: songs keep their
        // copy), renamed, deleted. A name is trimmed and 1 to 40 characters long. The saved preset becomes the layer's.
        { "saveSynthPreset", { [](const Json& s, const Json& a) {
                                   return oneOf(field(a, "layer"), synthLayers()) && hasSynthValues(s, field(a, "layer"))
                                       && synthName(field(a, "name")).has_value() && (field(a, "id").is_null() || field(a, "id").is_string()); },
                               [](Step& x) {
                                   const std::string layer = x.a.at("layer").get<std::string>(), name = *synthName(x.a.at("name"));
                                   Json& l = x.s["synths"][layer];
                                   Json id = field(x.a, "id");
                                   if (id.is_string()) {
                                       const auto at = std::find_if(x.synthUser.begin(), x.synthUser.end(), [&](const Json& p) { return p.at("id") == id; });
                                       if (at == x.synthUser.end()) return;
                                       (*at)["name"] = name;
                                       (*at)["values"] = l.at("values");
                                   } else {
                                       id = "u" + std::to_string(x.synthNext++);
                                       x.synthUser.push_back(Json::object({ { "id", id }, { "kind", layer }, { "name", name }, { "values", l.at("values") } }));
                                   }
                                   l["preset"] = Json::object({ { "id", id }, { "source", "user" }, { "name", name } });
                                   handChoice(l);
                                   x.writeSynths();
                               } } },
        { "renameSynthPreset", { [](const Json&, const Json& a) { return field(a, "id").is_string() && synthName(field(a, "name")).has_value(); },
                                 [](Step& x) {
                                     const auto at = std::find_if(x.synthUser.begin(), x.synthUser.end(), [&](const Json& p) { return p.at("id") == x.a.at("id"); });
                                     if (at == x.synthUser.end()) return;
                                     const std::string name = *synthName(x.a.at("name"));
                                     (*at)["name"] = name;
                                     if (x.s.contains("synths")) // the layers that show it
                                         for (auto it = x.s["synths"].begin(); it != x.s["synths"].end(); ++it) {
                                             Json& l = it.value();
                                             if (l.contains("preset") && l["preset"].value("source", "") == "user" && Json(l["preset"].value("id", "")) == x.a.at("id")) l["preset"]["name"] = name;
                                         }
                                     x.writeSynths();
                                 } } },
        { "deleteSynthPreset", { [](const Json&, const Json& a) { return field(a, "id").is_string(); },
                                 [](Step& x) {
                                     const auto at = std::find_if(x.synthUser.begin(), x.synthUser.end(), [&](const Json& p) { return p.at("id") == x.a.at("id"); });
                                     if (at == x.synthUser.end()) return;
                                     x.synthUser.erase(at);
                                     x.writeSynths();
                                 } } },
        // the audition's fine values (PROTOKOLL.md section 3; the web's render-harness.html, which hands them to its instruments): held beside the state for the app's
        // run, never stored; a value is held to its table's min and max as tunedValue holds it
        { "setTunable", { [](const Json&, const Json& a) {
                const Json* spec = tunableSpec(field(a, "key"), field(a, "name"));
                return spec != nullptr && isTunableValue(*spec, field(a, "value")); },
            [](Step& x) {
                const Json& spec = *tunableSpec(x.a.at("key"), x.a.at("name"));
                x.tuned[x.a.at("key").get<std::string>()][x.a.at("name").get<std::string>()] = num(std::clamp(numberOf(x.a.at("value")), numberOf(spec.at("min")), numberOf(spec.at("max"))));
                x.c.sound = true;
            } } },
        { "resetTunables", { [](const Json&, const Json&) { return true; }, [](Step& x) { x.tuned = Json::object(); x.c.sound = true; } } },
    };
    return table;
}

// ---------- the profile window (profiles.js) and the last session (app.js); session-reference.mjs at the tag web-final names their lines ----------

// a message is the web's translation key with its parameters (PROTOKOLL.md section 3)
Json msg(const std::string& key, Json params = Json::object()) { return Json::object({ { "key", key }, { "params", std::move(params) } }); }
Json count(const std::string& key, double n, Json params = Json::object()) { params["n"] = num(n); return msg(n == 1 ? key + ".one" : key, std::move(params)); } // profile-parts-picker.js 17
Json errorsOf(const Json& errors) { // profiles.js 151
    Json out = Json::array();
    for (const Json& e : errors) out.push_back(msg("err." + e.at("code").get<std::string>(), e.at("params")));
    return out;
}
std::string wanted(const Json& name) { return detail::jsTrim(detail::jsSlice(detail::jsTrim(name.get<std::string>()), detail::NAME_LIMIT)); } // profiles.js 24
constexpr double MAX_INT = 9007199254740991.0; // Number.MAX_SAFE_INTEGER

// profiles.js 136-141 (`selected`): the kind of the selected row; an own entry with its node and the id of its folder (null: the top level); a vanished one is the session
struct Chosen { std::string kind, styleId; Json node, parentId; };
Chosen chosen(const Json& s, const Json& tree) {
    const std::string selection = s.at("profiles").at("selection");
    if (selection == "session" || selection == "mine") return { selection, "", Json(), Json() };
    if (selection == "factory") return { "factory-folder", "", Json(), Json() };
    if (selection.rfind("factory:", 0) == 0) return { "factory", selection.substr(8), Json(), Json() };
    const Json f = detail::find(tree, Json(selection));
    if (f.is_null()) return { "session", "", Json(), Json() };
    return { f.at("node").at("type").get<std::string>(), "", f.at("node"), f.at("parent").is_null() ? Json() : f.at("parent").at("id") };
}
bool isOpen(const Json& open, const Json& key) { return std::find(open.begin(), open.end(), key) != open.end(); }
Json opened(Json open, const Json& key) { if (!isOpen(open, key)) open.push_back(key); return open; } // a Set's add in the web: a key it has keeps its place
// profiles.js 144-148 (`select`): the row is selected, "mine" and every folder above it open
void selectRow(Json& win, const Json& tree, const Json& id) {
    win["selection"] = id;
    win["open"] = opened(win.at("open"), Json("mine"));
    for (Json f = detail::find(tree, id); !f.is_null() && !f.at("parent").is_null(); f = detail::find(tree, f.at("parent").at("id"))) win["open"] = opened(win.at("open"), f.at("parent").at("id"));
}
// profiles.js 371-386: the visible rows of the tree view and whether they open (their order does not count here: only which are visible)
std::vector<std::pair<Json, bool>> rows(const Json& s, const Json& tree) {
    const Json& open = s.at("profiles").at("open");
    std::vector<std::pair<Json, bool>> out { { "session", false }, { "factory", true } };
    if (isOpen(open, "factory")) for (const Json& f : detail::factoryProfiles()) out.emplace_back(f.at("key"), false);
    out.emplace_back("mine", true);
    const std::function<void(const Json&)> walk = [&](const Json& items) {
        for (const Json& n : items) {
            const bool folder = n.at("type") == "folder";
            out.emplace_back(n.at("id"), folder);
            if (folder && isOpen(open, n.at("id"))) walk(n.at("items"));
        }
    };
    if (isOpen(open, "mine")) walk(tree.at("items"));
    return out;
}
void idsOf(const Json& items, std::set<std::string>& out) { for (const Json& n : items) { out.insert(n.at("id").get<std::string>()); if (n.at("type") == "folder") idsOf(n.at("items"), out); } }
std::set<std::string> idsOf(const Json& tree) { std::set<std::string> out; idsOf(tree.at("items"), out); return out; }
// what the window's fields can send (PROTOKOLL.md section 1): a name of the input (maxLength 60, no line breaks), a new id, the checked parts in their order
bool isName(const Json& v) { return v.is_string() && detail::utf16Length(v.get_ref<const std::string&>()) <= detail::NAME_LIMIT && v.get_ref<const std::string&>().find_first_of("\n\r") == std::string::npos; }
bool isNewId(const Json& v, const std::set<std::string>& used) { return v.is_string() && !v.get_ref<const std::string&>().empty() && !detail::isReservedId(v.get_ref<const std::string&>()) && !used.count(v.get_ref<const std::string&>()); }
bool isIdList(const Json& v, const std::set<std::string>& used) {
    if (!v.is_array() || v.size() > detail::NODE_LIMIT) return false;
    std::set<std::string> seen;
    for (const Json& id : v) if (!isNewId(id, used) || !seen.insert(id.get<std::string>()).second) return false;
    return true;
}
bool isPartList(const Json& v, const Json& s) { // profiles.js 440-442: without a form its box is disabled
    if (!v.is_array()) return false;
    const Json ids = detail::PART_IDS();
    std::ptrdiff_t last = -1;
    for (const Json& id : v) {
        const std::ptrdiff_t at = std::find(ids.begin(), ids.end(), id) - ids.begin();
        if (!id.is_string() || at == static_cast<std::ptrdiff_t>(ids.size()) || at <= last) return false;
        last = at;
    }
    return hasForm(s.at("track")) || std::find(v.begin(), v.end(), Json("form")) == v.end();
}
bool isFolderId(const Json& v, const Json& tree) { if (!v.is_string()) return false; const Json f = detail::find(tree, v); return !f.is_null() && f.at("node").at("type") == "folder"; }
bool isPlaying(const Json& v) { return v.is_object() && isInt(field(v, "bar"), 0, MAX_INT) && isInt(field(v, "at"), 0, MAX_INT); }
double loopBars(const Json& s) { const Json* f = formNow(s); return f != nullptr ? detail::formLengthOf(*f) : numberOf(s.at("track").at("length")); } // position.js 12
// profile-session.js writeSession with its saveMix; the state keeps tempoRef as null where the web deletes it
void writeSession(Json& s, const Json& session, Storage& storage) {
    detail::writeSession(s, session);
    if (!s.contains("tempoRef")) s["tempoRef"] = nullptr;
    saveMix(storage, s);
}
// after a profile or the last session: the form and the harmony brought together keep the parts' progressions as stored, else the parts follow the rule where the
// profile brought one of them or the form changed (a rhythm part of another length rolls it again); one that brings neither leaves the parts (`before`: the form before)
void assignStored(Json& s, const Json& parts, const Json& before) {
    const Json* form = detail::member(parts, "form");
    const bool harmony = detail::member(parts, "harmony") != nullptr;
    if (harmony || form != nullptr || s.at("track").value("form", Json()) != before) assignProgressions(s, harmony && form != nullptr && detail::member(*form, "form") != nullptr);
}
// app.js 154-155: what stop() remembers while playing, the session at the bar it plays in its loop
void remember(Step& x, const Json& playing) {
    x.last = detail::saveLast(x.pending, detail::readSession(x.s), num(std::fmod(numberOf(playing.at("bar")), loopBars(x.s))), playing.at("at"));
}
// profiles.js 157-167. The tree's write is held with the action's others (Step::pending): if it fails, Session::apply takes nothing of the action but the message
// (Review Focus 3, PROTOKOLL.md section 3). `openNext`: the open folders importRaw sets before its commit (351).
void commit(Step& x, Json next, const Json& selectId, const Json& texts, bool undoable, const Json* openNext = nullptr) {
    Json& win = x.win();
    Json message = Json::array();
    for (const Json& t : texts) if (!t.is_null()) message.push_back(t); // filter(Boolean)
    x.newUndo = undoable ? Json::object({ { "tree", x.tree }, { "selection", win.at("selection") }, { "message", message } }) : Json();
    if (openNext != nullptr) win["open"] = *openNext;
    if (!selectId.is_null()) selectRow(win, next, selectId);
    win["message"] = message;
    detail::saveTree(x.pending, next);
    x.newTree = std::move(next);
}
void say(Step& x, Json message) { x.win()["message"] = std::move(message); }
// profiles.js 215-218
void nameRefused(Step& x, const std::string& code, const Json& value) {
    say(x, Json::array({ msg("ui.profileErr." + (code == "nameTaken" ? std::string("nameTakenHere") : code), Json::object({ { "name", wanted(value) } })) }));
}
detail::MakeId given(const Json& id) { return [id] { return id.get<std::string>(); }; } // the id the action brings
struct OutOfIds {}; // the action brings fewer ids than the import makes nodes
// The user's decision of 2026-11-22 ("Die app soll melden wenn das Profil Aus einer neueren version stammt."), against the web: a file of a version above the one the app
// writes for its format is read as far as its fields are known, as the web reads it, and the import names that version. `text` is a file that parseFile took.
Json newerVersion(const Json& text) {
    const Json raw = detail::parsedText(text.get<std::string>());
    const Json formats = detail::FORMATS();
    const Json& writes = detail::orNull(detail::member(raw, "format")) == formats.at("FORMAT_FOLDER") ? formats.at("FOLDER_VERSION") : formats.at("PROFILE_VERSION");
    const Json* version = detail::member(raw, "version");
    if (version == nullptr || !version->is_number() || !(version->get<double>() > writes.get<double>())) return Json();
    return msg("ui.profileNewerVersion", Json::object({ { "version", *version } }));
}
// the text the constructor read of session.json, for loadLast of profiles.h
struct Texts : Storage {
    std::map<std::string, std::optional<std::string>> files;
    std::optional<std::string> read(const std::string& name) override { const auto it = files.find(name); return it == files.end() ? std::nullopt : it->second; }
    bool write(const std::string&, const std::string&) override { return false; }
};

// valid: for a step built on the state; run: false for an action that turns out not valid on the way (nothing has changed then)
struct ProfileHandler {
    std::function<bool(const Step&)> valid;
    std::function<bool(Step&)> run;
};
bool kindIs(const Step& x, std::initializer_list<const char*> kinds) { const std::string kind = chosen(x.s, x.tree).kind; return std::any_of(kinds.begin(), kinds.end(), [&](const char* k) { return kind == k; }); }

// What of the state is no part of the song's steps: the profile window, what "Weiterwürfeln" leaves out and the notices of the moment. Undo leaves the first two and
// clears the notices.
Json songOf(Json s) {
    s.erase("profiles");
    s.erase("rollOn");
    s["errors"] = Json::array();
    for (const char* moment : { "resumed", "legacy", "notice" }) s[moment] = nullptr;
    s["rollNote"] = false;
    return s;
}
// Whether two states are the same song and mixer: which part is selected and what the start page has touched is no change to take back
bool sameSong(const Json& a, const Json& b) {
    for (const auto& [name, value] : a.items())
        if (name != "selectedPart" && name != "touched" && name != "refusals" && detail::orNull(detail::member(b, name)) != value) return false;
    return a.size() == b.size();
}
// undo and redo: a kept song in place of the one that is, the way a loaded profile comes (applyLive); the mixer is stored as setLevel stores it
void giveBack(Step& x, const Json& song) {
    const Json now = x.s;
    x.s = song;
    for (const char* field : { "profiles", "refusals", "rollOn" }) if (now.contains(field)) x.s[field] = now.at(field);
    // what "Weiterwürfeln" keeps beside the state: a switch taken back is no longer the hand's, one brought again is; and its arrow swaps with the song that was here
    for (const std::string& layer : layerIds()) {
        const bool on = truthy(x.t().at("layers").at(layer));
        if (on == truthy(now.at("track").at("layers").at(layer))) continue;
        if (on != truthy(styleLayers(x.s.at("style")).at(layer))) x.byHandOn[layer] = on; else x.byHandOn.erase(layer);
    }
    if (!x.before.is_null() && sameSong(songOf(x.before), song)) x.before = now;
    if (x.s.contains("synths")) // a preset of the user's under the name the list gives it now
        for (Json& l : x.s["synths"])
            for (const Json& p : x.synthUser)
                if (l.contains("preset") && l["preset"].is_object() && l["preset"].value("source", "") == "user" && l["preset"].value("id", "") == p.value("id", "")) l["preset"]["name"] = p.at("name");
    if (x.s.at("mix") != now.at("mix") || x.s.at("pan") != now.at("pan")) saveMix(x.pending, x.s);
    x.c.mix = true;
    x.applyLive(true, true);
}
// The control an action moves, for the drags that are one step: empty for every other action. Letting go of the structure's knob belongs to its drag.
std::string controlOf(const Json& a) {
    const std::string name = a.at("action").get<std::string>();
    if (name == "releaseStructure") return "setFormFeel/structure";
    static const std::set<std::string> moved { "setTempo", "setLevel", "setPan", "setTimbre", "setAmpKnob", "setRhythmKnob", "setFormFeel", "setOrganDrive", "setLeslie", "setSynthValue", "editPart" };
    if (!moved.count(name)) return "";
    if (name == "setSynthValue" && (a.at("key") == "kbd1" || a.at("key") == "kbd2")) return "setSynthValue/kbd"; // one choice of the synth window, two switches of the synth
    std::string control = name;
    for (const char* f : { "channel", "layer", "group", "field", "knob", "key" }) if (a.contains(f) && a.at(f).is_string()) control += "/" + a.at(f).get<std::string>();
    return name == "editPart" && control != "editPart/level" && control != "editPart/density" ? "" : control;
}

const std::map<std::string, ProfileHandler>& profileHandlers() {
    static const std::map<std::string, ProfileHandler> table {
        // profiles.js 52 (onSelect) and 371-386: a click, Enter or Space on a visible row
        { "profileSelect", { [](const Step& x) {
                                 const Json& key = field(x.a, "key");
                                 const auto all = rows(x.s, x.tree);
                                 return key.is_string() && std::any_of(all.begin(), all.end(), [&](const auto& r) { return r.first == key; }); },
                             [](Step& x) { x.win()["selection"] = x.a.at("key"); say(x, x.undo.is_null() ? Json() : x.undo.at("message")); return true; } } },
        // 53-57 (onToggle): the twisty, ArrowRight on a closed row, ArrowLeft on an open one
        { "profileToggle", { [](const Step& x) {
                                 const Json& key = field(x.a, "key");
                                 const auto all = rows(x.s, x.tree);
                                 return key.is_string() && std::any_of(all.begin(), all.end(), [&](const auto& r) { return r.first == key && r.second; }); },
                             [](Step& x) {
                                 Json& open = x.win()["open"];
                                 const auto at = std::find(open.begin(), open.end(), x.a.at("key"));
                                 if (at != open.end()) open.erase(at); else open.push_back(x.a.at("key"));
                                 return true; } } },
        // profile-drag.js with profiles.js 250-251: a drag begins on an own entry (canDrag) and ends (null) with a drop, Escape or a cancel; profiles() names the rows it may be
        // dropped on (the drop itself is moveNode). It changes nothing but the window
        { "profileDrag", { [](const Step& x) { const Json& key = field(x.a, "key"); return isNullField(x.a, "key") || (key.is_string() && !detail::find(x.tree, key).is_null()); },
                           [](Step& x) { x.win()["drag"] = x.a.at("key"); return true; } } },
        // 175-185: the session box stands only for the session (410); the folder select is listFolders, '' the top level
        { "saveProfile", { [](const Step& x) {
                               return kindIs(x, { "session" }) && isName(field(x.a, "name")) && (isNullField(x.a, "folder") || isFolderId(field(x.a, "folder"), x.tree))
                                      && isPartList(field(x.a, "parts"), x.s) && isNewId(field(x.a, "id"), idsOf(x.tree)); },
                           [](Step& x) {
                               if (x.a.at("parts").empty()) { say(x, Json::array({ msg("ui.profileNeedParts") })); return true; }
                               const Json r = detail::addProfile(x.tree, x.a.at("folder"), x.a.at("name"), detail::captureParts(detail::readSession(x.s), x.a.at("parts")), given(x.a.at("id")));
                               if (r.at("ok") != true) { say(x, Json::array({ msg("ui.profileErr." + r.at("code").get<std::string>(), Json::object({ { "name", wanted(x.a.at("name")) } })) })); return true; }
                               commit(x, r.at("tree"), r.at("id"), Json::array({ msg("ui.profileSaved", Json::object({ { "name", r.at("name") } })) }), false);
                               return true; } } },
        // 202-209: the overwrite button stands only for an own profile (413)
        { "overwriteProfile", { [](const Step& x) { return kindIs(x, { "profile" }) && isPartList(field(x.a, "parts"), x.s); },
                                [](Step& x) {
                                    if (x.a.at("parts").empty()) { say(x, Json::array({ msg("ui.profileNeedParts") })); return true; }
                                    const Json node = chosen(x.s, x.tree).node;
                                    const Json r = detail::overwriteParts(x.tree, node.at("id"), detail::captureParts(detail::readSession(x.s), x.a.at("parts")));
                                    if (r.at("ok") != true) { say(x, Json::array({ msg("ui.profileErr." + r.at("code").get<std::string>()) })); return true; }
                                    commit(x, r.at("tree"), r.at("id"), Json::array({ msg("ui.profileOverwritten", Json::object({ { "name", node.at("name") } })) }), true);
                                    return true; } } },
        // 220-224 (doRename): rename stands for an own entry (416)
        { "renameNode", { [](const Step& x) { return kindIs(x, { "profile", "folder" }) && isName(field(x.a, "name")); },
                          [](Step& x) {
                              const Json r = detail::renameNode(x.tree, chosen(x.s, x.tree).node.at("id"), x.a.at("name"));
                              if (r.at("ok") != true) { nameRefused(x, r.at("code").get<std::string>(), x.a.at("name")); return true; }
                              commit(x, r.at("tree"), r.at("id"), Json::array({ msg("ui.profileRenamed", Json::object({ { "name", r.at("name") } })) }), false);
                              return true; } } },
        // 226-231 (doSubfolder): the button stands for a folder and for "mine" (415)
        { "addFolder", { [](const Step& x) { return kindIs(x, { "folder", "mine" }) && isName(field(x.a, "name")) && isNewId(field(x.a, "id"), idsOf(x.tree)); },
                         [](Step& x) {
                             const Chosen c = chosen(x.s, x.tree);
                             const Json r = detail::addFolder(x.tree, c.kind == "mine" ? Json() : c.node.at("id"), x.a.at("name"), given(x.a.at("id")));
                             if (r.at("ok") != true) { nameRefused(x, r.at("code").get<std::string>(), x.a.at("name")); return true; }
                             commit(x, r.at("tree"), r.at("id"), Json::array({ msg("ui.profileFolderAdded", Json::object({ { "name", r.at("name") } })) }), false);
                             return true; } } },
        // 236-243 (move), from the move form (the selected entry, a target of `targets`) and from a drag (246-254: any own row onto "mine" or an own folder that is not its
        // own and canMove): both are the targets of moveTargets but the entry's folder. shortcut: any own entry, also one whose row is hidden (a drag needs it visible,
        // the form needs it selected), upgrade: if a shell can send a move for a row it does not show
        { "moveNode", { [](const Step& x) {
                            const Json& id = field(x.a, "id");
                            const Json f = id.is_string() ? detail::find(x.tree, id) : Json();
                            if (f.is_null() || !x.a.contains("target") || !(x.a.at("target").is_null() || x.a.at("target").is_string())) return false;
                            const Json& target = x.a.at("target");
                            if (target == (f.at("parent").is_null() ? Json() : f.at("parent").at("id"))) return false;
                            const Json targets = detail::moveTargets(x.tree, id);
                            return std::any_of(targets.begin(), targets.end(), [&](const Json& t) { return t.at("id") == target; }); },
                        [](Step& x) {
                            const Json node = detail::find(x.tree, x.a.at("id")).at("node");
                            const Json& target = x.a.at("target");
                            const Json where = target.is_null() ? Json() : detail::find(x.tree, target).at("node").at("name");
                            const Json r = detail::moveNode(x.tree, x.a.at("id"), target);
                            if (r.at("ok") != true) { say(x, Json::array({ msg("ui.profileErr." + r.at("code").get<std::string>()) })); return true; }
                            const char* key = r.at("name") == node.at("name") ? "ui.profileMoved" : "ui.profileMovedRenamed";
                            commit(x, r.at("tree"), x.a.at("id"), Json::array({ msg(key, Json::object({ { "name", node.at("name") }, { "folder", where }, { "newName", r.at("name") } })) }), true);
                            return true; } } },
        // 257-261 (remove), after the question of 263-271, which is the page's
        { "deleteNode", { [](const Step& x) { return kindIs(x, { "profile", "folder" }); },
                          [](Step& x) {
                              const Json r = detail::removeNode(x.tree, chosen(x.s, x.tree).node.at("id"));
                              if (r.at("ok") != true) { say(x, Json::array({ msg("ui.profileErr." + r.at("code").get<std::string>()) })); return true; }
                              commit(x, r.at("tree"), r.at("parentId").is_null() ? Json("mine") : r.at("parentId"),
                                     Json::array({ msg("ui.profileDeleted", Json::object({ { "name", r.at("removed").at("name") } })) }), true);
                              return true; } } },
        // 274-287: the load button stands for a factory profile and an own profile (411)
        { "loadProfile", { [](const Step& x) { return kindIs(x, { "factory", "profile" }); },
                           [](Step& x) {
                               const Chosen c = chosen(x.s, x.tree);
                               const Json* style = c.kind == "profile" ? detail::member(c.node.at("parts"), "style") : nullptr;
                               const bool copied = style != nullptr && style->value("factory", false); // a factory profile's copy as it was made (overwriting ends it)
                               if (c.kind == "factory" || copied) {
                                   applyStyle(x.s, copied ? style->at("style").get<std::string>() : c.styleId);
                                   x.pickSynths(); x.pickAmps();
                                   x.applyLive(true, true);
                                   say(x, Json::array({ msg("ui.profileLoaded") }));
                                   return true;
                               }
                               const Json r = detail::applyParts(detail::readSession(x.s), c.node.at("parts"));
                               if (r.at("ok") != true) { say(x, errorsOf(r.at("errors"))); return true; } // all or nothing; no input of the session is known to reach it
                               const Json form = x.t().value("form", Json()), voices = x.t().at("voices");
                               writeSession(x.s, r.at("session"), x.pending);
                               const Json* sound = detail::member(c.node.at("parts"), "sound");
                               if (sound == nullptr || detail::member(*sound, "amps") == nullptr) x.ampFollowsVoice(voices); // the profile's own amps are as they were saved
                               if (detail::member(c.node.at("parts"), "variant") != nullptr && detail::member(c.node.at("parts"), "tempo") == nullptr) followWay(x.s);
                               if (detail::member(c.node.at("parts"), "variant") != nullptr && detail::member(c.node.at("parts"), "voices") == nullptr) x.followVoices();
                               assignStored(x.s, c.node.at("parts"), form);
                               x.restartIfPlaying(false);
                               say(x, Json::array({ msg("ui.profileLoaded") }));
                               return true; } } },
        // 290-295: the copy button stands for a factory profile (412); `name` is t(`style.${styleId}`) of the page
        { "copyFactory", { [](const Step& x) { return kindIs(x, { "factory" }) && isName(field(x.a, "name")) && isNewId(field(x.a, "id"), idsOf(x.tree)); },
                           [](Step& x) {
                               std::vector<std::string> names;
                               for (const Json& n : x.tree.at("items")) names.push_back(n.at("name").get<std::string>());
                               const Json r = detail::addProfile(x.tree, Json(), Json(detail::freeName(names, x.a.at("name").get<std::string>())), detail::factoryParts(chosen(x.s, x.tree).styleId), given(x.a.at("id")));
                               if (r.at("ok") != true) { say(x, Json::array({ msg("ui.profileErr." + r.at("code").get<std::string>()) })); return true; }
                               commit(x, r.at("tree"), r.at("id"), Json::array({ msg("ui.profileSaved", Json::object({ { "name", r.at("name") } })) }), false);
                               return true; } } },
        // 342-368 (importRaw, the text button, the file input): the import box stands for the session, a folder and "mine" (426)
        { "importProfile", { [](const Step& x) {
                                 const Json& from = field(x.a, "from");
                                 const Json& text = field(x.a, "text");
                                 const bool source = (from == "text" && text.is_string()) || (from == "file" && (text.is_string() || isNullField(x.a, "text")) && isInt(field(x.a, "size"), 0, MAX_INT));
                                 return source && kindIs(x, { "session", "folder", "mine" }) && isIdList(field(x.a, "ids"), idsOf(x.tree)); },
                             [](Step& x) {
                                 if (x.a.at("from") == "file" && (numberOf(x.a.at("size")) > detail::FILE_LIMIT || x.a.at("text").is_null())) { // 366-367
                                     say(x, errorsOf(Json::parse(R"([{"code":"badProfile","params":{}}])")));
                                     return true;
                                 }
                                 const Json r = detail::parseFile(x.a.at("text"));
                                 if (r.at("ok") != true) { say(x, errorsOf(r.at("errors"))); return true; }
                                 const Chosen c = chosen(x.s, x.tree);
                                 const Json target = c.kind == "profile" ? c.parentId : c.kind == "folder" ? c.node.at("id") : Json();
                                 const Json& ids = x.a.at("ids");
                                 size_t next = 0;
                                 Json added;
                                 try {
                                     added = detail::importNode(x.tree, target, r.at("node"), [&]() -> std::string { if (next >= ids.size()) throw OutOfIds(); return ids.at(next++).get<std::string>(); });
                                 } catch (const OutOfIds&) { return false; }
                                 if (added.at("ok") != true) { say(x, Json::array({ msg("ui.profileErr." + added.at("code").get<std::string>()) })); return true; }
                                 const Json node = added.at("rootId").is_null() ? Json() : detail::find(added.at("tree"), added.at("rootId")).at("node");
                                 const bool single = !node.is_null() && node.at("type") == "profile";
                                 const double profiles = numberOf(added.at("profiles")), skipped = numberOf(r.at("skipped")), dropped = numberOf(added.at("dropped"));
                                 const Json texts = Json::array({
                                     single ? msg("ui.profileImported", Json::object({ { "name", node.at("name") } }))
                                            : !node.is_null() ? count("ui.profileImportedFolder", profiles, Json::object({ { "name", node.at("name") } })) : count("ui.profileRestored", profiles),
                                     newerVersion(x.a.at("text")), skipped != 0 ? count("ui.profileSkipped", skipped) : Json(), dropped != 0 ? count("ui.profileDropped", dropped) : Json() });
                                 const Json openNext = single ? x.win().at("open") : opened(x.win().at("open"), target.is_null() ? Json("mine") : target); // 351
                                 commit(x, added.at("tree"), single ? added.at("rootId") : Json(), texts, true, &openNext);
                                 return true; } } },
        // 169-172: the button stands while there is something to undo (427)
        { "undoProfile", { [](const Step& x) { return !x.undo.is_null(); },
                           [](Step& x) { const Json u = x.undo; commit(x, u.at("tree"), u.at("selection"), Json::array({ msg("ui.profileUndone") }), false); return true; } } },
        { "undo", { [](const Step& x) { return !x.back.empty(); }, [](Step& x) { giveBack(x, x.back.back()); return true; } } },
        { "redo", { [](const Step& x) { return !x.forth.empty(); }, [](Step& x) { giveBack(x, x.forth.back()); return true; } } },
        // PROTOKOLL.md section 3a: "Erneut lesen" stands while profiles.json is unreadable (the web has no such button: its storage never fails to read); a read that fails
        // again changes nothing
        { "reloadProfiles", { [](const Step& x) { return x.problems.at("profiles") == "unreadable"; },
                              [](Step& x) {
                                  const Stored stored = readStored(x.shell, detail::PROFILES_NAME);
                                  if (stored.unreadable) return true;
                                  x.reloaded = loadProfiles(stored);
                                  x.newTree = std::move(x.reloaded->tree);
                                  x.newUndo = Json();
                                  return true; } } },
        // PROTOKOLL.md section 3a, the plan's one-time take-over of what the old page kept in the WebView's storage (backingtrack.profiles, .session, .mix); the web has no such
        // action. A text is taken only when nothing is stored under its name, read as the constructor reads that name, and stored as it is; a text the reader finds unreadable
        // or damaged is not taken. profiles.json is written first: a tree that is not stored takes nothing of the action (Session::apply)
        { "importLegacy", { [](const Step& x) {
                                for (const char* name : { "profiles", "session", "mix" }) if (!x.a.contains(name) || !(x.a.at(name).is_null() || x.a.at(name).is_string())) return false;
                                return true; },
                            [](Step& x) {
                                // state().legacy, per text sent: taken, or why not (PROTOKOLL.md section 3); a write that fails makes "failed" of "taken" (Session::apply)
                                Json said = Json::object({ { "profiles", nullptr }, { "session", nullptr }, { "mix", nullptr } });
                                const auto taken = [&](const char* field, const char* name) -> std::optional<std::string> { // the text, when it may be taken
                                    const Json& text = x.a.at(field);
                                    if (text.is_null()) return std::nullopt;
                                    if (text.get_ref<const std::string&>().size() > STORED_LIMIT) { said[field] = "damaged"; return std::nullopt; } // never readable
                                    // a storage that cannot say holds something, and an own text with a problem (state().storage) is doubtful: the next load may tell
                                    try {
                                        if (x.shell.read(name)) { said[field] = x.problems.at(field).is_null() ? "stored" : "failed"; return std::nullopt; }
                                    } catch (...) { said[field] = "failed"; return std::nullopt; }
                                    return text.get<std::string>();
                                };
                                if (x.problems.at("profiles").is_null()) { // a profiles.json state().storage names (unreadable, damaged, newer, kept) stays as it is
                                    if (const auto text = taken("profiles", detail::PROFILES_NAME)) {
                                        LoadedTree loaded = loadProfiles({ text, false });
                                        said["profiles"] = loaded.problem == "damaged" ? "damaged" : "taken"; // a newer tree is taken, and named and kept as the constructor does
                                        if (loaded.problem != "damaged") {
                                            x.pending.write(detail::PROFILES_NAME, *text);
                                            x.newTree = std::move(loaded.tree);
                                            x.newUndo = Json();
                                            x.reloaded = std::move(loaded);
                                        }
                                    }
                                } else if (!x.a.at("profiles").is_null()) said["profiles"] = "failed";
                                if (const auto text = taken("session", detail::SESSION_NAME)) {
                                    Texts texts;
                                    texts.files[detail::SESSION_NAME] = text;
                                    Json entry = detail::loadLast(texts);
                                    said["session"] = entry.is_null() ? "damaged" : "taken";
                                    if (!entry.is_null()) { x.last = std::move(entry); x.pending.write(detail::SESSION_NAME, *text); }
                                }
                                if (const auto text = taken("mix", detail::MIX_NAME)) {
                                    const Json raw = detail::parsedText(*text);
                                    said["mix"] = raw.is_object() ? "taken" : "damaged";
                                    if (raw.is_object()) {
                                        x.s["mix"] = sanitizeMix(raw);
                                        x.s["pan"] = sanitizePan(detail::orNull(detail::member(raw, "pan")));
                                        x.pending.write(detail::MIX_NAME, *text);
                                        x.c.mix = true;
                                    }
                                }
                                x.s["legacy"] = std::move(said);
                                return true; } } },
        // the song before the last rollOn, whole; what is the app's and not the song's stays. It swaps the two, so a second one goes forward again
        { "rollBack", { [](const Step& x) { return !x.before.is_null(); },
                        [](Step& x) {
                            Json now = x.s, s = x.before;
                            for (const char* field : { "mix", "pan", "profiles", "rollOn", "touched", "refusals" }) if (now.contains(field)) s[field] = now.at(field); else s.erase(field);
                            x.s = std::move(s);
                            x.before = std::move(now);
                            x.restartIfPlaying(false);
                            return true; } } },
        // app.js 153-157, 160: what stop() and pagehide remember while playing; the shell sends it then (PROTOKOLL.md section 3)
        // the app closes while nothing plays: the song as it stands, unless it is the one the app started with. The one remembered already keeps its bar
        { "rememberChanges", { [](const Step& x) { return isInt(field(x.a, "bar"), 0, MAX_INT) && isInt(field(x.a, "at"), 0, MAX_INT); }, [](Step& x) {
            const Json now = songParts(x.s), song = withoutMix(now);
            if (!x.last.is_null() && sameParts(song, withoutMix(x.last.at("parts")))) {
                if (!sameParts(now, x.last.at("parts"))) remember(x, Json::object({ { "bar", x.last.at("bar") }, { "at", x.a.at("at") } }));
            } else if (!x.fresh.empty() && !among(x.fresh, song)) remember(x, x.a); // empty: closed before `start` ran
            return true; } } },
        { "rememberSession", { [](const Step& x) { return isInt(field(x.a, "bar"), 0, MAX_INT) && isInt(field(x.a, "at"), 0, MAX_INT); }, [](Step& x) { remember(x, x.a); return true; } } },
        // app.js 226-236 ("Weitermachen", shown with lastPlayed: 449): the entry as it is before stop() remembers the session that plays; the start of the playback is the shell's
        { "resume", { [](const Step& x) { return !x.last.is_null() && (isNullField(x.a, "playing") || isPlaying(field(x.a, "playing"))); },
                      [](Step& x) {
                          const Json old = x.last;
                          if (!x.a.at("playing").is_null()) remember(x, x.a.at("playing"));
                          Json open = detail::readSession(x.s);
                          if (old.value("noForm", false)) open["track"].erase("form");
                          const Json r = detail::applyParts(open, old.at("parts"));
                          if (r.at("ok") != true) { x.s["errors"] = r.at("errors"); return true; } // 231; no stored entry is known to reach it
                          const Json form = x.t().value("form", Json());
                          writeSession(x.s, r.at("session"), x.pending);
                          assignStored(x.s, old.at("parts"), form);
                          // 233: startWhenLoaded's bar, never past the end of the loop it restored
                          x.s["resumed"] = Json::object({ { "bar", num(std::min(numberOf(old.at("bar")), loopBars(x.s) - 1)) } });
                          x.restartIfPlaying(false);
                          return true; } } },
    };
    return table;
}

// renderProfiles (393), at every render: a vanished selection goes back to the session
void settleSelection(Json& s, const Json& tree) { if (chosen(s, tree).kind == "session") s["profiles"]["selection"] = "session"; }

// profiles() (PROTOKOLL.md section 4): the tree lightly, and what the window's building blocks read
Json light(const Json& items) {
    Json out = Json::array();
    for (const Json& n : items) {
        if (n.at("type") == "profile") out.push_back(Json::object({ { "id", n.at("id") }, { "type", "profile" }, { "name", n.at("name") }, { "parts", detail::partIdsOf(n.at("parts")) } }));
        else out.push_back(Json::object({ { "id", n.at("id") }, { "type", "folder" }, { "name", n.at("name") }, { "items", light(n.at("items")) } }));
    }
    return out;
}
Json profilesView(const Json& s, const Json& tree, const Json& undo) {
    const Json& win = s.at("profiles");
    const Chosen c = chosen(s, tree);
    Json targets = Json::array(); // profiles.js 395
    if (!c.node.is_null()) for (const Json& t : detail::moveTargets(tree, c.node.at("id"))) if (t.at("id") != c.parentId) targets.push_back(t);
    Json counts; // profile-parts-picker.js 19: everything inside, also deep
    if (c.kind == "folder" || c.kind == "mine") {
        const Json& items = c.kind == "mine" ? tree.at("items") : c.node.at("items");
        const double all = detail::countNodes(Json::object({ { "items", items } })), profiles = detail::countProfiles(Json::object({ { "type", "folder" }, { "items", items } }));
        counts = Json::object({ { "profiles", num(profiles) }, { "folders", num(all - profiles) } });
    }
    Json drag; // profiles.js 246-249 (dropTarget): the rows the dragged one may be dropped on, "mine" or an own folder that is not its own, where canMove holds
    if (const Json& key = win.at("drag"); !key.is_null()) {
        const Json f = detail::find(tree, key);
        const Json parent = f.at("parent").is_null() ? Json() : f.at("parent").at("id");
        Json rows = Json::array();
        for (const Json& t : detail::moveTargets(tree, key)) if (t.at("id") != parent) rows.push_back(t.at("id").is_null() ? Json("mine") : t.at("id"));
        drag = Json::object({ { "key", key }, { "targets", rows } });
    }
    return Json::object({ { "items", light(tree.at("items")) }, { "nodes", num(detail::countNodes(tree)) }, { "factory", detail::factoryProfiles() }, { "selection", win.at("selection") },
                          { "open", win.at("open") }, { "undo", !undo.is_null() }, { "message", win.at("message") }, { "targets", targets }, { "counts", counts }, { "drag", drag } });
}
// what the box "Zuletzt gespielt" shows (app.js 450-459)
Json lastView(const Json& entry) {
    const Json& p = entry.at("parts");
    Json out = Json::object({ { "bar", entry.at("bar") }, { "at", entry.at("at") }, { "root", p.at("harmony").at("key").at("root") }, { "scale", p.at("harmony").at("scale") },
                              { "style", p.at("style").at("style") }, { "bpm", p.at("tempo").at("bpm") } });
    if (const Json* seed = detail::member(p.at("variant"), "seed")) out["seed"] = *seed;
    return out;
}

// a write of the shell's storage that throws counts as one that fails: nothing written
bool written(Storage& storage, const std::string& name, const std::string& text) { try { return storage.write(name, text); } catch (...) { return false; } }

std::string dump(const Json& j) { return j.dump(-1, ' ', false, Json::error_handler_t::replace); }

// profiles() is built when what it shows changes (the tree, the window, "undo": PROTOKOLL.md section 4) and kept; true when its text is another than before
bool rebuild(std::string& view, const Json& state, const Json& tree, const Json& undo) {
    std::string built = dump(profilesView(state, tree, undo));
    ++detail::profilesViewBuilds();
    const bool changed = built != view;
    view = std::move(built);
    return changed;
}

// ---------- what the building blocks show that follows from the state (Session::derived, position; PROTOKOLL.md section 4) ----------

// grooves.js grooveIdFor on the state's track, by the typed port: the state's meter is always one of METERS (setMeter takes no other), where both rules are the same
std::string grooveIdFor(const Json& t) {
    detail::Track typed;
    typed.meter = meterKey(t.at("meter"));
    if (const Json* groove = detail::member(t, "groove"); groove != nullptr && groove->is_string()) typed.groove = groove->get<std::string>();
    return detail::grooveIdFor(typed);
}
const Json* findChord(const Json& list, const Json& chord) { for (const Json& c : list) if (sameChord(c, chord)) return &c; return nullptr; }
// wheel-geometry.js layoutWheel without its geometry: the 24 nodes { ring, index, chord } in its order, the outer ring by fifths from C (the key's diminished chord in place
// of the major one on its root), then the inner ring of the relative minors
Json wheelNodes(const Json& key) {
    std::vector<int> dim;
    for (const Json& c : detail::diatonicChordsOf(key)) if (c.at("quality") == "dim") dim.push_back(detail::noteToPcOf(c.at("root")));
    Json nodes = Json::array();
    for (const bool outer : { true, false }) {
        const Json& roots = music().at("wheel").at(outer ? "fifths" : "relativeMinors");
        for (size_t index = 0; index < roots.size(); ++index) {
            const bool diminished = outer && std::find(dim.begin(), dim.end(), detail::noteToPcOf(roots[index])) != dim.end();
            nodes.push_back(Json::object({ { "ring", outer ? "outer" : "inner" }, { "index", index },
                                           { "chord", Json::object({ { "root", roots[index] }, { "quality", diminished ? "dim" : outer ? "maj" : "min" } }) } }));
        }
    }
    return nodes;
}
// The first node for which `also` holds and wheel-geometry.js nodeMatches(node, chord, key) (the same pitch class, the node's quality the chord's stepBase), or null; the
// chord's pitch class and stepBase are the same for every node, so they are taken once (stepBase walks the key's chords)
Json firstMatch(const Json& layout, const Json& chord, const Json& key, const std::function<bool(const Json&)>& also) {
    const int pc = detail::noteToPcOf(chord.at("root"));
    const std::optional<std::string> base = detail::stepBase(chord, key);
    if (!base) return Json();
    for (size_t i = 0; i < layout.size(); ++i) {
        const Json& c = layout[i].at("chord");
        if (detail::noteToPcOf(c.at("root")) == pc && c.at("quality") == *base && also(layout[i])) return Json(i);
    }
    return Json();
}
// wheel.js 14, 28, 41, 54-73 for the key and the chords of a progression: per node the allowed chord at it in the key's spelling (allowedAt; `named`: with its name, which
// chordDisplays gives), whether it is diatonic and in the progression, its label; the path of the progression (nodeOf of each chord, those without a node left out)
Json wheelOf(const Json& key, const Json& progression, bool named = false) {
    const Json layout = wheelNodes(key), allowed = detail::allowedChords(key), diatonic = detail::diatonicChordsOf(key);
    Json nodes = Json::array();
    for (const Json& n : layout) {
        const Json* chord = findChord(allowed, n.at("chord"));
        const bool inProgression = chord != nullptr && std::any_of(progression.begin(), progression.end(), [&](const Json& c) { return sameChord(c, *chord); });
        Json pick = chord != nullptr ? *chord : Json();
        if (named && chord != nullptr) pick["name"] = detail::chordName(*chord);
        nodes.push_back(Json::object({ { "ring", n.at("ring") }, { "index", n.at("index") }, { "allowed", std::move(pick) },
                                       { "diatonic", chord != nullptr && findChord(diatonic, *chord) != nullptr }, { "inProgression", inProgression },
                                       { "short", detail::chordShort(chord != nullptr ? *chord : n.at("chord")) } }));
    }
    Json path = Json::array();
    for (const Json& c : progression) if (Json i = firstMatch(layout, c, key, [](const Json&) { return true; }); !i.is_null()) path.push_back(std::move(i));
    return Json::object({ { "nodes", nodes }, { "path", path } });
}
// wheel.js 57-58, 96 as wheelState gives them while playing (tuning.js 42-47): the node of the chord that sounds and that of the next one, unless it is the same node;
// a chord that is null (chordDisplays: none sounds) has no node
Json wheelAt(const Json& key, const Json& chord, const Json& next) {
    const Json layout = wheelNodes(key), allowed = detail::allowedChords(key);
    const auto nodeOf = [&](const Json& c) { return c.is_null() ? Json() : firstMatch(layout, c, key, [&](const Json& n) { return findChord(allowed, n.at("chord")) != nullptr; }); };
    const Json current = nodeOf(chord), following = nodeOf(next);
    return Json::object({ { "current", current }, { "next", following == current ? Json() : following }, { "nextShort", next.is_null() ? Json() : Json(detail::chordShort(next)) } });
}
// fretboard.js 173 (chordSentence): the tones of a chord in their order, chordMidi(chord, 3) named with noteName in the key's spelling
Json tonesOf(const Json& key, const Json& chord) {
    const char* const* names = detail::spelledNames(key);
    const int base = 48 + detail::noteToPcOf(chord.at("root"));
    Json out = Json::array();
    for (const Json& i : music().at("chords").at(chord.at("quality").get<std::string>()).at("intervals")) out.push_back(names[(base + i.get<int>()) % 12]);
    return out;
}
// native/app/web/track.js 25-30 (KINDS, chordOf), the old page of the own songs: a chord name as the analysis writes it, a root and the symbol of a quality of the register
// (Am, F#7; KINDS is the register's symbols), as a chord; an unknown symbol is major. No chord (null): a name without a root, or one that is no text (the old page threw)
Json chordOfName(const Json& name) {
    if (!name.is_string()) return Json();
    const std::string& text = name.get_ref<const std::string&>();
    if (text.empty() || text[0] < 'A' || text[0] > 'G') return Json();
    const size_t cut = text.size() > 1 && (text[1] == '#' || text[1] == 'b') ? 2 : 1;
    const std::string rest = text.substr(cut);
    // /^([A-G][#b]?)(.*)$/: JavaScript's `.` takes no line terminator, so such a name does not match
    for (const char* stop : { "\n", "\r", "\xE2\x80\xA8", "\xE2\x80\xA9" }) if (rest.find(stop) != std::string::npos) return Json();
    std::string quality = "maj";
    for (auto it = music().at("chords").begin(); it != music().at("chords").end(); ++it) if (it.value().at("symbol") == rest) { quality = it.key(); break; }
    return Json::object({ { "root", text.substr(0, cut) }, { "quality", quality } });
}

} // namespace

namespace detail {
size_t& profilesViewBuilds() { static size_t builds = 0; return builds; }
} // namespace detail

struct Session::Memory {
    Json state;           // the state: the fields of state() (PROTOKOLL.md section 4) but the tree, the last session, the storage's problems and what is derived, with the web's `errors`
    Json tree;            // the profiles { items }
    Json undo;            // what "Rückgängig" keeps: null or { tree, selection, message }
    Json last;            // the last session: null or { parts, bar, at }
    Json before;          // the state before the last rollOn, for rollBack: null without one; never stored
    Json byHandOn = Json::object(); // the layers switched by hand to what the style does not set, { layer: on }: the songs rollOn brings keep them; never stored
    std::vector<nlohmann::json> fresh; // the parts (withoutMix) of the songs the user has not changed: the one `start` gave and the rolls of it, as undo leads back to them (rememberChanges)
    Json tuned = Json::object(); // the audition's fine values { key: { name: value } } (PROTOKOLL.md section 3): beside the state, so nothing that is stored reads them
    Json storage;         // state().storage: { profiles, profilesVersion, session, mix }
    std::string keep;     // the text of a damaged or newer profiles.json, while it is not kept yet
    std::string namKeep;  // the text of a damaged nam.json, while it is not kept yet (nam.damaged.json)
    std::string synthKeep; // the text of a damaged synth.json, while it is not kept yet (synth.damaged.json)
    std::string view;     // what profiles() gives
    Json nams = Json::array();    // the NAM profiles' origins: the entries of nam.json { id, origin? } (older ones also have name, kind, arch: not read)
    Json library = Json::array(); // the shell's collection: setNamLibrary's entries { path, id, name, group, arch, playable } (PROTOKOLL.md section 3)
    Json namSettings = detail::defaultNamSettings(); // the app-wide NAM settings (nam.json settings)
    Json synthUser = Json::array();  // the user's synth presets (synth.json presets): { id, kind, name, values }
    std::vector<Json> back, forth;   // the song's steps (songOf): the states before its last changes, oldest first, and those undo took back
    std::string moved;               // the control whose move was the last step (controlOf): its next one joins that step
    bool rested = false;             // ... unless the hand rested since (endStep)
    int synthNext = 1;               // the next own preset's number (synth.json next): ids are never given again, so a song pointing at a deleted one stays "deleted"
};

// PROTOKOLL.md section 2: the page load on the stored texts (state.js 58-90 with seed 1, app.js 153 and 484-486, profiles.js 41-47). It restores nothing and writes
// nothing: the last session is only the offer of "Weitermachen", which is the action resume (app.js 226-236). Each name is read once and loaded by itself: what throws while
// one is loaded (no input is known) leaves what was loaded so far and names it unreadable. Each loader is the web's and answers any text as it does.
Session::Session(Storage& storage) : storage_(storage), memory_(std::make_unique<Memory>()) {
    Memory& m = *memory_;
    try {
        m.storage = Json::object({ { "profiles", nullptr }, { "profilesVersion", nullptr }, { "session", nullptr }, { "mix", nullptr } });
        m.state = startState(1); // its mixer and panorama are the defaults of an empty storage
        // profiles.js 42-47; `drag`: the row being dragged (profile-drag.js), none
        m.state["profiles"] = Json::object({ { "selection", "session" }, { "open", Json::array({ "mine", "factory" }) }, { "message", nullptr }, { "drag", nullptr } });
        m.tree = detail::newTree();
        try { // state.js 84-85, loadMix and loadPan. shortcut: a text nested deeper than 64 levels counts as no JSON (track.cpp's reader), so as damaged, where the web reads
              // the fields beside the deep one, upgrade: with the reader's limit
            const Stored mix = readStored(storage_, detail::MIX_NAME);
            if (mix.unreadable) m.storage["mix"] = "unreadable";
            else if (mix.text) {
                const Json raw = detail::parsedText(*mix.text);
                if (!raw.is_object()) m.storage["mix"] = "damaged"; // no JSON, or no object: no value can be read
                m.state["mix"] = sanitizeMix(raw);
                m.state["pan"] = sanitizePan(detail::orNull(detail::member(raw, "pan")));
            }
        } catch (...) { m.storage["mix"] = "unreadable"; }
        try {
            LoadedTree loaded = loadProfiles(readStored(storage_, detail::PROFILES_NAME));
            m.tree = std::move(loaded.tree);
            m.storage["profiles"] = loaded.problem;
            m.storage["profilesVersion"] = loaded.version;
            m.keep = std::move(loaded.keep);
        } catch (...) { m.tree = detail::newTree(); m.storage["profiles"] = "unreadable"; }
        try { // the NAM profiles' list; a text that is no list counts as none
            const Stored stored = readStored(storage_, "nam.json");
            if (stored.unreadable) m.storage["nam"] = "unreadable";
            const std::optional<std::string>& nams = stored.text;
            Json list = Json::array();
            if (nams) try { list = detail::parsedText(*nams); } catch (...) { list = Json(); }
            // { profiles, settings }; before: the list of profiles alone. A damaged one keeps its sound parts: objects with a text id (their object origin,
            // their known tags) and valid settings
            const Json* profiles = list.is_array() ? &list : list.is_object() ? detail::member(list, "profiles") : nullptr;
            if (nams && (profiles == nullptr || !profiles->is_array())) m.namKeep = *nams; // kept before the first write over it
            if (profiles != nullptr && profiles->is_array())
                for (const Json& e : *profiles)
                    if (e.is_object() && detail::namIdText(detail::orNull(detail::member(e, "id")))) {
                        Json kept = { { "id", e.at("id") } };
                        if (const Json* origin = detail::member(e, "origin"); origin != nullptr && origin->is_object()) kept["origin"] = *origin;
                        if (const Json* tags = detail::member(e, "tags"); tags != nullptr && tags->is_array()) kept["tags"] = detail::knownNamTags(*tags);
                        m.nams.push_back(std::move(kept));
                    }
            if (const Json* settings = list.is_object() ? detail::member(list, "settings") : nullptr; settings != nullptr && settings->is_object()) {
                const Json &quality = detail::orNull(detail::member(*settings, "quality")), &automatic = detail::orNull(detail::member(*settings, "auto")),
                           &probe = detail::orNull(detail::member(*settings, "probe"));
                if (quality == "lite" || quality == "full") m.namSettings["quality"] = quality;
                if (automatic.is_boolean()) m.namSettings["auto"] = automatic;
                if (probe.is_string() && namProbes().contains(probe.get<std::string>())) m.namSettings["probe"] = probe;
            }
        } catch (...) {}
        try { // the user's synth presets: synth.json { presets }; a text that is not that is kept before the first write over it (synth.damaged.json)
            const Stored stored = readStored(storage_, "synth.json");
            if (stored.unreadable) m.storage["synth"] = "unreadable";
            if (const std::optional<std::string>& text = stored.text) {
                Json f;
                try { f = detail::parsedText(*text); } catch (...) { f = Json(); }
                const Json* presets = f.is_object() ? detail::member(f, "presets") : nullptr;
                if (presets == nullptr || !presets->is_array()) m.synthKeep = *text;
                else {
                    // an entry of another front (a key missing or unknown) is filled in; one that cannot be read is dropped; either way the text is
                    // kept (synth.damaged.json) before the first write over it
                    bool kept = true;
                    int most = 0;
                    for (const Json& p : *presets) {
                        const Json& id = detail::orNull(detail::member(p, "id")), &kind = detail::orNull(detail::member(p, "kind"));
                        const std::optional<std::string> name = synthName(detail::orNull(detail::member(p, "name")));
                        const Json* values = detail::member(p, "values");
                        const Json normalized = values != nullptr ? detail::normalizeSynthValues(*values) : Json();
                        if (!(id.is_string() && oneOf(kind, synthLayers()) && name && normalized.is_object())) { kept = false; continue; }
                        if (normalized != *values) kept = false;
                        const std::string own = id.get<std::string>();
                        if (own.size() > 1 && own[0] == 'u') most = std::max(most, std::atoi(own.c_str() + 1));
                        m.synthUser.push_back(Json::object({ { "id", id }, { "kind", kind }, { "name", *name }, { "values", normalized } }));
                    }
                    const Json& next = detail::orNull(detail::member(f, "next"));
                    m.synthNext = std::max(most + 1, next.is_number() && std::isfinite(next.get<double>()) ? static_cast<int>(std::min(next.get<double>(), 1e9)) : 1);
                    if (!kept) m.synthKeep = *text;
                }
            }
        } catch (...) {}
        try { // what "Weiterwürfeln" leaves out; a text that is not that counts as nothing chosen
            const Stored stored = readStored(storage_, ROLL_ON_NAME);
            if (stored.unreadable) m.storage["rollOn"] = "unreadable";
            const Json r = stored.text ? detail::parsedText(*stored.text) : Json();
            if (r.is_object())
                m.state["rollOn"] = Json::object({ { "on", false }, { "keep", knownOf(detail::orNull(detail::member(r, "keep")), ROLL_PARTS) },
                                                   { "without", knownOf(detail::orNull(detail::member(r, "without")), styleIds()) } });
        } catch (...) {}
        try { // app.js 153
            const Stored last = readStored(storage_, detail::SESSION_NAME);
            Texts texts;
            texts.files[detail::SESSION_NAME] = last.text;
            m.last = detail::loadLast(texts);
            if (last.unreadable) m.storage["session"] = "unreadable";
            else if (last.text && m.last.is_null()) m.storage["session"] = "damaged"; // loadLast reads no entry from it
        } catch (...) { m.last = Json(); m.storage["session"] = "unreadable"; }
        rebuild(m.view, m.state, m.tree, m.undo);
    } catch (...) {} // the start state itself failed (an allocation): state() and the others give empty texts, apply changes nothing
}

// derived().ampMissing: per amp layer null, or { id, name } of a chosen NAM profile that is not a playable entry of the collection (deleted, another folder,
// a session or profile from elsewhere); name is the one the song kept
Json ampMissing(const Json& s, const Json& library) {
    Json out = Json::object();
    const Json* amps = detail::member(s, "amps");
    for (const std::string& layer : detail::ampLayers()) {
        const Json* l = amps != nullptr ? detail::member(*amps, layer) : nullptr;
        const Json& id = l != nullptr ? detail::orNull(detail::member(*l, "nam")) : Json();
        const bool known = id.is_string() && detail::playableNam(library, id.get<std::string>()) != nullptr;
        out[layer] = id.is_null() || known ? Json() : Json::object({ { "id", id }, { "name", detail::orNull(detail::member(*l, "namName")) } });
    }
    return out;
}

// derived().nam: the collection's entries in the shell's order, each with the origin nam.json keeps for its id
Json namView(const Json& library, const Json& nams) {
    Json out = Json::array();
    for (const Json& e : library) {
        Json entry = e;
        const auto known = std::find_if(nams.begin(), nams.end(), [&](const Json& n) { return n.value("id", "") == e.value("id", ""); });
        if (known != nams.end() && known->contains("origin")) entry["origin"] = known->at("origin");
        entry["tags"] = known != nams.end() ? known->value("tags", Json::array()) : Json::array();
        out.push_back(std::move(entry));
    }
    return out;
}

Session::Session(const Session& other, Storage& storage) : storage_(storage), memory_(std::make_unique<Memory>(*other.memory_)) {}

Session::~Session() = default;

constexpr size_t KEPT = 50; // steps back

// The song's steps after an action that turned m.state into `next`: a changed song puts the one before on the way back and ends the way forth
template <class Memory> void keepStep(Memory& m, const Json& next, const Json& a) {
    // the shell's own actions are nothing the user takes back; a synth preset of the user's is a change of the list, which has no steps
    static const std::set<std::string> none { "importLegacy", "rememberSession", "rememberChanges", "saveSynthPreset", "renameSynthPreset", "deleteSynthPreset" };
    const std::string name = a.at("action").get<std::string>();
    if (none.count(name) || (name == "setRichness" && field(a, "remembered") == true)) return; // remembered: the page's own, after it loaded
    const Json before = songOf(m.state), after = songOf(next);
    const bool same = sameSong(before, after) || field(next, "notice") == "ui.rollUnchanged"; // a roll that found nothing else changed only its own number
    // the library: amps that come with the first one stay, whatever was before; the steps before know none
    if (name == "start" || (name == "setNamLibrary" && !same)) { m.back.clear(); m.forth.clear(); m.moved.clear(); return; }
    if (name == "undo" || name == "redo") {
        auto &from = name == "undo" ? m.back : m.forth, &to = name == "undo" ? m.forth : m.back;
        from.pop_back();
        to.push_back(before);
        m.moved.clear();
        return;
    }
    const std::string control = controlOf(a);
    const bool joins = !control.empty() && control == m.moved && !m.back.empty() && (!m.rested || name == "releaseStructure"); // letting go belongs to the drag, however long the hand held still
    if (same) { if (control != m.moved) m.moved.clear(); return; } // another part selected: its level is another control
    m.rested = false;
    m.forth.clear();
    m.moved = control;
    if (!joins) m.back.push_back(before);
    else if (sameSong(m.back.back(), after)) { m.back.pop_back(); m.moved.clear(); } // the hand went back to where it began: no step
    if (m.back.size() > KEPT) m.back.erase(m.back.begin());
}

// The actions a newer one with the same key replaces whole (session.h). Each sets one value and reads nothing of the one before; the value is checked
// here as its handler checks it, and the rest of its validity is the state's (the voices for setTimbre, a valid form for editPart), which no action of
// a key changes: two actions of one key are valid alike. Not here, with the reason the logic test's replace check finds: setLevel, setPan, setTempo,
// setFormFeel, setLeslie, setOrganDrive and editPart's type and bars do nothing when they bring the value shown, so a newer one alone could leave
// out a write or its flags; editPart's reset (null) is not valid while the part has no value of its own; what counts or rolls (addChord, rerollForm,
// newVariant) and what toggles (toggleMute, toggleLock) depends on the one before.
std::string Session::replaceKey(const std::string& actionJson) {
    try {
        const Json a = detail::parsedText(actionJson);
        if (!a.is_object() || !a.contains("action") || !a.at("action").is_string()) return "";
        const std::string name = a.at("action").get<std::string>();
        const Json& value = field(a, "value");
        if (name == "setTimbre") { // timbre-panel.js 39-44: track.timbre[group][field] = value / 100
            const Json& group = field(a, "group");
            const Json& f = field(a, "field");
            if (!group.is_string() || !f.is_string() || !isInt(value, 0, 100)) return "";
            const std::string path = group.get<std::string>() + "." + f.get<std::string>();
            return timbrePaths().count(path) ? "setTimbre/" + path : "";
        }
        if (name == "setAmpKnob") { // amp-panel.js: amps[layer][knob] = value / 100
            const Json& layer = field(a, "layer"), & knob = field(a, "knob");
            return oneOf(layer, detail::ampLayers()) && (oneOf(knob, std::vector<std::string> { "gain", "tone", "bass", "mid" }) || (knob == "mix" && layer == "bass")) && isInt(value, 0, 100)
                       ? "setAmpKnob/" + layer.get<std::string>() + "/" + knob.get<std::string>() : "";
        }
        if (name == "setRhythmKnob") { // rhythm.js 36-49: track[knob] = value / 100
            const Json& knob = field(a, "knob");
            return oneOf(knob, std::vector<std::string> { "complexity", "loose", "ornaments", "fullness" }) && isInt(value, 0, 100) ? "setRhythmKnob/" + knob.get<std::string>() : "";
        }
        if (name == "setTunable") { // one fine value of the audition, set whole (its table's min and max hold it)
            const Json& key = field(a, "key");
            const Json& tunable = field(a, "name");
            const Json* spec = tunableSpec(key, tunable);
            return spec != nullptr && isTunableValue(*spec, value) ? "setTunable/" + key.get<std::string>() + "/" + tunable.get<std::string>() : "";
        }
        if (name == "editPart") { // form-ui.js editPart of the selected part with one field
            const Json& f = field(a, "field");
            if (f == "level" && isInt(value, formLimit("levelMin"), formLimit("levelMax"))) return "editPart/level";
            if (f == "density" && isInt(value, formLimit("densityMin") * 100, formLimit("densityMax") * 100)) return "editPart/density";
            if (f == "transition" && oneOf(value, music().at("form").at("transitions"))) return "editPart/transition";
        }
        return "";
    } catch (...) { return ""; } // no input is known that reaches it
}

bool Session::canUndo() const { return !memory_->back.empty(); }
bool Session::canRedo() const { return !memory_->forth.empty(); }
void Session::endStep() { memory_->rested = true; }

Session::Change Session::apply(const std::string& actionJson) {
    try {
        // JSON.parse; text that is no JSON is null. shortcut: text nested deeper than 64 levels counts as no JSON (track.cpp's reader), where JSON.parse
        // takes it (an action has two levels), upgrade: with the reader's limit
        const Json a = detail::parsedText(actionJson);
        if (!a.is_object() || !a.contains("action") || !a.at("action").is_string()) return {};
        const auto handler = handlers().find(a.at("action").get<std::string>());
        const auto profile = profileHandlers().find(a.at("action").get<std::string>());
        if (handler == handlers().end() && profile == profileHandlers().end()) return {};
        Memory& m = *memory_;
        Json s = m.state;
        if (handler != handlers().end()) {
            if (!handler->second.valid(s, a)) return {};
            if (handler->second.same && handler->second.same(s, a)) return {}; // the value the control shows: the web sends no event
        }
        // the dice are no work of the user, nor is what the page (the stored richness) and the first collection (the amps) choose by themselves at the start
        const bool untouched = a.at("action") == "start" || (oneOf(a.at("action"), std::vector<std::string> { "surprise", "newVariant", "stepVariant", "rollOn", "setRichness", "setNamLibrary" })
                                                             && among(m.fresh, withoutMix(songParts(s))));
        Json last = m.last, before = m.before, byHandOn = m.byHandOn, tuned = m.tuned, nams = m.nams, library = m.library, namSettings = m.namSettings, synthUser = m.synthUser;
        int synthNext = m.synthNext;
        Change c;
        const std::string watched = voiceKeys(s.at("track").at("voices"));
        std::string pushed = pushedKey(s, m.namSettings);
        Step step { s, a, c, pushed, s.at("track").at("length"), meterKey(s.at("track").at("meter")), m.tree, m.undo, last, tuned, storage_, m.storage, nams, library, namSettings, synthUser, synthNext, before, byHandOn, m.fresh, m.back, m.forth };
        s["resumed"] = nullptr; // the bar of a resume holds for the action that set it only, and what importLegacy did too
        s["legacy"] = nullptr;
        if (handler != handlers().end()) handler->second.run(step);
        else if (!profile->second.valid(step) || !profile->second.run(step)) return {};
        // what render() does: hands the player the voices when one changed (voices-panel.js 89-93) and a changed tuning (organ-panel.js 62-64), clamps the selections
        if (voiceKeys(s.at("track").at("voices")) != watched) c.voices = c.events = true; // the events depend on the voices (a guitar strikes barre shapes)
        const auto readsMore = [](const Json& t) { return detail::planKey(t) + "/" + detail::droneKey(t); };
        if (!c.restart && readsMore(s.at("track")) != readsMore(m.state.at("track"))) c.events = true;
        c.style = s.at("style") != m.state.at("style");
        step.renderOrgan();
        if (settlePan(m.state, s)) c.mix = true;
        clampSelection(s);
        settleSelection(s, step.newTree ? *step.newTree : m.tree);
        // PROTOKOLL.md section 3a: after a profiles.json that could not be read, an action that would write it is refused and changes nothing (no text the session could not
        // read is written over)
        const auto& texts = step.pending.texts;
        const auto unread = [&](const std::string& name) {
            const char* field = name == detail::PROFILES_NAME ? "profiles" : name == "synth.json" ? "synth" : nullptr;
            return field != nullptr && m.storage.value(field, Json()) == "unreadable";
        };
        if (std::any_of(texts.begin(), texts.end(), [&](const auto& w) { return unread(w.first); })) return {};
        // the writes, in the order the web makes them, when everything else of the action is done: a tree that is not stored is not taken (Review Focus 3), the
        // session's other texts are, as in the web, which goes on without them, and state().storage names them. Dropping the action for a failed profiles.json is all or
        // nothing because the one action that writes profiles.json and another name (importLegacy) writes the tree first: the loop stops before the others
        const auto notStored = [&] { // the tree is not taken: only the message, which may change the window
            m.state["profiles"]["message"] = Json::array({ msg("ui.profileNotStored") });
            m.state["resumed"] = nullptr; // a valid action all the same
            Json said = s.at("legacy"); // importLegacy takes nothing then: what it would have taken was not written
            if (said.is_object()) for (Json& value : said) if (value == "taken") value = "failed";
            m.state["legacy"] = std::move(said);
            Change named;
            named.profiles = rebuild(m.view, m.state, m.tree, m.undo);
            return named;
        };
        for (const auto& [name, text] : texts) {
            const Json problem = m.storage.at("profiles");
            if (name == detail::PROFILES_NAME && (problem == "damaged" || problem == "newer")) { // the damaged or newer text is kept once, before the first write of the tree
                if (!written(storage_, problem == "damaged" ? DAMAGED_NAME : NEWER_NAME, m.keep)) return notStored();
                m.storage["profiles"] = problem.get<std::string>() + "Kept";
                m.keep.clear();
            }
            if (name == "nam.json" && !m.namKeep.empty()) {
                if (!written(storage_, "nam.damaged.json", m.namKeep)) return {};
                m.namKeep.clear();
            }
            if (name == "synth.json" && !m.synthKeep.empty()) {
                if (!written(storage_, "synth.damaged.json", m.synthKeep)) return {};
                m.synthKeep.clear();
            }
            const bool held = written(storage_, name, text);
            if (name == ROLL_ON_NAME) continue; // not stored: the choice holds until the app ends
            if (name.rfind("nam", 0) == 0) { if (!held) return {}; continue; } // a NAM profile or nam.json: all or nothing (the profile's text first, then the list)
            if (name == "synth.json") { if (!held) return {}; continue; }    // the user's synth presets: all or nothing
            if (name == detail::PROFILES_NAME) { if (!held) return notStored(); }
            else {
                const char* field = name == detail::SESSION_NAME ? "session" : "mix";
                m.storage[field] = held ? Json() : Json("notStored");
                if (!held && s.at("legacy").is_object()) s["legacy"][field] = "failed"; // importLegacy: not stored, so not taken for the next start
            }
        }
        if (step.newTree) s["profiles"]["drag"] = nullptr; // a change of the tree ends a drag
        const bool window = step.newTree.has_value() || s.at("profiles") != m.state.at("profiles"); // what profiles() shows (undo changes only with the tree)
        keepStep(m, s, a);
        m.state = std::move(s);
        if (untouched) {
            if (a.at("action") == "start") m.fresh.clear();
            m.fresh.push_back(withoutMix(songParts(m.state)));
            if (m.fresh.size() > KEPT + 1) m.fresh.erase(m.fresh.begin());
        }
        m.last = std::move(last);
        m.before = std::move(before);
        m.byHandOn = std::move(byHandOn);
        m.tuned = std::move(tuned);
        m.nams = std::move(nams);
        m.library = std::move(library);
        m.namSettings = std::move(namSettings);
        m.synthUser = std::move(synthUser);
        m.synthNext = synthNext;
        if (step.newTree) { m.tree = std::move(*step.newTree); m.undo = std::move(*step.newUndo); }
        if (step.reloaded) {
            m.storage["profiles"] = step.reloaded->problem;
            m.storage["profilesVersion"] = step.reloaded->version;
            m.keep = std::move(step.reloaded->keep);
        }
        if (window) c.profiles = rebuild(m.view, m.state, m.tree, m.undo);
        return c;
    } catch (...) { // a helper that throws where the web would coerce (harmony.h, form_internal.h): the action changes nothing
        return {};
    }
}

// app.js 128, 191: the player gets { ...state.track, layers: ALL_LAYERS } and the mutes through setLayer (139, 200), so that switching a layer on sounds at once
// Each accessor gives an empty text when something throws (no input is known: an allocation that fails), and the caller keeps what it had (session.h).
std::string Session::track() const {
    try {
        Json t = memory_->state.at("track");
        // hard rock stops with the drums alone: without them the band has to play on, and the mute happens behind the generator
        if (t.value("band", 0) >= 2 && !truthy(t.at("layers").at("drums"))) t["drumsOff"] = true;
        if (!detail::droneKey(t).empty()) t["bassOff"] = true; // the pad's drone takes the bass' place
        Json all = Json::object();
        for (const std::string& layer : layerIds()) all[layer] = true; // state.js 21 ALL_LAYERS
        t["layers"] = all;
        return dump(t);
    } catch (...) { return ""; }
}
std::string Session::sound() const { try { return dump(detail::resolveTrackTimbre(memory_->state.at("track"))); } catch (...) { return ""; } }
std::string Session::tuning() const { try { return dump(tuningOf(memory_->state, memory_->tuned, memory_->namSettings)); } catch (...) { return ""; } }
std::string Session::state() const {
    try {
        const Memory& m = *memory_;
        Json s = m.state;
        // a failed resume's errors (app.js 231), else validateTrack of index.js (normalizeTrack first), what a failed start shows
        if (s.at("errors").empty()) s["errors"] = detail::trackErrors(detail::normalizedTrack(s.at("track")));
        s.erase("profiles"); // profiles()
        s["last"] = m.last.is_null() ? Json() : lastView(m.last);
        s["loopBars"] = num(loopBars(m.state)); // position.js 12
        if (!m.before.is_null()) s["canRollBack"] = true;
        s["storage"] = m.storage;
        return dump(s);
    } catch (...) { return ""; }
}
std::string Session::profiles() const { try { return memory_->view; } catch (...) { return ""; } }

// PROTOKOLL.md section 4: the web's functions as the building blocks call them on the state; a function with an argument the page chooses, over every value it can choose
std::string Session::derived() const {
    try {
        const Json& s = memory_->state;
        const Json& t = s.at("track");
        Json options = Json::array(); // progression-editor.js 111-126: per root the qualities it allows and the name of every quality of the register on it
        for (const Json& o : detail::chordOptions(t.at("key"))) {
            Json names = Json::object();
            for (auto it = music().at("chords").begin(); it != music().at("chords").end(); ++it) names[it.key()] = detail::chordName(Json::object({ { "root", o.at("root") }, { "quality", it.key() } }));
            options.push_back(Json::object({ { "root", o.at("root") }, { "qualities", o.at("qualities") }, { "names", std::move(names) } }));
        }
        // tagEffect and usesTimbreField per word and per knob read the same of the track each time (isValidForm(track.form), completeVoices(track.voices)): taken once
        const Json* f = formNow(s);
        Json voices = detail::completeVoices(t.at("voices"));
        Json effects = Json::object(); // tags-ui.js 83, 87; tuning.js 127: per word
        for (const Json& category : music().at("tags")) for (const Json& tag : category.at("tags")) effects[tag.get<std::string>()] = detail::tagEffect(tag, t, f != nullptr, voices);
        Json uses = Json::object(); // timbre-panel.js 108, voices-panel.js 105: per knob of DEFAULT_TIMBRE
        detail::Timbre knobs;
        detail::forEachField(knobs, [&](const char* group, const char* name, double&) { const std::string path = std::string(group) + "." + name; uses[path] = detail::usesCompleteTimbreField(voices, Json(path)); });
        const Json* synths = detail::member(t.at("tags"), "synths");
        const bool arp = synths != nullptr && std::find(synths->begin(), synths->end(), "arpeggio") != synths->end();
        bool usesFullness = f == nullptr && detail::strikes("", arp); // the knob fullness: whether any part strikes its chords (every type plays them); below for psychedelic and dreamy
        Json form; // form-strip.js 233-245, form-ui.js: the strip and the inspector stand only with a valid form; per part what the inspector shows of it
        if (f != nullptr) {
            const Json& feel = detail::orNull(detail::member(*f, "feel"));
            const double total = detail::formLengthOf(*f);
            Json parts = Json::array();
            const Json& sections = f->at("sections");
            for (size_t i = 0; i < sections.size(); ++i) {
                const Json& part = sections[i];
                const detail::Resolved r = detail::resolvePart(part, feel); // the inspector reads its transition and crash (form-strip.js 185, 196-197)
                usesFullness = usesFullness || detail::strikes(r.attack, arp);
                parts.push_back(Json::object({ { "transition", r.transition }, { "crash", t.value("band", Json()) == 10 ? part.value("crash", Json()) == true : r.crash }, { "attack", r.attack.empty() ? "auto" : r.attack }, { "levelValue", num(detail::levelValue(part, feel)) },
                                               { "densityValue", num(detail::densityValue(part, feel)) }, { "levelLabel", detail::levelLabel(part, feel) },
                                               { "densityLabel", detail::densityLabel(part, feel) }, { "limits", detail::limits(*f, Json(i)) },
                                               { "maxBars", num(std::min(formLimit("bars"), formLimit("length") - (total - numberOf(part.at("bars"))))) } })); // form-strip.js 85-86
            }
            Json blocks = detail::stripBlocks(*f);
            for (size_t i = 0; i < blocks.size(); ++i) { // no block reads index and width (form-strip.js draws by its place and its bars); the progression the part plays
                blocks[i].erase("index");
                blocks[i].erase("width");
                blocks[i]["progression"] = playedBy(s, sections[i]);
            }
            form = Json::object({ { "blocks", std::move(blocks) }, { "parts", std::move(parts) } });
        }
        // psychedelic, dreamy and synthwave: the plan says which parts are struck
        if (const detail::BandPlan plan = t.value("band", 0) >= 4 ? bandOf(track()) : detail::BandPlan {}; plan && plan.bars.front().picksItself())
            usesFullness = std::any_of(plan.bars.begin(), plan.bars.end(), [](const detail::BandBar& b) { return !b.chords.empty(); });
        Json rhythm = Json::object(); // rhythm.js 66: a knob shows 50 % while its field is missing
        for (const char* knob : { "complexity", "loose", "ornaments", "fullness" }) { const Json* v = detail::member(t, knob); rhythm[knob] = v != nullptr && !v->is_null() ? *v : Json(0.5); }
        const Json* formFeel = detail::member(t, "form") != nullptr ? detail::member(t.at("form"), "feel") : nullptr; // track.form?.feel
        const Json drive = detail::presetDrive(voices.at("chords").at("variant"));
        Json usesJob = Json::object(); // jobs-panel.js: per layer with jobs whether the choice shows; the chords' shapes only with a sampled guitar
        for (auto it = music().at("layers").begin(); it != music().at("layers").end(); ++it)
            if (!it.value().at("jobs").empty())
                usesJob[it.key()] = it.key() != "chords" || sampledGuitar(voices);
        // JSON.stringify's text: its numbers as JavaScript writes them (a whole double as 1, not 1.0: the blocks, presetDrive, the knobs)
        Json progression = Json::array();
        for (const Json& b : t.at("bars")) progression.push_back(b.at("chord"));
        // render-harness.html 175-198 (renderTuning): the table of the voice chosen per layer, where it has one, then the mix tables; per value its spec, the value in
        // force (tunedValue on tuning()) and whether the audition holds a value of it other than the usual one
        const Json &tuned = memory_->tuned, fine = fineOf(s);
        const detail::Tuning force = detail::parseTuning(dump(tuningOf(s, tuned, memory_->namSettings)));
        std::vector<std::string> keys;
        for (const std::string& layer : voiceLayers()) keys.push_back(layer + "/" + voices.at(layer).at("id").get<std::string>() + "/" + voices.at(layer).at("variant").get<std::string>());
        for (auto it = tunableTables().begin(); it != tunableTables().end(); ++it) if (it.key().rfind("mix/", 0) == 0 && isAuditionTable(it.key())) keys.push_back(it.key());
        Json tunables = Json::array();
        for (const std::string& key : keys) {
            const Json* table = detail::member(tunableTables(), key);
            if (table == nullptr) continue;
            Json values = Json::array();
            for (auto it = table->begin(); it != table->end(); ++it) {
                const Json& spec = it.value();
                const Json* held = tuned.contains(key) ? detail::member(tuned.at(key), it.key()) : nullptr;
                const Json& usual = usualValue(fine, key, it.key(), spec);
                values.push_back(Json::object({ { "name", it.key() }, { "min", spec.at("min") }, { "max", spec.at("max") }, { "step", spec.at("step") }, { "value", usual },
                                                { "now", num(detail::tunedValue(key, it.key(), force)) }, { "changed", held != nullptr && numberOf(*held) != numberOf(usual) } }));
            }
            tunables.push_back(Json::object({ { "key", key }, { "values", std::move(values) } }));
        }
        return detail::stringify(Json::object({ { "chordOptions", std::move(options) }, { "wheel", wheelOf(t.at("key"), progression) }, { "tagEffect", std::move(effects) }, { "voices", std::move(voices) },
                                   { "voiceKind", voiceKind(t.at("voices")) }, { "jobs", detail::completeJobs(t.at("jobs")) }, { "usesJob", std::move(usesJob) }, { "usesFullness", usesFullness }, { "nam", namView(memory_->library, memory_->nams) }, { "namSettings", memory_->namSettings }, { "ampMissing", ampMissing(s, memory_->library) }, { "timbre", detail::resolveTrackTimbre(t) },
                                   { "usesTimbreField", std::move(uses) }, { "presetDrive", drive }, { "meter", meterKey(t.at("meter")) }, { "groove", grooveIdFor(t) },
                                   { "rhythm", std::move(rhythm) }, { "formChoice", formChoice(t) },
                                   { "feel", formFeel != nullptr && !formFeel->is_null() ? *formFeel : s.at("formFeel") }, // form-panel.js 79: the form's, else the remembered
                                   { "form", std::move(form) }, { "tunables", std::move(tunables) }, { "synthUser", synthUserView(memory_->synthUser) },
                                   { "synthState", synthStateOf(s, memory_->synthUser) },
                                   { "code", progressionCode(s) } }));
    } catch (...) { return ""; }
}

// PROTOKOLL.md section 4, "Die geführte Akkordauswahl" (design 2026-12-09-akkordauswahl, section 2): the neighbours of the place, then detail::chordGuide
std::string Session::chordGuide(const std::string& requestJson) const {
    try {
        const Json r = detail::parsedText(requestJson);
        const Json& s = memory_->state;
        Json before, after, current;
        if (!placeOf(s, r, current)) return "";
        const Json bars = barsList(s).at(progressionIn(r));
        const size_t n = bars.size();
        const Json& at = field(r, "at");
        const Json& half = field(r, "half");
        bool loop = false;
        if (at.is_null()) { // append: after the last chord (with addHalf into the last bar's second half), before the first
            const Json& last = bars.back();
            before = field(r, "addHalf") == true ? last.at("chord") : lastChordOf(last);
            after = bars.front().at("chord");
            loop = true;
        } else {
            const size_t k = static_cast<size_t>(numberOf(at));
            const bool split = bars.at(k).contains("change"), lastBar = k + 1 == n;
            if (n > 1 || split) { // the only chord of the progression, not split, has no neighbours
                before = half == 1 ? bars.at(k).at("chord") : lastChordOf(bars.at(k == 0 ? n - 1 : k - 1));
                after = half == 0 ? bars.at(k).at("change").at("chord") : bars.at(lastBar ? 0 : k + 1).at("chord");
                loop = lastBar && half != 0;
            }
        }
        const auto nameOf = [](const Json& chord) { return chord.is_null() ? Json() : detail::chordName(chord); };
        Json out = Json::object({ { "progression", progressionIn(r) }, { "at", at.is_null() ? Json() : Json(static_cast<int>(numberOf(at))) },
                                  { "half", half.is_null() ? Json() : Json(static_cast<int>(numberOf(half))) }, { "before", nameOf(before) }, { "after", nameOf(after) }, { "loop", loop } });
        const Json guide = detail::chordGuide(s.at("track").at("key"), before, after, loop, s.at("chordColor"), current);
        for (auto it = guide.begin(); it != guide.end(); ++it) out[it.key()] = it.value();
        return dump(out);
    } catch (...) { return ""; }
}

// PROTOKOLL.md section 4, "Der Vorschau-Track" (design 2026-12-09-akkordauswahl, section 4): the song's track with the bars of the preview, its layers and a form of one part
std::string Session::previewTrack(const std::string& requestJson) const {
    try {
        const Json r = detail::parsedText(requestJson);
        const Json& s = memory_->state;
        Json here;
        if (!placeOf(s, r, here)) return "";
        const Json &kind = field(r, "kind"), &given = field(r, "chord"), &band = field(r, "band");
        if ((kind != "chord" && kind != "progression") || (!band.is_null() && !band.is_boolean())) return "";
        const Json& song = s.at("track");
        Json chord = here; // the chord asked for: a candidate of the key, or the one that stands at the place
        if (!given.is_null()) {
            if (!given.is_object() || !field(given, "root").is_string() || !field(given, "quality").is_string()) return "";
            chord = chordIn(given);
            if (!offeredOrHere(song.at("key"), chord, here)) return "";
        }
        const size_t i = progressionIn(r);
        Json bars = barsList(s).at(i);
        if (kind == "chord") { // one bar, also for a half or a candidate for "½ Takt"
            if (chord.is_null()) return "";
            bars = Json::array({ Json::object({ { "chord", chord }, { "beats", beatsOf(song) } }) });
        } else if (!given.is_null()) { // the candidate at its place, as replaceChord and addChord put it (appended also beyond MAX_CHORDS: only for listening)
            const Json& at = field(r, "at");
            if (!at.is_null()) {
                Json& bar = bars.at(static_cast<size_t>(numberOf(at)));
                (field(r, "half") == 1 ? bar["change"]["chord"] : bar["chord"]) = chord;
            } else if (field(r, "addHalf") == true) bars.back()["change"] = Json::object({ { "at", halfOf(bars.back().at("beats")) }, { "chord", chord } });
            else bars.push_back(Json::object({ { "chord", chord }, { "beats", beatsOf(song) } }));
        }
        // the one part: a copy of the first part of the song's form that plays the progression and is a verse, chorus or bridge (type, level, density, attack); else the
        // type of the progression's letter (music.json form.progressionOf the other way round). A single chord is a verse
        const Json* f = formNow(s);
        Json part = Json::object({ { "type", "verse" }, { "bars", bars.size() } });
        if (kind == "progression") {
            const Json& letters = music().at("form").at("progressionOf");
            for (auto it = letters.begin(); it != letters.end(); ++it) if (numberOf(it.value()) == static_cast<double>(i)) part["type"] = it.key();
            const Json* model = nullptr;
            if (f != nullptr)
                for (const Json& p : f->at("sections"))
                    if (model == nullptr && playedBy(s, p) == i && oneOf(p.at("type"), std::vector<std::string> { "verse", "chorus", "bridge" })) model = &p;
            if (model != nullptr) {
                part["type"] = model->at("type");
                for (const char* name : { "level", "density", "attack" }) if (model->contains(name)) part[name] = model->at(name);
            }
        }
        part["transition"] = "none";
        part["crash"] = false;
        // the song's feel, else the defaults, without pauses in every preview: a pause can take the chord instrument out of a bar, also of the chord being heard
        Json feel = f != nullptr && f->contains("feel") && f->at("feel").is_object() ? f->at("feel") : music().at("form").at("feelDefaults");
        feel["pauses"] = 0;
        const bool withBand = kind == "progression" && band == true;
        Json layers = song.at("layers");
        if (!withBand) for (auto it = layers.begin(); it != layers.end(); ++it) it.value() = it.key() == "chords";
        layers["chords"] = true; // the chord instrument sounds also where its layer is off in the song
        Json t = song;
        t.erase("progressions");
        t["bars"] = bars;
        t["length"] = bars.size();
        t["layers"] = layers;
        t["form"] = Json::object({ { "sections", Json::array({ part }) }, { "feel", feel } });
        if (kind == "chord") t["strum"] = true;
        return dump(t);
    } catch (...) { return ""; }
}

// PROTOKOLL.md section 4: the constants the page lists and labels, from the tables the core embeds (music.json, grooves.json, sound.json), built once
std::string Session::tables() {
    try {
        static const std::string text = [] {
            Json voices = Json::object(); // VOICES as the voice select reads it: kind, hidden, variants
            for (const std::string& layer : voiceLayers()) {
                Json ids = Json::object();
                const Json& variants = music().at("voices").at(layer);
                for (auto it = variants.begin(); it != variants.end(); ++it) {
                    const Json& kind = voiceKinds().at(layer).at(it.key());
                    ids[it.key()] = Json::object({ { "kind", kind.at("kind") }, { "hidden", kind.at("hidden") }, { "variants", it.value() } });
                }
                voices[layer] = ids;
            }
            Json jobs = Json::object(), grooves = Json::object(), chords = Json::object(), styles = Json::array(), timbre = Json::object(), pan = Json::object();
            for (const std::string& layer : layerIds()) { jobs[layer] = jobsFor(layer); pan[layer] = num(defaultPan(layer)); }
            for (auto it = music().at("meterGrid").begin(); it != music().at("meterGrid").end(); ++it) grooves[it.key()] = groovesFor(it.key());
            for (auto it = music().at("chords").begin(); it != music().at("chords").end(); ++it) chords[it.key()] = Json::object({ { "group", it.value().at("group") } });
            for (const Json& p : music().at("styles")) {
                Json style = Json::object({ { "id", p.at("id") }, { "bpm", p.at("bpm") } });
                if (p.contains("ways")) for (const Json& way : p.at("ways")) { // ways of playing with a tempo of their own: from the slowest to the fastest
                    style["slowest"] = num(std::min(numberOf(way.at("bpm")), numberOf(style.value("slowest", p.at("bpm")))));
                    style["fastest"] = num(std::max(numberOf(way.at("bpm")), numberOf(style.value("fastest", p.at("bpm")))));
                }
                styles.push_back(style);
            }
            detail::Timbre defaults;
            detail::forEachField(defaults, [&](const char* group, const char* name, double& v) { timbre[group][name] = num(v); });
            const Json& form = music().at("form");
            const Json& fretboard = music().at("fretboard");
            Json limits = detail::LIMITS();
            limits.erase("depth"); // the page reads no depth: the session refuses what is too deep
            // the amps: per layer that has one the presets it may choose ("off" first), and the voices an amp plays on
            Json amps = Json::object(), ampVoices = Json::object();
            for (const std::string& layer : detail::ampLayers()) {
                amps[layer] = detail::ampChoices(layer);
                const auto on = detail::soundData().ampVoices.find(layer);
                ampVoices[layer] = on != detail::soundData().ampVoices.end() ? Json(std::vector<std::string>(on->second.begin(), on->second.end())) : Json::array();
            }
            return detail::stringify(Json::object({ { "ROOTS", music().at("roots") }, { "SCALE_NAMES", scaleNames() }, { "SCALES", keysOf(music().at("scales")) },
                                       { "LAYER_IDS", layerIds() }, { "VOICE_LAYERS", voiceLayers() }, { "VOICES", voices },
                                       { "jobsFor", jobs }, { "METERS", music().at("meterGrid") }, { "groovesFor", grooves }, { "CHORD_COLORS", keysOf(music().at("chordColors").at("table")) },
                                       { "CHORD_GROUPS", music().at("chordGroups") }, { "CHORDS", chords }, { "MAX_CHORDS", MAX_CHORDS }, { "MAX_PROGRESSIONS", detail::MAX_PROGRESSIONS }, { "STYLE_PRESETS", styles }, { "TAG_CATEGORIES", music().at("tags") },
                                       { "DEFAULT_TIMBRE", timbre }, { "LESLIE_MODES", music().at("organ").at("leslieModes") }, { "DEFAULT_ORGAN", music().at("organ").at("default") },
                                       { "PART_TYPES", form.at("partTypes") }, { "TRANSITIONS", form.at("transitions") }, { "ATTACKS", form.at("attacks") }, { "TEMPLATE_IDS", form.at("templateIds") },
                                       { "TARGET_SIZES", form.at("targetSizes") }, { "FEEL_DEFAULTS", form.at("feelDefaults") }, { "DYNAMICS_MAX", form.at("dynamicsMax") },
                                       { "PART_IDS", detail::PART_IDS() }, { "PART_PRESETS", detail::PART_PRESETS() }, { "LIMITS", std::move(limits) },
                                       { "FORMAT_FOLDER", detail::FORMATS().at("FORMAT_FOLDER") }, { "STANDARD_TUNING", fretboard.at("standardTuning") }, { "FRETS", fretboard.at("frets") },
                                       { "DEFAULT_PAN", pan }, { "AMPS", amps }, { "AMP_VOICES", ampVoices }, { "SYNTH", detail::synthData() },
                                       { "NAM_RECOMMENDED", Json::parse(detail::soundData().namRecommended) } }));
        }();
        return text;
    } catch (...) { return ""; }
}

// PROTOKOLL.md section 4: what the displays compute from the playback's position (app.js onBar and tickCountdown, tuning.js, progression-editor.js, fretboard.js, form-strip.js).
// The bar is the one in which `beats` lies, wrapped around the loop, as the player's onBar reports it (each bar `bars[chordIndex(track, i)].beats` long), in the loop where
// the web's onBar counts on across loops (PROTOKOLL.md section 4 says why); then the web's functions as the displays call them, but for the chord's next, countdown and span.
std::string Session::position(double beats) const {
    try {
        const Json& s = memory_->state;
        const Json& t = s.at("track");
        const Json& bars = t.at("bars");
        static const Json none;
        const Json& form = t.contains("form") ? t.at("form") : none;
        const double length = loopBars(s);
        const detail::ChordIndex chordIndex(bars, form, t.contains("progressions") ? t.at("progressions") : none);
        const auto dur = [&](double i) { return numberOf(bars.at(static_cast<size_t>(chordIndex(i))).at("beats")); };
        double loop = 0;
        for (double i = 0; i < length; ++i) loop += dur(i);
        const double pos = std::fmod(std::fmod(beats, loop) + loop, loop);
        double bar = 0, start = 0;
        while (bar < length - 1 && start + dur(bar) <= pos) start += dur(bar++);
        const double index = chordIndex(bar);
        // the progressions (design 2026-12-08-mehrere-folgen, section 5): the one an entry of `bars` belongs to, the one that sounds
        const Json spans = detail::progressionSpans(t);
        const auto progressionAt = [&](double entry) { size_t p = 0; while (p + 1 < spans.size() && entry >= spans[p + 1].at("start").get<double>()) ++p; return p; };
        const size_t playing = progressionAt(index);
        // the chords' starts over the loop (a split bar, bars[i].change, starts twice): the chord, the next other one (tuning.js 41), the countdown (app.js 102) and the span
        // walk them by one rule, equal chords in a row are one, across bar lines, the seam and the boundary of two parts. The chord is the one of `bar`, a split bar's second from its change on.
        struct Start { double beat; const Json* chord; double entry; };
        std::vector<Start> starts;
        size_t now = 0;
        for (double i = 0, at = 0; i < length; at += dur(i++)) {
            const double entry = chordIndex(i);
            const Json& b = bars.at(static_cast<size_t>(entry));
            if (i == bar) now = starts.size();
            starts.push_back({ at, &b.at("chord"), entry });
            if (!b.contains("change")) continue;
            const double change = at + numberOf(b.at("change").at("at"));
            if (i == bar && change <= pos + 1e-9) now = starts.size();
            starts.push_back({ change, &b.at("change").at("chord"), entry });
        }
        const Json chord = *starts[now].chord;
        Json next, countdown, span, upcoming;
        const size_t count = starts.size();
        const double round = std::round(beats - pos); // where this round of the loop begins, in the count of `beats`, which counts on across rounds
        for (size_t step = 1; step < count; ++step) {
            const size_t k = (now + step) % count;
            if (*starts[k].chord == chord) continue;
            size_t first = now; // back to where the sounding chord began, at most once around the loop: another chord lies on the way
            while (*starts[(first + count - 1) % count].chord == chord) first = (first + count - 1) % count;
            const double from = round + starts[first].beat - (first > now ? loop : 0), to = round + starts[k].beat + (k < now ? loop : 0);
            next = *starts[k].chord;
            if (const size_t p = progressionAt(starts[k].entry); p != playing) upcoming = p;
            countdown = num(std::max(1.0, std::ceil(to - beats - 1e-9)));
            span = Json::object({ { "from", num(beats >= 0 ? std::max(from, 0.0) : from) }, { "to", num(to) } }); // the song begins at 0 (beats below it: the loop's last round)
            break;
        }
        const Json roles = detail::progressionRoles(t, num(bar)); // progression-editor.js 95, tuning.js 75
        Json progressions = Json::array(); // per progression its bars
        for (size_t i = 0; i < bars.size(); ++i) {
            const Json& c = bars[i].at("chord");
            Json name = detail::chordName(c), degree = detail::romanDegree(t.at("key"), c);
            if (bars[i].contains("change")) { // a split bar shows both: "Am G", "i VII"
                const Json& second = bars[i].at("change").at("chord");
                name = name.get<std::string>() + " " + detail::chordName(second).get<std::string>();
                if (const Json d2 = detail::romanDegree(t.at("key"), second); degree.is_string() && d2.is_string()) degree = degree.get<std::string>() + " " + d2.get<std::string>();
            }
            if (progressionAt(static_cast<double>(i)) == progressions.size()) progressions.push_back(Json::array());
            progressions.back().push_back(Json::object({ { "name", name }, { "degree", degree }, { "role", roles.at(i) } }));
        }
        Json part; // app.js 113-119 (partLabel) and form-strip.js 243
        const double total = detail::formLengthOf(form);
        if (const auto hit = total > 0 ? detail::sectionAt(form, std::fmod(bar, total)) : std::nullopt) {
            const Json& sections = form.at("sections");
            const Json& type = sections.at(hit->index).at("type");
            double n = 0;
            for (size_t i = 0; i <= hit->index; ++i) if (detail::member(sections[i], "type") != nullptr && sections[i].at("type") == type) ++n;
            part = Json::object({ { "index", hit->index }, { "type", type }, { "n", num(n) } });
        }
        const Json out = Json::object({ { "bar", num(bar) }, { "beat", num(std::floor(beats + 1e-6)) }, { "chord", chord }, { "name", detail::chordName(chord) }, { "next", next },
                                        { "nextName", next.is_null() ? Json() : detail::chordName(next) }, { "index", num(index - spans[playing].at("start").get<double>()) }, { "progressions", progressions }, { "playing", playing }, { "upcoming", upcoming },
                                        { "fretboard", detail::fretboardNotes(Json::object({ { "key", t.at("key") }, { "scale", s.at("scale") }, { "current", chord }, { "next", next } })) },
                                        { "part", part }, { "countdown", countdown }, { "span", span },
                                        { "notes", tonesOf(t.at("key"), chord) }, { "nextNotes", next.is_null() ? Json() : tonesOf(t.at("key"), next) }, { "wheel", wheelAt(t.at("key"), chord, next) } });
        return dump(out); // every number in it is whole: the text is JSON.stringify's (stringify would take three times as long)
    } catch (...) { return ""; }
}

// PROTOKOLL.md section 4b: what native/app/web/track.js hands the fretboard (showBoard, 419: fretboardNotes, chordSentence) and the wheel (421: wheel.js on the chords of the
// part that plays), from the functions derived() and position() use; the names parsed as chordOfName does, a node's allowed chord with the name the page enters for it
std::string chordDisplays(const std::string& requestJson) {
    try {
        const Json r = detail::parsedText(requestJson);
        const Json& key = field(r, "key");
        if (!detail::isValidKeyValue(key)) return "";
        const Json current = chordOfName(field(r, "current")), next = chordOfName(field(r, "next"));
        Json progression = Json::array();
        if (const Json& chords = field(r, "chords"); chords.is_array())
            for (const Json& name : chords) if (Json c = chordOfName(name); !c.is_null()) progression.push_back(std::move(c));
        const auto name = [](const Json& c) { return c.is_null() ? Json() : detail::chordName(c); };
        const auto tones = [&](const Json& c) { return c.is_null() ? Json() : tonesOf(key, c); };
        const Json out = Json::object({ { "wheel", wheelOf(key, progression, true) }, { "at", wheelAt(key, current, next) },
                                        { "fretboard", detail::fretboardNotes(Json::object({ { "key", key }, { "scale", field(r, "scale") }, { "current", current }, { "next", next } })) },
                                        { "name", name(current) }, { "notes", tones(current) }, { "nextName", name(next) }, { "nextNotes", tones(next) } });
        return dump(out); // every number in it is whole: the text is JSON.stringify's
    } catch (...) { return ""; }
}

// ---------- the page of the user's own songs (PROTOKOLL.md section 4c): native/app/ui/track.js up to Task 32f, as session-reference.mjs trackView (at the tag web-final) copied it ----------
namespace {

using Key = std::optional<std::string>; // a bar's main chord; none (the page's undefined) for a bar without beats

std::vector<std::string> pieces(const std::string& text) { // text.split(' ')
    std::vector<std::string> out;
    for (size_t from = 0;;) {
        const size_t cut = text.find(' ', from);
        out.push_back(text.substr(from, cut - from));
        if (cut == std::string::npos) return out;
        from = cut + 1;
    }
}
size_t rootOf(const std::string& chord) { return chord.empty() || chord[0] < 'A' || chord[0] > 'G' ? 0 : chord.size() > 1 && (chord[1] == '#' || chord[1] == 'b') ? 2 : 1; } // the length of its root's name
// A chord as entered in a bar: one name for the whole bar, or two, one for each half. "N.C." is no chord, "=" as the analysis reads it (also over a chord entered before the "one"
// was moved), "." nothing entered here (only beside another name). A text of three names or more, which no version wrote, is one name.
constexpr const char* AS_DETECTED = "=";
constexpr const char* NOTHING_ENTERED = ".";
std::string nameOfHalf(const std::string& entered, bool second) {
    std::vector<std::string> names = pieces(entered);
    return names.size() == 2 ? std::move(names[second ? 1 : 0]) : entered;
}
// track.js 66 (plain): each name of a label by its root and minor third only ("Gm7 C" is "Gm C", "Cmaj7" is "C"); a name without a root stays as it is
std::string plain(const std::string& label) {
    const std::vector<std::string> names = pieces(label);
    std::string out;
    for (size_t k = 0; k < names.size(); ++k) {
        const std::string& c = names[k];
        if (k) out += ' ';
        const size_t root = rootOf(c); // /^([A-G][#b]?)(m(?!aj))?/
        if (root == 0) { out += c; continue; }
        out += c.substr(0, root);
        if (root < c.size() && c[root] == 'm' && c.compare(root + 1, 2, "aj") != 0) out += 'm';
    }
    return out;
}
// track.js 68 (most), and 144-146 for a bar's main chord: the value most of the list holds, on a tie the first in the order of Object.keys (texts that are array indices
// first, ascending, then the others as they came). The page counted in an object, so a missing value counts as the text "undefined"; none for an empty list
Key most(const std::vector<Key>& list) {
    std::vector<std::pair<std::string, size_t>> votes; // in the order the values came
    for (const Key& x : list) {
        const std::string name = x ? *x : "undefined";
        const auto it = std::find_if(votes.begin(), votes.end(), [&](const auto& v) { return v.first == name; });
        if (it == votes.end()) votes.emplace_back(name, 1); else ++it->second;
    }
    const std::pair<std::string, size_t>* best = nullptr;
    for (const auto& v : votes)
        if (best == nullptr || v.second > best->second
            || (v.second == best->second && detail::isArrayIndexOf(v.first) && (!detail::isArrayIndexOf(best->first) || std::stoull(v.first) < std::stoull(best->first)))) best = &v;
    return best == nullptr ? Key() : Key(best->first);
}
// String.fromCharCode(code) as UTF-8: one code unit (the code modulo 2^16); a surrogate as its three bytes, which stringify writes as JSON.stringify writes a lone one
std::string fromCharCode(size_t code) {
    code &= 0xFFFF;
    if (code < 0x80) return std::string(1, static_cast<char>(code));
    if (code < 0x800) return { static_cast<char>(0xC0 | code >> 6), static_cast<char>(0x80 | (code & 0x3F)) };
    return { static_cast<char>(0xE0 | (code >> 12 & 0x0F)), static_cast<char>(0x80 | (code >> 6 & 0x3F)), static_cast<char>(0x80 | (code & 0x3F)) };
}

struct Part { size_t first = 0, bars = 0; std::vector<std::string> pattern; std::vector<Key> key; size_t repeats = 0; std::string name; };

// track.js 67-115 (findSections): parts in which the bars repeat with a period of 1 to 24 bars, compared by their main chords (`keys`); the pattern of a part is the
// majority over its repeats; of the periods that fit, the shortest that reaches nearly as far as the best one wins (the comments are the page's)
std::vector<Part> findSections(const std::vector<std::string>& labels, const std::vector<Key>& keys) {
    const size_t count = keys.size();
    // from bar i on: how many bars follow the pattern `ref` (whole repeats; a few misses are forgiven)
    const auto reach = [&](size_t i, const std::vector<Key>& ref) {
        size_t miss = 0, good = i;
        for (size_t j = i; j < count; ++j) {
            if (keys[j] == ref[(j - i) % ref.size()]) { good = j + 1; continue; }
            if (static_cast<double>(++miss) > 1 + static_cast<double>(j - i) / 8) break;
        }
        return good - i - (good - i) % ref.size();
    };
    const auto majority = [&](size_t i, size_t bars, size_t period) {
        std::vector<Key> out;
        for (size_t k = 0; k < period; ++k) {
            std::vector<Key> list;
            for (size_t r = 0; r < bars / period; ++r) list.push_back(keys[i + k + r * period]);
            out.push_back(most(list));
        }
        return out;
    };
    std::vector<Part> out;
    for (size_t i = 0; i < count;) {
        struct Fit { size_t bars, period; };
        std::vector<Fit> fits;
        for (size_t period = 1; period <= 24 && i + 2 * period <= count; ++period) {
            size_t bars = reach(i, std::vector<Key>(keys.begin() + static_cast<std::ptrdiff_t>(i), keys.begin() + static_cast<std::ptrdiff_t>(i + period)));
            if (bars < 2 * period || (period == 1 && bars < 4)) continue; // one chord held is a pattern only when it lasts
            bars = std::max(bars, reach(i, majority(i, bars, period))); // again against the majority: the first pass may hold the misread bar
            fits.push_back({ bars, period });
        }
        size_t far = 0;
        for (const Fit& f : fits) far = std::max(far, f.bars);
        // phrases are mostly 1, 2 or a multiple of 4 bars long: such a period goes first, then an even one
        const auto odd = [](const Fit& f) { return f.period <= 2 || f.period % 4 == 0 ? 0 : f.period % 2 == 0 ? 1 : 2; };
        std::optional<Fit> chosen;
        for (const Fit& f : fits)
            if (static_cast<double>(f.bars) >= 0.8 * static_cast<double>(far) && (!chosen || odd(f) < odd(*chosen) || (odd(f) == odd(*chosen) && f.period < chosen->period))) chosen = f;
        const Fit best = chosen.value_or(Fit { 1, 1 });
        Part part { i, best.bars, {}, majority(i, best.bars, best.period), best.bars / best.period, {} };
        // shown: at every place the most frequent full name among the bars that agree with the majority
        for (size_t at = 0; at < part.key.size(); ++at) {
            std::vector<Key> agree;
            for (size_t r = 0; r < part.repeats; ++r) if (keys[i + at + r * best.period] == part.key[at]) agree.push_back(labels[i + at + r * best.period]);
            const Key shown = most(agree);
            part.pattern.push_back(shown ? *shown : *part.key[at]);
        }
        out.push_back(std::move(part));
        i += best.bars;
    }
    // bars that repeat nothing, next to each other, are one free part
    std::vector<Part> merged;
    for (Part& s : out) {
        if (s.repeats < 2 && !merged.empty() && merged.back().repeats < 2) {
            Part& last = merged.back();
            last.bars += s.bars;
            last.pattern.insert(last.pattern.end(), s.pattern.begin(), s.pattern.end());
            last.key.insert(last.key.end(), s.key.begin(), s.key.end());
        } else merged.push_back(std::move(s));
    }
    // The same pattern gets the same letter: also when it starts at another of its bars, and when a quarter of its bars differ (a part is rarely read the same twice).
    const auto alike = [](const std::vector<Key>& x, const std::vector<Key>& y) {
        if (x.size() != y.size()) return false;
        for (size_t turn = 0; turn < x.size(); ++turn) {
            size_t same = 0;
            for (size_t i = 0; i < x.size(); ++i) if (x[i] == y[(i + turn) % y.size()]) ++same;
            if (static_cast<double>(same) >= 0.75 * static_cast<double>(x.size())) return true;
        }
        return false;
    };
    std::vector<size_t> letters; // per letter the part whose key it has
    for (size_t p = 0; p < merged.size(); ++p) {
        Part& s = merged[p];
        if (s.repeats < 2) { s.name = "\xE2\x80\x93"; continue; } // '–'
        size_t known = 0;
        while (known < letters.size() && !alike(s.key, merged[letters[known]].key)) ++known;
        if (known == letters.size()) letters.push_back(p);
        s.name = fromCharCode(65 + known);
    }
    return merged;
}

// track.js 120-130 (gridOf): the beats and bar starts as found, or at half or double the tempo (whether a track is 76 or 152 bpm is a matter of how one counts); the bpm it
// gives is read by no one and left out
struct Counted { std::vector<double> beats, bars; };
Counted gridOf(const Json& a, const Json& fix) {
    std::vector<double> beats, bars;
    for (const Json& t : a.at("beats")) beats.push_back(t.get<double>());
    for (const Json& b : a.at("bars")) bars.push_back(b.get<double>());
    const Json& tempo = field(fix, "tempo");
    if (tempo.is_number() && tempo.get<double>() == 2) { // a beat between every two, every bar becomes two
        Counted out;
        for (size_t i = 0; i < beats.size(); ++i) {
            out.beats.push_back(beats[i]);
            if (i + 1 < beats.size()) out.beats.push_back((beats[i] + beats[i + 1]) / 2);
        }
        const double per = a.at("beatsPerBar").get<double>();
        for (const double b : bars) { out.bars.push_back(2 * b); out.bars.push_back(2 * b + per); }
        return out;
    }
    if (tempo.is_number() && tempo.get<double>() == 0.5) { // every second beat, every second bar
        Counted out;
        if (bars.empty()) return out; // a.bars[0] % 2 is NaN: no beat is taken
        const double first = std::fmod(bars[0], 2);
        for (size_t i = 0; i < beats.size(); ++i) if (static_cast<double>(i % 2) == first) out.beats.push_back(beats[i]);
        for (size_t k = 0; k < bars.size(); k += 2) out.bars.push_back(detail::jsRound((bars[k] - first) / 2));
        return out;
    }
    return { std::move(beats), std::move(bars) };
}

// PROTOKOLL.md section 4c, as session-reference.mjs validView (at the tag web-final) had it: the request as the page builds it from the analysis the app gives and the corrections it holds. A name that
// every object of JavaScript has as a property (`toString`, `__proto__`) is none: the page counted the chords by name in an object, where such a name reads the object's own
bool isWhole(const Json& v) { return v.is_number() && std::isfinite(v.get<double>()) && std::floor(v.get<double>()) == v.get<double>(); }
bool isChordName(const Json& v) { return v.is_string() && !detail::isObjectPrototypeNameOf(v.get_ref<const std::string&>()); }
bool validView(const Json& r) {
    if (!r.is_object() || !field(r, "analysis").is_object()) return false;
    const Json& a = r.at("analysis");
    const Json& beats = field(a, "beats");
    const Json& bars = field(a, "bars");
    const Json& chords = field(a, "chords");
    const Json& edits = field(r, "edits");
    if (!beats.is_array() || !bars.is_array() || !chords.is_array() || !edits.is_object()) return false;
    for (size_t i = 0; i < beats.size(); ++i) if (!beats[i].is_number() || (i > 0 && !(beats[i].get<double>() >= beats[i - 1].get<double>()))) return false;
    for (const Json& b : bars) if (!isWhole(b) || b.get<double>() < 0) return false;
    for (const Json& c : chords) if (!c.is_object() || !field(c, "t").is_number() || !isChordName(field(c, "chord"))) return false;
    for (const Json& name : edits) if (!isChordName(name)) return false;
    if (const Json* earlier = detail::member(r, "earlier"); earlier != nullptr) {
        if (!earlier->is_array()) return false;
        for (const Json& e : *earlier) {
            if (!e.is_object() || !isWhole(field(e, "shift")) || !field(e, "edits").is_object()) return false;
            for (const Json& name : e.at("edits")) if (!isChordName(name)) return false;
        }
    }
    const Json& per = field(a, "beatsPerBar");
    return isWhole(per) && per.get<double>() >= 1 && field(a, "meter").is_string() && field(r, "seconds").is_number() && isWhole(field(r, "shift"));
}

struct Beat { double t; std::string chord; double from; bool hand = false; }; // one of a bar's byBeat; hand: the user entered its chord
struct Bar { size_t first; double start, end; std::vector<Beat> byBeat; Key main; std::string label; };
struct ChangeAt { double t; std::string chord; };
struct Derived { std::vector<double> beats; std::vector<Bar> bars; std::vector<ChangeAt> changes; std::vector<Part> sections; std::vector<std::string> names; };

// bar starts as found, moved by the user's correction; beats before the first one form a short first bar
std::vector<double> barStarts(const Counted& grid, double per, double moved) {
    const double shift = std::fmod(std::fmod(moved, per) + per, per);
    std::vector<double> starts;
    std::set<double> seen; // new Set: 0 and -0 are one
    const auto start = [&](double b) { if (seen.insert(b).second) starts.push_back(b); };
    start(0);
    if (shift != 0 && !grid.bars.empty() && grid.bars[0] + shift >= per) start(grid.bars[0] + shift - per); // without bars, grid.bars[0] + shift is NaN
    for (const double b : grid.bars) start(b + shift);
    starts.erase(std::remove_if(starts.begin(), starts.end(), [&](double b) { return !(b < static_cast<double>(grid.beats.size())); }), starts.end());
    return starts;
}

// The chords entered before the "one" or the tempo was moved (`earlier`: { shift, tempo?, edits } each, the newest last): the name for a beat as counted in `fix`, none
// where nothing was entered. A chord moves with its bar, to the nearest place where the bars as they are now begin; places are in beats of the analysis (of the first beat's parity at half
// the tempo), so the counts at half and at double meet. Asked is the middle of the bar (of each of the bars one at half the tempo holds): where a dropped beat makes the
// bars uneven, a chord fills whole bars all the same. Of a bar with a chord for each half, the half is the beat's place in its bar; where the bar was longer than those now, the
// half that middle lies in.
struct Entered { double shift, bar; std::vector<std::pair<double, const Json*>> bars; }; // per layer: the shift and a bar's length, and each bar's start with its chord
struct Placed { double beat, first; }; // the beats of the analysis per beat as counted, and the one the count begins with
Placed placedOf(const Json& a, const Json& fix) {
    const Json& tempo = field(fix, "tempo");
    const double t = tempo.is_number() ? tempo.get<double>() : 1;
    return { t == 2 ? 0.5 : t == 0.5 ? 2.0 : 1.0, t == 0.5 && !a.at("bars").empty() ? std::fmod(a.at("bars")[0].get<double>(), 2) : 0.0 };
}
std::vector<Entered> enteredBefore(const Json& a, const Json& fix) {
    std::vector<Entered> out;
    const Json& earlier = field(fix, "earlier");
    if (!earlier.is_array()) return out;
    const double per = a.at("beatsPerBar").get<double>();
    for (auto e = earlier.rbegin(); e != earlier.rend(); ++e) {
        const Placed at = placedOf(a, *e);
        Entered layer { e->at("shift").get<double>() * at.beat, per * at.beat, {} };
        for (const double b : barStarts(gridOf(a, *e), per, e->at("shift").get<double>()))
            layer.bars.emplace_back(at.first + b * at.beat, detail::member(e->at("edits"), std::to_string(static_cast<size_t>(b))));
        out.push_back(std::move(layer));
    }
    return out;
}

// track.js 131-163 (derive) on the analysis `a`, the song's length (track.seconds) and the corrections (`fix`: shift, tempo, edits, earlier): what the page kept in its
// module's variables (gridBeats, bars, changes, sections) and the names of the legend's patterns (its buttons, 162-163)
Derived derive(const Json& a, double length, const Json& fix) {
    Derived d;
    const Counted grid = gridOf(a, fix);
    const std::vector<double>& beats = grid.beats;
    const double per = a.at("beatsPerBar").get<double>();
    const Json& chords = a.at("chords");
    const Json& edits = fix.at("edits");
    const size_t n = beats.size();
    // the chord at a time; without chords the page read .chord of undefined and threw
    const auto at = [&](double t) -> const Json& {
        for (size_t c = chords.size(); c-- > 0;) if (chords[c].at("t").get<double>() <= t + 0.01) return chords[c];
        if (chords.empty()) throw std::invalid_argument("trackView: an analysis without chords");
        return chords[0];
    };
    const std::vector<double> starts = barStarts(grid, per, fix.at("shift").get<double>());
    const std::vector<Entered> earlier = enteredBefore(a, fix);
    const Placed placed = placedOf(a, fix);
    // the chord entered for a beat of the bar from `first` to `stop`, whose own entry is `edit`; none: the analysis's
    const auto enteredAt = [&](size_t j, size_t first, size_t stop, const Json* edit) -> std::optional<std::string> {
        std::string name = edit == nullptr ? NOTHING_ENTERED : nameOfHalf(edit->get<std::string>(), 2 * (j - first) >= stop - first);
        for (size_t l = 0; name == NOTHING_ENTERED && l < earlier.size(); ++l) {
            const Entered& e = earlier[l];
            if (e.bars.empty()) continue;
            const double moved = std::remainder(fix.at("shift").get<double>() * placed.beat - e.shift, std::min(per * placed.beat, e.bar));
            const double ratio = per * placed.beat / e.bar, part = static_cast<double>(stop - first) / std::max(1.0, ratio);
            const double nth = std::floor(static_cast<double>(j - first) / part), middle = static_cast<double>(first) + (nth + 0.5) * part;
            const double t = placed.first + middle * placed.beat - moved;
            size_t bar = 0; // the last bar that began; before the first one the first
            for (size_t b = 0; b < e.bars.size(); ++b) if (e.bars[b].first <= t) bar = b;
            const auto& [start, chord] = e.bars[bar];
            if (chord == nullptr) continue;
            const double length = bar + 1 < e.bars.size() ? e.bars[bar + 1].first - start : e.bar;
            name = nameOfHalf(chord->get<std::string>(), ratio < 1 ? t >= start + length / 2 : 2 * (static_cast<double>(j - first) - nth * part) >= part);
        }
        if (name == NOTHING_ENTERED || name == AS_DETECTED) return std::nullopt;
        return name;
    };
    for (size_t k = 0; k < starts.size(); ++k) {
        const size_t i = static_cast<size_t>(starts[k]), stop = k + 1 < starts.size() ? static_cast<size_t>(starts[k + 1]) : n;
        const Json* edit = detail::member(edits, std::to_string(i));
        Bar bar { i, beats[i], stop < n ? beats[stop] : length, {}, {}, {} };
        for (size_t j = i; j < stop; ++j) {
            if (std::optional<std::string> name = enteredAt(j, i, stop, edit)) { bar.byBeat.push_back({ beats[j], std::move(*name), beats[j], true }); continue; }
            const Json& c = at(beats[j]);
            bar.byBeat.push_back({ beats[j], c.at("chord").get<std::string>(), c.at("t").get<double>() });
        }
        std::vector<Key> plains;
        for (const Beat& b : bar.byBeat) plains.push_back(plain(b.chord));
        bar.main = most(plains); // the chord most of the bar plays, for comparing bars (the count of 144-146 is most's)
        std::vector<std::string> distinct;
        for (const Beat& b : bar.byBeat) if (std::find(distinct.begin(), distinct.end(), b.chord) == distinct.end()) distinct.push_back(b.chord);
        for (size_t c = 0; c < distinct.size(); ++c) bar.label += (c ? " " : "") + distinct[c];
        d.bars.push_back(std::move(bar));
    }
    // a change begins where its chord begins in the analysis: on its beat, or an eighth before it (a pushed chord)
    double before = -std::numeric_limits<double>::infinity(); // the beat before
    for (const Bar& b : d.bars) for (const Beat& s : b.byBeat) {
        if (d.changes.empty() || d.changes.back().chord != s.chord) d.changes.push_back({ s.from > before ? s.from : s.t, s.chord });
        before = s.t;
    }
    std::vector<std::string> labels;
    std::vector<Key> mains;
    for (const Bar& b : d.bars) { labels.push_back(b.label); mains.push_back(b.main); }
    d.sections = findSections(labels, mains);
    // the legend: the patterns that fill most of the track, at most eight, in the order they first appear
    std::vector<std::pair<std::string, size_t>> share; // in the order the names came (no name is an array index)
    for (const Part& s : d.sections) {
        if (s.repeats < 2) continue;
        const auto it = std::find_if(share.begin(), share.end(), [&](const auto& v) { return v.first == s.name; });
        if (it == share.end()) share.emplace_back(s.name, s.bars); else it->second += s.bars;
    }
    std::stable_sort(share.begin(), share.end(), [](const auto& x, const auto& y) { return x.second > y.second; });
    std::vector<std::string> top;
    for (size_t k = 0; k < share.size() && k < 8; ++k) top.push_back(share[k].first);
    for (const Part& s : d.sections)
        if (std::find(top.begin(), top.end(), s.name) != top.end() && std::find(d.names.begin(), d.names.end(), s.name) == d.names.end()) d.names.push_back(s.name);
    d.beats = beats;
    return d;
}

// PROTOKOLL.md section 4c: what native/app/ui/track.js derived (derive above) and read of it at the playhead (draw, 423-445) and in the lane, line by line on the request;
// session-reference.mjs trackView (at the tag web-final) held the page's lines. On the analysis and what derive gives for it: trackView, and Corrections for the song it holds
std::string viewText(const Json& a, const Derived& d) {
    const std::vector<double>& beats = d.beats;
    const std::vector<Bar>& bars = d.bars;
    const std::vector<Part>& sections = d.sections;
    const std::string& meter = a.at("meter").get_ref<const std::string&>();
    const size_t n = beats.size();
    // the answer: what draw() read (423-445) and the lane drew (237-262)
    Json grid_ = Json::array();
    for (const double t : beats) grid_.push_back(t);
    Json tempos = Json::array(); // 433-434: the tempo at the playhead from the beats around it, by the number of beats up to the playhead; none with fewer than ten
    if (n > 9) {
        const bool eighths = meter.size() >= 2 && meter.compare(meter.size() - 2, 2, "/8") == 0;
        for (size_t up = 0; up <= n; ++up) {
            const long long here = std::max(4LL, std::min(static_cast<long long>(n) - 5, static_cast<long long>(up) - 1));
            const Json bpm(detail::jsRound(60.0 * 8 / (beats[static_cast<size_t>(here + 4)] - beats[static_cast<size_t>(here - 4)]) / (eighths ? 3 : 1)));
            tempos.push_back(detail::jsStringOf(&bpm) + " bpm \xC2\xB7 " + meter);
        }
    }
    Json barsOut = Json::array(); // per bar its part (436), its place in the part's pattern (445) and the turn (444)
    for (size_t k = 0; k < bars.size(); ++k) {
        size_t part = 0;
        while (part < sections.size() && !(k >= sections[part].first && k < sections[part].first + sections[part].bars)) ++part;
        const Part& s = sections.at(part); // findSections covers every bar
        Json times = Json::array();
        for (const Beat& b : bars[k].byBeat) times.push_back(b.t);
        barsOut.push_back(Json::object({ { "first", bars[k].first }, { "start", bars[k].start }, { "end", bars[k].end }, { "beats", std::move(times) }, { "label", bars[k].label },
                                         { "part", part }, { "place", (k - s.first) % s.pattern.size() }, { "turn", (k - s.first) / s.pattern.size() + 1 } }));
    }
    Json changesOut = Json::array(); // 428: the beats up to a change
    for (const ChangeAt& c : d.changes)
        changesOut.push_back(Json::object({ { "t", c.t }, { "chord", c.chord }, { "beats", std::count_if(beats.begin(), beats.end(), [&](double b) { return b <= c.t + 0.01; }) } }));
    Json partsOut = Json::array(); // the lane (257-262), the chords sent to chordDisplays (442), 444-445: a part that does not repeat shows no pattern
    for (const Part& s : sections) {
        Json used = Json::array();
        if (s.repeats >= 2) for (const std::string& p : s.pattern) for (const std::string& c : pieces(p)) if (std::find(used.begin(), used.end(), c) == used.end()) used.push_back(c);
        partsOut.push_back(Json::object({ { "start", bars[s.first].start }, { "end", bars[s.first + s.bars - 1].end }, { "name", s.name },
                                          { "pattern", s.repeats >= 2 ? Json(s.pattern) : Json() }, { "repeats", s.repeats }, { "used", std::move(used) } }));
    }
    Json legend = Json::array(); // 162-169: per pattern the text's pieces, the count and the places
    for (const std::string& name : d.names) {
        const Part* first = nullptr;
        size_t count = 0;
        Json places = Json::array();
        for (const Part& s : sections) {
            if (s.name != name) continue;
            if (first == nullptr) first = &s;
            count += s.repeats;
            places.push_back(bars[s.first].start);
        }
        legend.push_back(Json::object({ { "name", name }, { "pattern", first->pattern }, { "count", count }, { "places", std::move(places) } }));
    }
    return detail::stringify(Json::object({ { "beats", std::move(grid_) }, { "tempo", std::move(tempos) }, { "bars", std::move(barsOut) }, { "changes", std::move(changesOut) },
                                            { "sections", std::move(partsOut) }, { "legend", std::move(legend) } }));
}

std::optional<Derived> derivedOf(const Json& r) { // none for a request that is not valid, and where the page threw
    try {
        if (!validView(r)) return std::nullopt;
        return derive(r.at("analysis"), r.at("seconds").get<double>(), r); // the request's shift, tempo, edits and earlier are the page's fix
    } catch (...) { return std::nullopt; }
}

} // namespace

std::string trackView(const std::string& requestJson) {
    try {
        const Json r = detail::parsedText(requestJson);
        const std::optional<Derived> d = derivedOf(r);
        return d ? viewText(r.at("analysis"), *d) : "";
    } catch (...) { return ""; }
}

// ---------- the corrections of the page for the user's own songs (PROTOKOLL.md section 4d): native/app/ui/track.js at a689249, as session-reference.mjs corrections (at the tag web-final) copied it ----------
namespace {

constexpr const char* TRACKS_NAME = "tracks.json";
constexpr const char* TRACKS_DAMAGED_NAME = "tracks.damaged.json";
constexpr const char* TRACKS_NEWER_NAME = "tracks.newer.json";
constexpr const char* TRACKS_FORMAT = "backingtrack-tracks";
constexpr double TRACKS_VERSION = 1;

const std::vector<std::string>& scaleIds() { static const std::vector<std::string> ids = keysOf(music().at("scales")); return ids; } // the page's select (tables().SCALES)

// { shift, tempo?, edits } with shift a whole number, tempo 0.5, 1 or 2, edits { <first beat of a bar>: name } ascending: how the bars lie, and the chords entered in them
std::optional<Json> layerOf(const Json& v) {
    if (!v.is_object()) return std::nullopt;
    const Json& shift = field(v, "shift");
    const Json& edits = field(v, "edits");
    const Json* tempo = detail::member(v, "tempo");
    if (!isWhole(shift) || !edits.is_object()) return std::nullopt;
    if (tempo != nullptr && !(tempo->is_number() && (tempo->get<double>() == 0.5 || tempo->get<double>() == 1 || tempo->get<double>() == 2))) return std::nullopt;
    std::vector<std::pair<unsigned long long, Json>> sorted; // JSON.stringify writes the keys of an index ascending
    for (auto it = edits.begin(); it != edits.end(); ++it) {
        if (!detail::isArrayIndexOf(it.key()) || !isChordName(it.value())) return std::nullopt;
        sorted.emplace_back(std::stoull(it.key()), it.value());
    }
    std::sort(sorted.begin(), sorted.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    Json out = Json::object({ { "shift", num(shift.get<double>()) } });
    if (tempo != nullptr) out["tempo"] = num(tempo->get<double>());
    Json byBar = Json::object();
    for (auto& [bar, name] : sorted) byBar[std::to_string(bar)] = std::move(name);
    out["edits"] = std::move(byBar);
    return out;
}
// the keys the page's selects offer: a root of the generator's, and the modes the analysis finds
bool isTrackKey(const Json& key) {
    return key.is_object() && oneOf(field(key, "root"), music().at("roots")) && oneOf(field(key, "mode"), Json::array({ "major", "minor", "dorian" }));
}
// A correction as the page held it (track.js 27, 252-258), in the order the core writes it: a layer as above, then earlier? (the layers with the chords entered before the
// "one" or the tempo was moved, the newest last), scale? (an id of the page's select), key? { root, mode }. Nothing else is one.
std::optional<Json> fixOf(const Json& v) {
    std::optional<Json> out = layerOf(v);
    if (!out) return std::nullopt;
    if (const Json* earlier = detail::member(v, "earlier"); earlier != nullptr) {
        if (!earlier->is_array()) return std::nullopt;
        Json layers = Json::array();
        for (const Json& e : *earlier) {
            std::optional<Json> layer = layerOf(e);
            if (!layer) return std::nullopt;
            layers.push_back(std::move(*layer));
        }
        if (!layers.empty()) (*out)["earlier"] = std::move(layers);
    }
    if (const Json* scale = detail::member(v, "scale"); scale != nullptr) {
        if (!oneOf(*scale, scaleIds())) return std::nullopt;
        (*out)["scale"] = *scale;
    }
    if (const Json* key = detail::member(v, "key"); key != nullptr) {
        if (!isTrackKey(*key)) return std::nullopt;
        (*out)["key"] = Json::object({ { "root", key->at("root") }, { "mode", key->at("mode") } });
    }
    return out;
}
// The "one" or the tempo moved: the chords entered so far go to `earlier`, where they move with their bars; back where the last ones were entered they are the current ones again
void moveBars(Json& fix, const Json& shift, const Json* tempo) {
    Json earlier = field(fix, "earlier").is_array() ? fix.at("earlier") : Json::array();
    if (!fix.at("edits").empty()) {
        Json layer = Json::object({ { "shift", fix.at("shift") } });
        if (const Json* t = detail::member(fix, "tempo")) layer["tempo"] = *t;
        layer["edits"] = fix.at("edits");
        earlier.push_back(std::move(layer));
    }
    fix["shift"] = shift;
    if (tempo != nullptr) fix["tempo"] = *tempo;
    fix["edits"] = Json::object();
    const auto counted = [](const Json& v) { const Json* t = detail::member(v, "tempo"); return t != nullptr ? t->get<double>() : 1.0; };
    if (!earlier.empty() && earlier.back().at("shift") == fix.at("shift") && counted(earlier.back()) == counted(fix)) {
        fix["edits"] = earlier.back().at("edits");
        earlier.erase(earlier.size() - 1);
    }
    fix["earlier"] = std::move(earlier); // fixOf leaves an empty one out
}
Json noFix() { return Json::object({ { "shift", 0 }, { "edits", Json::object() } }); } // track.js 27, 313

Json entryOf(const std::string& name, double seconds, const Json& fix) { return Json::object({ { "name", name }, { "seconds", num(seconds) }, { "fix", fix } }); }
// The tie the page used (track.js 34): the file's name and its length in whole seconds, so a moved file keeps its corrections, and two files of one name and length share them.
// shortcut: a new analysis of the same file that moves its beats or bars (another model, a fix of the analysis) leaves the entered chords on the bar numbers of the old one,
// where they then name other bars, upgrade: keep a mark of the analysis with the entry and drop the chords when it differs
size_t tieOf(const Json& tracks, const std::string& name, double seconds) { // the first entry of the song, tracks.size() for none
    size_t i = 0;
    while (i < tracks.size() && !(tracks[i].at("name") == name && tracks[i].at("seconds").get<double>() == seconds)) ++i;
    return i;
}
std::string tracksText(const Json& tracks) { return detail::stringify(Json::object({ { "format", TRACKS_FORMAT }, { "version", num(TRACKS_VERSION) }, { "tracks", tracks } })); }

// tracks.json as read: its usable entries (an entry that is not usable is left out, as profiles.json's reader leaves out a node), and what the view names; a damaged or newer
// text is kept for tracks.damaged.json or tracks.newer.json (PROTOKOLL.md section 4d, as profiles.json in section 3a)
struct LoadedTracks { Json tracks = Json::array(); Json problem; std::string keep; Json version; };
LoadedTracks loadTracks(const Stored& stored) {
    if (stored.unreadable) return { Json::array(), "unreadable", "", Json() };
    if (!stored.text) return {};
    const Json raw = detail::parsedText(*stored.text);
    const Json& list = field(raw, "tracks");
    // the format's name and a version above this one's: newer, also in a shape this version cannot read (none of its entries then)
    const Json* version = detail::member(raw, "version");
    const bool named = field(raw, "format") == TRACKS_FORMAT;
    const bool newer = named && version != nullptr && version->is_number() && version->get<double>() > TRACKS_VERSION;
    if (!named || !list.is_array()) return { Json::array(), newer ? "newer" : "damaged", *stored.text, newer ? *version : Json() };
    LoadedTracks out;
    for (const Json& e : list) {
        const Json& seconds = field(e, "seconds");
        const std::optional<Json> fix = fixOf(field(e, "fix"));
        if (field(e, "name").is_string() && isWhole(seconds) && seconds.get<double>() >= 0 && fix) out.tracks.push_back(entryOf(e.at("name").get<std::string>(), seconds.get<double>(), *fix));
    }
    if (newer) { out.problem = "newer"; out.keep = *stored.text; out.version = *version; }
    return out;
}

// A chord entered in a bar, or in one half of it (1, 2; 0: the whole bar): the other half keeps what it has. Stored in the shortest form: two equal halves are a whole bar,
// and as detected is nothing entered where no earlier layer could hold another chord
void enter(Json& fix, const Bar& bar, int half, std::string name) {
    Json& edits = fix["edits"];
    const std::string key = std::to_string(bar.first);
    if (name == AS_DETECTED && !fix.contains("earlier")) name = NOTHING_ENTERED;
    std::string first = name, second = name;
    if (half != 0) {
        const Json* was = detail::member(edits, key);
        const std::vector<std::string> names = was != nullptr ? pieces(was->get<std::string>()) : std::vector<std::string> { NOTHING_ENTERED };
        (half == 1 ? second : first) = names.size() > 2 ? NOTHING_ENTERED : half == 1 ? names.back() : names.front();
    }
    if (first == second && first == NOTHING_ENTERED) edits.erase(key);
    else edits[key] = first == second ? first : first + " " + second;
}
bool halves(const Bar& bar) { return bar.byBeat.size() >= 4 && bar.byBeat.size() % 2 == 0; } // whether it can hold a chord for each half
// its beats, or those of one half (1, 2)
std::pair<size_t, size_t> beatsOf(const Bar& bar, int half) { const size_t n = bar.byBeat.size(); return { half == 2 ? n / 2 : 0, half == 1 ? n / 2 : n }; }
bool byHand(const Bar& bar, int half) {
    const auto [from, to] = beatsOf(bar, half);
    return std::any_of(bar.byBeat.begin() + static_cast<std::ptrdiff_t>(from), bar.byBeat.begin() + static_cast<std::ptrdiff_t>(to), [](const Beat& b) { return b.hand; });
}
using Names = std::vector<std::string>; // a bar's chords: of the whole bar and, where it can be halved, of each half
std::vector<Names> namesOf(const Derived& d) {
    std::vector<Names> out;
    for (const Bar& bar : d.bars) {
        Names names { bar.label };
        for (int half = 1; half <= 2 && halves(bar); ++half) {
            const auto [from, to] = beatsOf(bar, half);
            std::string name;
            for (size_t b = from; b < to; ++b) if (b == from || bar.byBeat[b].chord != bar.byBeat[b - 1].chord) name += (b > from ? " " : "") + bar.byBeat[b].chord;
            names.push_back(std::move(name));
        }
        out.push_back(std::move(names));
    }
    return out;
}
// The other rounds of the part that bar `k` lies in: their bars at its place in the pattern where the same stands, in the whole bar or in the same half
std::vector<size_t> otherRounds(const Derived& d, const std::vector<Names>& names, size_t k, size_t half) {
    std::vector<size_t> out;
    if (half >= names[k].size()) return out;
    const Part* part = nullptr;
    for (const Part& p : d.sections) if (p.first <= k) part = &p; // they cover every bar
    for (size_t b = part->first + (k - part->first) % part->pattern.size(); b < part->first + part->bars; b += part->pattern.size())
        if (b != k && half < names[b].size() && names[b][half] == names[k][half]) out.push_back(b);
    return out;
}
// PROTOKOLL.md section 4d, chords(): `d` as the corrections have it, `read` without the chords entered (the same bars)
std::string windowText(const Derived& d, const Derived& read) {
    const std::vector<Names> now = namesOf(d), found = namesOf(read);
    Json out = Json::array();
    for (size_t k = 0; k < d.bars.size(); ++k) {
        Json hand = Json::array(), others = Json::array();
        for (size_t half = 0; half < now[k].size(); ++half) {
            hand.push_back(byHand(d.bars[k], static_cast<int>(half)));
            others.push_back(otherRounds(d, now, k, half).size());
        }
        out.push_back(Json::object({ { "now", now[k] }, { "read", found[k] }, { "hand", std::move(hand) }, { "others", std::move(others) } }));
    }
    return detail::stringify(out);
}

} // namespace

struct Corrections::Memory {
    bool loaded = false;  // a song was given
    std::string name;     // its file's name
    double seconds = 0;   // its length in seconds, as the shell gives it (the decoded file's)
    double whole = 0;     // Math.round(seconds): with the name the tie of its corrections (track.js 34)
    Json analysis;        // as the shell gave it, read (null: not JSON)
    Json fix = noFix();   // its corrections
    Json tracks = Json::array(); // tracks.json as last read or written: every song's entry
    Json problem;         // what the view's storage.tracks names: null, unreadable, damaged, damagedKept, newer, newerKept
    Json version;         // the version of a newer tracks.json
    std::string keep;     // the text of a damaged or newer tracks.json, while it is not kept yet
    bool notStored = false; // the corrections shown are not all in tracks.json: a write failed, or tracks.json could not be read
    Json legacy;          // what the take-over did, until the next change
    std::string view;     // what view() gives
    std::string chords = "[]"; // what chords() gives

    const Json& keyInForce() const { const Json* k = detail::member(fix, "key"); return k != nullptr ? *k : field(analysis, "key"); }
    Json scaleInForce() const { // track.js 319: fix.scale ?? a.scale; with a key of another mode chosen that mode's first scale, as the analysis gives one per mode
        if (const Json* s = detail::member(fix, "scale")) return *s;
        const Json& mode = field(keyInForce(), "mode");
        if (mode != field(field(analysis, "key"), "mode"))
            for (const auto& [scale, of] : music().at("scaleModes").items()) if (of == mode) return scale;
        return field(analysis, "scale");
    }
    // A chord's name (or the two of a bar's halves) with its root as the key in force spells it: the analysis names the twelve roots one way (chordName), the wheel the key's,
    // and the view compares names
    Json spelled(const Json& chord) const {
        const Json& key = keyInForce();
        if (!chord.is_string() || !detail::isValidKeyValue(key)) return chord;
        const std::vector<std::string> names = pieces(chord.get_ref<const std::string&>());
        std::string out;
        for (size_t k = 0; k < names.size(); ++k) {
            const size_t root = rootOf(names[k]);
            if (k > 0) out += ' ';
            out += root == 0 ? names[k] : detail::spelledNames(key)[detail::noteToPcOf(names[k].substr(0, root))] + names[k].substr(root);
        }
        return out;
    }
    Json request() const { // track.js 87: the request derive() sent, its chords' names in the key's spelling
        Json r = Json::object({ { "analysis", analysis }, { "seconds", seconds }, { "shift", fix.at("shift") } });
        if (const Json* tempo = detail::member(fix, "tempo")) r["tempo"] = *tempo;
        r["edits"] = fix.at("edits");
        if (const Json* earlier = detail::member(fix, "earlier")) r["earlier"] = *earlier;
        if (field(analysis, "chords").is_array())
            for (Json& c : r["analysis"]["chords"]) if (detail::member(c, "chord") != nullptr) c["chord"] = spelled(c.at("chord"));
        for (Json& chord : r["edits"]) chord = spelled(chord);
        if (r.contains("earlier")) for (Json& e : r["earlier"]) for (Json& chord : e["edits"]) chord = spelled(chord);
        return r;
    }
    Json barChords() const { // the chords the page offers for a bar: the twelve roots, major, then minor
        Json out = Json::array();
        for (const bool minor : { false, true }) for (int root = 0; root < 12; ++root) out.push_back(spelled(chordName(root, minor)));
        return out;
    }
    void rebuild() {
        const Json head = Json::object({ { "fix", loaded ? fix : Json() }, { "scale", loaded ? scaleInForce() : Json() }, { "barChords", loaded ? barChords() : Json() },
                                         { "storage", Json::object({ { "tracks", problem }, { "version", version }, { "notStored", notStored } }) }, { "legacy", legacy } });
        Json r = loaded ? request() : Json();
        const std::optional<Derived> d = derivedOf(r);
        std::string text = detail::stringify(head);
        text.pop_back(); // its closing brace: trackView's text goes in as it is
        view = text + ",\"view\":" + (d ? viewText(r.at("analysis"), *d) : std::string("null")) + "}";
        r["edits"] = Json::object();
        r.erase("earlier");
        const std::optional<Derived> read = d ? derivedOf(r) : std::nullopt;
        chords = read ? windowText(*d, *read) : "[]";
    }
    // the song's corrections into tracks.json (track.js 104 wrote them at every change); never over a text that could not be read, a damaged or newer one kept first
    void store(Storage& storage) {
        Json next = tracks;
        const size_t i = tieOf(next, name, whole);
        if (i < next.size()) next[i] = entryOf(name, whole, fix); else next.push_back(entryOf(name, whole, fix));
        notStored = true; // until a write holds
        if (problem == "unreadable") return;
        if (problem == "damaged" || problem == "newer") {
            if (!written(storage, problem == "damaged" ? TRACKS_DAMAGED_NAME : TRACKS_NEWER_NAME, keep)) return;
            problem = problem.get<std::string>() + "Kept";
            keep.clear();
        }
        if (!written(storage, TRACKS_NAME, tracksText(next))) return;
        tracks = std::move(next);
        notStored = false;
    }
    // The take-over of what the page kept in the WebView's storage: `entries` { key: text } as localStorage gives them. Each key btg.track.<name>.<whole seconds> is said:
    // taken; stored (tracks.json holds the song already); damaged (its text is no correction); failed (the storage could not be read or written, tracks.json or the song's
    // load had a problem, or the song shown holds corrections not stored). Other keys are not the page's corrections: not said. Like Session's importLegacy (PROTOKOLL.md
    // section 3a): nothing over a stored correction, nothing twice, and a write that fails takes nothing.
    bool takeOver(const Json& a, Storage& storage) {
        const Json& entries = field(a, "entries");
        if (!entries.is_object()) return false;
        for (const Json& text : entries) if (!text.is_string()) return false;
        struct Found { std::string key, name; double seconds; std::optional<Json> fix; };
        std::vector<Found> found;
        for (auto it = entries.begin(); it != entries.end(); ++it) {
            const std::string& key = it.key();
            const size_t dot = key.rfind('.');
            if (key.rfind("btg.track.", 0) != 0 || dot == std::string::npos || dot < 10 || !detail::isArrayIndexOf(key.substr(dot + 1))) continue;
            found.push_back({ key, key.substr(10, dot - 10), std::stod(key.substr(dot + 1)), fixOf(detail::parsedText(it.value().get<std::string>())) });
        }
        Json said = Json::object();
        if (!found.empty()) {
            LoadedTracks base;
            try { base = loadTracks(readStored(storage, TRACKS_NAME)); } catch (...) { base.problem = "unreadable"; }
            // a damaged or newer text kept aside (damagedKept, newerKept) leaves tracks.json this version's: not doubtful
            const bool doubtful = !base.problem.is_null() || (loaded && (problem == "unreadable" || problem == "damaged" || problem == "newer"));
            Json next = std::move(base.tracks);
            std::optional<Json> mine; // the song shown, taken
            for (const Found& f : found) {
                const bool shown = loaded && f.name == name && f.seconds == whole;
                const char* what = !f.fix ? "damaged" : doubtful ? "failed" : tieOf(next, f.name, f.seconds) < next.size() ? "stored" : shown && notStored ? "failed" : "taken";
                said[f.key] = what;
                if (std::string(what) != "taken") continue;
                next.push_back(entryOf(f.name, f.seconds, *f.fix));
                if (shown) mine = f.fix;
            }
            const bool taking = std::any_of(said.begin(), said.end(), [](const Json& v) { return v == "taken"; });
            if (taking && !written(storage, TRACKS_NAME, tracksText(next))) {
                for (Json& v : said) if (v == "taken") v = "failed";
            } else if (taking) {
                tracks = std::move(next);
                if (mine) fix = std::move(*mine);
            }
        }
        legacy = std::move(said);
        rebuild();
        return true;
    }
};

Corrections::Corrections(Storage& storage) : storage_(storage), memory_(std::make_unique<Memory>()) {
    try { memory_->rebuild(); } catch (...) {}
}

Corrections::~Corrections() = default;

void Corrections::load(const std::string& name, double seconds, const std::string& analysisJson) {
    try {
        Memory& m = *memory_;
        LoadedTracks read;
        try { read = loadTracks(readStored(storage_, TRACKS_NAME)); } catch (...) { read = { Json::array(), "unreadable", "", Json() }; }
        const double whole = detail::jsRound(seconds);
        const size_t i = tieOf(read.tracks, name, whole);
        m.fix = i < read.tracks.size() ? read.tracks[i].at("fix") : noFix(); // track.js 313
        m.loaded = true;
        m.name = name;
        m.seconds = seconds;
        m.whole = whole;
        m.analysis = detail::parsedText(analysisJson);
        m.tracks = std::move(read.tracks);
        m.problem = std::move(read.problem);
        m.version = std::move(read.version);
        m.keep = std::move(read.keep);
        m.notStored = false;
        m.legacy = Json();
        m.rebuild();
    } catch (...) {}
}

// The page's controls (track.js 107-113, 251-258) as actions; the rules as the page had them, refused where the page could not send the action (no song, an unknown action,
// a field of another kind, a scale its select does not have, a name trackView refuses) and nothing changed where its select reports no change
bool Corrections::apply(const std::string& actionJson) {
    try {
        const Json a = detail::parsedText(actionJson);
        if (!a.is_object() || !field(a, "action").is_string()) return false;
        const std::string& action = a.at("action").get_ref<const std::string&>();
        Memory& m = *memory_;
        if (action == "importLegacy") return m.takeOver(a, storage_);
        if (!m.loaded) return false;
        Json fix = m.fix;
        if (action == "enterChord") { // 107-113: the bar of the place last sought (the action's `at`), from the bars the view shows
            const Json& at = field(a, "at");
            const Json& chord = field(a, "chord");
            const Json* part = detail::member(a, "half");
            const Json* others = detail::member(a, "others");
            if (!at.is_number() || !isChordName(chord) || chord == NOTHING_ENTERED) return false;
            if (part != nullptr && !(part->is_number() && (*part == 1 || *part == 2))) return false;
            if (others != nullptr && !others->is_boolean()) return false;
            const int half = part != nullptr ? part->get<int>() : 0;
            const std::string& name = chord.get_ref<const std::string&>();
            if (half != 0 && (name.empty() || name.find(' ') != std::string::npos)) return false;
            const Json r = m.request();
            if (!validView(r)) return false;
            const Derived d = derive(r.at("analysis"), m.seconds, r); // throws where trackView gives nothing (an analysis without chords): no bars shown, nothing entered
            if (d.bars.empty()) return false; // 110
            const auto found = std::find_if(d.bars.begin(), d.bars.end(), [&](const Bar& b) { return at.get<double>() < b.end; }); // 109
            const size_t bar = std::min(static_cast<size_t>(found - d.bars.begin()), d.bars.size() - 1);
            if ((half != 0 && !halves(d.bars[bar])) || (name == AS_DETECTED && !byHand(d.bars[bar], half))) return false;
            std::vector<size_t> into { bar };
            if (others != nullptr && *others == true) for (const size_t b : otherRounds(d, namesOf(d), bar, static_cast<size_t>(half))) into.push_back(b);
            for (const size_t b : into) if (name != AS_DETECTED || byHand(d.bars[b], half)) enter(fix, d.bars[b], half, name);
        } else if (action == "oneBack" || action == "oneOn") { // 253-254: the bars move, and the entered chords with them
            moveBars(fix, num(fix.at("shift").get<double>() + (action == "oneOn" ? 1 : -1)), nullptr);
        } else if (action == "tempoHalf" || action == "tempoDouble") { // 256-257: the "one" is as found again
            const Json& tempo = field(fix, "tempo");
            const bool half = action == "tempoHalf";
            const Json next = tempo.is_number() && tempo.get<double>() == (half ? 2 : 0.5) ? num(1) : num(half ? 0.5 : 2);
            moveBars(fix, num(0), &next);
        } else if (action == "setScale") { // 252
            const Json& scale = field(a, "scale");
            if (!oneOf(scale, scaleIds()) || scale == m.scaleInForce()) return false; // the select reports no change to the scale it shows
            fix["scale"] = scale;
        } else if (action == "setKey") { // the chords stay as they were read; a scale chosen before holds as long as it is one of the key's mode
            const Json& key = field(a, "key");
            const Json& found = field(m.analysis, "key");
            if (!isTrackKey(key) || !detail::isValidKeyValue(found)) return false;
            const auto same = [&](const Json& k) { return k.at("mode") == key.at("mode") && detail::noteToPcOf(k.at("root")) == detail::noteToPcOf(key.at("root")); };
            if (same(m.keyInForce())) return false; // the selects report no change to the key they show
            if (key.at("mode") != m.keyInForce().at("mode"))
                if (const Json* scale = detail::member(fix, "scale"); scale != nullptr && field(music().at("scaleModes"), scale->get<std::string>().c_str()) != key.at("mode")) fix.erase("scale");
            if (same(found)) fix.erase("key"); else fix["key"] = key;
        } else if (action == "reset") fix = noFix(); // 258
        else return false;
        std::optional<Json> next = fixOf(fix);
        if (!next || detail::stringify(*next) == detail::stringify(m.fix)) return false;
        m.fix = std::move(*next);
        m.legacy = Json();
        m.store(storage_);
        m.rebuild();
        return true;
    } catch (...) { return false; }
}

std::string Corrections::view() const { try { return memory_->view; } catch (...) { return ""; } }
std::string Corrections::chords() const { try { return memory_->chords; } catch (...) { return "[]"; } }

std::string Corrections::displays(const std::string& requestJson) const {
    try {
        const Memory& m = *memory_;
        Json r = detail::parsedText(requestJson);
        if (!m.loaded || !r.is_object()) return chordDisplays(requestJson);
        r["scale"] = m.scaleInForce();
        if (const Json* key = detail::member(m.fix, "key")) r["key"] = *key;
        return chordDisplays(detail::stringify(r));
    } catch (...) { return ""; }
}

// PROTOKOLL.md section 3: the audition's export, in sound.json's order and form, so that it lays over that file's entries (the web's page exported every value of the
// chosen voices as a plain number; after Phase 9 sound.json is the source)
// A sound sample's song (the NAM profiles' and the synth's, sound.json amps.probes and synth.probes): the start state's track for the fields a track
// needs, then the template's style, key, tempo, chords and parts; every layer off (the caller switches its own on)
static Json probeTrack(const Json& tpl) {
    const Json fresh = startState(1);
    Json t = fresh.at("track");
    t.erase("progressions");
    const Json& style = preset(tpl.at("style").get<std::string>());
    t["tags"] = style.at("tags");
    t["bpm"] = tpl.at("bpm");
    t["key"] = Json::object({ { "root", tpl.at("root") }, { "mode", tpl.at("mode") } });
    t["meter"] = Json::array({ 4, 4 });
    t["timbre"] = Json::object();
    t["fullness"] = 0.5;
    for (const char* field : { "band", "keys" }) t.erase(field); // the samples keep the notes their profiles were judged by
    t["seed"] = 1;
    t["jobs"]["chords"] = "barre";
    t["jobs"]["lead"] = "melody";
    Json sections = Json::array();
    size_t length = 0;
    for (const Json& p : tpl.at("parts")) {
        Json part = Json::object({ { "type", p.at("type") }, { "bars", p.at("bars") }, { "transition", "none" }, { "crash", false } });
        if (p.contains("level")) part["level"] = p.at("level");
        sections.push_back(std::move(part));
        length += p.at("bars").get<size_t>();
    }
    Json bars = Json::array();
    const Json& chords = tpl.at("chords");
    for (size_t i = 0; i < length; ++i)
        bars.push_back(Json::object({ { "chord", Json::object({ { "root", chords.at(i % chords.size()).at(0) }, { "quality", chords.at(i % chords.size()).at(1) } }) }, { "beats", 4 } }));
    t["bars"] = std::move(bars);
    t["length"] = length;
    Json feel = music().at("form").at("feelDefaults");
    feel["pauses"] = 0;
    t["form"] = Json::object({ { "sections", std::move(sections) }, { "feel", std::move(feel) } });
    for (auto it = t["layers"].begin(); it != t["layers"].end(); ++it) it.value() = false;
    return t;
}

Session::Probe Session::probe(const std::string& requestJson) const {
    try {
        const Json r = detail::parsedText(requestJson);
        const Memory& m = *memory_;
        // the synth's sample (docs/superpowers/plans/2026-12-20-synth-model-d.md, Task 8): the layer alone on the Model D with the session's values (or the
        // first preset of its kind), its tuning and its sound, so that a knob turned while it plays changes nothing but that value
        Json tuning = tuningOf(m.state, m.tuned, m.namSettings, false); // a sample sounds the same in every style
        if (const Json& synth = field(r, "synth"); !synth.is_null()) {
            if (!oneOf(synth, synthLayers())) return {};
            const std::string layer = synth.get<std::string>();
            Json t = probeTrack(detail::synthData().at("probes").at(layer));
            t["layers"][layer] = true;
            t["voices"][layer] = modelDVoice(layer);
            t["jobs"]["lead"] = "melody";
            const Json* synths = detail::member(m.state, "synths");
            const Json* own = synths != nullptr ? detail::member(*synths, layer) : nullptr;
            const Json* values = own != nullptr ? detail::member(*own, "values") : nullptr;
            tuning["synth/" + layer] = detail::synthTuningValues(values != nullptr ? *values : detail::firstSynthPreset(layer).at("values"));
            const Json fresh = startState(1);
            Json levels = m.state;
            levels["mix"] = fresh.at("mix");
            levels["pan"] = fresh.at("pan");
            return { dump(t), dump(tuning), dump(detail::resolveTrackTimbre(m.state.at("track"))), dump(levels) };
        }
        const Json& id = field(r, "id");
        if (!detail::namIdText(id) || detail::playableNam(m.library, id.get<std::string>()) == nullptr) return {};
        const auto known = std::find_if(m.nams.begin(), m.nams.end(), [&](const Json& n) { return n.value("id", "") == id.get<std::string>(); });
        const Json tags = known != m.nams.end() ? known->value("tags", Json::array()) : Json::array();
        const auto& sd = detail::soundData();
        const bool bass = !tags.empty() && std::all_of(tags.begin(), tags.end(), [&](const Json& t) { return t.is_string() && sd.namBassTags.count(t.get<std::string>()) > 0; });
        const std::string kind = bass ? "bass" : "guitar";
        // the sample: the one asked for, else the settings' one, if it has this kind; else the kind's mix
        const auto fits = [&](const Json& p) { return p.is_string() && namProbes().contains(p.get<std::string>()) && namProbes().at(p.get<std::string>()).contains(kind); };
        const Json& asked = field(r, "probe");
        const std::string which = fits(asked) ? asked.get<std::string>() : fits(m.namSettings.value("probe", Json())) ? m.namSettings.at("probe").get<std::string>() : "mix";
        const Json& tpl = namProbes().at(which).at(kind);
        const Json fresh = startState(1); // the sample's levels: none of the session's (its band's levels)
        Json t = probeTrack(tpl);
        const bool full = m.namSettings.value("quality", "") == "full";
        for (const Json& layer : tpl.at("layers")) {
            const std::string l = layer.get<std::string>();
            t["layers"][l] = true;
            t["voices"][l] = Json::object({ { "id", "sample" }, { "variant", l == "bass" ? tpl.value("bass", std::string("finger")) : std::string("guitar") } });
            const detail::AmpKnobs start = detail::namStartKnobs(m.library, m.nams, l, id); // as it plays once chosen
            Json amp = Json::object({ { "preset", -1 }, { "gain", num((start.gain - 0.5) * 48) }, { "tone", num((start.tone - 0.5) * 24) }, { "mix", 1 }, { "nam", num(std::stod(id.get<std::string>())) } });
            if (full) amp["full"] = 1;
            tuning["amp/" + l] = std::move(amp);
        }
        Json levels = m.state;
        levels["mix"] = fresh.at("mix");
        levels["pan"] = fresh.at("pan");
        return { dump(t), dump(tuning), dump(detail::resolveTrackTimbre(t)), dump(levels) };
    } catch (...) { return {}; }
}

std::string Session::namTagsOf(const std::string& namesJson, const std::string& title) {
    try {
        return detail::stringify(detail::namTagsFrom(detail::parsedText(namesJson), title));
    } catch (...) { return "[]"; }
}

std::string Session::namWithTone(const std::string& toneId) const {
    try {
        for (const Json& e : memory_->nams) {
            const Json* origin = detail::member(e, "origin");
            if (origin == nullptr || !origin->is_object() || origin->value("source", "") != "tone3000") continue;
            const Json& tone = detail::orNull(detail::member(*origin, "toneId"));
            const std::string named = tone.is_string() ? tone.get<std::string>() : tone.is_number_integer() ? std::to_string(tone.get<long long>()) : "";
            if (named == toneId && !toneId.empty() && detail::playableNam(memory_->library, e.at("id").get<std::string>()) != nullptr) return e.at("id").get<std::string>();
        }
    } catch (...) {}
    return "";
}

std::string Session::tunablesFile() const {
    try {
        const Json &tuned = memory_->tuned, fine = fineOf(memory_->state);
        Json out = Json::object();
        for (auto key = tunableTables().begin(); key != tunableTables().end(); ++key) {
            if (!tuned.contains(key.key())) continue;
            for (auto name = key.value().begin(); name != key.value().end(); ++name) {
                const Json* held = detail::member(tuned.at(key.key()), name.key());
                if (held == nullptr || numberOf(*held) == numberOf(usualValue(fine, key.key(), name.key(), name.value()))) continue;
                Json spec = name.value();
                spec["value"] = *held;
                out[key.key()][name.key()] = std::move(spec);
            }
        }
        return detail::stringify(out, 2);
    } catch (...) { return ""; }
}

// profiles.js 299-312 for a row's key; `name` stands for the translations the web takes for the session, a factory profile and "mine"
std::string Session::exportFile(const std::string& key, const std::string& name) const {
    try {
        const Memory& m = *memory_;
        Json data;
        if (key == "session") data = detail::makeProfileFile(Json::object({ { "name", name }, { "parts", detail::captureParts(detail::readSession(m.state), Json()) } }));
        else if (key == "mine") data = detail::makeFolderFile(Json::object({ { "name", name }, { "items", m.tree.at("items") }, { "backup", true } }));
        else if (key.rfind("factory:", 0) == 0 && oneOf(Json(key.substr(8)), styleIds()))
            data = detail::makeProfileFile(Json::object({ { "name", name }, { "parts", detail::factoryParts(key.substr(8)) } }));
        else {
            const Json f = detail::find(m.tree, Json(key));
            if (f.is_null()) return ""; // no row, or "factory" (its exchange box is hidden: 425)
            data = f.at("node").at("type") == "profile" ? detail::makeProfileFile(f.at("node")) : detail::makeFolderFile(f.at("node"));
        }
        if (data.at("format") == "backingtrack-folder" && data.at("items").empty()) return ""; // 312, 315: ui.profileNothing
        return detail::stringify(data, 2);
    } catch (...) { return ""; } // no input is known that reaches it
}

} // namespace btg
