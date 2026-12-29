// The parts of a profile, the profile files, the factory profiles, the session as parts and the last session (profiles.h), line by line from
// core/profile-parts.js, core/profile.js, ui/profile-factory.js, ui/profile-session.js and ui/session-store.js, on JSON values.
// native/core/tests/test_logic.cpp holds them to the frozen cases of the web app's functions (written by native/tools/export-logic.mjs at the tag web-final, Task 30a).
#include "profiles.h"

#include "form_internal.h"
#include "generator_internal.h"
#include "harmony.h"
#include "sound_data.h"
#include "sound_model.h"
#include "synth_values.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <optional>
#include <set>
#include <stdexcept>
#include <unordered_set>

extern const unsigned char btg_grooves_json[]; // native/core/data/grooves.json, embedded by CMake
extern const unsigned int btg_grooves_json_size;

namespace btg::detail {
namespace {

constexpr size_t MAX_BARS = 512;
constexpr double MAX_SEED = 4294967295.0;

const Json& music() { return musicTable(); }

// ---------- the JavaScript's strings (UTF-8; a lone surrogate is kept as its three bytes, WTF-8) ----------

std::vector<char32_t> decode(const std::string& s) { // a byte that starts no valid sequence is U+FFFD
    std::vector<char32_t> out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const auto b = static_cast<unsigned char>(s[i]);
        const size_t n = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
        char32_t cp = n == 1 ? b : n == 2 ? b & 0x1F : n == 3 ? b & 0x0F : b & 0x07; // the bits of the lead byte
        bool good = n != 0 && i + n <= s.size();
        for (size_t k = 1; good && k < n; ++k) {
            const auto c = static_cast<unsigned char>(s[i + k]);
            good = (c >> 6) == 2;
            cp = (cp << 6) | (c & 0x3F);
        }
        if (good && n == 4) good = cp >= 0x10000 && cp <= 0x10FFFF;
        if (good && n == 3) good = cp >= 0x800;
        if (good && n == 2) good = cp >= 0x80;
        if (!good) { out.push_back(0xFFFD); ++i; continue; }
        out.push_back(cp);
        i += n;
    }
    return out;
}
void encode(std::string& out, char32_t cp) {
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) { out += static_cast<char>(0xC0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { out += static_cast<char>(0xE0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
    else { out += static_cast<char>(0xF0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); out += static_cast<char>(0x80 | (cp & 0x3F)); }
}
std::string encode(const std::vector<char32_t>& cps, size_t from, size_t to) {
    std::string out;
    for (size_t i = from; i < to; ++i) encode(out, cps[i]);
    return out;
}
// the white space of String.prototype.trim: WhiteSpace and LineTerminator of ECMAScript
bool isJsSpace(char32_t c) {
    return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000 || c == 0xFEFF;
}

// ---------- values ----------

bool isObject(const Json& v) { return v.is_object(); }                          // typeof 'object', not null, no array (the profile files' isObject)
bool isNumber(const Json* v) { return v != nullptr && v->is_number(); }
bool isInteger(const Json* v) { return isNumber(v) && std::isfinite(v->get<double>()) && std::floor(v->get<double>()) == v->get<double>(); } // Number.isInteger
bool num01(const Json& v) { return v.is_number() && v.get<double>() >= 0 && v.get<double>() <= 1; }                                           // NaN and Infinity fall through
bool isFiniteNumber(const Json* v) { return isNumber(v) && std::isfinite(v->get<double>()); }
const std::vector<std::string>& partIds() { static const std::vector<std::string> ids { "harmony", "tempo", "rhythm", "style", "sound", "voices", "layers", "mixer", "variant", "form" }; return ids; }
const std::vector<std::string>& chordColors() { static const std::vector<std::string> ids = keysOf(music().at("chordColors").at("table")); return ids; } // CHORD_COLORS
const Json& meterGrid() { return music().at("meterGrid"); }

} // namespace

// ---------- shared (profiles.h) ----------

const Json* member(const Json& object, const std::string& key) {
    if (!object.is_object()) return nullptr;
    const auto found = object.find(key);
    return found == object.end() ? nullptr : &*found;
}
const Json& orNull(const Json* v) { static const Json none; return v == nullptr ? none : *v; }
bool truthy(const Json& v) {
    switch (v.type()) {
    case Json::value_t::null: return false;
    case Json::value_t::boolean: return v.get<bool>();
    case Json::value_t::string: return !v.get_ref<const std::string&>().empty();
    case Json::value_t::array: case Json::value_t::object: return true;
    default: return v.get<double>() != 0;
    }
}
Json num(double v) { return std::floor(v) == v && std::fabs(v) < 9007199254740992.0 ? Json(static_cast<std::int64_t>(v)) : Json(v); }
double numberOf(const Json& v) {
    if (!v.is_number()) throw std::invalid_argument("a number is expected");
    return v.get<double>();
}
bool oneOf(const Json& v, const std::vector<std::string>& list) { return v.is_string() && std::find(list.begin(), list.end(), v.get_ref<const std::string&>()) != list.end(); }
std::vector<std::string> keysOf(const Json& object) {
    std::vector<std::string> out;
    for (auto it = object.begin(); it != object.end(); ++it) out.push_back(it.key());
    return out;
}
const std::vector<std::string>& layerIds() { static const std::vector<std::string> ids = keysOf(music().at("layers")); return ids; }
const std::vector<std::string>& voiceLayers() { static const std::vector<std::string> ids = keysOf(music().at("voices")); return ids; }
const std::vector<std::string>& mixNames() { static const std::vector<std::string> ids = [] { std::vector<std::string> out = layerIds(); out.push_back("master"); return out; }(); return ids; }
const std::vector<std::string>& scaleNames() { static const std::vector<std::string> ids = keysOf(music().at("scaleModes")); return ids; }
const std::vector<std::string>& styleIds() { static const std::vector<std::string> ids = [] { std::vector<std::string> out; for (const Json& p : music().at("styles")) out.push_back(p.at("id")); return out; }(); return ids; }
std::string meterKey(const Json& meter) {
    constexpr double SAFE = 9007199254740991.0;
    if (!meter.is_array() || meter.size() != 2 || !isInteger(&meter[0]) || !isInteger(&meter[1])) return "";
    if (std::fabs(meter[0].get<double>()) > SAFE || std::fabs(meter[1].get<double>()) > SAFE) return "";
    return std::to_string(static_cast<std::int64_t>(meter[0].get<double>())) + "/" + std::to_string(static_cast<std::int64_t>(meter[1].get<double>()));
}
double convertTempo(double bpm, const std::string& fromKey, const std::string& toKey) {
    if (!meterGrid().contains(fromKey) || !meterGrid().contains(toKey)) return bpm;
    const int from = meterGrid().at(fromKey).at("sub").get<int>(), to = meterGrid().at(toKey).at("sub").get<int>();
    if (from == to) return bpm;
    return std::min(200.0, std::max(40.0, jsRound(bpm * (to == 3 ? 2.0 / 3.0 : 3.0 / 2.0))));
}

namespace {

// a harmony part's `lengths` (the bars of each progression, design 2026-12-08-mehrere-folgen section 7) as track.progressions: { start, length } one after the other;
// null where it is no list of numbers (isValidProgressions then refuses it)
Json spansOfLengths(const Json& lengths) {
    if (!lengths.is_array()) return Json();
    Json out = Json::array();
    double at = 0;
    for (const Json& n : lengths) {
        if (!n.is_number()) return Json();
        out.push_back(Json::object({ { "start", num(at) }, { "length", num(n.get<double>()) } }));
        at += n.get<double>();
    }
    return out;
}

const std::vector<std::string>& leslieModes() { static const std::vector<std::string> ids = music().at("organ").at("leslieModes").get<std::vector<std::string>>(); return ids; }
const std::vector<std::string>& templateIds() { static const std::vector<std::string> ids = music().at("form").at("templateIds").get<std::vector<std::string>>(); return ids; }
const std::vector<std::string>& timbreGroups() { // DEFAULT_TIMBRE's groups, in order
    static const std::vector<std::string> ids = [] {
        std::vector<std::string> out;
        Timbre t;
        forEachField(t, [&](const char* group, const char*, double&) { if (out.empty() || out.back() != group) out.push_back(group); });
        return out;
    }();
    return ids;
}
std::vector<std::string> timbreFields(const std::string& group) {
    std::vector<std::string> out;
    Timbre t;
    forEachField(t, [&](const char* g, const char* field, double&) { if (group == g) out.push_back(field); });
    return out;
}
bool hasGroove(const std::string& id) {
    static const Json grooves = Json::parse(btg_grooves_json, btg_grooves_json + btg_grooves_json_size);
    return grooves.contains(id);
}
bool isMeter(const Json& meter) { return meterGrid().contains(meterKey(meter)); }
// voices.js isVoice: `variant` null pointer is the web's undefined
bool isVoice(const std::string& layer, const Json* id, const Json* variant) {
    if (!music().at("voices").contains(layer) || id == nullptr || !id->is_string() || !music().at("voices").at(layer).contains(id->get_ref<const std::string&>())) return false;
    if (variant == nullptr) return true;
    if (!variant->is_string()) return false;
    const std::string& name = id->get_ref<const std::string&>();
    const Json& variants = music().at("voices").at(layer).at(name);
    if (std::find(variants.begin(), variants.end(), *variant) != variants.end()) return true;
    const Json& moved = music().at("movedVoices");
    return moved.contains(layer) && moved.at(layer).contains(name + "/" + variant->get_ref<const std::string&>());
}
bool isJob(const std::string& layer, const Json& job) { // layers.js: jobsFor(layer).includes(job)
    if (!music().at("layers").contains(layer)) return false;
    const Json& jobs = music().at("layers").at(layer).at("jobs");
    return job.is_string() && std::find(jobs.begin(), jobs.end(), job) != jobs.end();
}
double nearestSize(double x) { // TARGET_SIZES.reduce((a, b) => (Math.abs(b - x) < Math.abs(a - x) ? b : a))
    const Json& sizes = music().at("form").at("targetSizes");
    double a = sizes.at(0).get<double>();
    for (size_t i = 1; i < sizes.size(); ++i) { const double b = sizes.at(i).get<double>(); if (std::fabs(b - x) < std::fabs(a - x)) a = b; }
    return a;
}

// a copy of the value as JSON.stringify and JSON.parse make it: a number that is not finite is null, a minus zero a zero
Json jsonRoundTrip(const Json& v) {
    if (v.is_number()) {
        const double d = v.get<double>();
        return std::isfinite(d) ? (d == 0 ? Json(0) : v) : Json();
    }
    if (v.is_array()) { Json out = Json::array(); for (const Json& x : v) out.push_back(jsonRoundTrip(x)); return out; }
    if (v.is_object()) { ObjectBuilder out; for (auto it = v.begin(); it != v.end(); ++it) out.append(it.key(), jsonRoundTrip(it.value())); return out.build(); }
    return v;
}

// profile-parts.js trackOk: validateTrack(normalizeTrack({ ...BASE, ...patch })) has no error of `code`
bool trackOk(const char* field, const Json& value, const char* code) {
    Json track = Json::parse(R"({"key":{"root":"A","mode":"minor"},"bpm":100,"bars":[{"chord":{"root":"A","quality":"min"},"beats":4}]})");
    track[field] = value;
    for (const Json& e : trackErrors(normalizedTrack(track))) if (e.at("code") == code) return false;
    return true;
}

// ---------- sanitizeParts ----------

bool forbidden(const std::string& k) { return k == "__proto__" || k == "constructor" || k == "prototype"; }

class Sanitizer {
public:
    int skipped = 0;
    Json run(const Json& raw) {
        Json parts = Json::object();
        if (!raw.is_object()) { skipped = 1; return parts; }
        const Json top = fields(raw);
        for (const std::string& id : partIds()) {
            const Json* part = member(top, id);
            if (part == nullptr) continue;
            if (!part->is_object()) { bad(); continue; }
            Json out = Json::object();
            const Json f = fields(*part);
            clean(id, f, out);
            if (!out.empty()) parts[id] = std::move(out);
        }
        return parts;
    }

private:
    using Check = std::function<bool(const Json&, const std::string&)>;
    using Pick = std::function<Json(const Json&, const std::string&)>;
    void bad() { ++skipped; }
    // eigene Einträge ohne die Schlüssel, die den Prototyp erreichen könnten (die zählen als ungültig)
    Json fields(const Json& o) {
        ObjectBuilder out;
        for (auto it = o.begin(); it != o.end(); ++it) { if (forbidden(it.key())) bad(); else out.append(it.key(), it.value()); }
        return out.build();
    }
    // a dictionary { id: value }: only known ids, each entry checked by itself; unknown ids are ignored. nullopt is the web's undefined.
    std::optional<Json> dict(const Json* raw, const std::vector<std::string>& ids, const Check& ok, const Pick& pick = [](const Json& v, const std::string&) { return v; }) {
        if (raw == nullptr || !raw->is_object()) { bad(); return std::nullopt; }
        const Json d = fields(*raw);
        Json out = Json::object();
        for (const std::string& id : ids) {
            const Json* v = member(d, id);
            if (v == nullptr) continue;
            if (ok(*v, id)) out[id] = pick(*v, id); else bad();
        }
        return out;
    }
    static bool nonEmpty(const std::optional<Json>& o) { return o.has_value() && !o->empty(); }

    // harmony is indivisible: key, bars and meter must make a valid part of a track together
    static std::optional<Json> cleanHarmonyCore(const Json& h) {
        const Json* key = member(h, "key");
        const Json* meter = member(h, "meter");
        const Json* bars = member(h, "bars");
        if (key == nullptr || !isValidKeyValue(*key) || meter == nullptr || !isMeter(*meter) || bars == nullptr || !bars->is_array() || bars->size() > MAX_BARS) return std::nullopt;
        Json cleanKey = Json::object({ { "root", key->at("root") }, { "mode", key->at("mode") } });
        Json cleanMeter = Json::array({ (*meter)[0], (*meter)[1] });
        Json cleanBars = Json::array();
        const double beats = meterGrid().at(meterKey(cleanMeter)).at("beats").get<double>();
        for (const Json& b : *bars) {
            // the web reads b.chord.root: a bar or a chord that is no object either throws (null) or has no root and quality, and a track with such a chord is not valid: null in all cases
            const Json* chord = member(b, "chord");
            if (chord == nullptr || !chord->is_object()) return std::nullopt;
            Json bar = Json::object();
            Json c = Json::object();
            if (const Json* root = member(*chord, "root")) c["root"] = *root;
            if (const Json* quality = member(*chord, "quality")) c["quality"] = *quality;
            bar["chord"] = std::move(c);
            const Json* b2 = member(b, "beats");
            if (b2 == nullptr || !b2->is_number() || b2->get<double>() != beats) return std::nullopt;
            bar["beats"] = *b2;
            if (const Json* change = member(b, "change"); change != nullptr && !change->is_null()) { // a half-bar chord: checked with the track below (badChange)
                if (!change->is_object() || member(*change, "chord") == nullptr || !member(*change, "chord")->is_object()) return std::nullopt;
                Json second = Json::object();
                const Json& c2 = *member(*change, "chord");
                if (const Json* root = member(c2, "root")) second["root"] = *root;
                if (const Json* quality = member(c2, "quality")) second["quality"] = *quality;
                const Json* at = member(*change, "at");
                bar["change"] = Json::object({ { "at", at != nullptr ? *at : Json() }, { "chord", std::move(second) } });
            }
            cleanBars.push_back(std::move(bar));
        }
        Json track = Json::object({ { "key", cleanKey }, { "bars", cleanBars }, { "meter", cleanMeter }, { "bpm", 100 } });
        if (!trackErrors(normalizedTrack(track)).empty()) return std::nullopt;
        return Json::object({ { "key", std::move(cleanKey) }, { "bars", std::move(cleanBars) }, { "meter", std::move(cleanMeter) } });
    }

    void clean(const std::string& id, const Json& f, Json& out) {
        if (id == "harmony") harmony(f, out);
        else if (id == "tempo") tempo(f, out);
        else if (id == "rhythm") rhythm(f, out);
        else if (id == "style") style(f, out);
        else if (id == "sound") sound(f, out);
        else if (id == "voices") voices(f, out);
        else if (id == "layers") layers(f, out);
        else if (id == "mixer") mixer(f, out);
        else if (id == "variant") variant(f, out);
        else form(f, out);
    }

    void harmony(const Json& f, Json& out) {
        const std::optional<Json> core = cleanHarmonyCore(f);
        // the bars of each progression (design 2026-12-08-mehrere-folgen, section 7): without `lengths` one over all bars, so of at most 32; lengths that make no valid
        // list of the bars (one to three progressions of 1 to 32 bars, together all of them) spoil the part, as the bars would
        const Json* lengths = member(f, "lengths");
        const Json spans = lengths != nullptr ? spansOfLengths(*lengths) : Json();
        if (!core || (lengths != nullptr ? !isValidProgressions(spans, core->at("bars").size()) : core->at("bars").size() > MAX_PROGRESSION_BARS)) return bad();
        for (auto it = core->begin(); it != core->end(); ++it) out[it.key()] = it.value();
        if (lengths != nullptr) {
            out["lengths"] = Json::array();
            for (const Json& span : spans) out["lengths"].push_back(span.at("length"));
        }
        const size_t progressionCount = lengths != nullptr ? spans.size() : 1;
        const auto optional = [&](const char* name, const std::function<bool(const Json&)>& ok) {
            if (const Json* v = member(f, name)) { if (ok(*v)) out[name] = *v; else bad(); }
        };
        optional("scale", [](const Json& v) { return oneOf(v, scaleNames()); });
        optional("chordColor", [](const Json& v) { return v == "jazz7" || oneOf(v, chordColors()); });
        if (out.contains("chordColor") && out.at("chordColor") == "jazz7") out["chordColor"] = "sevenths"; // a colour of 2026-12-28, the same chords
        optional("chordColorFromStyle", [](const Json& v) { return v.is_boolean(); });
        // the progressions' codes (the design's "Speicher."): one entry { code, roll, held } per progression, its code one of the part's key or null; kept in the full
        // form. `held` five booleans; an entry of version 3 has `chosen` instead: true holds the four places, and bars that are not those of its code hold the chords
        // (design 2026-12-08-mehrere-folgen, section 2). One entry that is not right, or not one per progression, and the field goes
        if (const Json* v = member(f, "progressions")) {
            static const char* const holds[5] = { "pattern", "layout", "ending", "spice", "chords" };
            const Json all = Json(Json::value_t::discarded);
            const Json& bars = out.at("bars");
            Json list = v->is_array() && v->size() == progressionCount ? Json::array() : all;
            for (size_t k = 0; !list.is_discarded() && k < progressionCount; ++k) {
                const Json* e = &(*v)[k];
                const Json* code = member(*e, "code");
                const Json* roll = member(*e, "roll");
                const Json* held = member(*e, "held");
                const Json* chosen = held == nullptr ? member(*e, "chosen") : nullptr;
                const bool heldOk = held != nullptr && held->is_object() && std::all_of(std::begin(holds), std::end(holds), [&](const char* key) { const Json* b = member(*held, key); return b != nullptr && b->is_boolean(); });
                const Json full = code != nullptr && !code->is_null() ? normalizeCode(*code, out.at("key")) : Json();
                if (!(code != nullptr && (code->is_null() || !full.is_null()) && isInteger(roll) && roll->get<double>() >= 0 && roll->get<double>() <= MAX_SEED && (heldOk || (chosen != nullptr && chosen->is_boolean())))) {
                    list = all;
                    break;
                }
                Json h = Json::object();
                // an entry without a code can hold only its chords: a place held there is read as free
                for (size_t i = 0; i < 5; ++i) h[holds[i]] = i < 4 && full.is_null() ? Json(false) : heldOk ? *member(*held, holds[i]) : Json(i < 4 && *chosen == true);
                if (!heldOk) { // the chords: bars of its span that no colour of its code builds (the part's colour where it has one)
                    const Json beats = meterGrid().at(meterKey(out.at("meter"))).at("beats");
                    const auto from = bars.begin() + (lengths != nullptr ? spans.at(k).at("start").get<std::ptrdiff_t>() : 0);
                    const Json own(from, lengths != nullptr ? from + spans.at(k).at("length").get<std::ptrdiff_t>() : bars.end());
                    const auto builds = [&](const Json& color) { return barsFor(full, out.at("key"), beats, color) == own; };
                    const Json* color = member(out, "chordColor");
                    const std::vector<std::string> colors = color != nullptr ? std::vector<std::string> { color->get<std::string>() } : chordColors();
                    h["chords"] = full.is_null() || std::none_of(colors.begin(), colors.end(), [&](const std::string& c) { return builds(Json(c)); });
                }
                list.push_back(Json::object({ { "code", full }, { "roll", *roll }, { "held", std::move(h) } }));
            }
            if (!list.is_discarded()) out["progressions"] = std::move(list); else bad();
        }
        // what is held beside the progressions: the count (design 2026-12-08-mehrere-folgen, section 7)
        if (const Json* v = member(f, "held")) {
            const Json* count = v->is_object() ? member(*v, "count") : nullptr;
            if (count != nullptr && count->is_boolean()) out["held"] = Json::object({ { "count", *count } }); else bad();
        }
    }
    void tempo(const Json& f, Json& out) {
        if (const Json* bpm = member(f, "bpm")) { if (bpm->is_number() && trackOk("bpm", *bpm, "badBpm")) out["bpm"] = *bpm; else bad(); }
        // the meter in which bpm counts; without bpm it says nothing
        if (const Json* meter = member(f, "meter")) {
            if (!isMeter(*meter)) bad();
            else if (out.contains("bpm")) out["meter"] = Json::array({ (*meter)[0], (*meter)[1] });
        }
        if (const Json* v = member(f, "tempoFromStyle")) { if (!v->is_boolean()) bad(); else if (out.contains("bpm")) out["tempoFromStyle"] = *v; }
    }
    void rhythm(const Json& f, Json& out) {
        if (const Json* v = member(f, "groove")) { if (v->is_null() || (v->is_string() && hasGroove(v->get_ref<const std::string&>()))) out["groove"] = *v; else bad(); }
        for (const char* name : { "complexity", "loose", "ornaments", "fullness" })
            if (const Json* v = member(f, name)) { if (v->is_null() || num01(*v)) out[name] = *v; else bad(); }
        if (const Json* v = member(f, "band")) { if (*v == 1 || *v == 2 || *v == 3 || *v == 4 || *v == 5 || *v == 6 || *v == 7 || *v == 8 || *v == 9) out["band"] = *v; else bad(); }
        if (const Json* v = member(f, "keys")) { if (*v == 1) out["keys"] = *v; else bad(); }
        if (const Json* v = member(f, "length")) { if (v->is_number() && trackOk("length", *v, "badLength")) out["length"] = *v; else bad(); }
    }
    void style(const Json& f, Json& out) {
        if (const Json* v = member(f, "style")) { if (oneOf(*v, styleIds())) out["style"] = *v; else bad(); }
        if (const Json* v = member(f, "tags")) {
            // isPlain(f.tags) && no badTags: the value is { category: [tags] } with known names, so every entry is a list and [...list] is a copy
            if (v->is_object() && trackOk("tags", *v, "badTags")) out["tags"] = *v; else bad();
        }
        if (const Json* v = member(f, "factory"); v != nullptr && out.contains("style")) { if (*v == true) out["factory"] = true; else bad(); }
    }
    void sound(const Json& f, Json& out) {
        if (const Json* organ = member(f, "organ")) {
            if (!organ->is_object()) bad();
            else {
                const Json g = fields(*organ);
                Json o = Json::object();
                if (const Json* leslie = member(g, "leslie")) { if (oneOf(*leslie, leslieModes())) o["leslie"] = *leslie; else bad(); }
                if (const Json* drive = member(g, "drive")) { if (drive->is_null() || num01(*drive)) o["drive"] = *drive; else bad(); }
                if (!o.empty()) out["organ"] = std::move(o);
            }
        }
        if (const Json* amps = member(f, "amps")) { if (validAmps(*amps)) out["amps"] = *amps; else bad(); }
        if (const Json* synths = member(f, "synths")) { if (const auto n = normalizedSynths(*synths)) out["synths"] = *n; else bad(); } // another front's values: filled in
        const Json* timbre = member(f, "timbre");
        if (timbre == nullptr) return;
        if (!timbre->is_object()) return bad();
        const std::optional<Json> groups = dict(timbre, timbreGroups(), [](const Json& v, const std::string&) { return v.is_object(); },
            [this](const Json& g, const std::string& group) { return *dict(&g, timbreFields(group), [](const Json& v, const std::string&) { return num01(v); }); });
        Json result = Json::object();
        for (auto it = groups->begin(); it != groups->end(); ++it) if (!it.value().empty()) result[it.key()] = it.value();
        // {} resets when loaded: valid only if it was meant so (given empty), not if everything was invalid
        if (!result.empty() || timbre->empty()) out["timbre"] = std::move(result);
    }
    void voices(const Json& f, Json& out) {
        if (const Json* v = member(f, "voices")) {
            const std::optional<Json> d = dict(v, voiceLayers(), [this](const Json& value, const std::string& layer) {
                if (value.is_string()) return isVoice(layer, &value, nullptr);
                if (!value.is_object()) return false;
                const Json r = fields(value);
                return isVoice(layer, member(r, "id"), member(r, "variant"));
            }, [](const Json& value, const std::string&) {
                if (value.is_string()) return Json::object({ { "id", value } });
                const Json* variant = member(value, "variant");
                Json pick = Json::object({ { "id", orNull(member(value, "id")) } });
                if (variant != nullptr) pick["variant"] = *variant;
                return pick;
            });
            if (nonEmpty(d)) out["voices"] = *d;
        }
        if (const Json* v = member(f, "voicesFromStyle")) {
            if (!v->is_array() || !std::all_of(v->begin(), v->end(), [](const Json& layer) { return oneOf(layer, voiceLayers()); })) bad();
            else if (out.contains("voices")) out["voicesFromStyle"] = *v;
        }
        if (const Json* v = member(f, "jobs")) {
            const std::optional<Json> d = dict(v, layerIds(), [](const Json& value, const std::string& layer) { return isJob(layer, value); });
            if (nonEmpty(d)) out["jobs"] = *d;
        }
    }
    void layers(const Json& f, Json& out) {
        if (const Json* v = member(f, "layers")) {
            const std::optional<Json> d = dict(v, layerIds(), [](const Json& value, const std::string&) { return value.is_boolean(); });
            if (nonEmpty(d)) out["layers"] = *d;
        }
    }
    void mixer(const Json& f, Json& out) {
        if (const Json* v = member(f, "mix")) {
            const std::optional<Json> d = dict(v, mixNames(), [](const Json& value, const std::string&) { return num01(value); });
            if (nonEmpty(d)) out["mix"] = *d;
        }
        if (const Json* v = member(f, "pan")) {
            const std::optional<Json> d = dict(v, layerIds(), [](const Json& value, const std::string&) { return value.is_number() && value.get<double>() >= -1 && value.get<double>() <= 1; });
            if (nonEmpty(d)) out["pan"] = *d;
        }
    }
    void variant(const Json& f, Json& out) {
        if (const Json* v = member(f, "seed")) { if (isInteger(v) && v->get<double>() >= 0 && v->get<double>() <= MAX_SEED) out["seed"] = *v; else bad(); }
        if (const Json* v = member(f, "variety")) { if (v->is_boolean()) out["variety"] = *v; else bad(); }
    }
    void form(const Json& f, Json& out) {
        const Json* given = member(f, "form");
        if (given == nullptr) return;
        if (!given->is_object()) return bad();
        const Json g = fields(*given);
        const Json* list = member(g, "sections");
        if (list == nullptr || !list->is_array()) return bad();
        Json sections = Json::array();
        double total = 0;
        // each part is checked like checkForm; what goes beyond 64 parts or the total length falls away (counted at once, also for huge lists)
        for (size_t i = 0; i < list->size(); ++i) {
            if (static_cast<double>(sections.size()) >= formLimit("parts")) { skipped += static_cast<int>(list->size() - i); break; }
            const Json& raw = (*list)[i];
            Json one;
            bool have = false;
            if (raw.is_object()) {
                const Json normalized = normalizeForm(Json::object({ { "sections", Json::array({ fields(raw) }) } }));
                one = normalized.at("sections").at(0);
                have = true;
            }
            if (!have || !isValidFormValue(Json::object({ { "sections", Json::array({ one }) } })) || total + one.at("bars").get<double>() > formLimit("length")) { bad(); continue; }
            total += one.at("bars").get<double>();
            sections.push_back(std::move(one));
        }
        if (sections.empty()) return;
        Json feel = Json::object();
        if (const Json* gf = member(g, "feel")) {
            if (!gf->is_object()) bad();
            else {
                const Json e = fields(*gf);
                for (auto it = e.begin(); it != e.end(); ++it) {
                    if (!music().at("form").at("feelDefaults").contains(it.key())) continue;
                    const double max = it.key() == "dynamics" ? music().at("form").at("dynamicsMax").get<double>() : 1;
                    if (it.value().is_number() && it.value().get<double>() >= 0 && it.value().get<double>() <= max) feel[it.key()] = it.value(); else bad();
                }
            }
        }
        // template and auto as normalizeForm checks them; an unknown template falls back to pop
        const Json* tpl = member(g, "template");
        const Json* automatic = member(g, "auto");
        if (tpl != nullptr && !oneOf(*tpl, templateIds())) bad();
        if (automatic != nullptr && !automatic->is_boolean()) bad();
        const Json resolved = resolveTemplate(tpl != nullptr && oneOf(*tpl, templateIds()) ? *tpl : Json(), Json(), Json());
        out["form"] = normalizeForm(Json::object({ { "template", resolved.at("template") }, { "auto", automatic != nullptr && automatic->is_boolean() ? *automatic : resolved.at("auto") },
                                                   { "feel", feel }, { "sections", sections } }));
    }
};

// ---------- the files ----------

const Json REJECT = Json::parse(R"({"ok":false,"errors":[{"code":"badProfile","params":{}}]})");
// cleanName: a text that is not blank, trimmed and cut at 60 UTF-16 code units (not trimmed again), else "Importiert"
Json cleanName(const Json* v) {
    if (v != nullptr && v->is_string() && !jsTrim(v->get_ref<const std::string&>()).empty()) return jsSlice(jsTrim(v->get_ref<const std::string&>()), NAME_LIMIT);
    return "Importiert";
}

Json exportNode(const Json& node) { // nothing (null) for what is no profile and no folder
    const Json* type = member(node, "type");
    if (type != nullptr && *type == "profile") return Json::object({ { "type", "profile" }, { "name", cleanName(member(node, "name")) }, { "parts", sanitizeParts(orNull(member(node, "parts"))).at("parts") } });
    if (type != nullptr && *type == "folder") {
        Json items = Json::array();
        const Json* list = member(node, "items");
        if (list != nullptr && list->is_array()) for (const Json& item : *list) { Json e = exportNode(item); if (!e.is_null()) items.push_back(std::move(e)); }
        return Json::object({ { "type", "folder" }, { "name", cleanName(member(node, "name")) }, { "items", std::move(items) } });
    }
    return Json();
}

struct Read { int nodes = 0, skipped = 0; };

Json readNode(const Json& raw, size_t level, Read& st, bool asFolder) {
    const auto drop = [&] { ++st.skipped; return Json(); };
    if (!raw.is_object() || level > DEPTH_LIMIT || st.nodes >= static_cast<int>(NODE_LIMIT)) return drop();
    const Json* given = member(raw, "type");
    const bool isProfile = !asFolder && given != nullptr && *given == "profile";
    if (isProfile) {
        const Json r = sanitizeParts(orNull(member(raw, "parts")));
        st.skipped += r.at("skipped").get<int>();
        if (r.at("parts").empty()) return drop();
        ++st.nodes;
        return Json::object({ { "type", "profile" }, { "name", cleanName(member(raw, "name")) }, { "parts", r.at("parts") } });
    }
    const Json* items = member(raw, "items");
    if (!(asFolder || (given != nullptr && *given == "folder")) || items == nullptr || !items->is_array()) return drop();
    ++st.nodes;
    Json list = Json::array();
    for (const Json& item : *items) { Json n = readNode(item, level + 1, st, false); if (!n.is_null()) list.push_back(std::move(n)); }
    return Json::object({ { "type", "folder" }, { "name", cleanName(member(raw, "name")) }, { "items", std::move(list) } });
}

// an old file (commit 561bc10: track, scale, style, chordColor, chordColorFromStyle, mix) -> every part but `form`; usable only with a valid harmony
Json legacyParts(const Json& raw, int& skipped) {
    const Json* raw0 = member(raw, "track");
    if (raw0 == nullptr || !raw0->is_object()) return Json();
    Json track = *raw0;
    if (member(*raw0, "meter") == nullptr) { track = spreadValue(*raw0); track["meter"] = Json::array({ 4, 4 }); } // old files had no meter: 4/4
    Json session = Json::object({ { "track", std::move(track) } });
    for (const char* name : { "scale", "style", "chordColor", "chordColorFromStyle", "mix" }) if (const Json* v = member(raw, name)) session[name] = *v;
    Json ids = Json::array();
    for (const std::string& id : partIds()) if (id != "form") ids.push_back(id);
    const Json r = sanitizeParts(jsonRoundTrip(captureParts(session, ids))); // the round trip: missing fields instead of undefined
    skipped += r.at("skipped").get<int>();
    return r.at("parts").contains("harmony") ? r.at("parts") : Json();
}

} // namespace

// ---------- text helpers ----------

std::vector<char32_t> codePoints(const std::string& text) { return decode(text); }
void appendCodePoint(std::string& text, char32_t cp) { encode(text, cp); }

size_t utf16Length(const std::string& text) {
    size_t units = 0;
    int expect = 0; // continuation bytes still to come
    for (const char c : text) {
        const auto b = static_cast<unsigned char>(c);
        if (b >= 0x80 && b < 0xC0) { if (expect > 0) --expect; else ++units; continue; } // a continuation byte, or a stray one (U+FFFD)
        expect = b < 0xC0 ? 0 : b < 0xE0 ? 1 : b < 0xF0 ? 2 : b < 0xF8 ? 3 : 0;
        units += b >= 0xF0 && b < 0xF8 ? 2 : 1;
    }
    return units;
}
std::string jsTrim(const std::string& text) {
    const std::vector<char32_t> cps = decode(text);
    size_t from = 0, to = cps.size();
    while (from < to && isJsSpace(cps[from])) ++from;
    while (to > from && isJsSpace(cps[to - 1])) --to;
    return encode(cps, from, to);
}
std::string jsTrimEnd(const std::string& text) {
    const std::vector<char32_t> cps = decode(text);
    size_t to = cps.size();
    while (to > 0 && isJsSpace(cps[to - 1])) --to;
    return encode(cps, 0, to);
}
std::string jsSlice(const std::string& text, size_t units) {
    std::string out;
    size_t used = 0;
    for (const char32_t cp : decode(text)) {
        const size_t width = cp >= 0x10000 ? 2 : 1;
        if (used + width <= units) { encode(out, cp); used += width; continue; }
        if (width == 2 && used + 1 == units) encode(out, 0xD800 + ((cp - 0x10000) >> 10)); // the cut falls inside a pair: its high half stays
        break;
    }
    return out;
}
namespace {
void quoteInto(std::string& out, const std::string& text) {
    static const char* HEX = "0123456789abcdef";
    out += '"';
    // printable ASCII without a quote or a backslash stands as it is (most texts: names, ids, keys); the rest is decoded (escapes, surrogates, bytes that are no UTF-8)
    if (std::all_of(text.begin(), text.end(), [](char c) { return c >= 0x20 && c < 0x7F && c != '"' && c != '\\'; })) { out += text; out += '"'; return; }
    for (const char32_t cp : decode(text)) {
        if (cp == '"') out += "\\\"";
        else if (cp == '\\') out += "\\\\";
        else if (cp == '\b') out += "\\b";
        else if (cp == '\f') out += "\\f";
        else if (cp == '\n') out += "\\n";
        else if (cp == '\r') out += "\\r";
        else if (cp == '\t') out += "\\t";
        else if (cp < 0x20 || (cp >= 0xD800 && cp < 0xE000)) { out += "\\u"; for (int shift = 12; shift >= 0; shift -= 4) out += HEX[(cp >> shift) & 0xF]; }
        else encode(out, cp);
    }
    out += '"';
}
// JSON.stringify's SerializeJSONProperty with `gap` (empty: no line breaks) at the indentation `indent`
void stringifyInto(std::string& out, const Json& v, const std::string& gap, const std::string& indent) {
    switch (v.type()) {
    case Json::value_t::null: out += "null"; return;
    case Json::value_t::boolean: out += v.get<bool>() ? "true" : "false"; return;
    case Json::value_t::number_integer: case Json::value_t::number_unsigned: case Json::value_t::number_float: {
        const double d = v.get<double>();
        // a whole number up to 2^53 is its digits (as Number::toString writes it, -0 as 0), without the detour of the shortest digits
        if (std::floor(d) == d && std::fabs(d) <= 9007199254740992.0) { out += std::to_string(static_cast<long long>(d)); return; }
        out += std::isfinite(d) ? jsStringOf(&v) : "null";
        return;
    }
    case Json::value_t::string: quoteInto(out, v.get_ref<const std::string&>()); return;
    case Json::value_t::array: {
        if (v.empty()) { out += "[]"; return; }
        const std::string inner = indent + gap;
        out += '[';
        for (size_t i = 0; i < v.size(); ++i) {
            if (i) out += ',';
            if (!gap.empty()) { out += '\n'; out += inner; }
            if (v[i].is_discarded()) out += "null"; else stringifyInto(out, v[i], gap, inner);
        }
        if (!gap.empty()) { out += '\n'; out += indent; }
        out += ']';
        return;
    }
    default: { // object; a discarded value (undefined) is left out
        const std::string inner = indent + gap;
        bool first = true;
        out += '{';
        for (auto it = v.begin(); it != v.end(); ++it) {
            if (it.value().is_discarded()) continue;
            if (!first) out += ',';
            if (!gap.empty()) { out += '\n'; out += inner; }
            quoteInto(out, it.key());
            out += gap.empty() ? ":" : ": ";
            stringifyInto(out, it.value(), gap, inner);
            first = false;
        }
        if (!first && !gap.empty()) { out += '\n'; out += indent; }
        out += '}';
    }
    }
}
} // namespace

std::string stringify(const Json& v, size_t indent) {
    std::string out;
    stringifyInto(out, v, std::string(std::min<size_t>(indent, 10), ' '), "");
    return out;
}

// ---------- profile-parts.js ----------

Json PART_IDS() { Json out = Json::array(); for (const std::string& id : partIds()) out.push_back(id); return out; }
Json PART_PRESETS() {
    return Json::object({ { "all", PART_IDS() }, { "sound", Json::array({ "sound", "voices", "mixer" }) }, { "rhythm", Json::array({ "tempo", "rhythm" }) }, { "none", Json::array() } });
}

Json captureParts(const Json& session, const Json& ids) {
    if (!session.is_object() || !isObject(orNull(member(session, "track")))) throw std::invalid_argument("captureParts: no session"); // the web: a TypeError
    if (!ids.is_null() && !ids.is_array()) throw std::invalid_argument("captureParts: ids is no list");
    const Json& t = *member(session, "track");
    // a field that is not there (the web's undefined) is left out
    const auto put = [](Json& object, const char* key, const Json* v) { if (v != nullptr) object[key] = *v; };
    const auto putOrNull = [](Json& object, const char* key, const Json* v) { object[key] = v == nullptr || v->is_null() ? Json() : *v; }; // v ?? null
    Json out = Json::object();
    for (const std::string& id : partIds()) {
        if (!ids.is_null() && std::find(ids.begin(), ids.end(), Json(id)) == ids.end()) continue;
        Json part = Json::object();
        if (id == "harmony") {
            put(part, "key", member(t, "key")); put(part, "scale", member(session, "scale")); put(part, "bars", member(t, "bars"));
            put(part, "chordColor", member(session, "chordColor")); put(part, "chordColorFromStyle", member(session, "chordColorFromStyle")); put(part, "meter", member(t, "meter"));
            put(part, "progressions", member(session, "progressions")); put(part, "held", member(session, "held"));
            if (const Json* spans = member(t, "progressions"); spans != nullptr && spans->is_array()) { // the bars of each progression, where there is more than one
                part["lengths"] = Json::array();
                for (const Json& span : *spans) part["lengths"].push_back(orNull(member(span, "length")));
            }
        } else if (id == "tempo") {
            put(part, "bpm", member(t, "bpm")); put(part, "meter", member(t, "meter")); // bpm counts the pulse of this meter (applyParts converts)
            put(part, "tempoFromStyle", member(session, "tempoFromStyle"));
        } else if (id == "rhythm") {
            putOrNull(part, "groove", member(t, "groove")); putOrNull(part, "complexity", member(t, "complexity")); putOrNull(part, "loose", member(t, "loose"));
            putOrNull(part, "ornaments", member(t, "ornaments")); putOrNull(part, "fullness", member(t, "fullness")); put(part, "length", member(t, "length"));
            put(part, "band", member(t, "band")); put(part, "keys", member(t, "keys"));
        } else if (id == "style") {
            put(part, "style", member(session, "style")); put(part, "tags", member(t, "tags"));
        } else if (id == "sound") {
            const Json* timbre = member(t, "timbre");
            part["timbre"] = timbre == nullptr || timbre->is_null() ? Json::object() : *timbre;
            const Json* organ = member(session, "organ");
            if (organ != nullptr && truthy(*organ)) part["organ"] = *organ; // organ is missing in sessions without those knobs
            if (const Json* amps = member(session, "amps"); amps != nullptr && truthy(*amps)) part["amps"] = *amps;
            if (const Json* synths = member(session, "synths"); synths != nullptr && truthy(*synths)) part["synths"] = *synths;
        } else if (id == "voices") {
            // complete (the defaults too): loading mixes per key, an empty object could never bring the default back
            part["voices"] = completeVoices(orNull(member(t, "voices"))); part["jobs"] = completeJobs(orNull(member(t, "jobs")));
            put(part, "voicesFromStyle", member(session, "voicesFromStyle"));
        } else if (id == "layers") {
            put(part, "layers", member(t, "layers"));
        } else if (id == "mixer") {
            put(part, "mix", member(session, "mix"));
            const Json* pan = member(session, "pan");
            if (pan != nullptr && truthy(*pan)) part["pan"] = *pan; // pan is missing in sessions without the pan knobs
        } else if (id == "variant") {
            put(part, "seed", member(t, "seed")); put(part, "variety", member(t, "variety"));
        } else { // without a (valid) form there is no part
            const Json& form = orNull(member(t, "form"));
            if (!isValidFormValue(form)) continue;
            part["form"] = normalizeForm(form);
        }
        out[id] = std::move(part);
    }
    return out;
}

Json sanitizeParts(const Json& raw) {
    try { // mirrors the JavaScript's try/catch at this place; no input known that reaches it
        Sanitizer s;
        Json parts = s.run(raw);
        return Json::object({ { "parts", std::move(parts) }, { "skipped", s.skipped } });
    } catch (const std::exception&) { return Json::object({ { "parts", Json::object() }, { "skipped", 1 } }); }
}

namespace {
// an amp layer's start values: no amp, the knobs in the middle
Json ampStart(const std::string& layer) {
    Json a = Json::object({ { "preset", "off" }, { "gain", 0.5 }, { "tone", 0.5 } });
    if (layer == "bass") a["mix"] = 0.5;
    return a;
}
} // namespace

Json applyParts(const Json& session, const Json& partsGiven) {
    if (!session.is_object() || !isObject(orNull(member(session, "track")))) throw std::invalid_argument("applyParts: no session");
    Json s = session;
    const Json p = partsGiven.is_object() ? partsGiven : Json::object(); // `parts ?? {}`; what is no object has no part, as in the destructuring
    Json t = session.at("track"); // s.track, put back at the end (a reference into s would not survive new fields of s)
    const auto has = [](const Json& o, const char* k) { return member(o, k) != nullptr; };
    const auto part = [&](const char* name) -> const Json* {
        const Json* v = member(p, name);
        if (v == nullptr || !truthy(*v)) return nullptr;
        // shortcut: a part is an object (what sanitizeParts and captureParts give); a truthy value that is none throws here where the web reads fields of it, upgrade: if a caller hands other values
        if (!v->is_object()) throw std::invalid_argument(std::string("applyParts: the part ") + name + " is no object");
        return v;
    };
    const Json* h = part("harmony");
    const Json* tempo = part("tempo");
    const Json* r = part("rhythm");
    const Json* style = part("style");
    const Json* sound = part("sound");
    const Json* voices = part("voices");
    const Json* layers = part("layers");
    const Json* mixer = part("mixer");
    const Json* variant = part("variant");
    const Json* form = part("form");

    // bpm counts the pulse of the meter `from` -> that of the track's meter now
    const auto inMeter = [&](const Json& bpm, const std::string& from) -> Json {
        const std::string to = meterKey(orNull(member(t, "meter")));
        if (!meterGrid().contains(from) || !meterGrid().contains(to) || meterGrid().at(from).at("sub") == meterGrid().at(to).at("sub")) return bpm;
        if (!bpm.is_number()) throw std::invalid_argument("applyParts: bpm is no number"); // shortcut: the web converts a text; a bpm is a number (sanitizeParts), upgrade: if a caller hands another kind
        return num(convertTempo(bpm.get<double>(), from, to));
    };
    const std::string meterBefore = meterKey(orNull(member(t, "meter")));

    if (h != nullptr) {
        const Json* key = member(*h, "key");
        if (key != nullptr && truthy(*key)) {
            t["key"] = *key;
            // the scale only if it fits the key's mode, else the mode's default scale
            const Json* scale = member(*h, "scale");
            if (scale != nullptr && !scale->is_null() && !scale->is_string()) throw std::invalid_argument("applyParts: scale is no text"); // shortcut: a scale is a text (sanitizeParts), upgrade: if a caller hands another kind
            const Json& modes = music().at("scaleModes");
            const Json* mode = key->is_object() ? member(*key, "mode") : nullptr;
            if (scale != nullptr && scale->is_string() && modes.contains(scale->get_ref<const std::string&>()) && mode != nullptr && modes.at(scale->get_ref<const std::string&>()) == *mode) s["scale"] = *scale;
            else {
                const std::string* fallback = nullptr; // Object.keys(SCALE_MODE).find((name) => SCALE_MODE[name] === mode)
                for (auto it = modes.begin(); fallback == nullptr && it != modes.end(); ++it) if (mode != nullptr && it.value() == *mode) fallback = &it.key();
                if (fallback != nullptr) s["scale"] = *fallback; else s.erase("scale"); // undefined: a key without a mode is no valid track and ends in errors below
            }
        } else if (has(*h, "scale")) s["scale"] = *member(*h, "scale");
        for (const char* k : { "meter", "bars" }) if (has(*h, k)) t[k] = *member(*h, k);
        if (has(*h, "bars")) { // the progressions of the bars: track.progressions with more than one, else none
            const Json* lengths = member(*h, "lengths");
            if (lengths != nullptr && lengths->is_array() && lengths->size() > 1) t["progressions"] = spansOfLengths(*lengths); else t.erase("progressions");
        }
        for (const char* k : { "chordColor", "chordColorFromStyle" }) if (has(*h, k)) s[k] = *member(*h, k);
        // the code goes with the bars: a part without one (from before the codes) leaves none, writeSession puts the entry without a code; so does the hold of the count
        for (const char* k : { "progressions", "held" }) if (has(*h, k)) s[k] = *member(*h, k); else s.erase(k);
    }
    // bpm in the meter of the profile -> the meter after loading (harmony is applied already); without a meter (older profiles) as stored
    if (tempo != nullptr && has(*tempo, "bpm")) {
        const Json& bpm = *member(*tempo, "bpm");
        t["bpm"] = has(*tempo, "meter") ? inMeter(bpm, meterKey(*member(*tempo, "meter"))) : bpm;
        if (has(*tempo, "tempoFromStyle")) s["tempoFromStyle"] = *member(*tempo, "tempoFromStyle"); else s.erase("tempoFromStyle");
    } else if (const Json* bpm = member(t, "bpm")) t["bpm"] = inMeter(Json(*bpm), meterBefore); // another meter without a tempo: the song's own goes on at its speed, as with setMeter
    if (r != nullptr) {
        for (const char* k : { "groove", "complexity", "loose", "ornaments", "fullness" })
            if (has(*r, k)) { if (member(*r, k)->is_null()) t.erase(k); else t[k] = *member(*r, k); }
        if (!has(*r, "fullness")) t.erase("fullness"); // saved before the knob: the guitar played its middle
        for (const char* k : { "band", "keys" }) { // saved without the band's plan or the keys' own ways: sounds as it did
            const Json* given = member(*r, k);
            if (style == nullptr && has(t, k) && (given == nullptr || *given < *member(t, k))) continue; // the song keeps its style: another style's or older rules would take its plan
            if (style == nullptr && given != nullptr && *given >= 6) continue; // the bands from 6 on are synthwave, the ballad, LoFi and Metal themselves
            if (given != nullptr) t[k] = *given; else t.erase(k);
        }
        if (has(*r, "length")) t["length"] = *member(*r, "length");
    }
    if (style != nullptr) {
        if (has(*style, "style")) s["style"] = *member(*style, "style");
        if (has(*style, "tags")) t["tags"] = *member(*style, "tags");
        if (r == nullptr && has(t, "band")) // a song with the band's plan takes the rules of the style it gets
            for (const Json& preset : music().at("styles")) if (preset.at("id") == s.at("style") && preset.contains("band")) t["band"] = preset.at("band");
    }
    if (sound != nullptr && has(*sound, "timbre")) t["timbre"] = *member(*sound, "timbre");
    // older profiles without organ leave the lever and the drive as they are
    const auto merged = [&](Json& target, const char* key, const Json& over) { // target[key] = { ...target[key], ...over }
        Json base = spreadValue(orNull(member(target, key)));
        const Json extra = spreadValue(over);
        for (auto it = extra.begin(); it != extra.end(); ++it) base[it.key()] = it.value();
        target[key] = std::move(base);
    };
    if (sound != nullptr && has(*sound, "organ")) merged(s, "organ", *member(*sound, "organ"));
    // older profiles without amps leave them as they are; a layer the profile names is as it was saved: over its start values (a field left out was not set then),
    // never over the ones it has now (a NAM profile there would play on instead of the saved preset)
    if (sound != nullptr && has(*sound, "amps")) {
        const Json over = spreadValue(*member(*sound, "amps"));
        for (auto it = over.begin(); it != over.end(); ++it) { s["amps"][it.key()] = ampStart(it.key()); merged(s["amps"], it.key().c_str(), it.value()); }
    }
    // the Model D synth: a layer the profile names takes its values (a copy: the preset need not exist any more)
    if (sound != nullptr && has(*sound, "synths")) {
        const Json over = spreadValue(*member(*sound, "synths"));
        for (auto it = over.begin(); it != over.end(); ++it) {
            Json l = it.value();
            if (l.is_object() && l.contains("values")) l["values"] = normalizeSynthValues(l.at("values")); // the front's keys, in its order
            // what the profile's song knew about a voice or a job that does not come along says nothing here: this song's own holds, and its synth where the profile has none
            const Json* all = member(s, "synths");
            const Json* now = all != nullptr ? member(*all, it.key()) : nullptr;
            const auto keep = [&](std::initializer_list<const char*> fields) {
                for (const char* f : fields) { l.erase(f); if (const Json* v = now != nullptr ? member(*now, f) : nullptr) l[f] = *v; }
            };
            if (l.is_object() && (voices == nullptr || !has(*voices, "voices"))) { keep({ "auto", "before", "hand" }); if (!l.contains("values")) keep({ "values", "preset" }); }
            if (l.is_object() && (voices == nullptr || !has(*voices, "jobs"))) keep({ "jobBefore", "jobHand" });
            s["synths"][it.key()] = std::move(l);
        }
    }
    if (voices != nullptr) {
        if (has(*voices, "voices")) {
            const Json over = spreadValue(*member(*voices, "voices")), before = completeVoices(orNull(member(t, "voices"))).at("chords");
            merged(t, "voices", over);
            if (has(*voices, "voicesFromStyle")) s["voicesFromStyle"] = *member(*voices, "voicesFromStyle"); else s.erase("voicesFromStyle");
            if (r == nullptr && has(t, "band") && completeVoices(orNull(member(t, "voices"))).at("chords") != before) t["keys"] = 1; // as choosing the voice (setVoice)
            // the synth the open song's style had rolled, or a choice by hand there, says nothing about a voice that comes from here (else the next variant gives back the
            // voice of that song); where the part "sound" names the layer's synth, its own flags hold
            const Json* synths = sound != nullptr ? member(*sound, "synths") : nullptr;
            for (auto it = over.begin(); it != over.end(); ++it) {
                if (s.contains("synths") && s.at("synths").contains(it.key()) && (synths == nullptr || member(*synths, it.key()) == nullptr))
                    for (const char* flag : { "auto", "before", "hand" }) s["synths"][it.key()].erase(flag);
                // without the part "style" the instruments are the user's choice, as by hand: the open song's style rolls no synth over them until the next style
                if (style == nullptr && oneOf(Json(it.key()), std::vector<std::string> { "bass", "chords", "pad", "lead" })) {
                    Json& l = s["synths"][it.key()];
                    l["hand"] = true;
                    for (const char* flag : { "auto", "before" }) l.erase(flag);
                }
            }
        }
        if (has(*voices, "jobs")) {
            // a profile from before the bass' sequences, the chords' shapes or the pad's drones had none: it brings their default, not the song's choice (a saved profile holds complete jobs)
            Json jobs = spreadValue(*member(*voices, "jobs"));
            if (jobs.is_object()) for (const auto& [layer, first] : { std::pair("bass", "line"), std::pair("chords", "barre"), std::pair("pad", "pad") }) if (!jobs.contains(layer)) jobs[layer] = first;
            merged(t, "jobs", jobs);
            const Json* synths = sound != nullptr ? member(*sound, "synths") : nullptr; // as for the voices above
            for (const char* layer : { "bass", "pad" }) if (s.contains("synths") && s.at("synths").contains(layer) && (synths == nullptr || member(*synths, layer) == nullptr)) for (const char* flag : { "jobBefore", "jobHand" }) s["synths"][layer].erase(flag);
        }
    }
    if (layers != nullptr && has(*layers, "layers")) merged(t, "layers", *member(*layers, "layers"));
    if (mixer != nullptr && has(*mixer, "mix")) merged(s, "mix", *member(*mixer, "mix"));
    if (mixer != nullptr && has(*mixer, "pan")) merged(s, "pan", *member(*mixer, "pan")); // older profiles without pan leave the position as it is
    if (variant != nullptr) for (const char* k : { "seed", "variety" }) if (has(*variant, k)) t[k] = *member(*variant, k);
    if (form != nullptr && has(*form, "form")) t["form"] = *member(*form, "form");
    else if (r != nullptr && has(*r, "length") && isValidFormValue(orNull(member(t, "form")))
             && nearestSize(numberOf(*member(*r, "length"))) != nearestSize(formLengthOf(t.at("form")))) {
        // only a length and no form in the profile: the form is rolled again for another nearest target size (locks fall as with the target size);
        // with the same target size the form stays with its locks
        const Json& old = t.at("form");
        const Json* automatic = member(old, "auto");
        Json args = Json::object({ { "template", automatic != nullptr && truthy(*automatic) ? Json("auto") : orNull(member(old, "template")) }, { "style", orNull(member(s, "style")) },
                                   { "targetBars", *member(*r, "length") }, { "feel", orNull(member(old, "feel")) }, { "seed", orNull(member(t, "seed")) }, { "tags", orNull(member(t, "tags")) } });
        t["form"] = rollForm(args);
    }

    const Json errors = trackErrors(normalizedTrack(t));
    if (!errors.empty()) return Json::object({ { "ok", false }, { "errors", errors } });
    if (isValidFormValue(orNull(member(t, "form")))) t["length"] = num(formLengthOf(t.at("form"))); // with a form the sum of the parts is the length
    s["track"] = std::move(t);
    return Json::object({ { "ok", true }, { "session", std::move(s) } });
}

Json partIdsOf(const Json& parts) {
    Json out = Json::array();
    for (const std::string& id : partIds()) if (member(parts, id) != nullptr) out.push_back(id);
    return out;
}

Json mergeParts(const Json& base, const Json& over) {
    Json out = Json::object();
    for (const std::string& id : partIds()) {
        if (const Json* v = member(over, id)) out[id] = *v;
        else if (const Json* b = member(base, id)) out[id] = *b;
    }
    return out;
}

// ---------- profile.js ----------

Json LIMITS() { return Json::object({ { "name", NAME_LIMIT }, { "depth", DEPTH_LIMIT }, { "nodes", NODE_LIMIT }, { "file", FILE_LIMIT } }); }
Json FORMATS() { return Json::object({ { "FORMAT_PROFILE", "backingtrack-profile" }, { "FORMAT_FOLDER", "backingtrack-folder" }, { "PROFILE_VERSION", 2 }, { "FOLDER_VERSION", 1 } }); }

Json makeProfileFile(const Json& node) {
    return Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", cleanName(member(node, "name")) }, { "parts", sanitizeParts(orNull(member(node, "parts"))).at("parts") } });
}

Json makeFolderFile(const Json& node) {
    // exportNode({ ...node, type: 'folder' }).items: the root is exported as a folder whatever its type
    Json items = Json::array();
    const Json* list = member(node, "items");
    if (list != nullptr && list->is_array()) for (const Json& item : *list) { Json e = exportNode(item); if (!e.is_null()) items.push_back(std::move(e)); }
    Json out = Json::object({ { "format", "backingtrack-folder" }, { "version", 1 }, { "name", cleanName(member(node, "name")) } });
    const Json* backup = member(node, "backup");
    if (backup != nullptr && *backup == true) out["backup"] = true;
    out["items"] = std::move(items);
    return out;
}

namespace { Json parseValue(const Json& raw); }

Json parseFile(const Json& input) {
    // shortcut: a text that nests deeper than 64 levels counts as no JSON (track.cpp), where the web reads it; folders nest 8 deep at most, so no valid file comes near it, upgrade: if a format ever nests deeper
    try { // mirrors the JavaScript's try/catch at this place; no input known that reaches it
        if (!input.is_string()) return parseValue(input);
        const std::string& text = input.get_ref<const std::string&>();
        if (utf16Length(text) > FILE_LIMIT) return REJECT; // before anything is parsed or copied
        return parseValue(parsedText(text));
    } catch (const std::exception&) { return REJECT; }
}

namespace {
// the file as a value
Json parseValue(const Json& raw) {
    if (!raw.is_object()) return REJECT;
    Read st;
    const Json* format = member(raw, "format");
    Json node;
    if (format != nullptr && *format == "backingtrack-folder") {
        const Json* backup = member(raw, "backup");
        if (backup != nullptr && !backup->is_boolean()) ++st.skipped;
        const bool isBackup = backup != nullptr && *backup == true;
        if (isBackup) st.nodes = -1; // a backup: the root is only a container, its entries have level 1 and it is no node itself
        node = readNode(raw, isBackup ? 0 : 1, st, true);
        if (node.is_null() || node.at("items").empty()) return REJECT;
        if (isBackup) node["backup"] = true;
    } else if (format != nullptr && *format == "backingtrack-profile") {
        Json parts;
        if (member(raw, "parts") == nullptr) parts = legacyParts(raw, st.skipped);
        else { const Json r = sanitizeParts(*member(raw, "parts")); st.skipped += r.at("skipped").get<int>(); parts = r.at("parts"); }
        if (parts.is_null() || parts.empty()) return REJECT;
        node = Json::object({ { "type", "profile" }, { "name", cleanName(member(raw, "name")) }, { "parts", std::move(parts) } });
    } else return REJECT;
    return Json::object({ { "ok", true }, { "node", std::move(node) }, { "skipped", st.skipped } });
}
} // namespace

// ---------- ui/profile-factory.js, ui/profile-session.js, ui/session-store.js ----------

Json factoryProfiles() {
    Json out = Json::array();
    for (const Json& p : music().at("styles")) out.push_back(Json::object({ { "key", "factory:" + p.at("id").get<std::string>() }, { "styleId", p.at("id") } }));
    return out;
}

const std::vector<std::string>& ampLayers() { static const std::vector<std::string> ids { "chords", "lead", "bass" }; return ids; }

std::vector<std::string> ampChoices(const std::string& layer) {
    std::vector<std::string> out { "off" };
    const std::string kind = layer == "bass" ? "bass" : "guitar";
    for (const AmpEntry& e : soundData().amps) if (e.kind == kind) out.push_back(e.id);
    return out;
}

Json styleAmps(const std::string& styleId, const Json& voices) {
    Json out = Json::object();
    const Json complete = completeVoices(voices), &chords = complete.at("chords");
    const bool doubleBass = complete.at("bass").at("variant") == "upright", piano = Track::Voice { chords.at("id").get<std::string>(), chords.at("variant").get<std::string>() }.electricPiano();
    for (const Json& p : music().at("styles")) {
        if (p.at("id") != styleId) continue;
        const Json* amps = member(p, "amps");
        for (const std::string& layer : ampLayers()) {
            const Json* chosen = amps != nullptr ? member(*amps, layer) : nullptr;
            const std::vector<std::string> choices = ampChoices(layer);
            Json a = ampStart(layer);
            if ((piano && layer == "chords") || (doubleBass && layer == "bass")) a["preset"] = "off";
            else if (chosen != nullptr && oneOf(*chosen, choices)) a["preset"] = *chosen;
            if (layer == "chords" && p.value("double", false)) a["double"] = true;
            out[layer] = std::move(a);
        }
    }
    return out;
}

bool validAmps(const Json& amps) {
    if (!amps.is_object()) return false;
    for (auto it = amps.begin(); it != amps.end(); ++it) {
        if (!oneOf(Json(it.key()), ampLayers()) || !it.value().is_object()) return false;
        for (auto f = it.value().begin(); f != it.value().end(); ++f) {
            if (f.key() == "preset") { if (!oneOf(f.value(), ampChoices(it.key()))) return false; }
            else if (f.key() == "nam") { // a NAM profile's id: a whole number in decimal (namModelId: 48 bits)
                if (!f.value().is_string()) return false;
                const std::string id = f.value().get<std::string>();
                if (id.empty() || id.size() > 15 || !std::all_of(id.begin(), id.end(), [](char c) { return c >= '0' && c <= '9'; })) return false;
            } else if (f.key() == "namName") { if (!f.value().is_string() || f.value().get<std::string>().size() > NAM_NAME_LIMIT) return false; }
            else if (f.key() == "full") { if (!f.value().is_boolean()) return false; }
            else if (f.key() == "double") { if (it.key() != "chords" || !f.value().is_boolean()) return false; } // the rhythm guitar played twice
            else if (f.key() == "auto") { if (!f.value().is_boolean()) return false; } // chosen by the style (the automatic choice)
            else if (f.key() == "start") { // where the profile's knobs started, if not in the middle (session.cpp putNam)
                if (!f.value().is_object()) return false;
                for (auto k = f.value().begin(); k != f.value().end(); ++k)
                    if ((k.key() != "gain" && k.key() != "tone") || !k.value().is_number() || k.value().get<double>() < 0 || k.value().get<double>() > 1) return false;
            }
            else if (f.key() == "gain" || f.key() == "tone" || f.key() == "bass" || f.key() == "mid" || (f.key() == "mix" && it.key() == "bass")) { if (!f.value().is_number() || f.value().get<double>() < 0 || f.value().get<double>() > 1) return false; }
            else return false;
        }
    }
    return true;
}

bool namIdText(const Json& id) {
    if (!id.is_string()) return false;
    const std::string& t = id.get_ref<const std::string&>();
    return !t.empty() && t.size() <= 15 && std::all_of(t.begin(), t.end(), [](char c) { return c >= '0' && c <= '9'; });
}

AmpKnobs namStartKnobs(const Json& library, const Json& nams, const std::string& layer, const Json& id) {
    AmpKnobs k;
    if (layer == "bass" || !id.is_string()) return k;
    const Json* entry = playableNam(library, id.get<std::string>());
    const Json* sound = entry != nullptr ? member(*entry, "sound") : nullptr;
    const auto known = std::find_if(nams.begin(), nams.end(), [&](const Json& n) { return n.value("id", "") == id.get<std::string>(); });
    if (sound == nullptr || known == nams.end()) return k;
    const Json tags = known->value("tags", Json::array());
    const auto has = [&](std::initializer_list<const char*> any) { return std::any_of(any.begin(), any.end(), [&](const char* t) { return std::find(tags.begin(), tags.end(), t) != tags.end(); }); };
    const auto percent = [](double x) { return jsRound(std::clamp(x, 0.0, 1.0) * 100) / 100; };
    const bool clean = has({ "clean" }), quiet = clean || has({ "warm", "chime", "crunch" });
    if (!quiet && !has({ "drive", "highgain", "fuzz" })) return k;
    if (clean) k.gain = percent(0.5 + sound->at(0).get<double>() / 48);
    // The share of 4 to 7 kHz measured of the user's 31 profiles (2026-12-23): clean to crunchy ones lie around -17 dB, driven ones around -14; those two
    // and more than 3.5 dB above (a Roland JC-120, a Big Muff) are the ones sharper in a song than any real guitar measured. The shelf from 2 kHz on moves
    // that band by three quarters of its own dB.
    const double over = sound->at(clean ? 1 : 2).get<double>() - (quiet ? -17.0 : -14.0);
    if (over > 3.5) k.tone = percent(0.5 - over / 0.75 / 24);
    return k;
}

const Json* playableNam(const Json& library, const std::string& id) {
    if (!library.is_array()) return nullptr;
    for (const Json& e : library)
        if (e.value("id", "") == id && e.value("playable", false)) return &e;
    return nullptr;
}

Json knownNamTags(const Json& tags) {
    Json out = Json::array();
    if (!tags.is_array()) return out;
    for (const std::string& known : soundData().namTags)
        if (std::any_of(tags.begin(), tags.end(), [&](const Json& t) { return t == known; })) out.push_back(known);
    return out;
}

Json defaultNamSettings() { return Json::object({ { "quality", "lite" }, { "auto", true }, { "probe", "mix" } }); }

Json namTagsFrom(const Json& names, const std::string& title) {
    // the words, lower case, "-" and "_" (and anything else not a letter or digit) as spaces, framed by spaces: " edge of breakup " matches whole words
    std::string text = " ";
    const auto add = [&](const std::string& t) {
        for (const char c : t) text += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : ' ';
        text += ' ';
    };
    if (names.is_array()) for (const Json& n : names) if (n.is_string()) add(n.get<std::string>());
    add(title);
    std::string squeezed;
    for (const char c : text) if (!(c == ' ' && !squeezed.empty() && squeezed.back() == ' ')) squeezed += c;
    const auto has = [&](const char* phrase) { return squeezed.find(std::string(" ") + phrase + " ") != std::string::npos; };
    Json found = Json::array();
    if (has("bass")) { // a bass's: only its own sounds
        if (has("warm")) found.push_back("basswarm");
        if (has("growl")) found.push_back("bassgrowl");
        if (has("drive") || has("overdrive") || has("distortion")) found.push_back("bassdrive");
        return knownNamTags(found);
    }
    if (has("clean") || has("edge of breakup")) found.push_back("clean");
    if (has("warm")) found.push_back("warm");
    if (has("chime")) found.push_back("chime");
    if (has("crunch") || has("edge of breakup")) found.push_back("crunch");
    if (has("drive") || has("overdrive") || has("distortion") || has("distorted")) found.push_back("drive");
    if (has("high gain") || has("highgain") || has("metal")) found.push_back("highgain");
    if (has("fuzz")) found.push_back("fuzz");
    return knownNamTags(found);
}

bool playsAmp(const Json& voices, const std::string& layer) {
    const Json v = completeVoices(voices).at(layer);
    const auto on = soundData().ampVoices.find(layer);
    return on != soundData().ampVoices.end() && on->second.count(layer + "/" + v.at("id").get<std::string>() + "/" + v.at("variant").get<std::string>()) > 0;
}

Json ampTuning(const Json& amps, bool fullByDefault) {
    Json out = Json::object();
    if (!amps.is_object()) return out;
    const auto& all = soundData().amps;
    for (const std::string& layer : ampLayers()) {
        const Json* a = member(amps, layer);
        if (a == nullptr || !a->is_object()) continue;
        const Json& preset = orNull(member(*a, "preset"));
        const auto at = std::find_if(all.begin(), all.end(), [&](const AmpEntry& e) { return preset.is_string() && e.id == preset.get<std::string>(); });
        const Json& nam = orNull(member(*a, "nam"));
        if (member(*a, "double") != nullptr && a->at("double") == true) out["amp/" + layer]["double"] = 1; // with the amp off, too
        if (at == all.end() && !nam.is_string()) continue; // "off"
        const auto knob = [&](const char* name) { const Json& v = orNull(member(*a, name)); return v.is_number() ? v.get<double>() : 0.5; };
        out["amp/" + layer].update(Json::object({ { "preset", num(at == all.end() ? -1.0 : static_cast<double>(at - all.begin())) }, { "gain", num((knob("gain") - 0.5) * 48) },
                                                  { "tone", num((knob("tone") - 0.5) * 24) }, { "mix", num(layer == "bass" ? knob("mix") : 1.0) } }));
        if (nam.is_string()) out["amp/" + layer]["nam"] = num(std::stod(nam.get<std::string>())); // the engine plays the model where it has it, else the preset
        for (const char* band : { "bass", "mid" }) if (member(*a, band) != nullptr) out["amp/" + layer][band] = num((knob(band) - 0.5) * 24); // missing: flat, as before the knobs
        const Json& full = orNull(member(*a, "full"));
        if (full.is_boolean() ? full.get<bool>() : fullByDefault) out["amp/" + layer]["full"] = 1;
    }
    return out;
}

Json factoryParts(const std::string& styleId) {
    for (const Json& p : music().at("styles")) {
        if (p.at("id") != styleId) continue;
        Json rhythm = Json::object({ { "fullness", p.value("fullness", Json(0.5)) } });
        for (const char* k : { "band", "keys" }) if (p.contains(k)) rhythm[k] = p.at(k);
        return Json::object({ { "tempo", Json::object({ { "bpm", p.at("bpm") }, { "meter", Json::array({ 4, 4 }) } }) },
                              { "style", Json::object({ { "style", p.at("id") }, { "tags", p.at("tags") }, { "factory", true } }) }, // a copy loads as the factory profile does (loadProfile)
                              { "sound", Json::object({ { "timbre", Json::object() }, { "amps", styleAmps(styleId, p.at("voices")) } }) },
                              { "voices", Json::object({ { "voices", p.at("voices") } }) },
                              { "layers", Json::object({ { "layers", p.at("layers") } }) },
                              { "rhythm", rhythm } });
    }
    throw std::invalid_argument("factoryParts: no such style");
}

namespace {
const std::vector<std::string>& sessionFields() {
    static const std::vector<std::string> f { "track", "scale", "style", "chordColor", "chordColorFromStyle", "tempoFromStyle", "voicesFromStyle", "mix", "pan", "organ", "amps", "synths", "progressions", "held" };
    return f;
}
} // namespace

Json readSession(const Json& state) {
    if (!state.is_object()) throw std::invalid_argument("readSession: no state");
    Json out = Json::object();
    for (const std::string& k : sessionFields()) if (const Json* v = member(state, k)) out[k] = *v;
    return out;
}

void writeSession(Json& state, const Json& session) {
    if (!state.is_object() || !isObject(orNull(member(state, "track"))) || !session.is_object() || !isObject(orNull(member(session, "track"))))
        throw std::invalid_argument("writeSession: no state or session");
    const Json st = state.at("track"); // copies: `state` gets new fields below, which would invalidate references into it
    const Json& sn = session.at("track");
    const auto same = [](const Json* a, const Json* b) { return (a == nullptr && b == nullptr) || (a != nullptr && b != nullptr && *a == *b); }; // ===, for numbers and texts
    // tempo or meter come from the profile now: the remembered value of the last change of meter no longer holds (else it stays)
    if (!same(member(st, "bpm"), member(sn, "bpm")) || meterKey(orNull(member(st, "meter"))) != meterKey(orNull(member(sn, "meter")))) state.erase("tempoRef");
    // the target size and the knobs of the page follow the loaded form (applyParts has set the length from the sum already, or rolled it again);
    // an untouched form keeps its target size, also if the sum is a little off
    const Json* form = member(sn, "form");
    if (isValidFormValue(orNull(form))) state["formFeel"] = spreadValue(orNull(member(*form, "feel")));
    const std::optional<std::string> now = form != nullptr ? std::optional<std::string>(stringify(*form)) : std::nullopt;
    const Json* before = member(st, "form");
    const std::optional<std::string> was = before != nullptr ? std::optional<std::string>(stringify(*before)) : std::nullopt;
    if (!same(member(sn, "length"), member(st, "length")) || now != was) {
        const Json* length = member(sn, "length");
        if (length == nullptr || !length->is_number()) throw std::invalid_argument("writeSession: length is no number"); // shortcut: a length is a number (applyParts), upgrade: if a caller hands another kind
        state["formTarget"] = num(nearestSize(length->get<double>()));
    }
    for (const std::string& k : sessionFields()) {
        if (const Json* v = member(session, k)) state[k] = *v;
        // bars from before the codes have none: the entry without a code, its roll the track's seed (the track came first); bars no code builds, so the chords held
        else if (k == "progressions") { // one entry per progression of the track
            state[k] = Json::array();
            for (size_t i = 0; i < progressionSpans(state.at("track")).size(); ++i)
                state[k].push_back(Json::object({ { "code", nullptr }, { "roll", orNull(member(state.at("track"), "seed")) },
                                                  { "held", Json::object({ { "pattern", false }, { "layout", false }, { "ending", false }, { "spice", false }, { "chords", true } }) } }));
        }
        else if (k == "held") state[k] = Json::object({ { "count", false } });
        else if (k != "amps") state.erase(k); // a session from before the amps keeps them
    }
    // not here: saveMix(layoutStorage, state.mix, state.pan), the browser's memory of the mixer; the session writes it after this (session.cpp, mix.json)
    state["notice"] = nullptr;
    state["errors"] = Json::array();
}

Json saveLast(Storage& storage, const Json& session, const Json& bar, const Json& at) {
    Json entry = Json::object({ { "parts", captureParts(session, Json()) }, { "bar", bar }, { "at", at } });
    if (!entry.at("parts").contains("form")) entry["noForm"] = true; // a missing part alone leaves the form of the song that is open then
    storage.write(SESSION_NAME, stringify(entry)); // a failing write is ignored: without storage the entry holds until the page is loaded again
    return entry;
}

Json loadLast(Storage& storage) {
    try { // mirrors the JavaScript's try/catch at this place; no input known that reaches it
        const std::optional<std::string> text = storage.read(SESSION_NAME);
        const Json raw = text ? parsedText(*text) : Json();
        if (!raw.is_object()) return Json(); // the web: raw?.parts of anything else is undefined, and sanitizeParts of that has no parts
        const Json parts = sanitizeParts(orNull(member(raw, "parts"))).at("parts");
        for (const char* id : { "harmony", "tempo", "style", "variant" }) if (!parts.contains(id)) return Json(); // without them the session can be neither continued nor named
        const Json* scale = member(parts.at("harmony"), "scale");
        const Json* styleId = member(parts.at("style"), "style");
        if (scale == nullptr || !truthy(*scale) || styleId == nullptr || !truthy(*styleId)) return Json();
        const Json* bar = member(raw, "bar");
        const Json* at = member(raw, "at");
        Json out = Json::object({ { "parts", parts }, { "bar", isInteger(bar) && bar->get<double>() >= 0 ? *bar : Json(0) }, { "at", isFiniteNumber(at) ? *at : Json() } });
        if (const Json* none = member(raw, "noForm"); none != nullptr && *none == true && !parts.contains("form")) out["noForm"] = true;
        return out;
    } catch (const std::exception&) { return Json(); }
}

} // namespace btg::detail
