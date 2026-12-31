// Checks the core's logic function by function against the frozen set native/core/tests/golden/logic: one file <function>.json each.
//   btg_logic_tests <folder> [--accept]
//   btg_logic_tests <folder> --show <function> <place>   the input of one frozen case (place: its number in its file, from 0, as the messages give it) and the result
//                                                        the core gives for it now; judges and writes nothing
// The files say what they hold: the function, how many cases the run against the web had when the set was frozen (`of`), the step (`every`: every
// k-th case is kept, so that the kept inputs are at most 250,000 bytes of JSON text; `session` keeps all, `compareNames` every 1000th), and the
// cases: the input as given and `sum`, the FNV-1a checksum (fnv.h) of the result in a byte form in which every number is its IEEE-754 bits, the
// order of an array and the names of an object's members count (`session` also a `derived` checksum per step). A function whose comparison has an
// exception that a checksum cannot express (renderString, below) keeps the expected value `out`, compared as the parity test compared events
// (json_compare.h): numbers bit for bit ("identical") or within 1.5e-6 ("close", which fails too: a difference in the last bits, possibly another
// platform's math library; an exception has to be ruled and named here); anything else fails, also an unknown fn.
// A wanted change of a function is accepted by running with --accept: it rewrites `sum` (and `derived`, and the `out` of a value case that
// fails; inputs, the set of cases, `of` and `every` never) and prints which. How to take a wanted change: --show a case the change should move
// (several, with the function's other forms of input), into files; make the change; --show them again and compare the files (what moved is the
// change, nothing else may); run --accept; review the diff of the frozen files (hex only) and commit them together with the change.
// To add cases to a function: write them into its file by hand, `{"in":<input>,"sum":"0000000000000000"}` (a session also `"derived"`, one "" per
// step; renderString `"out"` instead of `sum`), raise `of` so that ceil(of / every) is the number of cases (by 1 per case where `every` is 1), then run
// --accept: it rewrites the sums, and a plain run must pass (tried on a copy: one case more in chordName.json). To add a function: add it to FUNCTIONS and write its file <function>.json the same way; until the file
// exists the function is `untested` and --accept refuses. When a function's input form changes every frozen case of it throws and --accept refuses:
// rewrite the `in` texts first (a script of your own over that one file, nothing else), then run --accept. The tool that wrote the sets
// (export-logic.mjs) is at the tag web-final.
// The one ruled exception (progress.md, "Task 24: Ruling", named before any run): a renderString case that is close passes, and their number
// is printed. The string model calls sin, cos, exp, pow and sqrt per partial and per sample, the C runtime's where the web calls V8's; the
// one case close on MSVC (task-24-report.md) differs from the web because one sin returns the other neighbour of a value that lies within
// 1.2e-20 of the midpoint of two doubles, and with V8's results in place of the C runtime's the core's samples are the web's bit for bit.
#include "../src/synth_values.h"
#include "../src/nam_amp.h"
#include "../src/articulation_internal.h"
#include "../src/band.h"
#include "../src/convolver.h"
#include "../src/form_internal.h"
#include "../src/generator_internal.h"
#include "../src/guide.h"
#include "../src/harmony.h"
#include "../src/profiles.h"
#include "../src/sound_data.h"
#include "../src/sound_model.h"
#include "../src/string_model.h"
#include "../src/timbre.h"
#include "../src/track_internal.h"
#include "btg/generator.h"
#include "btg/session.h"
#include "btg/track.h"
#include "fnv.h"
#include "json_compare.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <tuple>

extern const unsigned char btg_sound_json[]; // native/core/data/sound.json, embedded by CMake
extern const unsigned int btg_sound_json_size;
extern const unsigned char btg_grooves_json[]; // native/core/data/grooves.json, embedded by CMake
extern const unsigned int btg_grooves_json_size;

using json = nlohmann::json;
using namespace btg::detail;
using btg::Engine;

namespace {

json toJson(Timbre t) {
    json j = json::object();
    forEachField(t, [&](const char* group, const char* field, double& v) { j[group][field] = v; });
    return j;
}
json toJson(const MasterParams& p) { return { { "shelfDb", p.shelfDb }, { "level", p.level }, { "shelfFreq", p.shelfFreq }, { "echoWet", p.echoWet }, { "echoFeedback", p.echoFeedback },
    { "echoTone", p.echoTone }, { "reverbWet", p.reverbWet }, { "roomSize", p.roomSize }, { "roomWet", p.roomWet }, { "width", p.width } }; }
json toJson(const DrumParams& p) { return { { "kickStart", p.kickStart }, { "kickEnd", p.kickEnd }, { "kickDrop", p.kickDrop }, { "kickDecay", p.kickDecay }, { "kickPeak", p.kickPeak },
    { "kickClick", p.kickClick }, { "snareFreq", p.snareFreq }, { "snareQ", p.snareQ }, { "snareNoise", p.snareNoise }, { "snareClick", p.snareClick }, { "snareTone", p.snareTone },
    { "snareDecay", p.snareDecay }, { "hatFreq", p.hatFreq }, { "hatPeak", p.hatPeak }, { "hatClosedDecay", p.hatClosedDecay }, { "hatOpenDecay", p.hatOpenDecay },
    { "roomSend", p.roomSend } }; }
json toJson(const BassParams& p) { return { { "sawDetune", p.sawDetune }, { "q", p.q }, { "lpStart", p.lpStart }, { "lpEnd", p.lpEnd }, { "lpTime", p.lpTime }, { "sawMix", p.sawMix },
    { "triMix", p.triMix }, { "sineGain", p.sineGain }, { "peak", p.peak }, { "sustain", p.sustain }, { "attack", p.attack }, { "release", p.release }, { "holdMin", p.holdMin },
    { "holdCut", p.holdCut } }; }
json toJson(const ChordParams& p) { return { { "lpStart", p.lpStart }, { "lpEnd", p.lpEnd }, { "lpTime", p.lpTime }, { "holdScale", p.holdScale }, { "release", p.release }, { "peak", p.peak },
    { "attack", p.attack }, { "chorusMix", p.chorusMix }, { "chorusDetune", p.chorusDetune }, { "tremRate", p.tremRate }, { "tremDepth", p.tremDepth }, { "tremBase", p.tremBase } }; }
json toJson(const PadParams& p) { return { { "attack", p.attack }, { "peak", p.peak }, { "holdMin", p.holdMin }, { "holdCut", p.holdCut }, { "holdAttack", p.holdAttack },
    { "release", p.release }, { "cutoff", p.cutoff }, { "q", p.q }, { "lfoSpeed", p.lfoSpeed }, { "lfoDepth", p.lfoDepth }, { "spread", p.spread }, { "extraMix", p.extraMix },
    { "shimmerMix", p.shimmerMix } }; }
json toJson(const FxStage& s) { return { { "mix", s.mix }, { "drive", s.drive }, { "makeup", s.makeup } }; }
json toJson(const FxChainParams& p) { return { { "active", p.active }, { "od", toJson(p.od) }, { "dist", toJson(p.dist) }, { "fuzz", toJson(p.fuzz) }, { "cab", p.cab },
    { "fuzzInput", p.fuzzInput } }; }
json toJson(const ModParams& p) { return { { "active", p.active }, { "vibrato", { { "on", p.vibrato.on }, { "hz", p.vibrato.hz }, { "depth", p.vibrato.depth } } },
    { "chorus", { { "wet", p.chorus.wet }, { "norm", p.chorus.norm } } } }; }

// a group as the core reads it: completeTimbre({ <group>: in })
Timbre group(const char* name, const json& in) { return completeTimbre(json { { name, in } }.dump()); }
double number(const json& in, const char* field) { const auto f = in.find(field); return f != in.end() && f->is_number() ? f->get<double>() : NAN; }
Engine::Layer layerOf(const std::string& name) {
    static const std::map<std::string, Engine::Layer> LAYERS { { "drums", Engine::drums }, { "bass", Engine::bass }, { "chords", Engine::chords }, { "pad", Engine::pad },
                                                               { "lead", Engine::lead }, { "percussion", Engine::percussion } };
    return LAYERS.at(name);
}
json toJson(const LayerFx& p) { return { { "ref", p.ref }, { "trim", { { "od", p.trim.od }, { "dist", p.trim.dist }, { "fuzz", p.trim.fuzz } } }, { "odSlope", p.odSlope },
    { "distHp", p.distHp }, { "toneHz", p.toneHz }, { "cabHp", p.cabHp }, { "cabLp", p.cabLp }, { "cabPeakHz", p.cabPeakHz }, { "cabPeakDb", p.cabPeakDb } }; }

// Task 25: the track check. The helpers work on ordered_json (the order of keys is the text's); the comparison does not look at the order of an object's keys.
Json ordered(const json& j) { return Json::parse(j.dump()); }
json plain(const Json& j) { return json::parse(j.dump()); }
// the web's `undefined` is { undefined: true }, a value { value }; a helper that throws in the web throws std::invalid_argument here: { threw: true }
json thrown(const std::function<Json()>& call) {
    try { return plain(call()); } catch (const std::invalid_argument&) { return json { { "threw", true } }; }
}
// the text of the track functions: their `in` is the track's text, their output a text
json parsed(const std::string& text) { return json::parse(text, nullptr, false); }
// Task 26: the argument of a case, null where the case leaves it out (the web's undefined)
Json argument(const Json& in, const char* name) { const auto found = in.find(name); return found == in.end() ? Json() : *found; }
// Task 27: a value the web calls with as `undefined` is { "$undefined": true } in a case (JSON has none); the core takes it as a discarded value
Json undefinedOf(const Json& v) { return v.is_object() && v.size() == 1 && v.contains("$undefined") ? Json(Json::value_t::discarded) : v; }
Json patchOf(const Json& patch) {
    Json out = patch;
    if (out.is_object()) for (auto it = out.begin(); it != out.end(); ++it) it.value() = undefinedOf(it.value());
    return out;
}

// Task 30b: the session's storage in a sequence: the stored texts by name. A step can make every write fail ("false": write returns false, "throw": it throws) and,
// for a new session, every read ("none": nothing, "throw"). Every write is logged as the reference logs the web's setItem: [name, text, took].
struct SequenceStorage : btg::Storage {
    std::map<std::string, std::string> files;
    std::string failWrites, failReads;
    std::string failName; // the checks of Review Focus 3: only the writes of this name fail
    json log = json::array();
    std::optional<std::string> read(const std::string& name) override {
        if (failReads == "throw") throw std::runtime_error("the storage cannot be read");
        if (!failReads.empty()) return std::nullopt;
        const auto it = files.find(name);
        return it == files.end() ? std::nullopt : std::optional<std::string>(it->second);
    }
    bool write(const std::string& name, const std::string& text) override {
        log.push_back(json::array({ name, text, failWrites.empty() && name != failName }));
        if (failWrites == "throw") throw std::runtime_error("the storage is full");
        if (!failWrites.empty() || name == failName) return false;
        files[name] = text;
        return true;
    }
};
// FNV-1a, 64 bits, of the text's bytes, in hexadecimal (export-logic.mjs `fnv`, which wrote the references at the tag web-final)
std::string fnv(const std::string& text) {
    btg::test::Fnv f;
    f.raw(text);
    return f.hex();
}
// The order of the progression blocks: a progression's number (7.3.1.2) is places in the lists of music.json (progressions of each mode, blocks.layouts, endings,
// spices), shared between users, so a list may only grow at its end and no entry may change what it builds. blocks-order.json (one folder above the frozen files)
// holds { "name": <name or id>, "sum": <FNV-1a, 32 bits, of the entry's compact JSON text without `styles` (the weights may change), 8 hex digits> } per entry.
// Returns what is wrong, one text per finding (none: all is well). An entry of the data that is not frozen yet comes with the line to add; for any other finding
// the text says to restore the entry in music.json: a frozen line is never edited.
std::string fnv32(const std::string& text) { // FNV-1a, 32 bits, eight lower-case hex digits
    uint32_t hash = 0x811c9dc5u;
    for (const unsigned char byte : text) { hash ^= byte; hash *= 0x01000193u; }
    char hex[9];
    std::snprintf(hex, sizeof hex, "%08x", hash);
    return hex;
}
std::string entrySum(Json entry) { entry.erase("styles"); return fnv32(entry.dump()); } // the entry's keys stay in the file's order (ordered_json)
std::vector<std::string> orderProblems(const Json& frozen, const Json& music) {
    std::vector<std::string> out;
    const Json none = Json::array();
    const auto nameOf = [](const Json& entry) { return entry.at(entry.contains("id") ? "id" : "name").get<std::string>(); };
    const auto compare = [&](const std::string& what, const Json& was, const Json& now) {
        for (size_t i = 0; i < was.size(); ++i) {
            const std::string place = what + " place " + std::to_string(i + 1), name = was[i].at("name").get<std::string>();
            const std::string restore = "; restore the entry in music.json, a frozen line is never edited";
            if (i >= now.size()) out.push_back(place + ": the frozen " + name + " is gone, the list is shorter" + restore);
            else if (nameOf(now[i]) != name) out.push_back(place + ": frozen " + name + ", now " + nameOf(now[i]) + " (reordered, or an entry inserted)" + restore);
            else if (entrySum(now[i]) != was[i].at("sum").get<std::string>()) out.push_back(place + " " + name + ": what the entry builds changed (its sum is not the frozen one)" + restore);
        }
        for (size_t i = was.size(); i < now.size(); ++i)
            out.push_back(what + " place " + std::to_string(i + 1) + ": not frozen yet, add to blocks-order.json: { \"name\": " + Json(nameOf(now[i])).dump() + ", \"sum\": \"" + entrySum(now[i]) + "\" }");
    };
    const Json& blocks = music.at("blocks");
    const Json& patterns = music.at("progressions");
    for (const char* list : { "layouts", "endings", "spices" }) compare(list, frozen.at(list), blocks.at(list));
    std::set<std::string> modes;
    for (const auto& [mode, list] : frozen.at("progressions").items()) modes.insert(mode);
    for (const auto& [mode, list] : patterns.items()) modes.insert(mode);
    for (const std::string& mode : modes) {
        if (!music.at("modes").contains(mode)) out.push_back("progressions of " + mode + ": music.modes does not know the mode");
        compare("progressions of " + mode, frozen.at("progressions").contains(mode) ? frozen.at("progressions").at(mode) : none, patterns.contains(mode) ? patterns.at(mode) : none);
    }
    for (const auto& [mode, list] : music.at("modes").items())
        if (!patterns.contains(mode)) out.push_back("progressions of " + mode + ": the mode is in music.modes but has no list");
    std::set<std::string> styles { "*" };
    for (const Json& style : music.at("styles")) styles.insert(style.at("id").get<std::string>());
    const auto knownStyles = [&](const std::string& what, const Json& entry) {
        if (entry.contains("styles"))
            for (const auto& [style, weight] : entry.at("styles").items())
                if (!styles.count(style)) out.push_back(what + " " + nameOf(entry) + ": the style " + style + " in styles is not in music.styles");
    };
    for (const auto& [mode, list] : patterns.items()) for (const Json& entry : list) knownStyles("progressions of " + mode, entry);
    for (const char* list : { "layouts", "endings", "spices" })
        for (const Json& entry : blocks.at(list)) {
            knownStyles(list, entry);
            if (std::string(list) == "spices" && !knowsSpiceKind(entry.value("kind", std::string()))) out.push_back("spices " + nameOf(entry) + ": the core does not build the kind " + entry.value("kind", std::string("(none)")));
            // modes and chord qualities named inside an entry: an unknown one would leave the block out in silence
            const auto knownMode = [&](const std::string& mode) { if (!music.at("modes").contains(mode)) out.push_back(std::string(list) + " " + nameOf(entry) + ": the mode " + mode + " is not in music.modes"); };
            if (entry.contains("byMode")) for (const auto& [mode, value] : entry.at("byMode").items()) knownMode(mode);
            if (entry.contains("modes")) for (const Json& mode : entry.at("modes")) knownMode(mode.is_string() ? mode.get<std::string>() : mode.dump());
            const auto knownQuality = [&](const char* field, const Json* value) {
                if (value != nullptr && !(value->is_string() && music.at("chords").contains(value->get<std::string>())))
                    out.push_back(std::string(list) + " " + nameOf(entry) + ": the chord quality " + (value->is_string() ? value->get<std::string>() : value->dump()) + " in " + field + " is not in music.chords");
            };
            for (const char* field : { "to", "quality", "target" }) knownQuality(field, entry.contains(field) ? &entry.at(field) : nullptr);
            if (entry.contains("add") && entry.at("add").contains("quality")) knownQuality("add.quality", &entry.at("add").at("quality"));
        }
    return out;
}
// The guided chord choice: chordGuide's answer as text, the canonical form of native/tools/guide-golden.mjs (described there), whose FNV-1a over 32 bits guide.json keeps.
// pitches false: tones and chord names as the core writes them, for the checks by hand. A reason is key(name=value,...), its values sorted by name.
std::string guideReason(const Json& reason, bool pitches) {
    static const std::set<std::string> TONES { "fromRoot", "toRoot", "tone", "third", "fifth", "tonicNote", "root", "tones" }, NAMES { "from", "to", "name", "tonic", "target", "chord" };
    const auto tone = [&](const Json& t) { return pitches ? std::to_string(noteToPcOf(t)) : t.get<std::string>(); };
    std::string out = reason.at("key").get<std::string>();
    if (!reason.contains("params")) return out;
    std::map<std::string, std::string> values;
    for (const auto& [name, v] : reason.at("params").items()) {
        std::string& text = values[name];
        if (v.is_object()) text = guideReason(v, pitches);
        else if (TONES.count(name) && v.is_array()) for (const Json& t : v) text += (&t == &v.front() ? "" : " ") + tone(t);
        else if (TONES.count(name)) text = tone(v);
        else if (NAMES.count(name)) { // the pitch class of the root and the rest of the name: Am is 9m
            const std::string s = v.get<std::string>();
            const size_t cut = s.find_first_not_of("#b", 1);
            text = pitches ? std::to_string(noteToPcOf(Json(s.substr(0, cut)))) + (cut == std::string::npos ? "" : s.substr(cut)) : s;
        } else throw std::runtime_error("no canonical form for the value " + name);
    }
    out += '(';
    for (const auto& [name, text] : values) out += (name == values.begin()->first ? "" : ",") + name + "=" + text;
    return out + ')';
}
std::string guideReasons(const Json& reasons, bool pitches) { // joined by "+"
    std::string out;
    for (const Json& r : reasons) out += (out.empty() ? "" : "+") + guideReason(r, pitches);
    return out;
}
std::string guideParagraphs(const Json& explain, bool pitches) { // joined by "/"
    std::string out;
    for (const Json& p : explain) out += (&p == &explain.front() ? "" : "/") + guideReasons(p, pitches);
    return out;
}
std::string guideText(const Json& guide, bool kinds) {
    const auto pcs = [](const Json& tones) { std::string out; for (const Json& t : tones) out += (out.empty() ? "" : " ") + std::to_string(noteToPcOf(t)); return out; };
    std::string out;
    for (const char* list : { "inKey", "outside" })
        for (const Json& row : guide.at(list)) {
            if (!out.empty()) out += '\n';
            out += std::to_string(noteToPcOf(row.at("root"))) + " " + row.at("base").get<std::string>() + " " + row.at("group").get<std::string>() + " | " + guideReasons(row.at("words"), true)
                 + " | " + guideParagraphs(row.at("explain"), true);
            if (!kinds) continue;
            out += " | ";
            for (const Json& k : row.at("kinds"))
                out += (&k == &row.at("kinds").front() ? "" : ";") + k.at("quality").get<std::string>() + ":" + pcs(k.at("tones")) + ":" + pcs(k.at("outside")) + ":" + guideParagraphs(k.at("explain"), true);
        }
    return out;
}
json changeOf(const btg::Session::Change& c) {
    return { { "events", c.events }, { "sound", c.sound }, { "voices", c.voices }, { "tempo", c.tempo }, { "mix", c.mix }, { "restart", c.restart }, { "inPlace", c.inPlace },
             { "profiles", c.profiles } };
}
// the order of an object's keys at every level, as export-logic.mjs `keyOrder` wrote it (at the tag web-final): {"key":<order of its value>,...}, [<order of each entry>], nothing for a value
std::string keyOrder(const Json& v) {
    std::string out;
    if (v.is_array()) {
        out += '[';
        for (size_t i = 0; i < v.size(); ++i) out += (i ? "," : "") + keyOrder(v[i]);
        return out + ']';
    }
    if (!v.is_object()) return out;
    out += '{';
    for (auto it = v.begin(); it != v.end(); ++it) out += (it == v.begin() ? "" : ",") + stringify(Json(it.key())) + ":" + keyOrder(it.value());
    return out + '}';
}
// Task 31, fix round 2: Session::replaceKey (session.h). On the states of the sequences (every REPLACE_EVERY-th step), for candidate actions of many
// kinds (those with a key, and those that must have none: what does nothing on the value shown, what writes, counts, rolls, toggles or marks a value as
// set by hand), with three values each (two others and the one the state shows): whenever an older and a newer one have the same non-empty key, the
// older, then the newer gives on one copy of the session exactly what the newer alone gives on another: state(), track(), sound(), tuning(), profiles(),
// the newer's flags, every stored text. A key on an action for which that fails, fails here. Only directly one after the other: with an action of
// another key between, leaving out the older changes the order of the timbre's groups and fields in the track (a check of that, run once, failed
// 1,033 of 14,994 times on exactly that), so the shell drops only an action whose newer one comes directly behind it.
constexpr size_t REPLACE_EVERY = 4;
long long replaceChecks = 0, replaceWrong = 0;
std::set<std::string> replaceMet; // the keys the check met
std::string actionText(const char* name, json fields) { fields["action"] = name; return fields.dump(); }
struct Candidate { std::function<std::string(const json&)> make; std::vector<json> values; }; // values: two others, then the one the state shows
std::vector<Candidate> replaceCandidates(const json& s, size_t k) {
    const json& t = s.at("track");
    const auto percent = [](const json& v, int otherwise) { return v.is_number() ? json(std::lround(v.get<double>() * 100)) : json(otherwise); };
    const auto at = [](const json& o, const std::string& key) { return o.is_object() && o.contains(key) ? o.at(key) : json(); };
    static const std::vector<std::string> channels { "drums", "bass", "chords", "pad", "lead", "percussion", "master" };
    static const std::vector<std::string> layers { "drums", "bass", "chords", "pad", "lead", "percussion" };
    static const std::vector<std::string> knobs { "complexity", "loose", "ornaments", "fullness" }, feels { "structure", "dynamics", "pauses", "randomness" };
    static const std::vector<std::string> paths = [] { std::vector<std::string> out; Timbre timbre; forEachField(timbre, [&](const char* g, const char* f, double&) { out.push_back(std::string(g) + "." + f); }); return out; }();
    const std::string ch = channels[k % channels.size()], layer = layers[k % layers.size()], knob = knobs[k % knobs.size()], feel = feels[k % feels.size()];
    const auto timbreAt = [&](size_t i) {
        const std::string path = paths[i % paths.size()], group = path.substr(0, path.find('.')), name = path.substr(path.find('.') + 1);
        return Candidate { [group, name](const json& v) { return actionText("setTimbre", { { "group", group }, { "field", name }, { "value", v } }); },
                           { 13, 87, percent(at(at(at(t, "timbre"), group), name), 50) } };
    };
    const json& sections = at(at(t, "form"), "sections");
    const json part = sections.is_array() && s.at("selectedPart").get<size_t>() < sections.size() ? sections.at(s.at("selectedPart").get<size_t>()) : json::object();
    const auto edit = [](const char* name) { return [name](const json& v) { return actionText("editPart", { { "field", name }, { "value", v } }); }; };
    const json meter = t.at("meter");
    const std::string meterKey = std::to_string(meter.at(0).get<int>()) + "/" + std::to_string(meter.at(1).get<int>());
    return {
        { [ch](const json& v) { return actionText("setLevel", { { "channel", ch }, { "value", v } }); }, { 13, 87, percent(at(s.at("mix"), ch), 100) } },
        { [layer](const json& v) { return actionText("setPan", { { "layer", layer }, { "value", v } }); }, { -40, 60, percent(at(s.at("pan"), layer), 0) } },
        { [](const json& v) { return actionText("setTempo", { { "bpm", v }, { "from", "play" } }); }, { 77, 143, t.at("bpm") } },
        { [](const json& v) { return actionText("setTempo", { { "bpm", v }, { "from", "start" } }); }, { 77, 143, t.at("bpm") } },
        timbreAt(k), timbreAt(k + 11),
        { [knob](const json& v) { return actionText("setRhythmKnob", { { "knob", knob }, { "value", v } }); }, { 13, 87, percent(at(t, knob), 50) } },
        { [feel](const json& v) { return actionText("setFormFeel", { { "knob", feel }, { "value", v } }); }, { 13, 87, percent(at(s.at("formFeel"), feel), 50) } },
        { [](const json& v) { return actionText("setOrganDrive", { { "value", v } }); }, { 13, 87, at(s.at("organ"), "drive").is_number() ? percent(s.at("organ").at("drive"), 0) : json() } },
        { [](const json& v) { return actionText("setLeslie", { { "mode", v } }); }, { "off", "fast", at(s.at("organ"), "leslie") } },
        { edit("level"), { -3, -18, at(part, "level").is_number() ? at(part, "level") : json(-6) } },
        { edit("density"), { -40, 60, at(part, "density").is_number() ? percent(part.at("density"), 0) : json(0) } },
        { edit("transition"), { "fill", "stop", at(part, "transition").is_string() ? at(part, "transition") : json("none") } },
        { edit("type"), { "chorus", "bridge", at(part, "type") } },
        { edit("bars"), { 4, 12, at(part, "bars") } },
        { edit("crash"), { true, false, at(part, "crash").is_boolean() ? at(part, "crash") : json(false) } },
        { edit("level"), { json(), -9, json() } },
        { [](const json& v) { return actionText("setGroove", { { "groove", v } }); }, { "straight", "latin", at(t, "groove") } },
        { [](const json& v) { return actionText("setJob", { { "layer", "lead" }, { "job", v } }); }, { "melody", "riff", at(at(t, "jobs"), "lead") } },
        { [](const json& v) { return actionText("selectPart", { { "index", v } }); }, { 0, 1, s.at("selectedPart") } },
        { [](const json& v) { return actionText("setMeter", { { "meter", v } }); }, { "3/4", "6/8", meterKey } },
        { [](const json& v) { return actionText("newVariant", { { "variant", v } }); }, { 11, 22, t.at("seed") } },
        { [](const json& v) { return actionText("enterVariant", { { "variant", v } }); }, { 11, 22, t.at("seed") } },
        { [](const json& v) { return actionText("setChordColor", { { "color", v } }); }, { "sevenths", "power", s.at("chordColor") } },
        { [layer](const json&) { return actionText("toggleMute", { { "layer", layer } }); }, { 0, 0, 0 } },
        { [](const json&) { return actionText("toggleLock", json::object()); }, { 0, 0, 0 } },
        { [](const json&) { return actionText("rerollForm", json::object()); }, { 0, 0, 0 } },
        { [](const json&) { return actionText("addPart", json::object()); }, { 0, 0, 0 } },
        { [](const json&) { return actionText("toggleAllVoices", json::object()); }, { 0, 0, 0 } },
        { [chord = t.at("bars").at(0).at("chord")](const json&) { return actionText("addChord", { { "root", chord.at("root") }, { "quality", chord.at("quality") } }); }, { 0, 0, 0 } },
        // Task 35a-1: a fine value of the audition (held beside the state: no value of the state shows it; 4 is the table's)
        { [](const json& v) { return actionText("setTunable", { { "key", "bass/sample/finger" }, { "name", "level" }, { "value", v } }); }, { 2.5, 7, 4 } },
    };
}
// `one` and `other`, each played on its own copy of `at` (with a copy of its stored texts): the same state, track, sound, tuning, profile view, flags
// of their last action and stored texts?
bool sameWays(const btg::Session& at, const SequenceStorage& stored, const std::vector<std::string>& one, const std::vector<std::string>& other) {
    SequenceStorage a = stored, b = stored;
    for (SequenceStorage* x : { &a, &b }) { x->failWrites.clear(); x->failReads.clear(); x->failName.clear(); }
    btg::Session first(at, a), second(at, b);
    btg::Session::Change ca, cb;
    for (const std::string& text : one) ca = first.apply(text);
    for (const std::string& text : other) cb = second.apply(text);
    return first.state() == second.state() && first.track() == second.track() && first.sound() == second.sound() && first.tuning() == second.tuning()
        && first.profiles() == second.profiles() && changeOf(ca) == changeOf(cb) && a.files == b.files;
}
void checkReplace(const btg::Session& session, const SequenceStorage& storage, size_t k) {
    const json s = json::parse(session.state());
    // which two of the three values this state pairs, in turn from state to state: another and another, another and the one shown, the one shown and
    // another, the same twice, another and the one shown
    static const std::pair<size_t, size_t> PAIRS[] = { { 0, 1 }, { 0, 2 }, { 2, 0 }, { 0, 0 }, { 1, 2 } };
    const auto [i, j] = PAIRS[(k / REPLACE_EVERY) % 5];
    for (const Candidate& c : replaceCandidates(s, k)) {
        const std::string older = c.make(c.values[i]), newer = c.make(c.values[j]);
        const std::string key = btg::Session::replaceKey(older);
        if (key.empty() || key != btg::Session::replaceKey(newer)) continue;
        replaceMet.insert(key);
        ++replaceChecks;
        if (!sameWays(session, storage, { older, newer }, { newer }) && ++replaceWrong <= 12)
            std::printf("FAIL: replaceKey %s: %s then %s does not give what %s alone gives (step %zu)\n", key.c_str(), older.c_str(), newer.c_str(), newer.c_str(), k);
    }
}

// Task 32a, fix round 1: the members of the text of a JSON object, in the text's order, each its key and the text of its value as it stands there (not read and written
// again: so the comparison sees how numbers are written and the order of keys). For the session's texts: no white space between tokens, keys without escapes.
std::vector<std::pair<std::string, std::string>> membersOf(const std::string& text) {
    std::vector<std::pair<std::string, std::string>> out;
    size_t i = 1; // after '{'
    while (i < text.size() && text[i] == '"') {
        const size_t keyEnd = text.find('"', i + 1);
        std::string key = text.substr(i + 1, keyEnd - i - 1);
        const size_t start = keyEnd + 2; // after ':'
        size_t j = start;
        int depth = 0;
        bool inString = false;
        for (; j < text.size(); ++j) {
            const char c = text[j];
            if (inString) { if (c == '\\') ++j; else if (c == '"') inString = false; continue; }
            if (c == '"') inString = true;
            else if (c == '{' || c == '[') ++depth;
            else if ((c == '}' || c == ']') && depth-- == 0) break;
            else if (c == ',' && depth == 0) break;
        }
        out.emplace_back(std::move(key), text.substr(start, j - start));
        i = j + 1;
    }
    return out;
}

// Task 32a: the stored texts of the sequences' new sessions (`stored` of a restart step, by name), for the check of importLegacy; and the state whose derived() is the
// longest text, kept (with a storage of its own) to time derived() on it
std::vector<std::map<std::string, std::string>> storedGroups;
SequenceStorage largestStorage;
std::unique_ptr<btg::Session> largest;
size_t largestBytes = 0;

// A case is { steps, at } (written by export-logic.mjs at the tag web-final, Task 29 and 30b, the fix wave of Phase 6; a plain list is the steps without places): a step is an action text; { action, fail?,
// failReads? }, the action with writes that fail or reads that throw; { restart, stored?, failReads? }, a new session on the same storage after `stored` replaced texts (null
// removes one); { probe: [key, name] }, exportFile only. `at` per step the places of the playback to ask position for. `out` per step { change, state, track, sound, tuning,
// keys, position }: `keys` the order of the keys of track() and state().track (read in the order of their texts), `position` per place the fnv of position's text;
// `profiles` when its text differs from the step before, `writes` if the step wrote, `derived` the fields of derived() whose text differs from the step before (Task 32a:
// a list of [field, text] in the text's order, each text as derived() wrote it), and the export of the selected row with the name "Export" when it differs from the step
// before: `export`, for the session `exportHash`.
json playSession(const json& in) {
    const json& steps = in.is_array() ? in : in.at("steps");
    SequenceStorage storage;
    auto session = std::make_unique<btg::Session>(storage);
    json out = json::array();
    std::optional<std::string> shown;
    std::string viewText; // profiles() as text: recorded when it is another than the step before had (a tree of 1,000 nodes is 170 KB)
    json view;
    std::map<std::string, std::string> shownDerived; // per field of derived() its text at the step before
    for (size_t k = 0; k < steps.size(); ++k) {
        const json& step = steps[k];
        storage.log = json::array();
        btg::Session::Change c;
        if (step.is_string()) c = session->apply(step.get<std::string>());
        else if (step.contains("probe")) { out.push_back({ { "probe", session->exportFile(step.at("probe").at(0).get<std::string>(), step.at("probe").at(1).get<std::string>()) } }); continue; }
        else if (step.contains("restart")) {
            if (step.contains("stored")) {
                std::map<std::string, std::string> group;
                for (const auto& [name, text] : step.at("stored").items()) {
                    if (text.is_null()) storage.files.erase(name); else storage.files[name] = group[name] = text.get<std::string>();
                }
                if (!group.empty()) storedGroups.push_back(std::move(group));
            }
            storage.failReads = step.contains("failReads") ? step.at("failReads").get<std::string>() : "";
            session = std::make_unique<btg::Session>(storage);
            storage.failReads.clear();
        } else {
            storage.failWrites = step.value("fail", std::string());
            storage.failReads = step.value("failReads", std::string());
            c = session->apply(step.at("action").get<std::string>());
            storage.failWrites.clear();
            storage.failReads.clear();
        }
        const std::string stateText = session->state(), trackText = session->track();
        json record = { { "change", changeOf(c) }, { "state", json::parse(stateText) }, { "track", json::parse(trackText) },
                        { "sound", json::parse(session->sound()) }, { "tuning", json::parse(session->tuning()) },
                        { "keys", { { "track", keyOrder(Json::parse(trackText)) }, { "state", keyOrder(Json::parse(stateText).at("track")) } } } };
        if (std::string now = session->profiles(); now != viewText || view.is_null()) {
            view = json::parse(now);
            viewText = std::move(now);
            record["profiles"] = view;
        }
        json places = json::array();
        if (!in.is_array()) for (const json& beats : in.at("at").at(k)) places.push_back(fnv(session->position(beats.get<double>())));
        record["position"] = places;
        if (!storage.log.empty()) record["writes"] = storage.log;
        const std::string derivedText = session->derived();
        json changed = json::array();
        for (auto& [field, text] : membersOf(derivedText)) {
            if (shownDerived[field] == text) continue;
            shownDerived[field] = text;
            changed.push_back(json::array({ field, std::move(text) }));
        }
        if (!changed.empty()) record["derived"] = changed;
        if (derivedText.size() > largestBytes) {
            largestBytes = derivedText.size();
            largestStorage = storage;
            largest = std::make_unique<btg::Session>(*session, largestStorage);
        }
        const std::string selection = view.value("selection", std::string("session"));
        const std::string file = session->exportFile(selection, "Export");
        if (!shown || *shown != file) {
            shown = file;
            if (selection == "session") record["exportHash"] = fnv(file); else record["export"] = file;
        }
        out.push_back(std::move(record));
        if (k % REPLACE_EVERY == 0) checkReplace(*session, storage, k);
    }
    return out;
}
// Task 32a: derived() after each step of a sequence, compared by its checksum (a summary line of its own)
long long derivedChecks = 0, derivedWrong = 0;
double displaysMs = 0, displaysLongest = 0; // Task 32c: the time chordDisplays took over the cases, and its longest call
double songsMs = 0, songsLongest = 0;       // Task 32f: the same for trackView, and the size of the request of its longest call
size_t songsLongestBytes = 0;

// Task 30a: the profiles (profiles.h). A case carries the stored texts (name -> text) and whether a write fails; the output holds the texts afterwards. A text that
// the function writes must be byte for byte the web's JSON.stringify, so the arguments of such a function come as a text (`args`): a json value here has sorted keys.
struct MapStorage : btg::Storage {
    std::map<std::string, std::string> files;
    bool failWrites = false;
    std::optional<std::string> read(const std::string& name) override { const auto it = files.find(name); return it == files.end() ? std::nullopt : std::optional<std::string>(it->second); }
    bool write(const std::string& name, const std::string& text) override { if (failWrites) return false; files[name] = text; return true; }
};
MapStorage storageOf(const json& in) {
    MapStorage storage;
    if (in.contains("stored")) for (const auto& [name, text] : in.at("stored").items()) storage.files[name] = text.get<std::string>();
    storage.failWrites = in.contains("fail") && in.at("fail").get<bool>();
    return storage;
}
json storedOf(const MapStorage& storage) {
    json out = json::object();
    for (const auto& [name, text] : storage.files) out[name] = text;
    return out;
}
// the ids a case gives, in order (the web's makeId; for loadTree the cases stub crypto.randomUUID with the same list)
btg::detail::MakeId idsOf(const Json& in) {
    const auto list = std::make_shared<std::vector<std::string>>();
    const auto found = in.find("ids");
    if (found != in.end()) for (const Json& id : *found) list->push_back(id.get<std::string>());
    const auto next = std::make_shared<size_t>(0);
    return [list, next]() -> std::string {
        if (*next >= list->size()) throw std::invalid_argument("the case gives no more ids");
        return (*list)[(*next)++];
    };
}
// a lone surrogate (which a cut of a name inside an astral character leaves, kept as WTF-8) cannot be in the reference's JSON: both sides write it as the text \udXXX
Json wtfSafe(Json v) {
    if (v.is_string()) {
        const std::string& text = v.get_ref<const std::string&>();
        if (text.find('\xED') == std::string::npos) return v;
        std::string out;
        for (const char32_t cp : btg::detail::codePoints(text)) {
            if (cp < 0xD800 || cp >= 0xE000) { btg::detail::appendCodePoint(out, cp); continue; }
            static const char* HEX = "0123456789abcdef";
            out += "\\u";
            for (int shift = 12; shift >= 0; shift -= 4) out += HEX[(cp >> shift) & 0xF];
        }
        return out;
    }
    if (v.is_array() || v.is_object()) for (auto it = v.begin(); it != v.end(); ++it) it.value() = wtfSafe(it.value());
    return v;
}
json profileOut(const Json& v) { return plain(wtfSafe(v)); }
json storedAnd(const char* name, const Json& value, const MapStorage& storage) { return json { { name, profileOut(value) }, { "stored", storedOf(storage) } }; }

const std::map<std::string, std::function<json(const json&)>> FUNCTIONS {
    { "completeTimbre", [](const json& in) { return toJson(completeTimbre(in.dump())); } },
    { "masterParams", [](const json& in) { return toJson(masterParams(group("master", in).master)); } },
    { "drumParams", [](const json& in) { return toJson(drumParams(group("drums", in).drums)); } },
    { "bassParams", [](const json& in) { return toJson(bassParams(group("bass", in).bass)); } },
    { "chordParams", [](const json& in) { return toJson(chordParams(group("chords", in).chords)); } },
    { "padParams", [](const json& in) { return toJson(padParams(group("pad", in).pad)); } },
    { "fxChainParams", [](const json& in) { const json& t = in.at("timbre");
        return toJson(fxChainParams(number(t, "fuzz"), number(t, "overdrive"), number(t, "distortion"), layerOf(in.at("layer").get<std::string>()))); } },
    { "modParams", [](const json& in) { const json& t = in.at("timbre"); return toJson(modParams(number(t, "vibrato"), number(t, "chorus"), number(in, "bpm"))); } },
    { "MOD", [](const json&) { return json { { "vibCents", MOD.vibCents }, { "vibBase", MOD.vibBase }, { "chorusBase", MOD.chorusBase },
        { "chorusDepth", MOD.chorusDepth }, { "chorusHz", json::array({ MOD.chorusHz[0], MOD.chorusHz[1] }) }, { "chorusPan", MOD.chorusPan }, { "chorusLevel", MOD.chorusLevel } }; } },
    { "brightnessHz", [](const json& in) { return json(brightnessHz(in.is_number() ? in.get<double>() : NAN)); } },
    { "LAYER_FX", [](const json& in) { return toJson(layerFx(layerOf(in.get<std::string>()))); } },
    // an error is an output like any other: { "threw": true } when fxChainParams throws std::invalid_argument (the web: a TypeError)
    { "fxChainThrows", [](const json& in) {
        try { fxChainParams(0.5, 0, 0, layerOf(in.get<std::string>())); return json { { "threw", false } }; }
        catch (const std::invalid_argument&) { return json { { "threw", true } }; } } },
    // the 57 fields in the order and with the defaults of DEFAULT_TIMBRE
    { "timbreFields", [](const json&) {
        Timbre t;
        json names = json::array(), defaults = json::array();
        forEachField(t, [&](const char* group, const char* field, double& value) { names.push_back(std::string(group) + "." + field); defaults.push_back(value); });
        return json { { "names", names }, { "defaults", defaults } }; } },
    { "noiseBuffer", [](const json& in) {
        const auto buffer = noiseBuffer(Rng(1).fork(in.at("label").get<std::string>()), in.at("seconds").get<double>(), in.at("channels").get<int>(),
                                        in.at("decay").get<double>(), in.at("sampleRate").get<double>());
        json sums = json::array(), at = json::object();
        for (const auto& c : buffer) { double s = 0; for (const float x : c) s += static_cast<double>(x) * x; sums.push_back(s); }
        const size_t length = buffer[0].size();
        for (const size_t i : { size_t { 0 }, size_t { 1 }, size_t { 2 }, size_t { 1000 }, length - 1 }) {
            json v = json::array();
            for (const auto& c : buffer) v.push_back(c[i]);
            at[std::to_string(i)] = v;
        }
        return json { { "length", length }, { "sumSquares", sums }, { "at", at } };
    } },
    { "ownsChorus", [](const json& in) {
        const std::string layer = in.at("layer").get<std::string>();
        return json(ownsChorus(layer, layer + "/" + in.at("id").get<std::string>() + "/" + in.at("variant").get<std::string>())); } },
    // the summary export-logic.mjs wrote (at the tag web-final): length, the sum of squares (in double, as the web sums the float32 samples), the samples at `at`
    { "renderString", [](const json& in) {
        const json& p = in.at("params");
        const StringParams params { number(p, "pluckPos"), number(p, "brightness"), number(p, "decay"), number(p, "excite"), number(p, "stiffness"),
                                    number(p, "pickupPos"), number(p, "pickupLp"), number(p, "body") };
        const std::vector<float> out = renderString(number(in, "midi"), number(in, "seconds"), number(in, "dur"), number(in, "vel"), number(in, "sampleRate"),
                                                    in.at("seed").get<uint32_t>(), params);
        double sumSquares = 0;
        for (const float x : out) sumSquares += static_cast<double>(x) * x;
        json at = json::object();
        for (const json& i : in.at("at")) at[std::to_string(i.get<size_t>())] = out[i.get<size_t>()];
        return json { { "length", out.size() }, { "sumSquares", sumSquares }, { "at", at } };
    } },
    { "normalizeTrack", [](const json& in) { return parsed(btg::normalizeTrack(in.get<std::string>())); } },
    { "validateTrack", [](const json& in) { return parsed(btg::validateTrack(in.get<std::string>())); } },
    { "completeVoices", [](const json& in) { return plain(completeVoices(ordered(in))); } },
    { "completeJobs", [](const json& in) { return plain(completeJobs(ordered(in))); } },
    { "checkForm", [](const json& in) {
        json found = json::array();
        checkForm(ordered(in), [&](const char* code, Json params) { found.push_back(json { { "code", code }, { "params", plain(params) } }); });
        return found; } },
    { "normalizeForm", [](const json& in) {
        const Json form = normalizeForm(ordered(in));
        return form.is_discarded() ? json { { "undefined", true } } : json { { "value", plain(form) } }; } },
    { "allowedChords", [](const json& in) { return thrown([&] { return allowedChords(ordered(in)); }); } },
    { "chordOptions", [](const json& in) { return thrown([&] { return chordOptions(ordered(in)); }); } },
    { "chordName", [](const json& in) { return thrown([&] { return chordName(ordered(in)); }); } },
    // Task 26: harmony. An argument the case leaves out is null; where the web throws the output is { threw: true }.
    { "progressionFor", [](const json& in) { const Json o = ordered(in); return thrown([&] { return progressionFor(argument(o, "key"), argument(o, "seed")); }); } },
    { "colorChord", [](const json& in) { const Json o = ordered(in); return thrown([&] { return colorChord(argument(o, "chord"), argument(o, "color"), argument(o, "key")); }); } },
    { "colorProgression", [](const json& in) { const Json o = ordered(in); return thrown([&] { return colorProgression(argument(o, "bars"), argument(o, "color"), argument(o, "key")); }); } },
    { "styleChordColor", [](const json& in) { const Json o = ordered(in); return thrown([&] { return Json(styleChordColor(argument(o, "style"), argument(o, "seed"), argument(o, "variety") == true)); }); } },
    { "chordTimeline", [](const json& in) { return thrown([&] { return chordTimeline(ordered(in)); }); } },
    { "fretboardNotes", [](const json& in) { return thrown([&] { return fretboardNotes(ordered(in)); }); } },
    { "progressionRoles", [](const json& in) { const Json o = ordered(in); return thrown([&] { return progressionRoles(argument(o, "track"), argument(o, "bar")); }); } },
    { "romanDegree", [](const json& in) { const Json o = ordered(in); return thrown([&] { return Json(romanDegree(argument(o, "key"), argument(o, "chord"))); }); } },
    { "degreeLabel", [](const json& in) { const Json o = ordered(in); return thrown([&] { return Json(degreeLabel(argument(o, "key"), o.at("pc").get<double>())); }); } },
    // Task 27: rolling and editing a song form. A field a case leaves out is null; where the web throws the output is { threw: true }.
    { "resolveTemplate", [](const json& in) { const Json o = ordered(in); return thrown([&] { return resolveTemplate(argument(o, "template"), argument(o, "style"), argument(o, "tags")); }); } },
    { "rollForm", [](const json& in) { const Json o = ordered(in); return thrown([&] { return rollForm(o); }); } },
    { "limits", [](const json& in) { const Json o = ordered(in); return thrown([&] { return limits(argument(o, "form"), argument(o, "index")); }); } },
    { "editPart", [](const json& in) { const Json o = ordered(in); return thrown([&] { return editPart(argument(o, "form"), argument(o, "index"), patchOf(argument(o, "patch"))); }); } },
    { "setLocked", [](const json& in) { const Json o = ordered(in); return thrown([&] { return setLocked(argument(o, "form"), argument(o, "index"), undefinedOf(o.at("locked"))); }); } },
    { "addPart", [](const json& in) { const Json o = ordered(in); return thrown([&] { return addPart(argument(o, "form")); }); } },
    { "copyPart", [](const json& in) { const Json o = ordered(in); return thrown([&] { return copyPart(argument(o, "form"), argument(o, "index")); }); } },
    { "deletePart", [](const json& in) { const Json o = ordered(in); return thrown([&] { return deletePart(argument(o, "form"), argument(o, "index")); }); } },
    { "movePart", [](const json& in) { const Json o = ordered(in); return thrown([&] { return movePart(argument(o, "form"), argument(o, "index"), argument(o, "dir")); }); } },
    // Task 28: the sound model's logic. resolveTimbre and resolveTrackTimbre sum in the order the tags are named, so their `in` is the TEXT of the tags or of the track (a json
    // value here is sorted by key); where the web throws (an unknown tag) the output is { threw: true }. The other functions take an object { field: value }, a field left out is null.
    { "resolveTimbre", [](const json& in) { return thrown([&] { return resolveTimbre(Json::parse(in.get<std::string>())); }); } },
    { "resolveTrackTimbre", [](const json& in) { return thrown([&] { return resolveTrackTimbre(Json::parse(in.get<std::string>())); }); } },
    { "usesTimbreField", [](const json& in) { const Json o = ordered(in); return json(usesTimbreField(argument(o, "voices"), argument(o, "path"))); } },
    { "isSoundOnlyChange", [](const json& in) { const Json o = ordered(in); return json(isSoundOnlyChange(argument(o, "prev"), argument(o, "next"))); } },
    { "tagEffect", [](const json& in) { const Json o = ordered(in); return plain(tagEffect(argument(o, "tag"), argument(o, "track"))); } },
    { "organTuning", [](const json& in) { return plain(organTuning(ordered(in))); } },
    { "presetDrive", [](const json& in) { return json(presetDrive(ordered(in))); } },
    // Task 29: the session, one case per sequence of actions (playSession above)
    { "session", playSession },
    // Task 30a: the profiles. An argument a case leaves out is null; the ids a tree function asks for are `ids`; a function that writes is given its arguments as the text `args`.
    { "PART_IDS", [](const json&) { return profileOut(PART_IDS()); } },
    { "PART_PRESETS", [](const json&) { return profileOut(PART_PRESETS()); } },
    { "LIMITS", [](const json&) { return profileOut(LIMITS()); } },
    { "FORMATS", [](const json&) { return profileOut(FORMATS()); } },
    { "captureParts", [](const json& in) { const Json o = ordered(in); return profileOut(captureParts(o.at("session"), argument(o, "ids"))); } },
    { "sanitizeParts", [](const json& in) { return profileOut(sanitizeParts(ordered(in))); } },
    { "applyParts", [](const json& in) { const Json o = ordered(in); return profileOut(applyParts(o.at("session"), argument(o, "parts"))); } },
    { "partIdsOf", [](const json& in) { return profileOut(partIdsOf(ordered(in))); } },
    { "mergeParts", [](const json& in) { const Json o = ordered(in); return profileOut(mergeParts(argument(o, "base"), argument(o, "over"))); } },
    { "makeProfileFile", [](const json& in) { return profileOut(makeProfileFile(ordered(in))); } },
    { "makeFolderFile", [](const json& in) { return profileOut(makeFolderFile(ordered(in))); } },
    { "parseFile", [](const json& in) { return profileOut(parseFile(ordered(in))); } },
    { "factoryProfiles", [](const json&) { return profileOut(factoryProfiles()); } },
    { "factoryParts", [](const json& in) { return thrown([&] { return factoryParts(in.get<std::string>()); }); } },
    { "readSession", [](const json& in) { return profileOut(readSession(ordered(in))); } },
    { "writeSession", [](const json& in) { Json a = Json::parse(in.at("args").get<std::string>()); Json state = a.at("state"); writeSession(state, a.at("session")); return profileOut(state); } },
    { "saveLast", [](const json& in) { MapStorage s = storageOf(in); const Json a = Json::parse(in.at("args").get<std::string>());
        const Json entry = saveLast(s, a.at("session"), a.at("bar"), a.at("at")); return storedAnd("entry", entry, s); } },
    { "loadLast", [](const json& in) { MapStorage s = storageOf(in); const Json entry = loadLast(s); return storedAnd("entry", entry, s); } },
    { "compareNames", [](const json& in) { return json(compareNames(in.at("a").get<std::string>(), in.at("b").get<std::string>())); } },
    { "lowerCase", [](const json& in) { return json(lowerCase(in.get<std::string>())); } },
    { "newTree", [](const json&) { return profileOut(newTree()); } },
    { "sortItems", [](const json& in) { return profileOut(sortItems(ordered(in))); } },
    { "find", [](const json& in) { const Json o = ordered(in); return profileOut(find(o.at("tree"), argument(o, "id"))); } },
    { "pathNames", [](const json& in) { const Json o = ordered(in); return profileOut(pathNames(o.at("tree"), argument(o, "id"))); } },
    { "countProfiles", [](const json& in) { return json(countProfiles(ordered(in))); } },
    { "countNodes", [](const json& in) { return json(countNodes(ordered(in))); } },
    { "listFolders", [](const json& in) { return profileOut(listFolders(ordered(in))); } },
    { "validName", [](const json& in) { const Json o = ordered(in); return profileOut(validName(o.at("tree"), argument(o, "parentId"), argument(o, "name"), argument(o, "exceptId"))); } },
    { "freeName", [](const json& in) { return json(freeName(in.at("names").get<std::vector<std::string>>(), in.at("name").get<std::string>())); } },
    { "addFolder", [](const json& in) { const Json o = ordered(in); return profileOut(addFolder(o.at("tree"), argument(o, "parentId"), argument(o, "name"), idsOf(o))); } },
    { "addProfile", [](const json& in) { const Json o = ordered(in); return profileOut(addProfile(o.at("tree"), argument(o, "parentId"), argument(o, "name"), argument(o, "parts"), idsOf(o))); } },
    { "renameNode", [](const json& in) { const Json o = ordered(in); return profileOut(renameNode(o.at("tree"), argument(o, "id"), argument(o, "name"))); } },
    { "removeNode", [](const json& in) { const Json o = ordered(in); return profileOut(removeNode(o.at("tree"), argument(o, "id"))); } },
    { "overwriteParts", [](const json& in) { const Json o = ordered(in); return profileOut(overwriteParts(o.at("tree"), argument(o, "id"), argument(o, "parts"))); } },
    { "canMove", [](const json& in) { const Json o = ordered(in); return json(canMove(o.at("tree"), argument(o, "id"), argument(o, "targetId"))); } },
    { "moveTargets", [](const json& in) { const Json o = ordered(in); return profileOut(moveTargets(o.at("tree"), argument(o, "id"))); } },
    { "moveNode", [](const json& in) { const Json o = ordered(in); return profileOut(moveNode(o.at("tree"), argument(o, "id"), argument(o, "targetId"))); } },
    { "importNode", [](const json& in) { const Json o = ordered(in); return profileOut(importNode(o.at("tree"), argument(o, "parentId"), argument(o, "node"), idsOf(o))); } },
    { "isReservedId", [](const json& in) { return json(isReservedId(in.get<std::string>())); } },
    { "loadTree", [](const json& in) { MapStorage s = storageOf(in); const Json tree = loadTree(s, idsOf(ordered(in))); return storedAnd("tree", tree, s); } },
    { "saveTree", [](const json& in) { MapStorage s = storageOf(in); const bool saved = saveTree(s, Json::parse(in.at("args").get<std::string>()).at("tree")); return json { { "saved", saved }, { "stored", storedOf(s) } }; } },
    // Task 31: what the shell sends the page for its lanes (generator.h). `in` is the track's text; laneKey byte for byte, the events as values.
    { "laneKey", [](const json& in) { return json(btg::laneKey(in.get<std::string>())); } },
    { "eventsJson", [](const json& in) { return parsed(btg::eventsJson(btg::buildEvents(in.get<std::string>()))); } },
    // fix round 1: the beat at which a bar begins; a bar outside the loop throws std::invalid_argument, the web's RangeError: { threw: true }
    { "barStart", [](const json& in) {
        try { return json(btg::barStart(in.at("text").get<std::string>(), in.at("bar").get<int>())); }
        catch (const std::invalid_argument&) { return json { { "threw", true } }; } } },
    // Task 32a: the constants the page lists and labels, against the JavaScript's; fix round 1: the text, byte for byte (the order of keys, how numbers are written)
    { "tables", [](const json&) { return json(btg::Session::tables()); } },
    // Task 32c: what the displays of the own songs' page show, the text byte for byte; `in` is the request's text. Each call is timed (the summary line `displays`)
    { "chordDisplays", [](const json& in) {
        const auto begin = std::chrono::steady_clock::now();
        std::string text = btg::chordDisplays(in.get<std::string>());
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        displaysMs += ms;
        displaysLongest = std::max(displaysLongest, ms);
        return json(std::move(text)); } },
    // Task 32f: what the own songs' page shows of a song's analysis and the corrections, the text byte for byte; `in` is the request's text. Each call is timed (the summary
    // line `songs`)
    { "trackView", [](const json& in) {
        const std::string request = in.get<std::string>();
        const auto begin = std::chrono::steady_clock::now();
        std::string text = btg::trackView(request);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        songsMs += ms;
        if (ms > songsLongest) { songsLongest = ms; songsLongestBytes = request.size(); }
        return json(std::move(text)); } },
    // Task TC-1: the corrections of the own songs' page (PROTOKOLL.md section 4d), one case per sequence: a step is an action's text, or { load: { name, seconds, analysis } };
    // per step { changed, view } of an action and { view } of a load, the view's text byte for byte (the summary line `corrections`)
    { "corrections", [](const json& in) {
        SequenceStorage storage;
        btg::Corrections corrections(storage);
        json out = json::array();
        for (const json& step : in) {
            json record = json::object();
            if (step.is_string()) record["changed"] = corrections.apply(step.get<std::string>());
            else corrections.load(step.at("load").at("name").get<std::string>(), step.at("load").at("seconds").get<double>(), step.at("load").at("analysis").get<std::string>());
            record["view"] = corrections.view();
            out.push_back(std::move(record));
        }
        return out; } },
};

// The frozen references. The checksum of a value is taken over a byte form that tells apart everything the comparison above tells apart: a number by its
// IEEE-754 bits (-0 as 0, see fnv.h; an integer and the same value as a double do not differ), a string with its length, a boolean, null, an array in order, an
// object's members with their names (in nlohmann's order, the keys sorted).
void hashJson(btg::test::Fnv& f, const json& v) {
    if (v.is_null()) f.byte('n');
    else if (v.is_boolean()) f.byte(v.get<bool>() ? 't' : 'f');
    else if (v.is_number()) { f.byte('d'); f.f64(v.get<double>()); }
    else if (v.is_string()) { f.byte('s'); f.str(v.get_ref<const std::string&>()); }
    else if (v.is_array()) { f.byte('a'); f.u64(v.size()); for (const json& e : v) hashJson(f, e); }
    else if (v.is_object()) { f.byte('o'); f.u64(v.size()); for (auto it = v.begin(); it != v.end(); ++it) { f.str(it.key()); hashJson(f, it.value()); } }
    else throw std::runtime_error("a value that has no checksum");
}
std::string sumOf(const json& v) {
    btg::test::Fnv f;
    hashJson(f, v);
    return f.hex();
}
// per step of a session's record the checksum of its `derived` list (empty for a probe, which has none), and the lists taken out of the record
std::vector<std::string> derivedSums(json& record) {
    std::vector<std::string> sums;
    for (json& step : record) {
        if (step.contains("probe")) { sums.emplace_back(); continue; }
        sums.push_back(sumOf(step.value("derived", json::array())));
        step.erase("derived");
    }
    return sums;
}

// A case of a frozen file: the input's JSON text, and the checksum of the result (`sum`, with `derived` for a session) or, for a function that keeps the value, `out`.
struct Entry {
    std::string in, sum, out;
    std::vector<std::string> derived;
};
// What a frozen file holds: how many cases the run against the web had when it was frozen, the step, the kept cases.
struct Frozen {
    size_t of = 0, every = 1;
    std::vector<Entry> entries;
};
bool keepsValue(const std::string& fn) { return fn == "renderString"; } // the ruled close case: a checksum cannot say "close"
// The file of a function is <function>.json; where two functions differ only in case (limits, LIMITS) and the file system does not tell them apart, the one with capitals
// gets a "_" in front.
std::string fileNameOf(const std::string& fn) {
    const auto lower = [](std::string s) { for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
    for (const auto& entry : FUNCTIONS)
        if (entry.first != fn && lower(entry.first) == lower(fn) && fn != lower(fn)) return "_" + fn + ".json";
    return fn + ".json";
}
std::string quoted(const std::string& text) { return json(text).dump(); }
// the text of a frozen file, one case per line
std::string fileText(const std::string& fn, const Frozen& f) {
    std::string out = "{\"fn\":" + quoted(fn) + ",\"of\":" + std::to_string(f.of) + ",\"every\":" + std::to_string(f.every) + ",\"cases\":[\n";
    for (size_t n = 0; n < f.entries.size(); ++n) {
        const Entry& e = f.entries[n];
        out += "{\"in\":" + e.in;
        if (keepsValue(fn)) out += ",\"out\":" + e.out;
        else {
            out += ",\"sum\":\"" + e.sum + "\"";
            if (fn == "session") {
                out += ",\"derived\":[";
                for (size_t k = 0; k < e.derived.size(); ++k) out += (k ? "," : "") + quoted(e.derived[k]);
                out += "]";
            }
        }
        out += n + 1 < f.entries.size() ? "},\n" : "}\n";
    }
    return out + "]}\n";
}
bool writeText(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
    out.close();
    return static_cast<bool>(out);
}

} // namespace

// shortcut: GCC's time grows faster than the length of a function, optimising this one took it 48 minutes on GitHub; split the file if it gets slow again
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O0")))
#endif
int main(int argc, char** argv) {
    const char* const usage = "usage: btg_logic_tests <folder> [--accept | --show <function> <place>]\n";
    bool accept = false;
    const char* showFn = nullptr;
    const char* showPlace = nullptr;
    if (argc < 2) { std::printf("%s", usage); return 2; }
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--accept" && !showFn) accept = true;
        else if (std::string(argv[i]) == "--show" && !accept && !showFn && i + 3 == argc) { showFn = argv[i + 1]; showPlace = argv[i + 2]; i += 2; }
        else { std::printf("%s", usage); return 2; }
    }
    if (!std::filesystem::is_directory(argv[1])) { std::printf("%s is no folder\n%s", argv[1], usage); return 2; }
    std::map<std::string, std::string> fileOwner; // the file names of the frozen set, and the function each holds
    for (const auto& entry : FUNCTIONS) fileOwner[fileNameOf(entry.first)] = entry.first;
    if (showFn) { // the input of one frozen case and what the core gives for it now; nothing is judged or written
        const auto fn = FUNCTIONS.find(showFn);
        if (fn == FUNCTIONS.end()) { std::printf("%s is no function of the table\n", showFn); return 2; }
        std::ifstream in(std::filesystem::path(argv[1]) / fileNameOf(fn->first), std::ios::binary);
        const json file = json::parse(in, nullptr, false);
        const std::string place = showPlace;
        const bool digits = !place.empty() && place.size() < 10 && std::all_of(place.begin(), place.end(), [](unsigned char c) { return std::isdigit(c); });
        if (!file.is_object() || !file.contains("cases") || !file.at("cases").is_array() || !digits || std::stoul(place) >= file.at("cases").size()) {
            std::printf("%s holds no case %s of %s\n", argv[1], showPlace, showFn);
            return 2;
        }
        const json& frozen = file.at("cases")[std::stoul(place)];
        std::printf("in: %s\n", frozen.at("in").dump().c_str());
        try { std::printf("result: %s\n", fn->second(frozen.at("in")).dump(1, ' ', false, json::error_handler_t::replace).c_str()); } // the core's result, indented: two outputs compare line by line
        catch (const std::exception& error) { std::printf("result: threw: %s\n", error.what()); }
        return 0;
    }
    std::map<std::string, Frozen> collected; // --accept: the cases as the core gives them now
    std::map<std::string, std::vector<std::string>> acceptedAt; // --accept: the places of the cases that changed, per function
    std::map<std::string, std::string> acceptedFile;          // --accept: the folder's file of each function
    int structural = 0;                                       // a frozen file or case that is not what it must be
    long long identical = 0, close = 0, different = 0, closeString = 0, displaysChecks = 0, displaysWrong = 0, songsChecks = 0, songsWrong = 0, correctionsChecks = 0, correctionsWrong = 0;
    std::map<std::string, int> seen; // cases per function in the file
    size_t read = 0;                 // cases read so far: the number of the next case
    // one case of a frozen file: { fn, in, sum (and derived for a session) }, or { fn, in, out } of a function that keeps its value; `i` is its place
    const auto checkCase = [&](const json& c, size_t i) {
        try {
            const std::string name = c.at("fn").get<std::string>();
            ++seen[name];
            const auto fn = FUNCTIONS.find(name);
            const bool bySum = c.contains("sum"); // the result is compared by its checksum, except where the file keeps the value
            btg::test::Compare compare;
            json got;
            std::string sum;
            std::vector<std::string> derived;
            if (fn == FUNCTIONS.end()) compare.fail("fn");
            else {
                got = fn->second(c.at("in"));
                if (name == "session") {
                    // the checksums are taken before derived() is taken out of the record
                    json plain = got;
                    derived = derivedSums(plain);
                    sum = sumOf(plain);
                    got = std::move(plain);
                    if (sum != c.at("sum").get<std::string>()) compare.fail("sum");
                    const json& wanted = c.at("derived");
                    if (!accept && wanted.size() != derived.size() && ++derivedWrong <= 10) std::printf("derived: case #%zu has %zu steps, the frozen case %zu\n", i, derived.size(), wanted.size());
                    for (size_t k = 0; !accept && k < derived.size() && k < wanted.size(); ++k) {
                        if (derived[k].empty() && wanted[k] == "") continue; // a probe has no derived()
                        ++derivedChecks;
                        if (wanted[k] != derived[k] && ++derivedWrong <= 10)
                            std::printf("derived: different at step %zu of case #%zu, want checksum %s, got %s\n", k, i, wanted[k].get<std::string>().c_str(), derived[k].c_str());
                    }
                } else {
                    if (bySum || (accept && !keepsValue(name))) sum = sumOf(got);
                    if (bySum) { if (sum != c.at("sum").get<std::string>()) compare.fail("sum"); }
                    else compare.value("out", c.at("out"), got);
                }
            }
            const bool passed = compare.result == btg::test::Match::identical || (compare.result == btg::test::Match::close && name == "renderString");
            if (accept) {
                Entry entry { c.at("in").dump(), sum, "", derived };
                if (keepsValue(name)) entry.out = (!passed ? got : c.at("out")).dump(); // a value case that passes keeps the value it has
                // what changed, by place
                const bool sumChanged = bySum && sum != c.at("sum").get<std::string>();
                if (sumChanged || (bySum && name == "session" && c.at("derived").get<std::vector<std::string>>() != derived) || (!bySum && !passed))
                    acceptedAt[name].push_back("#" + std::to_string(i) + (sumChanged ? " " + c.at("sum").get<std::string>() + " -> " + sum : bySum ? " derived" : " out"));
                collected[name].entries.push_back(std::move(entry));
                return;
            }
            if (name == "chordDisplays") { ++displaysChecks; if (compare.result != btg::test::Match::identical) ++displaysWrong; }
            if (name == "trackView") { ++songsChecks; if (compare.result != btg::test::Match::identical) ++songsWrong; }
            if (name == "corrections") {
                ++correctionsChecks;
                if (compare.result != btg::test::Match::identical) ++correctionsWrong;
            }
            if (compare.result == btg::test::Match::identical) { ++identical; return; }
            if (compare.result == btg::test::Match::close && name == "renderString") { // the ruled exception (above): passes, counted
                ++closeString;
                std::printf("close (renderString, ruled): #%zu %s by %.3g\n", i, compare.field.c_str(), compare.delta);
                return;
            }
            if (compare.result == btg::test::Match::close) { ++close; std::printf("close: %s #%zu %s by %.3g\n", name.c_str(), i, compare.field.c_str(), compare.delta); return; }
            if (bySum) {
                if (++different <= 20) std::printf("different: %s #%zu (place in its frozen file) %s: in %.300s, want checksum %s, got %s\n", name.c_str(), i, compare.field.c_str(),
                                                   c.at("in").dump(-1, ' ', false, json::error_handler_t::replace).c_str(), c.at("sum").get<std::string>().c_str(), sum.c_str());
                return;
            }
            if (++different <= 20) std::printf("different: %s #%zu %s: in %s, want %s, got %s\n", name.c_str(), i, compare.field.c_str(),
                                               c.at("in").dump().c_str(), c.at("out").dump().c_str(), got.dump().c_str());
        } catch (const std::exception& error) { // a case that is no case, or a function that throws what the frozen case does not
            if (++different <= 20) std::printf("different: %s #%zu threw: %s (in %.300s)\n", c.is_object() ? c.value("fn", "?").c_str() : "?", i, error.what(),
                                               c.is_object() && c.contains("in") ? c.at("in").dump(-1, ' ', false, json::error_handler_t::replace).c_str() : "?");
        }
    };
    // The frozen set: one file <function>.json per function of the table, each with at least one case; a file or a case that is not what it must be is counted
    // in `structural` and fails the run (and stops --accept), the others are still checked
    size_t frozenOf = 0;
    const auto readFrozen = [&]() {
        std::vector<std::filesystem::path> files;
        for (const auto& entry : std::filesystem::directory_iterator(argv[1])) files.push_back(entry.path());
        std::sort(files.begin(), files.end());
        for (const std::filesystem::path& path : files) {
            const auto owner = fileOwner.find(path.filename().string());
            const std::string stem = owner != fileOwner.end() ? owner->second : path.stem().string(); // the function the file is named after
            const auto complain = [&](const std::string& what) { std::printf("%s: %s\n", path.string().c_str(), what.c_str()); ++structural; };
            if (path.extension() != ".json" || !std::filesystem::is_regular_file(path)) { complain("is no frozen file <function>.json"); continue; }
            if (owner == fileOwner.end()) { complain("names no function of the table"); continue; }
            std::ifstream in(path, std::ios::binary);
            json file = json::parse(in, nullptr, false);
            const auto unsignedAt = [&](const char* key) { return file.contains(key) && file.at(key).is_number_unsigned() ? file.at(key).get<size_t>() : static_cast<size_t>(0); };
            if (file.is_discarded() || !file.is_object() || !file.contains("fn") || file.at("fn") != stem || !file.contains("cases") || !file.at("cases").is_array() || file.at("cases").empty()
                || unsignedAt("every") < 1 || file.at("cases").size() != (unsignedAt("of") + unsignedAt("every") - 1) / unsignedAt("every")) { // ceil(of / every) cases are kept
                complain("is not { fn, of, every, cases } of this function with ceil(of / every) cases");
                continue;
            }
            bool wellFormed = true;
            for (const json& c : file.at("cases")) {
                const bool value = keepsValue(stem);
                wellFormed = wellFormed && c.is_object() && c.contains("in") && (value ? c.contains("out") && !c.contains("sum")
                             : c.contains("sum") && c.at("sum").is_string() && c.at("sum").get<std::string>().size() == 16 && !c.contains("out"));
                if (wellFormed && stem == "session") {
                    const json& steps = c.at("in").is_array() ? c.at("in") : c.at("in").value("steps", json());
                    wellFormed = c.contains("derived") && c.at("derived").is_array() && steps.is_array() && c.at("derived").size() == steps.size()
                                 && std::all_of(c.at("derived").begin(), c.at("derived").end(), [](const json& d) { return d.is_string(); });
                } else if (wellFormed) wellFormed = !c.contains("derived");
            }
            if (!wellFormed) { complain("holds a case that is not { in, sum } (a session: { in, sum, derived }; renderString: { in, out })"); continue; }
            frozenOf += unsignedAt("of");
            if (accept) { collected[stem].of = unsignedAt("of"); collected[stem].every = unsignedAt("every"); acceptedFile[stem] = path.string(); }
            json& cases = file["cases"];
            for (size_t n = 0; n < cases.size(); ++n) {
                cases[n]["fn"] = stem;
                checkCase(cases[n], n);
            }
            read += cases.size();
        }
        return true;
    };
    if (!readFrozen()) return 1;
    // The reader of track.cpp takes 64 levels of nesting (MAX_DEPTH) and counts deeper text as `null`; the web's validateTrack answers on such text,
    // so no case of the file can hold it (the file has one at exactly 64): here the answer must be the one for `null`, and the program fails if not.
    int deepWrong = 0;
    const auto nestedText = [](int levels, bool arrays) { // a field of a track nested so that the text is `levels` deep (the track's object is the first)
        std::string open, close;
        for (int i = 1; i < levels; ++i) { open += arrays ? "[" : "{\"a\":"; close += arrays ? "]" : "}"; }
        return "{\"bpm\":100,\"extra\":" + open + "1" + close + "}";
    };
    for (const bool arrays : { true, false }) {
        const std::string text = nestedText(65, arrays);
        if (btg::validateTrack(text) != btg::validateTrack("null") || btg::normalizeTrack(text) != btg::normalizeTrack("null")) {
            std::printf("FAIL: a track nested 65 levels deep (%s) is not answered as `null`\n", arrays ? "arrays" : "objects");
            ++deepWrong;
        }
        if (btg::validateTrack(nestedText(64, arrays)) == btg::validateTrack("null")) { // the other side of the cap: 64 levels are read
            std::printf("FAIL: a track nested 64 levels deep (%s) is answered as `null`\n", arrays ? "arrays" : "objects");
            ++deepWrong;
        }
    }
    std::printf("depth: %d of 4 checks wrong\n", deepWrong);
    // Task 26 fix round 1: a seed that is no number throws in the core where the web's `seed >>> 0` takes 5, 1, 5 (the ruling: no coercions that no caller needs).
    // The two sides differ on purpose, so these are no cases of the file. styleChordColor reads the seed only for a style with an alternative colour, with variety.
    int seedWrong = 0;
    for (const Json& seed : { Json("5"), Json(true), Json::array({ 5 }), Json::object(), Json::array() }) {
        const auto throws = [](const std::function<void()>& call) { try { call(); } catch (const std::invalid_argument&) { return true; } return false; };
        const Json key = Json::object({ { "root", "A" }, { "mode", "minor" } });
        if (!throws([&] { progressionFor(key, seed); })) { std::printf("FAIL: progressionFor takes %s as a seed\n", seed.dump().c_str()); ++seedWrong; }
        if (!throws([&] { styleChordColor("hardrock", seed, true); })) { std::printf("FAIL: styleChordColor takes %s as a seed\n", seed.dump().c_str()); ++seedWrong; }
    }
    std::printf("seed: %d of 10 checks wrong\n", seedWrong);
    // Progressions per style (feat/generator-realism): without a style only the templates for every style come (four chords each, as before);
    // a blues mostly gets a twelve-bar scheme; funk can get i-bVII-bVI-V, the most common loop of the real groove tracks.
    int styleWrong = 0;
    {
        const Json minor = Json::object({ { "root", "A" }, { "mode", "minor" } });
        int twelve = 0, andalusian = 0, plainLong = 0;
        for (int seed = 1; seed <= 200; ++seed) {
            if (progressionFor(minor, Json(seed)).size() != 4) ++plainLong;
            if (progressionFor(minor, Json(seed), Json("blues")).size() == 12) ++twelve;
            const Json funk = progressionFor(minor, Json(seed), Json("funk"));
            if (funk.size() == 4 && funk[1].is_object() && funk[2].is_object() && funk[3].is_object() && funk[1].at("root") == "G" && funk[2].at("root") == "F" && funk[3].at("root") == "E" && funk[3].at("quality") == "maj") ++andalusian;
        }
        if (plainLong) { std::printf("FAIL: %d progressions without a style are not four chords\n", plainLong); ++styleWrong; }
        if (twelve < 100) { std::printf("FAIL: only %d of 200 blues progressions are twelve bars\n", twelve); ++styleWrong; }
        if (andalusian < 20) { std::printf("FAIL: only %d of 200 funk progressions are i-bVII-bVI-V\n", andalusian); ++styleWrong; }
        // a blues plays dominant sevenths on its major steps: I7, IV7, V7
        const Json major = Json::object({ { "root", "A" }, { "mode", "major" } });
        if (styleChordColor("blues", Json(1), false) != "blues") { std::printf("FAIL: the blues' colour is not \"blues\"\n"); ++styleWrong; }
        if (colorChord(Json::object({ { "root", "D" }, { "quality", "maj" } }), Json("blues"), major).at("quality") != "dom7") { std::printf("FAIL: IV in a blues is no dom7\n"); ++styleWrong; }
        // funk mixes as the real groove tracks: major chords as triads, minor ones as m7, the dominant as 7
        const auto groove = [&](const char* root, const char* quality) { return colorChord(Json::object({ { "root", root }, { "quality", quality } }), Json("groove"), minor).at("quality").get<std::string>(); };
        if (styleChordColor("funk", Json(1), false) != "groove" || groove("F", "maj") != "maj" || groove("A", "min") != "min7" || groove("E", "maj") != "dom7") {
            std::printf("FAIL: funk's colour is %s, F %s, Am %s, E %s (want groove: maj, min7, dom7)\n", styleChordColor("funk", Json(1), false).c_str(), groove("F", "maj").c_str(), groove("A", "min").c_str(), groove("E", "maj").c_str());
            ++styleWrong;
        }
    }
    // A shuffle (the tag swing in 4/4): the eighths between the beats come late, as in the real blues tracks (the & at 0.63 to 0.66 of the beat);
    // without it they lie in the middle.
    {
        // the funk test track (tests/track-funk.json, two folders above the frozen files), at 120 bpm with one rhythm tag
        const std::filesystem::path funkPath = std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json";
        Json funk;
        const auto offbeat = [&](const char* rhythm) { // median place of the drums' and bass's eighths between the beats, in beats from the beat before
            Json track = funk;
            track["bpm"] = 120;
            track["tags"]["rhythm"] = Json::array({ rhythm });
            const std::string text = track.dump();
            std::vector<double> places, starts;
            for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(text))) {
                if (e.type == btg::Event::Type::chord) starts.push_back(e.t);
                else if ((e.layer == "drums" || e.layer == "bass") && e.beat && *e.beat - std::floor(*e.beat) == 0.5 && static_cast<size_t>(e.bar) < starts.size())
                    places.push_back((e.t - starts[static_cast<size_t>(e.bar)]) / 0.5 - std::floor(*e.beat));
            }
            std::sort(places.begin(), places.end());
            return places.empty() ? -1.0 : places[places.size() / 2];
        };
        double swung = -1, straight = -1;
        try {
            std::ifstream funkFile(funkPath);
            if (!funkFile) throw std::runtime_error("no " + funkPath.string());
            funk = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            swung = offbeat("swing"); straight = offbeat("straight"); } catch (const std::exception& e) { std::printf("FAIL: the shuffle check threw: %s\n", e.what()); ++styleWrong; }
        if (!(swung > 0.6 && swung < 0.7)) { std::printf("FAIL: a shuffle's eighths lie at %.3f of the beat, not near 0.65\n", swung); ++styleWrong; }
        if (!(straight > 0.47 && straight < 0.53)) { std::printf("FAIL: straight eighths lie at %.3f of the beat, not near 0.5\n", straight); ++styleWrong; }
    }
    // A guitar's whole chord is a barre shape: five or six strings, the root on a low string (the funk track's Em, D, C: below D3); it strikes it
    // on some strokes, on others a part (Comping, checked below); keys keep the close voicing (three tones from C3) on every stroke.
    {
        try {
            std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
            Json track = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            track["layers"]["chords"] = true;
            track["tags"]["rhythm"] = Json::array({ "straight" });
            const auto stabs = [&](const char* variant) { // fewest tones and highest lowest tone over the struck chords
                track["voices"]["chords"] = Json::object({ { "id", "sample" }, { "variant", variant } });
                std::map<double, std::vector<int>> byTime;
                for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(track.dump())))
                    if (e.type == btg::Event::Type::note && e.layer == "chords" && e.strum && e.art != "chuck" && *e.beat == std::floor(*e.beat)) byTime[e.t].push_back(e.midi); // on the beat: downstrokes
                size_t fewest = 99, most = 0;
                for (const auto& [t, midis] : byTime) { fewest = std::min(fewest, midis.size()); most = std::max(most, midis.size()); }
                int highestLow = 0; // over the strokes of the whole chord (a guitar's: its most strings; keys: every stroke)
                for (const auto& [t, midis] : byTime)
                    if (midis.size() == (std::string(variant) == "guitar" ? most : midis.size())) highestLow = std::max(highestLow, *std::min_element(midis.begin(), midis.end()));
                return std::pair<size_t, int>(byTime.empty() ? 0 : std::string(variant) == "guitar" ? most : fewest, highestLow);
            };
            const auto [guitarTones, guitarLow] = stabs("guitar");
            const auto [keysTones, keysLow] = stabs("epiano");
            if (guitarTones < 5 || guitarLow > 50) { std::printf("FAIL: a guitar strikes %zu tones, the lowest up to MIDI %d\n", guitarTones, guitarLow); ++styleWrong; }
            if (keysTones != 3 || keysLow < 48) { std::printf("FAIL: keys strike %zu tones from MIDI %d\n", keysTones, keysLow); ++styleWrong; }
            // an upstroke strikes the high strings only, at most four (the way the stroke runs: strumUp 2 = off the beat, 1 = the sixteenths e and a)
            track["voices"]["chords"] = Json::object({ { "id", "sample" }, { "variant", "guitar" } });
            std::map<double, int> upTones;
            for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(track.dump()))) {
                if (e.type != btg::Event::Type::note || e.layer != "chords" || !e.strum || !e.strumUp || e.art == "chuck") continue;
                const double frac = *e.beat - std::floor(*e.beat);
                const bool up = *e.strumUp >= 2 ? frac > 1e-6 : *e.strumUp >= 1 && static_cast<int>(std::lround(frac * 4)) % 2 == 1;
                if (up) ++upTones[e.t];
            }
            int most = 0;
            for (const auto& [t, n] : upTones) most = std::max(most, n);
            if (upTones.empty() || most > 4) { std::printf("FAIL: %zu upstrokes, the fullest with %d tones (want some, at most 4)\n", upTones.size(), most); ++styleWrong; }
        } catch (const std::exception& e) { std::printf("FAIL: the voicing check threw: %s\n", e.what()); ++styleWrong; }
    }
    // The events' text is written by hand (lanes.cpp): every field in its place, signs escaped, what JSON has no number for as null. songOf holds the last two songs.
    {
        using Type = btg::Event::Type;
        btg::Event chord, section, note, hit;
        chord.beat = 0; chord.chordRoot = "F#"; chord.chordQuality = "m7";
        section.type = Type::marker; section.name = "section"; section.kind = "a \"b\"\\\n\xc3\xa4\xff"; section.index = 2; section.t = 1e-7;
        note.type = Type::note; note.t = 0.1; note.bar = 3; note.beat = 1.5; note.layer = "chords"; note.midi = 64; note.vel = 0.75; note.dur = 1.0 / 3; note.art = "bend";
        note.artSemi = -2; note.artTime = 0.05; note.artRate = 6; note.strum = { 1, 4 }; note.strumUp = 1; note.leslie = 0.5; note.swell = 1e22; note.ring = true;
        hit.type = Type::hit; hit.layer = "drums"; hit.name = "snare"; hit.vel = std::numeric_limits<double>::infinity(); hit.beat = 2;
        const std::string want = R"([{"bar":0,"beat":0.0,"chord":{"quality":"m7","root":"F#"},"t":0.0,"type":"chord"},)"
                                 R"({"bar":0,"index":2,"kind":"a \"b\"\\\n)" "\xc3\xa4\xef\xbf\xbd" R"(","name":"section","t":1e-07,"type":"marker"},)"
                                 R"({"art":"bend","artRate":6.0,"artSemi":-2.0,"artTime":0.05,"bar":3,"beat":1.5,"dur":0.3333333333333333,"layer":"chords","leslie":0.5,"midi":64,)"
                                 R"("ring":true,"strum":[1,4],"strumUp":1.0,"swell":1e+22,"t":0.1,"type":"note","vel":0.75},)"
                                 R"({"bar":0,"beat":2.0,"layer":"drums","name":"snare","t":0.0,"type":"hit","vel":null}])";
        if (const std::string got = btg::eventsJson({ chord, section, note, hit }); got != want) { std::printf("FAIL: the events' text is %s\n", got.c_str()); ++styleWrong; }
        if (btg::eventsJson({}) != "[]") { std::printf("FAIL: no events are not []\n"); ++styleWrong; }

        std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
        Json track = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
        const std::string one = track.dump();
        track["seed"] = 4711;
        const std::string two = track.dump();
        const auto first = btg::songOf(one), second = btg::songOf(two);
        if (btg::songOf(one) != first || btg::songOf(two) != second || btg::eventsJson(first->events) != btg::eventsJson(btg::buildSong(one).events)
            || btg::eventsJson(second->events) != btg::eventsJson(btg::buildSong(two).events) || btg::eventsJson(first->events) == btg::eventsJson(second->events)) {
            std::printf("FAIL: songOf gives another song than the text says, or builds a held one again\n");
            ++styleWrong;
        }
    }
    // The bass approaches the next chord's root (a semitone off it, the last tone before a change) as often as the real tracks of the style do:
    // rock about 30 % of the changes, blues and shuffle about 55 % (the patterns' "ap" played it before every change).
    {
        try {
            std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
            Json track = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            const auto rate = [&](const char* rhythm) { // approaches per change of root, over ten seeds
                track["tags"]["rhythm"] = Json::array({ rhythm });
                int changes = 0, approaches = 0;
                for (int seed = 1; seed <= 10; ++seed) {
                    track["seed"] = seed;
                    std::map<int, std::string> rootOf;
                    std::map<int, int> last; // bar -> midi of its last bass note
                    std::map<int, double> lastT;
                    for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(track.dump()))) {
                        if (e.type == btg::Event::Type::chord) rootOf[e.bar] = e.chordRoot;
                        else if (e.type == btg::Event::Type::note && e.layer == "bass" && (!lastT.count(e.bar) || e.t >= lastT[e.bar])) { last[e.bar] = e.midi; lastT[e.bar] = e.t; }
                    }
                    for (const auto& [bar, midi] : last) {
                        if (!rootOf.count(bar + 1) || rootOf[bar + 1] == rootOf[bar]) continue;
                        ++changes;
                        const int to = btg::detail::noteToPc(rootOf[bar + 1]), d = ((midi % 12) - to + 12) % 12;
                        if (d == 1 || d == 11) ++approaches;
                    }
                }
                return changes ? static_cast<double>(approaches) / changes : -1.0;
            };
            const double rock = rate("straight"), shuffle = rate("swing");
            if (!(rock >= 0.1 && rock <= 0.45)) { std::printf("FAIL: the rock bass approaches %.0f %% of the changes, not about 30 %%\n", 100 * rock); ++styleWrong; }
            std::printf("bass approaches: rock %.0f %%, shuffle %.0f %% of the changes (real tracks: 30 %%, 55 %%)\n", 100 * rock, 100 * shuffle);
            if (!(shuffle > 0.45 && shuffle < 0.75)) { std::printf("FAIL: the shuffle bass approaches %.0f %% of the changes, not about 55 %%\n", 100 * shuffle); ++styleWrong; }
            // the real basses play the chord's third in 6 to 10 % of their tones (the generator's patterns had none but by approach)
            {
                track["tags"]["rhythm"] = Json::array({ "straight" });
                int thirds = 0, all = 0;
                for (int seed = 1; seed <= 10; ++seed) {
                    track["seed"] = seed;
                    std::map<int, std::pair<std::string, std::string>> chordOf;
                    for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(track.dump()))) {
                        if (e.type == btg::Event::Type::chord) chordOf[e.bar] = { e.chordRoot, e.chordQuality };
                        else if (e.type == btg::Event::Type::note && e.layer == "bass" && chordOf.count(e.bar)) {
                            const auto& [root, quality] = chordOf[e.bar];
                            const int d = ((e.midi % 12) - btg::detail::noteToPc(root) + 12) % 12;
                            ++all;
                            if ((d == 3 && quality.rfind("min", 0) == 0) || (d == 4 && quality.rfind("min", 0) != 0)) ++thirds;
                        }
                    }
                }
                const double share = all ? static_cast<double>(thirds) / all : 0.0;
                std::printf("bass thirds: %.1f %% of the tones (real tracks: 6 to 10 %%)\n", 100 * share);
                if (share < 0.04 || share > 0.14) { std::printf("FAIL: the bass plays the third in %.1f %% of its tones, not 6 to 10 %%\n", 100 * share); ++styleWrong; }
            }
            // colours: the real basses play other tones than root, fifth and third in 14 to 31 % of their tones (rock 23 %), the generator's had 9 %;
            // metal (rock in a dark mood) plays the root and its octave, seldom the fifth (the real metal basses: 4 % fifths)
            {
                const auto shares = [&](const char* mood) {
                    track["tags"]["mood"] = mood ? Json::array({ mood }) : Json::array();
                    int other = 0, fifth = 0, all = 0;
                    for (int seed = 1; seed <= 10; ++seed) {
                        track["seed"] = seed;
                        std::vector<std::tuple<double, int, std::string>> chords; // bar * 100 + beat, root, quality
                        for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(track.dump()))) {
                            if (e.type == btg::Event::Type::chord) chords.push_back({ e.bar * 100.0 + *e.beat, btg::detail::noteToPc(e.chordRoot), e.chordQuality });
                            else if (e.type == btg::Event::Type::note && e.layer == "bass" && !chords.empty()) {
                                const auto* now = &chords.front();
                                for (const auto& c : chords) if (std::get<0>(c) <= e.bar * 100.0 + *e.beat + 1e-6) now = &c;
                                const int d = ((e.midi % 12) - std::get<1>(*now) + 12) % 12;
                                ++all;
                                if (d == 7) ++fifth;
                                else if (d != 0 && d != 3 && d != 4) ++other;
                            }
                        }
                    }
                    return std::pair<double, double>(all ? static_cast<double>(other) / all : 0.0, all ? static_cast<double>(fifth) / all : 0.0);
                };
                const auto [rockOther, rockFifth] = shares(nullptr);
                const auto [metalOther, metalFifth] = shares("dark");
                std::printf("bass colours: rock %.0f %% other tones, %.0f %% fifths; metal %.0f %% other, %.0f %% fifths (real: rock 23 %% and 15 %%, metal 14 %% and 4 %%)\n",
                            100 * rockOther, 100 * rockFifth, 100 * metalOther, 100 * metalFifth);
                if (rockOther < 0.15 || rockOther > 0.35 || metalFifth > 0.1) { std::printf("FAIL: the bass's colours\n"); ++styleWrong; }
                track["tags"]["mood"] = Json::array();
            }
        } catch (const std::exception& e) { std::printf("FAIL: the approach check threw: %s\n", e.what()); ++styleWrong; }
    }
    // In a session: choosing a style brings its progression (a blues in A minor at variant 4: twelve bars; at richness 0 the plain pattern; at variant 3
    // the blues rolls a pattern of four) and a later style its own again; a change of all voices builds the events anew (they depend on the chords' voice).
    {
        try {
            SequenceStorage storage;
            btg::Session session(storage);
            const auto bars = [&] { return Json::parse(session.track()).at("bars").size(); };
            session.apply(R"({"action":"start","variant":4})");
            session.apply(R"({"action":"setRoot","root":"A","from":"start"})");
            session.apply(R"({"action":"setScale","scale":"minor","from":"start"})");
            session.apply(R"({"action":"setRichness","value":0})");
            session.apply(R"({"action":"setStyle","style":"blues","from":"start"})");
            const size_t blues = bars();
            session.apply(R"({"action":"setStyle","style":"rock","from":"start"})");
            const size_t rock = bars();
            if (blues != 12 || rock != 4) { std::printf("FAIL: a style change keeps the old progression (blues %zu bars, then rock %zu)\n", blues, rock); ++styleWrong; }
            const btg::Session::Change all = session.apply(R"({"action":"toggleAllVoices"})");
            if (!all.events) { std::printf("FAIL: toggleAllVoices does not flag events\n"); ++styleWrong; }
        } catch (const std::exception& e) { std::printf("FAIL: the session style check threw: %s\n", e.what()); ++styleWrong; }
    }
    // The way the chords strike, per part of the form (attack): pick plays no strummed tone, strum no picked one (also with the tag arpeggio),
    // mix strums the one of each bar and picks the rest.
    {
        try {
            std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
            Json track = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            track["layers"]["chords"] = true;
            track["tags"]["synths"] = Json::array({ "arpeggio" });
            const auto count = [&](const char* attack) { // strummed and picked chord tones; strummed ones off the one
                for (Json& s : track["form"]["sections"]) s["attack"] = attack;
                int strummed = 0, picked = 0, strummedOff = 0;
                for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(track.dump()))) {
                    if (e.type != btg::Event::Type::note || e.layer != "chords" || e.art == "chuck") continue;
                    if (e.strum) { ++strummed; if (*e.beat > 1e-9) ++strummedOff; } else ++picked;
                }
                return std::tuple<int, int, int>(strummed, picked, strummedOff);
            };
            const auto [pickS, pickP, pickO] = count("pick");
            const auto [strumS, strumP, strumO] = count("strum");
            const auto [mixS, mixP, mixO] = count("mix");
            std::printf("attack: pick %d strummed / %d picked; strum %d / %d; mix %d / %d (%d strummed off the one)\n", pickS, pickP, strumS, strumP, mixS, mixP, mixO);
            if (pickS != 0 || pickP == 0) { std::printf("FAIL: attack pick strums %d tones\n", pickS); ++styleWrong; }
            if (strumP != 0 || strumS == 0) { std::printf("FAIL: attack strum picks %d tones\n", strumP); ++styleWrong; }
            if (mixS == 0 || mixP == 0 || mixO != 0) { std::printf("FAIL: attack mix strums %d tones (%d off the one) and picks %d\n", mixS, mixO, mixP); ++styleWrong; }
            // in a session: editPart sets the selected part's attack, null takes it back; a reset without one of its own is refused
            SequenceStorage storage;
            btg::Session session(storage);
            session.apply(R"({"action":"start","variant":3})");
            session.apply(R"({"action":"selectPart","index":0})");
            const auto attackOf = [&] { const Json p = Json::parse(session.track()).at("form").at("sections").at(0); return p.contains("attack") ? p.at("attack").get<std::string>() : std::string("auto"); };
            const btg::Session::Change set = session.apply(R"({"action":"editPart","field":"attack","value":"mix"})");
            const std::string afterSet = attackOf();
            session.apply(R"({"action":"editPart","field":"attack","value":null})");
            const std::string afterReset = attackOf();
            const btg::Session::Change again = session.apply(R"({"action":"editPart","field":"attack","value":null})");
            if (afterSet != "mix" || !set.events || afterReset != "auto" || again.events) {
                std::printf("FAIL: editPart attack: set %s (events %d), reset %s, a second reset changed events %d\n", afterSet.c_str(), set.events, afterReset.c_str(), again.events);
                ++styleWrong;
            }
        } catch (const std::exception& e) { std::printf("FAIL: the attack check threw: %s\n", e.what()); ++styleWrong; }
    }
    // The band of a style (styles[i].layers): a backing track has no melody, blues, rock and metal no pad; the ballad keeps its pad. The start is funk's.
    {
        SequenceStorage storage;
        btg::Session session(storage);
        session.apply(R"({"action":"start","variant":3})");
        const auto layers = [&] { return Json::parse(session.state()).at("track").at("layers"); };
        const Json atStart = layers();
        session.apply(R"({"action":"setStyle","style":"rock","from":"start"})");
        const Json rock = layers();
        session.apply(R"({"action":"setStyle","style":"dreamy","from":"start"})");
        const Json dreamy = layers();
        std::printf("band: start %s, rock %s, dreamy %s\n", atStart.dump().c_str(), rock.dump().c_str(), dreamy.dump().c_str());
        if (atStart.at("lead") != false || atStart.at("pad") != true || rock.at("lead") != false || rock.at("pad") != false || rock.at("chords") != true
            || dreamy.at("pad") != true || dreamy.at("lead") != false) {
            std::printf("FAIL: the styles' bands\n");
            ++styleWrong;
        }
    }
    // How the guitar comps (Comping): the whole shape on at most a third of its strokes (the real rhythm guitars 13 to 16 %), else a part of it;
    // rock plays by the band's plan: its figures have four to eight strokes a bar, and the two accents of a bar are whole chords, which is a larger share where the strokes are few.
    {
        std::string wrong;
        for (const char* style : { "funk", "rock", "hardrock", "blues" }) {
            SequenceStorage storage;
            btg::Session session(storage);
            session.apply(R"({"action":"start","variant":7})");
            session.apply(std::string(R"({"action":"setStyle","from":"start","style":")") + style + "\"}");
            std::map<double, int> strokes; // time -> strings
            std::set<int> bars;
            for (const btg::Event& e : btg::buildEvents(session.track()))
                if (e.type == btg::Event::Type::note && e.layer == "chords" && e.strum && e.art != "chuck") { ++strokes[e.t]; bars.insert(e.bar); }
            const double full = static_cast<double>(std::count_if(strokes.begin(), strokes.end(), [](const auto& s) { return s.second >= 4; })) / std::max<size_t>(1, strokes.size());
            const double perBar = static_cast<double>(strokes.size()) / std::max<size_t>(1, bars.size());
            std::printf("comping %s: %zu strokes, %.0f %% whole shapes, %.1f a bar\n", style, strokes.size(), 100 * full, perBar);
            const bool rock = std::string(style) == "rock";
            if (strokes.empty() || full > (rock ? 0.45 : 0.35) || (rock && perBar < 3.5)) wrong += std::string(" ") + style;
        }
        if (!wrong.empty()) { std::printf("FAIL: the guitar comps with whole shapes or too few strokes:%s\n", wrong.c_str()); ++styleWrong; }
    }
    // A shuffle with the tag funky: chordVoicing leaves the low strings and the root out, so the comping keeps to the chord's high tones; its boogie took the lowest of
    // them for the root (found 2026-12-22: C# over Am7 in 7 of 10 bars). Without the tag the boogie stays: a sixth over the root between the beats.
    try {
        struct Case { const char* name; const char* style; std::vector<const char*> then; bool boogie; };
        for (const Case& c : { Case { "funk in 12/8", "funk", { R"({"action":"setMeter","meter":"12/8"})" }, false },
                               Case { "funk with swing", "funk", { R"({"action":"toggleTag","category":"rhythm","tag":"swing"})" }, false },
                               Case { "blues with swing and funky", "blues", { R"({"action":"toggleTag","category":"rhythm","tag":"swing"})", R"({"action":"toggleTag","category":"rhythm","tag":"funky"})" }, false },
                               Case { "blues", "blues", {}, true } }) {
            int tones = 0, foreign = 0, sixths = 0;
            for (int variant = 1; variant <= 8; ++variant) {
                SequenceStorage storage;
                btg::Session session(storage);
                session.apply(R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                session.apply(std::string(R"({"action":"setStyle","from":"start","style":")") + c.style + "\"}");
                for (const char* then : c.then) session.apply(then);
                const std::vector<btg::Event> events = btg::buildEvents(session.track());
                std::map<std::pair<int, double>, Chord> chords; // (bar, beat) -> the chord that starts there
                for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord) chords[{ e.bar, *e.beat }] = { e.chordRoot, e.chordQuality };
                for (const btg::Event& e : events) {
                    if (e.type != btg::Event::Type::note || e.layer != "chords") continue;
                    const Chord& chord = std::prev(chords.upper_bound({ e.bar, *e.beat + 1e-6 }))->second;
                    const std::vector<int> own = chordTones(chord, 3);
                    ++tones;
                    if (std::any_of(own.begin(), own.end(), [&](int m) { return (m - e.midi) % 12 == 0; })) continue;
                    if ((e.midi - noteToPc(chord.root)) % 12 == 9) ++sixths; else ++foreign;
                }
            }
            std::printf("shuffle comping, %s: %d of %d tones outside the chord, %d sixths\n", c.name, foreign, tones, sixths);
            if (tones == 0 || foreign > 0 || (sixths > 0) != c.boogie) { std::printf("FAIL: the guitar of %s strikes tones outside its chord, or lost the boogie\n", c.name); ++styleWrong; }
        }
    } catch (const std::exception& e) { std::printf("FAIL: the shuffle comping check threw: %s\n", e.what()); ++styleWrong; }
    // A half-bar chord: a bar's second chord from a beat on (bars[i].change). It has its chord event, and every tone the chords strike belongs
    // to the chord that sounds then; a change on the bar's first beat or past its end is no valid track.
    {
        try {
            std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
            Json track = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            track["layers"]["chords"] = true;
            track["layers"]["pad"] = true; // the pad too, with its voice leading (ornaments)
            track["ornaments"] = 0.5;
            track["bars"][0]["change"] = Json::object({ { "at", 2 }, { "chord", Json::object({ { "root", "D" }, { "quality", "maj" } }) } });
            const std::string text = track.dump();
            struct At { double t; int root; std::string quality; }; // t: bar * 100 + beat
            std::vector<At> chords;
            int changes = 0, outside = 0, tones = 0, rings = 0, padTones = 0;
            std::map<int, double> changeAt; // bar -> where its second chord starts (s)
            const std::vector<btg::Event> events = btg::buildEvents(btg::normalizeTrack(text));
            for (const btg::Event& e : events)
                if (e.type == btg::Event::Type::chord) {
                    chords.push_back({ e.bar * 100.0 + *e.beat, btg::detail::noteToPc(e.chordRoot), e.chordQuality });
                    if (*e.beat > 0) { ++changes; changeAt[e.bar] = e.t; }
                }
            for (const btg::Event& e : events) {
                if (e.type != btg::Event::Type::note || (e.layer != "chords" && e.layer != "pad")) continue;
                if (e.layer == "pad") ++padTones;
                // a tone of the first chord ends where the second starts (a humanized stroke may end a little late)
                if (const auto c = changeAt.find(e.bar); c != changeAt.end() && e.t < c->second - 0.03 && e.t + e.dur > c->second + 0.03) ++rings;
                const At* now = nullptr;
                for (const At& c : chords) if (c.t <= e.bar * 100.0 + *e.beat + 1e-6) now = &c; // by bar and beat: a humanized stroke may come a little early
                if (!now) continue;
                const int d = ((e.midi % 12) - now->root + 12) % 12;
                const bool minor = now->quality == "min";
                ++tones;
                if (!(d == 0 || d == 7 || d == (minor ? 3 : 4))) ++outside;
            }
            Json wrong = track;
            wrong["bars"][0]["change"]["at"] = 0;
            const bool validChange = btg::validateTrack(text) == "[]", refused = btg::validateTrack(wrong.dump()) != "[]";
            // the styles split bars by themselves (the templates' steps of two degrees): a funk session has a chord change on beat 3; 3/4 has no half and drops it
            int split = 0, wrongAt = 0, keptIn34 = -1;
            bool backIn44 = true;
            for (int variant = 1; variant <= 40; ++variant) {
                SequenceStorage storage;
                btg::Session session(storage);
                session.apply(R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                bool has = false;
                const Json bars = Json::parse(session.track()).at("bars");
                for (const Json& b : bars) if (b.contains("change")) { has = true; if (b.at("change").at("at") != 2) ++wrongAt; }
                if (!has) continue;
                ++split;
                if (keptIn34 >= 0) continue;
                session.apply(R"({"action":"setMeter","meter":"3/4"})");
                keptIn34 = 0;
                const Json after = Json::parse(session.track()).at("bars");
                for (const Json& b : after) if (b.contains("change")) ++keptIn34;
                session.apply(R"({"action":"setMeter","meter":"4/4"})"); // back: the style's bars again, with their split
                if (Json::parse(session.track()).at("bars") != bars) backIn44 = false;
            }
            // the displays (position): in variant 2 (funk, A minor) with the code 15 (its fourth bar F, E7 from beat 3) a countdown of n beats keeps the chord n - 1 beats and
            // changes it on the n-th; in a split bar's second half the chord is its second one, the progression shows both ("F E7")
            int countWrong = 0, secondHalf = 0;
            {
                SequenceStorage storage;
                btg::Session session(storage);
                session.apply(R"({"action":"start","variant":2})");
                session.apply(R"({"action":"enterProgressionCode","text":"15"})"); // what variant 2 rolled before the patterns that start elsewhere
                std::vector<Json> at;
                for (int beat = 0; beat < 200; ++beat) at.push_back(Json::parse(session.position(beat)));
                for (int beat = 0; beat < 200; ++beat) {
                    for (const Json& p : at[beat].at("progressions").at(0))
                        if (p.at("role") == "now" && p.at("name") == "F E7" && at[beat].at("name") == "E7") ++secondHalf;
                    if (!at[beat].at("countdown").is_number()) { ++countWrong; continue; }
                    const int n = at[beat].at("countdown").get<int>();
                    if (beat + n >= 200) continue;
                    for (int k = 1; k < n; ++k) if (at[beat + k].at("name") != at[beat].at("name")) ++countWrong;
                    if (at[beat + n].at("name") == at[beat].at("name")) ++countWrong;
                }
            }
            // the editor: addChord with half fills the last bar's second half (once), removeChord on a split bar takes its second chord away; 3/4 has no half
            std::string editWrong;
            {
                SequenceStorage storage;
                btg::Session session(storage);
                const auto bars = [&] { return Json::parse(session.track()).at("bars"); };
                for (int variant = 1; variant < 40 && (variant == 1 || bars().back().contains("change")); ++variant) { // a song whose last bar is whole, one progression
                    session.apply(R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                    session.apply(R"({"action":"setProgressionCount","count":1})");
                }
                const size_t n = bars().size();
                const std::string before = Json::parse(session.position(0)).at("progressions").at(0).back().at("name").get<std::string>();
                session.apply(R"({"action":"addChord","root":"C","quality":"maj","half":true})");
                const Json split = bars();
                if (split.size() != n || !split.back().contains("change") || split.back().at("change") != Json::parse(R"({"at":2,"chord":{"root":"C","quality":"maj"}})"))
                    editWrong += " half: " + split.back().dump();
                { // "Weitermachen" after a restart keeps the split bar (profiles.cpp cleanHarmonyCore)
                    session.apply(R"({"action":"rememberSession","bar":0,"at":0})");
                    btg::Session again(storage);
                    again.apply(R"({"action":"resume","playing":null})");
                    if (Json::parse(again.track()).at("bars") != split) editWrong += " resumed: " + Json::parse(again.track()).at("bars").back().dump();
                }
                const Json shown = Json::parse(session.position(0)).at("progressions").at(0).back().at("name");
                if (shown != Json(before + " C")) editWrong += " shown: " + shown.dump();
                session.apply(R"({"action":"addChord","root":"G","quality":"maj","half":true})");
                if (bars() != split) editWrong += " a second half changed the bars";
                session.apply(R"({"action":"removeChord","index":)" + std::to_string(n - 1) + "}");
                const Json joined = bars();
                if (joined.size() != n || joined.back().contains("change")) editWrong += " join: " + joined.back().dump();
                session.apply(R"({"action":"setMeter","meter":"3/4"})");
                session.apply(R"({"action":"addChord","root":"C","quality":"maj","half":true})");
                if (bars().back().contains("change") || bars().size() != n) editWrong += " 3/4 split a bar";
            }
            if (!editWrong.empty()) { std::printf("FAIL: half-bar chord in the editor:%s\n", editWrong.c_str()); ++styleWrong; }
            if (countWrong > 0 || secondHalf == 0) { std::printf("FAIL: half-bar chord: %d countdowns wrong, %d beats in a split bar's second half\n", countWrong, secondHalf); ++styleWrong; }
            std::printf("half-bar chord: %d changes inside bars, %d of %d chord tones outside the chord that sounds; %d of 40 funk sessions split a bar\n", changes, outside, tones, split);
            if (split < 4 || wrongAt > 0 || keptIn34 != 0 || !backIn44) {
                std::printf("FAIL: half-bar chord: %d funk sessions split, %d not on beat 3, %d kept in 3/4, back in 4/4 as before %d\n", split, wrongAt, keptIn34, backIn44);
                ++styleWrong;
            }
            if (changes == 0 || outside > 0 || tones == 0 || padTones == 0 || rings > 0 || !validChange || !refused) {
                std::printf("FAIL: half-bar chord: %d changes, %d tones outside (%d of the pad), %d of the first chord ring into the second, valid %d, a change on beat 0 refused %d\n",
                            changes, outside, padTones, rings, validChange, refused);
                ++styleWrong;
            }
        } catch (const std::exception& e) { std::printf("FAIL: the half-bar check threw: %s\n", e.what()); ++styleWrong; }
    }
    // What lengthens a tone of the chords (the pedal, the picked tones, letRing) ends where a half-bar chord starts, not at the bar's end (found 2026-12-22: Dreamy's CP-80
    // held the first chord 1.5 s over the second). Every bar gets a second chord a tritone off its own; the first one still sounds up to it, the second up to the bar's end.
    // Where the bass plays on past the second chord's start (else the band stops there) a strummed guitar strikes that chord too, also under a drum fill (nothing of the first rings over it any more).
    try {
        const char* roots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        struct Case { const char* name; const char* style; std::vector<const char*> then; bool holds = true, strums = false; };
        for (const Case& c : { Case { "dreamy", "dreamy", {} }, Case { "psych", "psych", {} }, Case { "blues", "blues", {}, true, true }, Case { "reggae", "reggae", {}, false, true }, // reggae holds nothing: its skank is over at once
                               Case { "rock, arpeggio", "rock", { R"({"action":"toggleTag","category":"synths","tag":"arpeggio"})" } },
                               Case { "rock, e-piano", "rock", { R"({"action":"setVoice","layer":"chords","id":"sample","variant":"epiano"})" } } }) {
            int first = 0, over = 0, upTo = 0, toEnd = 0, silent = 0;
            for (int variant = 1; variant <= 6; ++variant) {
                SequenceStorage storage;
                btg::Session session(storage);
                session.apply(R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                session.apply(std::string(R"({"action":"setStyle","from":"start","style":")") + c.style + "\"}");
                for (const char* a : c.then) session.apply(a);
                Json track = Json::parse(session.track());
                for (Json& bar : track["bars"])
                    bar["change"] = Json::object({ { "at", 2 }, { "chord", Json::object({ { "root", roots[(noteToPc(bar.at("chord").at("root").get<std::string>()) + 6) % 12] }, { "quality", "maj" } }) } });
                const double half = 2 * 60 / track.at("bpm").get<double>();
                const std::vector<btg::Event> events = btg::buildEvents(btg::normalizeTrack(track.dump()));
                std::map<int, double> changeAt;
                for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord && *e.beat > 0) changeAt[e.bar] = e.t;
                std::set<int> firstHalf, secondHalf, playsOn; // the bars the chords play in, and the bass past the change
                for (const btg::Event& e : events) {
                    if (e.type != btg::Event::Type::note) continue;
                    if (e.layer == "chords") (*e.beat >= 2 - 1e-6 ? secondHalf : firstHalf).insert(e.bar);
                    if (e.layer == "bass" && *e.beat > 2 + 1e-6) playsOn.insert(e.bar);
                }
                for (const int bar : firstHalf) if (playsOn.count(bar) && !secondHalf.count(bar)) ++silent;
                for (const btg::Event& e : events) {
                    if (e.type != btg::Event::Type::note || e.layer != "chords") continue;
                    const double change = changeAt.at(e.bar), end = e.t + e.dur;
                    if (*e.beat >= 2 - 1e-6) { if (std::fabs(end - (change + half)) < 0.06) ++toEnd; continue; }
                    ++first;
                    if (end > change + 0.03) ++over;
                    if (std::fabs(end - change) < 0.06) ++upTo;
                }
            }
            std::printf("half-bar chord, %s: %d of %d tones of the first chord over the second, %d up to it; %d of the second up to the bar's end; %d bars without the second\n", c.name, over, first, upTo, toEnd, silent);
            if (first == 0 || over > 0 || (c.holds && (upTo == 0 || toEnd == 0)) || (c.strums && silent > 0)) { std::printf("FAIL: half-bar chord, %s: the first chord rings into the second, nothing is held, or the second is not struck\n", c.name); ++styleWrong; }
        }
    } catch (const std::exception& e) { std::printf("FAIL: the check of the tones held over a half-bar chord threw: %s\n", e.what()); ++styleWrong; }
    // The lead follows a half-bar chord (known since 2026-12-04, fixed 2026-12-20): every bar of the funk track gets a second chord a tritone off its own
    // from beat 3; no lead tone from there rubs against it (a semitone off one of its tones without being one), for every lead job and ten seeds; the
    // riff's root tones there are the second chord's root.
    {
        try {
            std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
            const Json base = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            const char* roots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            int rubs = 0, heard = 0, riffWrong = 0, riffHeard = 0;
            for (const char* job : { "fills", "arpeggio", "melody", "callResponse", "riff" })
                for (int seed = 1; seed <= 10; ++seed) {
                    Json track = base;
                    track["layers"]["lead"] = true;
                    track["jobs"]["lead"] = job;
                    track["seed"] = seed;
                    std::map<int, std::pair<int, bool>> second; // chord index -> its second chord's root (pitch class) and whether it is minor
                    for (size_t i = 0; i < track["bars"].size(); ++i) {
                        const Json& c = track["bars"][i]["chord"];
                        const int r = (btg::detail::noteToPc(c.at("root").get<std::string>()) + 6) % 12;
                        track["bars"][i]["change"] = Json::object({ { "at", 2 }, { "chord", Json::object({ { "root", roots[r] }, { "quality", "maj" } }) } });
                    }
                    const std::vector<btg::Event> events = btg::buildEvents(btg::normalizeTrack(track.dump()));
                    std::map<int, int> rootOf; // bar -> the second chord's root, from its chord event
                    for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord && *e.beat > 0) rootOf[e.bar] = btg::detail::noteToPc(e.chordRoot);
                    for (const btg::Event& e : events) {
                        if (e.type != btg::Event::Type::note || e.layer != "lead" || *e.beat < 2 - 1e-6 || !rootOf.count(e.bar)) continue;
                        const int r = rootOf[e.bar], pc = e.midi % 12;
                        const int tones[3] = { r, (r + 4) % 12, (r + 7) % 12 };
                        const bool member = pc == tones[0] || pc == tones[1] || pc == tones[2];
                        const auto semi = [&](int t) { const int d = (pc - t + 12) % 12; return d == 1 || d == 11; };
                        if (std::string(job) == "riff") {
                            if (std::fabs(*e.beat - std::round(*e.beat)) < 1e-6) { ++riffHeard; if (pc != r) ++riffWrong; } // the root on each beat
                            continue;
                        }
                        ++heard;
                        if (!member && (semi(tones[0]) || semi(tones[1]) || semi(tones[2]))) ++rubs;
                    }
                }
            std::printf("lead over half-bar chords: %d of %d tones rub against the second chord; riff roots wrong %d of %d\n", rubs, heard, riffWrong, riffHeard);
            if (heard == 0 || rubs > 0 || riffHeard == 0 || riffWrong > 0) { std::printf("FAIL: the lead does not follow a half-bar chord\n"); ++styleWrong; }
        } catch (const std::exception& e) { std::printf("FAIL: the lead half-bar check threw: %s\n", e.what()); ++styleWrong; }
    }
    // Found on 2026-12-23, every bar with a second chord on beat 3: a lead tone of the first chord ends where the second one starts if it rubs there; the walk
    // into a new chord looks at the chord a bar ends with; the e-piano's crushed third is that of the chord that sounds.
    try {
        const char* roots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        // `second`: semitones from a bar's own chord to its second one, or -1: the next bar's chord
        const auto songOf = [&](const char* style, int variant, int second, const std::function<void(Json&)>& change) {
            SequenceStorage storage;
            btg::Session session(storage);
            session.apply(R"({"action":"start","variant":)" + std::to_string(variant) + "}");
            session.apply(std::string(R"({"action":"setStyle","from":"start","style":")") + style + "\"}");
            Json track = Json::parse(session.track());
            const Json bars = track["bars"];
            for (size_t i = 0; i < bars.size(); ++i) {
                Json chord = bars[second < 0 ? (i + 1) % bars.size() : i].at("chord");
                if (second >= 0) chord = Json::object({ { "root", roots[(noteToPc(chord.at("root").get<std::string>()) + second) % 12] }, { "quality", "maj" } });
                track["bars"][i]["change"] = Json::object({ { "at", 2 }, { "chord", chord } });
            }
            change(track);
            return btg::buildEvents(btg::normalizeTrack(track.dump()));
        };
        for (const char* job : { "fills", "arpeggio", "melody", "callResponse" }) {
            int first = 0, rubs = 0;
            for (const char* style : { "pop", "psych", "blues" }) for (int variant = 1; variant <= 5; ++variant) {
                const std::vector<btg::Event> events = songOf(style, variant, 6, [&](Json& track) { track["layers"]["lead"] = true; track["jobs"]["lead"] = job; });
                std::map<int, std::pair<double, int>> second; // bar -> where its second chord starts, and its root
                for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord && *e.beat > 0) second[e.bar] = { e.t, noteToPc(e.chordRoot) };
                for (const btg::Event& e : events) {
                    if (e.type != btg::Event::Type::note || e.layer != "lead" || !second.count(e.bar) || e.t >= second[e.bar].first - 0.03) continue;
                    ++first;
                    const int above = (e.midi - second[e.bar].second + 24) % 12;
                    if (e.t + e.dur > second[e.bar].first + 0.03 && (above == 1 || above == 3 || above == 5 || above == 6 || above == 8 || above == 11)) ++rubs;
                }
            }
            std::printf("lead %s: %d of %d tones of the first chord rub against the second\n", job, rubs, first);
            if ((std::string(job) != "fills" && first == 0) || rubs > 0) { std::printf("FAIL: the lead (%s) holds a tone of the first chord over a half-bar chord\n", job); ++styleWrong; }
        }
        // where a bar ends with the next one's chord there is nothing to walk to; with the same first chord in every bar and another one in between there is
        int toSame = 0, toOther = 0;
        for (int variant = 1; variant <= 6; ++variant) {
            const auto old = [](Json& track) { track.erase("band"); track["tags"]["rhythm"] = Json::array({ "straight" }); }; // a song from before the band's plan, which walks by itself
            for (const std::vector<btg::Event>& events : { songOf("country", variant, -1, old),
                    songOf("country", variant, 6, [&](Json& track) { old(track); for (Json& bar : track["bars"]) { bar["chord"] = track["bars"][0]["chord"]; bar["change"] = track["bars"][0]["change"]; } }) }) {
                std::map<int, std::string> starts, ends; // the chord a bar starts and ends with
                for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord) { starts.try_emplace(e.bar, e.chordRoot + e.chordQuality); ends[e.bar] = e.chordRoot + e.chordQuality; }
                for (const btg::Event& e : events) if (e.art == "approach") ++(ends.at(e.bar) == starts.at(e.bar + 1) ? toSame : toOther);
            }
        }
        std::printf("bass approaches with half-bar chords: %d into the chord that sounds already, %d into another one\n", toSame, toOther);
        if (toSame > 0 || toOther == 0) { std::printf("FAIL: the bass walks into the next bar by the bar's first chord, not its last\n"); ++styleWrong; }
        int crushed = 0, wrong = 0; // the second chord on the first one's third, so that this tone is in both
        for (int variant = 1; variant <= 6; ++variant) {
            const std::vector<btg::Event> events = songOf("blues", variant, 4, [](Json& track) { track["voices"]["chords"] = Json::object({ { "id", "sample" }, { "variant", "epiano" } }); track["layers"]["chords"] = true; });
            std::map<std::pair<int, bool>, int> rootOf; // bar and half -> the root of the chord that sounds
            for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord) rootOf[{ e.bar, *e.beat > 0 }] = noteToPc(e.chordRoot);
            for (const btg::Event& e : events) if (e.art == "crush") { ++crushed; if ((e.midi + 1 - rootOf.at({ e.bar, *e.beat >= 2 - 1e-6 }) + 24) % 12 != 4) ++wrong; }
        }
        std::printf("e-piano's crushed thirds over half-bar chords: %d of %d not into the third\n", wrong, crushed);
        if (crushed == 0 || wrong > 0) { std::printf("FAIL: the e-piano crushes a tone that is not the third of the chord that sounds\n"); ++styleWrong; }
    } catch (const std::exception& e) { std::printf("FAIL: the check of the half-bar finds of 2026-12-23 threw: %s\n", e.what()); ++styleWrong; }
    // A chord with a diminished or augmented fifth: the guitar's low strokes (rock: root and fifth, blues: on the beat) take that fifth, as the bass does (found 2026-12-22)
    try {
        for (const char* style : { "rock", "blues" }) for (const char* quality : { "dim", "m7b5", "aug" }) {
            const int fifth = std::string(quality) == "aug" ? 8 : 6;
            int fifths = 0, pure = 0;
            for (int variant = 1; variant <= 4; ++variant) {
                SequenceStorage storage;
                btg::Session session(storage);
                session.apply(R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                session.apply(std::string(R"({"action":"setStyle","from":"start","style":")") + style + "\"}");
                Json track = Json::parse(session.track());
                for (Json& bar : track["bars"]) { bar["chord"]["quality"] = quality; bar.erase("change"); }
                std::map<int, int> rootOf;
                const std::vector<btg::Event> events = btg::buildEvents(btg::normalizeTrack(track.dump()));
                for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord) rootOf[e.bar] = noteToPc(e.chordRoot);
                for (const btg::Event& e : events) {
                    if (e.type != btg::Event::Type::note || e.layer != "chords") continue;
                    const int above = (e.midi - rootOf.at(e.bar) + 24) % 12;
                    if (above == fifth) ++fifths;
                    if (above == 7) ++pure;
                }
            }
            std::printf("%s, %s: %d fifths of the chord, %d pure ones\n", style, quality, fifths, pure);
            if (fifths == 0 || pure > 0) { std::printf("FAIL: the %s guitar plays the pure fifth over %s\n", style, quality); ++styleWrong; }
        }
    } catch (const std::exception& e) { std::printf("FAIL: the check of the altered fifths threw: %s\n", e.what()); ++styleWrong; }
    // Picked chords in the compound meters: the bass string falls on a beat (the patterns of eight ran against the bar's threes, found 2026-12-22)
    try {
        for (const char* meter : { "12/8", "6/8" }) {
            int beats = 0, between = 0;
            for (int variant = 1; variant <= 8; ++variant) {
                SequenceStorage storage;
                btg::Session session(storage);
                session.apply(R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                session.apply(R"({"action":"setStyle","from":"start","style":"psych"})");
                session.apply(std::string(R"({"action":"setMeter","meter":")") + meter + "\"}");
                std::map<int, std::map<int, std::vector<double>>> picked; // bar -> its picked tones and their beats; a bar the band stops in may end before its bass string
                for (const btg::Event& e : btg::buildEvents(session.track())) {
                    if (e.type != btg::Event::Type::note || e.layer != "chords" || e.strum) continue;
                    picked[e.bar][e.midi].push_back(*e.beat);
                }
                for (const auto& [bar, tones] : picked) if (tones.size() >= 4) for (const double beat : tones.begin()->second) ++(std::fabs(beat - std::round(beat)) < 1e-6 ? beats : between);
            }
            std::printf("picked chords in %s: the lowest tone %d times on a beat, %d times between\n", meter, beats, between);
            if (beats == 0 || between > 0) { std::printf("FAIL: the picked patterns run against the threes of %s\n", meter); ++styleWrong; }
        }
    } catch (const std::exception& e) { std::printf("FAIL: the check of the picked patterns threw: %s\n", e.what()); ++styleWrong; }
    // The finds of 2026-12-22 in the session and the profiles: what a resume and a loaded profile leave over from the open song, and what is lost on the way through a profile
    try {
        const auto check = [&](bool ok, const std::string& what) { if (!ok) { std::printf("FAIL: session finds: %s\n", what.c_str()); ++styleWrong; } };
        const auto act = [](btg::Session& s, const std::string& a) { return s.apply(a); };
        const auto stateOf = [](btg::Session& s) { return Json::parse(s.state()); };
        const auto trackOf = [&](btg::Session& s) { return stateOf(s).at("track"); };
        const char* REMEMBER = R"({"action":"rememberSession","bar":3,"at":1000})";
        const char* RESUME = R"({"action":"resume","playing":null})";
        const auto own = [](const Json& parts) { // a storage with one profile of these parts
            SequenceStorage storage;
            storage.files["profiles.json"] = Json::object({ { "version", 4 }, { "items", Json::array({ Json::object({ { "id", "p1" }, { "type", "profile" }, { "name", "mine" }, { "parts", parts } }) }) } }).dump();
            return storage;
        };
        const auto load = [&](btg::Session& s, const char* key) {
            act(s, std::string(R"({"action":"profileSelect","key":")") + key + "\"}");
            check(act(s, R"({"action":"loadProfile"})").profiles, std::string("the profile ") + key + " is not loaded");
        };
        { // session-2: a song without a form comes back without one; session-11: the first new roll of a resumed form is another one
            SequenceStorage storage;
            { btg::Session s(storage); act(s, R"({"action":"start","variant":7})"); act(s, R"({"action":"setFormTemplate","template":"off"})"); act(s, R"({"action":"setFormTarget","bars":32})"); act(s, REMEMBER);
              check(!trackOf(s).contains("form") && trackOf(s).at("length") == 32, "the form is not off"); }
            btg::Session next(storage);
            act(next, R"({"action":"start","variant":3})");
            check(trackOf(next).contains("form"), "the start has no form");
            act(next, RESUME);
            check(!trackOf(next).contains("form") && trackOf(next).at("length") == 32 && stateOf(next).at("formTarget") == 32, "a song without a form comes back with one");
            for (int variant = 1; variant <= 6; ++variant) {
                SequenceStorage kept;
                Json before;
                { btg::Session s(kept); act(s, R"({"action":"start","variant":)" + std::to_string(variant) + "}"); act(s, R"({"action":"rerollForm"})"); act(s, REMEMBER); before = trackOf(s).at("form"); }
                btg::Session again(kept);
                act(again, R"({"action":"start","variant":9})");
                act(again, RESUME);
                check(trackOf(again).at("form").at("sections") == before.at("sections"), "the form does not come back");
                act(again, R"({"action":"rerollForm"})");
                check(trackOf(again).at("form").at("sections") != before.at("sections"), "variant " + std::to_string(variant) + ": the first new roll after a resume changes nothing");
            }
        }
        { // session-7: a loaded bass voice stays over the next variants: nothing is left of the synth the open song's style had rolled
            int rolled = 0;
            for (int variant = 1; variant <= 12; ++variant) {
                SequenceStorage storage;
                Json saved;
                { btg::Session s(storage); act(s, R"({"action":"start","variant":2})"); act(s, R"({"action":"setStyle","from":"start","style":"rock"})"); act(s, REMEMBER); saved = Json::parse(storage.files.at("session.json")).at("parts"); }
                if (saved.at("sound").contains("synths")) saved["sound"].erase("synths"); // as a song that never had a synth
                storage.files = own(saved).files;
                storage.files["session.json"] = Json::object({ { "parts", saved }, { "bar", 0 }, { "at", 1 } }).dump();
                for (const bool resume : { false, true }) {
                    btg::Session s(storage);
                    act(s, R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                    act(s, R"({"action":"setStyle","from":"start","style":"funk"})");
                    const Json synths = stateOf(s).value("synths", Json::object());
                    if (!synths.contains("bass") || !synths.at("bass").value("auto", false)) continue;
                    ++rolled;
                    if (resume) act(s, RESUME); else load(s, "p1");
                    const Json bass = trackOf(s).at("voices").at("bass");
                    check(bass == saved.at("voices").at("voices").at("bass"), "the bass is not the profile's");
                    for (const char* flag : { "auto", "before", "hand" }) check(!stateOf(s).at("synths").at("bass").contains(flag), std::string("the open song's synth flag ") + flag + " outlives " + (resume ? "a resume" : "a loaded profile"));
                    act(s, R"({"action":"stepVariant","dir":1})");
                    const Json after = trackOf(s).at("voices").at("bass");
                    check(after == bass || after.at("id") == "modeld", "the next variant swaps the loaded bass: " + after.dump());
                }
            }
            check(rolled >= 4, "the funk songs rolled no synth bass: the check checks nothing");
        }
        { // a profile with the sound alone, saved while the style had rolled a synth, says nothing about the voice the next variant gives back
            int rolled = 0;
            for (int variant = 1; variant <= 12; ++variant) {
                SequenceStorage storage;
                btg::Session s(storage);
                act(s, R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                act(s, R"({"action":"setStyle","from":"start","style":"funk"})");
                if (trackOf(s).at("voices").at("bass").at("id") != "modeld") continue;
                ++rolled;
                act(s, R"({"action":"saveProfile","name":"K","folder":null,"parts":["sound"],"id":"k"})");
                act(s, R"({"action":"setStyle","from":"start","style":"rock"})");
                const Json bass = trackOf(s).at("voices").at("bass");
                load(s, "k");
                check(stateOf(s).at("synths").at("bass").contains("values"), "the profile does not bring the synth's values");
                act(s, R"({"action":"stepVariant","dir":1})");
                check(trackOf(s).at("voices").at("bass") == bass, "a profile's sound brings the voice of the song it was saved in: " + trackOf(s).at("voices").at("bass").dump());
            }
            check(rolled >= 2, "the funk songs rolled no synth bass: the check checks nothing");
        }
        { // session-9: "all voices" is a choice by hand, as each voice's own select is
            int rolled = 0;
            for (int variant = 1; variant <= 12; ++variant) {
                SequenceStorage storage;
                btg::Session s(storage);
                act(s, R"({"action":"start","variant":)" + std::to_string(variant) + "}");
                act(s, R"({"action":"setStyle","from":"start","style":"funk"})");
                if (trackOf(s).at("voices").at("bass").at("id") != "modeld") continue;
                ++rolled;
                act(s, R"({"action":"toggleAllVoices"})");
                const Json bass = trackOf(s).at("voices").at("bass");
                for (int k = 0; k < 6; ++k) { act(s, R"({"action":"stepVariant","dir":1})"); check(trackOf(s).at("voices").at("bass") == bass, "a variant takes back the bass all voices were set to"); }
            }
            check(rolled >= 2, "the funk songs rolled no synth bass: the check of all voices checks nothing");
        }
        // session-10: the copy of a factory profile sounds like it: the band, the chords' colour, the amps, the voices. Overwritten in one part it is a profile like any other
        for (const std::string id : { "poppunk", "blues", "funk", "psych", "reggae", "country", "rock" }) {
            SequenceStorage storage;
            Json loaded[2];
            for (const bool copy : { false, true }) {
                btg::Session s(storage);
                act(s, R"({"action":"start","variant":4})");
                act(s, R"({"action":"setStyle","from":"start","style":"dreamy"})");
                act(s, "{\"action\":\"profileSelect\",\"key\":\"factory:" + id + "\"}");
                if (copy) check(act(s, R"({"action":"copyFactory","name":"copy","id":"c1"})").profiles, "no copy of " + id);
                check(act(s, R"({"action":"loadProfile"})").profiles, id + " is not loaded");
                loaded[copy] = stateOf(s);
            }
            for (const char* field : { "track", "chordColor", "style", "amps", "synths", "scale" }) check(loaded[0].value(field, Json()) == loaded[1].value(field, Json()), "the copy of " + id + " differs in " + field);
        }
        {
            SequenceStorage storage;
            btg::Session s(storage);
            act(s, R"({"action":"start","variant":4})");
            act(s, R"({"action":"profileSelect","key":"factory:blues"})");
            act(s, R"({"action":"copyFactory","name":"copy","id":"c1"})");
            act(s, R"({"action":"setTimbre","group":"drums","field":"room","value":90})");
            const Json timbre = trackOf(s).at("timbre");
            act(s, R"({"action":"overwriteProfile","parts":["sound"]})");
            act(s, R"({"action":"setStyle","from":"start","style":"rock"})");
            act(s, R"({"action":"loadProfile"})");
            check(!timbre.empty() && trackOf(s).at("timbre") == timbre && stateOf(s).at("style") == "blues", "a copy overwritten in its sound loads the factory's");
        }
        { // session-12: a NAM profile's name as long as a file name can be keeps the amps in the profile and in the last session
            const std::string name(240, 'n'), id = "123456789012";
            SequenceStorage storage;
            {
                btg::Session s(storage);
                act(s, R"({"action":"start","variant":1})");
                act(s, R"({"action":"setStyle","from":"start","style":"rock"})");
                act(s, "{\"action\":\"setNamLibrary\",\"entries\":[{\"path\":\"a.nam\",\"id\":\"" + id + "\",\"name\":\"" + name + "\",\"group\":\"\",\"arch\":\"A2\",\"playable\":true}]}");
                act(s, "{\"action\":\"setAmpNam\",\"layer\":\"chords\",\"id\":\"" + id + "\"}");
                check(stateOf(s).at("amps").at("chords").value("namName", "") == name, "the long NAM profile is not chosen");
                act(s, REMEMBER);
            }
            btg::Session s(storage);
            act(s, R"({"action":"start","variant":1})");
            act(s, RESUME);
            check(stateOf(s).at("amps").at("chords").value("nam", "") == id, "a long NAM name loses the amps of the last session");
        }
        { // session-13: another meter from a profile without a tempo converts the tempo, as the meter's own control does
            SequenceStorage storage;
            Json harmony;
            { btg::Session s(storage); act(s, R"({"action":"start","variant":1})"); act(s, R"({"action":"setMeter","meter":"6/8"})"); act(s, REMEMBER); harmony = Json::parse(storage.files.at("session.json")).at("parts").at("harmony"); }
            SequenceStorage with = own(Json::object({ { "harmony", harmony } }));
            btg::Session s(with);
            act(s, R"({"action":"start","variant":2})");
            act(s, R"({"action":"setTempo","bpm":100,"from":"start"})");
            check(trackOf(s).at("bpm") == 100 && trackOf(s).at("meter")[1] == 4, "the song is not in 4/4 at 100");
            load(s, "p1");
            check(trackOf(s).at("meter")[1] == 8 && trackOf(s).at("bpm") == 67, "a harmony in 6/8 leaves the tempo at " + trackOf(s).at("bpm").dump());
        }
        { // session-4: nam.json or synth.json that cannot be read is named, and never written over
            struct Locked : SequenceStorage {
                std::string locked;
                std::optional<std::string> read(const std::string& name) override { if (name == locked) throw std::runtime_error("locked"); return SequenceStorage::read(name); }
            };
            for (const char* field : { "nam", "synth" }) {
                Locked storage;
                storage.locked = std::string(field) + ".json";
                storage.files["nam.json"] = R"({"profiles":[{"id":"5","tags":["clean"]}],"settings":{"quality":"full"}})";
                storage.files["synth.json"] = R"({"presets":[]})";
                const std::map<std::string, std::string> before = storage.files;
                btg::Session s(storage);
                act(s, R"({"action":"start","variant":3})");
                check(stateOf(s).at("storage").value(field, "") == "unreadable", std::string(field) + ".json is not named unreadable");
                act(s, R"({"action":"setNamSettings","probe":"mix","quality":"lite","auto":false})");
                check(Json::parse(s.derived()).at("namSettings").at("quality") == "lite", storage.locked + " is locked: a setting does not hold for the session");
                act(s, R"({"action":"setNamLibrary","entries":[{"path":"a.nam","id":"7","name":"A","group":"","arch":"WaveNet","playable":true}]})");
                act(s, R"({"action":"addNam","id":"7","layer":"chords","tags":["clean"]})");
                check(stateOf(s).at("amps").at("chords").value("nam", "") == "7", storage.locked + " is locked: an amp with its tags cannot be chosen");
                act(s, R"({"action":"setVoice","layer":"bass","id":"modeld","variant":"mono"})");
                act(s, R"({"action":"saveSynthPreset","layer":"bass","name":"mine"})");
                check(storage.files.at(storage.locked) == before.at(storage.locked), storage.locked + " is written over unread");
                check(storage.files != before, "the other file is not written: the check checks nothing");
            }
        }
    } catch (const std::exception& e) { std::printf("FAIL: the check of the session finds threw: %s\n", e.what()); ++styleWrong; }
    // The bass plays a chord's root where it starts (known since 2026-12-04, fixed 2026-12-20): every bar of the funk track, as funk, rock, dark rock,
    // shuffle and latin, gets a second chord a tritone off its own from beat 3; on the one and on beat 3 the bass sounds the root of the chord there.
    {
        try {
            std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
            const Json base = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            const char* roots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            int wrongOne = 0, ones = 0, wrongChange = 0, changes = 0;
            for (int kind = 0; kind < 5; ++kind)
                for (int seed = 1; seed <= 10; ++seed) {
                    Json track = base;
                    track["seed"] = seed;
                    if (kind >= 1) track["tags"]["rhythm"] = Json::array();
                    if (kind == 2) track["tags"]["mood"] = Json::array({ "dark" });
                    if (kind == 3) track["groove"] = "shuffle";
                    if (kind == 4) track["groove"] = "latin";
                    for (size_t i = 0; i < track["bars"].size(); ++i) {
                        const Json& c = track["bars"][i]["chord"];
                        const int r = (btg::detail::noteToPc(c.at("root").get<std::string>()) + 6) % 12;
                        track["bars"][i]["change"] = Json::object({ { "at", 2 }, { "chord", Json::object({ { "root", roots[r] }, { "quality", "maj" } }) } });
                    }
                    const std::vector<btg::Event> events = btg::buildEvents(btg::normalizeTrack(track.dump()));
                    std::map<std::pair<int, bool>, int> rootOf; // (bar, second chord) -> root, from the chord events
                    for (const btg::Event& e : events) if (e.type == btg::Event::Type::chord) rootOf[{ e.bar, *e.beat > 0 }] = btg::detail::noteToPc(e.chordRoot);
                    for (const btg::Event& e : events) {
                        if (e.type != btg::Event::Type::note || e.layer != "bass") continue;
                        const bool one = std::fabs(*e.beat) < 1e-6, change = std::fabs(*e.beat - 2) < 1e-6;
                        if (!one && !change) continue;
                        const auto found = rootOf.find({ e.bar, change });
                        if (found == rootOf.end()) continue;
                        const bool wrong = e.midi % 12 != found->second;
                        if (one) { ++ones; wrongOne += wrong; } else { ++changes; wrongChange += wrong; }
                    }
                }
            std::printf("bass roots: on the one %d of %d wrong, where a half-bar chord starts %d of %d wrong\n", wrongOne, ones, wrongChange, changes);
            if (ones == 0 || changes == 0 || wrongOne > 0 || wrongChange > 0) { std::printf("FAIL: the bass does not start a chord on its root\n"); ++styleWrong; }
        } catch (const std::exception& e) { std::printf("FAIL: the bass root check threw: %s\n", e.what()); ++styleWrong; }
    }
    // maj9 and the chord colour "jazz" (docs/superpowers/specs/2026-12-28-lofi-design.md, "Akkorde")
    try {
        const Chord c { "C", "maj9" };
        const auto wrong = [&](bool bad, const char* what) { if (bad) { std::printf("FAIL: maj9: %s\n", what); ++styleWrong; } };
        wrong(chordTones(c, 3) != std::vector<int> { 48, 52, 55, 59, 62 }, "its tones on C");
        wrong(guitarChord(c) != std::vector<int> { 48, 52, 59, 62, 67 }, "the guitar's shape on C");
        wrong(ownChordBass("maj9") != std::pair(7, 11), "the bass's fifth and seventh");
        const Json key { { "root", "C" }, { "mode", "major" } };
        std::string got;
        for (const auto& [root, base] : { std::pair("C", "maj"), std::pair("D", "min"), std::pair("F", "maj"), std::pair("G", "maj"), std::pair("B", "dim") })
            got += colorChord(Json { { "root", root }, { "quality", base } }, "jazz", key).at("quality").get<std::string>() + " ";
        wrong(got != "maj9 min9 maj9 dom9 m7b5 ", ("the colour jazz in C major: " + got).c_str());
        wrong(colorChord(Json { { "root", "C" }, { "quality", "maj9" } }, "sevenths", key).at("quality") != "maj7", "back to the colour sevenths");
        // every step of every mode: the seventh lies in the scale (on the VII of natural minor, G in A minor, that is the dominant's); the raised dominant of minor stands beside the scale
        for (const char* mode : { "major", "minor", "dorian", "phrygian", "lydian", "mixolydian" }) {
            const Json in { { "root", "A" }, { "mode", mode } }, steps = allowedChords(in);
            std::set<int> scale;
            const auto tones = [](const Json& c) { return chordTones(Chord { c.at("root").get<std::string>(), c.at("quality").get<std::string>() }, 3); };
            for (size_t i = 0; i < 7; ++i) for (const int tone : tones(steps.at(i))) scale.insert(tone % 12);
            for (const char* color : { "sevenths", "jazz" }) for (size_t i = 0; i < 7; ++i) {
                const Json c = colorChord(steps.at(i), color, in);
                wrong(!scale.contains(tones(c).at(3) % 12), ("the seventh of " + c.dump() + " in A " + mode + ", colour " + color).c_str());
            }
        }
        const auto onG = [](const char* color, const char* mode) { return colorChord(Json { { "root", "G" }, { "quality", "maj" } }, color, Json { { "root", "A" }, { "mode", mode } }).at("quality").get<std::string>(); };
        wrong(onG("sevenths", "minor") != "dom7" || onG("jazz", "minor") != "dom9", "the VII of minor is no dominant");
        wrong(onG("sevenths", "dorian") != "maj7" || onG("jazz", "dorian") != "maj9" || onG("extended", "minor") != "add9" || onG("groove", "minor") != "maj", "the VII elsewhere has changed");
        // "Jazz 7" was for a day the colour with the right VII beside "sevenths": a stored song or profile that has it gets the sevenths
        wrong(colorChord(Json { { "root", "C" }, { "quality", "maj" } }, "jazz7", key).at("quality") != "maj", "the colour jazz7 is still there");
        const Json stored = sanitizeParts(Json::object({ { "harmony", Json::object({ { "key", Json::object({ { "root", "A" }, { "mode", "minor" } }) }, { "meter", Json::array({ 4, 4 }) }, { "chordColor", "jazz7" },
            { "bars", Json::array({ Json::object({ { "chord", Json::object({ { "root", "A" }, { "quality", "min7" } }) }, { "beats", 4 } }) }) } }) } }));
        wrong(stored.at("skipped") != 0 || stored.at("parts").value("harmony", Json::object()).value("chordColor", "") != "sevenths", ("a stored jazz7 is read as " + stored.dump()).c_str());
    } catch (const std::exception& e) { std::printf("FAIL: the maj9 check threw: %s\n", e.what()); ++styleWrong; }
    std::printf("style: %d of 36 checks wrong\n", styleWrong);
    // Shapes of the rhythm guitar (docs/superpowers/specs/2026-12-10-gitarren-stimmfuehrung-design.md): generated on D, G, B, e from rules, each
    // the nearest to the shape before. "xx2210" is the fret per string from the low E, x muted.
    int shapesWrong = 0;
    try {
        const auto shape = [](const char* text) {
            Shape s {};
            for (size_t i = 0; i < 6; ++i) s[i] = text[i] == 'x' ? -1 : text[i] >= 'a' ? text[i] - 'a' + 10 : text[i] - '0';
            return s;
        };
        const auto text = [](const Shape& s) {
            std::string out;
            for (const int f : s) out += f < 0 ? 'x' : static_cast<char>(f < 10 ? '0' + f : 'a' + f - 10);
            return out;
        };
        const auto led = [&](const std::vector<Chord>& chords) {
            std::vector<std::string> out;
            std::optional<Shape> prev;
            for (const Chord& c : chords) {
                prev = nextShape(prev ? *prev : startShape(c), c);
                out.push_back(prev ? text(*prev) : "none");
                if (!prev) break;
            }
            return out;
        };
        const auto join = [](const std::vector<std::string>& list) { std::string out; for (const std::string& s : list) out += (out.empty() ? "" : " ") + s; return out; };
        // 1 and 2: the design's two progressions
        const std::vector<std::string> one = led({ { "A", "min" }, { "F", "maj" }, { "C", "maj" }, { "G", "maj" } });
        if (one != std::vector<std::string> { "xx2210", "xx3211", "xx2010", "xx0003" }) { std::printf("FAIL: shapes: Am F C G led as %s\n", join(one).c_str()); ++shapesWrong; }
        const std::vector<std::string> two = led({ { "E", "min7" }, { "A", "dom7" }, { "D", "maj7" }, { "B", "m7b5" } });
        if (two != std::vector<std::string> { "xx0000", "xx2020", "xx0222", "xx0231" }) { std::printf("FAIL: shapes: Em7 A7 Dmaj7 Bm7b5 led as %s\n", join(two).c_str()); ++shapesWrong; }
        // 3: every quality on every root from every position: a shape that passes and leaves E and A muted; none only for F5 and F#5
        int wrongShapes = 0;
        static const char* const ROOTS[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        for (const char* quality : { "maj", "min", "dim", "aug", "sus2", "sus4", "power", "dom7", "maj7", "min7", "m7b5", "dim7", "maj6", "min6", "add9", "dom9", "min9", "maj9" })
            for (const char* root : ROOTS)
                for (int p = 0; p <= 9; ++p) {
                    const Chord chord { root, quality };
                    const std::optional<Shape> s = nextShape(Shape { -1, -1, p, p, p, p }, chord);
                    const bool none = std::string(quality) == "power" && (std::string(root) == "F" || std::string(root) == "F#");
                    const bool ok = s ? !none && shapePasses(*s, chord) && (*s)[0] == -1 && (*s)[1] == -1 : none;
                    if (!ok && ++wrongShapes <= 5) std::printf("FAIL: shapes: %s%s from fret %d gives %s\n", root, quality, p, s ? text(*s).c_str() : "none");
                }
        if (wrongShapes) ++shapesWrong;
        // 4: the way: frets moved on D, G, B and twice those on e
        if (shapeWay(shape("xx2210"), shape("xx3211")) != 3) { std::printf("FAIL: shapes: the way from xx2210 to xx3211 is %d, not 3\n", shapeWay(shape("xx2210"), shape("xx3211"))); ++shapesWrong; }
        // 5: the rules, one shape each
        const Chord c { "C", "maj" };
        const bool rules = shapePasses(shape("xx2010"), c) && !shapePasses(shape("xxx010"), c) && !shapePasses(shape("xx2011"), c) && !shapePasses(shape("xx2018"), c)
                           && !shapePasses(Shape { -1, -1, 14, 12, 13, 12 }, c) && !shapePasses(shape("xx2010"), Chord { "C", "dom7" });
        if (!rules) { std::printf("FAIL: shapes: a rule lets through what it should not, or refuses xx2010 for C\n"); ++shapesWrong; }
        // 6: the full strike: the root on the A string, else on the E string, else none
        const bool tones = shapeTones(shape("xx2010"), c, true) == std::vector<int> { 48, 52, 55, 60, 64 } && shapeTones(shape("xx0003"), { "G", "maj" }, true) == std::vector<int> { 43, 50, 55, 59, 67 }
                           && shapeTones(shape("xx3211"), { "F", "maj" }, true) == std::vector<int> { 41, 53, 57, 60, 65 } && shapeTones(shape("xx0222"), { "D", "maj7" }, true) == std::vector<int> { 50, 57, 61, 66 }
                           && shapeTones(shape("xx2010"), c, false) == std::vector<int> { 52, 55, 60, 64 };
        if (!tones) { std::printf("FAIL: shapes: the tones of a shape are not the strings' (with the root below where it lies within the span)\n"); ++shapesWrong; }
    } catch (const std::exception& e) { std::printf("FAIL: the shapes check threw: %s\n", e.what()); ++shapesWrong; }
    std::printf("shapes: %d of 6 checks wrong\n", shapesWrong);
    // Led chords in the song: the chords' job "barre" (the default, as before) or "led"; led, a guitar that comps on the high strings strikes in every
    // bar the tones of one shape, made from the bar's before (shapes above). Elsewhere "led" changes nothing.
    int ledWrong = 0;
    try {
        std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
        const Json funk = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
        // 1: a track from before has the default
        if (Json::parse(btg::normalizeTrack(funk.dump())).at("jobs").value("chords", "") != "barre") { std::printf("FAIL: led: a track without jobs.chords does not get \"barre\"\n"); ++ledWrong; }
        // the three tag sets replace the track's tags; the chords play the guitar
        const auto trackOf = [&](const char* style, const char* job, const char* variant = "guitar") {
            Json t = funk;
            t["layers"]["chords"] = true;
            t["voices"]["chords"] = Json::object({ { "id", "sample" }, { "variant", variant } });
            t["jobs"]["chords"] = job;
            Json tags = Json::object();
            for (const char* category : { "drums", "bass", "synths", "rhythm", "mood", "development", "drumSound", "bassSound", "chordSound", "padSound" }) tags[category] = Json::array();
            if (std::string(style) == "funk") tags["rhythm"] = Json::array({ "funky" });
            else tags["rhythm"] = Json::array({ "straight" });
            if (std::string(style) == "ballad") tags["drums"] = Json::array({ "halftime" });
            t["tags"] = tags;
            return t;
        };
        const auto events = [](const Json& t) { return btg::buildEvents(btg::normalizeTrack(t.dump())); };
        const auto same = [](const std::vector<btg::Event>& a, const std::vector<btg::Event>& b) {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); ++i)
                if (a[i].layer != b[i].layer || a[i].t != b[i].t || a[i].midi != b[i].midi || a[i].vel != b[i].vel || a[i].dur != b[i].dur || a[i].art != b[i].art) return false;
            return true;
        };
        // 2: led changes what the guitar strikes in funk and in a ballad
        if (same(events(trackOf("funk", "led")), events(trackOf("funk", "barre")))) { std::printf("FAIL: led: funk sounds the same led and barre\n"); ++ledWrong; }
        if (same(events(trackOf("ballad", "led")), events(trackOf("ballad", "barre")))) { std::printf("FAIL: led: a ballad sounds the same led and barre\n"); ++ledWrong; }
        // 3: without effect in rock and with keys
        if (!same(events(trackOf("rock", "led")), events(trackOf("rock", "barre")))) { std::printf("FAIL: led: rock sounds other led than barre\n"); ++ledWrong; }
        if (!same(events(trackOf("funk", "led", "epiano")), events(trackOf("funk", "barre", "epiano")))) { std::printf("FAIL: led: keys sound other led than barre\n"); ++ledWrong; }
        // 4 to 6: replay the chord events: every note of the chords from a chord event on (to the next in its bar) is a tone of that chord's shape. The shape
        // comes from the one before; none at the start and after a bar without a note of the chords; a chord without a shape strikes chordVoicing
        // and the next starts anew.
        const auto oneShape = [&](const Json& t, bool withRoot, const char* name) {
            const std::vector<btg::Event> all = events(t);
            Track parsed; // what chordVoicing reads: the chords' voice and the tag funky
            parsed.voices["chords"] = { t.at("voices").at("chords").at("id").get<std::string>(), t.at("voices").at("chords").at("variant").get<std::string>() };
            parsed.tags = { { "rhythm", t.at("tags").at("rhythm").get<std::vector<std::string>>() } };
            struct At { int bar; double beat; Chord chord; };
            std::vector<At> chords;
            std::set<int> sounding;
            for (const btg::Event& e : all) {
                if (e.type == btg::Event::Type::chord) chords.push_back({ e.bar, *e.beat, { e.chordRoot, e.chordQuality } });
                if (e.type == btg::Event::Type::note && e.layer == "chords") sounding.insert(e.bar);
            }
            std::optional<Shape> prev;
            int outside = 0, checked = 0;
            for (size_t k = 0; k < chords.size(); ++k) {
                const At& at = chords[k];
                const std::optional<Shape> shape = nextShape(prev ? *prev : startShape(at.chord), at.chord);
                const std::vector<int> allowed = shape ? shapeTones(*shape, at.chord, withRoot) : chordVoicing(parsed, at.chord);
                prev = shape;
                const double until = k + 1 < chords.size() && chords[k + 1].bar == at.bar ? chords[k + 1].beat : 1e9;
                for (const btg::Event& e : all)
                    if (e.type == btg::Event::Type::note && e.layer == "chords" && e.bar == at.bar && *e.beat >= at.beat - 1e-9 && *e.beat < until - 1e-9) {
                        ++checked;
                        if (std::find(allowed.begin(), allowed.end(), e.midi) == allowed.end() && ++outside <= 3)
                            std::printf("FAIL: led: %s: bar %d beat %.2f strikes %d, not of the shape of %s%s\n", name, e.bar, *e.beat, e.midi, at.chord.root.c_str(), at.chord.quality.c_str());
                    }
                if (!sounding.count(at.bar) && (k + 1 == chords.size() || chords[k + 1].bar != at.bar)) prev.reset();
            }
            if (outside || checked == 0) { std::printf("FAIL: led: %s: %d of %d tones outside their shape\n", name, outside, checked); ++ledWrong; }
        };
        oneShape(trackOf("funk", "led"), false, "funk");
        oneShape(trackOf("ballad", "led"), true, "ballad");
        Json power = trackOf("ballad", "led");
        power["bars"][1]["chord"] = Json::object({ { "root", "F" }, { "quality", "power" } });
        oneShape(power, true, "ballad with F5");
        Json half = trackOf("ballad", "led");
        half["bars"][0]["change"] = Json::object({ { "at", 2 }, { "chord", Json::object({ { "root", "G" }, { "quality", "maj" } }) } });
        oneShape(half, true, "ballad with a half-bar chord");
        // 7 and 8: a profile from before the shapes (its jobs without chords) loads "barre" over a song that leads; one that names them brings its own
        std::ifstream partsFile(std::filesystem::path(argv[1]) / "applyParts.json");
        const Json frozen = Json::parse(std::string(std::istreambuf_iterator<char>(partsFile), std::istreambuf_iterator<char>()));
        Json session = frozen.at("cases").at(2).at("in").at("session");
        session["track"]["jobs"]["chords"] = "led";
        const Json before = Json::object({ { "voices", Json::object({ { "jobs", Json::object({ { "lead", "off" }, { "percussion", "mixed" } }) } }) } });
        const std::string loaded = applyParts(session, before).at("session").at("track").at("jobs").value("chords", "");
        if (loaded != "barre") { std::printf("FAIL: led: a profile without jobs.chords leaves the song at \"%s\", not \"barre\"\n", loaded.c_str()); ++ledWrong; }
        session["track"]["jobs"]["chords"] = "barre";
        const Json named = Json::object({ { "voices", Json::object({ { "jobs", Json::object({ { "chords", "led" }, { "lead", "off" }, { "percussion", "mixed" } }) } }) } });
        if (applyParts(session, named).at("session").at("track").at("jobs").value("chords", "") != "led") { std::printf("FAIL: led: a profile with jobs.chords \"led\" does not bring it\n"); ++ledWrong; }
    } catch (const std::exception& e) { std::printf("FAIL: the led check threw: %s\n", e.what()); ++ledWrong; }
    std::printf("led: %d of 10 checks wrong\n", ledWrong);
    // The fullness of the struck chords (docs/superpowers/specs/2026-12-12-akkordfuelle-design.md, 2026-12-13-fuelle-startwert-design.md): how many tones a stroke takes. 0.5 or missing: as
    // the style has it; to the left single tones and hardly a whole shape but on the one; to the right whole shapes. Only the strings change, not the strokes.
    int fullnessWrong = 0, fullnessChecks = 0;
    try {
        std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
        const Json funk = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
        const auto check = [&](bool ok, const std::string& what) { ++fullnessChecks; if (!ok) { std::printf("FAIL: fullness: %s\n", what.c_str()); ++fullnessWrong; } };
        const auto trackOf = [&](const char* style, double fullness, int seed = 3, const char* variant = "guitar") { // fullness below 0: the field is missing
            Json t = funk;
            t["seed"] = seed;
            t["ornaments"] = 0; // the articulations leave the strokes as the generator strikes them, but for funk's chucks (below)
            t["layers"]["chords"] = true;
            t["voices"]["chords"] = Json::object({ { "id", "sample" }, { "variant", variant } });
            t["jobs"]["chords"] = "barre";
            for (auto& [category, list] : t["tags"].items()) list = Json::array();
            const std::string s = style;
            t["tags"]["rhythm"] = Json::array({ s == "funk" ? "funky" : "straight" });
            if (s == "ballad") t["tags"]["drums"] = Json::array({ "halftime" });
            if (s == "rock") t["tags"]["drums"] = Json::array({ "driving" }); // with the driven eighths
            if (fullness >= 0) t["fullness"] = fullness;
            return t;
        };
        const auto events = [](const Json& t) { return btg::buildEvents(btg::normalizeTrack(t.dump())); };
        const auto same = [](const std::vector<btg::Event>& a, const std::vector<btg::Event>& b) {
            return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const btg::Event& x, const btg::Event& y) {
                return x.layer == y.layer && x.name == y.name && x.t == y.t && x.midi == y.midi && x.vel == y.vel && x.dur == y.dur && x.art == y.art; });
        };
        struct Stroke { int bar; double beat; std::vector<int> tones; }; // the notes of the chords with one time; a chuck (a muted stroke, always all strings) is none
        const auto strokes = [&](const Json& t) {
            std::map<double, Stroke> out;
            for (const btg::Event& e : events(t))
                if (e.type == btg::Event::Type::note && e.layer == "chords" && e.art != "chuck") { Stroke& s = out[e.t]; s.bar = e.bar; s.beat = *e.beat; s.tones.push_back(e.midi); }
            std::vector<Stroke> list;
            for (auto& [time, s] : out) { std::sort(s.tones.begin(), s.tones.end()); list.push_back(s); }
            return list;
        };
        const auto whole = [](const Stroke& s) { return s.tones.size() >= 4; }; // funk's shape has four strings, the others' five or six
        // 1: a number from 0 to 1
        check(btg::validateTrack(trackOf("funk", 1.5).dump()).find("badFullness") != std::string::npos, "1.5 is not refused with badFullness");
        check(btg::validateTrack(trackOf("funk", 0.3).dump()) == "[]" && Json::parse(btg::normalizeTrack(trackOf("funk", 0.3).dump())).value("fullness", -1.0) == 0.3, "0.3 is refused or lost");
        // 2: the middle is the sound of before
        for (const char* style : { "funk", "rock", "ballad" }) check(same(events(trackOf(style, -1)), events(trackOf(style, 0.5))), std::string(style) + ": 0.5 sounds other than without the field");
        // 3: every other layer and the places of the strokes stay
        for (const char* style : { "funk", "rock", "ballad" })
            for (const double k : { 0.0, 0.2, 1.0 }) {
                const auto parts = [&](const Json& t) {
                    std::pair<std::vector<btg::Event>, std::set<double>> out;
                    for (const btg::Event& e : events(t)) if (e.layer == "chords") out.second.insert(e.t); else out.first.push_back(e);
                    return out;
                };
                const auto before = parts(trackOf(style, 0.5)), after = parts(trackOf(style, k));
                check(same(before.first, after.first) && before.second == after.second, std::string(style) + ": another layer or a stroke's time moves with the fullness");
            }
        // 4: how often a stroke takes the whole shape or a single tone, over 40 songs: on the one 0.85 (right of the middle more), else funk's 0.15
        const double wantOne[] { 0.85, 0.85, 0.85, 0.925, 1 }, wantElse[] { 0, 0.075, 0.15, 0.575, 1 }, wantSingle[] { 0.6, 0.3, 0, 0, 0 };
        for (int i = 0; i < 5; ++i) {
            int ones = 0, onesWhole = 0, others = 0, othersWhole = 0, parts = 0, singles = 0;
            for (int seed = 1; seed <= 40; ++seed)
                for (const Stroke& s : strokes(trackOf("funk", i / 4.0, seed))) {
                    ++(s.beat == 0 ? ones : others);
                    if (whole(s)) ++(s.beat == 0 ? onesWhole : othersWhole);
                    else { ++parts; if (s.tones.size() == 1) ++singles; }
                }
            const auto near = [](int n, int of, double want) { return of == 0 || std::abs(static_cast<double>(n) / of - want) < (want == 0 || want == 1 ? 1e-9 : 0.06); };
            check(ones > 200 && others > 1000 && near(onesWhole, ones, wantOne[i]) && near(othersWhole, others, wantElse[i]) && near(singles, parts, wantSingle[i]),
                  "funk at " + std::to_string(i * 25) + " %: whole " + std::to_string(onesWhole) + " of " + std::to_string(ones) + " on the one, " + std::to_string(othersWhole) + " of "
                      + std::to_string(others) + " elsewhere, single " + std::to_string(singles) + " of " + std::to_string(parts));
        }
        // 5: which single tone: funk one of the shape's two highest, rock the root
        for (const char* job : { "barre", "led" }) {
            Json none = trackOf("funk", 0), full = trackOf("funk", 1);
            none["jobs"]["chords"] = full["jobs"]["chords"] = job;
            std::map<int, std::vector<int>> shape; // per bar, from the whole strokes
            for (const Stroke& s : strokes(full)) shape[s.bar] = s.tones;
            int wrong = 0, singles = 0;
            for (const Stroke& s : strokes(none))
                if (s.tones.size() == 1) { ++singles; const std::vector<int>& tones = shape[s.bar]; if (tones.size() < 2 || s.tones[0] < tones[tones.size() - 2] || s.tones[0] > tones.back()) ++wrong; }
            check(singles > 0 && wrong == 0, std::string("funk, ") + job + ": " + std::to_string(wrong) + " of " + std::to_string(singles) + " single tones are none of the shape's two highest");
        }
        {
            const int roots[] { 4, 2, 0, 2 }; // E D C D
            int wrong = 0, singles = 0;
            for (const Stroke& s : strokes(trackOf("rock", 0))) if (s.tones.size() == 1) { ++singles; if (s.tones[0] % 12 != roots[s.bar % 4]) ++wrong; }
            check(singles > 0 && wrong == 0, "rock: " + std::to_string(wrong) + " of " + std::to_string(singles) + " single tones are not the root");
        }
        // 6: a half-bar chord starts like the one, its single tones are its own
        {
            int starts = 0, elsewhere = 0, foreign = 0, singles = 0;
            for (int seed = 1; seed <= 20; ++seed) {
                Json t = trackOf("ballad", 0, seed);
                t["bars"][0]["change"] = Json::object({ { "at", 2 }, { "chord", Json::object({ { "root", "G" }, { "quality", "maj" } }) } });
                for (const Stroke& s : strokes(t)) {
                    const bool split = s.bar % 4 == 0, start = split && s.beat == 2;
                    if (whole(s)) { if (start) ++starts; else if (s.beat != 0) ++elsewhere; }
                    if (split && s.beat >= 2 && s.tones.size() == 1) { ++singles; const int pc = s.tones[0] % 12; if (pc != 7 && pc != 11 && pc != 2) ++foreign; }
                }
            }
            check(starts > 0 && elsewhere == 0 && singles > 0 && foreign == 0, "half-bar chord: " + std::to_string(starts) + " whole starts, " + std::to_string(elsewhere) + " whole elsewhere, "
                      + std::to_string(foreign) + " of " + std::to_string(singles) + " single tones foreign to it");
        }
        // 7: without effect in a picked pattern
        for (const double k : { 0.0, 1.0 })
            for (const char* variant : { "guitar", "epiano" }) {
                Json picked = trackOf("funk", k, 3, variant), middle = trackOf("funk", 0.5, 3, variant);
                picked["tags"]["synths"] = middle["tags"]["synths"] = Json::array({ "arpeggio" });
                check(same(events(picked), events(middle)), std::string(variant) + ": a picked pattern sounds other");
            }
        // 7b: every other voice of the chords (keys, organ, synths): the middle is the whole chord; to the left the third and the highest tone or a single
        // one, but on the one the whole chord; to the right more strokes with a tone doubled an octave up, at the end all
        for (const auto& [id, variant] : std::vector<std::pair<std::string, std::string>> { { "sample", "epiano" }, { "sample", "wurli" }, { "sample", "cp80" }, { "epiano", "rhodes" }, { "organ", "jazz" }, { "synth", "classic" }, { "string", "electric" } }) {
            const auto keysOf = [&](double k, int seed) { Json t = trackOf("funk", k, seed); t["voices"]["chords"] = Json::object({ { "id", id }, { "variant", variant } }); return t; };
            const double wantFull[] { 0, 0.5, 1, 1, 1 }, wantOne[] { 0.6, 0.3, 0, 0, 0 }, wantMore[] { 0, 0, 0, 0.5, 1 };
            for (int i = 0; i < 5; ++i) {
                int strokesAll = 0, more = 0, others = 0, full = 0, parts = 0, singles = 0, wrong = 0;
                for (int seed = 1; seed <= 30; ++seed) {
                    const std::vector<Stroke> middle = strokes(keysOf(0.5, seed)), now = strokes(keysOf(i / 4.0, seed));
                    if (middle.size() != now.size()) { ++wrong; continue; }
                    for (size_t n = 0; n < now.size(); ++n) {
                        const std::vector<int>&chord = middle[n].tones, &tones = now[n].tones;
                        ++strokesAll;
                        if (tones.size() > chord.size()) { // the whole chord and above it one of its tones, no semitone over its highest
                            ++more;
                            if (tones.size() != chord.size() + 1 || !std::equal(chord.begin(), chord.end(), tones.begin()) || tones.back() < chord.back() + 2 || std::find(chord.begin(), chord.end(), tones.back() - 12) == chord.end()) ++wrong;
                        } else if (!std::includes(chord.begin(), chord.end(), tones.begin(), tones.end())) ++wrong;
                        if (middle[n].beat == 0) { if (tones.size() < chord.size()) ++wrong; continue; }
                        ++others;
                        if (tones.size() >= chord.size()) ++full;
                        else { ++parts; if (tones.size() == 1) ++singles; else if (tones != std::vector<int> { chord[1], chord.back() }) ++wrong; }
                    }
                }
                const auto near = [](int n, int of, double want) { return of == 0 || std::abs(static_cast<double>(n) / of - want) < (want == 0 || want == 1 ? 1e-9 : 0.06); };
                check(wrong == 0 && others > 500 && near(full, others, wantFull[i]) && near(singles, parts, wantOne[i]) && near(more, strokesAll, wantMore[i]),
                      id + "/" + variant + " at " + std::to_string(i * 25) + " %: " + std::to_string(wrong) + " wrong, whole " + std::to_string(full) + " of " + std::to_string(others) + " off the one, single " + std::to_string(singles)
                          + " of " + std::to_string(parts) + ", doubled " + std::to_string(more) + " of " + std::to_string(strokesAll));
            }
        }
        // a power chord has two tones: to the left one of them, to the right the root doubled
        {
            Json t = trackOf("funk", 0, 3, "epiano");
            for (Json& bar : t["bars"]) bar["chord"] = Json::object({ { "root", "E" }, { "quality", "power" } });
            int single = 0, two = 0, wrong = 0;
            for (const Stroke& s : strokes(t)) if (s.beat != 0) { ++(s.tones.size() == 1 ? single : two); }
            t["fullness"] = 1;
            for (const Stroke& s : strokes(t)) if (s.tones.size() != 3 || s.tones[2] != s.tones[0] + 12) ++wrong;
            check(single > 0 && two == 0 && wrong == 0, "power chord on keys: " + std::to_string(two) + " of " + std::to_string(single + two) + " strokes off the one are whole, " + std::to_string(wrong) + " not doubled");
        }
        // 7c: derived().usesFullness: whether a part strikes its chords, with any voice
        {
            SequenceStorage storage;
            btg::Session session(storage);
            const auto act = [&](const Json& a) { session.apply(a.dump()); };
            const auto uses = [&] { const Json d = Json::parse(session.derived()); return d.contains("usesFullness") && d.at("usesFullness") == true; };
            act({ { "action", "start" }, { "variant", 17 } });
            for (const auto& [style, want] : std::vector<std::pair<std::string, bool>> { { "funk", true }, { "dreamy", true }, { "psych", true } }) { // psychedelic picks some parts and strikes others (variant 17)
                act({ { "action", "setStyle" }, { "style", style }, { "from", "start" } });
                check(uses() == want, style + ": usesFullness is not " + (want ? "true" : "false"));
            }
            const Json form = Json::parse(session.state()).at("track").value("form", Json());
            check(form.is_object(), "psych has no form");
            for (const auto& [attack, want] : std::vector<std::pair<std::string, bool>> { { "strum", true }, { "mix", false }, { "pick", false } }) {
                for (size_t p = 0; p < form.at("sections").size(); ++p) { act({ { "action", "selectPart" }, { "index", p } }); act({ { "action", "editPart" }, { "field", "attack" }, { "value", attack } }); }
                check(uses() == want, "every part with the attack " + attack + ": usesFullness is not " + (want ? "true" : "false"));
            }
        }
        // 8: the knob of the session
        {
            SequenceStorage storage;
            btg::Session session(storage);
            session.apply(R"({"action":"start","variant":3})");
            const auto shown = [&] { return Json::parse(session.derived()).at("rhythm").value("fullness", -1.0); };
            const double before = shown();
            const std::string key = btg::Session::replaceKey(R"({"action":"setRhythmKnob","knob":"fullness","value":20})"), lanesBefore = btg::laneKey(session.track());
            session.apply(R"({"action":"setRhythmKnob","knob":"fullness","value":20})");
            check(before == 0.15 && shown() == 0.2 && Json::parse(session.state()).at("track").value("fullness", -1.0) == 0.2 && key == "setRhythmKnob/fullness",
                  "setRhythmKnob: derived " + std::to_string(before) + ", then " + std::to_string(shown()) + ", replaceKey \"" + key + "\"");
            check(btg::laneKey(session.track()) != lanesBefore, "the lanes do not notice the knob");
        }
        // 9: a profile's rhythm part: a number sets it, null takes it out, so does a part without it (from before the knob: it played the middle); a wrong one is left out
        {
            std::ifstream partsFile(std::filesystem::path(argv[1]) / "applyParts.json");
            Json session = Json::parse(std::string(std::istreambuf_iterator<char>(partsFile), std::istreambuf_iterator<char>())).at("cases").at(2).at("in").at("session");
            const auto after = [&](const Json& rhythm) { return applyParts(session, Json::object({ { "rhythm", rhythm } })).at("session").at("track").value("fullness", -1.0); };
            const Json missing = captureParts(session, Json()).at("rhythm");
            session["track"]["fullness"] = 0.3;
            check(after(Json::object({ { "fullness", 0.2 } })) == 0.2 && after(Json::object({ { "fullness", nullptr } })) == -1 && after(Json::object({ { "complexity", 0.5 } })) == -1 &&
                  applyParts(session, Json::object({ { "tempo", Json::object({ { "bpm", 90 } }) } })).at("session").at("track").value("fullness", -1.0) == 0.3,
                  "a profile's fullness: a rhythm part must set, clear or (without the field) clear it, another part leave it");
            check(missing.contains("fullness") && missing.at("fullness").is_null() && captureParts(session, Json()).at("rhythm").value("fullness", -1.0) == 0.3, "captureParts does not write the fullness");
            const auto kept = [](double v) { return sanitizeParts(Json::object({ { "rhythm", Json::object({ { "fullness", v }, { "loose", 0.5 } }) } })).dump().find("fullness") != std::string::npos; };
            check(kept(0.2) && !kept(2), "sanitizeParts does not hold the fullness to 0 to 1");
        }
        // 10: the style's start value (design 2026-12-13-fuelle-startwert): a chosen style, a factory profile, its copy and the surprise bring it, over a value by hand
        {
            const std::map<std::string, double> starts { { "funk", 0.15 }, { "blues", 0.15 }, { "rock", 0.15 }, { "country", 0.3 } }; // the others: the middle, no field
            SequenceStorage storage;
            btg::Session session(storage);
            const auto act = [&](const Json& a) { session.apply(a.dump()); };
            const auto field = [&] { return Json::parse(session.state()).at("track").value("fullness", -1.0); };
            const auto startOf = [&](const std::string& style) { const auto at = starts.find(style); return at == starts.end() ? -1.0 : at->second; };
            act({ { "action", "start" }, { "variant", 3 } });
            check(field() == 0.15, "the first song (funk) starts at " + std::to_string(field()));
            const Json styles = Json::parse(btg::Session::tables()).at("STYLE_PRESETS");
            check(styles.size() == 14, "not the fourteen styles");
            for (const Json& p : styles) {
                const std::string id = p.at("id");
                act({ { "action", "setRhythmKnob" }, { "knob", "fullness" }, { "value", 80 } });
                act({ { "action", "setStyle" }, { "style", id }, { "from", "start" } });
                check(field() == startOf(id), id + " starts at " + std::to_string(field()));
                check(factoryParts(id).value("rhythm", Json::object()).value("fullness", -2.0) == (startOf(id) < 0 ? 0.5 : startOf(id)), id + ": the copy of the factory profile has no start value");
            }
            SequenceStorage fresh;
            btg::Session dice(fresh);
            dice.apply(R"({"action":"start","variant":3})");
            bool follows = true;
            for (int i = 0; i < 18; ++i) {
                dice.apply(Json({ { "action", "surprise" }, { "variant", 5 + i }, { "style", (i + 0.5) / 18 }, { "tempo", 0.5 }, { "scale", 0.5 }, { "root", 0.5 } }).dump());
                const Json now = Json::parse(dice.state());
                follows = follows && now.at("track").value("fullness", -1.0) == startOf(now.at("style"));
            }
            check(follows, "the surprise does not bring the rolled style's start value");
        }
    } catch (const std::exception& e) { std::printf("FAIL: the fullness check threw: %s\n", e.what()); ++fullnessWrong; }
    std::printf("fullness: %d of %d checks wrong\n", fullnessWrong, fullnessChecks);
    // The field band (docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md, 5; 2026-12-24-band-rock-design.md, 7; 2026-12-24-band-reggae-country-design.md, 6): which
    // songs play by the band's plan, and by which rules: 1 funk and blues, 2 rock too, 3 reggae and country too, 4 psychedelic and dreamy too (2026-12-24-band-keys-design.md, 9). A chosen style
    // and a new variant bring it, a song stored without it keeps its sound.
    int bandFieldWrong = 0, bandFieldChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++bandFieldChecks; if (!ok) { std::printf("FAIL: band field: %s\n", what.c_str()); ++bandFieldWrong; } };
        std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
        const Json funk = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
        // 1: 1 to 11 or nothing
        const auto refused = [&](const Json& value) { Json t = funk; t["band"] = value; return btg::validateTrack(t.dump()).find("badBand") != std::string::npos; };
        check(refused(12) && refused(0) && refused(1.5) && refused(true) && refused("1"), "a value that is not 1 to 11 is not refused with badBand");
        check(!refused(1) && !refused(2) && !refused(3) && !refused(4) && !refused(5) && !refused(6) && !refused(7) && !refused(8) && !refused(9) && !refused(10) && !refused(11) && !refused(nullptr) && btg::validateTrack(funk.dump()) == "[]", "1 to 11, null or no field is refused");
        const auto act = [](btg::Session& session, const Json& a) { session.apply(a.dump()); };
        const auto bandOf = [](const btg::Session& session) { return Json::parse(session.state()).at("track").value("band", 0); }; // 0: no field
        const auto style = [&](btg::Session& session, const char* id) { act(session, { { "action", "setStyle" }, { "style", id }, { "from", "start" } }); };
        // 2 and 3: the start state and the styles
        SequenceStorage storage;
        btg::Session session(storage);
        act(session, { { "action", "start" }, { "variant", 17 } });
        check(bandOf(session) == 5, "the first song (funk) has no band 5");
        const auto guitar = [](const btg::Session& of) { return Json::parse(of.state()).at("track").at("voices").at("chords").at("variant"); };
        for (const char* id : { "rock", "hardrock", "poppunk" }) { style(session, id); check(bandOf(session) == 2 && guitar(session) == "guitar", std::string(id) + " has no band 2 or no electric guitar"); }
        for (const char* id : { "reggae", "country" }) { style(session, id); check(bandOf(session) == 3, std::string(id) + " has no band 3"); }
        const auto rhythm = [](const btg::Session& of) { return Json::parse(of.state()).at("track").at("tags").value("rhythm", Json::array()); };
        check(rhythm(session).empty(), "country comes with a rhythm of its own: " + rhythm(session).dump());
        style(session, "reggae");
        check(guitar(session) == "guitar", "reggae has no electric guitar: " + guitar(session).dump());
        for (const char* id : { "dreamy", "psych" }) { style(session, id); check(bandOf(session) == 4, std::string(id) + " has no band 4"); }
        const auto parts = [](const btg::Session& of) { return captureParts(Json({ { "track", Json::parse(of.state()).at("track") }, { "style", "psych" } }), Json::array({ "rhythm" })); };
        for (const char* id : { "blues", "funk" }) { style(session, id); check(bandOf(session) == 5, std::string(id) + " has no band 5"); if (id == std::string("blues")) check(rhythm(session).empty(), "blues comes with a rhythm of its own: " + rhythm(session).dump()); }
        check(parts(session).at("rhythm").value("band", 0) == 5, "a rhythm part of a song with the field loses it");
        // 4 and 5: a song stored before the field comes back without it; only a new variant brings it (stepping there and back has to sound the same)
        act(session, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 7 } });
        SequenceStorage old = storage;
        int taken = 0;
        for (auto& [name, text] : old.files)
            for (size_t at; (at = text.find(",\"band\":5")) != std::string::npos; ++taken) text.erase(at, 9);
        check(taken > 0, "the stored session does not hold the field");
        btg::Session again(old);
        act(again, { { "action", "resume" }, { "playing", nullptr } });
        check(bandOf(again) == 0, "a resumed song from before the field has a band");
        check(!parts(again).at("rhythm").contains("band"), "a rhythm part of a song without the field has it");
        act(again, { { "action", "stepVariant" }, { "dir", 1 } });
        act(again, { { "action", "stepVariant" }, { "dir", -1 } });
        act(again, { { "action", "enterVariant" }, { "variant", 99 } });
        check(bandOf(again) == 0, "stepping or a typed variant brings a band");
        act(again, { { "action", "newVariant" }, { "variant", 100 } });
        check(bandOf(again) == 5, "a new variant in funk brings no band");
        // a psychedelic or dreamy song from before keeps its notes with another instrument; the tags that switch the rules 4 tell the engine and the lanes
        for (const char* id : { "psych", "dreamy" }) {
            SequenceStorage files;
            btg::Session song(files);
            act(song, { { "action", "start" }, { "variant", 17 } });
            style(song, id);
            act(song, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 7 } });
            int gone = 0;
            for (auto& [name, text] : files.files) for (const std::string field : { ",\"band\":4", ",\"keys\":1" }) for (size_t at; (at = text.find(field)) != std::string::npos; ++gone) text.erase(at, field.size());
            btg::Session before(files);
            act(before, { { "action", "resume" }, { "playing", nullptr } });
            act(before, { { "action", "setVoice" }, { "layer", "chords" }, { "id", "organ" }, { "variant", "jazz" } });
            const Json track = Json::parse(before.state()).at("track");
            check(gone >= 2 && !track.contains("band") && !track.contains("keys"), std::string(id) + ": another instrument brings an older song the plan");
            check(!before.derived().empty(), std::string(id) + ": an older song without the field has no derived()");
            act(before, { { "action", "newVariant" }, { "variant", 5 } });
            check(bandOf(before) == 4 && Json::parse(before.state()).at("track").value("keys", 0) == 1, std::string(id) + ": a new variant brings no plan");
            for (const auto& [category, tag] : { std::pair("mood", id == std::string("psych") ? "psychedelic" : "dreamy"), std::pair("mood", id == std::string("psych") ? "dreamy" : "psychedelic"), std::pair("rhythm", "funky"), std::pair("rhythm", "swing") }) {
                const std::string lanes = btg::laneKey(Json::parse(before.state()).at("track").dump());
                const auto notes = [&] { return btg::eventsJson(btg::buildSong(before.track()).events); };
                const std::string played = notes();
                const auto changes = before.apply(Json({ { "action", "toggleTag" }, { "category", category }, { "tag", tag } }).dump());
                // beside "dreamy", which goes first, the tag "psychedelic" changes no note and has nothing to tell
                const bool beside = id == std::string("dreamy") && tag == std::string("psychedelic");
                check(beside ? notes() == played : (changes.events || changes.restart) && btg::laneKey(Json::parse(before.state()).at("track").dump()) != lanes, std::string(id) + ": the tag " + tag + " tells nobody");
                act(before, { { "action", "toggleTag" }, { "category", category }, { "tag", tag } });
            }
        }
        // a hard rock song from before keeps its muted guitar when a new variant brings the plan
        {
            btg::Session hard(storage);
            act(hard, { { "action", "start" }, { "variant", 17 } });
            style(hard, "hardrock");
            act(hard, { { "action", "setVoice" }, { "layer", "chords" }, { "id", "sample" }, { "variant", "muted" } });
            act(hard, { { "action", "newVariant" }, { "variant", 6 } });
            check(bandOf(hard) == 2 && guitar(hard) == "muted", "a new variant in hard rock changes the guitar or brings no band: " + guitar(hard).dump());
        }
        // ... and so do reggae its muted guitar and country its tag straight
        {
            btg::Session reggae(storage), country(storage);
            for (btg::Session* song : { &reggae, &country }) act(*song, { { "action", "start" }, { "variant", 17 } });
            style(reggae, "reggae");
            act(reggae, { { "action", "setVoice" }, { "layer", "chords" }, { "id", "sample" }, { "variant", "muted" } });
            act(reggae, { { "action", "newVariant" }, { "variant", 6 } });
            check(bandOf(reggae) == 3 && guitar(reggae) == "muted", "a new variant in reggae changes the guitar or brings no band: " + guitar(reggae).dump());
            style(country, "country");
            act(country, { { "action", "toggleTag" }, { "category", "rhythm" }, { "tag", "straight" } });
            act(country, { { "action", "newVariant" }, { "variant", 6 } });
            check(bandOf(country) == 3 && rhythm(country) == Json::array({ "straight" }), "a new variant in country takes the tag straight or brings no band: " + rhythm(country).dump());
        }
        // a blues from before the rules 5: another instrument or tempo leaves its rules, a new variant brings them and keeps the tag swing
        {
            btg::Session old1(storage);
            act(old1, { { "action", "start" }, { "variant", 17 } });
            style(old1, "blues");
            act(old1, { { "action", "toggleTag" }, { "category", "rhythm" }, { "tag", "swing" } });
            act(old1, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 7 } });
            SequenceStorage files = storage;
            int changed = 0;
            for (auto& [name, text] : files.files) for (size_t at; (at = text.find(",\"band\":5")) != std::string::npos; ++changed) text[at + 8] = '1';
            btg::Session before(files);
            act(before, { { "action", "resume" }, { "playing", nullptr } });
            act(before, { { "action", "setVoice" }, { "layer", "chords" }, { "id", "organ" }, { "variant", "jazz" } });
            act(before, { { "action", "setTempo" }, { "bpm", 124 }, { "from", "play" } });
            check(changed > 0 && bandOf(before) == 1 && Json::parse(before.state()).at("track").at("bpm") == 124, "another instrument or tempo changes the rules of an older blues");
            act(before, { { "action", "newVariant" }, { "variant", 6 } });
            check(bandOf(before) == 5 && rhythm(before) == Json::array({ "swing" }), "a new variant in an older blues takes the tag swing or brings no rules 5: " + rhythm(before).dump());
        }
        // which style the rules 5 hear: blues by the tag swing, or by one of its two sounds while nothing speaks against it; it goes before country
        const auto heard = [&](int band, std::initializer_list<std::pair<const char*, const char*>> tags) {
            btg::detail::Track t;
            t.meter = "4/4";
            t.band = band;
            for (const auto& [category, tag] : tags) t.tags.push_back({ category, { tag } });
            return btg::detail::profileOf(t);
        };
        for (const auto& sound : { std::pair("chordSound", "mellow"), std::pair("bassSound", "round") }) {
            check(heard(5, { sound }) == "shuffle", std::string(sound.second) + " alone is no blues");
            check(heard(4, { sound }) == "rock", std::string(sound.second) + " changes the rules 4");
            for (const auto& against : { std::pair("drums", "driving"), std::pair("drums", "halftime"), std::pair("rhythm", "funky"), std::pair("mood", "dreamy"), std::pair("mood", "psychedelic") })
                check(heard(5, { sound, against }) == heard(4, { sound, against }) && heard(5, { sound, against }) != "shuffle", std::string(sound.second) + " with " + against.second + " is blues");
        }
        check(heard(5, { { "chordSound", "mellow" }, { "bassSound", "plucky" } }) == "shuffle" && heard(4, { { "chordSound", "mellow" }, { "bassSound", "plucky" } }) == "country", "blues does not go before country");
        for (const auto& beside : { std::pair("drums", "driving"), std::pair("rhythm", "funky"), std::pair("bassSound", "plucky") }) check(heard(5, { { "rhythm", "swing" }, beside }) == "shuffle", std::string("swing with ") + beside.second + " is no blues");
        // what the plan of the rules 5 reads tells the engine and the lanes
        {
            btg::Session blues(storage);
            act(blues, { { "action", "start" }, { "variant", 17 } });
            style(blues, "blues");
            const auto tells = [&](const Json& a) {
                const std::string lanes = btg::laneKey(Json::parse(blues.state()).at("track").dump());
                const auto changes = blues.apply(a.dump());
                return (changes.events || changes.restart) && btg::laneKey(Json::parse(blues.state()).at("track").dump()) != lanes;
            };
            const auto tag = [&](const char* category, const char* name) { return tells({ { "action", "toggleTag" }, { "category", category }, { "tag", name } }); };
            for (const auto& [category, name] : { std::pair("rhythm", "swing"), std::pair("rhythm", "straight"), std::pair("rhythm", "funky"), std::pair("drums", "driving") }) {
                check(tag(category, name), std::string("blues: the tag ") + name + " tells nobody");
                tag(category, name);
            }
            tag("chordSound", "mellow");
            check(tag("bassSound", "round") && tag("chordSound", "mellow"), "the last of the two blues sounds comes or goes and tells nobody");
            const auto bpm = [&](double to) { return tells({ { "action", "setTempo" }, { "bpm", to }, { "from", "play" } }); };
            bpm(100);
            check(!bpm(101), "a tempo that changes no cymbal draws the lanes anew");
            bpm(120);
            check(bpm(121), "the twelve-eight's cymbals thin out and nobody is told");
        }
        // the surprise rolls the tempo of these styles in the span their real songs play eighths in, the others' within ten percent as before
        for (const auto& [id, bpm] : std::map<std::string, std::vector<double>> { { "rock", { 105, 128, 150 } }, { "hardrock", { 105, 133, 160 } }, { "poppunk", { 145, 170, 195 } }, { "reggae", { 72, 88, 104 } }, { "country", { 95, 118, 140 } }, { "psych", { 96, 114, 132 } }, { "dreamy", { 70, 85, 100 } }, { "funk", { 92, 106, 120 } }, { "blues", { 70, 100, 130 } } }) {
            const double draws[] = { 0, 0.5, 0.999 };
            for (size_t i = 0; i < 3; ++i) {
                SequenceStorage fresh;
                btg::Session dice(fresh);
                act(dice, { { "action", "start" }, { "variant", 17 } });
                style(dice, id.c_str());
                act(dice, { { "action", "surprise" }, { "variant", 55 }, { "style", 0.1 }, { "tempo", draws[i] }, { "scale", 0.1 }, { "root", 0.1 } });
                const Json now = Json::parse(dice.state());
                check(now.at("style") == id && now.at("track").at("bpm") == bpm[i], id + ": the surprise's tempo is " + now.at("track").at("bpm").dump() + ", not " + std::to_string(bpm[i]));
            }
        }
        // "surprise" rolls a new variant too, also when the style was chosen on the start page and stays
        btg::Session surprised(old);
        style(surprised, "funk");
        act(surprised, { { "action", "resume" }, { "playing", nullptr } });
        const Json surprise { { "action", "surprise" }, { "variant", 55 }, { "style", 0.1 }, { "tempo", 0.5 }, { "scale", 0.1 }, { "root", 0.1 } };
        const int without = bandOf(surprised);
        act(surprised, surprise);
        const Json rolled = Json::parse(surprised.state());
        check(without == 0 && rolled.at("style") == "funk" && rolled.at("track").at("seed") == 55 && bandOf(surprised) == 5, "a surprise with a held style brings no band");
        btg::Session kept(storage);
        act(kept, { { "action", "resume" }, { "playing", nullptr } });
        check(bandOf(kept) == 5, "a resumed song loses its band");
        // 7: a profile's rhythm part
        std::ifstream partsFile(std::filesystem::path(argv[1]) / "applyParts.json");
        Json open = Json::parse(std::string(std::istreambuf_iterator<char>(partsFile), std::istreambuf_iterator<char>())).at("cases").at(2).at("in").at("session");
        open["track"]["band"] = 1;
        const auto loaded = [&](const Json& given) { return applyParts(open, given).at("session").at("track").value("band", 0); };
        // without a style part the song keeps its style, and with it the newer rules of the two
        const Json before = Json::object({ { "complexity", 0.5 } });
        check(loaded(Json::object({ { "rhythm", before } })) == 1, "a rhythm part from before the field takes the song's band away");
        const Json saved = Json::object({ { "style", "country" }, { "tags", factoryParts("country").at("style").at("tags") } });
        check(loaded(Json::object({ { "rhythm", before }, { "style", saved } })) == 0, "a style with a rhythm part from before the field does not sound as it was saved");
        open["track"]["band"] = 5;
        for (const int band : { 1, 2, 3, 4, 5 }) check(loaded(Json::object({ { "rhythm", Json::object({ { "band", band } }) } })) == 5, "a rhythm part takes a blues the rules 5 and leaves it " + std::to_string(band));
        check(loaded(Json::object({ { "rhythm", Json::object({ { "band", 1 } }) }, { "style", saved } })) == 1, "with a style part the rhythm part does not decide about the band");
        open["track"]["band"] = 1;
        check(loaded(Json::object({ { "rhythm", Json::object({ { "band", 1 } }) } })) == 1 && loaded(Json::object({ { "tempo", Json::object({ { "bpm", 90 } }) } })) == 1, "a part with the field, or another part, takes the band away");
        open["track"].erase("band");
        check(loaded(Json::object({ { "rhythm", Json::object({ { "band", 1 } }) } })) == 1, "a rhythm part does not bring its band");
        const auto rules = [](int band) { return Json::object({ { "rhythm", Json::object({ { "band", band } }) } }); };
        for (const int band : { 2, 3, 4, 5 }) check(loaded(rules(band)) == band && sanitizeParts(rules(band)).at("parts").at("rhythm").value("band", 0) == band, "a rhythm part does not keep the rules " + std::to_string(band));
        check(sanitizeParts(rules(12)).at("parts").dump().find("band") == std::string::npos, "a rhythm part keeps the rules 12");
        // the numbers from 6 on are synthwave, the ballad (7, 11), LoFi, Metal and Jazz themselves: they come with their style only, and its song keeps them
        for (const int style : { 6, 7, 8, 9, 10, 11 }) {
            const std::string number = std::to_string(style);
            check(sanitizeParts(rules(style)).at("parts").at("rhythm").value("band", 0) == style, "a rhythm part does not keep the rules " + number);
            check(loaded(rules(style)) == 0, "a rhythm part gives a song without a plan the rules " + number);
            for (const int band : { 1, 5, 6, 7, 8, 9, 10, 11 }) if (band != style) { open["track"]["band"] = band; check(loaded(rules(style)) == band, "a rhythm part gives a song with the rules " + std::to_string(band) + " the rules " + number); }
            open["track"]["band"] = style;
            for (const int band : { 1, 5, 6, 7, 8, 9, 10, 11 }) check(loaded(rules(band)) == style, "a rhythm part takes a song its rules " + number + " and leaves it " + std::to_string(band));
            open["track"].erase("band");
        }
        // a style part alone: a song with a plan takes the style's rules, else the page says country and the band plays rock's; one without keeps its notes
        const Json country = Json::object({ { "style", Json::object({ { "style", "country" }, { "tags", factoryParts("country").at("style").at("tags") } }) } });
        check(loaded(country) == 0, "a style part alone brings a song without a plan one");
        open["track"]["band"] = 2;
        check(loaded(country) == 3, "a style part alone leaves the song the rules of its old style");
        Json both = country;
        both["rhythm"] = Json::object({ { "band", 1 } });
        check(loaded(both) == 1, "with a rhythm part the style part decides about the band");
        // 8: the copies of the factory profiles
        for (const auto& [id, band] : std::map<std::string, int> { { "funk", 5 }, { "blues", 5 }, { "rock", 2 }, { "reggae", 3 }, { "psych", 4 }, { "dreamy", 4 }, { "synthwave", 6 }, { "ballad", 11 }, { "lofi", 8 }, { "metal", 9 }, { "jazz", 10 } })
            check(factoryParts(id).at("rhythm").value("band", 0) == band, "the factory profile " + id + " has the wrong band");
        // a ballad saved before the rules 11 keeps its own when it is loaded
        Json oldBallad = Json::object({ { "style", Json::object({ { "style", "ballad" }, { "tags", factoryParts("ballad").at("style").at("tags") } }) }, { "rhythm", Json::object({ { "band", 7 } }) } });
        check(loaded(oldBallad) == 7, "a profile of a ballad with the rules 7 does not keep them");
        // 9: the page draws the lanes anew
        Json with = funk;
        with["band"] = 1;
        check(btg::laneKey(with.dump()) != btg::laneKey(funk.dump()), "laneKey does not see the band");
    } catch (const std::exception& e) { std::printf("FAIL: the band field check threw: %s\n", e.what()); ++bandFieldWrong; }
    std::printf("band field: %d of %d checks wrong\n", bandFieldWrong, bandFieldChecks);
    // The field keys (docs/superpowers/specs/2026-12-24-band-keys-design.md, 6): e-piano, organ, synth and pad play in ways of their own (src/keys.h), only together with a band's
    // plan. A style and a new variant bring it as they bring `band`; besides, another voice for the chords does in a song with a band.
    int keysFieldWrong = 0, keysFieldChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++keysFieldChecks; if (!ok) { std::printf("FAIL: keys field: %s\n", what.c_str()); ++keysFieldWrong; } };
        std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
        const Json funk = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
        const auto refused = [&](const Json& value) { Json t = funk; t["keys"] = value; return btg::validateTrack(t.dump()).find("badKeys") != std::string::npos; };
        check(refused(0) && refused(2) && refused(true) && refused("1") && !refused(1) && !refused(nullptr), "keys takes 1 or nothing");
        const auto act = [](btg::Session& session, const Json& a) { return session.apply(a.dump()); };
        const auto keysOf = [](const btg::Session& session) { return Json::parse(session.state()).at("track").value("keys", 0); }; // 0: no field
        const auto style = [&](btg::Session& session, const char* id) { act(session, { { "action", "setStyle" }, { "style", id }, { "from", "start" } }); };
        const auto voice = [&](btg::Session& session, const char* layer, const char* id, const char* variant) { return act(session, { { "action", "setVoice" }, { "layer", layer }, { "id", id }, { "variant", variant } }); };
        SequenceStorage storage;
        btg::Session session(storage);
        act(session, { { "action", "start" }, { "variant", 17 } });
        check(keysOf(session) == 1, "the first song (funk) has no keys");
        for (const char* id : { "funk", "blues", "rock", "hardrock", "poppunk", "reggae", "country", "psych", "dreamy" }) { style(session, id); check(keysOf(session) == 1, std::string(id) + " has no keys"); }
        // songs stored before the field: with a band and without one
        style(session, "funk");
        act(session, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 7 } });
        const auto stored = [&](std::initializer_list<const char*> without) {
            SequenceStorage old = storage;
            for (const char* field : without) {
                int taken = 0;
                for (auto& [name, text] : old.files)
                    for (size_t at; (at = text.find(field)) != std::string::npos; ++taken) text.erase(at, std::string(field).size());
                check(taken > 0, std::string("the stored session does not hold ") + field);
            }
            return old;
        };
        const auto resumed = [&](SequenceStorage& old, const std::function<void(btg::Session&)>& then) {
            btg::Session again(old);
            act(again, { { "action", "resume" }, { "playing", nullptr } });
            check(keysOf(again) == 0, "a resumed song from before the field has keys");
            then(again);
            return keysOf(again);
        };
        SequenceStorage old = stored({ ",\"keys\":1" }), older = stored({ ",\"keys\":1", ",\"band\":5" });
        check(resumed(old, [&](btg::Session& s) {
            act(s, { { "action", "stepVariant" }, { "dir", 1 } });
            act(s, { { "action", "stepVariant" }, { "dir", -1 } });
            act(s, { { "action", "enterVariant" }, { "variant", 99 } });
            voice(s, "bass", "sample", "pick");
            voice(s, "pad", "sample", "warm");
        }) == 0, "stepping, a typed variant or another bass or pad brings keys");
        check(resumed(old, [&](btg::Session& s) { act(s, { { "action", "newVariant" }, { "variant", 100 } }); }) == 1, "a new variant in funk brings no keys");
        check(resumed(old, [&](btg::Session& s) { act(s, { { "action", "surprise" }, { "variant", 55 }, { "style", 0.1 }, { "tempo", 0.5 }, { "scale", 0.1 }, { "root", 0.1 } }); }) == 1, "a surprise brings no keys");
        for (const auto& [id, variant] : { std::pair("organ", "jazz"), std::pair("sample", "epiano"), std::pair("synth", "classic"), std::pair("sample", "guitar") })
            check(resumed(old, [&](btg::Session& s) { check(voice(s, "chords", id, variant).events, std::string(variant) + " for the chords asks for no events"); }) == 1, std::string(variant) + " for the chords brings no keys");
        check(resumed(old, [&](btg::Session& s) { act(s, { { "action", "toggleAllVoices" } }); }) == 1, "all voices changed bring no keys");
        check(resumed(older, [&](btg::Session& s) { voice(s, "chords", "organ", "jazz"); act(s, { { "action", "toggleAllVoices" } }); }) == 0, "another voice for the chords brings keys to a song without a band");
        // profiles: the field goes with the rhythm part; one that brings only another chord voice counts as choosing it
        std::ifstream partsFile(std::filesystem::path(argv[1]) / "applyParts.json");
        Json open = Json::parse(std::string(std::istreambuf_iterator<char>(partsFile), std::istreambuf_iterator<char>())).at("cases").at(2).at("in").at("session");
        open["track"]["band"] = 1;
        const auto loaded = [&](const Json& given) { return applyParts(open, given).at("session").at("track").value("keys", 0); };
        const auto rhythm = [](const Json& fields) { return Json::object({ { "rhythm", fields } }); };
        const auto voices = [&](const char* id, const char* variant) {
            Json all = completeVoices(open.at("track").at("voices"));
            all["chords"] = Json::object({ { "id", id }, { "variant", variant } });
            return Json::object({ { "voices", Json::object({ { "voices", all } }) } });
        };
        const Json now = completeVoices(open.at("track").at("voices")).at("chords");
        const std::string id = now.at("id"), variant = now.at("variant");
        check(loaded(voices(id.c_str(), variant.c_str())) == 0, "a profile with the voice the song has brings keys");
        const bool organ = id == "organ";
        check(loaded(voices(organ ? "synth" : "organ", organ ? "classic" : "jazz")) == 1, "a profile with another voice for the chords brings no keys");
        Json both = voices(organ ? "synth" : "organ", organ ? "classic" : "jazz");
        both["rhythm"] = Json::object({ { "band", 1 } });
        check(loaded(both) == 0, "a whole profile from before the field gets keys: it would not sound as it was saved");
        open["track"]["keys"] = 1;
        check(loaded(rhythm(Json::object({ { "band", 1 } }))) == 1, "a rhythm part from before the field takes the song's keys away");
        Json whole = rhythm(Json::object({ { "band", 1 } }));
        whole["style"] = Json::object({ { "style", "funk" }, { "tags", factoryParts("funk").at("style").at("tags") } });
        check(loaded(whole) == 0, "a style with a rhythm part from before the field leaves the song its keys");
        check(loaded(rhythm(Json::object({ { "band", 1 }, { "keys", 1 } }))) == 1 && loaded(Json::object({ { "tempo", Json::object({ { "bpm", 90 } }) } })) == 1, "a part with the field, or another part, takes the keys away");
        check(captureParts(open, Json::array({ "rhythm" })).at("rhythm").value("keys", 0) == 1, "a rhythm part of a song with the field loses it");
        const Json given = rhythm(Json::object({ { "band", 1 }, { "keys", 2 } }));
        check(!sanitizeParts(given).at("parts").at("rhythm").contains("keys"), "a rhythm part keeps the keys 2");
        for (const auto& [factory, keys] : std::map<std::string, int> { { "funk", 1 }, { "country", 1 }, { "psych", 1 } }) check(factoryParts(factory).at("rhythm").value("keys", 0) == keys, "the factory profile " + factory + " has the wrong keys");
        Json with = funk;
        with["keys"] = 1;
        check(btg::laneKey(with.dump()) != btg::laneKey(funk.dump()), "laneKey does not see the keys");
    } catch (const std::exception& e) { std::printf("FAIL: the keys field check threw: %s\n", e.what()); ++keysFieldWrong; }
    std::printf("keys field: %d of %d checks wrong\n", keysFieldWrong, keysFieldChecks);
    // The doubled guitar (docs/superpowers/plans/2026-12-28-metal.md, Task 2): amps.chords.double, absent while the guitar is a single one, reaches the player as
    // amp/chords double 1 (with the amp off, too); the chords' pan stands in the middle meanwhile, unless a hand put it somewhere else.
    int doubleWrong = 0, doubleChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++doubleChecks; if (!ok) { std::printf("FAIL: double: %s\n", what.c_str()); ++doubleWrong; } };
        SequenceStorage storage;
        btg::Session session(storage);
        const auto act = [&](const Json& a) { return session.apply(a.dump()); };
        const auto state = [&] { return Json::parse(session.state()); };
        const auto played = [&] { const Json t = Json::parse(session.tuning()); const Json* a = btg::detail::member(t, "amp/chords"); return a != nullptr ? a->value("double", 0.0) : 0.0; };
        const auto pan = [&] { return state().at("pan").at("chords").get<double>(); };
        const auto stored = [&] { return storage.files.count("mix.json") ? Json::parse(storage.files.at("mix.json")).at("pan").at("chords").get<double>() : -9.0; };
        const auto twice = [&](Json on) { return act({ { "action", "setAmpDouble" }, { "layer", "chords" }, { "double", std::move(on) } }); };
        const auto voice = [&](const char* id, const char* variant) { return act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", id }, { "variant", variant } }); };
        act({ { "action", "start" }, { "variant", 2 } });
        voice("sample", "guitar");
        const Json single = state();
        const std::string notes = session.track(), tuning = session.tuning();
        check(pan() == 0.3 && played() == 0 && !single.at("amps").at("chords").contains("double"), "a song begins with a doubled guitar");
        const auto on = twice(true);
        check(on.sound && on.mix && !on.events && state().at("amps").at("chords").at("double") == true && played() == 1, "switching on does not reach the state, the player or the mixer");
        check(session.track() == notes, "the doubled guitar changes the notes");
        check(pan() == 0, "the doubled guitar does not stand in the middle");
        twice(false);
        check(state() == single && session.tuning() == tuning, "switching off does not leave the song as it was");
        act({ { "action", "undo" } });
        check(played() == 1 && pan() == 0, "undo does not bring the doubled guitar back, one step at a time");
        act({ { "action", "undo" } });
        check(played() == 0 && pan() == 0.3 && !state().at("amps").at("chords").contains("double"), "a second undo does not give the single guitar");
        act({ { "action", "redo" } });
        check(played() == 1 && pan() == 0, "redo does not bring it back");
        // refused: another layer, no value, no yes or no
        for (const Json& bad : { Json({ { "action", "setAmpDouble" }, { "layer", "bass" }, { "double", true } }), Json({ { "action", "setAmpDouble" }, { "layer", "chords" } }),
                                 Json({ { "action", "setAmpDouble" }, { "layer", "chords" }, { "double", 1 } }) }) {
            const Json before = state();
            check(!act(bad).sound && state() == before, "taken: " + bad.dump());
        }
        // with the amp off, with another preset and with a profile of the hand's
        act({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "off" } });
        check(played() == 1 && !Json::parse(session.tuning()).at("amp/chords").contains("preset"), "the amp switched off takes the second guitar away");
        act({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "crunch" } });
        check(played() == 1 && Json::parse(session.tuning()).at("amp/chords").value("preset", -1.0) >= 0, "another amp takes the second guitar away");
        // a piano and back: the choice stays, the switch rests, the piano has its own place
        voice("sample", "epiano");
        check(state().at("amps").at("chords").value("double", false) && pan() == 0.3, "a piano loses the guitar's choice, or stands in the middle");
        const Json atPiano = state();
        check(!twice(false).sound && state() == atPiano, "the switch works on a piano");
        voice("sample", "funk");
        check(played() == 1 && pan() == 0, "back on a guitar it is a single one");
        // the hand's place stays, whichever way the switch goes; what is stored is the place of a single guitar
        check(stored() == 0.3 || stored() == -9, "the mixer stores the doubled guitar's place");
        act({ { "action", "setLevel" }, { "channel", "bass" }, { "value", 80 } });
        check(stored() == 0.3, "a level stores the doubled guitar's place");
        act({ { "action", "setPan" }, { "layer", "chords" }, { "value", -40 } });
        twice(false);
        check(pan() == -0.4, "switching off moves the pan the hand set");
        twice(true);
        check(pan() == -0.4 && stored() == -0.4, "switching on moves the pan the hand set, or it is not stored");
        // a new style plays its own guitar
        act({ { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
        check(!state().at("amps").at("chords").contains("double") && played() == 0, "another style keeps the doubled guitar");
        // profiles: a sound with the field loads, one with it on the bass or with a number does not
        check(btg::detail::validAmps(Json::parse(R"({"chords":{"preset":"highgain","double":true}})")), "a profile with a doubled guitar is not valid");
        check(!btg::detail::validAmps(Json::parse(R"({"bass":{"double":true}})")) && !btg::detail::validAmps(Json::parse(R"({"chords":{"double":1}})")), "a doubled bass or a number is valid");
    } catch (const std::exception& e) { std::printf("FAIL: the double check threw: %s\n", e.what()); ++doubleWrong; }
    std::printf("double: %d of %d checks wrong\n", doubleWrong, doubleChecks);
    // NAM profiles in the session (docs/superpowers/specs/2026-12-18-nam-sammlung-design.md): the shell hands the collection's entries (setNamLibrary, held, not
    // stored); addNam chooses one of its playable entries for a layer and keeps its origin in nam.json (once: an origin stays); setAmp chooses a preset again,
    // setAmpNam the profile, on any layer; a chosen profile the collection no longer has stays chosen and is named in derived().ampMissing (the engine plays the
    // preset then); namWithTone finds a profile by its TONE3000 tone.
    // the sessions here and in the synth checks start on variant 2: Funk rolls a synth bass on variant 1 (the style's synth, Task 6 of
    // docs/superpowers/plans/2026-12-20-synth-model-d.md), and these checks need the sampled bass and its amp
    int namWrong = 0, namChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++namChecks; if (!ok) { std::printf("FAIL: nam: %s\n", what.c_str()); ++namWrong; } };
        std::ifstream file(std::filesystem::path(BTG_NAM_EXAMPLES) / "A2.nam", std::ios::binary);
        const std::string a2((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        const std::string id = std::to_string(btg::detail::namModelId(a2));
        SequenceStorage storage;
        btg::Session session(storage);
        const auto act = [&](const Json& a) { return session.apply(a.dump()); };
        const auto state = [&] { return Json::parse(session.state()); };
        const auto derived = [&] { return Json::parse(session.derived()); };
        const auto tuningNam = [&](const char* layer) { const Json t = Json::parse(session.tuning()); const Json* a = btg::detail::member(t, std::string("amp/") + layer); return a ? a->value("nam", -1.0) : -1.0; };
        const Json a2Entry = { { "path", "Bass/A2 Beispiel.nam" }, { "id", id }, { "name", "A2 Beispiel" }, { "group", "Bass" }, { "arch", "SlimmableContainer" }, { "playable", true } };
        const Json broken = { { "path", "kaputt.nam" }, { "id", "42" }, { "name", "kaputt" }, { "group", "" }, { "arch", "" }, { "playable", false } };
        const Json origin = { { "source", "tone3000" }, { "toneId", "124356" }, { "creator", "AmalgamAudio" }, { "license", "t3k" } };
        act({ { "action", "start" }, { "variant", 2 } });
        const auto listed = act({ { "action", "setNamLibrary" }, { "entries", Json::array({ broken, a2Entry }) } });
        check(listed.sound && derived().at("nam").size() == 2 && derived().at("nam")[1].value("group", "") == "Bass" && derived().at("nam")[0].value("playable", true) == false,
              "setNamLibrary does not list the entries, or says nothing to the player");
        check(storage.files.count("nam.json") == 0, "setNamLibrary writes");
        act({ { "action", "addNam" }, { "id", "42" }, { "layer", "chords" } });
        check(!state().at("amps").at("chords").contains("nam"), "addNam chooses a profile that does not play");
        const auto added = act({ { "action", "addNam" }, { "id", id }, { "layer", "bass" }, { "origin", origin } });
        check(added.sound && state().at("amps").at("bass").value("nam", "") == id && state().at("amps").at("bass").value("namName", "") == "A2 Beispiel", "addNam does not choose the profile for the layer");
        // nam.json: { profiles: [{ id, origin?, tags? }], settings }
        const auto profilesOf = [&] { return storage.files.count("nam.json") ? Json::parse(storage.files.at("nam.json")).at("profiles") : Json::array(); };
        const Json index = profilesOf();
        check(index.size() == 1 && index[0].value("id", "") == id && index[0].at("origin").value("toneId", "") == "124356" && !index[0].contains("name"), "nam.json does not keep the origin");
        act({ { "action", "addNam" }, { "id", id }, { "origin", { { "source", "tone3000" }, { "toneId", "9" } } } });
        check(profilesOf()[0].at("origin").value("toneId", "") == "124356", "a second origin replaces the first");
        check(derived().at("nam")[1].at("origin").value("creator", "") == "AmalgamAudio" && session.namWithTone("124356") == id && session.namWithTone("9").empty(), "the origin is not in derived(), or namWithTone");
        check(tuningNam("bass") == static_cast<double>(btg::detail::namModelId(a2)), "the tuning does not name the model");
        act({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "clean" } });
        check(!state().at("amps").at("chords").contains("nam") && tuningNam("chords") < 0, "setAmp keeps the profile");
        check(act({ { "action", "setAmpNam" }, { "layer", "chords" }, { "id", "42" } }).sound == false && !state().at("amps").at("chords").contains("nam"), "setAmpNam takes a profile that does not play");
        act({ { "action", "setAmpNam" }, { "layer", "chords" }, { "id", id } });
        check(state().at("amps").at("chords").value("nam", "") == id, "setAmpNam does not choose a profile loaded for the bass on the chords");
        // the EQ's bass and mid (tone is the treble) and the full size
        act({ { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "bass" }, { "value", 75 } });
        act({ { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "mid" }, { "value", 25 } });
        act({ { "action", "setAmpQuality" }, { "layer", "chords" }, { "full", true } });
        {
            const Json t = Json::parse(session.tuning()).at("amp/chords"), a = state().at("amps").at("chords");
            check(a.value("bass", 0.0) == 0.75 && a.value("mid", 0.0) == 0.25 && a.value("full", false) && t.value("bass", 0.0) == 6 && t.value("mid", 0.0) == -6 && t.value("full", 0.0) == 1,
                  "bass, mid or the full size do not reach the state or the tuning");
            act({ { "action", "setAmpQuality" }, { "layer", "chords" }, { "full", false } });
            check(state().at("amps").at("chords").value("full", true) == false && !Json::parse(session.tuning()).at("amp/chords").contains("full"), "Lite again keeps full");
        }
        // gone from the collection (deleted, another folder): the choice stays, ampMissing names it with the name the song kept, the player hears of it
        const auto gone = act({ { "action", "setNamLibrary" }, { "entries", Json::array({ broken }) } });
        check(gone.sound && derived().at("ampMissing").at("bass").value("name", "") == "A2 Beispiel" && state().at("amps").at("bass").value("nam", "") == id && session.namWithTone("124356").empty(),
              "a profile gone from the collection is not named missing, or the choice is lost");
        check(act({ { "action", "setNamLibrary" }, { "entries", Json::array({ broken }) } }).sound == false, "the same collection again says something to the player");
        act({ { "action", "setNamLibrary" }, { "entries", Json::array({ broken, a2Entry }) } });
        check(derived().at("ampMissing").at("bass").is_null(), "a profile back in the collection is still missing");
        // invalid lists change nothing
        for (const Json& bad : { Json("x"), Json::array({ { { "path", "a.nam" }, { "id", "1a" }, { "name", "a" }, { "group", "" }, { "arch", "" }, { "playable", true } } }),
                                 Json::array({ { { "path", "a.nam" }, { "id", "1" }, { "name", "a" }, { "group", "" }, { "arch", "" } } }) })
            act({ { "action", "setNamLibrary" }, { "entries", bad } });
        check(derived().at("nam").size() == 2, "an invalid list is taken");
        Json many = Json::array();
        for (int n = 0; n < 5001; ++n) many.push_back({ { "path", std::to_string(n) + ".nam" }, { "id", std::to_string(n) }, { "name", "n" }, { "group", "" }, { "arch", "" }, { "playable", true } });
        act({ { "action", "setNamLibrary" }, { "entries", many } });
        check(derived().at("nam").size() == 2, "5001 entries are taken");
        // nam.json of before (entries with name, kind and arch; damaged ones): only id and origin count
        SequenceStorage old;
        old.files["nam.json"] = R"([1, {"id": 2}, {"id": "5", "name": "ok", "kind": "guitar", "origin": {"source": "tone3000", "toneId": "77"}}, null])";
        btg::Session fromOld(old);
        fromOld.apply(R"({"action":"start","variant":2})");
        fromOld.apply(Json({ { "action", "setNamLibrary" }, { "entries", Json::array({ { { "path", "ok.nam" }, { "id", "5" }, { "name", "ok" }, { "group", "" }, { "arch", "WaveNet" }, { "playable", true } } }) } }).dump());
        check(!fromOld.derived().empty() && fromOld.namWithTone("77") == "5", "an older nam.json loses its origin or breaks derived()");
        // a write that fails: nothing is taken
        SequenceStorage failing;
        failing.failName = "nam.json";
        btg::Session withFailing(failing);
        withFailing.apply(R"({"action":"start","variant":2})");
        withFailing.apply(Json({ { "action", "setNamLibrary" }, { "entries", Json::array({ a2Entry }) } }).dump());
        withFailing.apply(Json({ { "action", "addNam" }, { "id", id }, { "layer", "chords" }, { "origin", origin } }).dump());
        check(!Json::parse(withFailing.state()).at("amps").at("chords").contains("nam") && withFailing.namWithTone("124356").empty(), "a failed write of nam.json is taken");
        // sound tags (docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md): per id, known ones only, in the list's order, kept across a new path
        act({ { "action", "setNamTags" }, { "id", id }, { "tags", Json::array({ "crunch", "clean", "clean", "foo" }) } });
        const auto tagsOf = [&](const std::string& which) { const Json d = derived(); for (const Json& e : d.at("nam")) if (e.value("id", "") == which) return e.value("tags", Json::array()); return Json(); };
        check(tagsOf(id) == Json::array({ "clean", "crunch" }) && tagsOf("42") == Json::array(), "setNamTags keeps unknown or doubled tags, or loses the order");
        check(profilesOf()[0].at("tags") == Json::array({ "clean", "crunch" }) && profilesOf()[0].at("origin").value("toneId", "") == "124356", "nam.json does not keep tags and origin together");
        Json moved = a2Entry;
        moved["path"] = "Clean/A2 Beispiel.nam";
        act({ { "action", "setNamLibrary" }, { "entries", Json::array({ broken, moved }) } });
        check(tagsOf(id) == Json::array({ "clean", "crunch" }), "tags are lost when the file moves");
        act({ { "action", "addNam" }, { "id", id }, { "tags", Json::array({ "drive" }) } });
        check(tagsOf(id) == Json::array({ "clean", "crunch" }), "a proposal replaces tags the profile has");
        act({ { "action", "setNamTags" }, { "id", id }, { "tags", Json::array() } });
        act({ { "action", "addNam" }, { "id", id }, { "tags", Json::array({ "drive", "x" }) } });
        check(tagsOf(id) == Json::array({ "drive" }), "a proposal is not taken by a profile without tags");
        check(act({ { "action", "setNamTags" }, { "id", "77777" }, { "tags", Json::array({ "clean" }) } }).profiles == false && tagsOf("77777").is_null(), "setNamTags takes an id the collection does not know");
        // the app-wide settings: defaults, a change, invalid values
        check(derived().at("namSettings") == Json({ { "quality", "lite" }, { "auto", true }, { "probe", "mix" } }), "the settings' defaults");
        act({ { "action", "setNamSettings" }, { "quality", "full" } });
        check(derived().at("namSettings").value("quality", "") == "full" && derived().at("namSettings").value("auto", false) == true, "setNamSettings changes another field, or not its own");
        check(Json::parse(storage.files.at("nam.json")).at("settings").value("quality", "") == "full", "the settings are not stored");
        act({ { "action", "setNamSettings" }, { "quality", "max" } });
        act({ { "action", "setNamSettings" }, { "probe", "x" } });
        act({ { "action", "setNamSettings" }, { "auto", "yes" } });
        check(derived().at("namSettings") == Json({ { "quality", "full" }, { "auto", true }, { "probe", "mix" } }), "an invalid setting is taken");
        act({ { "action", "setNamSettings" }, { "auto", false }, { "probe", "riff" } });
        check(derived().at("namSettings") == Json({ { "quality", "full" }, { "auto", false }, { "probe", "riff" } }), "two settings at once");
        // a new session reads them back; an old list keeps its origin and gets the new form at the next write; a damaged one breaks nothing
        btg::Session again(storage);
        again.apply(R"({"action":"start","variant":2})");
        check(Json::parse(again.derived()).at("namSettings").value("probe", "") == "riff", "the settings are not read back");
        SequenceStorage asList;
        asList.files["nam.json"] = R"([{"id": "5", "name": "ok", "kind": "guitar", "origin": {"source": "tone3000", "toneId": "77"}}])";
        btg::Session fromList(asList);
        fromList.apply(R"({"action":"start","variant":2})");
        fromList.apply(Json({ { "action", "setNamLibrary" }, { "entries", Json::array({ { { "path", "ok.nam" }, { "id", "5" }, { "name", "ok" }, { "group", "" }, { "arch", "WaveNet" }, { "playable", true } } }) } }).dump());
        fromList.apply(Json({ { "action", "setNamTags" }, { "id", "5" }, { "tags", Json::array({ "warm" }) } }).dump());
        const Json written = Json::parse(asList.files.at("nam.json"));
        check(written.is_object() && written.at("profiles")[0].at("origin").value("toneId", "") == "77" && written.at("profiles")[0].at("tags") == Json::array({ "warm" }), "an old list loses its origin, or the new form is not written");
        SequenceStorage damaged;
        damaged.files["nam.json"] = R"({"profiles": 5, "settings": {"quality": 3}})";
        btg::Session fromDamaged(damaged);
        fromDamaged.apply(R"({"action":"start","variant":2})");
        check(!fromDamaged.derived().empty() && Json::parse(fromDamaged.derived()).at("namSettings").value("quality", "") == "lite", "a damaged nam.json breaks derived() or its settings");
        // the dice roll a variant under the style's colour: the same variant with the same colour is the same song, whichever colour stood when it was
        // rolled (start variant 3091, sevenths, next variant gave Asus2 on the one where variant 3092 with sevenths gives Am7; the user's choice 2026-12-20)
        {
            int differ = 0;
            for (int variant = 3080; variant < 3120; ++variant) {
                SequenceStorage one, two;
                btg::Session stepped(one), direct(two);
                stepped.apply(Json({ { "action", "start" }, { "variant", variant } }).dump());
                stepped.apply(R"({"action":"setChordColor","color":"sevenths"})");
                stepped.apply(R"({"action":"stepVariant","dir":1})");
                const Json a = Json::parse(stepped.state()).at("track");
                direct.apply(Json({ { "action", "start" }, { "variant", a.at("seed") } }).dump());
                direct.apply(R"({"action":"setChordColor","color":"sevenths"})");
                if (Json::parse(direct.state()).at("track").at("bars") != a.at("bars")) ++differ;
            }
            check(differ == 0, "a variant rolled under another colour is another song: " + std::to_string(differ) + " of 40");
        }
        // a damaged nam.json is kept as nam.damaged.json before the first write over it, once (as profiles.json is)
        for (const char* text : { R"({"profiles": [{"id": "5", "tags": ["warm"]}, )", R"({"profiles": 5, "settings": {"quality": 3}})" }) {
            SequenceStorage cut;
            cut.files["nam.json"] = text;
            btg::Session fromCut(cut);
            fromCut.apply(R"({"action":"start","variant":2})");
            fromCut.apply(R"({"action":"setNamSettings","quality":"full"})");
            check(cut.files.count("nam.damaged.json") && cut.files.at("nam.damaged.json") == text, "a damaged nam.json is written over without being kept");
            check(Json::parse(cut.files.at("nam.json")).at("settings").value("quality", "") == "full", "the settings are not stored over a damaged nam.json");
            cut.files["nam.damaged.json"] = "first";
            fromCut.apply(R"({"action":"setNamSettings","quality":"lite"})");
            check(cut.files.at("nam.damaged.json") == "first", "a damaged nam.json is kept again at the next write");
        }
        // the A2 quality per layer has three states: Full, Lite, or not set (the settings' default); the default follows at once (Review Focus 5)
        {
            const auto full = [&](const char* layer) { const Json t = Json::parse(session.tuning()); const Json* a = btg::detail::member(t, std::string("amp/") + layer); return a != nullptr && a->value("full", 0.0) == 1; };
            act({ { "action", "setNamSettings" }, { "quality", "lite" } });
            act({ { "action", "setAmpQuality" }, { "layer", "chords" }, { "full", nullptr } });
            check(!state().at("amps").at("chords").contains("full") && !full("chords"), "full null leaves the field, or plays Full under a Lite default");
            act({ { "action", "setAmpQuality" }, { "layer", "bass" }, { "full", false } });
            const auto changed = act({ { "action", "setNamSettings" }, { "quality", "full" } });
            check(changed.sound && full("chords") && !full("bass"), "the Full default does not reach a layer without its own, or overrides a layer's Lite");
            act({ { "action", "setAmpQuality" }, { "layer", "bass" }, { "full", nullptr } });
            check(full("bass"), "back to the default does not take the default");
            check(act({ { "action", "setAmpQuality" }, { "layer", "bass" } }).sound == false, "setAmpQuality without full is taken");
            act({ { "action", "setNamSettings" }, { "quality", "lite" } });
        }
        // the automatic choice (the design's "Automatische Wahl"): a style looks for its presets' sound tags; among the profiles with the tag it rolls with the
        // variant (the same variant, the same amp); a hand choice stays until a style is chosen; a new song rolls the automatic layers again; without a
        // profile of the tag the preset plays; the first reading of the collection after the start rolls too
        {
            SequenceStorage store;
            btg::Session auto_(store);
            const auto go = [&](const Json& a) { return auto_.apply(a.dump()); };
            const auto ampsNow = [&] { return Json::parse(auto_.state()).at("amps"); };
            const auto entry = [](const char* id, const char* name) { return Json({ { "path", std::string(name) + ".nam" }, { "id", id }, { "name", name }, { "group", "" }, { "arch", "WaveNet" }, { "playable", true } }); };
            const Json lib = Json::array({ entry("101", "Clean A"), entry("102", "Clean B"), entry("201", "Bass W") });
            go({ { "action", "start" }, { "variant", 7 } });
            go({ { "action", "setVoice" }, { "layer", "lead" }, { "id", "sample" }, { "variant", "guitar" } }); // a lead an amp plays on
            check(!ampsNow().at("chords").contains("nam"), "a choice without a collection");
            go({ { "action", "setNamLibrary" }, { "entries", lib } });
            go({ { "action", "setNamTags" }, { "id", "101" }, { "tags", Json::array({ "clean" }) } });
            go({ { "action", "setNamTags" }, { "id", "102" }, { "tags", Json::array({ "clean" }) } });
            go({ { "action", "setNamTags" }, { "id", "201" }, { "tags", Json::array({ "basswarm" }) } });
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } });
            Json a = ampsNow();
            const std::string chords = a.at("chords").value("nam", "");
            check((chords == "101" || chords == "102") && a.at("chords").value("auto", false) && a.at("lead").value("auto", false) && a.at("bass").value("nam", "") == "201"
                      && a.at("bass").value("namName", "") == "Bass W", "Reggae does not choose its tags' profiles: " + a.dump());
            check(a.at("chords").value("preset", "") == "clean", "the automatic choice changes the preset behind it");
            // the same variant, the same amp; over many variants both clean profiles come
            std::set<std::string> seen;
            for (int v = 1; v <= 40; ++v) {
                go({ { "action", "enterVariant" }, { "variant", v } });
                const std::string first = ampsNow().at("chords").value("nam", "");
                go({ { "action", "enterVariant" }, { "variant", v == 40 ? 1 : v + 1 } });
                go({ { "action", "enterVariant" }, { "variant", v } });
                if (ampsNow().at("chords").value("nam", "") != first) seen.insert("unstable");
                seen.insert(first);
            }
            check(seen.count("101") && seen.count("102") && !seen.count("unstable") && !seen.count(""), "the rolls are not stable per variant, or one profile never comes");
            // a hand choice stays over a new song; the other automatic layers roll again
            go({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "crunch" } });
            go({ { "action", "newVariant" }, { "variant", 33 } });
            a = ampsNow();
            check(a.at("chords").value("preset", "") == "crunch" && !a.at("chords").contains("nam") && a.at("chords").value("auto", true) == false && a.at("lead").contains("nam"),
                  "a hand choice is rolled over, or the automatic layers are not: " + a.dump());
            // the style's own preset chosen by hand (to drop its profile) stays over a new song (review I1)
            go({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "clean" } });
            go({ { "action", "newVariant" }, { "variant", 41 } });
            check(!ampsNow().at("chords").contains("nam") && ampsNow().at("chords").value("preset", "") == "clean", "the style's preset chosen by hand is rolled over by a new song");
            go({ { "action", "setAmpNam" }, { "layer", "lead" }, { "id", "102" } });
            go({ { "action", "newVariant" }, { "variant", 34 } });
            check(ampsNow().at("lead").value("nam", "") == "102" && !ampsNow().at("lead").contains("auto"), "a profile chosen by hand is rolled over");
            // Funk: the bass has no amp; the organ on the chords is left out
            go({ { "action", "setStyle" }, { "style", "funk" }, { "from", "start" } });
            a = ampsNow();
            check(a.at("bass").value("preset", "") == "off" && !a.at("bass").contains("nam") && a.at("chords").contains("nam"), "Funk's bass gets a profile, or its chords none");
            go({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "organ" }, { "variant", "jazz" } });
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } });
            go({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "organ" }, { "variant", "jazz" } });
            go({ { "action", "newVariant" }, { "variant", 35 } });
            check(!ampsNow().at("chords").contains("nam") || ampsNow().at("chords").value("auto", false), "a layer without an amp voice gets a profile by hand");
            // the only bass profile loses its tag: a new song plays the preset
            go({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "sample" }, { "variant", "guitar" } });
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } });
            go({ { "action", "setNamTags" }, { "id", "201" }, { "tags", Json::array() } });
            go({ { "action", "newVariant" }, { "variant", 36 } });
            check(!ampsNow().at("bass").contains("nam") && ampsNow().at("bass").value("preset", "") == "basswarm", "a layer whose tag has no profile left keeps a profile");
            // the setting off: presets as before
            go({ { "action", "setNamSettings" }, { "auto", false } });
            go({ { "action", "setStyle" }, { "style", "rock" }, { "from", "start" } });
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } });
            check(!ampsNow().at("chords").contains("nam") && !ampsNow().at("lead").contains("nam"), "the automatic choice works with the setting off");
            go({ { "action", "setNamSettings" }, { "auto", true } });
            // the first reading after a start rolls; a later one with other tags does not
            btg::Session later(store);
            later.apply(R"({"action":"start","variant":7})");
            later.apply(R"({"action":"setVoice","layer":"lead","id":"sample","variant":"guitar"})");
            later.apply(Json({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } }).dump());
            check(!Json::parse(later.state()).at("amps").at("chords").contains("nam"), "a choice before the collection is there");
            later.apply(Json({ { "action", "setNamLibrary" }, { "entries", lib } }).dump());
            const std::string first = Json::parse(later.state()).at("amps").at("chords").value("nam", "");
            check(first == "101" || first == "102", "the first reading of the collection does not roll");
            // a first reading again (an empty folder, then a full one with a third clean profile) keeps a chosen profile (review I2)
            later.apply(Json({ { "action", "setNamLibrary" }, { "entries", Json::array() } }).dump());
            later.apply(Json({ { "action", "setNamTags" }, { "id", first }, { "tags", Json::array({ "fuzz" }) } }).dump()); // a new roll would leave it
            later.apply(Json({ { "action", "setNamLibrary" }, { "entries", lib } }).dump());
            check(Json::parse(later.state()).at("amps").at("chords").value("nam", "") == first, "a first reading rolls a layer that has a profile");
            later.apply(Json({ { "action", "setNamTags" }, { "id", first }, { "tags", Json::array({ "drive" }) } }).dump());
            later.apply(Json({ { "action", "setNamLibrary" }, { "entries", lib } }).dump());
            check(Json::parse(later.state()).at("amps").at("chords").value("nam", "") == first, "a later reading changes the choice");
            // a saved own profile brings its amps, automatic or not, and rolls nothing; the amps of a state with "auto" are valid
            check(btg::detail::validAmps(Json({ { "chords", { { "preset", "clean" }, { "nam", "101" }, { "namName", "Clean A" }, { "auto", true } } } })), "auto is not valid in saved amps");
        }
        // a piano plays without the guitar's amp the style chose (it sounded tinny and overdriven through it), with a collection and without one; the guitar
        // gets it back; an amp chosen by hand stays over the voice
        for (const bool collection : { false, true }) {
            SequenceStorage store;
            btg::Session piano(store);
            const auto go = [&](const Json& x) { return piano.apply(x.dump()); };
            const auto amp = [&] { return Json::parse(piano.state()).at("amps").at("chords"); };
            const auto voice = [&](const char* id, const char* variant) { return go({ { "action", "setVoice" }, { "layer", "chords" }, { "id", id }, { "variant", variant } }); };
            const auto style = [&](const char* id) { go({ { "action", "setStyle" }, { "style", id }, { "from", "start" } }); };
            const std::string with = collection ? "piano, with a collection: " : "piano: ";
            go({ { "action", "start" }, { "variant", 7 } });
            if (collection) {
                go({ { "action", "setNamLibrary" }, { "entries", Json::array({ { { "path", "D.nam" }, { "id", "301" }, { "name", "D" }, { "group", "" }, { "arch", "WaveNet" }, { "playable", true } },
                                                                               { { "path", "W.nam" }, { "id", "302" }, { "name", "W" }, { "group", "" }, { "arch", "WaveNet" }, { "playable", true } } }) } });
                go({ { "action", "setNamTags" }, { "id", "301" }, { "tags", Json::array({ "drive" }) } });
                go({ { "action", "setNamTags" }, { "id", "302" }, { "tags", Json::array({ "warm" }) } });
            }
            const auto plays = [&](const char* preset, const char* nam) { return amp().value("preset", "") == preset && amp().value("nam", "") == (collection ? nam : ""); };
            style("rock");
            check(plays("drive", "301"), with + "the guitar does not play the style's amp: " + amp().dump());
            for (const auto& [id, variant] : std::vector<std::pair<const char*, const char*>> { { "epiano", "rhodes" }, { "sample", "cp80" }, { "sample", "wurli" }, { "sample", "epiano" } }) {
                check(voice(id, variant).sound && plays("off", ""), with + variant + " plays through the guitar's amp: " + amp().dump());
                go({ { "action", "newVariant" }, { "variant", 8 } });
                check(plays("off", ""), with + variant + " gets the guitar's amp with a new variant: " + amp().dump());
                check(voice("sample", "guitar").sound && plays("drive", "301"), with + "the guitar does not get its amp back after " + variant + ": " + amp().dump());
            }
            voice("sample", "cp80");
            go({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "clean" } });
            go({ { "action", "newVariant" }, { "variant", 9 } });
            check(plays("clean", ""), with + "the amp chosen by hand is gone with a new variant: " + amp().dump());
            voice("sample", "guitar");
            check(plays("clean", ""), with + "the amp chosen by hand goes with the voice: " + amp().dump());
            voice("sample", "cp80");
            check(plays("clean", ""), with + "the guitar's amp chosen by hand goes with the voice: " + amp().dump());
            style("dreamy"); // its own voice is the CP-80
            check(plays("off", ""), with + "dreamy's piano plays through an amp: " + amp().dump());
            voice("sample", "twelve");
            check(plays("warm", "302"), with + "dreamy's guitar does not get the style's amp: " + amp().dump());
            // from the piano over the synth, which plays no amp but has the guitar's preset behind it already
            voice("sample", "cp80");
            voice("modeld", "poly");
            voice("sample", "guitar");
            check(plays("warm", "302"), with + "dreamy's guitar after the synth does not get the style's amp: " + amp().dump());
            // a profile with the voice alone brings the piano into a rock song; one with the sound brings its amp as it was saved
            voice("sample", "cp80");
            const auto save = [&](const char* id, const Json& parts) { go({ { "action", "profileSelect" }, { "key", "session" } }); go({ { "action", "saveProfile" }, { "name", id }, { "folder", nullptr }, { "parts", parts }, { "id", id } }); };
            const auto load = [&](const char* id) { go({ { "action", "profileSelect" }, { "key", id } }); go({ { "action", "loadProfile" } }); };
            save("v", Json::array({ "voices" }));
            style("rock");
            voice("sample", "cp80");
            go({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "drive" } });
            save("vs", Json::array({ "sound", "voices" }));
            style("rock");
            voice("sample", "guitar");
            load("v");
            check(plays("off", ""), with + "a profile's piano plays through the open song's guitar amp: " + amp().dump());
            voice("sample", "guitar");
            load("vs");
            check(plays("drive", ""), with + "a profile's saved amp does not come with it: " + amp().dump());
        }
        // where the drive and the treble start with a profile (docs/superpowers/specs/2026-12-23-schrille-amps-design.md): a clean one so low that it stays
        // clean, one much brighter than real guitars with less treble; what a hand set stays, whatever comes after it
        {
            const auto entry = [](const char* id, const char* name, const Json& sound) {
                Json e = { { "path", std::string(name) + ".nam" }, { "id", id }, { "name", name }, { "group", "" }, { "arch", "WaveNet" }, { "playable", true } };
                if (!sound.is_null()) e["sound"] = sound; // clean from this gain on (dB), highs there, highs at gain 0 (Engine::namSound)
                return e;
            };
            SequenceStorage store;
            btg::Session s(store);
            const auto go = [&](const Json& a) { return s.apply(a.dump()); };
            const auto knobs = [&](const char* layer) { const Json l = Json::parse(s.state()).at("amps").at(layer); return std::pair(btg::detail::jsRound(l.at("gain").get<double>() * 100), btg::detail::jsRound(l.at("tone").get<double>() * 100)); };
            const auto choose = [&](const char* layer, const char* id) { go({ { "action", "setAmpNam" }, { "layer", layer }, { "id", id } }); };
            using Knobs = std::pair<double, double>;
            go({ { "action", "start" }, { "variant", 7 } });
            go({ { "action", "setNamLibrary" }, { "entries", Json::array({ entry("1", "Fine", { 0, -20, -20 }), entry("2", "Dirty", { -12, -18, -13 }), entry("3", "Bright", { 0, -11, -11 }),
                                                                          entry("4", "Drive", { -24, -20, -13 }), entry("5", "Fuzz", { -24, -15, -9.5 }), entry("6", "Unmeasured", nullptr), entry("7", "No tags", { -12, -5, -5 }) }) } });
            for (const auto& [id, tag] : std::map<std::string, std::string> { { "1", "clean" }, { "2", "clean" }, { "3", "clean" }, { "4", "drive" }, { "5", "fuzz" }, { "6", "clean" } })
                go({ { "action", "setNamTags" }, { "id", id }, { "tags", Json::array({ tag }) } });
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } }); // chords with an amp, a bass with one
            go({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "clean" } });
            check(knobs("chords") == Knobs(50, 50), "a preset does not start in the middle");
            choose("chords", "2");
            check(knobs("chords") == Knobs(25, 50), "a clean profile that distorts does not start 12 dB lower");
            choose("chords", "3");
            check(knobs("chords") == Knobs(50, 17), "a profile 6 dB too bright does not start with less treble, or keeps the drive of the one before");
            choose("chords", "4");
            check(knobs("chords") == Knobs(50, 50), "a drive is tamed, or keeps the treble of the one before");
            choose("chords", "5");
            check(knobs("chords") == Knobs(50, 25), "a screaming fuzz starts with its treble");
            choose("chords", "1");
            check(knobs("chords") == Knobs(50, 50), "a fine profile does not start in the middle");
            choose("chords", "6");
            check(knobs("chords") == Knobs(50, 50), "a profile without a measurement does not start in the middle");
            choose("chords", "7");
            check(knobs("chords") == Knobs(50, 50), "a profile without tags is judged");
            // back to a preset: the middle again; the sound sample plays the profile as it would start
            choose("chords", "2");
            go({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "clean" } });
            check(knobs("chords") == Knobs(50, 50), "the preset keeps the profile's start");
            const auto sample = Json::parse(s.probe(R"({"id":"3"})").tuning);
            check(std::abs(sample.at("amp/chords").at("tone").get<double>() + 7.92) < 0.01 && sample.at("amp/chords").at("gain") == 0, "the sample plays another start: " + sample.at("amp/chords").dump());
            // a knob turned by hand stays, the other one follows; a bass is left alone
            choose("chords", "3");
            go({ { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "tone" }, { "value", 40 } });
            choose("chords", "2");
            check(knobs("chords") == Knobs(25, 40), "a treble set by hand does not stay");
            go({ { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "gain" }, { "value", 60 } });
            choose("chords", "1");
            check(knobs("chords") == Knobs(60, 40), "knobs set by hand do not stay");
            choose("bass", "3");
            check(knobs("bass") == Knobs(50, 50), "a bass starts with a guitar's treble");
            // the automatic choice the same way, and it follows from song to song
            go({ { "action", "setNamTags" }, { "id", "1" }, { "tags", Json::array() } });
            go({ { "action", "setNamTags" }, { "id", "6" }, { "tags", Json::array() } });
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } });
            std::set<std::string> seen;
            for (int v = 1; v <= 20; ++v) {
                go({ { "action", "newVariant" }, { "variant", v } });
                const std::string id = Json::parse(s.state()).at("amps").at("chords").value("nam", "");
                check(knobs("chords") == (id == "2" ? Knobs(25, 50) : Knobs(50, 17)), "the automatic choice starts elsewhere: " + id);
                seen.insert(id);
            }
            check(seen == std::set<std::string> { "2", "3" }, "the automatic choice does not roll between both");
            // the knobs also follow when the profile before is no longer what it was: tagged otherwise, or gone from the collection; and in a song saved before
            // there were start values, where they stand at 50 with any profile (the same as one without a measurement)
            go({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "clean" } });
            choose("chords", "2");
            go({ { "action", "setNamTags" }, { "id", "2" }, { "tags", Json::array({ "crunch" }) } });
            check(knobs("chords") == Knobs(25, 50), "a tag moves the knobs of the song that plays");
            choose("chords", "1");
            check(knobs("chords") == Knobs(50, 50), "the drive of a profile tagged otherwise since then stays");
            go({ { "action", "setNamTags" }, { "id", "2" }, { "tags", Json::array({ "clean" }) } });
            choose("chords", "2");
            go({ { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "gain" }, { "value", 50 } });
            go({ { "action", "setNamTags" }, { "id", "4" }, { "tags", Json::array({ "clean" }) } }); // it starts at 0
            choose("chords", "4");
            check(knobs("chords") == Knobs(50, 50), "a drive set to the middle by hand does not stay");
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } });
            const auto only = [&](const Json& entries) { go({ { "action", "setNamLibrary" }, { "entries", entries } }); };
            only(Json::array({ entry("2", "Dirty", { -12, -18, -13 }) }));
            go({ { "action", "newVariant" }, { "variant", 21 } });
            check(knobs("chords") == Knobs(25, 50), "the only clean profile does not start low");
            only(Json::array());
            go({ { "action", "newVariant" }, { "variant", 22 } });
            check(!Json::parse(s.state()).at("amps").at("chords").contains("nam") && knobs("chords") == Knobs(50, 50), "the preset keeps the drive of a profile that is gone");
            go({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "start" } });
            only(Json::array({ entry("2", "Dirty", nullptr) }));
            go({ { "action", "newVariant" }, { "variant", 23 } });
            check(knobs("chords") == Knobs(50, 50), "a profile without a measurement moves the knobs");
            only(Json::array({ entry("2", "Dirty", { -12, -18, -13 }) }));
            check(knobs("chords") == Knobs(50, 50), "the measurement changes the song that plays");
            go({ { "action", "newVariant" }, { "variant", 24 } });
            check(knobs("chords") == Knobs(25, 50), "the next song keeps the drive from before the measurement");
            // where they started is kept with the amps, and checked like the rest
            const Json kept = Json::parse(s.state()).at("amps");
            check(kept.at("chords").at("start") == Json({ { "gain", 0.25 } }) && btg::detail::validAmps(kept), "the start is not kept: " + kept.at("chords").dump());
            for (const Json& wrong : { Json(0.25), Json({ { "gain", 2 } }), Json({ { "mix", 0.5 } }) }) check(!btg::detail::validAmps(Json({ { "chords", { { "preset", "clean" }, { "start", wrong } } } })), "a wrong start is valid: " + wrong.dump());
            // a wrong measurement is no entry
            const auto taken = [&](const Json& sound) { go({ { "action", "setNamLibrary" }, { "entries", Json::array({ entry("9", "New", sound) }) } }); return Json::parse(s.derived()).at("nam").at(0).at("id") == "9"; };
            check(!taken({ 1, 2 }) && !taken("x") && !taken({ 0, "a", 0 }) && taken({ 0, -20, -20 }), "an invalid measurement is taken, or a valid one not");
        }
        // "Weitermachen" and a loaded profile bring the amps as they were saved: a layer they name keeps nothing of the one before (found 2026-12-22: the profile the
        // automatic choice had put there after the start stayed, and played instead of the saved preset; so did bass and mid, which a saved layer has only once turned)
        {
            const Json lib = Json::array({ Json({ { "path", "Clean A.nam" }, { "id", "101" }, { "name", "Clean A" }, { "group", "" }, { "arch", "WaveNet" }, { "playable", true } }) });
            const auto started = [&](SequenceStorage& store) { // Reggae, whose chords wish for a clean amp
                auto s = std::make_unique<btg::Session>(store);
                s->apply(R"({"action":"start","variant":2})");
                s->apply(R"({"action":"setStyle","style":"reggae","from":"start"})");
                return s;
            };
            const auto chordsOf = [](const btg::Session& s) { return Json::parse(s.state()).at("amps").at("chords"); };
            SequenceStorage store;
            const auto yesterday = started(store);
            yesterday->apply(R"({"action":"setAmp","layer":"chords","preset":"crunch"})");
            yesterday->apply(R"({"action":"rememberSession","bar":0,"at":0})");
            const Json saved = chordsOf(*yesterday);
            check(saved.at("preset") == "crunch" && !saved.contains("nam"), "the amp to be saved: " + saved.dump());
            const auto today = started(store);
            today->apply(Json({ { "action", "setNamLibrary" }, { "entries", lib } }).dump());
            today->apply(Json({ { "action", "setNamTags" }, { "id", "101" }, { "tags", Json::array({ "clean" }) } }).dump());
            today->apply(R"({"action":"newVariant","variant":7})");
            today->apply(R"({"action":"setAmpKnob","layer":"chords","knob":"bass","value":100})");
            check(chordsOf(*today).value("nam", "") == "101" && chordsOf(*today).value("bass", 0.0) == 1, "the automatic choice after the start: " + chordsOf(*today).dump());
            today->apply(R"({"action":"resume","playing":null})");
            check(chordsOf(*today) == saved, "resume mixes the saved amp with the one before: " + chordsOf(*today).dump() + ", saved " + saved.dump());
            // a profile the same way, and one that names no amps (from before them) leaves them; an old layer without a value takes its start value
            const auto applied = [&](const Json& amps) {
                Json session = Json::parse(today->state());
                session["amps"]["bass"] = Json({ { "preset", "off" }, { "gain", 0.9 }, { "tone", 0.9 }, { "mix", 0.9 }, { "nam", "101" }, { "auto", true } });
                Json sound = Json::object({ { "timbre", Json::object() } });
                if (!amps.is_null()) sound["amps"] = amps;
                return btg::detail::applyParts(session, Json::object({ { "sound", sound } })).at("session").at("amps");
            };
            const Json named = applied(Json({ { "bass", { { "preset", "basswarm" }, { "gain", 0.25 } } } })), kept = applied(Json());
            check(named.at("bass") == Json({ { "preset", "basswarm" }, { "gain", 0.25 }, { "tone", 0.5 }, { "mix", 0.5 } }) && named.at("chords") == saved, "a profile's layer: " + named.dump());
            check(kept.at("bass").value("nam", "") == "101" && kept.at("bass").value("gain", 0.0) == 0.9, "a profile without amps changes them: " + kept.dump());
        }
        // the sound sample (Session::probe): a fixed track through the profile on its layers, with fine values of its own (neutral knobs, the settings' quality)
        {
            SequenceStorage store;
            btg::Session probing(store);
            const auto go = [&](const Json& a) { return probing.apply(a.dump()); };
            const auto entry = [](const char* id, const char* name, bool playable) { return Json({ { "path", std::string(name) + ".nam" }, { "id", id }, { "name", name }, { "group", "" }, { "arch", "WaveNet" }, { "playable", playable } }); };
            go({ { "action", "start" }, { "variant", 3 } });
            go({ { "action", "setNamLibrary" }, { "entries", Json::array({ entry("101", "Gitarre", true), entry("201", "Bass", true), entry("301", "Kaputt", false) }) } });
            go({ { "action", "setNamTags" }, { "id", "201" }, { "tags", Json::array({ "basswarm" }) } });
            const auto probe = [&](const Json& r) { const auto p = probing.probe(r.dump()); return std::pair { p.track.empty() ? Json() : Json::parse(p.track), p.tuning.empty() ? Json() : Json::parse(p.tuning) }; };
            const auto on = [](const Json& track) { std::vector<std::string> out; for (auto it = track.at("layers").begin(); it != track.at("layers").end(); ++it) if (it.value() == true) out.push_back(it.key()); return out; };
            const auto [gt, gu] = probe({ { "id", "101" } });
            check(!gt.is_null() && on(gt) == std::vector<std::string> { "chords", "lead" } && gt.at("voices").at("chords") == Json({ { "id", "sample" }, { "variant", "guitar" } })
                      && gt.at("voices").at("lead") == Json({ { "id", "sample" }, { "variant", "guitar" } }), "the guitar's mix has not its layers or voices: " + (gt.is_null() ? std::string("none") : gt.dump().substr(0, 300)));
            check(gu.at("amp/chords") == Json({ { "preset", -1 }, { "gain", 0 }, { "tone", 0 }, { "mix", 1 }, { "nam", 101 } }) && gu.at("amp/lead").value("nam", 0.0) == 101,
                  "the sample's fine values do not put the profile on its layers with neutral knobs: " + gu.dump().substr(0, 300));
            check(probing.probe(Json({ { "id", "101" } }).dump()).track == probing.probe(Json({ { "id", "101" } }).dump()).track, "the sample is not the same twice");
            const btg::Song song = btg::buildSong(probing.probe(Json({ { "id", "101" } }).dump()).track);
            check(song.barBeats.size() >= 4 && song.barBeats.size() <= 16 && !song.events.empty(), "the guitar's sample does not build as a song of 4 to 16 bars");
            const auto [bt, bu] = probe({ { "id", "201" } });
            check(on(bt) == std::vector<std::string> { "bass" } && bt.at("voices").at("bass").value("variant", "") == "finger" && bu.at("amp/bass").value("nam", 0.0) == 201 && bu.at("amp/bass").value("mix", 0.0) == 1,
                  "the bass's mix is not the finger bass alone through the profile");
            check(probe({ { "id", "201" }, { "probe", "pick" } }).first.at("voices").at("bass").value("variant", "") == "pick", "the pick sample does not play the pick bass");
            check(probe({ { "id", "201" }, { "probe", "riff" } }).first == bt, "a guitar sample for a bass profile is not the bass's mix");
            check(probe({ { "id", "301" } }).first.is_null() && probe({ { "id", "999" } }).first.is_null(), "a profile that does not play has a sample");
            go({ { "action", "setNamSettings" }, { "probe", "melody" }, { "quality", "full" } });
            const auto [mt, mu] = probe({ { "id", "101" } });
            check(on(mt) == std::vector<std::string> { "lead" } && mu.at("amp/lead").value("full", 0.0) == 1, "the setting's sample or quality is not taken");
            for (const char* id : { "mix", "chords", "riff", "melody" })
                check(!btg::buildSong(probing.probe(Json({ { "id", "101" }, { "probe", id } }).dump()).track).events.empty(), std::string("the guitar sample ") + id + " does not build");
            // the sample does not depend on the session: the same track and sound in a session with another style and the bass at 0; its levels its own (review I3)
            {
                SequenceStorage other;
                btg::Session busy(other);
                busy.apply(R"({"action":"start","variant":99})");
                busy.apply(R"({"action":"setStyle","style":"hardrock","from":"start"})");
                busy.apply(R"({"action":"setLevel","channel":"bass","value":0})");
                busy.apply(Json({ { "action", "setNamLibrary" }, { "entries", Json::array({ entry("101", "Gitarre", true), entry("201", "Bass", true) }) } }).dump());
                busy.apply(Json({ { "action", "setNamTags" }, { "id", "201" }, { "tags", Json::array({ "basswarm" }) } }).dump());
                go({ { "action", "setNamSettings" }, { "probe", "mix" }, { "quality", "lite" } });
                const auto here = probing.probe(Json({ { "id", "201" } }).dump()), there = busy.probe(Json({ { "id", "201" } }).dump());
                check(here.track == there.track && here.sound == there.sound && !here.sound.empty(), "the sample's track or sound follows the session");
                check(Json::parse(there.state).at("mix").value("bass", 0.0) > 0.5, "the sample plays at the session's levels (a bass at 0 is silent)");
                check(Json::parse(busy.tuning()).contains("mix/style") && !Json::parse(there.tuning).contains("mix/style"), "the sample plays at the level of the session's style");
                check(!Json::parse(busy.probe(R"({"synth":"bass"})").tuning).contains("mix/style"), "the synth's sample plays at the level of the session's style");
            }
            for (const char* id : { "mix", "finger", "pick" })
                check(!btg::buildSong(probing.probe(Json({ { "id", "201" }, { "probe", id } }).dump()).track).events.empty(), std::string("the bass sample ") + id + " does not build");
        }
        // the recommended amps (docs/superpowers/specs/2026-12-19-nam-empfehlungen-design.md): the user's list, 29 tones, each with its shown data and sound tags
        {
            const Json rec = Json::parse(btg::Session::tables()).value("NAM_RECOMMENDED", Json());
            const Json known = Json::array({ "clean", "warm", "chime", "crunch", "drive", "highgain", "fuzz", "basswarm", "bassgrowl", "bassdrive" });
            std::set<std::string> ids;
            std::map<std::string, int> perTag;
            bool fields = rec.is_array();
            for (const Json& e : rec.is_array() ? rec : Json::array()) {
                ids.insert(e.value("toneId", ""));
                for (const char* k : { "toneId", "title", "creator", "license", "url", "image" }) fields = fields && e.contains(k) && e.at(k).is_string();
                fields = fields && e.value("url", "").rfind("https://www.tone3000.com/tones/", 0) == 0;
                fields = fields && (e.value("image", "").empty() || e.value("image", "").rfind("https://assets.tone3000.com/", 0) == 0);
                const Json tags = e.value("tags", Json::array());
                fields = fields && !tags.empty();
                for (const Json& t : tags) { fields = fields && std::find(known.begin(), known.end(), t) != known.end(); ++perTag[t.get<std::string>()]; }
            }
            check(rec.is_array() && rec.size() == 29 && ids.size() == 29, "the list has not its 29 tones once each");
            check(fields, "an entry lacks a field, has another address or an unknown tag");
            check(std::all_of(known.begin(), known.end(), [&](const Json& t) { return perTag[t.get<std::string>()] >= 2; }), "a sound has fewer than 2 recommendations");
            const auto of = [&](const char* id) { for (const Json& e : rec) if (e.value("toneId", "") == id) return e; return Json(); };
            check(of("110434").value("tags", Json()) == Json::array({ "warm", "crunch" }) && of("29376").value("model", "") == "Dirt - Full Rig"
                      && of("106343").value("pedal", "") == "Maxon OD808", "110434's two tags, 29376's model or 106343's pedal");
        }
        // tags from TONE3000's names and from a title or file name
        const auto from = [](const char* names, const char* title) { return Json::parse(btg::Session::namTagsOf(names, title)); };
        check(from(R"(["clean"])", "") == Json::array({ "clean" }) && from(R"(["high_gain","metal"])", "") == Json::array({ "highgain" }) && from(R"(["overdrive"])", "") == Json::array({ "drive" }),
              "tags from TONE3000's names");
        check(from("[]", "Fender Super Reverb - Edge of Breakup") == Json::array({ "clean", "crunch" }) && from("[]", "Mesa High Gain") == Json::array({ "highgain" }) && from("[]", "xyz") == Json::array(),
              "tags from a title");
        check(from(R"(["bass","drive"])", "") == Json::array({ "bassdrive" }) && from(R"(["bass"])", "Ampeg SVT warm") == Json::array({ "basswarm" }) && from(R"(["bass"])", "") == Json::array()
                  && from("[]", "Fender Tweed Bassman") == Json::array(), "bass tags");
    } catch (const std::exception& e) { std::printf("FAIL: the nam check threw: %s\n", e.what()); ++namWrong; }
    std::printf("nam: %d of %d checks wrong\n", namWrong, namChecks);
    // The Model D synth in the session (docs/superpowers/plans/2026-12-20-synth-model-d.md, Task 4): the voice brings the first preset of its kind,
    // values change one at a time and are checked against sound.json synth.values, the player gets them as numbers only, the preset comes back,
    // another voice keeps them for the way back, profiles carry them (also with a preset the app no longer has), a profile with the voice but
    // without values plays the first preset.
    int synthWrong = 0, synthChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++synthChecks; if (!ok) { std::printf("FAIL: synth: %s\n", what.c_str()); ++synthWrong; } };
        SequenceStorage storage;
        btg::Session session(storage);
        session.apply(R"({"action":"start","variant":2})");
        const auto act = [&](const Json& a) { return session.apply(a.dump()); };
        const auto state = [&] { return Json::parse(session.state()); };
        const auto derived = [&] { return Json::parse(session.derived()); };
        const auto tuning = [&] { return Json::parse(session.tuning()); };
        const Json& presets = btg::detail::synthData().at("presets");
        const Json bassPreset = *std::find_if(presets.begin(), presets.end(), [](const Json& p) { return p.at("kind") == "bass"; });
        check(!tuning().contains("synth/bass") && derived().contains("synthState") && derived().at("synthUser").is_array(), "the synth before its voice, or derived without its fields");
        const auto voiced = act({ { "action", "setVoice" }, { "layer", "bass" }, { "id", "modeld" }, { "variant", "mono" } });
        const Json bass = state().at("synths").at("bass");
        check(voiced.sound && bass.at("preset").at("id") == bassPreset.at("id") && bass.at("preset").at("source") == "factory" && bass.at("values") == bassPreset.at("values"),
              "the voice does not bring the first bass preset");
        const Json t = tuning().at("synth/bass");
        bool numbers = t.size() == btg::detail::synthData().at("values").size();
        for (auto it = t.begin(); it != t.end(); ++it) if (!it.value().is_number()) numbers = false;
        const Json& ranges = std::find_if(btg::detail::synthData().at("values").begin(), btg::detail::synthData().at("values").end(), [](const Json& v) { return v.at("key") == "osc1Range"; })->at("choices");
        const auto rangeAt = std::find(ranges.begin(), ranges.end(), bassPreset.at("values").at("osc1Range")) - ranges.begin();
        check(numbers && t.at("osc1Range") == rangeAt, "the player does not get every value as a number, or a range not as its index");
        const auto cut = act({ { "action", "setSynthValue" }, { "layer", "bass" }, { "key", "cutoff" }, { "value", 2 } });
        Json want = bassPreset.at("values");
        want["cutoff"] = 2;
        check(cut.sound && state().at("synths").at("bass").at("values") == want && derived().at("synthState").at("bass").value("changed", false), "setSynthValue changes more, or not its value");
        act({ { "action", "setSynthValue" }, { "layer", "bass" }, { "key", "osc1Wave" }, { "value", "narrow" } });
        check(tuning().at("synth/bass").at("osc1Wave") == 5, "a wave does not reach the player as its index");
        const Json before = state();
        for (const Json& bad : { Json::object({ { "key", "nope" }, { "value", 1 } }), Json::object({ { "key", "cutoff" }, { "value", 99 } }),
                                 Json::object({ { "key", "osc1Wave" }, { "value", "foo" } }), Json::object({ { "key", "glideOn" }, { "value", 1 } }),
                                 Json::object({ { "key", "octave" }, { "value", 0.5 } }), Json::object({ { "key", "cutoff" }, { "value", "2" } }) }) {
            Json a = bad;
            a["action"] = "setSynthValue";
            a["layer"] = "bass";
            act(a);
        }
        act({ { "action", "setSynthValue" }, { "layer", "drums" }, { "key", "cutoff" }, { "value", 1 } });
        check(state().at("synths") == before.at("synths"), "a wrong value, key or layer is taken");
        const auto reset = act({ { "action", "resetSynth" }, { "layer", "bass" } });
        check(reset.sound && state().at("synths").at("bass").at("values") == bassPreset.at("values") && !derived().at("synthState").at("bass").value("changed", true), "resetSynth does not bring the preset back");
        const Json lead = *std::find_if(presets.begin(), presets.end(), [](const Json& p) { return p.at("kind") == "lead"; });
        act({ { "action", "setSynthPreset" }, { "layer", "bass" }, { "id", lead.at("id") }, { "source", "factory" } });
        check(state().at("synths").at("bass").at("values") == lead.at("values") && state().at("synths").at("bass").at("preset").at("id") == lead.at("id"), "setSynthPreset does not take another kind's preset");
        act({ { "action", "setSynthPreset" }, { "layer", "bass" }, { "id", "nope" }, { "source", "factory" } });
        check(state().at("synths").at("bass").at("preset").at("id") == lead.at("id"), "setSynthPreset takes a preset that does not exist");
        act({ { "action", "setVoice" }, { "layer", "bass" }, { "id", "sample" }, { "variant", "finger" } });
        check(!tuning().contains("synth/bass") && state().at("synths").at("bass").at("preset").at("id") == lead.at("id"), "another voice drops the synth's values");
        act({ { "action", "setVoice" }, { "layer", "bass" }, { "id", "modeld" }, { "variant", "mono" } });
        check(state().at("synths").at("bass").at("preset").at("id") == lead.at("id"), "the way back does not find the values");
        check(!btg::detail::playsAmp(state().at("track").at("voices"), "bass"), "an amp plays on the Model D");
        // profiles: save, change, load
        act({ { "action", "setSynthValue" }, { "layer", "bass" }, { "key", "emphasis" }, { "value", 7 } });
        const Json saved = state().at("synths");
        act({ { "action", "saveProfile" }, { "name", "S" }, { "folder", nullptr }, { "parts", btg::detail::PART_IDS() }, { "id", "s" } });
        act({ { "action", "setSynthValue" }, { "layer", "bass" }, { "key", "emphasis" }, { "value", 1 } });
        act({ { "action", "profileSelect" }, { "key", "s" } });
        act({ { "action", "loadProfile" } });
        check(nlohmann::json::parse(state().at("synths").dump()) == nlohmann::json::parse(saved.dump()), "a profile does not bring the synth back"); // key by key, any order
        // a file with a preset this app does not have; a file with the voice but no values; a file with broken values
        const auto import = [&](const Json& parts, const char* id) {
            SequenceStorage st;
            auto s = std::make_unique<btg::Session>(st);
            s->apply(R"({"action":"start","variant":2})");
            s->apply(R"({"action":"profileSelect","key":"mine"})");
            s->apply(Json { { "action", "importProfile" }, { "from", "text" }, { "text", Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "X" }, { "parts", parts } }).dump() },
                            { "ids", Json::array({ id }) } }.dump());
            s->apply(Json { { "action", "profileSelect" }, { "key", id } }.dump());
            s->apply(R"({"action":"loadProfile"})");
            return s;
        };
        const Json voices = Json::object({ { "voices", Json::object({ { "bass", Json::object({ { "id", "modeld" }, { "variant", "mono" } }) } }) } });
        Json gone = saved;
        gone["bass"]["preset"] = Json::object({ { "id", "gone" }, { "source", "user" }, { "name", "Weg" } });
        const auto missing = import(Json::object({ { "sound", Json::object({ { "timbre", Json::object() }, { "synths", gone } }) }, { "voices", voices } }), "x1");
        const Json m = Json::parse(missing->derived()).at("synthState").at("bass");
        const auto sameValues = [](const Json& x, const Json& y) { return nlohmann::json::parse(x.dump()) == nlohmann::json::parse(y.dump()); }; // key by key, any order
        check(sameValues(Json::parse(missing->state()).at("synths").at("bass").at("values"), gone.at("bass").at("values")) && m.value("missing", false) && !m.value("changed", true),
              "a profile with a preset the app does not have does not play its values");
        const Json beforeReset = Json::parse(missing->state()).at("synths");
        missing->apply(R"({"action":"resetSynth","layer":"bass"})");
        check(Json::parse(missing->state()).at("synths") == beforeReset, "resetSynth takes a preset that does not exist");
        const auto bare = import(Json::object({ { "voices", voices } }), "x2");
        check(Json::parse(bare->tuning()).contains("synth/bass") && Json::parse(bare->tuning()).at("synth/bass") == btg::detail::synthTuningValues(bassPreset.at("values")),
              "a profile with the voice but no values does not play the first bass preset");
        Json broken = saved;
        broken["bass"]["values"]["cutoff"] = "x";
        const auto bad = import(Json::object({ { "sound", Json::object({ { "timbre", Json::object() }, { "synths", broken } }) } }), "x3");
        check(!Json::parse(bad->state()).contains("synths") || Json::parse(bad->state()).at("synths") != broken, "a profile with broken synth values is taken");
        // a session from before the synth loads without it
        SequenceStorage old;
        btg::Session plain(old);
        plain.apply(R"({"action":"start","variant":3})");
        check(!Json::parse(plain.state()).contains("synths") && !Json::parse(plain.tuning()).contains("synth/bass"), "a new session starts with a synth");
        // own presets in synth.json (Task 5): save, read back, overwrite (songs keep their copy), rename, delete, names, a damaged file, a failed write
        {
            SequenceStorage st;
            auto s = std::make_unique<btg::Session>(st);
            const auto a = [&](const Json& j) { return s->apply(j.dump()); };
            const auto stt = [&] { return Json::parse(s->state()); };
            const auto der = [&] { return Json::parse(s->derived()); };
            a({ { "action", "start" }, { "variant", 2 } });
            a({ { "action", "setVoice" }, { "layer", "bass" }, { "id", "modeld" }, { "variant", "mono" } });
            a({ { "action", "setSynthValue" }, { "layer", "bass" }, { "key", "emphasis" }, { "value", 7 } });
            a({ { "action", "saveSynthPreset" }, { "layer", "bass" }, { "name", "  Mein Bass " } });
            const Json file = st.files.count("synth.json") ? Json::parse(st.files.at("synth.json")) : Json();
            check(file.is_object() && file.at("presets").size() == 1 && file.at("presets")[0].at("id") == "u1" && file.at("presets")[0].at("name") == "Mein Bass"
                  && file.at("presets")[0].at("kind") == "bass" && file.at("presets")[0].at("values").at("emphasis") == 7, "saveSynthPreset does not write synth.json");
            check(stt().at("synths").at("bass").at("preset") == Json::object({ { "id", "u1" }, { "source", "user" }, { "name", "Mein Bass" } })
                  && der().at("synthUser").size() == 1 && der().at("synthUser")[0].at("id") == "u1" && der().at("synthUser")[0].at("name") == "Mein Bass"
                  && der().at("synthUser")[0].at("kind") == "bass" && !der().at("synthState").at("bass").value("changed", true),
                  "the saved preset is not the layer's, or not in derived");
            auto again = std::make_unique<btg::Session>(st);
            again->apply(R"({"action":"start","variant":2})");
            again->apply(R"({"action":"setVoice","layer":"lead","id":"modeld","variant":"mono"})");
            again->apply(R"({"action":"setSynthPreset","layer":"lead","id":"u1","source":"user"})");
            check(Json::parse(again->derived()).at("synthUser").size() == 1 && Json::parse(again->state()).at("synths").at("lead").at("values").at("emphasis") == 7,
                  "synth.json is not read back, or its preset not chosen");
            // overwrite: the other layer keeps its copy and shows it as changed
            a({ { "action", "setVoice" }, { "layer", "lead" }, { "id", "modeld" }, { "variant", "mono" } });
            a({ { "action", "setSynthPreset" }, { "layer", "lead" }, { "id", "u1" }, { "source", "user" } });
            a({ { "action", "setSynthValue" }, { "layer", "bass" }, { "key", "emphasis" }, { "value", 3 } });
            a({ { "action", "saveSynthPreset" }, { "layer", "bass" }, { "name", "Mein Bass" }, { "id", "u1" } });
            check(Json::parse(st.files.at("synth.json")).at("presets").size() == 1 && Json::parse(st.files.at("synth.json")).at("presets")[0].at("values").at("emphasis") == 3
                  && stt().at("synths").at("lead").at("values").at("emphasis") == 7 && der().at("synthState").at("lead").value("changed", false), "overwriting changes a song's copy, or adds a preset");
            a({ { "action", "renameSynthPreset" }, { "id", "u1" }, { "name", "Neu" } });
            check(der().at("synthUser")[0].at("name") == "Neu" && stt().at("synths").at("bass").at("preset").at("name") == "Neu", "renameSynthPreset does not rename");
            const size_t before = der().at("synthUser").size();
            a({ { "action", "saveSynthPreset" }, { "layer", "bass" }, { "name", "   " } });
            a({ { "action", "saveSynthPreset" }, { "layer", "bass" }, { "name", std::string(41, 'x') } });
            a({ { "action", "saveSynthPreset" }, { "layer", "bass" }, { "name", "x" }, { "id", "u9" } });
            check(der().at("synthUser").size() == before, "an empty or long name, or an unknown id, is taken");
            a({ { "action", "deleteSynthPreset" }, { "id", "u1" } });
            check(der().at("synthUser").empty() && der().at("synthState").at("bass").value("missing", false) && Json::parse(st.files.at("synth.json")).at("presets").empty(),
                  "deleteSynthPreset does not delete");
        }
        for (const char* text : { "{", R"({"presets": 5})" }) { // a damaged synth.json is kept once, before the first write over it
            SequenceStorage st;
            st.files["synth.json"] = text;
            btg::Session s(st);
            s.apply(R"({"action":"start","variant":2})");
            s.apply(R"({"action":"setVoice","layer":"bass","id":"modeld","variant":"mono"})");
            s.apply(R"({"action":"saveSynthPreset","layer":"bass","name":"A"})");
            check(st.files.count("synth.damaged.json") && st.files.at("synth.damaged.json") == text && Json::parse(st.files.at("synth.json")).at("presets").size() == 1,
                  "a damaged synth.json is written over without being kept");
            st.files["synth.damaged.json"] = "first";
            s.apply(R"({"action":"saveSynthPreset","layer":"bass","name":"B"})");
            check(st.files.at("synth.damaged.json") == "first", "a damaged synth.json is kept again");
        }
        {
            SequenceStorage failing;
            failing.failName = "synth.json";
            btg::Session s(failing);
            s.apply(R"({"action":"start","variant":2})");
            s.apply(R"({"action":"setVoice","layer":"bass","id":"modeld","variant":"mono"})");
            s.apply(R"({"action":"saveSynthPreset","layer":"bass","name":"A"})");
            check(Json::parse(s.derived()).at("synthUser").empty() && Json::parse(s.state()).at("synths").at("bass").at("preset").at("source") == "factory",
                  "a failed write of synth.json is taken");
        }
        // the style chooses a synth (Task 6): with the variant (the same variant, the same choice), about the style's chance, a miss brings the voice
        // back, a hand choice holds until the next style, the automatic choice off rolls nothing, the song's other rolls stay as they were
        {
            const auto fresh = [](double variant, bool automatic) {
                auto st = std::make_shared<SequenceStorage>();
                if (!automatic) st->files["nam.json"] = R"({"profiles": [], "settings": {"auto": false}})";
                auto s = std::make_shared<btg::Session>(*st);
                s->apply(Json { { "action", "start" }, { "variant", variant } }.dump());
                return std::make_pair(st, s);
            };
            const auto bassOf = [](btg::Session& s) { return btg::detail::completeVoices(Json::parse(s.state()).at("track").at("voices")).at("bass"); };
            int hits = 0, hitVariant = -1, missVariant = -1;
            bool same = true, othersSame = true;
            for (int v = 1; v <= 400; ++v) {
                auto [st, s] = fresh(v, true);
                const bool hit = bassOf(*s).at("id") == "modeld";
                hits += hit;
                if (hit && hitVariant < 0) hitVariant = v;
                if (!hit && missVariant < 0) missVariant = v;
                if (v <= 20) {
                    auto [st2, again] = fresh(v, true);
                    if (bassOf(*again) != bassOf(*s)) same = false;
                    auto [st3, off] = fresh(v, false);
                    const Json a = Json::parse(s->state()), b = Json::parse(off->state());
                    if (a.at("progressions") != b.at("progressions") || a.at("track").at("bars") != b.at("track").at("bars") || a.at("amps") != b.at("amps")) othersSame = false;
                    if (bassOf(*off).at("id") == "modeld") othersSame = false;
                }
            }
            std::printf("synth: funk rolls a synth bass in %d of 400 variants\n", hits);
            check(hits >= 96 && hits <= 144 && same && othersSame, "the synth roll is not the style's chance, not the variant's, or moves the song's other rolls");
            if (hitVariant > 0 && missVariant > 0) {
                auto [st, s] = fresh(hitVariant, true);
                check(Json::parse(s->state()).at("synths").at("bass").value("auto", false), "a rolled synth is not marked as the style's");
                s->apply(Json { { "action", "newVariant" }, { "variant", missVariant } }.dump());
                check(bassOf(*s) == Json::object({ { "id", "sample" }, { "variant", "finger" } }), "a miss does not bring the voice back");
                // a hand choice holds over new variants, not over a new style
                s->apply(R"({"action":"setVoice","layer":"bass","id":"sample","variant":"pick"})");
                s->apply(Json { { "action", "newVariant" }, { "variant", hitVariant } }.dump());
                check(bassOf(*s).at("variant") == "pick", "a new variant takes the hand choice");
                s->apply(R"({"action":"setStyle","style":"rock","from":"play"})"); // the same style again would change nothing
                s->apply(R"({"action":"setStyle","style":"funk","from":"play"})");
                check(bassOf(*s).at("id") == "modeld", "a new style keeps the hand choice from rolling");
            }
            auto [stOff, off] = fresh(hitVariant > 0 ? hitVariant : 1, false);
            check(bassOf(*off).at("id") != "modeld", "the automatic choice off still rolls a synth");
        }
        // chords and pad play it too (docs/superpowers/plans/2026-12-25-poly-synth.md, Task 2): the voice brings the first preset of its kind, a value, an own preset and a profile hold,
        // the sample plays it, no amp stands behind it, and it brings the keys' own part with it
        for (const std::string layer : { "chords", "pad" }) {
            SequenceStorage st;
            auto s = std::make_unique<btg::Session>(st);
            const auto stt = [&] { return Json::parse(s->state()); };
            const auto doIt = [&](const Json& a) { return s->apply(a.dump()); };
            doIt({ { "action", "start" }, { "variant", 3 } });
            const Json poly = Json::object({ { "id", "modeld" }, { "variant", "poly" } });
            const Json& first = btg::detail::firstSynthPreset(layer);
            check(first.at("kind") == layer, "no preset for " + layer);
            check(doIt({ { "action", "setVoice" }, { "layer", layer }, { "id", "modeld" }, { "variant", "poly" } }).sound && stt().at("track").at("voices").at(layer) == poly
                  && stt().at("synths").at(layer).at("values") == first.at("values") && stt().at("synths").at(layer).value("hand", false), layer + ": the voice does not bring its first preset");
            check(stt().at("track").value("keys", 0) == 1, layer + ": the keys' own part does not come with it");
            check(!btg::detail::playsAmp(stt().at("track").at("voices"), "chords") || layer == "pad", "an amp plays on the chords' Model D");
            doIt({ { "action", "setSynthValue" }, { "layer", layer }, { "key", "chorus" }, { "value", 7.5 } });
            check(Json::parse(s->tuning()).at("synth/" + layer).at("chorus") == 7.5, layer + ": the chorus does not reach the player");
            doIt({ { "action", "saveSynthPreset" }, { "layer", layer }, { "name", "Mein Klang" } });
            doIt({ { "action", "saveProfile" }, { "name", "S" }, { "folder", nullptr }, { "parts", btg::detail::PART_IDS() }, { "id", "s" } });
            doIt({ { "action", "setSynthValue" }, { "layer", layer }, { "key", "chorus" }, { "value", 1 } });
            doIt({ { "action", "profileSelect" }, { "key", "s" } });
            doIt({ { "action", "loadProfile" } });
            check(stt().at("synths").at(layer).at("values").at("chorus") == 7.5, layer + ": a profile does not bring the value back");
            const btg::Session::Probe p = s->probe(Json { { "synth", layer } }.dump());
            check(!p.track.empty() && Json::parse(p.track).at("voices").at(layer) == poly && Json::parse(p.tuning).at("synth/" + layer).at("chorus") == 7.5, layer + ": the sample does not play it");
            s = std::make_unique<btg::Session>(st);
            s->apply(R"({"action":"start","variant":2})");
            const Json own = Json::parse(s->derived()).at("synthUser");
            check(own.size() == 1 && own[0].at("kind") == layer && own[0].at("values").at("chorus") == 7.5, layer + ": the own preset is not read back");
        }
        // values of a front from before the chorus load with none
        {
            Json before = btg::detail::firstSynthPreset("bass").at("values");
            before.erase("chorus");
            const auto loaded = btg::detail::normalizedSynths(Json::object({ { "bass", Json::object({ { "values", before }, { "preset", Json::object({ { "id", "x" }, { "source", "user" } }) } }) } }));
            check(loaded && loaded->at("bass").at("values").value("chorus", -1.0) == 0.0, "old values without the chorus do not load");
        }
        // the soft styles and funk roll it for chords and pad, about at their chance, and give the voice back
        {
            struct Roll { std::string style, layer; double chance; int hits = 0; };
            std::vector<Roll> rolls { { "funk", "chords", 0.1 }, { "funk", "pad", 0.2 }, { "psych", "chords", 0.15 }, { "psych", "pad", 0.35 }, { "dreamy", "chords", 0.2 }, { "dreamy", "pad", 0.35 }, { "rock", "chords", 0 }, { "rock", "pad", 0 } };
            bool given = true, keyed = true, kinds = true;
            for (const std::string style : { "funk", "psych", "dreamy", "rock" }) {
                SequenceStorage st;
                btg::Session s(st);
                s.apply(R"({"action":"start","variant":1})");
                s.apply(Json { { "action", "setStyle" }, { "style", style }, { "from", "play" } }.dump());
                std::map<std::string, Json> own; // the style's voices
                for (int v = 1; v <= 250; ++v) {
                    s.apply(Json { { "action", "newVariant" }, { "variant", v } }.dump());
                    const Json now = Json::parse(s.state());
                    const Json voices = btg::detail::completeVoices(now.at("track").at("voices"));
                    for (Roll& r : rolls) {
                        if (r.style != style) continue;
                        if (voices.at(r.layer).at("id") == "modeld") {
                            ++r.hits;
                            const Json* preset = btg::detail::factorySynthPreset(now.at("synths").at(r.layer).at("preset").at("id").get<std::string>());
                            if (preset == nullptr || preset->at("kind") != r.layer) kinds = false;
                            if (r.layer == "chords" && now.at("track").contains("band") && now.at("track").value("keys", 0) != 1) keyed = false;
                        } else {
                            if (!own.count(r.layer)) own[r.layer] = voices.at(r.layer);
                            if (own.at(r.layer) != voices.at(r.layer)) given = false;
                        }
                    }
                }
            }
            for (const Roll& r : rolls) {
                std::printf("synth: %s rolls one for the %s in %d of 250 variants\n", r.style.c_str(), r.layer.c_str(), r.hits);
                check(std::fabs(r.hits / 250.0 - r.chance) <= (r.chance > 0 ? 0.08 : 0.0), r.style + " does not roll the " + r.layer + "' synth at its chance");
            }
            check(given && keyed && kinds, "a miss does not give the voice back, a rolled chord synth plays without the keys' part, or a preset is of another kind");
        }
        // the pad's drone (docs/superpowers/plans/2026-12-26-pad-drone.md, Task 2): psychedelic and dreamy roll it with the synth, a miss brings the pad back, a choice by hand holds
        {
            const auto padOf = [](const btg::Session& s) { return btg::detail::completeJobs(Json::parse(s.state()).at("track").at("jobs")).at("pad").get<std::string>(); };
            const auto go = [](btg::Session& s, const Json& a) { return s.apply(a.dump()); };
            const auto variant = [&](btg::Session& s, int v) { go(s, { { "action", "newVariant" }, { "variant", v } }); };
            int synths = 0, drones = 0;
            for (const std::string style : { "psych", "dreamy", "funk" }) {
                SequenceStorage st;
                btg::Session s(st);
                go(s, { { "action", "start" }, { "variant", 1 } });
                go(s, { { "action", "setStyle" }, { "style", style }, { "from", "play" } });
                int hit = -1, miss = -1;
                for (int v = 1; v <= 300; ++v) {
                    variant(s, v);
                    const Json pad = Json::parse(s.state()).at("synths").value("pad", Json::object());
                    const bool rolled = pad.value("auto", false), drone = padOf(s) == "follow";
                    if (style == "funk") { check(!drone, "funk rolls a drone"); continue; }
                    synths += rolled;
                    drones += drone;
                    if (hit < 0 && drone) hit = v;
                    if (miss < 0 && rolled && !drone) miss = v;
                    const std::string preset = pad.contains("preset") ? pad.at("preset").at("id").get<std::string>() : "";
                    check(padOf(s) != "stay" && (!drone || (rolled && (preset == "deep-drone" || preset == "wandering-drone"))), "a rolled drone without the synth and its preset");
                    check(!rolled || drone || preset.find("drone") == std::string::npos, "a pad that is none plays a drone's preset");
                }
                if (hit < 0 || miss < 0) continue;
                variant(s, hit);
                const Json rolled = Json::parse(s.state()).at("synths");
                go(s, { { "action", "setJob" }, { "layer", "pad" }, { "job", "pad" } });
                Json chosen = Json::parse(s.state()).at("synths");
                check(chosen.at("pad").at("preset").at("id").get<std::string>().find("drone") == std::string::npos, "the pad chosen on a rolled drone keeps the drone's sound");
                chosen["pad"] = rolled.at("pad");
                check(chosen == rolled, "the pad's job rolls another layer's synth");
                variant(s, miss); variant(s, hit);
                check(padOf(s) == "pad", "a new variant takes back the pad chosen by hand");
                go(s, { { "action", "setJob" }, { "layer", "pad" }, { "job", "stay" } });
                variant(s, miss); variant(s, hit);
                check(padOf(s) == "stay", "a new variant takes the drone chosen by hand");
                go(s, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
                check(padOf(s) == "stay", "the next style takes the drone at once");
                go(s, { { "action", "setStyle" }, { "style", style }, { "from", "play" } });
                variant(s, hit);
                check(padOf(s) == "follow", "a new style keeps the choice by hand from rolling");
                go(s, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
                check(padOf(s) == "stay", "a rolled drone outlives its style");
                // a knob turned on a rolled drone: the synth stays, and what it plays with it
                go(s, { { "action", "setStyle" }, { "style", style }, { "from", "play" } });
                variant(s, hit);
                go(s, { { "action", "setSynthValue" }, { "layer", "pad" }, { "key", "cutoff" }, { "value", 1 } });
                variant(s, miss);
                check(padOf(s) == "follow", "a variant takes the drone from the synth that was turned by hand");
            }
            std::printf("drone: %d of %d rolled synth pads\n", drones, synths);
            check(synths > 150 && std::fabs(static_cast<double>(drones) / synths - 0.4) <= 0.08, "the drone does not come at its chance");
            { // the bass' sequence ends with its style, as its voice does
                SequenceStorage st;
                btg::Session s(st);
                go(s, { { "action", "start" }, { "variant", 1 } });
                go(s, { { "action", "setJob" }, { "layer", "bass" }, { "job", "seq16" } });
                variant(s, 7);
                check(Json::parse(s.track()).at("jobs").at("bass") == "seq16", "a new variant takes the bass' sequence");
                go(s, { { "action", "setStyle" }, { "from", "play" }, { "style", "country" } });
                check(Json::parse(s.track()).at("jobs").at("bass") == "line", "the bass' sequence goes on in the next style");
            }
            // without the bass it takes its place, and the events are built anew; a pad that is none does not care
            SequenceStorage st;
            btg::Session s(st);
            go(s, { { "action", "start" }, { "variant", 2 } });
            const Json muted { { "action", "toggleMute" }, { "layer", "bass" } };
            check(!go(s, muted).events && !Json::parse(s.track()).contains("bassOff"), "the bass' mute rebuilds a song without a drone");
            const std::string lanes = btg::laneKey(s.track());
            check(go(s, { { "action", "setJob" }, { "layer", "pad" }, { "job", "follow" } }).events && Json::parse(s.track()).contains("bassOff"), "a drone does not know that the bass is off");
            const std::string low = btg::laneKey(s.track());
            check(go(s, muted).events && !Json::parse(s.track()).contains("bassOff") && btg::laneKey(s.track()) != low && low != lanes, "the bass comes back and the drone stays in its place");
            // profiles: with the voices goes the job; one from before it brings the pad; one with the sound alone says nothing about what the pad plays
            go(s, { { "action", "saveProfile" }, { "name", "D" }, { "folder", nullptr }, { "parts", Json::array({ "voices" }) }, { "id", "d" } });
            go(s, { { "action", "setJob" }, { "layer", "pad" }, { "job", "stay" } });
            go(s, { { "action", "profileSelect" }, { "key", "d" } });
            go(s, { { "action", "loadProfile" } });
            check(padOf(s) == "follow" && !Json::parse(s.state()).at("synths").value("pad", Json::object()).contains("jobHand"), "a profile does not bring the drone, or keeps the open song's choice");
        }
        // synthwave (docs/superpowers/plans/2026-12-26-synthwave.md, task 3): the bass has the job of the song's way of playing and the synths its sounds, up to a choice by hand and the next style
        {
            using btg::detail::BandWay;
            const auto go = [](btg::Session& s, const Json& a) { return s.apply(a.dump()); };
            const auto variant = [&](btg::Session& s, int v) { go(s, { { "action", "newVariant" }, { "variant", v } }); };
            const auto style = [&](btg::Session& s, const char* id) { go(s, { { "action", "setStyle" }, { "style", id }, { "from", "play" } }); };
            const auto jobOf = [](const btg::Session& s) { return btg::detail::completeJobs(Json::parse(s.state()).at("track").at("jobs")).at("bass").get<std::string>(); };
            const auto wayOf = [](int v) { return btg::detail::synthwaveWay(static_cast<uint32_t>(v)); };
            const auto variantOf = [&](bool cruises) { int v = 1; while ((wayOf(v) == BandWay::cruising) != cruises) ++v; return v; };
            using Sounds = std::map<std::string, std::set<std::string>>;
            const Sounds cruising { { "bass", { "runner-bass", "saw-bass" } }, { "chords", { "pluck-chord", "soft-keys" } }, { "lead", { "classic-lead", "square-lead", "flute-lead" } } },
                galloping { { "bass", cruising.at("bass") }, { "chords", { "brass-chord", "pluck-chord" } }, { "lead", cruising.at("lead") } },
                machine { { "bass", { "dirt-bass" } }, { "chords", { "funk-stab", "brass-chord" } }, { "lead", { "fuzz-lead", "strike-lead" } } };
            SequenceStorage st;
            btg::Session s(st);
            go(s, { { "action", "start" }, { "variant", 1 } });
            style(s, "synthwave");
            std::map<BandWay, Sounds> met;
            bool jobs = true, plays = true;
            for (int v = 1; v <= 80; ++v) {
                variant(s, v);
                const Json now = Json::parse(s.state());
                jobs = jobs && jobOf(s) == (wayOf(v) == BandWay::cruising ? "seq8" : "seq16");
                plays = plays && btg::bandOf(s.track()).at(0) != nullptr && btg::bandOf(s.track()).bars.front().way == wayOf(v) && btg::detail::completeVoices(now.at("track").at("voices")).at("bass").at("id") == "modeld";
                for (const auto& [layer, list] : cruising) if (const Json l = now.at("synths").value(layer, Json::object()); l.value("auto", false)) met[wayOf(v)][layer].insert(l.at("preset").at("id").get<std::string>());
            }
            check(jobs, "the bass has not the job of its way");
            check(plays, "the song plays another way than the session thinks, or the bass is no synth");
            check(met[BandWay::cruising] == cruising && met[BandWay::galloping] == galloping && met[BandWay::machine] == machine, "the synths do not take the sounds of the way");
            // the rough way has its own tempo and a drone or a dark pad under it; an untouched tempo goes with the variant, one set by hand or rolled stays
            {
                const auto bpm = [&] { return Json::parse(s.track()).at("bpm").get<int>(); };
                const auto first = [&](BandWay way, int from = 1) { int v = from; while (wayOf(v) != way) ++v; return v; };
                const int rough = first(BandWay::machine), calm = first(BandWay::cruising);
                int synths = 0, drones = 0;
                for (int v = 1; v <= 200; ++v) {
                    if (wayOf(v) != BandWay::machine) continue;
                    variant(s, v);
                    const Json now = Json::parse(s.state());
                    const Json pad = now.at("synths").value("pad", Json::object());
                    ++synths;
                    drones += now.at("track").at("jobs").value("pad", "pad") == "follow";
                    check(bpm() == 132 && pad.value("auto", false) && (now.at("track").at("jobs").value("pad", "pad") == "follow" || pad.at("preset").at("id") == "dark-pad"), "the rough way " + std::to_string(v) + " has another tempo or pad");
                }
                check(drones > 0.4 * synths && drones < synths, "the rough way's drone comes " + std::to_string(drones) + " of " + std::to_string(synths) + " times");
                variant(s, calm);
                check(bpm() == 104, "the tempo of the rough way stays with a calm one");
                go(s, { { "action", "setTempo" }, { "bpm", 110 }, { "from", "play" } });
                variant(s, rough);
                check(bpm() == 110, "a new variant takes the tempo set by hand");
                style(s, "rock");
                style(s, "synthwave");
                check(bpm() == 132, "the style begins at another tempo than its way's");
                go(s, { { "action", "setMeter" }, { "meter", "6/8" } });
                const int turned = bpm();
                variant(s, calm);
                check(turned == 88 && bpm() == 69, "in 6/8 the tempo does not go with the way: " + std::to_string(turned) + ", " + std::to_string(bpm()));
                go(s, { { "action", "setMeter" }, { "meter", "4/4" } });
                variant(s, 1);
                for (const auto& [v, low, high] : { std::tuple(rough, 124, 144), std::tuple(calm, 88, 124) }) for (const double draw : { 0.0, 0.9999 }) {
                    SequenceStorage fresh;
                    btg::Session dice(fresh);
                    go(dice, { { "action", "start" }, { "variant", rough + calm - v } });
                    go(dice, { { "action", "setStyle" }, { "style", "synthwave" }, { "from", "start" } });
                    go(dice, { { "action", "surprise" }, { "variant", v }, { "style", 0.1 }, { "tempo", draw }, { "scale", 0.1 }, { "root", 0.1 } });
                    check(Json::parse(dice.track()).at("bpm") == (draw < 0.5 ? low : high), "the surprise rolls another way's tempo: " + Json::parse(dice.track()).at("bpm").dump());
                    go(dice, { { "action", "newVariant" }, { "variant", v == rough ? calm : rough } });
                    check(Json::parse(dice.track()).at("bpm") == (draw < 0.5 ? low : high), "a new variant takes the rolled tempo");
                    // chosen on the start page it stays, whatever the way
                    go(dice, { { "action", "setTempo" }, { "bpm", 104 }, { "from", "start" } });
                    go(dice, { { "action", "newVariant" }, { "variant", calm } });
                    go(dice, { { "action", "newVariant" }, { "variant", rough } });
                    check(Json::parse(dice.track()).at("bpm") == 104, "a new variant takes the start page's tempo");
                    // with the style chosen after it, it is the style's again
                    go(dice, { { "action", "setStyle" }, { "style", "synthwave" }, { "from", "start" } });
                    go(dice, { { "action", "newVariant" }, { "variant", calm } });
                    const Json slow = Json::parse(dice.track()).at("bpm");
                    go(dice, { { "action", "newVariant" }, { "variant", rough } });
                    check(slow == 104 && Json::parse(dice.track()).at("bpm") == 132, "the start page's tempo holds the way's for good");
                }
                // it is the style's by where it comes from, not by its number: set by hand or rolled, 104 stays; a profile and the last session know which it was
                {
                    SequenceStorage kept;
                    btg::Session a(kept);
                    const auto tempoOf = [](const btg::Session& x) { return Json::parse(x.track()).at("bpm").get<int>(); };
                    const auto save = [&](const char* id, const Json& parts) { go(a, { { "action", "profileSelect" }, { "key", "session" } }); go(a, { { "action", "saveProfile" }, { "name", id }, { "folder", nullptr }, { "parts", parts }, { "id", id } }); };
                    const auto load = [&](const char* id) { go(a, { { "action", "profileSelect" }, { "key", id } }); go(a, { { "action", "loadProfile" } }); };
                    const Json all = Json::array({ "tempo", "rhythm", "style", "variant" });
                    go(a, { { "action", "start" }, { "variant", calm } });
                    style(a, "synthwave");
                    save("styled", all);
                    variant(a, rough);
                    save("number", Json::array({ "variant" }));
                    go(a, { { "action", "setTempo" }, { "bpm", 104 }, { "from", "play" } });
                    variant(a, calm);
                    save("hand", all);
                    variant(a, rough);
                    check(tempoOf(a) == 104, "104 set by hand passes for the style's tempo");
                    go(a, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 1 } });
                    btg::Session b(kept);
                    go(b, { { "action", "start" }, { "variant", 1 } });
                    go(b, { { "action", "resume" }, { "playing", nullptr } });
                    variant(b, calm);
                    variant(b, rough);
                    check(tempoOf(b) == 104, "the last session forgets that the tempo was set by hand");
                    style(a, "rock");
                    load("styled");
                    const int before = tempoOf(a);
                    load("number");
                    check(before == 104 && tempoOf(a) == 132, "a profile's variant does not bring its way's tempo, or the profile forgets that the tempo is the style's");
                    style(a, "rock");
                    load("hand");
                    variant(a, rough);
                    check(tempoOf(a) == 104, "a profile forgets that the tempo was set by hand");
                    // in a style without tempi of its ways it means nothing
                    load("styled");
                    save("plain", Json::array({ "tempo" }));
                    style(a, "rock");
                    load("plain");
                    variant(a, rough);
                    check(tempoOf(a) == 104, "rock takes the tempo of a profile away");
                }
            }
            go(s, { { "action", "setVoice" }, { "layer", "bass" }, { "id", "sample" }, { "variant", "finger" } });
            variant(s, variantOf(true));
            const std::string eighths = jobOf(s);
            variant(s, variantOf(false));
            check(eighths == "seq8" && jobOf(s) == "seq16", "a bass chosen by hand no longer plays the way");
            go(s, { { "action", "setJob" }, { "layer", "bass" }, { "job", "line" } });
            variant(s, variantOf(true));
            check(jobOf(s) == "line", "a new variant takes the bass' job chosen by hand");
            style(s, "country");
            check(jobOf(s) == "line" && Json::parse(s.track()).at("band") == 3, "country keeps something of synthwave");
            style(s, "synthwave");
            check(jobOf(s) == "seq8", "the choice by hand outlives its style");
            // a profile of the song: all of it, in another song; with the voices alone the job comes along
            go(s, { { "action", "saveProfile" }, { "name", "W" }, { "folder", nullptr }, { "parts", Json::array({ "rhythm", "style", "sound", "voices" }) }, { "id", "w" } });
            style(s, "rock");
            check(jobOf(s) == "line", "the bass' sequence outlives its style");
            variant(s, 5);
            check(jobOf(s) == "line", "rock rolls the bass a sequence");
            go(s, { { "action", "profileSelect" }, { "key", "w" } });
            go(s, { { "action", "loadProfile" } });
            check(jobOf(s) == "seq8" && Json::parse(s.track()).at("band") == 6, "a profile does not bring synthwave's plan and job");
            // the bass' part ends with the style also where a profile takes it away, and where a profile brings it to another style
            const auto save = [&](const char* id, const Json& parts) { go(s, { { "action", "profileSelect" }, { "key", "session" } }); go(s, { { "action", "saveProfile" }, { "name", id }, { "folder", nullptr }, { "parts", parts }, { "id", id } }); };
            const auto load = [&](const char* id) { go(s, { { "action", "profileSelect" }, { "key", id } }); go(s, { { "action", "loadProfile" } }); };
            save("voiced", Json::array({ "sound", "voices" }));
            style(s, "funk");
            save("plain", Json::array({ "tempo", "rhythm", "style" }));
            style(s, "synthwave");
            variant(s, variantOf(false));
            load("plain");
            variant(s, 7);
            check(Json::parse(s.state()).at("style") == "funk" && jobOf(s) == "line", "the bass' sequence outlives the style a profile took away");
            load("voiced");
            variant(s, 8);
            check(Json::parse(s.state()).at("style") == "funk" && jobOf(s) == "line", "the bass' sequence a profile brought stays in another style");
            // a knob of the bass' synth keeps the sound, not the part
            style(s, "synthwave");
            variant(s, variantOf(true));
            go(s, { { "action", "setSynthValue" }, { "layer", "bass" }, { "key", "cutoff" }, { "value", 1 } });
            variant(s, variantOf(false));
            check(jobOf(s) == "seq16" && Json::parse(s.state()).at("synths").at("bass").at("values").at("cutoff") == 1, "a turned knob takes the bass its way, or the variant the knob");
            // without the automatic choice the bass plays its way on the style's own voice
            style(s, "rock");
            go(s, { { "action", "setNamSettings" }, { "probe", "mix" }, { "quality", "lite" }, { "auto", false } });
            style(s, "synthwave");
            variant(s, variantOf(false));
            check(jobOf(s) == "seq16" && btg::detail::completeVoices(Json::parse(s.state()).at("track").at("voices")).at("bass") == Json({ { "id", "synth" }, { "variant", "classic" } }), "without the automatic choice the bass has no part of its way, or a synth");
        }
        // a profile of the sound alone: its values, never the song's voice and job, nor what the song knows about them
        {
            const auto padOf = [](const btg::Session& s) { return btg::detail::completeJobs(Json::parse(s.state()).at("track").at("jobs")).at("pad").get<std::string>(); };
            const auto go = [](btg::Session& s, const Json& a) { return s.apply(a.dump()); };
            const auto padSynth = [](const btg::Session& s) { return Json::parse(s.state()).value("synths", Json::object()).value("pad", Json::object()); };
            const auto load = [&](btg::Session& s, const char* id) { go(s, { { "action", "profileSelect" }, { "key", id } }); go(s, { { "action", "loadProfile" } }); };
            const auto save = [&](btg::Session& s, const char* id) { go(s, { { "action", "profileSelect" }, { "key", "session" } }); go(s, { { "action", "saveProfile" }, { "name", id }, { "folder", nullptr }, { "parts", Json::array({ "sound" }) }, { "id", id } }); };
            const auto variant = [&](btg::Session& s, int v) { go(s, { { "action", "newVariant" }, { "variant", v } }); };
            SequenceStorage st;
            int first = 1; // a song whose pad never had a synth
            for (;; ++first) { SequenceStorage own; btg::Session s(own); go(s, { { "action", "start" }, { "variant", first } }); if (!padSynth(s).contains("values")) break; }
            btg::Session s(st);
            go(s, { { "action", "start" }, { "variant", first } });
            go(s, { { "action", "setJob" }, { "layer", "pad" }, { "job", "stay" } });
            save(s, "flags"); // the pad has no synth here, only the choice by hand
            go(s, { { "action", "setVoice" }, { "layer", "pad" }, { "id", "modeld" }, { "variant", "poly" } });
            go(s, { { "action", "setSynthValue" }, { "layer", "pad" }, { "key", "cutoff" }, { "value", 1 } });
            save(s, "turned");
            const Json turned = padSynth(s).at("values");
            load(s, "flags");
            check(padSynth(s).value("values", Json()) == turned, "a sound profile without the pad's synth takes the song's");
            go(s, { { "action", "setJob" }, { "layer", "pad" }, { "job", "pad" } });
            go(s, { { "action", "setVoice" }, { "layer", "pad" }, { "id", "sample" }, { "variant", "strings" } });
            go(s, { { "action", "setStyle" }, { "style", "dreamy" }, { "from", "play" } });
            int hit = 0, miss = 0;
            for (int v = 1; v <= 60 && (hit == 0 || miss == 0); ++v) { variant(s, v); (padOf(s) == "follow" ? hit : miss) = v; }
            variant(s, hit);
            const Json rolled = padSynth(s);
            load(s, "turned");
            const Json now = padSynth(s);
            check(json::parse(now.at("values").dump()) == json::parse(turned.dump()) && now.value("auto", false) && now.value("before", Json()) == rolled.at("before") && now.contains("jobBefore"), "a sound profile makes the rolled drone the user's: " + now.dump());
            variant(s, miss);
            check(padOf(s) == "pad", "the rolled drone outlives the next variant after a sound profile");
            variant(s, hit);
            go(s, { { "action", "setJob" }, { "layer", "pad" }, { "job", "stay" } });
            load(s, "turned");
            variant(s, miss); variant(s, hit);
            check(padOf(s) == "stay", "a sound profile forgets the pad's job chosen by hand");
        }
        // the sound sample of a layer's synth (Task 8): a short song on that layer alone, on the Model D with the session's values and sound; nothing changes
        {
            SequenceStorage st;
            btg::Session s(st);
            s.apply(R"({"action":"start","variant":2})");
            s.apply(R"({"action":"setVoice","layer":"bass","id":"modeld","variant":"mono"})");
            s.apply(R"({"action":"setSynthValue","layer":"bass","key":"cutoff","value":1.5})");
            const std::string before = s.state();
            const btg::Session::Probe p = s.probe(R"({"synth":"bass"})");
            const Json track = p.track.empty() ? Json() : Json::parse(p.track), tuning = p.tuning.empty() ? Json() : Json::parse(p.tuning);
            bool alone = track.is_object();
            if (alone) for (auto it = track.at("layers").begin(); it != track.at("layers").end(); ++it) if (it.value().get<bool>() != (it.key() == "bass")) alone = false;
            check(alone && track.at("voices").at("bass") == Json::object({ { "id", "modeld" }, { "variant", "mono" } }) && !track.at("bars").empty(), "the synth's sample is not the bass alone on the Model D");
            check(tuning.is_object() && tuning.at("synth/bass") == Json::parse(s.tuning()).at("synth/bass"), "the synth's sample does not play the session's values");
            check(!p.sound.empty() && s.state() == before, "the synth's sample has no sound, or changes the session");
            check(s.probe(R"({"synth":"drums"})").track.empty() && s.probe(R"({"synth":7})").track.empty(), "a sample for a layer without a synth");
            const btg::Session::Probe lead = s.probe(R"({"synth":"lead"})");
            check(!lead.track.empty() && Json::parse(lead.track).at("voices").at("lead").at("id") == "modeld" && Json::parse(lead.tuning).contains("synth/lead"),
                  "the lead's sample does not play the Model D (its values: the first lead preset)");
        }
        // the final review's findings (2026-12-20): an own preset's id is never given again; a value turned on a synth the style chose holds over new
        // variants; a saved preset of an earlier or later front (a key missing, a key unknown) loads with the front's defaults and its text is kept; a
        // layer without values takes no value; every factory preset sits at the same volume (its level is its trim)
        {
            SequenceStorage st;
            auto s = std::make_unique<btg::Session>(st);
            s->apply(R"({"action":"start","variant":2})");
            s->apply(R"({"action":"setVoice","layer":"bass","id":"modeld","variant":"mono"})");
            for (const char* n : { "A", "B" }) s->apply(Json { { "action", "saveSynthPreset" }, { "layer", "bass" }, { "name", n } }.dump());
            s->apply(R"({"action":"deleteSynthPreset","id":"u2"})");
            s->apply(R"({"action":"saveSynthPreset","layer":"bass","name":"C"})");
            const Json ids = Json::parse(s->derived()).at("synthUser");
            check(ids.size() == 2 && ids[1].at("id") == "u3", "a deleted preset's id is given again");
            auto again = std::make_unique<btg::Session>(st);
            again->apply(R"({"action":"start","variant":2})");
            again->apply(R"({"action":"setVoice","layer":"bass","id":"modeld","variant":"mono"})");
            again->apply(R"({"action":"saveSynthPreset","layer":"bass","name":"D"})");
            check(Json::parse(again->derived()).at("synthUser").back().at("id") == "u4", "the id counter does not survive a restart");
            again->apply(R"({"action":"setVoice","layer":"lead","id":"sample","variant":"guitar"})");
            const Json leadBefore = Json::parse(again->state()).at("synths").at("lead");
            again->apply(R"({"action":"setSynthValue","layer":"lead","key":"cutoff","value":1})");
            again->apply(R"({"action":"resetSynth","layer":"lead"})");
            check(Json::parse(again->state()).at("synths").at("lead") == leadBefore, "a layer without values takes a value");
        }
        {
            SequenceStorage st;
            btg::Session s(st);
            s.apply(R"({"action":"start","variant":1})"); // Funk rolls a synth bass on variant 1
            s.apply(R"({"action":"setSynthValue","layer":"bass","key":"cutoff","value":-2.5})");
            for (const int v : { 10, 2, 11 }) s.apply(Json { { "action", "newVariant" }, { "variant", v } }.dump()); // hits and a miss
            const Json bass = Json::parse(s.state()).at("synths").at("bass");
            check(btg::detail::completeVoices(Json::parse(s.state()).at("track").at("voices")).at("bass").at("id") == "modeld" && bass.at("values").at("cutoff") == -2.5,
                  "a value turned on a synth the style chose is lost on a new variant");
        }
        {
            SequenceStorage st;
            Json values = btg::detail::firstSynthPreset("bass").at("values");
            values.erase("drive");
            values["future"] = 1;
            const std::string text = Json::object({ { "presets", Json::array({ Json::object({ { "id", "u1" }, { "kind", "bass" }, { "name", "Alt" }, { "values", values } }) }) } }).dump();
            st.files["synth.json"] = text;
            btg::Session s(st);
            s.apply(R"({"action":"start","variant":2})");
            const Json user = Json::parse(s.derived()).at("synthUser");
            check(user.size() == 1 && user[0].at("values").contains("drive") && !user[0].at("values").contains("future"), "a preset of another front is dropped or not filled in");
            s.apply(R"({"action":"setVoice","layer":"bass","id":"modeld","variant":"mono"})");
            s.apply(R"({"action":"saveSynthPreset","layer":"bass","name":"Neu"})");
            check(st.files.count("synth.damaged.json") && st.files.at("synth.damaged.json") == text, "the text of a preset of another front is not kept");
        }
        {
            bool same = true;
            for (const Json& p : btg::detail::synthData().at("presets")) if (p.at("values").at("volume") != btg::detail::synthData().at("presets")[0].at("values").at("volume")) same = false;
            check(same, "the factory presets' volumes differ (their level belongs in their trim)");
        }
    } catch (const std::exception& e) { std::printf("FAIL: the synth check threw: %s\n", e.what()); ++synthWrong; }
    std::printf("synth: %d of %d checks wrong\n", synthWrong, synthChecks);
    // Progressions from blocks (docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md): a pattern, a layout, an ending and a spice, named by a code of four numbers
    int blocksWrong = 0;
    try {
        const Json am = Json::object({ { "root", "A" }, { "mode", "minor" } }), cmaj = Json::object({ { "root", "C" }, { "mode", "major" } }), ador = Json::object({ { "root", "A" }, { "mode", "dorian" } });
        const auto fail = [&](const std::string& what) { std::printf("FAIL: blocks: %s\n", what.c_str()); ++blocksWrong; };
        const auto keyText = [](const Json& key) { return key.at("root").get<std::string>() + " " + key.at("mode").get<std::string>(); };
        const auto bars = [](const std::vector<int>& code, const Json& key, int beats = 4, const char* color = "triads") { return barsFor(Json(code), key, Json(beats), Json(color)); };
        // the chord names per bar, a split bar as "Am|F"
        const auto names = [](const Json& bars) {
            std::string out;
            for (const Json& bar : bars) {
                out += (out.empty() ? "" : " ") + chordName(bar.at("chord")).get<std::string>();
                if (bar.contains("change")) out += "|" + chordName(bar.at("change").at("chord")).get<std::string>();
            }
            return out;
        };
        const auto expect = [&](const std::vector<int>& code, const Json& key, const char* want) {
            const std::string got = names(bars(code, key));
            if (got != want) fail(codeText(Json(code)) + " in " + keyText(key) + " gives " + got + ", not " + want);
        };
        expect({ 7, 0, 0, 0 }, am, "Am F G Am");
        expect({ 7, 1, 0, 0 }, am, "Am Am F F G G Am Am");
        expect({ 7, 2, 0, 0 }, am, "Am|F G|Am");
        expect({ 7, 3, 0, 0 }, am, "Am Am F G|Am");
        expect({ 7, 8, 0, 0 }, am, "Am Am|F G G|Am");
        expect({ 7, 0, 1, 0 }, am, "Am F G Am Am F G E");
        expect({ 7, 0, 2, 0 }, am, "Am F G Am Am F G Am|E");
        expect({ 7, 0, 3, 0 }, am, "Am F G Am Am F G Am|G");
        expect({ 7, 0, 4, 0 }, am, "Am F G Am Am F G G");
        expect({ 7, 0, 5, 0 }, am, "Am F G Am");
        expect({ 7, 2, 1, 0 }, am, "Am|F G|Am Am|F E");
        expect({ 7, 2, 2, 0 }, am, "Am|F G|Am Am|F G|E");
        expect({ 7, 0, 0, 1 }, am, "Asus2 F G Asus2");
        expect({ 7, 0, 0, 2 }, am, "Am Fmaj7 G Am");
        expect({ 7, 0, 1, 1 }, am, "Asus2 F G Asus2 Asus2 F G E");
        expect({ 1, 2, 0, 0 }, am, "Am Dm|E");
        expect({ 1, 0, 1, 0 }, ador, "Am D Am G Am D Am E");
        expect({ 3, 0, 0, 3 }, cmaj, "C|E7 Am F G");
        expect({ 1, 0, 0, 3 }, am, "Am Am|A7 Dm E");
        expect({ 3, 0, 4, 3 }, cmaj, "C|E7 Am F G C|E7 Am F F");
        expect({ 1, 0, 0, 4 }, cmaj, "C G Am F|Fm");
        // blocks on a pattern that does not start at home (in A minor 20 is iv-bVI-i-bVII: the ending "home" doubles it and ends on the tonic, the sus2 sits on both; 18 is bVI-bVII-i-i: the layout "wide" holds each step two bars)
        expect({ 20, 0, 5, 1 }, am, "Dm F Asus2 G Dm F Asus2 Asus2");
        expect({ 18, 1, 0, 0 }, am, "F F G G Am Am Am Am");
        // blocks without effect, and meters without a half: the progression before them
        const auto same = [&](const std::vector<int>& code, const std::vector<int>& as, const Json& key, int beats) {
            if (bars(code, key, beats) != bars(as, key, beats)) fail(codeText(Json(code)) + " in " + keyText(key) + " with " + std::to_string(beats) + " beats is not " + codeText(Json(as)) + ": " + names(bars(code, key, beats)));
        };
        same({ 1, 0, 1, 0 }, { 1, 0, 0, 0 }, am, 4);
        same({ 1, 0, 2, 0 }, { 1, 0, 0, 0 }, am, 4);
        same({ 3, 0, 3, 0 }, { 3, 0, 0, 0 }, cmaj, 4);
        same({ 7, 0, 0, 3 }, { 7, 0, 0, 0 }, am, 4);
        same({ 3, 0, 0, 4 }, { 3, 0, 0, 0 }, cmaj, 4);
        same({ 7, 0, 0, 4 }, { 7, 0, 0, 0 }, am, 4);
        same({ 12, 1, 0, 0 }, { 12, 0, 0, 0 }, am, 4);
        same({ 15, 2, 0, 0 }, { 15, 0, 0, 0 }, am, 4);
        same({ 7, 2, 0, 0 }, { 7, 0, 0, 0 }, am, 3);
        same({ 7, 0, 2, 0 }, { 7, 0, 0, 0 }, am, 3);
        same({ 3, 0, 0, 3 }, { 3, 0, 0, 0 }, cmaj, 3);
        if (bars({ 7, 0, 1, 0 }, am, 3).size() != 8) fail("7.0.1.0 in 3/4 is not 8 bars");
        // the colour: before the spice, a chord outside the key keeps its quality
        const auto chordAt = [&](const Json& bars, size_t i) { return chordName(bars.at(i).at("chord")).get<std::string>(); };
        if (bars({ 7, 0, 0, 0 }, am, 4, "sevenths") != colorProgression(bars({ 7, 0, 0, 0 }, am), Json("sevenths"), am)) fail("7.0.0.0 in sevenths is not the triads coloured");
        if (const Json b = bars({ 7, 0, 1, 0 }, am, 4, "sevenths"); chordAt(b, b.size() - 1) != "E7") fail("7.0.1.0 in sevenths ends on " + chordAt(b, b.size() - 1));
        if (const Json b = bars({ 7, 0, 0, 1 }, am, 4, "sevenths"); chordAt(b, 0) != "Asus2") fail("7.0.0.1 in sevenths starts on " + chordAt(b, 0));
        if (bars({ 7, 0, 0, 2 }, am, 4, "sevenths") != bars({ 7, 0, 0, 0 }, am, 4, "sevenths")) fail("majorSevenSix changes the sevenths");
        if (const Json b = barsFor(Json({ 1, 0, 1, 0 }), ador, Json(4), Json("sevenths")); chordAt(b, b.size() - 1) != "E" || chordAt(b, 0) != "Am7") fail("1.0.1.0 in A dorian, sevenths: " + names(b));
        if (const Json b = barsFor(Json({ 3, 0, 0, 3 }), cmaj, Json(4), Json("sevenths")); names(Json::array({ b.at(0) })) != "Cmaj7|E7") fail("3.0.0.3 in C major, sevenths: " + names(b));
        // everything together: every result is a valid track of at most 32 bars, every bar has the beats given, a change lies in the middle, and a meter without a half has none
        int combinations = 0;
        for (const char* mode : { "minor", "major", "dorian", "phrygian", "lydian", "mixolydian" }) {
            const Json key = Json::object({ { "root", "A" }, { "mode", mode } });
            const Json patterns = codeOptions(Json(), key, Json(4), Json("triads")).at("pattern");
            for (int p = 1; p <= static_cast<int>(patterns.size()); ++p)
                for (int l = 0; l <= 8; ++l)
                    for (int e = 0; e <= 5; ++e)
                        for (int s = 0; s <= 4; ++s)
                            for (const int beats : { 4, 3, 2 })
                                for (const char* color : { "triads", "sevenths", "power" }) {
                                    if (beats == 2 && color != std::string("triads")) continue; // 2/4 only for its lack of a half: the time of the run
                                    ++combinations;
                                    const std::string what = std::to_string(p) + "." + std::to_string(l) + "." + std::to_string(e) + "." + std::to_string(s) + " in A " + mode + ", " + std::to_string(beats) + " beats, " + color;
                                    try {
                                        const Json b = bars({ p, l, e, s }, key, beats, color);
                                        bool shape = b.size() <= 32;
                                        for (const Json& bar : b) shape = shape && bar.at("beats") == beats && (!bar.contains("change") || (beats % 2 == 0 && beats >= 4 && bar.at("change").at("at") == beats / 2));
                                        // 2/4 is no meter of the app; validateTrack does not hold a bar's beats against the meter
                                        const Json errors = trackErrors(normalizedTrack(Json::object({ { "key", key }, { "bars", b }, { "meter", Json::array({ beats == 3 ? 3 : 4, 4 }) }, { "bpm", 100 } })));
                                        if (!shape || !errors.empty()) fail(what + ": " + names(b) + (errors.empty() ? "" : " " + errors.dump()));
                                    } catch (const std::exception& error) { fail(what + " threw: " + error.what()); }
                                }
        }
        // The numbers of before the patterns that start elsewhere, as fixed bounds (not the lists' sizes, so the sum stays when the lists grow): one checksum over the chord names of every
        // combination (a refused one counts as a marker). It guards what a shared number builds; it is never pinned again to make a change pass: a difference means a shared number changed its bars.
        // Pinned again once, on the user's decision of 2026-12-28: the colour "sevenths" gives the VII of natural minor its 7 (G7 in A minor), before it was a maj7.
        {
            btg::test::Fnv sum;
            int counted = 0;
            for (const auto& [mode, patternCount] : std::vector<std::pair<const char*, int>> { { "minor", 17 }, { "major", 11 }, { "dorian", 6 }, { "phrygian", 4 }, { "lydian", 4 }, { "mixolydian", 4 } }) {
                const Json key = Json::object({ { "root", "A" }, { "mode", mode } });
                for (int p = 1; p <= patternCount; ++p)
                    for (int l = 0; l <= 8; ++l)
                        for (int e = 0; e <= 5; ++e)
                            for (int s = 0; s <= 4; ++s)
                                for (const int beats : { 4, 3, 2 })
                                    for (const char* color : { "triads", "sevenths", "power" }) {
                                        if (beats == 2 && color != std::string("triads")) continue;
                                        ++counted;
                                        try { sum.str(names(bars({ p, l, e, s }, key, beats, color))); } catch (const std::exception&) { sum.str("refused"); }
                                    }
            }
            if (counted != 86940 || sum.hex() != "8d98a01b2cf766dc") fail("what the numbers of before the patterns that start elsewhere build changed: sum " + sum.hex() + " over " + std::to_string(counted) + " combinations");
        }
        // the code
        const auto normal = [&](const Json& code, const Json& key, const Json& want) { if (normalizeCode(code, key) != want) fail("normalizeCode(" + code.dump() + ") is " + normalizeCode(code, key).dump() + ", not " + want.dump()); };
        normal(Json::array({ 7 }), am, Json::array({ 7, 0, 0, 0 }));
        normal(Json::array({ 7, 1 }), am, Json::array({ 7, 1, 0, 0 }));
        normal(Json::array({ 17, 8, 5, 4 }), am, Json::array({ 17, 8, 5, 4 }));
        for (const Json& bad : { Json::array({ 0, 0, 0, 0 }), Json::array({ 32 }), Json::array({ 7, 9 }), Json::array({ 7, 0, 6 }), Json::array({ 7, 0, 0, 5 }), Json::array({ 7, 0, 0, 0, 0 }), Json::array(),
                                 Json::array({ 7, 0.5 }), Json::array({ -1 }), Json("7.1") }) {
            normal(bad, am, Json());
            try { barsFor(bad, am, Json(4), Json("triads")); fail("barsFor takes " + bad.dump()); } catch (const std::invalid_argument&) {}
        }
        if (codeText(Json::array({ 7, 3, 1, 2 })) != "7.3.1.2") fail("codeText of 7,3,1,2 is " + codeText(Json::array({ 7, 3, 1, 2 })));
        const auto parsed = [&](const char* text, const Json& want) { if (parseCode(text) != want) fail(std::string("parseCode(\"") + text + "\") is " + parseCode(text).dump()); };
        parsed("12.3", Json::array({ Json::array({ 12, 3 }) }));
        parsed(" 7.1 ", Json::array({ Json::array({ 7, 1 }) }));
        parsed("7", Json::array({ Json::array({ 7 }) }));
        for (const char* bad : { "", "12.", ".3", "a.b", "1.2.3.4.5", "12345", "1,2" }) parsed(bad, Json());
        // rolling a code
        int differ = 0, layouts = 0;
        for (int roll = 1; roll <= 200; ++roll) {
            const auto rolled = [&](const Json& style, double richness, int beats = 4) { return rollCode(am, Json(beats), Json("triads"), roll, style, richness); };
            const Json none = rolled("funk", 0), half = rolled("funk", 0.5), full = rolled("funk", 1);
            const std::string at = " (roll " + std::to_string(roll) + ")";
            if (none.at(1) != 0 || none.at(2) != 0 || none.at(3) != 0) fail("funk at richness 0 rolls " + none.dump() + at);
            if (rolled("funk", 0.5) != half) fail("the same roll gives another code" + at);
            if (none.at(0) != half.at(0) || half.at(0) != full.at(0)) fail("the richness changes the pattern: " + none.dump() + " " + half.dump() + " " + full.dump() + at);
            if (half.at(1) != 0 && half.at(1) != full.at(1)) fail("the layout at 0.5 is not the one at 1: " + half.dump() + " " + full.dump() + at);
            for (const Json& code : { none, half, full }) {
                if (normalizeCode(code, am) != code) { fail("rolled " + code.dump() + " is no code" + at); continue; }
                const size_t n = bars(code.get<std::vector<int>>(), am).size(), plain = bars({ code.at(0).get<int>() }, am).size();
                if (n > 8 && n != plain) fail("rolled " + code.dump() + " has " + std::to_string(n) + " bars" + at);
            }
            if (rolled("funk", 1) != rolled("rock", 1)) ++differ;
            if (rolled(Json(), 1).at(1) != 0) ++layouts;
            if (const Json blues = rolled("blues", 1); blues.at(2) != 0 || blues.at(1) == 1 || blues.at(1) == 5 || blues.at(1) == 6 || blues.at(3) == 1) fail("blues rolls " + blues.dump() + at);
            if (const Json hard = rolled("hardrock", 1); hard.at(3) != 0) fail("hardrock rolls " + hard.dump() + at);
            // in 3/4 no bar is split; a layout with split bars fits where they merge (pushPull on Am Am Dm E is Am Dm Am E), so it is not "only 0, 1, 5 or 6"
            if (const Json three = rolled("rock", 1, 3); !(three.at(2) == 0 || three.at(2) == 1 || three.at(2) == 4 || three.at(2) == 5) || names(bars(three.get<std::vector<int>>(), am, 3)).find('|') != std::string::npos)
                fail("rock in 3/4 rolls " + three.dump() + at);
        }
        if (differ < 100) fail("funk and rock roll different codes in only " + std::to_string(differ) + " of 200");
        if (layouts < 130) fail("without a style only " + std::to_string(layouts) + " of 200 codes have a layout");
        // the options of each place
        const auto entry = [](const Json& options, const char* list, const char* id) { for (const Json& o : options.at(list)) if (o.at("id") == id) return o; return Json(); };
        const auto applies = [&](const Json& options, const char* list, const char* id) { return entry(options, list, id).at("applies").get<bool>(); };
        const Json plain = codeOptions(Json({ 7, 0, 0, 0 }), am, Json(4), Json("triads"));
        if (plain.at("pattern").size() != 31 || plain.at("pattern").at(6).at("name") != "i-bVI-bVII-i" || plain.at("pattern").at(6).at("n") != 7) fail("the patterns of A minor: " + plain.at("pattern").dump());
        bool allLayouts = plain.at("layout").size() == 9;
        for (const Json& o : plain.at("layout")) allLayouts = allLayouts && o.at("applies") == true;
        if (!allLayouts) fail("the layouts of 7.0.0.0: " + plain.at("layout").dump());
        if (const Json first = plain.at("ending").at(0); first.at("n") != 0 || first.at("id") != "plain" || first.at("applies") != true || !first.at("why").is_null()) fail("the first ending is " + first.dump());
        if (applies(plain, "ending", "home") || !applies(plain, "ending", "turnV")) fail("the endings of 7.0.0.0: " + plain.at("ending").dump());
        if (!applies(plain, "spice", "susHome") || !applies(plain, "spice", "majorSevenSix") || applies(plain, "spice", "secondaryDominant") || applies(plain, "spice", "minorFour")) fail("the spices of 7.0.0.0: " + plain.at("spice").dump());
        if (applies(codeOptions(Json({ 7, 0, 0, 0 }), am, Json(4), Json("sevenths")), "spice", "majorSevenSix")) fail("majorSevenSix applies to sevenths");
        if (!applies(codeOptions(Json({ 3, 0, 0, 0 }), cmaj, Json(4), Json("triads")), "spice", "secondaryDominant") || applies(codeOptions(Json({ 3, 0, 0, 0 }), cmaj, Json(3), Json("triads")), "spice", "secondaryDominant"))
            fail("secondaryDominant on 3.0.0.0 in C major: applies in 4/4, not in 3/4");
        if (const Json three = codeOptions(Json({ 7, 0, 0, 0 }), am, Json(3), Json("triads")); applies(three, "layout", "fast") || !applies(three, "layout", "wide")) fail("the layouts in 3/4: " + three.at("layout").dump());
        const Json none = codeOptions(Json(), am, Json(4), Json("triads"));
        bool noneApplies = none.at("pattern").size() == 31;
        for (const char* list : { "layout", "ending", "spice" }) for (const Json& o : none.at(list)) noneApplies = noneApplies && o.at("applies") == false;
        if (!noneApplies) fail("codeOptions without a code: " + none.dump());
        std::printf("blocks: %d checks wrong (%d combinations of pattern, layout, ending, spice, meter and colour built)\n", blocksWrong, combinations);
    } catch (const std::exception& e) { std::printf("FAIL: the blocks check threw: %s\n", e.what()); ++blocksWrong; std::printf("blocks: %d checks wrong\n", blocksWrong); }
    // code options (docs/superpowers/specs/2026-12-07-panels-design.md section 6): why an entry of the progression's selects does not fit, and the chords it would give
    int codeOptionsWrong = 0;
    try {
        const Json am = Json::object({ { "root", "A" }, { "mode", "minor" } }), cmaj = Json::object({ { "root", "C" }, { "mode", "major" } }), amix = Json::object({ { "root", "A" }, { "mode", "mixolydian" } });
        const auto fail = [&](const std::string& what) { std::printf("FAIL: code options: %s\n", what.c_str()); ++codeOptionsWrong; };
        const auto K = [](const Json& code, const Json& key, int beats = 4, const char* color = "triads") { return codeOptions(code, key, Json(beats), Json(color)); };
        // the bar names as position().progression[].name writes them, a split bar as "G E7"
        const auto namesOf = [](const Json& code, const Json& key, int beats, const char* color) {
            Json out = Json::array();
            for (const Json& bar : barsFor(code, key, Json(beats), Json(color)))
                out.push_back(chordName(bar.at("chord")).get<std::string>() + (bar.contains("change") ? " " + chordName(bar.at("change").at("chord")).get<std::string>() : ""));
            return out;
        };
        const char* const kinds[4] = { "pattern", "layout", "ending", "spice" };
        const std::set<std::string> reasons = { "mode", "steps", "patternSplit", "needsHalf", "same", "tooLong" };
        // the sample: every pattern of A minor and C major with each place alone set to each of its entries, 4/4, triads and sevenths
        int codes = 0;
        for (const Json& key : { am, cmaj })
            for (const char* color : { "triads", "sevenths" }) {
                const Json none = K(Json(), key);
                for (int p = 1; p <= static_cast<int>(none.at("pattern").size()); ++p)
                    for (size_t place = 1; place < 4; ++place)
                        for (int n = place == 1 ? 0 : 1; n < static_cast<int>(none.at(kinds[place]).size()); ++n) { // the pattern alone once
                            Json code = Json::array({ p, 0, 0, 0 });
                            code[place] = n;
                            ++codes;
                            const Json options = K(code, key, 4, color);
                            const std::string at = codeText(code) + " in " + key.at("root").get<std::string>() + " " + key.at("mode").get<std::string>() + ", " + color;
                            for (size_t k = 0; k < 4; ++k)
                                for (const Json& o : options.at(kinds[k])) {
                                    Json with = code;
                                    with[k] = o.at("n");
                                    const std::string what = std::string(kinds[k]) + " " + o.at("n").dump() + " of " + at;
                                    if (k == 0) { if (o.at("names") != namesOf(with, key, 4, color)) fail(what + ": names " + o.at("names").dump()); continue; }
                                    if (o.at("applies") == true) {
                                        if (!o.at("why").is_null() || o.at("names") != namesOf(with, key, 4, color)) fail(what + " fits, but why " + o.at("why").dump() + ", names " + o.at("names").dump());
                                    } else if (!o.at("names").is_null() || !o.at("why").is_string() || !reasons.contains(o.at("why").get<std::string>()))
                                        fail(what + " does not fit, but why " + o.at("why").dump() + ", names " + o.at("names").dump());
                                }
                        }
            }
        // without a code no block fits and none has a reason; a pattern gives the pattern alone
        for (const Json& key : { am, cmaj }) {
            const Json none = K(Json(), key);
            for (const Json& o : none.at("pattern"))
                if (o.at("names") != namesOf(Json::array({ o.at("n") }), key, 4, "triads")) fail("pattern " + o.at("n").dump() + " without a code: " + o.at("names").dump());
            for (size_t k = 1; k < 4; ++k)
                for (const Json& o : none.at(kinds[k]))
                    if (o.at("applies") != false || !o.at("why").is_null() || !o.at("names").is_null()) fail(std::string(kinds[k]) + " without a code: " + o.dump());
        }
        // one case per reason; tooLong: today no code makes more than 32 bars (a pattern has at most 12 steps, an ending doubles it, a layout makes at most 8 of 4)
        const auto why = [&](const Json& code, const Json& key, const char* kind, int n, const char* want, int beats = 4, const char* color = "triads") {
            const Json o = K(code, key, beats, color).at(kind).at(static_cast<size_t>(n));
            if (o.at("why") != want || o.at("applies") != false) fail(std::string(kind) + " " + std::to_string(n) + " on " + code.dump() + " in " + key.at("mode").get<std::string>() + ", " + std::to_string(beats) + " beats, " + color + ": " + o.dump() + ", not " + want);
        };
        why(Json::array({ 12 }), am, "layout", 1, "steps");
        why(Json::array({ 16 }), am, "layout", 1, "patternSplit");
        why(Json::array({ 1 }), am, "layout", 2, "needsHalf", 3);
        why(Json::array({ 7 }), am, "ending", 2, "needsHalf", 3);
        why(Json::array({ 1 }), am, "ending", 2, "same", 3); // pattern 1 ends on V already: halfV changes nothing before it would split the bar
        why(Json::array({ 1 }), am, "spice", 3, "needsHalf", 3);
        why(Json::array({ 1 }), amix, "ending", 1, "mode");
        why(Json::array({ 1 }), am, "spice", 4, "mode");
        why(Json::array({ 6 }), am, "ending", 5, "same");
        why(Json::array({ 7 }), am, "spice", 2, "same", 4, "sevenths");
        std::printf("code options: %d checks wrong (%d codes)\n", codeOptionsWrong, codes);
    } catch (const std::exception& e) { std::printf("FAIL: the code options check threw: %s\n", e.what()); ++codeOptionsWrong; std::printf("code options: %d checks wrong\n", codeOptionsWrong); }
    // chord span (docs/superpowers/specs/2026-12-07-panels-design.md section 6 point 3): position().span, from which beat to which the sounding chord lasts, by the one
    // rule of next and countdown: equal chords in a row are one, across bar lines, the loop's seam and the boundary of two parts
    int spanWrong = 0;
    try {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: chord span: %s\n", what.c_str()); ++spanWrong; };
        // a song in A minor, 4/4, triads, of the pattern n, with the form's template (off: the progression runs over the whole length)
        const auto song = [](btg::Session& session, int pattern, const char* form) {
            const auto act = [&](const Json& a) { session.apply(a.dump()); };
            act({ { "action", "start" }, { "variant", 5 } });
            act({ { "action", "setRoot" }, { "root", "A" }, { "from", "play" } });
            act({ { "action", "setScale" }, { "scale", "minor" }, { "from", "play" } });
            act({ { "action", "setMeter" }, { "meter", "4/4" } });
            act({ { "action", "setChordColor" }, { "color", "triads" } });
            act({ { "action", "setFormTemplate" }, { "template", form } });
            act({ { "action", "setProgressionCount" }, { "count", 1 } });
            act({ { "action", "setProgressionCode" }, { "code", Json::array({ pattern }) } });
            return Json::parse(session.state()).at("loopBars").get<double>() * 4;
        };
        const auto span = [](double from, double to) { return Json::object({ { "from", from }, { "to", to } }); };
        const auto expect = [&](btg::Session& session, const std::string& what, double beats, const Json& want, const char* nextName = nullptr) {
            const Json p = Json::parse(session.position(beats));
            if (p.at("span") != want || (nextName != nullptr && p.at("nextName") != nextName))
                fail(what + ": position(" + Json(beats).dump() + ") has the span " + p.at("span").dump() + " and next " + p.at("nextName").dump() + ", not " + want.dump() + (nextName != nullptr ? std::string(" and ") + nextName : ""));
        };
        {
            SequenceStorage storage;
            btg::Session session(storage);
            song(session, 1, "off"); // Am Am Dm E
            expect(session, "1", 0, span(0, 8), "Dm");
            expect(session, "1", 7.5, span(0, 8), "Dm");
            expect(session, "1", 8, span(8, 12));
            expect(session, "1", 12, span(12, 16), "Am");
            expect(session, "1", 16, span(16, 24));
            for (int k = 0; k < 3; ++k) session.apply(R"({"action":"removeChord","index":1})"); // the progression by hand down to one bar: Am alone
            const Json p = Json::parse(session.position(5));
            if (Json::parse(session.track()).at("bars").size() != 1 || !p.at("span").is_null() || !p.at("next").is_null() || !p.at("countdown").is_null())
                fail("one chord alone: span " + p.at("span").dump() + ", next " + p.at("next").dump() + ", countdown " + p.at("countdown").dump());
            // several bars, all of the same chord (Am Am Am): no change ever comes, so no span, no next, no countdown, in every bar and across the bar lines
            for (int k = 0; k < 2; ++k) session.apply(R"({"action":"addChord","root":"A","quality":"min"})");
            if (Json::parse(session.track()).at("bars").size() != 3) fail("all the same chord: the progression has " + Json(Json::parse(session.track()).at("bars").size()).dump() + " bars, not 3");
            for (const double beats : { 0.0, 3.5, 4.0, 7.99, 9.0, 11.5, 12.0, 30.0 }) {
                const Json q = Json::parse(session.position(beats));
                if (q.at("name") != "Am" || !q.at("span").is_null() || !q.at("next").is_null() || !q.at("countdown").is_null())
                    fail("all the same chord at " + Json(beats).dump() + ": name " + q.at("name").dump() + ", span " + q.at("span").dump() + ", next " + q.at("next").dump() + ", countdown " + q.at("countdown").dump());
            }
        }
        {
            SequenceStorage storage;
            btg::Session session(storage);
            const double length = song(session, 6, "off"); // Am Dm E Am: the last bar is the first's chord
            expect(session, "6", 0, span(0, 4));            // at the very start the chord began at 0
            for (const double beats : { 12.0, 16.0, 19.9 }) expect(session, "6", beats, span(12, 20));
            for (const double beats : { length - 4, length - 0.5, length, length + 3.5 }) expect(session, "6 across the seam", beats, span(length - 4, length + 4));
        }
        {
            SequenceStorage storage;
            btg::Session session(storage);
            song(session, 16, "off"); // Am | Dm G | Am | Dm G
            expect(session, "16", 4, span(4, 6), "G");
            expect(session, "16", 6, span(6, 8));
            expect(session, "16", 8, span(8, 12));
        }
        // the sample: with the form's templates and without, every beat and half beat of the song
        int checked = 0, boundaries = 0;
        for (const int pattern : { 1, 6, 16 })
            for (const char* form : { "off", "jam", "pop", "buildDrop", "blues", "rock" }) {
                SequenceStorage storage;
                btg::Session session(storage);
                const double length = song(session, pattern, form);
                const std::string at = std::to_string(pattern) + ", form " + form;
                Json before;
                for (double beats = 0; beats < length; beats += 0.5) {
                    const Json p = Json::parse(session.position(beats));
                    const std::string here = at + ", position(" + Json(beats).dump() + ")";
                    ++checked;
                    if (p.at("span").is_null() || p.at("next").is_null()) { fail(here + ": span " + p.at("span").dump() + ", next " + p.at("next").dump()); continue; }
                    const double from = p.at("span").at("from").get<double>(), to = p.at("span").at("to").get<double>(), beat = p.at("beat").get<double>();
                    if (!(from <= beat && beat < to)) fail(here + ": beat " + p.at("beat").dump() + " outside " + p.at("span").dump());
                    if (p.at("countdown") != Json(std::max(1.0, std::ceil(to - beats)))) fail(here + ": countdown " + p.at("countdown").dump() + " for the span " + p.at("span").dump());
                    if (Json::parse(session.position(to)).at("name") != p.at("nextName")) fail(here + ": at " + Json(to).dump() + " sounds not " + p.at("nextName").dump());
                    if (from > 0 && Json::parse(session.position(from - 0.5)).at("name") == p.at("name")) fail(here + ": before " + Json(from).dump() + " sounds " + p.at("name").dump() + " too");
                    // a boundary of two parts at which the same chord sounds on: the span runs through it
                    if (!before.is_null() && !p.at("part").is_null() && std::fmod(beats, 4) == 0 && before.at("part") != p.at("part") && before.at("name") == p.at("name")) {
                        ++boundaries;
                        if (before.at("span") != p.at("span") || !(from < beats)) fail(here + ": at the boundary of two parts the span " + before.at("span").dump() + " becomes " + p.at("span").dump());
                    }
                    // between two whole beats nothing changes: the video export asks once per beat (AvExport.cpp)
                    if (beats != std::floor(beats) && (p != before || Json::parse(session.position(beats + 0.49998)) != p)) fail(here + ": another position within the beat");
                    before = p;
                }
            }
        if (boundaries == 0) fail("no boundary of two parts in the sample at which the same chord sounds on");
        std::printf("chord span: %d checks wrong (%d places, %d boundaries of two parts with the same chord)\n", spanWrong, checked, boundaries);
    } catch (const std::exception& e) { std::printf("FAIL: the chord span check threw: %s\n", e.what()); ++spanWrong; std::printf("chord span: %d checks wrong\n", spanWrong); }
    // outside track (progressions from blocks): a chord outside the key (E7 before Am in C major, Fm after F) is a valid chord, and the chord colours leave it as it is
    int outsideKeyWrong = 0;
    try {
        const auto check = [&](bool ok, const char* what) { if (!ok) { std::printf("FAIL: outside track: %s\n", what); ++outsideKeyWrong; } };
        const auto chord = [](const char* root, const char* quality) { return Json::object({ { "root", root }, { "quality", quality } }); };
        const auto bar = [&](const char* root, const char* quality) { return Json::object({ { "chord", chord(root, quality) }, { "beats", 4 } }); };
        const Json cmaj = Json::object({ { "root", "C" }, { "mode", "major" } }), am = Json::object({ { "root", "A" }, { "mode", "minor" } }), ador = Json::object({ { "root", "A" }, { "mode", "dorian" } });
        const auto errorsOf = [&](const Json& bars) { return trackErrors(normalizedTrack(Json::object({ { "key", cmaj }, { "bars", bars }, { "meter", Json::array({ 4, 4 }) }, { "bpm", 100 } }))); };
        const auto codes = [](const Json& errors) { std::string all; for (const Json& e : errors) all += e.at("code").get<std::string>() + " "; return all; };
        check(errorsOf(Json::array({ bar("C", "maj"), bar("E", "dom7"), bar("A", "min"), bar("F", "min") })).empty(), "C E7 Am Fm in C major is no valid track");
        Json split = bar("C", "maj");
        split["change"] = Json::object({ { "at", 2 }, { "chord", chord("E", "dom7") } });
        check(errorsOf(Json::array({ split })).empty(), "C|E7 in C major is no valid track");
        check(codes(errorsOf(Json::array({ bar("C", "nope") }))) == "unknownQuality ", "a chord of the quality nope is not unknownQuality alone");
        split["change"]["at"] = 4;
        check(codes(errorsOf(Json::array({ split }))) == "badChange ", "a second chord at beats is not badChange alone");
        const auto colored = [&](const char* root, const char* quality, const char* color, const Json& key) { const Json c = colorChord(chord(root, quality), Json(color), key); return c.at("root").get<std::string>() + c.at("quality").get<std::string>(); };
        check(colored("E", "dom7", "sevenths", cmaj) == "Edom7", "E7 in C major coloured as sevenths is not E7");
        check(colored("F", "min", "power", cmaj) == "Fmin", "Fm in C major coloured as power is not Fm");
        check(colored("E", "maj", "sevenths", ador) == "Emaj", "E in A dorian coloured as sevenths is not E");
        check(colored("E", "maj", "sevenths", am) == "Edom7", "E in A minor coloured as sevenths is not E7");
        check(colored("A", "min", "sevenths", am) == "Amin7", "Am in A minor coloured as sevenths is not Am7");
        check(colored("A", "sus2", "sevenths", am) == "Amin7", "Asus2 in A minor coloured as sevenths is not Am7");
        // a profile whose harmony holds E7 in C major is imported and loads with that bar
        const std::string file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "E7" },
                                                { "parts", Json::object({ { "harmony", Json::object({ { "key", cmaj }, { "meter", Json::array({ 4, 4 }) },
                                                                                                      { "bars", Json::array({ bar("C", "maj"), bar("E", "dom7"), bar("A", "min"), bar("F", "maj") }) } }) } }) } }).dump();
        SequenceStorage st;
        btg::Session s(st);
        s.apply(R"({"action":"profileSelect","key":"mine"})");
        s.apply(json { { "action", "importProfile" }, { "from", "text" }, { "text", file }, { "ids", json::array({ "e7" }) } }.dump());
        s.apply(R"({"action":"profileSelect","key":"e7"})");
        s.apply(R"({"action":"loadProfile"})");
        const Json bars = Json::parse(s.track()).at("bars");
        check(bars.size() == 4 && bars[1].at("chord") == chord("E", "dom7"), "the profile with E7 in C major does not load with that bar");
        check(Json::parse(s.state()).at("errors").empty(), "after loading the profile with E7 in C major state().errors is not empty");
    } catch (const std::exception& e) { std::printf("FAIL: outside track threw: %s\n", e.what()); ++outsideKeyWrong; }
    std::printf("outside track: %d of 12 checks wrong\n", outsideKeyWrong);
    // track progressions (docs/superpowers/specs/2026-12-08-mehrere-folgen-design.md section 1): track.bars holds the bars of all progressions one after the other,
    // track.progressions where each starts and how long it is, and a part of the form names the one it plays (section.progression; none or one that is not there: 0)
    int progressionsWrong = 0;
    try {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: track progressions: %s\n", what.c_str()); ++progressionsWrong; };
        const auto bar = [](const char* root, const char* quality) { return Json::object({ { "chord", Json::object({ { "root", root }, { "quality", quality } }) }, { "beats", 4 } }); };
        const Json bars = Json::array({ bar("A", "min"), bar("A", "min"), bar("D", "min"), bar("E", "maj"), bar("F", "maj"), bar("G", "maj"), bar("A", "min"), bar("A", "min"),
                                        bar("D", "min"), bar("A", "min"), bar("E", "maj"), bar("A", "min") });
        const auto span = [](Json start, Json length) { return Json::object({ { "start", std::move(start) }, { "length", std::move(length) } }); };
        const Json spans = Json::array({ span(0, 4), span(4, 4), span(8, 4) });
        const auto part = [](const char* type, int length, int progression = -1) {
            Json s = Json::object({ { "type", type }, { "bars", length } });
            if (progression >= 0) s["progression"] = progression;
            return s;
        };
        const auto form = [](std::vector<Json> parts) { return Json::object({ { "sections", Json(std::move(parts)) } }); };
        const auto indices = [&](const Json& f, int from, int to) { // I(from) ... I(to - 1) as text
            const ChordIndex index(bars, f, spans);
            std::string out;
            for (int i = from; i < to; ++i) out += (i > from ? " " : "") + std::to_string(static_cast<int>(index(i)));
            return out;
        };
        const auto expect = [&](const std::string& got, const char* want, const char* what) { if (got != want) fail(std::string(what) + ": " + got + ", not " + want); };
        expect(indices(Json(), 0, 10), "0 1 2 3 0 1 2 3 0 1", "without a form only progression 0 plays");
        const Json abc = form({ part("verse", 8), part("chorus", 8, 1), part("bridge", 4, 2) });
        expect(indices(abc, 0, 8), "0 1 2 3 0 1 2 3", "the verse (no field) plays progression 0");
        expect(indices(abc, 8, 16), "4 5 6 7 4 5 6 7", "the chorus plays progression 1");
        expect(indices(abc, 16, 21), "8 9 10 11 0", "the bridge plays progression 2, then the form begins again");
        expect(indices(form({ part("verse", 8), part("chorus", 2, 1), part("bridge", 4, 2) }), 8, 11), "4 5 8", "a chorus of two bars, the next part from its first bar");
        expect(indices(form({ part("verse", 8), part("chorus", 6, 1) }), 8, 14), "4 5 6 7 4 5", "a chorus of six bars");
        expect(indices(form({ part("verse", 4), part("chorus", 4, 5) }), 4, 8), "0 1 2 3", "a part with an index without a progression plays progression 0");
        const Json roles = progressionRoles(Json::object({ { "bars", bars }, { "length", 20 }, { "form", abc }, { "progressions", spans } }), Json(7));
        if (roles.at(3) != "now" || roles.at(4) != "next") fail("progressionRoles at bar 7: now not on entry 3 or next not on entry 4: " + roles.dump());
        // the generator: the chord event at the start of each bar of a loop is the entry I(bar), also for a part with an index without a progression (it plays 0)
        const auto generated = [&](const Json& f, int length, const std::string& entries) {
            std::ifstream funkFile(std::filesystem::path(argv[1]) / ".." / ".." / "track-funk.json");
            Json track = Json::parse(std::string(std::istreambuf_iterator<char>(funkFile), std::istreambuf_iterator<char>()));
            track["key"] = Json::object({ { "root", "A" }, { "mode", "minor" } });
            track["bars"] = bars;
            track["progressions"] = spans;
            track["form"] = f;
            track["layers"]["chords"] = true;
            const std::string text = btg::normalizeTrack(track.dump());
            if (btg::validateTrack(text) != "[]") fail("the generator's track is not valid: " + btg::validateTrack(text));
            const ChordIndex index(bars, f, spans);
            const auto name = [](const Json& chord) { return chord.at("root").get<std::string>() + chord.at("quality").get<std::string>(); };
            int starts = 0;
            for (const Json& e : Json::parse(btg::eventsJson(btg::buildEvents(text)))) {
                if (e.at("type") != "chord" || e.at("beat") != 0) continue;
                ++starts;
                const int b = e.at("bar").get<int>();
                const Json& want = bars.at(static_cast<size_t>(index(b))).at("chord");
                if (name(e.at("chord")) != name(want)) fail("the generator plays " + name(e.at("chord")) + " in bar " + std::to_string(b) + ", not " + name(want));
            }
            if (starts != length) fail("the generator has " + std::to_string(starts) + " chord events at a bar's start, not " + std::to_string(length));
            expect(indices(f, 0, length), entries.c_str(), "the entries the generator was checked against");
        };
        generated(abc, 20, "0 1 2 3 0 1 2 3 4 5 6 7 4 5 6 7 8 9 10 11");
        generated(form({ part("verse", 4), part("chorus", 4, 5) }), 8, "0 1 2 3 0 1 2 3");
        // checkForm: a part's progression is a whole number from 0 (one the track does not have is valid and plays 0); normalizeForm keeps it as it is
        for (const Json& value : { Json(-1), Json(1.5), Json("x") }) {
            const Json f = form({ part("verse", 8), Json::object({ { "type", "chorus" }, { "bars", 8 }, { "progression", value } }) });
            std::string reasons;
            checkForm(f, [&](const char* code, Json params) { reasons += std::string(code) + ":" + params.value("reason", "") + " "; });
            if (reasons != "badForm:progression " || isValidFormValue(f)) fail("a part's progression " + value.dump() + " gives \"" + reasons + "\", not badForm progression alone");
            if (normalizeForm(f).at("sections").at(1).value("progression", Json()) != value) fail("normalizeForm does not keep the progression " + value.dump());
        }
        for (const int value : { 0, 2, 5 })
            if (!isValidFormValue(form({ part("verse", 8), part("chorus", 8, value) }))) fail("a part's progression " + std::to_string(value) + " makes the form invalid");
        // validity: each broken list is badProgressions alone; the valid list and a track without one are valid
        const Json am = Json::object({ { "root", "A" }, { "mode", "minor" } });
        const auto codesOf = [&](const Json& list, const Json& of) {
            Json t = Json::object({ { "key", am }, { "bars", of }, { "meter", Json::array({ 4, 4 }) }, { "bpm", 100 } });
            if (!list.is_discarded()) t["progressions"] = list;
            std::string all;
            for (const Json& e : trackErrors(normalizedTrack(t))) all += e.at("code").get<std::string>() + " ";
            return all;
        };
        if (const std::string c = codesOf(spans, bars); !c.empty()) fail("the valid list gives " + c);
        if (const std::string c = codesOf(Json(Json::value_t::discarded), bars); !c.empty()) fail("a track without a list gives " + c);
        if (const std::string c = codesOf(Json(nullptr), bars); !c.empty()) fail("a list that is null (as missing) gives " + c);
        // progressionSpans: the track's valid list, else one over all bars (missing, null, or not valid)
        const Json one = Json::array({ span(0, 12) });
        const auto spansOf = [&](const Json& list) { Json t = Json::object({ { "bars", bars } }); if (!list.is_discarded()) t["progressions"] = list; return progressionSpans(t); };
        if (spansOf(spans) != spans) fail("progressionSpans of a valid list is " + spansOf(spans).dump());
        for (const Json& list : { Json(Json::value_t::discarded), Json(nullptr), Json::array({ span(0, 4), span(4, 4) }), Json::array({ span(0, 0), span(0, 12) }) })
            if (spansOf(list) != one) fail("progressionSpans of " + list.dump() + " is " + spansOf(list).dump() + ", not one over all bars");
        Json forty = Json::array();
        for (int i = 0; i < 40; ++i) forty.push_back(bar("A", "min"));
        const std::vector<std::pair<Json, const char*>> broken {
            { Json("0-4"), "no list" }, { Json::object(), "an object" }, { Json::array(), "no entry" },
            { Json::array({ span(0, 3), span(3, 3), span(6, 3), span(9, 3) }), "four entries" },
            { Json::array({ span(0, 4), span(4, "4"), span(8, 4) }), "a length that is a text" },
            { Json::array({ span(0, 4), span(4, 4.5), span(8.5, 3.5) }), "lengths that are no whole numbers" },
            { Json::array({ span(0, 4), 4, span(8, 4) }), "an entry that is no object" },
            { Json::array({ span(0, 4), Json::object({ { "start", 4 } }), span(8, 4) }), "an entry without length" },
            { Json::array({ span(1, 4), span(5, 4), span(9, 3) }), "not from 0" },
            { Json::array({ span(0, 4), span(5, 4), span(8, 4) }), "a gap" },
            { Json::array({ span(0, 0), span(0, 8), span(8, 4) }), "a length of 0" },
            { Json::array({ span(0, 4), span(4, 4) }), "together shorter than the bars" },
            { Json::array({ span(0, 4), span(4, 4), span(8, 8) }), "together longer than the bars" },
        };
        for (const auto& [list, what] : broken)
            if (const std::string c = codesOf(list, bars); c != "badProgressions ") fail(std::string(what) + " gives \"" + c + "\", not badProgressions alone");
        if (const std::string c = codesOf(Json::array({ span(0, 33), span(33, 7) }), forty); c != "badProgressions ") fail("a progression of 33 bars gives \"" + c + "\", not badProgressions alone");
        if (const std::string c = codesOf(Json::array({ span(0, 32), span(32, 8) }), forty); !c.empty()) fail("progressions of 32 and 8 bars give " + c);
        // normalizeForm keeps the part's progression and drops an unknown field beside it
        const Json kept = normalizeForm(form({ Json::object({ { "type", "chorus" }, { "bars", 8 }, { "progression", 1 }, { "other", 2 } }) })).at("sections").at(0);
        if (kept.value("progression", Json()) != 1 || kept.contains("other")) fail("normalizeForm gives " + kept.dump());
    } catch (const std::exception& e) { std::printf("FAIL: track progressions threw: %s\n", e.what()); ++progressionsWrong; }
    std::printf("track progressions: %d checks wrong\n", progressionsWrong);
    // code session (progressions from blocks): the session keeps a code per song, rolls it, lets the user set it and has a richness (the design's section
    // "Die Sitzung (Zustand und Regeln)"). Each check starts from a fresh session and start { variant: 5 } (A minor, funk, the style's colour), but where it goes on;
    // the count set to one progression and so held (the dice over all progressions leaves it).
    int codeSessionWrong = 0;
    try {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: code session: %s\n", what.c_str()); ++codeSessionWrong; };
        struct Run { SequenceStorage storage; btg::Session session { storage }; };
        const auto fresh = [] {
            auto r = std::make_unique<Run>();
            r->session.apply(R"({"action":"start","variant":5})");
            r->session.apply(R"({"action":"setProgressionCount","count":1})");
            return r;
        };
        const auto state = [](const Run& r) { return Json::parse(r.session.state()); };
        const auto entry = [&](const Run& r) { return state(r).at("progressions").at(0); };
        const auto codeOf = [&](const Run& r) { return entry(r).at("code"); };
        const auto bars = [](const Run& r) { return Json::parse(r.session.track()).at("bars"); };
        const auto derivedCode = [](const Run& r) { return Json::parse(r.session.derived()).at("code").at("progressions").at(0); }; // the one progression's text, edited, options
        const auto act = [](Run& r, const Json& a) { return r.session.apply(a.dump()); };
        const auto flagged = [](const btg::Session::Change& c) { return c.events || c.sound || c.voices || c.tempo || c.mix || c.restart || c.inPlace || c.profiles; };
        // the flags PROTOKOLL.md promises for rollProgression, setProgressionCode, a valid enterProgressionCode and a setRichness that rolls: restart and inPlace, nothing else
        const auto restartsInPlace = [](const btg::Session::Change& c) { btg::Session::Change want; want.restart = want.inPlace = true; return changeOf(c) == changeOf(want); };
        const auto beatsOf = [](const Json& track) { return musicTable().at("meterGrid").at(meterKey(track.at("meter"))).at("beats"); };
        // K(roll, style, richness): rollCode with the key, the meter's beats and the chord colour the state has now
        const auto K = [&](const Run& r, double roll, const char* style, double richness) {
            const Json s = state(r);
            return rollCode(s.at("track").at("key"), beatsOf(s.at("track")), s.at("chordColor"), roll, Json(style), richness);
        };
        const auto built = [&](const Run& r) { const Json s = state(r); return barsFor(codeOf(r), s.at("track").at("key"), beatsOf(s.at("track")), s.at("chordColor")); };
        const auto chordText = [](const Json& c) { return c.at("root").get<std::string>() + c.at("quality").get<std::string>(); };
        // the holds of an entry with the four places held (a code entered), and with nothing held
        const char* const places[4] = { "pattern", "layout", "ending", "spice" };
        const auto heldOf = [](bool places) { return Json::object({ { "pattern", places }, { "layout", places }, { "ending", places }, { "spice", places }, { "chords", false } }); };
        const auto scaleDraw = [](const char* scale) { // the draw of surprise that picks the scale
            const auto& names = scaleNames();
            return (static_cast<double>(std::find(names.begin(), names.end(), scale) - names.begin()) + 0.5) / static_cast<double>(names.size());
        };
        {
            auto r = fresh();
            const Json e = entry(*r);
            if (e.at("roll") != 5 || e.at("held") != heldOf(false) || e.at("code") != K(*r, 5, "funk", 0.5)) fail("the start's entry is " + e.dump() + ", not roll 5 with " + K(*r, 5, "funk", 0.5).dump());
            if (bars(*r) != built(*r)) fail("the start's bars are not those of its code");
            if (derivedCode(*r).at("edited") != false) fail("the start's progression counts as edited");
            if (state(*r).at("richness") != 0.5 || !state(*r).at("errors").empty()) fail("after the start richness is " + state(*r).at("richness").dump() + ", errors " + state(*r).at("errors").dump());
        }
        {
            auto r = fresh();
            const Json form = Json::parse(r->session.track()).at("form");
            const btg::Session::Change c = act(*r, { { "action", "rollProgression" }, { "roll", 77 } });
            const Json t = Json::parse(r->session.track());
            if (codeOf(*r) != K(*r, 77, "funk", 0.5) || t.at("seed") != 5 || t.at("form").dump() != form.dump() || !restartsInPlace(c))
                fail("rollProgression 77: code " + codeOf(*r).dump() + ", seed " + t.at("seed").dump() + ", form kept " + std::to_string(t.at("form").dump() == form.dump()) + ", flags " + changeOf(c).dump());
        }
        {
            auto r = fresh();
            const Json before = codeOf(*r), code = Json({ 7, 1, 0, 0 });
            const btg::Session::Change c = act(*r, { { "action", "setProgressionCode" }, { "code", { 7, 1 } } });
            Json held = heldOf(false); // the places that change are held
            for (size_t i = 0; i < 4; ++i) if (before.at(i) != code.at(i)) held[places[i]] = true;
            if (codeOf(*r) != code || bars(*r).size() != 8 || entry(*r).at("held") != held || derivedCode(*r).at("text") != "7.1.0.0" || !restartsInPlace(c))
                fail("setProgressionCode 7.1: " + entry(*r).dump() + ", " + std::to_string(bars(*r).size()) + " bars, text " + derivedCode(*r).at("text").dump() + ", flags " + changeOf(c).dump());
            const auto keeps = [&] { for (size_t i = 0; i < 4; ++i) if (entry(*r).at("held").at(places[i]) == true && codeOf(*r).at(i) != code.at(i)) return false; return true; };
            act(*r, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
            if (!keeps()) fail("a style change takes a held place: " + codeOf(*r).dump());
            act(*r, { { "action", "newVariant" }, { "variant", 9 } });
            if (!keeps() || state(*r).at("track").at("seed") != 9) fail("a new variant takes a held place: " + codeOf(*r).dump());
            act(*r, { { "action", "releaseHolds" } });
            act(*r, { { "action", "rollProgression" }, { "roll", 3 } });
            if (codeOf(*r) != K(*r, 3, "rock", 0.5) || entry(*r).at("held") != heldOf(false)) fail("rollProgression 3 after the holds are let go: " + entry(*r).dump());
        }
        {
            auto r = fresh();
            act(*r, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
            if (codeOf(*r) != K(*r, 5, "rock", 0.5)) fail("a style change does not roll the code anew: " + codeOf(*r).dump() + ", not " + K(*r, 5, "rock", 0.5).dump());
            act(*r, { { "action", "newVariant" }, { "variant", 9 } });
            if (entry(*r).at("roll") != 9 || codeOf(*r) != K(*r, 9, "rock", 0.5)) fail("a new variant does not roll the code anew: " + entry(*r).dump());
        }
        {
            auto r = fresh();
            const Json before = codeOf(*r);
            const btg::Session::Change c = act(*r, { { "action", "setRichness" }, { "value", 0 } });
            const Json code = codeOf(*r);
            if (code.at(0) != before.at(0) || code.at(1) != 0 || code.at(2) != 0 || code.at(3) != 0 || !restartsInPlace(c))
                fail("setRichness 0 gives " + code.dump() + " from " + before.dump() + ", flags " + changeOf(c).dump());
            act(*r, { { "action", "setRichness" }, { "value", 100 } });
            if (codeOf(*r) != K(*r, 5, "funk", 1)) fail("setRichness 100 gives " + codeOf(*r).dump());
            if (flagged(act(*r, { { "action", "setRichness" }, { "value", 100 } }))) fail("setRichness 100 again flags something");
        }
        {
            auto r = fresh();
            const Json before = codeOf(*r);
            act(*r, { { "action", "setRoot" }, { "root", "E" }, { "from", "play" } });
            if (codeOf(*r) != before || bars(*r).at(0).at("chord").at("root") != "E") fail("setRoot E: code " + codeOf(*r).dump() + ", first chord " + bars(*r).at(0).dump());
        }
        {
            auto r = fresh();
            act(*r, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            // rolled anew with the remembered roll for the new key (a code of minor need not be one of major)
            if (normalizeCode(codeOf(*r), state(*r).at("track").at("key")) != codeOf(*r) || entry(*r).at("held") != heldOf(false) || codeOf(*r) != K(*r, 5, "funk", 0.5) || bars(*r) != built(*r))
                fail("setScale major: " + entry(*r).dump() + ", not " + K(*r, 5, "funk", 0.5).dump());
            auto same = fresh();
            const Json before = codeOf(*same), barsBefore = bars(*same);
            act(*same, { { "action", "setScale" }, { "scale", "minor" }, { "from", "play" } });
            if (codeOf(*same) != before || bars(*same) != barsBefore) fail("setScale minor from minor pentatonic changes the code: " + codeOf(*same).dump());
        }
        {
            auto r = fresh();
            act(*r, { { "action", "setProgressionCode" }, { "code", { 17 } } });
            act(*r, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            if (normalizeCode(codeOf(*r), state(*r).at("track").at("key")) != codeOf(*r)) fail("17 after setScale major: " + codeOf(*r).dump());
            auto surprised = fresh();
            act(*surprised, { { "action", "setProgressionCode" }, { "code", { 17 } } });
            act(*surprised, { { "action", "enterVariant" }, { "variant", 5 } }); // the variant is fixed: the mode's row holds
            const btg::Session::Change c = act(*surprised, { { "action", "surprise" }, { "variant", 1234 }, { "style", 0 }, { "tempo", 0.5 }, { "scale", scaleDraw("major") }, { "root", 0 } });
            const Json key = state(*surprised).at("track").at("key");
            if (!c.restart || key.at("mode") != "major" || normalizeCode(codeOf(*surprised), key) != codeOf(*surprised)) fail("surprise into major with 17: key " + key.dump() + ", code " + codeOf(*surprised).dump());
        }
        {
            auto r = fresh();
            act(*r, { { "action", "setProgressionCode" }, { "code", { 7, 1 } } });
            act(*r, { { "action", "surprise" }, { "variant", 1234 }, { "style", 0 }, { "tempo", 0.5 }, { "scale", scaleDraw("minor") }, { "root", 0 } });
            if (entry(*r).at("roll") != 1234 || entry(*r).at("held") != heldOf(false)) fail("surprise with a new variant keeps a held code: " + entry(*r).dump());
        }
        {
            auto r = fresh();
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } });
            if (derivedCode(*r).at("edited") != true) fail("after addChord the progression is not edited");
            // an edited progression has no code for its options: a pattern gives the pattern alone, no block fits
            if (const Json s = state(*r); derivedCode(*r).at("options") != codeOptions(Json(), s.at("track").at("key"), beatsOf(s.at("track")), s.at("chordColor"))) fail("the options of an edited progression are not those without a code");
            const Json before = bars(*r);
            const btg::Session::Change c = act(*r, { { "action", "setRichness" }, { "value", 10 } });
            if (bars(*r) != before || flagged(c) || state(*r).at("richness") != 0.1) fail("setRichness on an edited progression: richness " + state(*r).at("richness").dump() + ", flags " + std::to_string(flagged(c)));
            act(*r, { { "action", "newVariant" }, { "variant", 9 } });
            if (bars(*r) != before) fail("a new variant takes the edited bars");
        }
        {
            auto r = fresh();
            act(*r, { { "action", "setProgressionCode" }, { "code", { 7, 2, 0, 1 } } });
            act(*r, { { "action", "setMeter" }, { "meter", "3/4" } });
            bool split = false;
            for (const Json& bar : bars(*r)) split = split || bar.contains("change");
            Json fast;
            const Json options = derivedCode(*r).at("options");
            for (const Json& o : options.at("layout")) if (o.at("id") == "fast") fast = o;
            if (codeOf(*r) != Json({ 7, 2, 0, 1 }) || split || fast.is_null() || fast.at("applies") != false) fail("7.2.0.1 in 3/4: code " + codeOf(*r).dump() + ", split " + std::to_string(split) + ", fast " + fast.dump());
            act(*r, { { "action", "setMeter" }, { "meter", "4/4" } });
            split = false;
            for (const Json& bar : bars(*r)) split = split || bar.contains("change");
            if (!split || bars(*r) != built(*r)) fail("7.2.0.1 back in 4/4 has no split bars");
        }
        {
            auto r = fresh();
            act(*r, { { "action", "setProgressionCode" }, { "code", { 7, 0, 0, 1 } } });
            act(*r, { { "action", "setChordColor" }, { "color", "sevenths" } });
            if (bars(*r).at(0).at("chord").at("quality") != "sus2" || derivedCode(*r).at("edited") != false) fail("7.0.0.1 in sevenths: " + bars(*r).at(0).dump() + ", " + derivedCode(*r).at("edited").dump());
        }
        {
            auto r = fresh();
            act(*r, { { "action", "setRoot" }, { "root", "C" }, { "from", "play" } });
            act(*r, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            act(*r, { { "action", "setProgressionCode" }, { "code", { 3, 0, 0, 3 } } });
            const auto e7 = [&] { const Json b = bars(*r).at(0); return b.contains("change") && chordText(b.at("change").at("chord")) == "Edom7"; };
            if (!e7() || !state(*r).at("errors").empty()) fail("3.0.0.3 in C major: " + bars(*r).at(0).dump() + ", errors " + state(*r).at("errors").dump());
            act(*r, { { "action", "addChord" }, { "root", "C" }, { "quality", "maj" } });
            act(*r, { { "action", "setChordColor" }, { "color", "power" } });
            if (!e7()) fail("the E7 goes with the colour power: " + bars(*r).at(0).dump());
            act(*r, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
            if (!e7()) fail("the E7 goes with the style rock: " + bars(*r).at(0).dump());
        }
        {
            auto r = fresh();
            const btg::Session::Change entered = act(*r, { { "action", "enterProgressionCode" }, { "text", "7.0.1" } });
            if (bars(*r).size() != 8 || !state(*r).at("notice").is_null() || !restartsInPlace(entered))
                fail("enterProgressionCode 7.0.1: " + std::to_string(bars(*r).size()) + " bars, notice " + state(*r).at("notice").dump() + ", flags " + changeOf(entered).dump());
            for (const char* text : { "99", "abc", "" }) {
                const Json before = bars(*r), code = codeOf(*r), refusals = state(*r).at("refusals");
                const btg::Session::Change c = act(*r, { { "action", "enterProgressionCode" }, { "text", text } });
                const Json s = state(*r);
                if (bars(*r) != before || codeOf(*r) != code || s.at("notice") != "ui.codeInvalid" || s.at("refusals") != refusals.get<int>() + 1 || flagged(c))
                    fail(std::string("enterProgressionCode \"") + text + "\": notice " + s.at("notice").dump() + ", refusals " + s.at("refusals").dump() + ", flags " + std::to_string(flagged(c)));
            }
        }
        {
            auto r = fresh();
            const std::string before = r->session.state();
            for (const Json& a : { Json({ { "action", "setProgressionCode" }, { "code", { 0 } } }), Json({ { "action", "setProgressionCode" }, { "code", "7.1" } }),
                                   Json({ { "action", "setProgressionCode" }, { "code", { 7, 0, 0, 0, 0 } } }), Json({ { "action", "rollProgression" }, { "roll", 0 } }),
                                   Json({ { "action", "rollProgression" }, { "roll", 10000 } }), Json({ { "action", "setRichness" }, { "value", 101 } }),
                                   Json({ { "action", "setRichness" }, { "value", 0.5 } }), Json({ { "action", "enterProgressionCode" }, { "text", std::string(65, '7') } }),
                                   Json({ { "action", "rollProgression" }, { "roll", 3 }, { "progression", 1 } }), Json({ { "action", "setProgressionCode" }, { "code", { 7 } }, { "progression", -1 } }) })
                if (flagged(act(*r, a)) || r->session.state() != before) fail(a.dump() + " is not refused");
        }
        {
            auto r = fresh();
            if (Json::parse(btg::Session::tables()).at("MAX_CHORDS") != 32) fail("MAX_CHORDS is " + Json::parse(btg::Session::tables()).at("MAX_CHORDS").dump());
            while (bars(*r).size() < 32) act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } });
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } });
            if (bars(*r).size() != 32 || state(*r).at("notice") != "ui.progressionFull") fail("the 33rd chord: " + std::to_string(bars(*r).size()) + " bars, notice " + state(*r).at("notice").dump());
        }
        {
            // a profile without a code (from before the codes) brings its bars and key and no code: the progression is edited, and the dice and the key work on it
            auto r = fresh();
            const Json cmaj = Json::object({ { "root", "C" }, { "mode", "major" } });
            Json harmony = Json::object({ { "key", cmaj }, { "meter", Json::array({ 4, 4 }) }, { "bars", Json::array() } });
            for (const char* root : { "C", "F", "G", "C" }) harmony["bars"].push_back(Json::object({ { "chord", Json::object({ { "root", root }, { "quality", "maj" } }) }, { "beats", 4 } }));
            const Json file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "CFGC" }, { "parts", Json::object({ { "harmony", harmony } }) } });
            act(*r, { { "action", "profileSelect" }, { "key", "mine" } });
            act(*r, { { "action", "importProfile" }, { "from", "text" }, { "text", file.dump() }, { "ids", { "cfgc" } } });
            act(*r, { { "action", "profileSelect" }, { "key", "cfgc" } });
            act(*r, { { "action", "loadProfile" } });
            if (r->session.derived().empty()) fail("derived() is empty after loading a profile");
            else if (bars(*r).size() != 4 || derivedCode(*r).at("edited") != true) fail("after loading a profile: " + std::to_string(bars(*r).size()) + " bars, edited " + derivedCode(*r).at("edited").dump());
            const btg::Session::Change root = act(*r, { { "action", "setRoot" }, { "root", "D" }, { "from", "play" } });
            // the bars move with the root (design 2026-12-08-mehrere-folgen, Setzung 19), held as they came; with the chords let go the dice rolls a code
            if (!root.restart || !codeOf(*r).is_null() || bars(*r) != transposeBars(harmony.at("bars"), cmaj, state(*r).at("track").at("key"))) fail("setRoot after loading a profile: " + entry(*r).dump());
            act(*r, { { "action", "toggleHold" }, { "field", "chords" } });
            if (!act(*r, { { "action", "rollProgression" }, { "roll", 12 } }).restart) fail("rollProgression after loading a profile is refused");
        }
    } catch (const std::exception& e) { std::printf("FAIL: code session threw: %s\n", e.what()); ++codeSessionWrong; }
    std::printf("code session: %d checks wrong\n", codeSessionWrong);
    // code storage: a profile and the remembered session ("Weitermachen") carry the code, not the richness; one from before the codes loads its bars without a code
    // (the design's section "Die Sitzung (Zustand und Regeln)", "Speicher."). Each check starts from a fresh session and start { variant: 5 } (A minor, funk).
    int codeStorageWrong = 0;
    try {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: code storage: %s\n", what.c_str()); ++codeStorageWrong; };
        struct Run { // the session reads session.json when it is made: the files come first
            SequenceStorage storage;
            btg::Session session;
            explicit Run(std::map<std::string, std::string> files = {}) : session((storage.files = std::move(files), storage)) {}
        };
        const auto fresh = [] { auto r = std::make_unique<Run>(); r->session.apply(R"({"action":"start","variant":5})"); return r; };
        const auto state = [](const Run& r) { return Json::parse(r.session.state()); };
        const auto entry = [&](const Run& r) { return state(r).at("progressions").at(0); };
        const auto codeOf = [&](const Run& r) { return entry(r).at("code"); };
        const auto bars = [](const Run& r) { return Json::parse(r.session.track()).at("bars"); };
        const auto derivedCode = [](const Run& r) { return Json::parse(r.session.derived()).at("code").at("progressions").at(0); }; // the one progression's text, edited, options
        const auto act = [](Run& r, const Json& a) { return r.session.apply(a.dump()); };
        const auto beatsOf = [](const Json& track) { return musicTable().at("meterGrid").at(meterKey(track.at("meter"))).at("beats"); };
        const auto built = [&](const Run& r) { const Json s = state(r); return barsFor(codeOf(r), s.at("track").at("key"), beatsOf(s.at("track")), s.at("chordColor")); };
        const auto valid = [&](const Run& r) { return !normalizeCode(codeOf(r), state(r).at("track").at("key")).is_null() && bars(r) == built(r); };
        const auto save = [&](Run& r) {
            act(r, { { "action", "profileSelect" }, { "key", "session" } });
            act(r, { { "action", "saveProfile" }, { "name", "P" }, { "folder", nullptr }, { "parts", PART_IDS() }, { "id", "p" } });
        };
        const auto load = [&](Run& r, const char* id) { act(r, { { "action", "profileSelect" }, { "key", id } }); act(r, { { "action", "loadProfile" } }); };
        const auto again = [&](Run& r) { act(r, { { "action", "start" }, { "variant", 3 } }); act(r, { { "action", "setRichness" }, { "value", 20 } }); };
        // a profile file of today (version 2, a harmony part without progressions, or with `extra` in it), imported as "old" and loaded
        const auto loadedFile = [&](const Json& extra) {
            auto r = fresh();
            Json harmony = Json::object({ { "key", Json::object({ { "root", "C" }, { "mode", "major" } }) }, { "meter", Json::array({ 4, 4 }) }, { "bars", Json::array() } });
            for (const char* root : { "C", "F", "G", "C" }) harmony["bars"].push_back(Json::object({ { "chord", Json::object({ { "root", root }, { "quality", "maj" } }) }, { "beats", 4 } }));
            for (auto it = extra.begin(); it != extra.end(); ++it) harmony[it.key()] = it.value();
            const Json file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "Old" }, { "parts", Json::object({ { "harmony", harmony } }) } });
            act(*r, { { "action", "profileSelect" }, { "key", "mine" } });
            act(*r, { { "action", "importProfile" }, { "from", "text" }, { "text", file.dump() }, { "ids", { "old" } } });
            load(*r, "old");
            if (bars(*r) != harmony.at("bars")) fail("the profile file " + extra.dump() + " does not load its bars: " + bars(*r).dump());
            return r;
        };
        // a session in C major with the code 3.0.0.3: its first bar is C│E7
        const auto withE7 = [&] {
            auto r = fresh();
            act(*r, { { "action", "setRoot" }, { "root", "C" }, { "from", "play" } });
            act(*r, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            act(*r, { { "action", "setProgressionCode" }, { "code", { 3, 0, 0, 3 } } });
            return r;
        };
        const auto e7 = [&](const Run& r) { const Json b = bars(r).at(0); return b.contains("change") && b.at("change").at("chord") == Json::object({ { "root", "E" }, { "quality", "dom7" } }); };
        // the holds of an entry: the four places held (a code entered), or the chords alone
        const Json entered = Json::object({ { "pattern", true }, { "layout", true }, { "ending", true }, { "spice", true }, { "chords", false } });
        const Json chordsAlone = Json::object({ { "pattern", false }, { "layout", false }, { "ending", false }, { "spice", false }, { "chords", true } });
        { // (a) a profile keeps code, holds and bars, not the richness
            auto r = fresh();
            act(*r, { { "action", "enterProgressionCode" }, { "text", "7.1" } });
            act(*r, { { "action", "setRichness" }, { "value", 80 } });
            const Json savedBars = bars(*r);
            save(*r);
            again(*r);
            load(*r, "p");
            if (codeOf(*r) != Json({ 7, 1, 0, 0 }) || entry(*r).at("held") != entered || bars(*r) != savedBars || derivedCode(*r).at("edited") != false)
                fail("a profile with 7.1.0.0 loads " + entry(*r).dump() + ", bars kept " + std::to_string(bars(*r) == savedBars) + ", edited " + derivedCode(*r).at("edited").dump());
            if (state(*r).at("richness") != 0.2) fail("loading a profile sets the richness to " + state(*r).at("richness").dump());
        }
        { // (b) a profile of today without a code: its bars, no code, the chords held, the mode's patterns to choose from; the dice (once the chords are free), a
          // chosen pattern and the key work on it
            const auto r = loadedFile(Json::object());
            const Json s = state(*r), options = derivedCode(*r).at("options");
            const Json patterns = codeOptions(Json(), s.at("track").at("key"), beatsOf(s.at("track")), s.at("chordColor")).at("pattern");
            if (!codeOf(*r).is_null() || entry(*r).at("held") != chordsAlone || entry(*r).at("roll") != s.at("track").at("seed") || derivedCode(*r).at("text") != "*")
                fail("a profile without a code loads " + entry(*r).dump() + ", text " + derivedCode(*r).at("text").dump());
            if (patterns.empty() || options.at("pattern") != patterns) fail("a profile without a code offers the patterns " + options.at("pattern").dump());
            auto chosen = loadedFile(Json::object());
            act(*chosen, { { "action", "setProgressionCode" }, { "code", { 3 } } });
            if (codeOf(*chosen) != Json({ 3, 0, 0, 0 }) || !valid(*chosen)) fail("setProgressionCode 3 after a profile without a code: " + entry(*chosen).dump());
            auto rolled = loadedFile(Json::object()); // the dice of the progression (the count stays)
            act(*rolled, { { "action", "rollProgression" }, { "roll", 4 }, { "progression", 0 } });
            if (state(*rolled).at("notice") != "ui.allHeld" || !codeOf(*rolled).is_null()) fail("rollProgression 4 after a profile without a code rolls: " + entry(*rolled).dump());
            act(*rolled, { { "action", "toggleHold" }, { "field", "chords" } });
            act(*rolled, { { "action", "rollProgression" }, { "roll", 4 }, { "progression", 0 } });
            if (entry(*rolled).at("roll") != 4 || !valid(*rolled)) fail("rollProgression 4 after a profile without a code, its chords free: " + entry(*rolled).dump());
            auto moved = loadedFile(Json::object());
            act(*moved, { { "action", "setRoot" }, { "root", "E" }, { "from", "play" } });
            // the bars move with the root, held and without a code (design 2026-12-08-mehrere-folgen, Setzung 19)
            if (state(*moved).at("track").at("key").at("root") != "E" || bars(*moved).at(0).at("chord").at("root") != "E" || !codeOf(*moved).is_null() || entry(*moved).at("held") != chordsAlone)
                fail("setRoot E after a profile without a code: " + entry(*moved).dump() + ", first bar " + bars(*moved).at(0).dump());
        }
        { // (c) a code that is none of the key is left out, the bars load
            const auto r = loadedFile(Json::object({ { "progressions", Json::array({ Json::object({ { "code", { 99, 0, 0, 0 } }, { "roll", 1 }, { "chosen", true } }) }) } }));
            if (!codeOf(*r).is_null() || entry(*r).at("held") != chordsAlone) fail("a profile with the code 99.0.0.0 loads " + entry(*r).dump());
        }
        { // (e) a chord outside the key: C│E7 in C major comes back from a profile and from the remembered session
            auto r = withE7();
            if (!e7(*r)) fail("3.0.0.3 in C major has no E7: " + bars(*r).at(0).dump());
            save(*r);
            again(*r);
            load(*r, "p");
            if (!e7(*r) || codeOf(*r) != Json({ 3, 0, 0, 3 }) || !state(*r).at("errors").empty()) fail("a profile with C│E7 loads " + bars(*r).at(0).dump() + ", " + entry(*r).dump());
            auto played = withE7();
            act(*played, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 0 } });
            btg::Session next(played->storage);
            next.apply(R"({"action":"resume","playing":null})");
            const Json t = Json::parse(next.track());
            if (!(t.at("bars") == bars(*played)) || Json::parse(next.state()).at("progressions").at(0).at("code") != Json({ 3, 0, 0, 3 }))
                fail("resume of C│E7 gives " + t.at("bars").at(0).dump() + ", " + Json::parse(next.state()).at("progressions").dump());
        }
        { // (d) the remembered session brings code and holds back, not the richness; one from before the codes loads without a code
            auto r = fresh();
            act(*r, { { "action", "enterProgressionCode" }, { "text", "7.1" } });
            act(*r, { { "action", "setRichness" }, { "value", 80 } });
            act(*r, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 0 } });
            const Json savedBars = bars(*r);
            // a session made with these files, then resumed
            const auto resumed = [&](const std::map<std::string, std::string>& files, int richness) {
                auto n = std::make_unique<Run>(files);
                act(*n, { { "action", "setRichness" }, { "value", richness } });
                act(*n, { { "action", "resume" }, { "playing", nullptr } });
                return n;
            };
            const auto next = resumed(r->storage.files, 20);
            if (codeOf(*next) != Json({ 7, 1, 0, 0 }) || entry(*next).at("held") != entered || bars(*next) != savedBars || derivedCode(*next).at("edited") != false)
                fail("resume of 7.1.0.0 gives " + entry(*next).dump() + ", bars kept " + std::to_string(bars(*next) == savedBars));
            if (state(*next).at("richness") != 0.2) fail("resume sets the richness to " + state(*next).at("richness").dump());
            Json old = Json::parse(r->storage.files.at("session.json"));
            if (!old.at("parts").at("harmony").contains("progressions")) fail("the remembered session has no progressions: " + old.at("parts").at("harmony").dump());
            old["parts"]["harmony"].erase("progressions");
            const auto before = resumed({ { "session.json", old.dump() } }, 50);
            if (!codeOf(*before).is_null() || entry(*before).at("roll") != state(*before).at("track").at("seed") || bars(*before) != savedBars)
                fail("a remembered session from before the codes resumes with " + entry(*before).dump());
            // one of version 3: its entry { code, roll, chosen } resumes with the holds a profile's reader gives it (its bars are those of its code: the chords free)
            for (const bool chosen : { true, false }) {
                Json three = Json::parse(r->storage.files.at("session.json"));
                Json& e = three["parts"]["harmony"]["progressions"][0];
                e.erase("held");
                e["chosen"] = chosen;
                const auto v3 = resumed({ { "session.json", three.dump() } }, 50);
                const Json want = chosen ? entered : Json::object({ { "pattern", false }, { "layout", false }, { "ending", false }, { "spice", false }, { "chords", false } });
                if (codeOf(*v3) != Json({ 7, 1, 0, 0 }) || entry(*v3).at("held") != want || bars(*v3) != savedBars)
                    fail(std::string("a remembered session of version 3 with chosen ") + (chosen ? "true" : "false") + " resumes with " + entry(*v3).dump());
            }
        }
    } catch (const std::exception& e) { std::printf("FAIL: code storage threw: %s\n", e.what()); ++codeStorageWrong; }
    std::printf("code storage: %d checks wrong\n", codeStorageWrong);
    // holds (docs/superpowers/specs/2026-12-08-mehrere-folgen-design.md, sections 2 and 7, "Entschieden: Überraschung"): every field of the progression can be held, every
    // dice rolls only the free ones. A minor (start { variant: 5 }), triads where a case sets them, 4/4. Each case runs by itself: one that throws does not stop the others.
    // The cases are about one progression: but where a case says otherwise, its count is set to one and so held (the dice over all progressions leaves it).
    int holdsWrong = 0;
    {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: holds: %s\n", what.c_str()); ++holdsWrong; };
        const auto part = [&](const char* name, const std::function<void()>& run) { try { run(); } catch (const std::exception& e) { fail(std::string(name) + " threw: " + e.what()); } };
        struct Run {
            SequenceStorage storage;
            btg::Session session;
            explicit Run(std::map<std::string, std::string> files = {}) : session((storage.files = std::move(files), storage)) {}
        };
        const auto state = [](const Run& r) { return Json::parse(r.session.state()); };
        const auto entry = [&](const Run& r) { return state(r).at("progressions").at(0); };
        const auto codeOf = [&](const Run& r) { return entry(r).at("code"); };
        const auto bars = [](const Run& r) { return Json::parse(r.session.track()).at("bars"); };
        const auto derivedCode = [](const Run& r) { return Json::parse(r.session.derived()).at("code"); };
        const auto act = [](Run& r, const Json& a) { return r.session.apply(a.dump()); };
        const auto flagged = [](const btg::Session::Change& c) { return c.events || c.sound || c.voices || c.tempo || c.mix || c.restart || c.inPlace || c.profiles; };
        const auto beatsOf = [](const Json& track) { return musicTable().at("meterGrid").at(meterKey(track.at("meter"))).at("beats"); };
        const auto built = [&](const Run& r) { const Json s = state(r); return barsFor(codeOf(r), s.at("track").at("key"), beatsOf(s.at("track")), s.at("chordColor")); };
        const auto started = [] { auto r = std::make_unique<Run>(); r->session.apply(R"({"action":"start","variant":5})"); return r; };
        const auto fresh = [&] { auto r = started(); r->session.apply(R"({"action":"setProgressionCount","count":1})"); return r; };
        // a session on `code` with nothing of it held: the richness first (it rolls a free code), triads, the code, then every hold let go (the colour stays triads)
        // but the count's
        const auto at = [&](const Json& code, int richness = 50) {
            auto r = fresh();
            act(*r, { { "action", "setRichness" }, { "value", richness } });
            act(*r, { { "action", "setChordColor" }, { "color", "triads" } });
            act(*r, { { "action", "setProgressionCode" }, { "code", code } });
            act(*r, { { "action", "releaseHolds" } });
            act(*r, { { "action", "toggleHold" }, { "field", "count" } });
            return r;
        };
        const auto hold = [&](Run& r, const char* field) { return act(r, { { "action", "toggleHold" }, { "field", field } }); };
        // H(r): the held fields of the entry, in their order ("pattern,layout"), "(none)" when all five are free; a missing `held` or field names itself
        const auto H = [&](const Run& r) -> std::string {
            const Json e = entry(r);
            if (!e.contains("held") || !e.at("held").is_object()) return "(no held)";
            std::string out;
            for (const char* f : { "pattern", "layout", "ending", "spice", "chords" }) {
                const Json v = e.at("held").value(f, Json());
                if (!v.is_boolean()) return std::string("(no ") + f + ")";
                if (v == true) out += (out.empty() ? "" : ",") + std::string(f);
            }
            return out.empty() ? "(none)" : out;
        };
        const auto heldCount = [&](const Run& r) { const Json s = state(r); return s.contains("held") && s.at("held").is_object() ? s.at("held").value("count", Json()) : Json("(none)"); };
        // K(roll, style, richness, keep): rollCode with the key, the meter's beats and the chord colour the state has now
        const auto K = [&](const Run& r, double roll, const Json& style, double richness, const Json& keep) {
            const Json s = state(r);
            return rollCode(s.at("track").at("key"), beatsOf(s.at("track")), s.at("chordColor"), roll, style, richness, keep);
        };
        const Json layoutOne = Json::array({ nullptr, 1, nullptr, nullptr });
        part("start", [&] {
            auto r = started();
            if (H(*r) != "(none)" || heldCount(*r) != false || derivedCode(*r).value("held", Json()) != false)
                fail("the start holds " + H(*r) + ", count " + heldCount(*r).dump() + ", derived " + derivedCode(*r).dump().substr(0, 80));
        });
        part("setProgressionCode", [&] {
            auto r = at({ 1 });
            act(*r, { { "action", "setProgressionCode" }, { "code", { 1, 1, 0, 0 } } });
            if (H(*r) != "layout") fail("1.1.0.0 on 1.0.0.0 holds " + H(*r));
            act(*r, { { "action", "setProgressionCode" }, { "code", { 6, 1, 0, 0 } } });
            if (H(*r) != "pattern,layout") fail("6.1.0.0 after it holds " + H(*r));
        });
        part("enterProgressionCode", [&] {
            auto r = fresh();
            act(*r, { { "action", "enterProgressionCode" }, { "text", "6.1" } });
            if (H(*r) != "pattern,layout,ending,spice" || heldCount(*r) != true) fail("\"6.1\" holds " + H(*r) + ", count " + heldCount(*r).dump()); // an entered code holds the count too
        });
        part("rolls with a held place", [&] {
            auto r = at({ 6 }, 100);
            hold(*r, "pattern");
            std::set<std::string> others;
            for (int roll = 1; roll <= 50; ++roll) {
                act(*r, { { "action", "rollProgression" }, { "roll", roll } });
                const Json c = codeOf(*r);
                if (c.at(0) != 6 || bars(*r) != built(*r)) { fail("roll " + std::to_string(roll) + " with the pattern 6 held gives " + c.dump()); break; }
                others.insert(c.dump());
            }
            if (others.size() < 2) fail("with the pattern held the other places take " + std::to_string(others.size()) + " value(s) in 50 rolls");
            auto e = at({ 6, 0, 1 }, 100);
            hold(*e, "ending");
            for (int roll = 1; roll <= 50; ++roll) {
                act(*e, { { "action", "rollProgression" }, { "roll", roll } });
                if (codeOf(*e).at(2) != 1) { fail("roll " + std::to_string(roll) + " with the ending 1 held gives " + codeOf(*e).dump()); break; }
            }
        });
        part("rollCode without keep", [&] {
            // the codes of 200 rolls as rollCode gave them before `keep` (its keys, meters, colours, styles and richness spread over the rolls); pinned again with the
            // patterns that start elsewhere (the pool is larger; before them c2e839e312d8cff8)
            std::vector<Json> styles { Json() };
            for (const Json& s : musicTable().at("styles")) if (styles.size() < 10) styles.push_back(s.at("id")); // the nine it was pinned with, a newer style stands behind them
            std::string codes;
            for (int roll = 1; roll <= 200; ++roll) {
                const Json key = Json::object({ { "root", roll % 2 ? "A" : "C" }, { "mode", roll % 2 ? "minor" : "major" } });
                const Json beats = roll % 3 == 0 ? 3 : 4, color = roll % 4 == 0 ? "sevenths" : "triads", style = styles[static_cast<size_t>(roll) % styles.size()];
                const double richness = (roll % 5) / 4.0;
                const Json code = rollCode(key, beats, color, roll, style, richness, Json());
                if (rollCode(key, beats, color, roll, style, richness, Json::array({ nullptr, nullptr, nullptr, nullptr })) != code) fail("keep of four nulls is not keep null at roll " + std::to_string(roll));
                codes += codeText(code) + ";";
            }
            if (fnv(codes) != "71e51ef119201505") fail("the 200 codes without keep are not those of before: " + fnv(codes));
        });
        part("all four held", [&] {
            auto r = fresh();
            act(*r, { { "action", "setChordColor" }, { "color", "triads" } });
            act(*r, { { "action", "enterProgressionCode" }, { "text", "6.1" } });
            const Json code = codeOf(*r), before = bars(*r), refusals = state(*r).at("refusals");
            const btg::Session::Change c = act(*r, { { "action", "rollProgression" }, { "roll", 33 } });
            const Json s = state(*r);
            if (codeOf(*r) != code || bars(*r) != before || s.at("notice") != "ui.allHeld" || s.at("refusals") != refusals.get<int>() + 1 || flagged(c))
                fail("rollProgression with all four held: " + codeOf(*r).dump() + ", notice " + s.at("notice").dump() + ", refusals " + s.at("refusals").dump() + ", flags " + changeOf(c).dump());
        });
        part("chords", [&] {
            auto r = fresh();
            act(*r, { { "action", "setChordColor" }, { "color", "triads" } });
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } });
            if (H(*r) != "chords") fail("addChord holds " + H(*r));
            const Json edited = bars(*r);
            act(*r, { { "action", "rollProgression" }, { "roll", 33 } });
            if (bars(*r) != edited || state(*r).at("notice") != "ui.allHeld") fail("rollProgression with the chords held: notice " + state(*r).at("notice").dump());
            hold(*r, "chords");
            if (H(*r) != "(none)" || bars(*r) != edited) fail("toggleHold chords (off) holds " + H(*r) + " or changes the bars");
            act(*r, { { "action", "rollProgression" }, { "roll", 7 } });
            if (bars(*r) == edited || bars(*r) != built(*r) || codeOf(*r) != K(*r, 7, "funk", 0.5, Json())) fail("rollProgression 7 after the chords are free: " + entry(*r).dump());
            auto removed = fresh();
            act(*removed, { { "action", "removeChord" }, { "index", 0 } });
            if (H(*removed) != "chords") fail("removeChord holds " + H(*removed));
        });
        part("a pattern on edited bars", [&] {
            auto r = fresh();
            act(*r, { { "action", "setChordColor" }, { "color", "triads" } });
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } });
            act(*r, { { "action", "setProgressionCode" }, { "code", { 6 } } });
            if (codeOf(*r) != Json({ 6, 0, 0, 0 }) || bars(*r) != built(*r) || H(*r) != "pattern") fail("6 on edited bars: " + entry(*r).dump());
        });
        part("toggleHold and releaseHolds", [&] {
            auto r = started(); // the count free: derived().code.held says the progression's holds
            for (const char* f : { "pattern", "layout", "ending", "spice", "chords" }) {
                hold(*r, f);
                if (H(*r) != f || derivedCode(*r).at("held") != true) fail(std::string("toggleHold ") + f + " holds " + H(*r));
                // the index of the one progression, 0, is the default's
                act(*r, { { "action", "toggleHold" }, { "field", f }, { "progression", 0 } });
                if (H(*r) != "(none)" || derivedCode(*r).at("held") != false) fail(std::string("toggleHold ") + f + " twice holds " + H(*r));
            }
            hold(*r, "color");
            if (state(*r).at("chordColorFromStyle") != false || derivedCode(*r).at("held") != true) fail("toggleHold color does not hold the colour");
            hold(*r, "color");
            if (state(*r).at("chordColorFromStyle") != true) fail("toggleHold color twice holds the colour");
            const std::string before = r->session.state();
            if (flagged(hold(*r, "nope")) || r->session.state() != before) fail("toggleHold nope is not refused");
            act(*r, { { "action", "enterProgressionCode" }, { "text", "6.1" } });
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } });
            act(*r, { { "action", "setChordColor" }, { "color", "sevenths" } });
            const Json code = codeOf(*r), held = bars(*r);
            act(*r, { { "action", "releaseHolds" } });
            const Json s = state(*r);
            if (H(*r) != "(none)" || s.at("chordColorFromStyle") != true || heldCount(*r) != false || derivedCode(*r).at("held") != false || codeOf(*r) != code || bars(*r) != held || s.at("chordColor") != "sevenths")
                fail("releaseHolds: " + H(*r) + ", from style " + s.at("chordColorFromStyle").dump() + ", colour " + s.at("chordColor").dump() + ", bars kept " + std::to_string(bars(*r) == held));
        });
        part("a held colour and the style", [&] {
            auto r = fresh();
            act(*r, { { "action", "setChordColor" }, { "color", "sevenths" } });
            act(*r, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
            if (state(*r).at("chordColor") != "sevenths" || state(*r).at("chordColorFromStyle") != false) fail("rock takes the held colour: " + state(*r).at("chordColor").dump());
            auto free = fresh();
            act(*free, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
            if (state(*free).at("chordColor") != styleChordColor(Json("rock"), Json(5), true) || state(*free).at("chordColorFromStyle") != true)
                fail("rock does not bring its colour to a free one: " + state(*free).at("chordColor").dump());
        });
        part("style, richness and variant keep a held place", [&] {
            const auto withLayout = [&] { auto r = at({ 1, 1 }); hold(*r, "layout"); return r; };
            auto style = withLayout();
            act(*style, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
            if (codeOf(*style).at(1) != 1 || codeOf(*style) != K(*style, 5, "rock", 0.5, layoutOne) || H(*style) != "layout") fail("setStyle rock with the layout held: " + entry(*style).dump());
            auto rich = withLayout();
            act(*rich, { { "action", "setRichness" }, { "value", 100 } });
            if (codeOf(*rich).at(1) != 1 || codeOf(*rich) != K(*rich, 5, "funk", 1, layoutOne) || H(*rich) != "layout") fail("setRichness 100 with the layout held: " + entry(*rich).dump());
            auto variant = withLayout();
            act(*variant, { { "action", "newVariant" }, { "variant", 9 } });
            if (codeOf(*variant).at(1) != 1 || entry(*variant).at("roll") != 9 || codeOf(*variant) != K(*variant, 9, "funk", 0.5, layoutOne) || H(*variant) != "layout")
                fail("newVariant 9 with the layout held: " + entry(*variant).dump());
        });
        part("there and back", [&] {
            for (const bool held : { false, true }) {
                auto r = fresh();
                if (held) hold(*r, "layout");
                const Json code = codeOf(*r);
                for (const int v : { 0, 100, 50 }) act(*r, { { "action", "setRichness" }, { "value", v } });
                if (codeOf(*r) != code) fail(std::string(held ? "held: " : "") + "richness 0, 100, 50 gives " + codeOf(*r).dump() + ", not " + code.dump());
                act(*r, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
                act(*r, { { "action", "setStyle" }, { "style", "funk" }, { "from", "play" } });
                if (codeOf(*r) != code) fail(std::string(held ? "held: " : "") + "rock and back to funk gives " + codeOf(*r).dump() + ", not " + code.dump());
            }
        });
        part("a held place that does not fit", [&] {
            // halfV on pattern 6 (Am Dm E Am) splits the last bar, Am│E: in 3/4 it has no half (on pattern 1, which ends on E, halfV changes nothing in any meter)
            auto r = fresh();
            act(*r, { { "action", "setChordColor" }, { "color", "triads" } });
            act(*r, { { "action", "enterProgressionCode" }, { "text", "6.0.2" } });
            if (derivedCode(*r).at("progressions").at(0).at("options").at("ending").at(2).at("applies") != true) fail("halfV does not fit 6.0.2 in 4/4");
            act(*r, { { "action", "setMeter" }, { "meter", "3/4" } });
            const Json ending = derivedCode(*r).at("progressions").at(0).at("options").at("ending").at(2);
            if (codeOf(*r).at(2) != 2 || ending.at("why") != "needsHalf" || btg::validateTrack(r->session.track()) != "[]")
                fail("6.0.2 in 3/4: " + codeOf(*r).dump() + ", " + ending.dump() + ", " + btg::validateTrack(r->session.track()));
            // the dice keeps it there and rolls the free places around it
            auto d = at({ 6, 0, 2 }, 100);
            hold(*d, "ending");
            act(*d, { { "action", "setMeter" }, { "meter", "3/4" } });
            std::set<std::string> others;
            for (int roll = 1; roll <= 30; ++roll) {
                act(*d, { { "action", "rollProgression" }, { "roll", roll } });
                if (codeOf(*d).at(2) != 2 || H(*d) != "ending" || bars(*d) != built(*d)) { fail("roll " + std::to_string(roll) + " with halfV held in 3/4 gives " + entry(*d).dump()); break; }
                others.insert(codeOf(*d).dump());
            }
            if (others.size() < 2) fail("with halfV held in 3/4 the free places take " + std::to_string(others.size()) + " value(s) in 30 rolls");
        });
        part("surprise", [&] {
            const auto scaleDraw = [](const char* scale) {
                const auto& names = scaleNames();
                return (static_cast<double>(std::find(names.begin(), names.end(), scale) - names.begin()) + 0.5) / static_cast<double>(names.size());
            };
            const Json surprise = { { "action", "surprise" }, { "variant", 1234 }, { "style", 0 }, { "tempo", 0.5 }, { "scale", scaleDraw("minor") }, { "root", 0 } };
            auto r = fresh();
            act(*r, { { "action", "setRichness" }, { "value", 0 } }); // the new song's count: one
            act(*r, { { "action", "setChordColor" }, { "color", "sevenths" } });
            act(*r, { { "action", "setProgressionCode" }, { "code", { 6 } } });
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } });
            act(*r, surprise);
            const Json s = state(*r);
            if (H(*r) != "(none)" || s.at("chordColorFromStyle") != true || heldCount(*r) != false || entry(*r).at("roll") != 1234
                || codeOf(*r) != K(*r, 1234, s.at("style"), 0, Json()) || bars(*r) != built(*r) || s.at("chordColor") != styleChordColor(s.at("style"), Json(1234), true))
                fail("surprise with a new variant: " + entry(*r).dump() + ", colour " + s.at("chordColor").dump());
            auto kept = fresh();
            act(*kept, { { "action", "enterVariant" }, { "variant", 5 } });
            act(*kept, { { "action", "setRoot" }, { "root", "A" }, { "from", "start" } }); // the key is set: the scale stays, so does its mode
            act(*kept, { { "action", "setChordColor" }, { "color", "sevenths" } });
            act(*kept, { { "action", "enterProgressionCode" }, { "text", "6.1" } });
            const Json code = codeOf(*kept), before = bars(*kept);
            act(*kept, surprise);
            if (codeOf(*kept) != code || bars(*kept) != before || H(*kept) != "pattern,layout,ending,spice" || state(*kept).at("chordColorFromStyle") != false)
                fail("surprise with the variant set: " + entry(*kept).dump() + ", bars kept " + std::to_string(bars(*kept) == before));
        });
        part("key", [&] {
            // transposeBars: every chord by the roots' distance, its quality kept, named in the new key's spelling
            const auto chord = [](const char* root, const char* quality) { return Json::object({ { "root", root }, { "quality", quality } }); };
            const auto bar = [&](const char* root, const char* quality) { return Json::object({ { "chord", chord(root, quality) }, { "beats", 4 } }); };
            const auto split = [&](const char* root, const char* quality, const char* to, const char* toQuality) {
                Json b = bar(root, quality);
                b["change"] = Json::object({ { "at", 2 }, { "chord", chord(to, toQuality) } });
                return b;
            };
            const Json am = Json::object({ { "root", "A" }, { "mode", "minor" } }), cm = Json::object({ { "root", "C" }, { "mode", "minor" } });
            const Json from = Json::array({ bar("A", "min"), bar("F", "maj"), bar("C", "maj"), bar("G", "maj"), split("G", "maj", "E", "dom7"), bar("E", "maj") });
            const Json want = Json::array({ bar("C", "min"), bar("Ab", "maj"), bar("Eb", "maj"), bar("Bb", "maj"), split("Bb", "maj", "G", "dom7"), bar("G", "maj") });
            if (transposeBars(from, am, cm) != want) fail("transposeBars A minor to C minor gives " + transposeBars(from, am, cm).dump());
            if (transposeBars(transposeBars(from, am, cm), cm, am) != from) fail("transposeBars to C minor and back is not the bars");
            std::set<std::string> modes;
            for (const std::string& scale : scaleNames()) modes.insert(musicTable().at("scaleModes").at(scale).get<std::string>());
            const Json track = Json::parse(fresh()->session.track());
            for (const std::string& mode : modes)
                for (const Json& root : musicTable().at("roots")) {
                    const Json fromKey = Json::object({ { "root", "A" }, { "mode", mode } }), toKey = Json::object({ { "root", root }, { "mode", mode } });
                    Json t = track;
                    t["key"] = toKey;
                    t["bars"] = transposeBars(from, fromKey, toKey);
                    if (btg::validateTrack(t.dump()) != "[]") fail("transposed to " + toKey.dump() + ": " + btg::validateTrack(t.dump()));
                }
            // a new root: a code's untouched bars are built in the new key, the holds stay
            auto coded = at({ 6, 1 });
            hold(*coded, "pattern");
            hold(*coded, "layout");
            const Json code = codeOf(*coded);
            act(*coded, { { "action", "setRoot" }, { "root", "C" }, { "from", "play" } });
            if (codeOf(*coded) != code || bars(*coded) != built(*coded) || bars(*coded).at(0).at("chord") != chord("C", "min") || H(*coded) != "pattern,layout")
                fail("setRoot C on 6.1: " + entry(*coded).dump() + ", first bar " + bars(*coded).at(0).dump());
            // chords edited by hand move with it and stay held; the notice goes
            auto edited = fresh();
            act(*edited, { { "action", "setChordColor" }, { "color", "triads" } });
            act(*edited, { { "action", "addChord" }, { "root", "E" }, { "quality", "maj" } });
            act(*edited, { { "action", "rollProgression" }, { "roll", 3 } }); // refused: ui.allHeld
            const Json before = bars(*edited);
            act(*edited, { { "action", "setRoot" }, { "root", "C" }, { "from", "play" } });
            if (bars(*edited) != transposeBars(before, am, cm) || H(*edited) != "chords" || !state(*edited).at("notice").is_null())
                fail("setRoot C on edited chords: " + H(*edited) + ", notice " + state(*edited).at("notice").dump() + ", bars " + bars(*edited).dump().substr(0, 120));
            // a progression without a code (a profile brought the bars) moves too, it is not rolled anew
            auto profile = fresh();
            const Json cmaj = Json::object({ { "root", "C" }, { "mode", "major" } }), dmaj = Json::object({ { "root", "D" }, { "mode", "major" } });
            Json harmony = Json::object({ { "key", cmaj }, { "meter", Json::array({ 4, 4 }) }, { "bars", Json::array() } });
            for (const char* root : { "C", "F", "G", "C" }) harmony["bars"].push_back(bar(root, "maj"));
            const Json file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "CFGC" }, { "parts", Json::object({ { "harmony", harmony } }) } });
            act(*profile, { { "action", "profileSelect" }, { "key", "mine" } });
            act(*profile, { { "action", "importProfile" }, { "from", "text" }, { "text", file.dump() }, { "ids", { "cfgc" } } });
            act(*profile, { { "action", "profileSelect" }, { "key", "cfgc" } });
            act(*profile, { { "action", "loadProfile" } });
            act(*profile, { { "action", "setRoot" }, { "root", "D" }, { "from", "play" } });
            if (bars(*profile) != transposeBars(harmony.at("bars"), cmaj, dmaj) || !codeOf(*profile).is_null() || H(*profile) != "chords")
                fail("setRoot D on a profile's bars: " + entry(*profile).dump() + ", bars " + bars(*profile).dump().substr(0, 120));
            // another scale of the same mode changes nothing
            auto blues = at({ 6, 1 });
            hold(*blues, "pattern");
            const Json kept = entry(*blues), keptBars = bars(*blues), keptNotice = state(*blues).at("notice");
            act(*blues, { { "action", "setScale" }, { "scale", "blues" }, { "from", "play" } });
            if (entry(*blues) != kept || bars(*blues) != keptBars || state(*blues).at("notice") != keptNotice) fail("setScale blues from minor pentatonic: " + entry(*blues).dump());
            // another mode: the pattern rolls from the remembered roll, its hold and the chords' go, the other holds keep their numbers; a notice says so
            auto major = at({ 6, 1 });
            hold(*major, "pattern");
            hold(*major, "layout");
            const Json refusals = state(*major).at("refusals");
            act(*major, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            if (codeOf(*major) != K(*major, 5, "funk", 0.5, layoutOne) || bars(*major) != built(*major) || H(*major) != "layout" || state(*major).at("notice") != "ui.modeRerolled"
                || state(*major).at("refusals") != refusals.get<int>() + 1)
                fail("setScale major with pattern and layout held: " + entry(*major).dump() + ", notice " + state(*major).at("notice").dump());
            act(*edited, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            if (codeOf(*edited) != K(*edited, 5, "funk", 0.5, Json()) || bars(*edited) != built(*edited) || H(*edited) != "(none)" || state(*edited).at("notice") != "ui.modeRerolled")
                fail("setScale major on edited chords: " + entry(*edited).dump() + ", notice " + state(*edited).at("notice").dump());
            auto plain = fresh();
            act(*plain, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            if (codeOf(*plain) != K(*plain, 5, "funk", 0.5, Json()) || bars(*plain) != built(*plain) || H(*plain) != "(none)" || !state(*plain).at("notice").is_null())
                fail("setScale major with nothing held: " + entry(*plain).dump() + ", notice " + state(*plain).at("notice").dump());
        });
        part("storage", [&] {
            const auto save = [&](Run& r) {
                act(r, { { "action", "profileSelect" }, { "key", "session" } });
                act(r, { { "action", "saveProfile" }, { "name", "P" }, { "folder", nullptr }, { "parts", PART_IDS() }, { "id", "p" } });
            };
            const auto load = [&](Run& r, const char* id) { act(r, { { "action", "profileSelect" }, { "key", id } }); act(r, { { "action", "loadProfile" } }); };
            auto r = at({ 1, 1 });
            hold(*r, "layout");
            hold(*r, "count"); // free again: the profile keeps it so
            save(*r);
            const Json tree = Json::parse(r->storage.files.at("profiles.json"));
            if (tree.at("version") != 4) fail("the stored tree has version " + tree.at("version").dump());
            act(*r, { { "action", "start" }, { "variant", 3 } });
            load(*r, "p");
            if (H(*r) != "layout" || codeOf(*r) != Json({ 1, 1, 0, 0 }) || heldCount(*r) != false) fail("a profile with the layout held loads " + entry(*r).dump());
            auto played = at({ 1, 1 });
            hold(*played, "layout");
            act(*played, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 0 } });
            Run next(played->storage.files);
            act(next, { { "action", "resume" }, { "playing", nullptr } });
            if (H(next) != "layout" || codeOf(next) != Json({ 1, 1, 0, 0 })) fail("resume with the layout held gives " + entry(next).dump());
            // a harmony part of version 3: one entry { code, roll, chosen }; its bars those of its code (3.0.0.0 in C major, triads), or C F G C
            const Json cmaj = Json::object({ { "root", "C" }, { "mode", "major" } });
            const auto loaded = [&](const Json& progressions, bool own) {
                auto l = fresh();
                Json harmony = Json::object({ { "key", cmaj }, { "meter", Json::array({ 4, 4 }) }, { "chordColor", "triads" }, { "bars", barsFor(Json({ 3, 0, 0, 0 }), cmaj, Json(4), Json("triads")) },
                                              { "progressions", progressions } });
                if (!own) {
                    harmony["bars"] = Json::array();
                    for (const char* root : { "C", "F", "G", "C" }) harmony["bars"].push_back(Json::object({ { "chord", Json::object({ { "root", root }, { "quality", "maj" } }) }, { "beats", 4 } }));
                }
                const Json file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "Old" }, { "parts", Json::object({ { "harmony", harmony } }) } });
                act(*l, { { "action", "profileSelect" }, { "key", "mine" } });
                act(*l, { { "action", "importProfile" }, { "from", "text" }, { "text", file.dump() }, { "ids", { "old" } } });
                load(*l, "old");
                if (bars(*l) != harmony.at("bars")) fail("the part " + progressions.dump() + " does not load its bars");
                return l;
            };
            const auto old = [](bool chosen) { return Json::array({ Json::object({ { "code", { 3, 0, 0, 0 } }, { "roll", 1 }, { "chosen", chosen } }) }); };
            const std::pair<std::pair<bool, bool>, const char*> olds[] = { { { true, true }, "pattern,layout,ending,spice" }, { { false, true }, "(none)" },
                                                                         { { true, false }, "pattern,layout,ending,spice,chords" }, { { false, false }, "chords" } };
            for (const auto& [how, want] : olds) {
                const auto l = loaded(old(how.first), how.second);
                if (H(*l) != want || codeOf(*l) != Json({ 3, 0, 0, 0 })) fail(std::string("a part of version 3 with chosen ") + (how.first ? "true" : "false") + (how.second ? "" : " and bars of its own") + " loads " + H(*l) + ", not " + want);
            }
            const Json bad = sanitizeParts(Json::object({ { "harmony", Json::object({ { "key", cmaj }, { "meter", Json::array({ 4, 4 }) }, { "bars", barsFor(Json({ 3 }), cmaj, Json(4), Json("triads")) },
                                                                                       { "progressions", Json::array({ Json::object({ { "code", { 3, 0, 0, 0 } }, { "roll", 1 } }) }) } }) } }));
            if (bad.at("skipped") != 1 || bad.at("parts").at("harmony").contains("progressions")) fail("an entry without held and chosen: " + bad.dump());
        });
    }
    std::printf("holds: %d checks wrong\n", holdsWrong);
    // progression list (docs/superpowers/specs/2026-12-08-mehrere-folgen-design.md sections 2, 4, 5, 7): the session keeps one to three progressions, their bars one after
    // the other in track.bars, each with its code, its roll and its holds. A minor (start { variant: 5 }, funk, richness 0.5), triads, 4/4. Each case runs by itself.
    int progressionListWrong = 0;
    {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: progression list: %s\n", what.c_str()); ++progressionListWrong; };
        const auto part = [&](const char* name, const std::function<void()>& run) { try { run(); } catch (const std::exception& e) { fail(std::string(name) + " threw: " + e.what()); } };
        struct Run {
            SequenceStorage storage;
            btg::Session session;
            explicit Run(std::map<std::string, std::string> files = {}) : session((storage.files = std::move(files), storage)) {}
        };
        const auto state = [](const Run& r) { return Json::parse(r.session.state()); };
        const auto entries = [&](const Run& r) { return state(r).at("progressions"); };
        const auto track = [](const Run& r) { return Json::parse(r.session.track()); };
        const auto code = [](const Run& r) { return Json::parse(r.session.derived()).at("code"); };
        const auto act = [](Run& r, const Json& a) { return r.session.apply(a.dump()); };
        const auto beatsIn = [](const char* meter) { return musicTable().at("meterGrid").at(meter).at("beats"); };
        const Json am = Json::object({ { "root", "A" }, { "mode", "minor" } }), triads = "triads";
        const char* const places[4] = { "pattern", "layout", "ending", "spice" };
        const Json allFour = Json::object({ { "pattern", true }, { "layout", true }, { "ending", true }, { "spice", true }, { "chords", false } });
        const Json free = Json::object({ { "pattern", false }, { "layout", false }, { "ending", false }, { "spice", false }, { "chords", false } });
        const auto names = [](const Json& bars) { std::string out; for (const Json& b : bars) out += (out.empty() ? "" : " ") + chordName(b.at("chord")).get<std::string>(); return out; };
        const auto spanList = [](std::vector<int> lengths) {
            Json out = Json::array();
            int at = 0;
            for (const int n : lengths) { out.push_back(Json::object({ { "start", at }, { "length", n } })); at += n; }
            return out;
        };
        // the bars of progression i: its span of track.bars
        const auto barsOf = [&](const Run& r, size_t i) {
            const Json t = track(r), span = progressionSpans(t).at(i);
            const auto from = t.at("bars").begin() + span.at("start").get<std::ptrdiff_t>();
            return Json(from, from + span.at("length").get<std::ptrdiff_t>());
        };
        // a session with the codes of `text` entered (triads first)
        const auto with = [&](const char* text) {
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            act(*r, { { "action", "setChordColor" }, { "color", "triads" } });
            act(*r, { { "action", "enterProgressionCode" }, { "text", text } });
            return r;
        };
        // "1-6" with B edited by hand: its first chord removed (Dm E Am)
        const auto withEdited = [&] { auto r = with("1-6"); act(*r, { { "action", "removeChord" }, { "index", 0 }, { "progression", 1 } }); return r; };
        const auto importAndLoad = [&](Run& r, const Json& parts) {
            const Json file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "List" }, { "parts", parts } });
            act(r, { { "action", "profileSelect" }, { "key", "mine" } });
            act(r, { { "action", "importProfile" }, { "from", "text" }, { "text", file.dump() }, { "ids", { "list" } } });
            act(r, { { "action", "profileSelect" }, { "key", "list" } });
            act(r, { { "action", "loadProfile" } });
        };
        part("text and parseCode", [&] {
            auto r = with("7.3.1.2-4.0.2.0");
            const Json c = code(*r);
            if (c.at("text") != "7.3.1.2-4.0.2.0" || c.at("progressions").size() != 2 || c.at("progressions").at(1).at("text") != "4.0.2.0")
                fail("7.3.1.2-4.0.2.0 gives the text " + c.at("text").dump());
            else if (parseCode(c.at("text").get<std::string>()) != Json::array({ Json::array({ 7, 3, 1, 2 }), Json::array({ 4, 0, 2, 0 }) })) fail("parseCode does not read the text back");
            if (parseCode("1-6") != Json::array({ Json::array({ 1 }), Json::array({ 6 }) })) fail("parseCode(\"1-6\") is " + parseCode("1-6").dump());
            for (const char* bad : { "1-2-3-4", "1-", "-1", "1--6", "1-*", "*", "1 -6" }) if (!parseCode(bad).is_null()) fail(std::string("parseCode(\"") + bad + "\") is " + parseCode(bad).dump());
            const std::string full = "9999.9999.9999.9999-9999.9999.9999.9999-9999.9999.9999.9999";
            if (full.size() != 59 || parseCode(full).size() != 3) fail("a text of 59 characters with three full groups is not read");
            // the field takes 64 characters: 59 are read (no code of the key: refused with the notice), 65 are no valid action
            const Json refusals = state(*r).at("refusals");
            act(*r, { { "action", "enterProgressionCode" }, { "text", full } });
            if (state(*r).at("notice") != "ui.codeInvalid" || state(*r).at("refusals") != refusals.get<int>() + 1) fail("59 characters: notice " + state(*r).at("notice").dump());
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1-*" } });
            if (state(*r).at("notice") != "ui.codeInvalid" || entries(*r).size() != 2) fail("\"1-*\" is not refused with the notice");
            const std::string before = r->session.state();
            act(*r, { { "action", "enterProgressionCode" }, { "text", std::string(65, '1') } });
            if (r->session.state() != before) fail("65 characters are taken");
        });
        part("enterProgressionCode", [&] {
            auto r = with("1-6");
            const Json e = entries(*r), t = track(*r);
            if (e.size() != 2 || names(t.at("bars")) != "Am Am Dm E Am Dm E Am" || t.value("progressions", Json()) != spanList({ 4, 4 }))
                fail("\"1-6\": " + std::to_string(e.size()) + " entries, bars " + names(t.at("bars")) + ", progressions " + t.value("progressions", Json()).dump());
            for (const Json& one : e) if (one.at("held") != allFour) fail("\"1-6\" holds " + one.at("held").dump());
            if (state(*r).at("held").at("count") != true || code(*r).at("text") != "1.0.0.0-6.0.0.0") fail("\"1-6\": count " + state(*r).at("held").dump() + ", text " + code(*r).at("text").dump());
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1" } });
            if (entries(*r).size() != 1 || track(*r).contains("progressions") || names(track(*r).at("bars")) != "Am Am Dm E") fail("\"1\" after \"1-6\": " + entries(*r).dump());
        });
        part("setProgressionCode of B", [&] {
            auto r = with("1-6");
            const Json before = entries(*r), a = barsOf(*r, 0);
            act(*r, { { "action", "setProgressionCode" }, { "code", { 6, 1, 0, 0 } }, { "progression", 1 } });
            const Json after = entries(*r);
            if (after.at(0) != before.at(0) || barsOf(*r, 0) != a) fail("6.1.0.0 for B changes A: " + after.at(0).dump());
            if (after.at(1).at("code") != Json({ 6, 1, 0, 0 }) || barsOf(*r, 1) != barsFor(Json({ 6, 1 }), am, Json(4), triads) || track(*r).at("progressions") != spanList({ 4, 8 }))
                fail("6.1.0.0 for B: " + after.at(1).dump() + ", progressions " + track(*r).at("progressions").dump());
        });
        part("rollProgression of B", [&] {
            auto r = with("1-6");
            for (const char* f : places) act(*r, { { "action", "toggleHold" }, { "field", f }, { "progression", 1 } });
            if (entries(*r).at(1).at("held") != free || entries(*r).at(0).at("held") != allFour) fail("toggleHold of B's four places: " + entries(*r).dump());
            const Json a = entries(*r).at(0), aBars = barsOf(*r, 0), b = entries(*r).at(1).at("code");
            bool changed = false;
            for (int roll = 1; roll <= 50; ++roll) {
                act(*r, { { "action", "rollProgression" }, { "roll", roll }, { "progression", 1 } });
                const Json e = entries(*r).at(1);
                if (entries(*r).at(0) != a || barsOf(*r, 0) != aBars || e.at("roll") != roll || barsOf(*r, 1) != barsFor(e.at("code"), am, Json(4), triads)) { fail("roll " + std::to_string(roll) + " of B: " + entries(*r).dump()); break; }
                changed = changed || e.at("code") != b;
            }
            if (!changed) fail("50 rolls of B never change it");
        });
        part("removeChord and addChord in B", [&] {
            auto r = with("1-6");
            const Json a = entries(*r).at(0), aBars = barsOf(*r, 0);
            act(*r, { { "action", "removeChord" }, { "index", 0 }, { "progression", 1 } });
            const Json c = code(*r);
            if (names(barsOf(*r, 1)) != "Dm E Am" || entries(*r).at(1).at("held").at("chords") != true || c.at("text") != "1.0.0.0-*" || c.at("progressions").at(1).at("edited") != true
                || c.at("progressions").at(1).at("text") != "*" || c.at("progressions").at(0).at("edited") != false || entries(*r).at(0) != a || barsOf(*r, 0) != aBars)
                fail("removeChord 0 of B: B " + names(barsOf(*r, 1)) + ", " + entries(*r).at(1).dump() + ", text " + c.at("text").dump());
            act(*r, { { "action", "addChord" }, { "root", "G" }, { "quality", "maj" }, { "progression", 1 } });
            act(*r, { { "action", "addChord" }, { "root", "C" }, { "quality", "maj" }, { "half", true }, { "progression", 1 } });
            if (names(barsOf(*r, 1)) != "Dm E Am G" || !barsOf(*r, 1).back().contains("change") || barsOf(*r, 0) != aBars) fail("addChord G and half C in B: B " + names(barsOf(*r, 1)) + ", A " + names(barsOf(*r, 0)));
            while (barsOf(*r, 1).size() < 32) act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" }, { "progression", 1 } });
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" }, { "progression", 1 } });
            if (barsOf(*r, 1).size() != 32 || state(*r).at("notice") != "ui.progressionFull") fail("the 33rd chord of B: " + std::to_string(barsOf(*r, 1).size()) + ", notice " + state(*r).at("notice").dump());
            act(*r, { { "action", "addChord" }, { "root", "C" }, { "quality", "maj" } });
            if (barsOf(*r, 0).size() != 5 || !state(*r).at("notice").is_null() || barsOf(*r, 1).size() != 32) fail("A does not grow while B is full: A " + names(barsOf(*r, 0)));
        });
        part("setChordColor", [&] {
            auto r = withEdited();
            const Json b = barsOf(*r, 1);
            act(*r, { { "action", "setChordColor" }, { "color", "sevenths" } });
            if (barsOf(*r, 0) != barsFor(Json({ 1 }), am, Json(4), Json("sevenths")) || barsOf(*r, 1) != colorProgression(b, Json("sevenths"), am))
                fail("sevenths: A " + names(barsOf(*r, 0)) + ", B " + names(barsOf(*r, 1)));
        });
        part("setMeter", [&] {
            auto r = withEdited();
            Json b = barsOf(*r, 1);
            act(*r, { { "action", "setMeter" }, { "meter", "3/4" } });
            for (Json& bar : b) bar["beats"] = beatsIn("3/4");
            if (barsOf(*r, 0) != barsFor(Json({ 1 }), am, beatsIn("3/4"), triads) || barsOf(*r, 1) != b) fail("3/4: A " + barsOf(*r, 0).dump().substr(0, 80) + ", B " + barsOf(*r, 1).dump().substr(0, 80));
        });
        part("setRoot", [&] {
            auto r = withEdited();
            const Json b = barsOf(*r, 1), cm = Json::object({ { "root", "C" }, { "mode", "minor" } });
            act(*r, { { "action", "setRoot" }, { "root", "C" }, { "from", "play" } });
            if (barsOf(*r, 0) != barsFor(Json({ 1 }), cm, Json(4), triads) || barsOf(*r, 1) != transposeBars(b, am, cm) || entries(*r).at(1).at("held").at("chords") != true)
                fail("C: A " + names(barsOf(*r, 0)) + ", B " + names(barsOf(*r, 1)) + ", " + entries(*r).at(1).dump());
        });
        part("setScale major", [&] {
            auto r = withEdited();
            act(*r, { { "action", "setScale" }, { "scale", "major" }, { "from", "play" } });
            const Json key = state(*r).at("track").at("key"), kept = Json::array({ nullptr, 0, 0, 0 });
            const Json held = Json::object({ { "pattern", false }, { "layout", true }, { "ending", true }, { "spice", true }, { "chords", false } });
            for (size_t i = 0; i < 2; ++i) {
                const Json e = entries(*r).at(i);
                const Json want = rollCode(key, Json(4), triads, e.at("roll").get<double>(), Json("funk"), 0.5, kept);
                if (e.at("code") != want || barsOf(*r, i) != barsFor(want, key, Json(4), triads) || e.at("held") != held) fail("major, progression " + std::to_string(i) + ": " + e.dump() + ", not " + want.dump());
            }
            if (state(*r).at("notice") != "ui.modeRerolled") fail("major: notice " + state(*r).at("notice").dump());
        });
        part("position", [&] {
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            Json bars = barsFor(Json({ 1 }), am, Json(4), triads);
            for (const Json& b : barsFor(Json({ 6 }), am, Json(4), triads)) bars.push_back(b);
            const auto entryOf = [&](const Json& c) { return Json::object({ { "code", c }, { "roll", 5 }, { "held", free } }); };
            const Json harmony = Json::object({ { "key", am }, { "meter", Json::array({ 4, 4 }) }, { "chordColor", "triads" }, { "bars", bars }, { "lengths", { 4, 4 } },
                                                { "progressions", Json::array({ entryOf(Json({ 1, 0, 0, 0 })), entryOf(Json({ 6, 0, 0, 0 })) }) } });
            const Json form = Json::object({ { "form", Json::object({ { "sections", Json::array({ Json::object({ { "type", "verse" }, { "bars", 8 } }),
                                                                                                 Json::object({ { "type", "chorus" }, { "bars", 8 }, { "progression", 1 } }) }) } }) } });
            importAndLoad(*r, Json::object({ { "harmony", harmony }, { "form", form } }));
            if (track(*r).at("bars") != bars || entries(*r).size() != 2) { fail("the profile with two progressions does not load: " + entries(*r).dump()); return; }
            for (int bar = 0; bar < 16; ++bar) {
                const Json p = Json::parse(r->session.position(bar * 4 + 1));
                const std::string at = "bar " + std::to_string(bar) + ": ";
                const int playing = bar >= 8 ? 1 : 0;
                if (p.contains("progression") || p.at("progressions").size() != 2 || p.at("playing") != playing || p.at("index") != bar % 4) { fail(at + "playing " + p.at("playing").dump() + ", index " + p.at("index").dump()); continue; }
                if (p.at("progressions").at(playing).at(bar % 4).at("role") != "now") fail(at + "the bar that sounds is not now: " + p.at("progressions").dump());
                if (bar == 7 && (p.at("upcoming") != 1 || p.at("progressions").at(1).at(0).at("role") != "next")) fail(at + "upcoming " + p.at("upcoming").dump() + ", " + p.at("progressions").at(1).dump());
                if (bar < 7 && !p.at("upcoming").is_null()) fail(at + "upcoming " + p.at("upcoming").dump());
            }
            act(*r, { { "action", "setFormTemplate" }, { "template", "off" } });
            for (int bar = 0; bar < 16; ++bar) if (Json::parse(r->session.position(bar * 4 + 1)).at("playing") != 0) fail("without a form bar " + std::to_string(bar) + " plays another progression than A");
        });
        part("one progression", [&] {
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            act(*r, { { "action", "setRichness" }, { "value", 0 } }); // the dice gives one progression, nothing held
            const Json c = code(*r), e = entries(*r).at(0), t = track(*r), s = state(*r);
            const Json one = Json::object({ { "text", codeText(e.at("code")) }, { "edited", false }, { "options", codeOptions(e.at("code"), t.at("key"), Json(4), s.at("chordColor")) }, { "sounds", true } });
            if (c.at("text") != codeText(e.at("code")) || c.at("held") != false || c.at("progressions") != Json::array({ one })) fail("derived().code of one progression: " + c.dump().substr(0, 200));
            for (const double beats : { 0.0, 13.0, 50.0 }) {
                const Json p = Json::parse(r->session.position(beats));
                const Json roles = progressionRoles(t, p.at("bar"));
                bool same = p.at("progressions").size() == 1 && p.at("progressions").at(0).size() == t.at("bars").size();
                for (size_t i = 0; same && i < roles.size(); ++i) same = p.at("progressions").at(0).at(i).at("role") == roles.at(i);
                if (!same || p.at("playing") != 0 || !p.at("upcoming").is_null() || p.at("index") != ChordIndex(t.at("bars"), t.at("form"), Json())(p.at("bar").get<double>()))
                    fail("position(" + std::to_string(beats) + ") of one progression: playing " + p.at("playing").dump() + ", index " + p.at("index").dump());
            }
        });
        part("storage", [&] {
            auto r = withEdited();
            const Json saved = entries(*r), t = track(*r);
            const Json captured = captureParts(state(*r), Json::array({ "harmony" })).at("harmony");
            if (captured.value("lengths", Json()) != Json({ 4, 3 })) fail("the harmony part has the lengths " + captured.value("lengths", Json()).dump());
            act(*r, { { "action", "profileSelect" }, { "key", "session" } });
            act(*r, { { "action", "saveProfile" }, { "name", "P" }, { "folder", nullptr }, { "parts", PART_IDS() }, { "id", "p" } });
            act(*r, { { "action", "start" }, { "variant", 3 } });
            act(*r, { { "action", "profileSelect" }, { "key", "p" } });
            act(*r, { { "action", "loadProfile" } });
            if (entries(*r) != saved || track(*r).at("bars") != t.at("bars") || track(*r).value("progressions", Json()) != spanList({ 4, 3 }) || state(*r).at("held").at("count") != true)
                fail("a profile with two progressions loads " + entries(*r).dump() + ", progressions " + track(*r).value("progressions", Json()).dump());
            auto played = withEdited();
            act(*played, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 0 } });
            Run next(played->storage.files);
            act(next, { { "action", "resume" }, { "playing", nullptr } });
            if (entries(next) != entries(*played) || track(next).at("bars") != track(*played).at("bars") || track(next).value("progressions", Json()) != spanList({ 4, 3 }))
                fail("resume with two progressions gives " + entries(next).dump() + ", progressions " + track(next).value("progressions", Json()).dump());
            // a part that is not right: four progressions, lengths that do not fit the bars, a progression above 32 bars; and entries that are not one per length
            const auto harmony = [&](int times, const Json& lengths, size_t count) {
                Json bars = Json::array();
                for (int k = 0; k < times; ++k) for (const Json& b : barsFor(Json({ 1 }), am, Json(4), triads)) bars.push_back(b);
                Json list = Json::array();
                for (size_t k = 0; k < count; ++k) list.push_back(Json::object({ { "code", { 1, 0, 0, 0 } }, { "roll", 5 }, { "held", free } }));
                return sanitizeParts(Json::object({ { "harmony", Json::object({ { "key", am }, { "meter", Json::array({ 4, 4 }) }, { "bars", bars }, { "lengths", lengths }, { "progressions", list } }) } }));
            };
            const Json good = harmony(2, Json({ 4, 4 }), 2);
            if (good.at("skipped") != 0 || good.at("parts").at("harmony").at("lengths") != Json({ 4, 4 }) || good.at("parts").at("harmony").at("progressions").size() != 2) fail("a part with two progressions: " + good.dump().substr(0, 200));
            for (const auto& [bad, what] : { std::pair { harmony(4, Json({ 4, 4, 4, 4 }), 4), "four progressions" }, std::pair { harmony(2, Json({ 4, 3 }), 2), "lengths that do not fit the bars" },
                                             std::pair { harmony(10, Json({ 33, 7 }), 2), "a progression of 33 bars" } })
                if (bad.at("skipped") != 1 || bad.at("parts").contains("harmony")) fail(std::string(what) + " gives " + bad.dump().substr(0, 200));
            const Json mismatch = harmony(2, Json({ 4, 4 }), 1);
            if (mismatch.at("skipped") != 1 || mismatch.at("parts").at("harmony").contains("progressions")) fail("one entry for two lengths gives " + mismatch.dump().substr(0, 200));
            // without `lengths` the part is one progression: 32 bars load, 33 do not (a second progression could not join it)
            for (const int n : { 32, 33 }) {
                const Json one = sanitizeParts(Json::object({ { "harmony", Json::object({ { "key", am }, { "meter", Json::array({ 4, 4 }) },
                    { "bars", Json(std::vector<Json>(static_cast<size_t>(n), barsFor(Json({ 1 }), am, Json(4), triads).at(0))) } }) } }));
                const bool loads = one.at("skipped") == 0 && one.at("parts").contains("harmony"), dropped = one.at("skipped") == 1 && !one.at("parts").contains("harmony");
                if (n == 32 ? !loads : !dropped) fail("one progression of " + std::to_string(n) + " bars without lengths gives " + one.dump().substr(0, 200));
            }
        });
        part("an entry without a code holds only its chords", [&] {
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            Json bars = Json::array();
            for (const char* root : { "C", "F", "G", "C" }) bars.push_back(Json::object({ { "chord", Json::object({ { "root", root }, { "quality", "maj" } }) }, { "beats", 4 } }));
            importAndLoad(*r, Json::object({ { "harmony", Json::object({ { "key", Json::object({ { "root", "C" }, { "mode", "major" } }) }, { "meter", Json::array({ 4, 4 }) }, { "bars", bars } }) } }));
            if (!entries(*r).at(0).at("code").is_null()) { fail("the profile without a code has one: " + entries(*r).dump()); return; }
            const std::string before = r->session.state();
            for (const char* f : places) if (act(*r, { { "action", "toggleHold" }, { "field", f } }).restart || r->session.state() != before) fail(std::string("toggleHold ") + f + " on an entry without a code is taken");
            act(*r, { { "action", "toggleHold" }, { "field", "chords" } });
            if (entries(*r).at(0).at("held") != free) fail("toggleHold chords on an entry without a code: " + entries(*r).dump());
            if (act(*r, { { "action", "toggleHold" }, { "field", "chords" }, { "progression", 1 } }).restart || entries(*r).at(0).at("held") != free) fail("toggleHold of a progression that is not there is taken");
        });
        part("place holds of an entry without a code are not read", [&] {
            // as stored (held) and of version 3 (chosen): the four places held on an entry without a code load free
            Json bars = Json::array();
            for (const char* root : { "C", "F", "G", "C" }) bars.push_back(Json::object({ { "chord", Json::object({ { "root", root }, { "quality", "maj" } }) }, { "beats", 4 } }));
            const Json cmaj = Json::object({ { "root", "C" }, { "mode", "major" } });
            const Json four = Json::object({ { "pattern", true }, { "layout", true }, { "ending", true }, { "spice", true }, { "chords", false } });
            const Json stored = Json::object({ { "code", nullptr }, { "roll", 5 }, { "held", four } }), old = Json::object({ { "code", nullptr }, { "roll", 5 }, { "chosen", true } });
            for (const auto& [entry, chords] : { std::pair { stored, false }, std::pair { old, true } }) {
                auto r = std::make_unique<Run>();
                act(*r, { { "action", "start" }, { "variant", 5 } });
                importAndLoad(*r, Json::object({ { "harmony", Json::object({ { "key", cmaj }, { "meter", Json::array({ 4, 4 }) }, { "bars", bars }, { "progressions", Json::array({ entry }) } }) } }));
                Json want = free;
                want["chords"] = chords;
                if (entries(*r).at(0).at("held") != want) { fail(entry.dump() + " loads " + entries(*r).dump()); continue; }
                if (!chords && code(*r).at("held") != false) fail(entry.dump() + ": derived().code.held is true with nothing held");
                act(*r, { { "action", "setProgressionCode" }, { "code", { 3 } } });
                Json pattern = free;
                pattern["pattern"] = true;
                if (entries(*r).at(0).at("held") != pattern) fail(entry.dump() + ", then setProgressionCode 3 holds " + entries(*r).at(0).at("held").dump());
            }
        });
        // the song has one chord colour: a dice never changes it while the chords of a progression are held; when none are, a free colour that lags behind the
        // style catches up at the next roll and every progression takes it (fix round 1 of task 5)
        const Json five = Json(styleChordColor(Json("funk"), Json(5), true));
        int other = 0; // a variant whose colour of funk is not that of variant 5
        for (int v = 6; v < 400 && other == 0; ++v) if (Json(styleChordColor(Json("funk"), Json(v), true)) != five) other = v;
        const auto freePlaces = [&](Run& r, int progression) { for (const char* f : places) act(r, { { "action", "toggleHold" }, { "field", f }, { "progression", progression } }); };
        // the entry's code as rollCode gives it from its roll in funk at 0.5, nothing held, against the codes of the entries before it (B is rolled to fit A), and its bars
        const auto rolled = [&](const Run& r, size_t i, const Json& color) {
            Json others = Json::array();
            for (size_t k = 0; k < i; ++k) others.push_back(entries(r).at(k).at("code"));
            const Json e = entries(r).at(i), code = rollCode(am, Json(4), color, e.at("roll").get<double>(), Json("funk"), 0.5, Json(), i ? others : Json());
            return e.at("code") == code && barsOf(r, i) == barsFor(code, am, Json(4), color);
        };
        part("a new variant leaves held chords and the colour", [&] {
            if (other == 0) { fail("no variant below 400 gives funk another colour than variant 5"); return; }
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1-6" } });
            act(*r, { { "action", "removeChord" }, { "index", 0 }, { "progression", 1 } });
            freePlaces(*r, 0);
            const Json color = state(*r).at("chordColor"), b = barsOf(*r, 1);
            if (color != five || state(*r).at("chordColorFromStyle") != true) { fail("the colour before the variant is " + color.dump()); return; }
            act(*r, { { "action", "newVariant" }, { "variant", other } });
            if (state(*r).at("chordColor") != color || barsOf(*r, 1) != b || !rolled(*r, 0, color) || code(*r).at("progressions").at(1).at("text") != "*")
                fail("newVariant " + std::to_string(other) + " with B's chords held: colour " + state(*r).at("chordColor").dump() + ", B kept " + std::to_string(barsOf(*r, 1) == b) + ", " + entries(*r).dump().substr(0, 160));
        });
        part("a held A and the colour, then the colour catches up", [&] {
            if (other == 0) return;
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1-6" } });
            act(*r, { { "action", "removeChord" }, { "index", 0 } });
            freePlaces(*r, 1);
            const Json color = state(*r).at("chordColor"), a = barsOf(*r, 0);
            act(*r, { { "action", "newVariant" }, { "variant", other } });
            act(*r, { { "action", "rollProgression" }, { "roll", 7 }, { "progression", 1 } });
            if (state(*r).at("chordColor") != color || barsOf(*r, 0) != a || !rolled(*r, 1, color))
                fail("rollProgression of B with A's chords held: colour " + state(*r).at("chordColor").dump() + ", A kept " + std::to_string(barsOf(*r, 0) == a) + ", " + entries(*r).dump().substr(0, 160));
            act(*r, { { "action", "releaseHolds" } });
            act(*r, { { "action", "rollProgression" }, { "roll", 9 }, { "progression", 1 } });
            const Json now = Json(styleChordColor(Json("funk"), Json(other), true));
            if (state(*r).at("chordColor") != now || barsOf(*r, 0) != colorProgression(a, now, am) || !rolled(*r, 1, now))
                fail("the roll after releaseHolds: colour " + state(*r).at("chordColor").dump() + ", not " + now.dump() + ", A recoloured " + std::to_string(barsOf(*r, 0) == colorProgression(a, now, am)));
        });
    }
    std::printf("progression list: %d checks wrong\n", progressionListWrong);
    // part progressions (docs/superpowers/specs/2026-12-08-mehrere-folgen-design.md section 3, Setzungen 3, 12, 20): a chorus plays B, a bridge C, every other part A; a part
    // that is not locked follows the rule when the form is rolled and when the count changes, a locked one keeps its progression while there is one; 0 is no field.
    // Start { variant: 5 }, the template pop rolled again until its form has a bridge. Each case runs by itself.
    int partProgressionsWrong = 0;
    {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: part progressions: %s\n", what.c_str()); ++partProgressionsWrong; };
        const auto part = [&](const char* name, const std::function<void()>& run) { try { run(); } catch (const std::exception& e) { fail(std::string(name) + " threw: " + e.what()); } };
        struct Run {
            SequenceStorage storage;
            btg::Session session;
            explicit Run(std::map<std::string, std::string> files = {}) : session((storage.files = std::move(files), storage)) {}
        };
        const auto state = [](const Run& r) { return Json::parse(r.session.state()); };
        const auto track = [](const Run& r) { return Json::parse(r.session.track()); };
        const auto derived = [](const Run& r) { return Json::parse(r.session.derived()); };
        const auto act = [](Run& r, const Json& a) { return r.session.apply(a.dump()); };
        const auto sections = [&](const Run& r) { return track(r).at("form").at("sections"); };
        const auto sounds = [&](const Run& r) { const Json d = derived(r); Json out = Json::array(); for (const Json& p : d.at("code").at("progressions")) out.push_back(p.at("sounds")); return out; };
        const auto has = [](const Json& secs, const char* type) { return std::any_of(secs.begin(), secs.end(), [&](const Json& p) { return p.at("type") == type; }); };
        const auto indexOf = [](const Json& secs, const char* type) { for (size_t i = 0; i < secs.size(); ++i) if (secs[i].at("type") == type) return static_cast<int>(i); return -1; };
        const auto ruleOf = [](const Json& type, size_t count) { const int p = type == "chorus" ? 1 : type == "bridge" ? 2 : 0; return p < static_cast<int>(count) ? p : 0; };
        // what is wrong with the parts that are not locked under the rule with `count` progressions, and with derived().form.blocks (every part's index); "" when nothing
        const auto ruleWrong = [&](const Run& r, size_t count) -> std::string {
            const Json secs = sections(r), blocks = derived(r).at("form").at("blocks");
            for (size_t i = 0; i < secs.size(); ++i) {
                const Json& p = secs[i];
                const int own = p.contains("progression") ? p.at("progression").get<int>() : 0;
                if (p.contains("progression") && p.at("progression") == 0) return "part " + std::to_string(i) + " carries progression 0";
                if (blocks.at(i).at("progression") != (own < static_cast<int>(count) ? own : 0)) return "block " + std::to_string(i) + " shows " + blocks.at(i).at("progression").dump() + " for " + p.dump();
                if (p.value("locked", false) != true && own != ruleOf(p.at("type"), count)) return "part " + std::to_string(i) + " is " + p.dump() + " with " + std::to_string(count) + " progressions";
            }
            return "";
        };
        // pop rolled again until the form has a chorus and a bridge, then the codes of `text` entered (the empty text: none entered, one progression)
        const auto bridged = [&](const char* text) {
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            act(*r, { { "action", "setFormTemplate" }, { "template", "pop" } });
            for (int k = 0; k < 60 && !(has(sections(*r), "bridge") && has(sections(*r), "chorus")); ++k) act(*r, { { "action", "rerollForm" } });
            if (!has(sections(*r), "bridge") || !has(sections(*r), "chorus")) throw std::runtime_error("60 rolls of pop give no form with a chorus and a bridge");
            if (*text) act(*r, { { "action", "enterProgressionCode" }, { "text", text } });
            return r;
        };
        const auto select = [&](Run& r, int index) { act(r, { { "action", "selectPart" }, { "index", index } }); };
        const auto importAndLoad = [&](Run& r, const Json& parts) {
            const Json file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "Parts" }, { "parts", parts } });
            act(r, { { "action", "profileSelect" }, { "key", "mine" } });
            act(r, { { "action", "importProfile" }, { "from", "text" }, { "text", file.dump() }, { "ids", { "parts" } } });
            act(r, { { "action", "profileSelect" }, { "key", "parts" } });
            act(r, { { "action", "loadProfile" } });
        };
        const Json am = Json::object({ { "root", "A" }, { "mode", "minor" } });
        const auto twoProgressions = [&] { // a harmony part with "1-6" in A minor, triads
            Json bars = barsFor(Json({ 1 }), am, Json(4), Json("triads"));
            for (const Json& b : barsFor(Json({ 6 }), am, Json(4), Json("triads"))) bars.push_back(b);
            const Json free = Json::object({ { "pattern", false }, { "layout", false }, { "ending", false }, { "spice", false }, { "chords", false } });
            return Json::object({ { "key", am }, { "meter", Json::array({ 4, 4 }) }, { "chordColor", "triads" }, { "bars", bars }, { "lengths", { 4, 4 } },
                                  { "progressions", Json::array({ Json::object({ { "code", { 1, 0, 0, 0 } }, { "roll", 5 }, { "held", free } }), Json::object({ { "code", { 6, 0, 0, 0 } }, { "roll", 5 }, { "held", free } }) }) } });
        };
        part("three progressions", [&] {
            auto r = bridged("1-6-16");
            if (state(*r).at("progressions").size() != 3) { fail("\"1-6-16\" gives " + state(*r).at("progressions").dump()); return; }
            if (const std::string wrong = ruleWrong(*r, 3); !wrong.empty()) fail("three progressions: " + wrong);
            for (const Json& p : sections(*r)) if (p.value("locked", false) == true) fail("a part of the rolled form is locked: " + p.dump());
            if (sounds(*r) != Json::array({ true, true, true })) fail("three progressions sound " + sounds(*r).dump());
            act(*r, { { "action", "rerollForm" } });
            if (const std::string wrong = ruleWrong(*r, 3); !wrong.empty()) fail("three progressions, the form rolled again: " + wrong);
        });
        part("two progressions and progressionCap", [&] {
            auto r = bridged("1-6");
            const Json secs = sections(*r);
            if (const std::string wrong = ruleWrong(*r, 2); !wrong.empty()) fail("two progressions: " + wrong);
            if (secs.at(indexOf(secs, "bridge")).contains("progression") || sounds(*r) != Json::array({ true, true })) fail("two progressions: the bridge " + secs.at(indexOf(secs, "bridge")).dump() + ", sounds " + sounds(*r).dump());
            const auto formOf = [](std::vector<const char*> types) { Json s = Json::array(); for (const char* t : types) s.push_back(Json::object({ { "type", t }, { "bars", 8 } })); return Json::object({ { "sections", s } }); };
            if (progressionCap(track(*r).at("form")) != 3) fail("progressionCap of a form with chorus and bridge is " + std::to_string(progressionCap(track(*r).at("form"))));
            for (const auto& [form, want] : { std::pair { formOf({ "verse", "chorus", "verse", "chorus" }), 2 }, std::pair { formOf({ "intro", "verse", "outro" }), 1 }, std::pair { formOf({ "verse", "bridge", "verse" }), 1 },
                                              std::pair { formOf({ "chorus", "bridge" }), 3 }, std::pair { Json(), 1 } })
                if (progressionCap(form) != want) fail("progressionCap of " + form.dump() + " is " + std::to_string(progressionCap(form)) + ", not " + std::to_string(want));
        });
        part("three to one and back to two", [&] {
            auto r = bridged("1-6-16");
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1" } });
            for (const Json& p : sections(*r)) if (p.contains("progression")) fail("one progression: a part carries " + p.dump());
            if (track(*r).contains("progressions") || sounds(*r) != Json::array({ true })) fail("one progression: track.progressions " + track(*r).value("progressions", Json()).dump() + ", sounds " + sounds(*r).dump());
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1-6" } });
            if (const std::string wrong = ruleWrong(*r, 2); !wrong.empty()) fail("back to two: " + wrong);
        });
        part("a verse given B by hand", [&] {
            auto r = bridged("1-6-16");
            const int verse = indexOf(sections(*r), "verse");
            select(*r, verse);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 1 } });
            const Json p = sections(*r).at(verse);
            if (p.value("progression", Json()) != 1 || p.value("locked", false) != true || derived(*r).at("form").at("blocks").at(verse).at("progression") != 1) { fail("editPart progression 1 on a verse: " + p.dump()); return; }
            act(*r, { { "action", "rerollForm" } });
            const auto holds = [](const Json& list, const Json& one) { return std::any_of(list.begin(), list.end(), [&](const Json& s) { return json::parse(s.dump()) == json::parse(one.dump()); }); }; // in any order of the keys
            const Json secs = sections(*r);
            if (!holds(secs, p)) fail("the locked verse with B is gone after rerollForm: " + secs.dump().substr(0, 300));
            if (const std::string wrong = ruleWrong(*r, 3); !wrong.empty()) fail("rerollForm with the verse locked: " + wrong);
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1" } });
            Json after = p;
            after.erase("progression");
            if (!holds(sections(*r), after)) fail("after \"1\" the locked verse is not there without its field: " + sections(*r).dump().substr(0, 300));
        });
        part("editPart progression: an index without a progression, null, 0", [&] {
            auto r = bridged("1-6");
            const Json secs = sections(*r);
            const int verse = indexOf(secs, "verse"), chorus = indexOf(secs, "chorus");
            select(*r, verse);
            const std::string before = r->session.state();
            for (const Json& v : { Json(2), Json(-1), Json(0.5), Json("1"), Json(true) })
                if (act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", v } }).restart || r->session.state() != before) fail("editPart progression " + v.dump() + " with two progressions is taken");
            select(*r, chorus);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 0 } });
            if (sections(*r).at(chorus).contains("progression") || sections(*r).at(chorus).value("locked", false) != true || derived(*r).at("form").at("blocks").at(chorus).at("progression") != 0)
                fail("editPart progression 0 on a chorus: " + sections(*r).at(chorus).dump());
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", nullptr } });
            if (sections(*r).at(chorus).value("progression", Json()) != 1) fail("editPart progression null on a chorus: " + sections(*r).at(chorus).dump());
            select(*r, verse);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 1 } });
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", nullptr } });
            if (sections(*r).at(verse).contains("progression")) fail("editPart progression null on a verse: " + sections(*r).at(verse).dump());
        });
        part("copyPart and the type", [&] {
            auto r = bridged("1-6-16");
            const int chorus = indexOf(sections(*r), "chorus");
            select(*r, chorus);
            act(*r, { { "action", "copyPart" } });
            if (sections(*r).at(chorus + 1).value("progression", Json()) != 1) fail("copyPart of a chorus: " + sections(*r).at(chorus + 1).dump());
            const int verse = indexOf(sections(*r), "verse");
            select(*r, verse);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 2 } });
            act(*r, { { "action", "editPart" }, { "field", "type" }, { "value", "chorus" } });
            if (sections(*r).at(verse).at("type") != "chorus" || sections(*r).at(verse).value("progression", Json()) != 2) fail("a verse with C made a chorus: " + sections(*r).at(verse).dump());
            const int other = indexOf(sections(*r), "verse");
            select(*r, other);
            act(*r, { { "action", "editPart" }, { "field", "type" }, { "value", "chorus" } });
            if (sections(*r).at(other).contains("progression")) fail("a verse with A made a chorus: " + sections(*r).at(other).dump());
        });
        part("without a form", [&] {
            auto r = bridged("1-6-16");
            act(*r, { { "action", "setFormTemplate" }, { "template", "off" } });
            if (sounds(*r) != Json::array({ true, false, false }) || state(*r).at("progressions").size() != 3) fail("without a form: sounds " + sounds(*r).dump() + ", " + std::to_string(state(*r).at("progressions").size()) + " entries");
            act(*r, { { "action", "setFormTemplate" }, { "template", "pop" } });
            if (const std::string wrong = ruleWrong(*r, 3); !wrong.empty()) fail("the form back: " + wrong);
            if (!has(sections(*r), "chorus")) fail("pop has no chorus: " + sections(*r).dump().substr(0, 200));
        });
        part("only the form rolled", [&] {
            auto r = bridged("1-6-16");
            const auto kept = [&] { const Json s = state(*r), t = track(*r); return Json::array({ s.at("progressions"), s.at("held"), t.at("bars"), t.at("progressions"), derived(*r).at("code").at("text") }); };
            const Json before = kept();
            for (const Json& a : { Json::object({ { "action", "rerollForm" } }), Json::object({ { "action", "setFormTemplate" }, { "template", "rock" } }),
                                   Json::object({ { "action", "setFormTarget" }, { "bars", 64 } }), Json::object({ { "action", "releaseStructure" } }) }) {
                act(*r, a);
                if (kept() != before) fail(a.dump() + " changes the progressions: " + kept().dump().substr(0, 300));
                if (const std::string wrong = ruleWrong(*r, 3); !wrong.empty()) fail(a.dump() + ": " + wrong);
            }
        });
        part("a profile with the harmony of two progressions", [&] {
            auto r = bridged("");
            act(*r, { { "action", "setRichness" }, { "value", 0 } }); // the dice gives one progression
            if (state(*r).at("progressions").size() != 1) { fail("pop rolled again has " + state(*r).at("progressions").dump()); return; }
            importAndLoad(*r, Json::object({ { "harmony", twoProgressions() } }));
            if (state(*r).at("progressions").size() != 2) { fail("the harmony of two progressions does not load: " + state(*r).at("progressions").dump()); return; }
            if (const std::string wrong = ruleWrong(*r, 2); !wrong.empty()) fail("the harmony of two progressions loaded: " + wrong);
            if (sections(*r).at(indexOf(sections(*r), "chorus")).value("progression", Json()) != 1) fail("after the harmony of two progressions the chorus is " + sections(*r).dump().substr(0, 200));
        });
        part("a profile with the form and the harmony", [&] {
            // as stored, also where the rule would say otherwise; only an index without a progression goes
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            const Json form = Json::object({ { "form", Json::object({ { "sections", Json::array({ Json::object({ { "type", "verse" }, { "bars", 8 }, { "progression", 1 } }),
                                                                                                 Json::object({ { "type", "chorus" }, { "bars", 8 } }), Json::object({ { "type", "chorus" }, { "bars", 8 }, { "progression", 2 } }) }) } }) } });
            importAndLoad(*r, Json::object({ { "harmony", twoProgressions() }, { "form", form } }));
            const Json secs = sections(*r);
            if (secs.size() != 3 || secs.at(0).value("progression", Json()) != 1 || secs.at(1).contains("progression") || secs.at(2).contains("progression"))
                fail("form and harmony loaded: " + secs.dump());
            // the form alone onto one progression: the rule
            auto one = std::make_unique<Run>();
            act(*one, { { "action", "start" }, { "variant", 5 } });
            act(*one, { { "action", "setRichness" }, { "value", 0 } }); // the dice gives one progression
            importAndLoad(*one, Json::object({ { "form", form } }));
            for (const Json& p : sections(*one)) if (p.contains("progression")) fail("the form alone onto one progression: " + p.dump());
        });
        part("surprise rolls the count and applies the rule", [&] {
            auto r = bridged("1-6-16");
            const int verse = indexOf(sections(*r), "verse");
            select(*r, verse);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 2 } });
            act(*r, { { "action", "surprise" }, { "variant", 77 }, { "style", 0.1 }, { "tempo", 0.5 }, { "scale", 0.5 }, { "root", 0.5 } });
            const size_t n = state(*r).at("progressions").size();
            if (state(*r).at("held").at("count") != false || n == 3) { fail("surprise leaves " + state(*r).at("progressions").dump() + ", held " + state(*r).at("held").dump()); return; }
            if (!track(*r).contains("form")) { fail("surprise ends without a form"); return; }
            if (const std::string wrong = ruleWrong(*r, n); !wrong.empty()) fail("after surprise: " + wrong);
        });
        part("a stored progression of 1e300", [&] {
            auto r = std::make_unique<Run>();
            act(*r, { { "action", "start" }, { "variant", 5 } });
            const Json form = Json::object({ { "form", Json::object({ { "sections", Json::array({ Json::object({ { "type", "verse" }, { "bars", 8 }, { "progression", 1e300 } }),
                                                                                                 Json::object({ { "type", "chorus" }, { "bars", 8 } }) }) } }) } });
            importAndLoad(*r, Json::object({ { "harmony", twoProgressions() }, { "form", form } }));
            const Json secs = sections(*r);
            if (secs.size() != 2 || state(*r).at("progressions").size() != 2) { fail("the profile with a progression of 1e300 does not load: " + secs.dump()); return; }
            if (secs.at(0).contains("progression") || derived(*r).at("form").at("blocks").at(0).at("progression") != 0) fail("a part with the progression 1e300 loads as " + secs.at(0).dump());
        });
        part("a profile without the harmony and the form leaves the parts", [&] {
            auto r = bridged("1-6");
            const int verse = indexOf(sections(*r), "verse");
            select(*r, verse);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 1 } });
            act(*r, { { "action", "toggleLock" } });
            if (sections(*r).at(verse).value("progression", Json()) != 1 || sections(*r).at(verse).value("locked", false) != false) { fail("the verse given B and let go: " + sections(*r).at(verse).dump()); return; }
            act(*r, { { "action", "profileSelect" }, { "key", "session" } });
            act(*r, { { "action", "saveProfile" }, { "name", "T" }, { "folder", nullptr }, { "parts", { "tempo" } }, { "id", "t" } });
            act(*r, { { "action", "profileSelect" }, { "key", "t" } });
            act(*r, { { "action", "loadProfile" } });
            if (sections(*r).at(verse).value("progression", Json()) != 1) fail("a profile of the tempo alone resets the verse: " + sections(*r).at(verse).dump());
        });
        part("the count it has only holds the count", [&] {
            auto r = bridged("1-6");
            const int verse = indexOf(sections(*r), "verse");
            select(*r, verse);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 1 } });
            act(*r, { { "action", "toggleLock" } }); // let go again, it still plays B
            act(*r, { { "action", "toggleHold" }, { "field", "count" } });
            if (sections(*r).at(verse).value("progression", Json()) != 1 || state(*r).at("held").at("count") != false) { fail("the verse given B and let go: " + sections(*r).at(verse).dump()); return; }
            act(*r, { { "action", "setProgressionCount" }, { "count", 2 } });
            if (sections(*r).at(verse).value("progression", Json()) != 1 || state(*r).at("held").at("count") != true)
                fail("setProgressionCount 2 with two: the verse " + sections(*r).at(verse).dump() + ", held " + state(*r).at("held").dump());
        });
        part("resume with the form and the harmony keeps the parts", [&] {
            auto r = bridged("1-6");
            const int verse = indexOf(sections(*r), "verse");
            select(*r, verse);
            act(*r, { { "action", "editPart" }, { "field", "progression" }, { "value", 1 } });
            act(*r, { { "action", "toggleLock" } }); // the rule would give it A
            act(*r, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 0 } });
            Run next(r->storage.files);
            act(next, { { "action", "resume" }, { "playing", nullptr } });
            // in any order of the keys
            if (!track(next).contains("form") || json::parse(sections(next).dump()) != json::parse(sections(*r).dump()))
                fail("resume gives the parts " + (track(next).contains("form") ? sections(next).dump().substr(0, 300) : "(no form)"));
        });
        part("one progression: no rolled form carries the field", [&] {
            for (const int variant : { 1, 5, 42, 300 }) {
                auto r = std::make_unique<Run>();
                act(*r, { { "action", "start" }, { "variant", variant } });
                act(*r, { { "action", "setRichness" }, { "value", 0 } }); // the dice gives one progression; rolling the form leaves the count
                for (const Json& id : musicTable().at("form").at("templateIds")) {
                    act(*r, { { "action", "setFormTemplate" }, { "template", id } });
                    for (int k = 0; k < 3; ++k) {
                        for (const Json& p : sections(*r)) if (p.contains("progression")) fail("variant " + std::to_string(variant) + ", " + id.get<std::string>() + ": " + p.dump());
                        act(*r, { { "action", "rerollForm" } });
                    }
                }
            }
        });
    }
    std::printf("part progressions: %d checks wrong\n", partProgressionsWrong);
    // progression count (docs/superpowers/specs/2026-12-08-mehrere-folgen-design.md section 2, "Die Anzahl, wenn sie frei ist", "Eine weitere Folge würfeln"; Setzungen 2,
    // 4 to 7, 21): where the count is free the dice draws it from blocks.count at the knob simple to rich, never more than the form plays and never removing a progression
    // with something held; B is rolled to fit A; setProgressionCount sets and holds the count. Start { variant: 5 }: funk, A minor. Each case runs by itself.
    int progressionCountWrong = 0;
    {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: progression count: %s\n", what.c_str()); ++progressionCountWrong; };
        const auto part = [&](const char* name, const std::function<void()>& run) { try { run(); } catch (const std::exception& e) { fail(std::string(name) + " threw: " + e.what()); } };
        struct Run {
            SequenceStorage storage;
            btg::Session session;
            Run() : session(storage) {}
        };
        const auto state = [](const Run& r) { return Json::parse(r.session.state()); };
        const auto entries = [&](const Run& r) { return state(r).at("progressions"); };
        const auto track = [](const Run& r) { return Json::parse(r.session.track()); };
        const auto act = [](Run& r, const Json& a) { return r.session.apply(a.dump()); };
        const auto count = [&](const Run& r) { return entries(r).size(); };
        const auto codes = [&](const Run& r) { Json out = Json::array(); for (const Json& e : entries(r)) out.push_back(e.at("code")); return out; };
        const auto cap = [&](const Run& r) { return static_cast<size_t>(progressionCap(track(r).value("form", Json()))); };
        const auto sections = [&](const Run& r) { return track(r).at("form").at("sections"); };
        const auto has = [](const Json& secs, const char* type) { return std::any_of(secs.begin(), secs.end(), [&](const Json& p) { return p.at("type") == type; }); };
        const Json am = Json::object({ { "root", "A" }, { "mode", "minor" } });
        const Json free = Json::object({ { "pattern", false }, { "layout", false }, { "ending", false }, { "spice", false }, { "chords", false } });
        const auto started = [&] { auto r = std::make_unique<Run>(); act(*r, { { "action", "start" }, { "variant", 5 } }); act(*r, { { "action", "setFormTemplate" }, { "template", "pop" } }); return r; };
        // pop rolled again until its form has a chorus and a bridge, the knob at `richness`; at 0 the dice has given one progression, nothing held
        const auto bridged = [&](int richness) {
            auto r = started();
            for (int k = 0; k < 60 && !(has(sections(*r), "bridge") && has(sections(*r), "chorus")); ++k) act(*r, { { "action", "rerollForm" } });
            if (!has(sections(*r), "bridge") || !has(sections(*r), "chorus")) throw std::runtime_error("60 rolls of pop give no form with a chorus and a bridge");
            act(*r, { { "action", "setRichness" }, { "value", richness } });
            if (richness == 0 && count(*r) != 1) throw std::runtime_error("the knob at 0 leaves " + entries(*r).dump());
            return r;
        };
        part("the table", [&] {
            auto r = started();
            for (const int richness : { 50, 0, 100 }) {
                act(*r, { { "action", "setRichness" }, { "value", richness } });
                int chorus = 0, one = 0, two = 0, three = 0, threeWithoutBridge = 0;
                for (int v = 1; v <= 400; ++v) {
                    act(*r, { { "action", "newVariant" }, { "variant", v } });
                    const size_t n = count(*r), most = cap(*r);
                    if (n < 1 || n > most) { fail("switch " + std::to_string(richness) + ", variant " + std::to_string(v) + ": " + std::to_string(n) + " progressions, the form plays " + std::to_string(most)); continue; }
                    if (most < 2) continue; // a form without a chorus: one (n <= most)
                    ++chorus;
                    one += n == 1;
                    two += n == 2;
                    three += n == 3;
                    threeWithoutBridge += n == 3 && most < 3;
                }
                std::printf("progression count: switch %d: of %d forms with a chorus %d have one progression, %d two, %d three\n", richness, chorus, one, two, three);
                if (chorus < 100) fail("switch " + std::to_string(richness) + ": only " + std::to_string(chorus) + " of 400 forms have a chorus");
                if (richness == 50 && (two * 100 < 65 * chorus || two * 100 > 85 * chorus)) fail("switch 50: " + std::to_string(two) + " of " + std::to_string(chorus) + " have two progressions");
                if (richness == 0 && one != chorus) fail("switch 0: " + std::to_string(chorus - one) + " of " + std::to_string(chorus) + " have more than one progression");
                if (richness == 100 && (one != 0 || threeWithoutBridge != 0)) fail("switch 100: " + std::to_string(one) + " have one, " + std::to_string(threeWithoutBridge) + " three without a bridge");
            }
            act(*r, { { "action", "setFormTemplate" }, { "template", "off" } });
            for (const int richness : { 50, 100 }) {
                act(*r, { { "action", "setRichness" }, { "value", richness } });
                for (int v = 1; v <= 50; ++v) {
                    act(*r, { { "action", "newVariant" }, { "variant", v } });
                    if (count(*r) != 1) { fail("without a form, switch " + std::to_string(richness) + ", variant " + std::to_string(v) + ": " + std::to_string(count(*r)) + " progressions"); break; }
                }
            }
        });
        part("A as before", [&] {
            auto r = started();
            for (const int richness : { 0, 50 }) {
                act(*r, { { "action", "setRichness" }, { "value", richness } });
                for (int v = 1; v <= 50; ++v) {
                    act(*r, { { "action", "newVariant" }, { "variant", v } });
                    const Json want = rollCode(am, Json(4), state(*r).at("chordColor"), v, Json("funk"), richness / 100.0, Json(), Json());
                    if (entries(*r).at(0).at("code") != want) { fail("switch " + std::to_string(richness) + ", variant " + std::to_string(v) + ": A is " + entries(*r).at(0).dump() + ", not " + want.dump()); break; }
                }
            }
        });
        part("B fits A", [&] {
            auto r = started();
            const Json& patterns = musicTable().at("progressions").at("minor");
            const auto weight = [&](size_t p) { const Json st = patterns[p].value("styles", Json::object()); return st.contains("funk") ? st.at("funk").get<double>() : st.contains("*") ? st.at("*").get<double>() : 1.0; };
            const auto first = [&](size_t p) { const Json& d = patterns[p].at("degrees").at(0); return d.is_array() ? d.at(0).get<int>() : d.get<int>(); };
            int pairs = 0, same = 0;
            double plain = 0; // the pairs with the same first chord a draw without sameStart would give
            for (int v = 1; pairs < 400 && v <= 2000; ++v) {
                act(*r, { { "action", "newVariant" }, { "variant", v } });
                const Json e = entries(*r);
                if (e.size() < 2) continue;
                ++pairs;
                const size_t a = e[0].at("code").at(0).get<size_t>() - 1, b = e[1].at("code").at(0).get<size_t>() - 1;
                if (a == b) fail("variant " + std::to_string(v) + ": A and B have the pattern " + std::to_string(a + 1));
                same += first(a) == first(b);
                double all = 0, start = 0;
                for (size_t p = 0; p < patterns.size(); ++p) {
                    if (p == a || weight(p) <= 0) continue;
                    all += weight(p);
                    if (first(p) == first(a)) start += weight(p);
                }
                plain += start / all;
            }
            std::printf("progression count: of %d pairs A and B %d start on the same chord; a draw without sameStart would give %.1f\n", pairs, same, plain);
            if (pairs < 400) fail("only " + std::to_string(pairs) + " variants of 2000 have two progressions");
            if (!(same < plain)) fail(std::to_string(same) + " pairs start on the same chord, a draw without sameStart gives " + std::to_string(plain));
        });
        part("setProgressionCount", [&] {
            auto r = bridged(0);
            act(*r, { { "action", "setProgressionCount" }, { "count", 3 } });
            const Json e = entries(*r), s = state(*r);
            if (e.size() != 3 || s.at("held").at("count") != true) { fail("setProgressionCount 3: " + e.dump() + ", held " + s.at("held").dump()); return; }
            for (size_t i = 1; i < 3; ++i) {
                Json others = Json::array();
                for (size_t k = 0; k < i; ++k) others.push_back(e[k].at("code"));
                const Json want = rollCode(am, Json(4), s.at("chordColor"), e[i].at("roll").get<double>(), Json("funk"), 0, Json(), others);
                if (e[i].at("held") != free || e[i].at("code") != want) fail("setProgressionCount 3, progression " + std::to_string(i) + ": " + e[i].dump() + ", not " + want.dump());
            }
            for (const Json& p : sections(*r)) {
                const int want = p.at("type") == "chorus" ? 1 : p.at("type") == "bridge" ? 2 : 0;
                if (p.value("progression", 0) != want) fail("setProgressionCount 3: the part " + p.dump());
            }
            act(*r, { { "action", "setProgressionCount" }, { "count", 1 } });
            if (count(*r) != 1 || track(*r).contains("progressions")) fail("setProgressionCount 1: " + entries(*r).dump());
            for (const Json& p : sections(*r)) if (p.contains("progression")) fail("setProgressionCount 1: a part carries " + p.dump());
            for (const int richness : { 0, 50, 100 }) {
                act(*r, { { "action", "setRichness" }, { "value", richness } });
                for (int v = 1; v <= 50; ++v) {
                    act(*r, { { "action", "newVariant" }, { "variant", v } });
                    if (count(*r) != 1) { fail("the count held at 1, switch " + std::to_string(richness) + ", variant " + std::to_string(v) + ": " + std::to_string(count(*r))); break; }
                }
            }
            const std::string before = r->session.state();
            for (const Json& n : { Json(0), Json(4), Json(1.5), Json("2"), Json() })
                if (act(*r, { { "action", "setProgressionCount" }, { "count", n } }).restart || r->session.state() != before) fail("setProgressionCount " + n.dump() + " is taken");
            act(*r, { { "action", "toggleHold" }, { "field", "count" } });
            if (state(*r).at("held").at("count") != false) fail("toggleHold count does not let the count go");
            act(*r, { { "action", "toggleHold" }, { "field", "count" } });
            if (state(*r).at("held").at("count") != true) fail("toggleHold count does not hold the count");
        });
        part("the dice removes nothing held", [&] {
            auto r = bridged(50);
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1.1-6.1" } });
            act(*r, { { "action", "releaseHolds" } });
            act(*r, { { "action", "toggleHold" }, { "field", "layout" }, { "progression", 1 } });
            act(*r, { { "action", "setRichness" }, { "value", 0 } });
            for (int roll = 1; roll <= 50; ++roll) {
                act(*r, { { "action", "rollProgression" }, { "roll", roll } });
                if (count(*r) != 2 || entries(*r).at(1).at("code").at(1) != 1) { fail("roll " + std::to_string(roll) + " with B's layout held: " + entries(*r).dump()); break; }
            }
            act(*r, { { "action", "toggleHold" }, { "field", "layout" }, { "progression", 1 } });
            act(*r, { { "action", "rollProgression" }, { "roll", 51 } });
            if (count(*r) != 1) fail("with B free the knob at 0 leaves " + std::to_string(count(*r)) + " progressions");
        });
        part("the scope of the dice", [&] {
            auto r = bridged(50);
            act(*r, { { "action", "setProgressionCount" }, { "count", 2 } });
            act(*r, { { "action", "toggleHold" }, { "field", "count" } });
            const Json a = entries(*r).at(0);
            for (int roll = 1; roll <= 20; ++roll) {
                act(*r, { { "action", "rollProgression" }, { "roll", roll }, { "progression", 1 } });
                if (entries(*r).at(0) != a || count(*r) != 2) { fail("rollProgression of B, roll " + std::to_string(roll) + ": " + entries(*r).dump()); break; }
            }
            bool aChanged = false, bChanged = false, countChanged = false;
            for (int roll = 101; roll <= 150; ++roll) {
                const Json before = entries(*r);
                act(*r, { { "action", "rollProgression" }, { "roll", roll } });
                const Json after = entries(*r);
                aChanged = aChanged || after.at(0).at("code") != before.at(0).at("code");
                bChanged = bChanged || (after.size() > 1 && before.size() > 1 && after.at(1).at("code") != before.at(1).at("code"));
                countChanged = countChanged || after.size() != before.size();
            }
            if (!aChanged || !bChanged || !countChanged) fail("50 rolls of all: A changed " + std::to_string(aChanged) + ", B " + std::to_string(bChanged) + ", the count " + std::to_string(countChanged));
        });
        part("there and back", [&] {
            auto r = bridged(50);
            for (int v = 1; v <= 50 && count(*r) != 2; ++v) act(*r, { { "action", "newVariant" }, { "variant", v } });
            if (count(*r) != 2) { fail("50 variants give no two progressions"); return; }
            const auto kept = [&] { return Json::array({ codes(*r), track(*r).at("bars") }); };
            const Json before = kept();
            act(*r, { { "action", "setRichness" }, { "value", 0 } });
            if (count(*r) != 1) fail("the knob at 0 leaves " + std::to_string(count(*r)) + " progressions");
            act(*r, { { "action", "setRichness" }, { "value", 50 } });
            if (kept() != before) fail("the knob at 0 and back: " + codes(*r).dump() + ", before " + before.at(0).dump());
            act(*r, { { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
            act(*r, { { "action", "setStyle" }, { "style", "funk" }, { "from", "play" } });
            if (kept() != before) fail("rock and back: " + codes(*r).dump() + ", before " + before.at(0).dump());
        });
        part("surprise with a new variant", [&] {
            auto r = bridged(50);
            act(*r, { { "action", "setProgressionCount" }, { "count", 3 } });
            act(*r, { { "action", "toggleHold" }, { "field", "pattern" } });
            act(*r, { { "action", "toggleHold" }, { "field", "chords" }, { "progression", 2 } });
            act(*r, { { "action", "setChordColor" }, { "color", "sevenths" } });
            act(*r, { { "action", "surprise" }, { "variant", 77 }, { "style", 0.1 }, { "tempo", 0.5 }, { "scale", 0.5 }, { "root", 0.5 } });
            const Json s = state(*r), e = entries(*r);
            if (s.at("held").at("count") != false || s.at("chordColorFromStyle") != true) fail("after surprise: held " + s.at("held").dump() + ", chordColorFromStyle " + s.at("chordColorFromStyle").dump());
            for (const Json& one : e) if (one.at("held") != free) fail("after surprise a progression holds " + one.dump());
            if (e.size() > cap(*r) || e.size() == 3) fail("after surprise " + std::to_string(e.size()) + " progressions, the form plays " + std::to_string(cap(*r)));
            const Json want = rollCode(s.at("track").at("key"), Json(4), s.at("chordColor"), 77, s.at("style"), s.at("richness").get<double>(), Json(), Json());
            if (e.at(0).at("roll") != 77 || e.at(0).at("code") != want) fail("after surprise A is " + e.at(0).dump() + ", not " + want.dump());
        });
        part("the count drops while a removed progression plays", [&] {
            auto r = bridged(50);
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1-6" } });
            act(*r, { { "action", "releaseHolds" } });
            const Json secs = sections(*r);
            int at = 0;
            for (const Json& p : secs) { if (p.at("type") == "chorus") break; at += p.at("bars").get<int>(); }
            act(*r, { { "action", "setRichness" }, { "value", 0 } });
            if (count(*r) != 1) { fail("the knob at 0 leaves " + entries(*r).dump()); return; }
            const std::string text = r->session.position(at * 4 + 1);
            const Json p = text.empty() ? Json() : Json::parse(text);
            if (p.is_null() || p.at("playing") != 0 || !p.at("name").is_string() || p.at("index").get<double>() < 0 || p.at("index").get<double>() >= static_cast<double>(track(*r).at("bars").size()))
                fail("position in the chorus after the count dropped: " + text.substr(0, 200));
        });
        part("notices", [&] {
            auto r = bridged(50);
            act(*r, { { "action", "enterProgressionCode" }, { "text", "1-6" } });
            const Json before = entries(*r), refusals = state(*r).at("refusals");
            act(*r, { { "action", "rollProgression" }, { "roll", 3 } });
            if (state(*r).at("notice") != "ui.allHeld" || state(*r).at("refusals") != refusals.get<int>() + 1 || entries(*r) != before) fail("all held: notice " + state(*r).at("notice").dump());
            act(*r, { { "action", "releaseHolds" } });
            act(*r, { { "action", "enterProgressionCode" }, { "text", "x" } });
            act(*r, { { "action", "rollProgression" }, { "roll", 4 } });
            if (!state(*r).at("notice").is_null()) fail("all free: notice " + state(*r).at("notice").dump());
        });
        // a dice that changes nothing of what sounds or shows says so and does not restart (review I2); one that changes something clears the notice and restarts
        part("a dice that changes nothing", [&] {
            const auto shown = [&](const Run& r) { const Json t = track(r); return Json::array({ codes(r), t.at("bars"), t.value("progressions", Json()), sections(r), state(r).at("held") }); };
            const auto unchanged = [&](Run& r, const Json& a, const char* what) {
                const Json before = shown(r), refusals = state(r).at("refusals");
                const btg::Session::Change c = act(r, a);
                const Json s = state(r);
                if (shown(r) != before || s.at("notice") != "ui.rollUnchanged" || s.at("refusals") != refusals.get<int>() + 1 || c.restart || c.inPlace)
                    fail(std::string(what) + ": notice " + s.at("notice").dump() + ", refusals " + s.at("refusals").dump() + ", restart " + std::to_string(c.restart) + ", kept " + std::to_string(shown(r) == before));
            };
            auto all = started(); // (a) one progression, its chords held, the count free, the knob at 0
            act(*all, { { "action", "setRichness" }, { "value", 0 } });
            if (count(*all) != 1) { fail("the knob at 0 leaves " + entries(*all).dump()); return; }
            act(*all, { { "action", "toggleHold" }, { "field", "chords" } });
            unchanged(*all, { { "action", "rollProgression" }, { "roll", 9 } }, "the dice over all with A's chords held at 0");
            auto one = bridged(0); // (b) the module's dice, the pattern held, at 0
            act(*one, { { "action", "setProgressionCount" }, { "count", 2 } });
            act(*one, { { "action", "toggleHold" }, { "field", "pattern" }, { "progression", 0 } });
            unchanged(*one, { { "action", "rollProgression" }, { "roll", 9 }, { "progression", 0 } }, "the module's dice with the pattern held at 0");
            bool changed = false; // (c) a dice that changes B: the notice goes, it restarts
            for (int roll = 11; roll <= 40 && !changed; ++roll) {
                const Json before = codes(*one);
                const btg::Session::Change c = act(*one, { { "action", "rollProgression" }, { "roll", roll }, { "progression", 1 } });
                if (codes(*one) == before) continue;
                changed = true;
                if (!state(*one).at("notice").is_null() || !c.restart || !c.inPlace) fail("a dice that changes B: notice " + state(*one).at("notice").dump() + ", restart " + std::to_string(c.restart));
            }
            if (!changed) fail("30 rolls of B change nothing");
        });
        // the dice over all with a new roll: A remembers it also while its chords are held, so that the knob there and back gives what the dice left (Ruling 23)
        part("A remembers the dice's roll", [&] {
            auto r = bridged(50);
            act(*r, { { "action", "setProgressionCount" }, { "count", 1 } });
            act(*r, { { "action", "toggleHold" }, { "field", "count" } }); // A alone, the count free
            act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "min" } }); // A edited by hand: its chords held
            const Json a = track(*r).at("bars");
            for (int roll = 11; roll <= 60 && count(*r) != 2; ++roll) act(*r, { { "action", "rollProgression" }, { "roll", roll } });
            if (count(*r) != 2) { fail("50 rolls at 50 leave no two progressions"); return; }
            const Json before = Json::array({ codes(*r), track(*r).at("bars") });
            if (Json(std::vector<Json>(before.at(1).begin(), before.at(1).begin() + static_cast<std::ptrdiff_t>(a.size()))) != a) fail("the dice changes A's bars edited by hand");
            act(*r, { { "action", "setRichness" }, { "value", 0 } });
            act(*r, { { "action", "setRichness" }, { "value", 50 } });
            if (Json::array({ codes(*r), track(*r).at("bars") }) != before) fail("the knob at 0 and back after the dice: " + codes(*r).dump() + ", before " + before.at(0).dump());
        });
    }
    std::printf("progression count: %d checks wrong\n", progressionCountWrong);
    // progression starts (docs/superpowers/specs/2026-12-09-muster-anfang-design.md sections 2 and 3): over the rolls 1 to 500 of each style but blues and each mode, A's pattern
    // starts on the tonic (place 0) in 70 to 80 %, and B, rolled against A, starts on another place in at least 75 % and never has A's pattern; blues always starts at home. The
    // patterns that start elsewhere are appended to each list: their numbers give the design's chords, and the number after the last is no code.
    int progressionStartsWrong = 0;
    try {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: progression starts: %s\n", what.c_str()); ++progressionStartsWrong; };
        const auto firstPlace = [](const Json& pattern) { const Json& d = pattern.at("degrees").at(0); return d.is_array() ? d.at(0).get<int>() : d.get<int>(); };
        for (const char* mode : { "minor", "major", "dorian", "phrygian", "lydian", "mixolydian" }) {
            const Json key = Json::object({ { "root", "A" }, { "mode", mode } });
            const Json& patterns = musicTable().at("progressions").at(mode);
            std::string line;
            for (const Json& s : musicTable().at("styles")) {
                const std::string id = s.at("id").get<std::string>();
                int home = 0, apart = 0;
                for (int n = 1; n <= 500; ++n) {
                    const Json a = rollCode(key, Json(4), Json("triads"), n, Json(id), 0.5, Json());
                    const Json b = rollCode(key, Json(4), Json("triads"), n + 100000, Json(id), 0.5, Json(), Json::array({ a }));
                    if (a.at(0) == b.at(0)) fail(std::string(mode) + ", " + id + ", roll " + std::to_string(n) + ": A and B have the pattern " + a.at(0).dump());
                    const int startA = firstPlace(patterns.at(a.at(0).get<size_t>() - 1)), startB = firstPlace(patterns.at(b.at(0).get<size_t>() - 1));
                    home += startA == 0;
                    apart += startA != startB;
                }
                line += " " + id + " " + std::to_string(home * 100 / 500) + "/" + std::to_string(apart * 100 / 500);
                const std::string at = std::string(mode) + ", " + id + ": ";
                if (id == "blues") { if (home != 500) fail(at + "A starts at home in " + std::to_string(home) + " of 500"); continue; }
                const bool turns = id == "jazz" && (std::string(mode) == "major" || std::string(mode) == "minor"); // its tunes begin with their ii-V more often than at home
                if (turns ? home < 100 || home > 300 : home < 350 || home > 400) fail(at + "A starts at home in " + std::to_string(home) + " of 500, not 70 to 80 %");
                if (apart < 375) fail(at + "B starts elsewhere than A in " + std::to_string(apart) + " of 500, not at least 75 %");
            }
            std::printf("progression starts: %s (style home%%/apart%%):%s\n", mode, line.c_str());
        }
        // the new numbers and their chords (in A minor and C major and the modes on A or C, triads)
        const auto names = [](const Json& code, const Json& key) {
            std::string out;
            for (const Json& bar : barsFor(code, key, Json(4), Json("triads"))) out += (out.empty() ? "" : " ") + chordName(bar.at("chord")).get<std::string>();
            return out;
        };
        const auto keyOf = [](const char* root, const char* mode) { return Json::object({ { "root", root }, { "mode", mode } }); };
        const std::vector<std::tuple<const char*, const char*, int, const char*>> chords = {
            { "A", "minor", 18, "F G Am Am" }, { "A", "minor", 19, "F C G Am" }, { "A", "minor", 20, "Dm F Am G" }, { "A", "minor", 21, "G F E Am" },
            { "A", "minor", 22, "F E Am Am" }, { "A", "minor", 23, "Dm E Am Am" }, { "A", "minor", 24, "C G Am F" },
            { "A", "minor", 28, "Am Am Am G" }, { "A", "minor", 29, "Am Am F G" }, { "A", "minor", 30, "Am Am C G" }, { "A", "phrygian", 7, "Am Am Am Bb" }, // Metal's
            { "A", "minor", 31, "Dm G C F Bdim E Am Am" }, { "C", "major", 23, "Dm G C C Em Am Dm G" }, { "C", "major", 24, "C F Em Am Dm G C C" }, { "C", "major", 25, "C Dm Em Dm" }, // Jazz's
            { "C", "major", 12, "F C G Am" }, { "C", "major", 13, "Am F C G" }, { "C", "major", 14, "F G C C" }, { "C", "major", 15, "F C F G" },
            { "C", "major", 16, "G F C C" }, { "C", "major", 17, "Dm G C C" },
            { "A", "dorian", 7, "D Am D Am" }, { "A", "dorian", 8, "G D Am Am" }, { "A", "dorian", 9, "C D Am Am" },
            { "A", "phrygian", 5, "Bb Am Bb Am" }, { "A", "phrygian", 6, "C Bb Am Am" },
            { "C", "lydian", 5, "D C D C" }, { "C", "lydian", 6, "Bm D C C" },
            { "C", "mixolydian", 5, "Bb F C C" }, { "C", "mixolydian", 6, "F C Bb F" } };
        for (const auto& [root, mode, n, want] : chords) {
            const std::string got = names(Json::array({ n }), keyOf(root, mode));
            if (got != want) fail(std::to_string(n) + " in " + root + " " + mode + " gives " + got + ", not " + want);
        }
        for (const auto& [mode, n] : std::vector<std::pair<const char*, int>> { { "minor", 32 }, { "major", 26 }, { "dorian", 10 }, { "phrygian", 8 } })
            if (!normalizeCode(Json::array({ n }), keyOf("A", mode)).is_null()) fail(std::to_string(n) + " in A " + mode + " is a code");
    } catch (const std::exception& e) { std::printf("FAIL: the progression starts check threw: %s\n", e.what()); ++progressionStartsWrong; }
    std::printf("progression starts: %d checks wrong\n", progressionStartsWrong);
    // outside chords (progressions from blocks): a track may hold a chord that is not of its key (an E7 in C major, an Fm in C major, an E in A dorian: the spices and endings of the
    // blocks). For each such progression, each of the fourteen styles and each meter: the session builds it, the band (buildSong) plays it without throwing, the bass in the half (or bar) of the
    // outside chord does what it does for an in-key chord of the same root (a rest of the bass there is no failure; it is counted), position() names every bar and the one with
    // the outside chord as the design says, the fretboard shows the tones of the chord that are not of the scale, and the wheel of derived() and of position() does not throw.
    int outsideChordsWrong = 0;
    try {
        const auto fail = [&](const std::string& what) { std::printf("FAIL: outside chords: %s\n", what.c_str()); ++outsideChordsWrong; };
        struct Case { const char* name; const char* root; const char* scale; std::vector<int> code; const char* chordRoot; const char* quality; bool half; size_t bar; const char* barName; const char* barDegree; };
        const std::vector<Case> cases {
            { "3.0.0.3 in C major", "C", "major", { 3, 0, 0, 3 }, "E", "dom7", true, 0, "C E7", "I III" },
            { "1.0.0.4 in C major", "C", "major", { 1, 0, 0, 4 }, "F", "min", true, 3, "F Fm", "IV iv" },
            { "1.0.1.0 in A dorian", "A", "dorian", { 1, 0, 1, 0 }, "E", "maj", false, 7, "E", "V" },
        };
        std::vector<std::string> styleIds;
        for (const Json& s : musicTable().at("styles")) styleIds.push_back(s.at("id").get<std::string>());
        if (styleIds.size() != 14) fail("the music table has " + std::to_string(styleIds.size()) + " styles, not 14");
        int built = 0, withChord = 0, bassChecked = 0, bassRests = 0, positionChecked = 0, boardChecked = 0, wheelChecked = 0;
        std::map<std::string, int> nonRest; // per style: the places of the outside chord where the bass plays
        std::array<int, 3> withTone {}, hasTone {}, hasToneInChords {}, chordLayerTones {}, strayTones {}; // per case: sessions with the chord, with its non-scale tone in a pitched layer and in the chords; tones of the chords and the pad; those not of the chord
        for (const Case& c : cases) {
            const size_t caseAt = static_cast<size_t>(&c - cases.data());
            const Json chord = Json::object({ { "root", c.chordRoot }, { "quality", c.quality } });
            const int rootPc = btg::detail::noteToPc(c.chordRoot);
            // the chord on its own: the fretboard shows its tones that are not of the scale (the root of E7 in C major is E, its G sharp is no tone of the scale)
            {
                const Json key = Json::object({ { "root", c.root }, { "mode", c.scale } });
                const Json notes = btg::detail::fretboardNotes(Json::object({ { "key", key }, { "scale", c.scale }, { "current", chord }, { "next", Json() } }));
                int outTones = 0, roots = 0;
                for (const Json& n : notes) { if (n.at("current") == true && n.at("scale") == false) ++outTones; if (n.at("root") == true) ++roots; }
                if (!notes.is_array() || notes.empty() || outTones == 0 || roots == 0) fail(std::string(c.name) + ": fretboardNotes gives " + std::to_string(notes.size()) + " notes, " + std::to_string(outTones) + " of the chord outside the scale, " + std::to_string(roots) + " roots");
            }
            for (const std::string& style : styleIds) for (const char* meter : { "4/4", "3/4", "6/8", "12/8", "5/4" }) {
                const std::string at = std::string(c.name) + ", " + style + ", " + meter;
                try {
                    SequenceStorage storage;
                    btg::Session session(storage);
                    const auto act = [&](const Json& a) { session.apply(a.dump()); };
                    act({ { "action", "start" }, { "variant", 5 } });
                    act({ { "action", "setRoot" }, { "root", c.root }, { "from", "play" } });
                    act({ { "action", "setScale" }, { "scale", c.scale }, { "from", "play" } });
                    act({ { "action", "setStyle" }, { "style", style }, { "from", "play" } });
                    act({ { "action", "setMeter" }, { "meter", meter } });
                    act({ { "action", "setChordColor" }, { "color", "triads" } });
                    act({ { "action", "setProgressionCount" }, { "count", 1 } }); // the one progression of the code
                    act({ { "action", "setProgressionCode" }, { "code", c.code } });
                    const Json state = Json::parse(session.state());
                    if (!state.at("errors").empty()) fail(at + ": state().errors " + state.at("errors").dump());
                    const Json track = Json::parse(session.track());
                    const Json& bars = track.at("bars");
                    // where the outside chord is: the second half of a bar (change), or a bar of its own
                    int found = -1;
                    for (size_t i = 0; i < bars.size(); ++i) {
                        const Json& at2 = c.half ? (bars[i].contains("change") ? bars[i].at("change").at("chord") : Json()) : bars[i].at("chord");
                        if (!at2.is_null() && at2 == chord) found = static_cast<int>(i);
                    }
                    ++built;
                    if (found < 0) {
                        if (!c.half || std::string(meter) == "4/4" || std::string(meter) == "12/8") fail(at + ": the progression has no " + std::string(c.chordRoot) + c.quality + ": " + bars.dump());
                    } else {
                        ++withChord;
                        if (static_cast<size_t>(found) != c.bar) fail(at + ": the outside chord is in bar " + std::to_string(found) + ", not " + std::to_string(c.bar));
                    }
                    const btg::Song song = btg::buildSong(session.track());
                    if (song.events.empty()) fail(at + ": buildSong gives no events");
                    const btg::detail::BandPlan band = style == "metal" ? btg::bandOf(session.track()) : btg::detail::BandPlan {};
                    if (found < 0) continue;
                    // The bass in the time of the outside chord (its half of the bar, or its bar): the generator does not make the lowest tone the root there, for any chord (it plays the
                    // approach to the next chord and the pattern's own fifths; at a half-bar chord's start the pattern's tone, the root only where the pattern has none). So the
                    // bass is held against the same song with the outside chord swapped for an in-key chord of the same root (E7 for Em, Fm for F): it must do the same there.
                    // The stats: per chord event, { the bass rests, its first tone is the root, the root is among its tones }.
                    const auto bassIn = [&](const btg::Song& s, const Json& of) {
                        std::vector<std::array<int, 3>> out;
                        const int pc = btg::detail::noteToPc(of.at("root").get<std::string>());
                        for (const btg::Event& e : s.events) {
                            if (e.type != btg::Event::Type::chord || !(c.half ? e.beat && *e.beat > 0 : true) || btg::detail::noteToPc(e.chordRoot) != pc || e.chordQuality != of.at("quality").get<std::string>()) continue;
                            double until = 1e9; // the chord sounds until the next chord event; a tone may come a little early or late (the human feel)
                            for (const btg::Event& n : s.events) if (n.type == btg::Event::Type::chord && n.t > e.t + 1e-6 && n.t < until) until = n.t;
                            int first = -1, count = 0; double firstAt = 1e9; bool present = false;
                            for (const btg::Event& n : s.events) {
                                if (n.type != btg::Event::Type::note || n.layer != "bass" || n.t < e.t - 0.03 || n.t >= until - 0.03) continue;
                                ++count; present = present || n.midi % 12 == pc;
                                if (n.t < firstAt) { firstAt = n.t; first = n.midi; }
                            }
                            out.push_back({ count == 0, count > 0 && first % 12 == pc, present });
                        }
                        return out;
                    };
                    const std::vector<std::array<int, 3>> played = bassIn(song, chord);
                    if (played.empty()) fail(at + ": the event stream has no chord event for the outside chord");
                    Json same = track;
                    const Json inKey = Json::object({ { "root", c.chordRoot }, { "quality", std::string(c.quality) == "min" ? "maj" : "min" } });
                    if (c.half) same["bars"][c.bar]["change"]["chord"] = inKey; else same["bars"][c.bar]["chord"] = inKey;
                    const std::vector<std::array<int, 3>> control = bassIn(btg::buildSong(same.dump()), inKey);
                    ++bassChecked;
                    for (const auto& p : played) { bassRests += p[0]; nonRest[style] += !p[0]; }
                    // The pitches in the chord's time: the tone of the chord that is not of the scale (pitch class 8: the third of E7 and of Fm, the third of E in A dorian, G sharp or A flat)
                    // is played by some pitched layer and by the chords, and the chords and the pad play tones of the chord only (no G or A in its place, no tone bent into the key).
                    std::set<int> chordPcs;
                    for (const Json& i : musicTable().at("chords").at(c.quality).at("intervals")) chordPcs.insert((rootPc + i.get<int>()) % 12);
                    bool any8 = false, chords8 = false;
                    int stray = 0;
                    std::string strayWhat;
                    for (const btg::Event& e : song.events) {
                        if (e.type != btg::Event::Type::chord || !(c.half ? e.beat && *e.beat > 0 : true) || btg::detail::noteToPc(e.chordRoot) != rootPc || e.chordQuality != c.quality) continue;
                        double until = 1e9;
                        for (const btg::Event& n : song.events) if (n.type == btg::Event::Type::chord && n.t > e.t + 1e-6 && n.t < until) until = n.t;
                        for (const btg::Event& n : song.events) {
                            if (n.type != btg::Event::Type::note || n.t < e.t - 0.03 || n.t >= until - 0.03) continue;
                            if (n.midi % 12 == 8) { any8 = true; chords8 = chords8 || n.layer == "chords"; }
                            // the full shapes only: the pad, and the strokes of three tones or more (the two tones of a boogie pattern are the root and the sixth, a crush is a grace note beside a tone)
                            if (n.layer != "pad" && !(n.layer == "chords" && n.strum && n.strum->second >= 3)) continue;
                            if (n.layer == "chords" && style == "jazz" && until - n.t < 0.6 * 60 / track.at("bpm").get<double>()) continue; // Jazz strikes the next chord up to an eighth ahead
                            if (n.layer == "chords" && band && !band.bars[static_cast<size_t>(n.bar)].line.empty()) continue; // Metal's riff moves in the scale, its chorus plays the chord
                            ++chordLayerTones[caseAt];
                            if (!chordPcs.count(n.midi % 12)) { ++stray; strayWhat = n.layer + " " + std::to_string(n.midi); }
                        }
                    }
                    if (stray) fail(at + ": the chords and the pad play " + std::to_string(stray) + " tones that are not of the outside chord (the last: " + strayWhat + ")");
                    strayTones[caseAt] += stray;
                    ++withTone[caseAt]; hasTone[caseAt] += any8; hasToneInChords[caseAt] += chords8;
                    if (played != control) fail(at + ": the bass in the outside chord is not the bass in " + inKey.dump() + " (" + std::to_string(played.size()) + " and " + std::to_string(control.size()) + " places)");
                    // a bar of its own (not a half): the first tone of the bass is the root, whatever the style
                    if (!c.half) for (const auto& p : played) if (!p[0] && (!p[1] || !p[2])) { fail(at + ": the bass in the bar of the outside chord does not start on its root"); break; }
                    double playedFrom = -1;
                    for (const btg::Event& e : song.events) if (e.type == btg::Event::Type::chord && (c.half ? e.beat && *e.beat > 0 : true) && btg::detail::noteToPc(e.chordRoot) == rootPc && e.chordQuality == c.quality) { playedFrom = e.t; break; }
                    // the displays: the progression with name and degree per bar, and what it shows where the outside chord sounds
                    const Json first = Json::parse(session.position(0));
                    if (!first.is_object() || first.at("progressions").at(0).size() != bars.size()) { fail(at + ": position(0) gives no progression of " + std::to_string(bars.size()) + " bars"); continue; }
                    for (size_t i = 0; i < bars.size(); ++i) {
                        const Json& row = first.at("progressions").at(0).at(i);
                        if (!row.at("name").is_string() || row.at("name").get<std::string>().empty() || !row.at("degree").is_string() || row.at("degree").get<std::string>().empty()) fail(at + ": bar " + std::to_string(i) + " has name " + row.at("name").dump() + ", degree " + row.at("degree").dump());
                    }
                    const Json& row = first.at("progressions").at(0).at(c.bar);
                    if (row.at("name") != c.barName || row.at("degree") != c.barDegree) fail(at + ": the bar of the outside chord is " + row.dump() + ", not " + c.barName + " / " + c.barDegree);
                    if (playedFrom >= 0) {
                        const double beats = playedFrom * track.at("bpm").get<double>() / 60 + 0.05;
                        const std::string shown = session.position(beats);
                        const Json p = Json::parse(shown.empty() ? "{}" : shown);
                        ++positionChecked;
                        if (!p.contains("chord") || p.at("chord") != chord) fail(at + ": position(" + std::to_string(beats) + ") has the chord " + (p.contains("chord") ? p.at("chord").dump() : "none") + ", not " + chord.dump());
                        else {
                            int outTones = 0;
                            for (const Json& n : p.at("fretboard")) if (n.at("current") == true && n.at("scale") == false) ++outTones;
                            ++boardChecked;
                            if (p.at("fretboard").empty() || outTones == 0) fail(at + ": the fretboard of position() shows " + std::to_string(p.at("fretboard").size()) + " notes, " + std::to_string(outTones) + " of the chord outside the scale");
                            if (!p.contains("wheel") || p.at("notes").empty()) fail(at + ": position() has no wheel or no notes");
                        }
                    }
                    const Json derived = Json::parse(session.derived());
                    const Json& wheel = derived.at("wheel");
                    ++wheelChecked;
                    if (wheel.at("nodes").size() != 24 || wheel.at("path").empty()) fail(at + ": the wheel has " + std::to_string(wheel.at("nodes").size()) + " nodes and a path of " + std::to_string(wheel.at("path").size()));
                    if (!c.half && wheel.at("path").back() != 4) fail(at + ": the wheel's path of the bar of E major ends at " + wheel.at("path").back().dump() + ", not at its node 4"); // the outer ring by fifths from C: C G D A E
                } catch (const std::exception& e) { fail(at + " threw: " + e.what()); }
            }
        }
        // the wheel's path for an outside chord of a bar of its own (from a profile; the path takes the bars' main chords: a half-bar chord has no node of its own, in key or out): E7 is shown on the
        // node of E major, as G7 is on that of G, Fm on that of F minor, and no node of the key is marked as in the progression for it (Em is not E7)
        for (const auto& [name, quality, ring, indexOf] : std::vector<std::tuple<const char*, const char*, const char*, const char*>> { { "E", "dom7", "outer", "fifths" }, { "F", "min", "inner", "relativeMinors" } }) {
            const auto bar = [](const char* root, const char* q) { return Json::object({ { "chord", Json::object({ { "root", root }, { "quality", q } }) }, { "beats", 4 } }); };
            const std::string file = Json::object({ { "format", "backingtrack-profile" }, { "version", 2 }, { "name", "oc" },
                                                    { "parts", Json::object({ { "harmony", Json::object({ { "key", Json::object({ { "root", "C" }, { "mode", "major" } }) }, { "meter", Json::array({ 4, 4 }) },
                                                                                                          { "bars", Json::array({ bar("C", "maj"), bar(name, quality), bar("A", "min"), bar("G", "maj") }) } }) } }) } }).dump();
            SequenceStorage storage;
            btg::Session session(storage);
            session.apply(R"({"action":"profileSelect","key":"mine"})");
            session.apply(Json({ { "action", "importProfile" }, { "from", "text" }, { "text", file }, { "ids", Json::array({ "oc" }) } }).dump());
            session.apply(R"({"action":"profileSelect","key":"oc"})");
            session.apply(R"({"action":"loadProfile"})");
            const Json wheel = Json::parse(session.derived()).at("wheel");
            const Json& roots = musicTable().at("wheel").at(indexOf);
            const size_t at = static_cast<size_t>(std::find(roots.begin(), roots.end(), name) - roots.begin()) + (std::string(ring) == "inner" ? 12 : 0);
            int marked = 0;
            for (const Json& n : wheel.at("nodes")) if (n.at("inProgression") == true && n.at("short") == std::string(name) + "m") ++marked;
            ++wheelChecked;
            if (wheel.at("path").size() != 4 || wheel.at("path").at(1) != at || wheel.at("nodes").at(at).at("short") != std::string(name) + (std::string(ring) == "inner" ? "m" : "") || marked != 0)
                fail(std::string("the wheel for a bar of ") + name + quality + " in C major: path " + wheel.at("path").dump() + " (the node is " + std::to_string(at) + "), " + std::to_string(marked) + " nodes of the minor chord of that root marked in the progression");
        }
        // the counts, so that the checks cannot pass by finding nothing: the two half-bar cases hold the chord in 4/4 and 12/8 of every style (18), the dorian case in all five meters (45);
        // in each session the non-scale tone sounds in the chords (measured: all of them), and the full shapes of the chords and the pad play thousands of tones (measured 3206, 2350, 5011)
        for (size_t i = 0; i < cases.size(); ++i) {
            const int expected = cases[i].half ? static_cast<int>(2 * styleIds.size()) : static_cast<int>(5 * styleIds.size());
            if (withTone[i] != expected || hasTone[i] != expected || hasToneInChords[i] != expected || chordLayerTones[i] < 1000)
                fail(std::string(cases[i].name) + ": " + std::to_string(withTone[i]) + " sessions with the chord (" + std::to_string(expected) + "), the tone outside the scale in a layer in " + std::to_string(hasTone[i]) + ", in the chords in " + std::to_string(hasToneInChords[i]) + ", " + std::to_string(chordLayerTones[i]) + " tones of the full shapes");
        }
        for (const std::string& style : styleIds) if (nonRest[style] == 0) fail(style + ": the bass plays in no place of the outside chords");
        if (withChord != 126) fail("the outside chord is in " + std::to_string(withChord) + " of the 210 sessions, not 126");
        std::printf("outside chords: %d checks wrong (%d combinations built, %d with the outside chord: bass checked in %d, a bass rest in %d; the tone outside the scale in the chords in %d; position %d, fretboard %d, wheel %d)\n", outsideChordsWrong, built, withChord, bassChecked, bassRests, hasToneInChords[0] + hasToneInChords[1] + hasToneInChords[2], positionChecked, boardChecked, wheelChecked);
    } catch (const std::exception& e) { std::printf("FAIL: outside chords threw: %s\n", e.what()); ++outsideChordsWrong; }
    // Task 27: where the web coerces a value (a text as an index or as `bars`, a number joined to a text) or indexes what is no list, the core throws, so these are no cases of the file either.
    // (form_internal.h names each of them; the web: "1" is the second part, "8" + 8 is "88", Math.round("4") is 4, "abc"[0] is "a".)
    int formWrong = 0;
    {
        const Json one = Json::parse(R"({"sections":[{"type":"verse","bars":8}]})"), textBars = Json::parse(R"({"sections":[{"type":"verse","bars":"8"}]})"), textList = Json::parse(R"({"sections":"abc"})");
        const std::vector<std::pair<const char*, std::function<void()>>> mustThrow {
            { "limits: a text as index", [&] { limits(one, Json("0")); } }, { "limits: null as index", [&] { limits(one, Json()); } },
            { "limits: a text as bars", [&] { limits(textBars, Json(0)); } }, { "limits: a text as the list of parts", [&] { limits(textList, Json(0)); } },
            { "editPart: a text as patch", [&] { editPart(one, Json(0), Json("x")); } }, { "editPart: a text as bars", [&] { editPart(one, Json(0), Json::parse(R"({"bars":"4"})")); } },
            { "editPart: true as bars", [&] { editPart(one, Json(0), Json::parse(R"({"bars":true})")); } }, { "editPart: a list as bars", [&] { editPart(one, Json(0), Json::parse(R"({"bars":[4]})")); } },
            { "editPart: a part with a text as bars", [&] { editPart(textBars, Json(0), Json::parse(R"({"bars":4})")); } },
            { "setLocked: a text as index", [&] { setLocked(one, Json("0"), Json(true)); } }, { "copyPart: a text as index", [&] { copyPart(one, Json("0")); } },
            { "deletePart: null as index", [&] { deletePart(one, Json()); } }, { "movePart: a text as dir", [&] { movePart(one, Json(0), Json("1")); } },
            { "movePart: a text as index", [&] { movePart(one, Json("0"), Json(1)); } }, { "addPart: a text as the list of parts", [&] { addPart(textList); } },
        };
        for (const auto& [name, call] : mustThrow) {
            bool threw = false;
            try { call(); } catch (const std::invalid_argument&) { threw = true; }
            if (!threw) { std::printf("FAIL: %s does not throw\n", name); ++formWrong; }
        }
        std::printf("form: %d of %zu checks wrong\n", formWrong, mustThrow.size());
    }
    // Task 30b, Review Focus 3: a damaged file and a write that fails leave the tree in memory and the stored texts as they were, and state() names the reason; a damaged
    // or unreadable storage gives a session all the same (the sequences hold the same against the web; here each property is asked for by itself)
    int storageWrong = 0, storageChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++storageChecks; if (!ok) { std::printf("FAIL: %s\n", what.c_str()); ++storageWrong; } };
        const auto stateOf = [](const btg::Session& s) { return json::parse(s.state()); };
        const auto profilesOf = [](const btg::Session& s) { return json::parse(s.profiles()); };
        const auto run = [](btg::Session& s, const std::vector<json>& actions) { for (const json& a : actions) s.apply(a.dump()); };
        const auto sel = [](const char* key) { return json { { "action", "profileSelect" }, { "key", key } }; };
        const json notStored = json::parse(R"([{"key":"ui.profileNotStored","params":{}}])"), bad = json::parse(R"([{"key":"err.badProfile","params":{}}])");
        const std::string goodFile = R"({"format":"backingtrack-profile","version":2,"name":"I","parts":{"tempo":{"bpm":100}}})";
        // a tree: profile A (id a) at the top, folder F (id f) with profile B (id b) in it
        const std::vector<json> tree = { json::parse(R"({"action":"saveProfile","name":"A","folder":null,"parts":["tempo"],"id":"a"})"), sel("mine"),
                                         json::parse(R"({"action":"addFolder","name":"F","id":"f"})"), sel("session"), json::parse(R"({"action":"saveProfile","name":"B","folder":"f","parts":["mixer"],"id":"b"})") };
        // each kind of change of the tree, after what it needs: the write refuses, then throws
        const std::vector<std::pair<std::vector<json>, json>> changes {
            { { sel("session") }, json::parse(R"({"action":"saveProfile","name":"N","folder":null,"parts":["tempo"],"id":"n1"})") },
            { { sel("a") }, json::parse(R"({"action":"overwriteProfile","parts":["mixer"]})") },
            { { sel("a") }, json::parse(R"({"action":"renameNode","name":"A2"})") },
            { { sel("mine") }, json::parse(R"({"action":"addFolder","name":"G","id":"g1"})") },
            { {}, json::parse(R"({"action":"moveNode","id":"a","target":"f"})") },
            { { sel("a") }, json::parse(R"({"action":"deleteNode"})") },
            { { sel("factory:funk") }, json::parse(R"({"action":"copyFactory","name":"Funk","id":"c1"})") },
            { { sel("mine") }, json { { "action", "importProfile" }, { "from", "text" }, { "text", goodFile }, { "ids", json::array({ "i1" }) } } },
            { { sel("a"), json::parse(R"({"action":"deleteNode"})") }, json::parse(R"({"action":"undoProfile"})") },
        };
        for (const char* mode : { "false", "throw" })
            for (const auto& [before, change] : changes) {
                SequenceStorage st;
                btg::Session s(st);
                run(s, tree);
                run(s, before);
                const json was = profilesOf(s);
                const std::string stored = st.files.at("profiles.json");
                st.log = json::array();
                st.failWrites = mode;
                const btg::Session::Change c = s.apply(change.dump());
                st.failWrites.clear();
                const json now = profilesOf(s);
                btg::Session::Change named;
                named.profiles = was.at("message") != notStored; // only the message changes: the window says so
                check(now.at("items") == was.at("items") && now.at("selection") == was.at("selection") && now.at("open") == was.at("open") && now.at("undo") == was.at("undo")
                          && st.files.at("profiles.json") == stored && st.log.size() == 1 && now.at("message") == notStored && changeOf(c) == changeOf(named),
                      std::string("a write that fails (") + mode + ") at " + change.at("action").get<std::string>() + " changes the tree, the stored text or is not named");
            }
        // damaged files: nothing changes, nothing is written, the reason is named
        const std::string tooLong = goodFile + std::string(5000001 - goodFile.size(), ' ');
        const std::vector<std::pair<const char*, json>> damaged {
            { "no JSON", { { "from", "text" }, { "text", "kein JSON" } } }, { "another format", { { "from", "text" }, { "text", R"({"format":"other","version":1})" } } },
            { "5,000,001 characters", { { "from", "text" }, { "text", tooLong } } }, { "a file of 5,000,001 bytes", { { "from", "file" }, { "text", goodFile }, { "size", 5000001 } } },
            { "a file that cannot be read", { { "from", "file" }, { "text", nullptr }, { "size", 10 } } },
        };
        for (const auto& [what, fields] : damaged) {
            SequenceStorage st;
            btg::Session s(st);
            run(s, tree);
            run(s, { sel("mine") });
            const json was = profilesOf(s);
            st.log = json::array();
            json action = fields;
            action["action"] = "importProfile";
            action["ids"] = json::array({ "i1", "i2" });
            s.apply(action.dump());
            const json now = profilesOf(s);
            check(now.at("items") == was.at("items") && st.log.empty() && now.at("message") == bad, std::string("an import of ") + what + " changes the tree, writes or is not named");
        }
        // what the web reads of a file in part (ruled): a newer version as far as its fields are known, nine levels and 1,001 nodes as far as they fit
        {
            SequenceStorage st;
            btg::Session s(st);
            run(s, { sel("mine") });
            std::string newer = goodFile;
            newer.replace(newer.find("\"version\":2"), 11, "\"version\":99");
            s.apply(json { { "action", "importProfile" }, { "from", "text" }, { "text", newer }, { "ids", json::array({ "v1" }) } }.dump());
            check(profilesOf(s).at("items").size() == 1 && profilesOf(s).at("message").at(0).at("key") == "ui.profileImported", "a file of version 99 is not read");
            // Task 32a, the user's decision of 2026-11-22: the newer version is named with its number; a file of the app's own version names none, and both read the same tree
            {
                SequenceStorage own;
                btg::Session same(own);
                run(same, { sel("mine") });
                same.apply(json { { "action", "importProfile" }, { "from", "text" }, { "text", goodFile }, { "ids", json::array({ "v1" }) } }.dump());
                const json named = json { { "key", "ui.profileNewerVersion" }, { "params", { { "version", 99 } } } };
                check(profilesOf(s).at("message").size() == 2 && profilesOf(s).at("message").at(1) == named, "a file of version 99 does not name its version");
                check(profilesOf(same).at("message").size() == 1 && profilesOf(same).at("message").at(0).at("key") == "ui.profileImported" && profilesOf(same).at("items") == profilesOf(s).at("items"),
                      "a file of the app's version names a version, or reads another tree than one of version 99");
                SequenceStorage folders;
                btg::Session folder(folders);
                run(folder, { sel("mine") });
                folder.apply(json { { "action", "importProfile" }, { "from", "text" }, { "text", R"({"format":"backingtrack-folder","version":2,"name":"F","items":[{"type":"profile","name":"p","parts":{"tempo":{"bpm":100}}}]})" },
                                    { "ids", json::array({ "f1", "f2" }) } }.dump());
                check(profilesOf(folder).at("message").size() == 2 && profilesOf(folder).at("message").at(1) == json { { "key", "ui.profileNewerVersion" }, { "params", { { "version", 2 } } } },
                      "a folder file of version 2 (the app writes 1) does not name its version");
            }
            std::string deep = "{\"type\":\"profile\",\"name\":\"p\",\"parts\":{\"tempo\":{\"bpm\":100}}}";
            for (int i = 0; i < 9; ++i) deep = "{\"type\":\"folder\",\"name\":\"T\",\"items\":[" + deep + "]}";
            run(s, { sel("mine") });
            json ids = json::array();
            for (int i = 0; i < 12; ++i) ids.push_back("d" + std::to_string(i));
            s.apply(json { { "action", "importProfile" }, { "from", "text" }, { "text", "{\"format\":\"backingtrack-folder\",\"version\":1,\"name\":\"Tief\",\"items\":[" + deep + "]}" }, { "ids", ids } }.dump());
            const json deepState = profilesOf(s);
            // the file's folder and seven of its nine are kept (eight levels), the eighth of them is skipped with its content
            check(deepState.at("nodes") == 9 && deepState.at("message").size() == 2 && deepState.at("message").at(1).at("key") == "ui.profileSkipped.one", "a folder nine levels deep does not keep what fits");
            std::string many = "{\"format\":\"backingtrack-folder\",\"version\":1,\"name\":\"B\",\"backup\":true,\"items\":[";
            for (int i = 0; i < 1001; ++i) many += std::string(i ? "," : "") + "{\"type\":\"profile\",\"name\":\"N" + std::to_string(i) + "\",\"parts\":{\"variant\":{\"seed\":1}}}";
            many += "]}";
            const int room = 1000 - profilesOf(s).at("nodes").get<int>();
            json more = json::array();
            for (int i = 0; i < room; ++i) more.push_back("m" + std::to_string(i));
            run(s, { sel("mine") });
            s.apply(json { { "action", "importProfile" }, { "from", "text" }, { "text", many }, { "ids", more } }.dump());
            const json full = profilesOf(s);
            // the file keeps 1,000 (one skipped), the tree takes what it has room for (the rest dropped)
            check(full.at("nodes") == 1000 && full.at("message").back().at("key") == "ui.profileDropped" && full.at("message").back().at("params").at("n") == 1000 - room, "1,001 nodes do not keep what fits");
        }
        // a damaged or unreadable storage: a session all the same, without a throw and without a write (the page load writes nothing: app.js 153, 484-486)
        // `ok` gets { state, profiles } of the new session
        const auto start = [&](std::map<std::string, std::string> files, const std::string& reads, const std::string& what, const std::function<bool(const json&)>& ok) {
            try {
                SequenceStorage st;
                st.files = files;
                st.failReads = reads;
                btg::Session s(st);
                st.failReads.clear();
                check(st.log.empty() && st.files == files && ok(json { { "state", stateOf(s) }, { "profiles", profilesOf(s) } }), what);
            } catch (const std::exception& error) { check(false, what + " throws: " + error.what()); }
        };
        // the fix wave of Phase 6 (F1, PROTOKOLL.md section 3a): per name absent, unreadable (the read throws, the text is above 20,000,000 bytes) or damaged, and state().storage names it
        const auto problems = [](const json& s, const char* profiles, const char* session, const char* mix) {
            const auto is = [](const json& v, const char* want) { return want == nullptr ? v.is_null() : v == want; };
            const json& p = s.at("state").at("storage");
            return is(p.at("profiles"), profiles) && is(p.at("session"), session) && is(p.at("mix"), mix);
        };
        start({ { "profiles.json", "kein JSON" } }, "", "a stored tree that is no JSON", [&](const json& s) { return s.at("profiles").at("items").empty() && problems(s, "damaged", nullptr, nullptr); });
        start({ { "profiles.json", R"({"items":5})" } }, "", "a stored tree without a list", [&](const json& s) { return s.at("profiles").at("items").empty() && problems(s, "damaged", nullptr, nullptr); });
        start({ { "profiles.json", "null" }, { "session.json", "[]" }, { "mix.json", "5" } }, "", "null, a list and a number", [&](const json& s) { return problems(s, "damaged", "damaged", "damaged"); });
        start({ { "profiles.json", "[]" }, { "mix.json", "{}" } }, "", "an empty old list and an empty mixer (not damaged)", [&](const json& s) { return problems(s, nullptr, nullptr, nullptr); });
        start({ { "profiles.json", R"({"version":2,"items":[{"type":"note"}]})" } }, "", "a tree of nothing usable (the format, not damaged)", [&](const json& s) { return s.at("profiles").at("items").empty() && problems(s, nullptr, nullptr, nullptr); });
        start({ { "session.json", R"({"parts":5})" } }, "", "a stored last session that is damaged", [&](const json& s) { return s.at("state").at("resumed").is_null() && s.at("state").at("last").is_null() && problems(s, nullptr, "damaged", nullptr); });
        start({ { "mix.json", "[1,2]" } }, "", "a stored mixer that is damaged", [&](const json& s) { return s.at("state").at("mix").at("master") == 1 && problems(s, nullptr, nullptr, "damaged"); });
        start({ { "profiles.json", R"({"version":2,"items":[]})" } }, "throw", "a storage whose reads throw", [&](const json& s) {
            return s.at("profiles").at("items").empty() && s.at("state").at("last").is_null() && problems(s, "unreadable", "unreadable", "unreadable"); });
        start({ { "profiles.json", R"({"version":2,"items":[]})" } }, "none", "a storage that finds nothing", [&](const json& s) { return problems(s, nullptr, nullptr, nullptr); });
        {
            const std::string tree = R"({"version":2,"items":[{"id":"a","type":"profile","name":"A","parts":{"variant":{"seed":1}}}]})", mix = R"({"master":0.5})";
            const auto padded = [](std::string text, size_t bytes) { text.resize(bytes, ' '); return text; }; // JSON with white space after it, `bytes` long
            start({ { "profiles.json", padded(tree, 20000000) }, { "mix.json", padded(mix, 20000000) } }, "", "texts of 20,000,000 bytes (read)", [&](const json& s) {
                return s.at("profiles").at("items").size() == 1 && s.at("state").at("mix").at("master") == 0.5 && problems(s, nullptr, nullptr, nullptr); });
            start({ { "profiles.json", padded(tree, 20000001) }, { "mix.json", padded(mix, 20000001) }, { "session.json", std::string(20000001, ' ') } }, "", "texts of 20,000,001 bytes (not read)",
                  [&](const json& s) { return s.at("profiles").at("items").empty() && s.at("state").at("mix").at("master") == 1 && problems(s, "unreadable", "unreadable", "unreadable"); });
        }
        // a stored last session is only offered: the mixer is the stored one, not the session's, nothing is resumed or written
        SequenceStorage played;
        {
            btg::Session s(played);
            s.apply(R"({"action":"rememberSession","bar":3,"at":4})");
            s.apply(R"({"action":"setLevel","channel":"drums","value":30})");
        }
        start(played.files, "", "a stored last session that is offered", [&](const json& s) {
            const json& state = s.at("state");
            return state.at("last").at("bar") == 3 && state.at("resumed").is_null() && state.at("mix").at("drums") == 0.3 && state.at("track").at("seed") == 1 && problems(s, nullptr, nullptr, nullptr); });
        // "Weitermachen" while playing writes session.json, then mix.json (PROTOKOLL.md section 3a); each holds or fails by itself, and the session keeps both new values
        for (const char* failing : { "", "session.json", "mix.json" }) {
            SequenceStorage st;
            btg::Session s(st);
            run(s, { json::parse(R"({"action":"rememberSession","bar":5,"at":1})"), json::parse(R"({"action":"setLevel","channel":"drums","value":80})") });
            const std::string entry = st.files.at("session.json"), mix = st.files.at("mix.json");
            st.log = json::array();
            st.failName = failing;
            s.apply(R"({"action":"resume","playing":{"bar":7,"at":2}})");
            const json now = stateOf(s);
            const bool order = st.log.size() == 2 && st.log.at(0).at(0) == "session.json" && st.log.at(1).at(0) == "mix.json";
            const bool stored = (st.files.at("session.json") == entry) == (std::string(failing) == "session.json") && (st.files.at("mix.json") == mix) == (std::string(failing) == "mix.json");
            check(order && stored && now.at("last").at("bar") == 7 && now.at("mix").at("drums") == 1 && now.at("resumed") == json { { "bar", 5 } },
                  std::string("resume while playing with ") + (*failing ? failing : "no write") + " failing does not write both in order or does not keep both values");
            const json& named = now.at("storage");
            check(named.at("session") == (std::string(failing) == "session.json" ? json("notStored") : json()) && named.at("mix") == (std::string(failing) == "mix.json" ? json("notStored") : json()),
                  std::string("resume while playing with ") + (*failing ? failing : "no write") + " failing does not name what was not stored");
        }
        const auto allFalse = [](const btg::Session::Change& c) { return changeOf(c) == changeOf({}); };
        // an unreadable profiles.json: the tree is empty and no action writes profiles.json (each that would change the tree is refused and changes nothing; what changes no
        // tree acts as always), until reloadProfiles reads it; a read that throws again changes nothing
        {
            SequenceStorage st;
            {
                btg::Session first(st);
                run(first, tree);
            }
            const std::map<std::string, std::string> stored = st.files;
            st.failReads = "throw";
            btg::Session s(st);
            st.failReads.clear();
            check(profilesOf(s).at("items").empty() && stateOf(s).at("storage").at("profiles") == "unreadable", "an unreadable profiles.json is not named");
            const std::vector<std::pair<json, json>> changesOfTree {
                { sel("session"), json::parse(R"({"action":"saveProfile","name":"N","folder":null,"parts":["tempo"],"id":"n1"})") },
                { sel("mine"), json::parse(R"({"action":"addFolder","name":"G","id":"g1"})") },
                { sel("factory:funk"), json::parse(R"({"action":"copyFactory","name":"Funk","id":"c1"})") },
                { sel("mine"), json { { "action", "importProfile" }, { "from", "text" }, { "text", goodFile }, { "ids", json::array({ "i1" }) } } },
                { sel("session"), json { { "action", "importProfile" }, { "from", "file" }, { "text", goodFile }, { "size", goodFile.size() }, { "ids", json::array({ "i2" }) } } },
            };
            for (const auto& [before, change] : changesOfTree) {
                s.apply(before.dump());
                const std::string view = s.profiles();
                st.log = json::array();
                const btg::Session::Change c = s.apply(change.dump());
                check(allFalse(c) && s.profiles() == view && st.log.empty() && st.files == stored, "after an unreadable read, " + change.at("action").get<std::string>() + " is not refused");
            }
            for (const char* name : { "overwriteProfile", "renameNode", "deleteNode", "undoProfile" }) // no own row: not valid
                check(allFalse(s.apply(json { { "action", name }, { "name", "X" }, { "parts", json::array({ "tempo" }) } }.dump())), std::string("after an unreadable read, ") + name + " is valid");
            run(s, { sel("session") });
            const btg::Session::Change needParts = s.apply(R"({"action":"saveProfile","name":"N","folder":null,"parts":[],"id":"n2"})");
            check(needParts.profiles && profilesOf(s).at("message").at(0).at("key") == "ui.profileNeedParts", "after an unreadable read, a save without parts does not say so");
            check(st.files == stored, "after an unreadable read, a text of profiles.json was replaced");
            st.failReads = "throw";
            const btg::Session::Change again = s.apply(R"({"action":"reloadProfiles"})");
            st.failReads.clear();
            check(allFalse(again) && profilesOf(s).at("items").empty() && stateOf(s).at("storage").at("profiles") == "unreadable", "reloadProfiles on a storage that still throws changes something");
            const btg::Session::Change reloaded = s.apply(R"({"action":"reloadProfiles"})");
            check(reloaded.profiles && profilesOf(s).at("nodes") == 3 && stateOf(s).at("storage").at("profiles").is_null() && st.files == stored, "reloadProfiles does not load the tree or writes");
            check(allFalse(s.apply(R"({"action":"reloadProfiles"})")), "reloadProfiles is valid without a problem");
            run(s, { sel("session"), json::parse(R"({"action":"saveProfile","name":"N","folder":null,"parts":["tempo"],"id":"n3"})") });
            check(profilesOf(s).at("nodes") == 4 && st.files.at("profiles.json") != stored.at("profiles.json"), "after reloadProfiles, saving does not work");
        }
        // a damaged profiles.json: kept once, byte for byte, as profiles.damaged.json before the first write of the tree; a failing write of it refuses the change as a failing
        // write of the tree does; once kept, it stays kept also if the tree's write then fails
        {
            const std::string damaged = "{\"version\":2,\"items\":[ kaputt \xC3\xA4";
            SequenceStorage st;
            st.files["profiles.json"] = damaged;
            btg::Session s(st);
            check(stateOf(s).at("storage").at("profiles") == "damaged" && st.log.empty(), "a damaged profiles.json is not named or written at load");
            const json save = json::parse(R"({"action":"saveProfile","name":"N","folder":null,"parts":["tempo"],"id":"d1"})");
            st.failWrites = "false";
            btg::Session::Change c = s.apply(save.dump());
            st.failWrites.clear();
            check(st.log.size() == 1 && st.log.at(0).at(0) == "profiles.damaged.json" && !st.files.count("profiles.damaged.json") && st.files.at("profiles.json") == damaged
                      && profilesOf(s).at("message") == notStored && profilesOf(s).at("items").empty() && c.profiles && stateOf(s).at("storage").at("profiles") == "damaged",
                  "a failing write of profiles.damaged.json does not refuse the change");
            st.log = json::array();
            st.failName = "profiles.json";
            c = s.apply(save.dump());
            st.failName.clear();
            check(st.log.size() == 2 && st.files.at("profiles.damaged.json") == damaged && st.files.at("profiles.json") == damaged && profilesOf(s).at("items").empty()
                      && stateOf(s).at("storage").at("profiles") == "damagedKept", "a kept text with a failing write of the tree is not kept, or the change is taken");
            st.log = json::array();
            run(s, { save, sel("session"), json::parse(R"({"action":"saveProfile","name":"M","folder":null,"parts":["tempo"],"id":"d2"})") });
            bool once = st.log.size() == 2;
            for (const json& w : st.log) once = once && w.at(0) == "profiles.json";
            check(once && st.files.at("profiles.damaged.json") == damaged && profilesOf(s).at("nodes") == 2 && stateOf(s).at("storage").at("profiles") == "damagedKept",
                  "profiles.damaged.json is written more than once, or saving does not work after it");
        }
        // Task 32e, the user's decision of 2026-11-24 ("sichern, melden und dann überschreiben klingt gut"): a stored tree of a newer version (99, with a field and a part
        // this version does not know) is read as far as this version knows it, named with its version and kept once, byte for byte, as profiles.newer.json before the first
        // write of the tree; a failing keep refuses the change as a failing write of the tree does; a new session on the result names nothing
        {
            const std::string newer = R"({"version":99,"items":[{"id":"a","type":"profile","name":"A","color":"rot","parts":{"tempo":{"bpm":100,"meter":[4,4],"neu":1},"zukunft":{"x":1}}}],"extra":1})";
            const std::string known = R"({"version":2,"items":[{"id":"a","type":"profile","name":"A","parts":{"tempo":{"bpm":100,"meter":[4,4]}}}]})"; // what this version knows of it
            const auto fileOf = [](const SequenceStorage& f, const char* name) { const auto it = f.files.find(name); return it == f.files.end() ? std::string("(none)") : it->second; };
            SequenceStorage st, own;
            st.files["profiles.json"] = newer;
            own.files["profiles.json"] = known;
            btg::Session s(st), plain(own);
            const json named = stateOf(s).at("storage");
            check(profilesOf(s) == profilesOf(plain) && !s.exportFile("a", "A").empty() && s.exportFile("a", "A") == plain.exportFile("a", "A") && named.at("profiles") == "newer"
                      && named.value("profilesVersion", json()) == 99 && st.log.empty(), "a stored tree of version 99 is not read as far as this version knows it, or not named with 99: " + named.dump());
            const json save = json::parse(R"({"action":"saveProfile","name":"N","folder":null,"parts":["tempo"],"id":"n1"})");
            st.failName = "profiles.newer.json";
            btg::Session::Change c = s.apply(save.dump());
            st.failName.clear();
            check(st.log.size() == 1 && st.log.at(0).at(0) == "profiles.newer.json" && !st.files.count("profiles.newer.json") && st.files.at("profiles.json") == newer
                      && profilesOf(s).at("message") == notStored && profilesOf(s).at("nodes") == 1 && c.profiles && stateOf(s).at("storage").at("profiles") == "newer",
                  "a failing keep of profiles.newer.json does not refuse the change, or profiles.json is written");
            st.log = json::array();
            run(s, { save });
            const json first = json::parse(st.files.at("profiles.json"));
            check(st.log.size() == 2 && st.log.at(0).at(0) == "profiles.newer.json" && st.log.at(1).at(0) == "profiles.json"
                      && fileOf(st, "profiles.newer.json") == newer && first.is_object() && first.at("version") == 4 && profilesOf(s).at("nodes") == 2
                      && stateOf(s).at("storage").at("profiles") == "newerKept", "the next change does not keep the newer text byte for byte, then write the tree as version 4");
            st.log = json::array();
            run(s, { sel("session"), json::parse(R"({"action":"saveProfile","name":"M","folder":null,"parts":["tempo"],"id":"n2"})") });
            check(st.log.size() == 1 && st.log.at(0).at(0) == "profiles.json" && fileOf(st, "profiles.newer.json") == newer && stateOf(s).at("storage").at("profiles") == "newerKept",
                  "a second change writes profiles.newer.json again");
            st.log = json::array();
            btg::Session next(st);
            const json nothing = stateOf(next).at("storage");
            run(next, { json::parse(R"({"action":"saveProfile","name":"O","folder":null,"parts":["tempo"],"id":"n3"})") });
            check(nothing.at("profiles").is_null() && nothing.contains("profilesVersion") && nothing.at("profilesVersion").is_null() && st.log.size() == 1 && st.log.at(0).at(0) == "profiles.json"
                      && fileOf(st, "profiles.newer.json") == newer && profilesOf(next).at("nodes") == 4, "a new session on the tree written after a newer one names it, or writes profiles.newer.json");
            // reloadProfiles after an unreadable start reads a newer tree as the constructor does
            SequenceStorage later;
            later.files["profiles.json"] = newer;
            later.failReads = "throw";
            btg::Session r(later);
            later.failReads.clear();
            r.apply(R"({"action":"reloadProfiles"})");
            const json reread = stateOf(r).at("storage"); // session.json and mix.json were unreadable at the load too
            check(reread.at("profiles") == "newer" && reread.value("profilesVersion", json()) == 99 && profilesOf(r).at("items") == profilesOf(plain).at("items") && later.log.empty(),
                  "reloadProfiles does not name a newer tree: " + reread.dump());
            run(r, { save });
            check(fileOf(later, "profiles.newer.json") == newer && stateOf(r).at("storage").at("profiles") == "newerKept",
                  "after reloadProfiles, a newer tree is not kept before the first write");
            // importLegacy while the newer tree is named, and once it is kept: the app's own text lies under profiles.json, but state().storage names it: doubtful (the rule of
            // Task 32c), so failed, nothing taken or written; the page sends it again at the next load
            const std::string legacy = json { { "action", "importLegacy" }, { "profiles", known }, { "session", nullptr }, { "mix", nullptr } }.dump();
            for (const bool kept : { false, true }) {
                SequenceStorage held;
                held.files["profiles.json"] = newer;
                btg::Session h(held);
                if (kept) run(h, { save });
                const auto files = held.files;
                const std::string view = h.profiles();
                held.log = json::array();
                h.apply(legacy);
                check(json::parse(h.state()).at("legacy") == json { { "profiles", "failed" }, { "session", nullptr }, { "mix", nullptr } } && held.files == files && held.log.empty()
                          && h.profiles() == view, std::string("importLegacy while the newer tree is ") + (kept ? "kept" : "named") + " takes the text, or does not say failed");
            }
            // a newer text of the old page into an empty storage: taken, and named and kept as a session made on it does
            SequenceStorage empty;
            btg::Session e(empty);
            e.apply(json { { "action", "importLegacy" }, { "profiles", newer }, { "session", nullptr }, { "mix", nullptr } }.dump());
            check(json::parse(e.state()).at("legacy").at("profiles") == "taken" && stateOf(e).at("storage") == named && fileOf(empty, "profiles.json") == newer,
                  "a newer text of the old page is not taken, or not named as a session made on it names it");
            run(e, { save });
            check(fileOf(empty, "profiles.newer.json") == newer && stateOf(e).at("storage").at("profiles") == "newerKept",
                  "a newer text taken over from the old page is written over without being kept");
        }
        // Task 32e: as before the task: a tree of version 2, 3 or 4, one without a version, a version that is no number or not above 4 (STORED_VERSION since the holds)
        const auto version = [](const json& s) { return s.at("state").at("storage").at("profilesVersion"); };
        for (const char* text : { R"({"version":4,"items":[]})", R"({"version":3,"items":[]})", R"({"version":2,"items":[]})", R"({"items":[]})", R"({"version":"99","items":[]})", R"({"version":1.5,"items":[]})", R"({"version":2.5,"items":[]})", R"({"version":3.5,"items":[]})" })
            start({ { "profiles.json", text } }, "", std::string("a stored tree ") + text + " is named", [&](const json& s) { return problems(s, nullptr, nullptr, nullptr) && version(s).is_null(); });
        start({ { "profiles.json", R"({"version":4.5,"items":[]})" } }, "", "a tree of version 4.5 is not named newer", [&](const json& s) { return problems(s, "newer", nullptr, nullptr) && version(s) == 4.5; });
        // the progression blocks wrote the tree as version 3 (a build before them names it newer and keeps it, instead of dropping a harmony part with a chord outside
        // the key), the holds as version 4; a tree of version 2, every stored tree before the blocks, loads with all its profiles, names nothing, and the next write writes version 4
        {
            const std::string old = R"({"version":2,"items":[{"id":"f","type":"folder","name":"Ordner","items":[{"id":"a","type":"profile","name":"A","parts":{"tempo":{"bpm":100,"meter":[4,4]}}}]},)"
                                    R"({"id":"b","type":"profile","name":"B","parts":{"harmony":{"key":{"root":"C","mode":"major"},"meter":[4,4],"bars":[{"chord":{"root":"C","quality":"maj"},"beats":4}]}}}]})";
            const auto fileOf = [](const SequenceStorage& f, const char* name) { const auto it = f.files.find(name); return it == f.files.end() ? std::string("(none)") : it->second; };
            SequenceStorage st;
            st.files["profiles.json"] = old;
            btg::Session s(st);
            const json view = profilesOf(s), named = stateOf(s).at("storage");
            check(view.at("nodes") == 3 && view.dump().find("\"Ordner\"") != std::string::npos && view.dump().find("\"A\"") != std::string::npos && view.dump().find("\"B\"") != std::string::npos
                      && !s.exportFile("b", "B").empty() && named.at("profiles").is_null() && named.at("profilesVersion").is_null() && st.log.empty(),
                  "a stored tree of version 2 does not load with all its profiles, or names a problem: " + named.dump());
            run(s, { sel("session"), json::parse(R"({"action":"saveProfile","name":"N","folder":null,"parts":["tempo"],"id":"n1"})") });
            const json written = json::parse(fileOf(st, "profiles.json"));
            check(st.log.size() == 1 && st.log.at(0).at(0) == "profiles.json" && written.at("version") == 4 && profilesOf(s).at("nodes") == 4 && fileOf(st, "profiles.newer.json") == "(none)"
                      && stateOf(s).at("storage").at("profiles").is_null(), "the write after a stored tree of version 2 is not version 4 with all its profiles: " + fileOf(st, "profiles.json"));
        }
        // the fix wave of Phase 8 (the user's word: "Die App soll melden, wenn das Profil aus einer neueren Version stammt"): a text of a newer version in a shape this version
        // cannot read is named newer with its version (an empty tree: this version knows nothing of it), and kept byte for byte as profiles.newer.json before the first write
        {
            const std::string newer = R"({"version":99,"items":5})";
            SequenceStorage st;
            st.files["profiles.json"] = newer;
            btg::Session s(st);
            const json named = stateOf(s).at("storage");
            run(s, { json::parse(R"({"action":"saveProfile","name":"N","folder":null,"parts":["tempo"],"id":"n1"})") });
            const auto kept = st.files.find("profiles.newer.json");
            check(named.at("profiles") == "newer" && named.value("profilesVersion", json()) == 99 && kept != st.files.end() && kept->second == newer
                      && stateOf(s).at("storage").at("profiles") == "newerKept" && profilesOf(s).at("nodes") == 1,
                  "a newer text that this version cannot read is not named newer with its version, or not kept as profiles.newer.json: " + named.dump());
        }
        // a write of session.json or mix.json that fails is named until one holds; the memory keeps the new value
        {
            SequenceStorage st;
            btg::Session s(st);
            st.failName = "mix.json";
            s.apply(R"({"action":"setLevel","channel":"drums","value":30})");
            st.failName = "session.json";
            s.apply(R"({"action":"rememberSession","bar":3,"at":4})");
            st.failName.clear();
            json now = stateOf(s);
            check(now.at("storage").at("mix") == "notStored" && now.at("storage").at("session") == "notStored" && now.at("mix").at("drums") == 0.3 && now.at("last").at("bar") == 3,
                  "a failing write of mix.json or session.json is not named, or the new value is not kept");
            s.apply(R"({"action":"setLevel","channel":"drums","value":31})");
            s.apply(R"({"action":"rememberSession","bar":4,"at":5})");
            now = stateOf(s);
            check(now.at("storage").at("mix").is_null() && now.at("storage").at("session").is_null(), "a write of mix.json or session.json that holds does not end the problem");
        }
        // rememberChanges (the app closes while nothing plays): the song is remembered when the user changed it since the start, and only then
        {
            const char* LIBRARY = R"({"action":"setNamLibrary","entries":[{"path":"a.nam","id":"7","name":"A","group":"","arch":"WaveNet","playable":true}]})";
            SequenceStorage st;
            const auto closed = [&](btg::Session& s, int bar) {
                s.apply("{\"action\":\"rememberChanges\",\"bar\":" + std::to_string(bar) + ",\"at\":9}");
                return st.files.count("session.json") == 0 ? json() : json::parse(st.files["session.json"]);
            };
            {
                btg::Session early(st);
                check(closed(early, 0).is_null(), "a song is remembered before the app has started one");
            }
            st.files["nam.json"] = R"({"profiles":[{"id":"7","tags":["clean","warm","crunch","chime","drive"]}],"settings":{"auto":true}})";
            {
                btg::Session s(st);
                s.apply(R"({"action":"start","variant":5})");
                s.apply(LIBRARY);
                check(stateOf(s).at("amps").at("chords").contains("nam"), "the collection chose no amp by itself: the check below proves nothing");
                s.apply(R"({"action":"setLevel","channel":"drums","value":30})"); // the mixer is stored by itself
                check(closed(s, 2).is_null() && st.files.count("session.json") == 0, "a song nobody changed is remembered");
                // the dice, and what the page and the collection choose by themselves, are no work of the user either
                for (const char* roll : { R"({"action":"setRichness","value":100})", R"({"action":"newVariant","variant":77})", R"({"action":"stepVariant","dir":1})",
                                          R"({"action":"surprise","variant":78,"style":0.3,"tempo":0.4,"scale":0.5,"root":0.6})",
                                          R"({"action":"rollOn","variant":79,"style":0.3,"tempo":0.4,"scale":0.5,"root":0.6})" }) {
                    const std::string before = s.state();
                    s.apply(roll);
                    check(s.state() != before, std::string("nothing rolled, the check below proves nothing: ") + roll);
                    check(closed(s, 2).is_null(), std::string("a rolled song nobody changed is remembered: ") + roll);
                }
                s.apply(R"({"action":"setTempo","bpm":77,"from":"play"})");
                const json last = closed(s, 200);
                check(!last.is_null() && last.at("parts").at("tempo").at("bpm") == 77 && last.at("bar") == 200 % stateOf(s).at("loopBars").get<int>() && st.files.count("session.json") == 1, "a changed song is not remembered: " + last.dump().substr(0, 200));
                st.files.erase("session.json");
                closed(s, 3);
                check(st.files.count("session.json") == 0, "the same song is remembered again, and its bar lost");
                s.apply(R"({"action":"setLevel","channel":"drums","value":31})");
                const json louder = closed(s, 3);
                check(!louder.is_null() && louder.at("bar") == last.at("bar") && louder.at("parts").at("mixer").at("mix") != last.at("parts").at("mixer").at("mix"), "the remembered song does not take its new mix, or loses its bar");
                st.files.erase("session.json");
                s.apply(R"({"action":"setTempo","bpm":78,"from":"play"})");
                closed(s, 3);
                check(st.files.count("session.json") == 1, "a change after a remembered song is not remembered");
            }
            const std::string kept = st.files.at("session.json");
            btg::Session next(st);
            next.apply(R"({"action":"start","variant":6})");
            closed(next, 0);
            check(st.files.at("session.json") == kept, "a new start's song takes the place of the last one");
            next.apply(R"({"action":"resume","playing":null})");
            closed(next, 0);
            check(st.files.at("session.json") == kept, "a resumed song nobody changed is remembered at another bar");
            next.apply(R"({"action":"toggleMute","layer":"pad"})");
            closed(next, 0);
            check(st.files.at("session.json") != kept, "a change to a resumed song is not remembered");
            const std::string before = next.state();
            next.apply(R"({"action":"rememberChanges","bar":-1,"at":0})");
            check(next.state() == before, "rememberChanges without a bar is taken");
        }
    } catch (const std::exception& error) { std::printf("FAIL: the checks of Review Focus 3 threw: %s\n", error.what()); ++storageWrong; }
    std::printf("storage: %d of %d checks wrong (a damaged file or a write that fails leaves the tree and the stored texts as they were and is named; a damaged storage gives a session;"
                " an unreadable, damaged or not stored text is named, an unreadable profiles.json is never written over, a damaged one is kept once)\n",
                storageWrong, storageChecks);
    // The fix wave of Phase 6 (F2): profiles() is built when what it shows changes (Change.profiles), not per call: 300 knob moves on a tree of 1,000 nodes with an own profile
    // selected build it no time, and a change of the tree builds it once, however often it is asked for then
    int viewWrong = 0, viewChecks = 0;
    try {
        const auto check = [&](bool ok, const char* what) { ++viewChecks; if (!ok) { std::printf("FAIL: %s\n", what); ++viewWrong; } };
        SequenceStorage st;
        std::string items;
        for (int f = 0; f < 100; ++f) {
            items += std::string(f ? "," : "") + "{\"id\":\"f" + std::to_string(f) + "\",\"type\":\"folder\",\"name\":\"Ordner " + std::to_string(f) + "\",\"items\":[";
            for (int p = 0; p < 9; ++p)
                items += std::string(p ? "," : "") + "{\"id\":\"p" + std::to_string(f) + "-" + std::to_string(p) + "\",\"type\":\"profile\",\"name\":\"Profil " + std::to_string(p) + "\",\"parts\":{\"variant\":{\"seed\":1}}}";
            items += "]}";
        }
        st.files["profiles.json"] = "{\"version\":2,\"items\":[" + items + "]}";
        btg::Session s(st);
        s.apply(R"({"action":"start","variant":7})");
        const btg::Session::Change opened = s.apply(R"({"action":"profileToggle","key":"f50"})");
        const btg::Session::Change chosen = s.apply(R"({"action":"profileSelect","key":"p50-4"})");
        check(opened.profiles && chosen.profiles && json::parse(s.profiles()).at("nodes") == 1000, "the tree of 1,000 nodes is not loaded, or a change of the window is not flagged");
        const size_t before = profilesViewBuilds();
        bool quiet = true;
        for (int i = 0; i < 300; ++i) {
            quiet = !s.apply(std::string(R"({"action":"setTimbre","group":"master","field":"reverb","value":)") + (i % 2 ? "40}" : "60}")).profiles && quiet;
            s.state();
            s.profiles();
        }
        check(quiet && profilesViewBuilds() == before, "300 knob moves build the view of profiles() or flag it");
        const bool renamed = s.apply(R"({"action":"renameNode","name":"Neu"})").profiles;
        const std::string view = s.profiles();
        check(renamed && profilesViewBuilds() == before + 1 && view.find("\"Neu\"") != std::string::npos, "a change of the tree does not build the view once");
        s.profiles();
        check(profilesViewBuilds() == before + 1, "a second call of profiles() builds the view again");
    } catch (const std::exception& error) { std::printf("FAIL: the check of the view threw: %s\n", error.what()); ++viewWrong; }
    std::printf("view: %d of %d checks wrong (profiles() is built once per change of what it shows, not per action or call)\n", viewWrong, viewChecks);
    // Task 30a: where the core is NOT the web's, so these are no cases of the file (profile_tree.cpp, track.cpp: the `shortcut:` comments). 1. A character that collation.json
    // does not hold (Greek, Cyrillic, CJK, an emoji) sorts after every covered character, and such characters among themselves by code point, where the web orders them by ICU.
    // 2. A file whose text nests deeper than 64 levels counts as no JSON, where the web reads it.
    int outsideWrong = 0;
    try {
        using btg::detail::compareNames;
        const std::vector<std::tuple<std::string, std::string, int>> pairs {
            { "Zebra", "\xCE\xA9mega", -1 }, { "~", "\xCE\xA9", -1 }, { "z", "\xCE\xB1", -1 }, { "\xCE\xA9", "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82", -1 },
            { "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82", "\xE4\xB8\xAD\xE6\x96\x87", -1 }, { "\xE4\xB8\xAD\xE6\x96\x87", "\xF0\x9F\x98\x80", -1 }, { "\xF0\x9F\x98\x80", "\xF0\x9F\x98\x81", -1 },
            { "\xCE\xA9", "\xCE\xA9", 0 }, { "a\xCE\xA9", "aZ", 1 }, { "\xCE\xA9" "A", "\xCE\xA9" "a", 0 }, { "\xF0\x9F\x98\x80", "\xCE\xA9", 1 }, { "9", "\xCE\xA9", -1 },
        };
        for (const auto& [a, b, want] : pairs)
            if (compareNames(a, b) != want || compareNames(b, a) != -want) { std::printf("FAIL: compareNames(\"%s\", \"%s\") is not %d\n", a.c_str(), b.c_str(), want); ++outsideWrong; }
        const Json sorted = btg::detail::sortItems(Json::parse(R"([{"type":"profile","name":"😀"},{"type":"profile","name":"中文"},{"type":"profile","name":"Zebra"},{"type":"profile","name":"Ω"},)"
                                                               R"({"type":"profile","name":"apple"},{"type":"profile","name":"П"}])"));
        std::string order;
        for (const Json& n : sorted) order += n.at("name").get<std::string>() + "|";
        if (order != "apple|Zebra|\xCE\xA9|\xD0\x9F|\xE4\xB8\xAD\xE6\x96\x87|\xF0\x9F\x98\x80|") { std::printf("FAIL: sortItems of names outside the table gives %s\n", order.c_str()); ++outsideWrong; }
        if (btg::detail::lowerCase("\xC3\x84\xCE\xA9" "A") != "\xC3\xA4\xCE\xA9" "a") { std::printf("FAIL: lowerCase outside the table\n"); ++outsideWrong; }
    } catch (const std::exception& error) { std::printf("FAIL: the check of names outside the table threw: %s\n", error.what()); ++outsideWrong; }
    std::printf("outside: %d of %d checks wrong (names outside collation.json sort after the covered ones, by code point)\n", outsideWrong, 14);
    int profileDepthWrong = 0;
    try {
        const auto fileWith = [](int levels) { // the profile file with an unknown field `extra` nested so that the text is `levels + 1` deep (the file's object is the first level)
            return "{\"format\":\"backingtrack-profile\",\"version\":2,\"name\":\"x\",\"parts\":{\"tempo\":{\"bpm\":100}},\"extra\":" + std::string(static_cast<size_t>(levels), '[') + std::string(static_cast<size_t>(levels), ']') + "}";
        };
        const bool at63 = btg::detail::parseFile(Json(fileWith(63))).at("ok").get<bool>();
        const bool at64 = btg::detail::parseFile(Json(fileWith(64))).at("ok").get<bool>();
        if (!at63) { std::printf("FAIL: a profile file nested 64 levels deep is refused\n"); ++profileDepthWrong; }
        if (at64) { std::printf("FAIL: a profile file nested 65 levels deep is read (the core's reader counts it as no JSON, the web reads it)\n"); ++profileDepthWrong; }
        // forty folders inside each other (84 levels of text; the web reads them and keeps eight): refused here, as no JSON
        std::string folders = "{\"format\":\"backingtrack-folder\",\"version\":1,\"name\":\"F\",\"items\":[";
        for (int i = 0; i < 39; ++i) folders += "{\"type\":\"folder\",\"name\":\"F\",\"items\":[";
        folders += "{\"type\":\"profile\",\"name\":\"p\",\"parts\":{\"tempo\":{\"bpm\":100}}}";
        for (int i = 0; i < 40; ++i) folders += "]}";
        if (btg::detail::parseFile(Json(folders)).at("ok").get<bool>()) { std::printf("FAIL: a folder file nested 84 levels deep is read\n"); ++profileDepthWrong; }
    } catch (const std::exception& error) { std::printf("FAIL: the check of the depth of a profile file threw: %s\n", error.what()); ++profileDepthWrong; }
    std::printf("profile depth: %d of 3 checks wrong (a file nested beyond 64 levels counts as no JSON; the web reads it)\n", profileDepthWrong);
    // Task 36a: the tables the generator keeps of its own (generator.cpp, lead.cpp) that native/core/data/music.json holds too. While the web app was the reference the event
    // stream held both to one source; here each is compared entry by entry: the chords' intervals (chordTones), the bass's fifth and seventh on a chord (CHORD_BASS: music.json
    // has no fifth or seventh, so against what the intervals give), the meters' beats and sub (METERS), the default groove of a meter (a groove of grooves.json of that meter),
    // the modes' steps (modePcs), the lead's scale of a mode (SCALE_OF_MODE against `scales`), the effects of the tags on the playing (resolveTags against `tagPlayEffects`,
    // for every tag of `tags`: one with no effect there changes nothing; the sums are clamped to 0..1 as the generator's are, so a swing of -1 is only known to be at most 0).
    int generatorWrong = 0, generatorChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++generatorChecks; if (!ok && ++generatorWrong <= 10) std::printf("FAIL: generator tables: %s\n", what.c_str()); };
        const Json& music = musicTable();
        const Json grooves = Json::parse(btg_grooves_json, btg_grooves_json + btg_grooves_json_size);
        const auto ints = [](const Json& list, int add) { std::vector<int> out; for (const Json& i : list) out.push_back(i.get<int>() + add); return out; };
        for (const auto& [quality, entry] : music.at("chords").items()) {
            check(chordTones(btg::detail::Chord { "C", quality }, 0) == ints(entry.at("intervals"), 12), "the intervals of " + quality);
            int fifth = -1, seventh = 10;
            for (const int i : ints(entry.at("intervals"), 0)) { if (i >= 6 && i <= 8) fifth = i; if (i >= 9 && i <= 11) seventh = i; }
            check(ownChordBass(quality) == std::pair<int, int> { fifth, seventh }, "the bass's fifth and seventh on " + quality);
        }
        for (const auto& [meter, grid] : music.at("meterGrid").items()) {
            check(ownMeter(meter) == std::pair<int, int> { grid.at("beats").get<int>(), grid.at("sub").get<int>() }, "the beats and sub of " + meter);
            btg::detail::Track track;
            track.meter = meter;
            const std::string id = grooveIdFor(track);
            check(grooves.contains(id) && grooves.at(id).at("meter") == meter, "the default groove of " + meter + " (" + id + ") is no groove of that meter");
        }
        for (const auto& [mode, entry] : music.at("modes").items()) {
            check(modePcs("C", mode) == ints(entry.at("steps"), 0), "the steps of " + mode);
            check(ownLeadScale(mode) == ints(music.at("scales").at(mode == "minor" ? "minorPentatonic" : mode == "major" ? "majorPentatonic" : mode), 0), "the lead's scale of " + mode);
        }
        for (const Json& category : music.at("tags"))
            for (const Json& tag : category.at("tags")) {
                const std::string name = tag;
                btg::detail::Params want;
                bool known = true;
                if (music.at("tagPlayEffects").contains(name))
                    for (const auto& [field, delta] : music.at("tagPlayEffects").at(name).items()) {
                        double* number = field == "drive" ? &want.drive : field == "swing" ? &want.swing : field == "syncopation" ? &want.syncopation : field == "bassLow" ? &want.bassLow
                                       : field == "bassMovement" ? &want.bassMovement : field == "padWidth" ? &want.padWidth : field == "shuffle" ? &want.shuffle : nullptr;
                        if (number) *number += delta.get<double>();
                        else if (field == "arp") want.arp = delta.get<bool>();
                        else if (field == "buildUp") want.buildUp = delta.get<std::string>();
                        else known = false;
                    }
                for (double* number : { &want.drive, &want.swing, &want.syncopation, &want.bassLow, &want.bassMovement, &want.padWidth, &want.shuffle }) *number = btg::detail::clamp(*number, 0.0, 1.0);
                const btg::detail::Params got = ownTags({ name });
                check(known && got.drive == want.drive && got.swing == want.swing && got.syncopation == want.syncopation && got.bassLow == want.bassLow && got.bassMovement == want.bassMovement
                          && got.padWidth == want.padWidth && got.shuffle == want.shuffle && got.arp == want.arp && got.buildUp == want.buildUp, "the effect of the tag " + name + " on the playing");
            }
    } catch (const std::exception& error) { std::printf("FAIL: the check of the generator's tables threw: %s\n", error.what()); ++generatorWrong; }
    std::printf("generator tables: %d of %d checks wrong (the generator's own chord intervals, bass tones, meters, default grooves, modes, lead scales and tag effects against music.json)\n",
                generatorWrong, generatorChecks);
    // Progression blocks: a progression's number (7.3.1.2) is places in these lists, shared between users, so they may only grow at their end. blocks-order.json (one folder above
    // the frozen files) holds the name and a checksum of every entry as it was; orderProblems (above) says what differs, and the cases below try it on changed copies.
    int blocksOrderWrong = 0, blocksOrderChecks = 0;
    try {
        const Json& music = musicTable();
        std::ifstream orderFile(std::filesystem::path(argv[1]) / ".." / "blocks-order.json");
        if (!orderFile) throw std::runtime_error("no blocks-order.json above " + std::string(argv[1]));
        const Json frozen = Json::parse(std::string(std::istreambuf_iterator<char>(orderFile), std::istreambuf_iterator<char>()));
        // each case: the real data, or a copy of it (or of the frozen file) changed in memory, never written; `findings` are the texts orderProblems gives
        const auto check = [&](bool ok, const std::string& what, const std::vector<std::string>& findings) {
            ++blocksOrderChecks;
            if (ok) return;
            ++blocksOrderWrong;
            std::printf("FAIL: blocks order: %s\n", what.c_str());
            for (const std::string& finding : findings) std::printf("      %s\n", finding.c_str());
        };
        const auto mentions = [](const std::vector<std::string>& findings, std::initializer_list<std::string> parts) {
            for (const std::string& finding : findings) {
                bool all = true;
                for (const std::string& part : parts) all = all && finding.find(part) != std::string::npos;
                if (all) return true;
            }
            return false;
        };
        const auto inData = [&](const std::function<void(Json&)>& change) { Json copy = music; change(copy); return orderProblems(frozen, copy); };
        const auto inFrozen = [&](const std::function<void(Json&)>& change) { Json copy = frozen; change(copy); return orderProblems(copy, music); };
        // the real files: nothing to report (an entry that is not frozen comes with the line to add)
        const std::vector<std::string> real = orderProblems(frozen, music);
        check(real.empty(), "the frozen file and the data differ", real);
        // a pattern appended to the data, not to the frozen file: the list, the place and the line to add
        const Json appended = { { "name", "appended" }, { "degrees", { 0, 1, 2, 3 } } };
        std::string appendedSum = fnv32(appended.dump());
        const auto appendedProblems = inData([&](Json& m) { m.at("progressions").at("minor").push_back(appended); });
        const std::string appendedPlace = "place " + std::to_string(musicTable().at("progressions").at("minor").size() + 1); // after the last of the data's list
        check(mentions(appendedProblems, { "progressions of minor", appendedPlace, "{ \"name\": \"appended\", \"sum\": \"" + appendedSum + "\" }" }), "a pattern that is not frozen is not named with its place and the line to add", appendedProblems);
        // the same with a block: the line for a layout
        const auto appendedLayout = inData([&](Json& m) { m.at("blocks").at("layouts").push_back({ { "id", "appended" }, { "steps", 4 }, { "bars", { { 0 } } } }); });
        check(mentions(appendedLayout, { "layouts", "place 9", "{ \"name\": \"appended\", \"sum\": \"" }), "a layout that is not frozen is not named with its place and the line to add", appendedLayout);
        // one frozen entry more than the data has
        const auto frozenMore = inFrozen([&](Json& f) { f.at("progressions").at("major").push_back({ { "name", "never there" }, { "sum", "00000000" } }); });
        check(mentions(frozenMore, { "progressions of major", "never there", "restore the entry", "never edited" }), "a frozen entry that the data lacks goes unnoticed or does not say to restore it", frozenMore);
        // two patterns swapped in the data
        const auto swapped = inData([&](Json& m) { std::swap(m.at("progressions").at("minor")[0], m.at("progressions").at("minor")[1]); });
        check(mentions(swapped, { "progressions of minor", "place 1", "restore the entry", "never edited" }) && mentions(swapped, { "progressions of minor", "place 2", "restore the entry", "never edited" }), "two patterns swapped go unnoticed or do not say to restore them", swapped);
        // degrees of a pattern changed: the sum, and the text says to restore the entry and gives no sum to paste; only its styles changed: nothing
        const auto degrees = inData([&](Json& m) { m.at("progressions").at("minor")[1].at("degrees")[0] = 3; });
        check(mentions(degrees, { "progressions of minor", "place 2", "sum", "restore the entry", "never edited" }) && !mentions(degrees, { "add to blocks-order.json" }), "changed degrees of a pattern go unnoticed or the text does not say to restore the entry", degrees);
        const auto weights = inData([&](Json& m) { m.at("progressions").at("minor")[1].at("styles").at("dreamy") = 7; m.at("progressions").at("minor")[0]["styles"] = { { "*", 2 } }; });
        check(weights.empty(), "a change of a pattern's styles is reported", weights);
        const auto layoutField = inData([&](Json& m) { m.at("blocks").at("layouts")[0].at("steps") = 5; });
        check(mentions(layoutField, { "layouts", "place 1", "sum", "never edited" }),"a changed field of a layout goes unnoticed", layoutField);
        const auto endingField = inData([&](Json& m) { m.at("blocks").at("endings")[4].at("last")[0].at("degree") = 1; });
        check(mentions(endingField, { "endings", "place 5", "sum", "never edited" }),"a changed field of an ending goes unnoticed", endingField);
        const auto spiceField = inData([&](Json& m) { m.at("blocks").at("spices")[0].at("to") = "sus4"; });
        check(mentions(spiceField, { "spices", "place 1", "sum", "never edited" }),"a changed field of a spice goes unnoticed", spiceField);
        const auto blockWeights = inData([&](Json& m) { m.at("blocks").at("layouts")[0].at("styles").at("blues") = 0.5; });
        check(blockWeights.empty(), "a change of a block's styles is reported", blockWeights);
        // a style that music.styles does not know, in a pattern and in a block; "*" is allowed
        const auto patternStyle = inData([&](Json& m) { m.at("progressions").at("minor")[1].at("styles")["nonesuch"] = 1; });
        check(mentions(patternStyle, { "progressions of minor", "nonesuch" }), "an unknown style in a pattern goes unnoticed", patternStyle);
        const auto blockStyle = inData([&](Json& m) { m.at("blocks").at("spices")[0].at("styles")["nonesuch"] = 1; });
        check(mentions(blockStyle, { "spices", "nonesuch" }), "an unknown style in a block goes unnoticed", blockStyle);
        const auto starStyle = inData([&](Json& m) { m.at("blocks").at("spices")[0].at("styles")["*"] = 0; });
        check(starStyle.empty(), "the style \"*\" is reported", starStyle);
        // a mode of progressions that music.modes does not know, and a mode of music.modes without a list
        const auto strangeMode = inData([&](Json& m) { m.at("progressions")["nonesuch"] = Json::array(); });
        check(mentions(strangeMode, { "nonesuch", "modes" }), "a list for a mode that music.modes lacks goes unnoticed", strangeMode);
        const auto missingMode = inData([&](Json& m) { m.at("progressions").erase("lydian"); });
        check(mentions(missingMode, { "lydian", "no list" }), "a mode without a list goes unnoticed", missingMode);
        // a spice of a kind the core does not know
        const auto strangeKind = inData([&](Json& m) { m.at("blocks").at("spices")[0].at("kind") = "nonesuch"; });
        check(mentions(strangeKind, { "spices", "kind", "nonesuch" }), "a spice of a kind that the core does not know goes unnoticed", strangeKind);
        // a mode that music.modes does not know, named inside an entry: an ending's byMode, a spice's modes (a typo would leave the block out in silence)
        const auto endingMode = inData([&](Json& m) { m.at("blocks").at("endings")[0].at("byMode")["nonesuch"] = m.at("blocks").at("endings")[0].at("byMode").at("minor"); });
        check(mentions(endingMode, { "endings", "turnV", "mode", "nonesuch" }), "an unknown mode in an ending's byMode goes unnoticed", endingMode);
        const auto spiceMode = inData([&](Json& m) { m.at("blocks").at("spices")[1].at("modes").push_back("nonesuch"); });
        check(mentions(spiceMode, { "spices", "majorSevenSix", "mode", "nonesuch" }), "an unknown mode in a spice's modes goes unnoticed", spiceMode);
        // a chord quality that music.chords does not know, named by a spice: to, quality, target, add.quality
        for (const auto& [place, field] : std::vector<std::pair<int, std::string>> { { 0, "to" }, { 2, "quality" }, { 2, "target" }, { 3, "add.quality" } }) {
            const auto strangeQuality = inData([&](Json& m) {
                Json& spice = m.at("blocks").at("spices")[static_cast<size_t>(place)];
                if (field == "add.quality") spice.at("add").at("quality") = "nonesuch"; else spice.at(field) = "nonesuch";
            });
            check(mentions(strangeQuality, { "spices", "quality", "nonesuch" }), "an unknown chord quality in a spice's " + field + " goes unnoticed", strangeQuality);
        }
        // the checksum: FNV-1a, 32 bits (the published test values)
        check(fnv32("") == "811c9dc5" && fnv32("a") == "e40c292c" && fnv32("foobar") == "bf9cf968", "fnv32 is not FNV-1a over 32 bits", {});
    } catch (const std::exception& error) { std::printf("FAIL: the check of the blocks' order threw: %s\n", error.what()); ++blocksOrderWrong; }
    std::printf("blocks order: %d of %d checks wrong (the lists of blocks-order.json are equal to the beginning of the data's lists entry by entry, name and checksum; a style, spice kind, mode or chord quality that is not known, also inside an entry, a mode without a list, and a list that is not frozen are named)\n",
                blocksOrderWrong, blocksOrderChecks);
    // The guided chord choice (docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, "Die Regeln", "Prüfung"): chordGuide against the cases of guide.json (one folder
    // above the frozen files, written from the annex by native/tools/guide-golden.mjs), then the values of the spec by hand.
    int guideWrong = 0, guideChecks = 0;
    size_t guideCases = 0;
    try {
        std::ifstream guideFile(std::filesystem::path(argv[1]) / ".." / "guide.json");
        if (!guideFile) throw std::runtime_error("no guide.json above " + std::string(argv[1]));
        const Json frozen = Json::parse(std::string(std::istreambuf_iterator<char>(guideFile), std::istreambuf_iterator<char>()));
        for (const Json& c : frozen.at("cases")) {
            const bool alone = c.at("before").is_null() && c.at("after").is_null();
            const std::string text = guideText(chordGuide(c.at("key"), c.at("before"), c.at("after"), c.at("loop").get<bool>(), Json(), Json()), alone);
            ++guideChecks;
            if (fnv32(text) != c.at("sum").get<std::string>() && ++guideWrong <= 3)
                std::printf("FAIL: guide: case %zu (%s) is not the annex's; node native/tools/guide-golden.mjs --show %zu gives its text, the core's is:\n%s\n", guideCases, c.dump().c_str(), guideCases, text.c_str());
            ++guideCases;
        }
        const auto check = [&](bool ok, const std::string& what, const std::string& got) {
            ++guideChecks;
            if (!ok) { ++guideWrong; std::printf("FAIL: guide: %s, got %s\n", what.c_str(), got.c_str()); }
        };
        check(guideCases == 3780, "guide.json does not hold 3780 cases", std::to_string(guideCases)); // a short or empty file would pass the loop above
        const auto chord = [](const char* root, const char* quality) { return Json::object({ { "root", root }, { "quality", quality } }); };
        const auto key = [](const char* root, const char* mode) { return Json::object({ { "root", root }, { "mode", mode } }); };
        const auto names = [](const Json& list) { std::string out; for (const Json& row : list) out += (out.empty() ? "" : " ") + row.at("name").get<std::string>(); return out; };
        const auto row = [](const Json& guide, const std::string& name) {
            for (const char* list : { "inKey", "outside" }) for (const Json& r : guide.at(list)) if (r.at("name") == name) return r;
            throw std::runtime_error("no row " + name);
        };
        const auto order = [&](const Json& guide, const std::string& inKey, const std::string& outside, const std::string& what) {
            check(names(guide.at("inKey")) == inKey && names(guide.at("outside")) == outside, what + ": the order is not " + inKey + " | " + outside, names(guide.at("inKey")) + " | " + names(guide.at("outside")));
        };
        const auto said = [&](const Json& reasons, const std::string& want, const std::string& what) { check(guideReasons(reasons, false) == want, what + " is not " + want, guideReasons(reasons, false)); };
        const Json am = key("A", "minor"), F = chord("F", "maj"), Am = chord("A", "min"), none;
        // A minor after F before Am, looping
        const Json afterF = chordGuide(am, F, Am, true, none, none);
        order(afterF, "E Em Am C G Dm F Bdim", "Bb D", "A minor after F");
        const std::pair<const char*, const char*> WORDS[] { { "E", "guide.word.tension" }, { "Em", "guide.word.tension+guide.word.soft" }, { "Am", "guide.word.home" },
            { "C", "guide.word.home+guide.word.brighter" }, { "G", "guide.word.move" }, { "Dm", "guide.word.move+guide.word.darker" }, { "F", "guide.word.stays" },
            { "Bdim", "guide.word.awkward" }, { "Bb", "guide.word.borrowed.flatTwo" }, { "D", "guide.word.borrowed.dorianSixth" } };
        for (const auto& [name, words] : WORDS) said(row(afterF, name).at("words"), words, std::string("the words of ") + name + " after F");
        check(guideParagraphs(row(afterF, "E").at("explain"), false) == "guide.step.stepDown(from=F,stay=guide.stay.none,to=E)/guide.borrowed.lead(name=E,third=G#,tonic=Am,tonicNote=A)/guide.next.loop(tail=guide.tail.resolves,to=Am)",
              "the explanation of E after F", guideParagraphs(row(afterF, "E").at("explain"), false));
        check(guideParagraphs(row(afterF, "C").at("explain"), false) == "guide.step.fifthUp(from=F,fromRoot=F,to=C,toRoot=C)/guide.role.relatedBrighter(name=C,tones=C E,tonic=Am)/guide.next.loop(tail=guide.tail.third,to=Am)",
              "the explanation of C after F", guideParagraphs(row(afterF, "C").at("explain"), false));
        // after Am before Am; after E; alone
        order(chordGuide(am, Am, Am, true, none, none), "Dm G E F Em C Bdim Am", "D Bb", "A minor after Am");
        const Json afterE = chordGuide(am, chord("E", "maj"), none, true, none, none);
        check(afterE.at("inKey")[0].at("name") == "Am", "Am is not first after E", names(afterE.at("inKey")));
        said(afterE.at("inKey")[0].at("words"), "guide.word.resolves", "the words of Am after E");
        said(afterE.at("inKey")[0].at("explain").back(), "guide.role.tonic(key=guide.keyName(mode=mode.minor,root=A),name=Am)+guide.role.resolved(from=E)", "the role of Am after E");
        const Json alone = chordGuide(am, none, none, true, none, none);
        order(alone, "Am C Dm E F G Em Bdim", "Bb D", "A minor alone");
        check(row(alone, "Am").at("explain").size() == 1, "Am alone has not one paragraph", row(alone, "Am").at("explain").dump());
        // C major after F before C, with its four from outside
        const Json major = chordGuide(key("C", "major"), F, chord("C", "maj"), true, none, none);
        order(major, "G Em C Am Dm F Bdim", "D Bb Ab Fm", "C major after F");
        said(row(major, "G").at("explain")[1], "guide.role.tension(name=G,tonic=C)+guide.role.pullLead(tone=B,tonicNote=C)", "the role of G in C major");
        said(row(major, "Fm").at("explain")[0], "guide.step.sameRoot(from=F,to=Fm)", "the step to Fm in C major");
        said(row(major, "Fm").at("explain")[1], "guide.borrowed.minorFour(fifth=G,name=Fm,third=Ab)", "the role of Fm in C major");
        // the marking step of the four modes
        const Json dorian = chordGuide(key("D", "dorian"), chord("D", "min"), none, true, none, none);
        check(dorian.at("inKey")[0].at("name") == "G", "G is not first in D dorian after Dm", names(dorian.at("inKey")));
        said(row(dorian, "G").at("words"), "guide.word.move+guide.word.typical(adj=guide.adj.dorian)", "the words of G in D dorian");
        said(row(dorian, "G").at("explain")[1], "guide.role.move(name=G,tonic=Dm)+guide.role.mark(mode=mode.dorian,tone=B)", "the role of G in D dorian");
        said(row(chordGuide(key("E", "phrygian"), chord("E", "min"), none, true, none, none), "F").at("explain")[1],
             "guide.role.tension(name=F,tonic=Em)+guide.role.pullRoot(tonicNote=E)+guide.role.markThis(mode=mode.phrygian)", "the role of F in E phrygian");
        said(row(chordGuide(key("F", "lydian"), F, none, true, none, none), "G").at("explain")[1], "guide.role.move(name=G,tonic=F)+guide.role.mark(mode=mode.lydian,tone=B)", "the role of G in F lydian");
        said(row(chordGuide(key("G", "mixolydian"), chord("G", "maj"), none, true, none, none), "F").at("explain")[1],
             "guide.role.move(name=F,tonic=G)+guide.role.mark(mode=mode.mixolydian,tone=F)", "the role of F in G mixolydian");
        // a neighbour with a kind counts as its base; one the key does not know as "move" from outside, named as it is
        const Json afterFmaj7 = chordGuide(am, chord("F", "maj7"), Am, true, none, none);
        order(afterFmaj7, "E Em Am C G Dm F Bdim", "Bb D", "A minor after Fmaj7");
        said(row(afterFmaj7, "E").at("explain")[0], "guide.step.stepDown(from=Fmaj7,stay=guide.stay.none,to=E)", "the step from Fmaj7 to E");
        const Json afterA7 = chordGuide(am, chord("A", "dom7"), none, true, none, none);
        order(afterA7, "Dm C E G Em F Am Bdim", "Bb D", "A minor after A7");
        said(row(afterA7, "Dm").at("explain")[0], "guide.step.fifthDown(from=A7,fromRoot=A,to=Dm,toRoot=D)", "the step from A7 to Dm");
        said(row(afterA7, "Am").at("explain")[0], "guide.step.sameRoot(from=A7,to=Am)", "the step from A7 to Am");
        // the kinds in A minor: which, the tones outside the scale, their reasons
        const auto kinds = [](const Json& r) { std::string out; for (const Json& k : r.at("kinds")) out += (out.empty() ? "" : " ") + k.at("quality").get<std::string>(); return out; };
        const auto kind = [](const Json& r, const std::string& quality) {
            for (const Json& k : r.at("kinds")) if (k.at("quality") == quality) return k;
            throw std::runtime_error("no kind " + quality + " on " + r.at("name").get<std::string>());
        };
        const auto outsideOf = [](const Json& k) { std::string out; for (const Json& t : k.at("outside")) out += (out.empty() ? "" : " ") + t.get<std::string>(); return out; };
        const Json& E = row(alone, "E");
        check(kinds(E) == "maj aug sus2 sus4 power dom7 maj7 maj6 add9 dom9 maj9", "the kinds of E", kinds(E));
        std::string eOutside;
        for (const Json& k : E.at("kinds")) eOutside += k.at("quality").get<std::string>() + "[" + outsideOf(k) + "] ";
        check(eOutside == "maj[] aug[] sus2[F#] sus4[] power[] dom7[] maj7[D#] maj6[C#] add9[F#] dom9[F#] maj9[D# F#] ", "the tones of E's kinds outside the scale", eOutside);
        const Json e7 = kind(E, "dom7");
        check(e7.at("name") == "E7" && e7.at("tones") == Json::array({ "E", "G#", "B", "D" }), "E7's name and tones", e7.dump());
        said(e7.at("explain")[0], "guide.kind.head(kind=chord.dom7,name=E7,tones=E G# B D)+guide.sound.dom7", "the head of E7");
        said(e7.at("explain")[1], "guide.fits.same(chord=E)", "the second paragraph of E7");
        said(e7.at("explain")[2], "guide.fits.dominant(tonic=Am)", "the third paragraph of E7");
        check(outsideOf(kind(row(alone, "F"), "dom7")) == "Eb", "F7's tone outside the scale", outsideOf(kind(row(alone, "F"), "dom7")));
        said(kind(row(alone, "F"), "maj7").at("explain")[1], "guide.fits.all", "the second paragraph of Fmaj7");
        check(outsideOf(kind(row(alone, "Am"), "min6")) == "F#", "Am6's tone outside the scale", outsideOf(kind(row(alone, "Am"), "min6")));
        check(outsideOf(kind(row(alone, "Bdim"), "power")) == "F#", "B5's tone outside the scale", outsideOf(kind(row(alone, "Bdim"), "power")));
        for (const char* list : { "inKey", "outside" })
            for (const Json& r : alone.at(list))
                for (const Json& k : r.at("kinds"))
                    said(k.at("explain")[0], "guide.kind.head(kind=chord." + k.at("quality").get<std::string>() + ",name=" + k.at("name").get<std::string>() + ",tones=" + [&] {
                        std::string t; for (const Json& n : k.at("tones")) t += (t.empty() ? "" : " ") + n.get<std::string>(); return t; }() + ")+guide.sound." + k.at("quality").get<std::string>(),
                         "the head of " + k.at("name").get<std::string>());
        // colour: the kind the song's chord colour gives the base; none without a colour
        const Json sevenths = chordGuide(am, none, none, true, Json("sevenths"), none);
        const auto coloured = [](const Json& r) { std::string out; for (const Json& k : r.at("kinds")) if (k.at("colour").get<bool>()) out += (out.empty() ? "" : " ") + k.at("quality").get<std::string>(); return out; };
        for (const auto& [name, quality] : std::vector<std::pair<std::string, std::string>> { { "E", "dom7" }, { "F", "maj7" }, { "Am", "min7" }, { "Bdim", "m7b5" } })
            check(coloured(row(sevenths, name)) == quality, "the coloured kind of " + name + " with sevenths is not " + quality, coloured(row(sevenths, name)));
        std::string anyColour;
        for (const char* list : { "inKey", "outside" }) for (const Json& r : alone.at(list)) anyColour += coloured(r);
        check(anyColour.empty(), "a kind is coloured without a colour", anyColour);
        // here and current
        const auto here = [](const Json& guide) { std::string out; for (const char* list : { "inKey", "outside" }) for (const Json& r : guide.at(list)) if (r.at("here").get<bool>()) out += r.at("name").get<std::string>(); return out; };
        const Json atFmaj7 = chordGuide(am, Am, Am, true, none, chord("F", "maj7"));
        check(here(atFmaj7) == "F" && atFmaj7.at("current").is_null(), "the current Fmaj7 is not here at F, or comes as a row of its own", here(atFmaj7) + " " + atFmaj7.at("current").dump());
        const Json atA7 = chordGuide(am, Am, Am, true, none, chord("A", "dom7"));
        const Json unknown = Json::parse(R"({ "root": "A", "base": "maj", "name": "A7", "degree": "I", "group": "outside", "words": [{ "key": "guide.word.unknown" }],
            "explain": [[{ "key": "guide.role.unknown", "params": { "name": "A7" } }]], "here": true, "kinds": [] })");
        check(atA7.at("current") == unknown && here(atA7).empty(), "the current A7 is not the row of a chord the rules do not know, or another row is here", atA7.at("current").dump() + " " + here(atA7));
        // a root or tone outside the scale whose letter would need a double accidental (Bbb) or be Cb takes the key's spelling: Db major's bVI, bVII and iv's third
        const Json flat = chordGuide(key("Db", "major"), none, none, true, none, none);
        order(flat, "Db Ebm Fm Gb Ab Bbm Cdim", "Eb Gbm A B", "Db major alone");
        said(row(flat, "Gbm").at("explain")[0], "guide.borrowed.minorFour(fifth=Ab,name=Gbm,third=A)", "the role of Gbm in Db major");
        // chords are compared by pitch class and base, not by name: a block's A# is the list's Bb
        const Json atASharp = chordGuide(am, Am, Am, true, none, chord("A#", "maj"));
        check(here(atASharp) == "Bb" && atASharp.at("current").is_null(), "the current A# is not here at Bb, or comes as a row of its own", here(atASharp) + " " + atASharp.at("current").dump());
        // guideOffers in A minor
        for (const Json& yes : { chord("E", "dom7"), chord("E", "min7"), chord("D", "maj"), chord("B", "power"), chord("Bb", "maj"), chord("A#", "maj") })
            check(guideOffers(am, yes), "guideOffers does not offer " + yes.dump(), "false");
        for (const Json& no : { chord("A", "dom7"), chord("F", "min"), chord("F", "min7"), chord("E", "nonesuch"), chord("H", "maj"), Json() })
            check(!guideOffers(am, no), "guideOffers offers " + no.dump(), "true");
    } catch (const std::exception& error) { std::printf("FAIL: the check of the guide threw: %s\n", error.what()); ++guideWrong; }
    std::printf("guide: %d of %d checks wrong (%zu frozen cases of guide.json: chordGuide's canonical text against the annex's; the values of the spec by hand)\n", guideWrong, guideChecks, guideCases);
    // guide session (docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, sections 2 and 3, "Prüfung", "Aktionen"): Session::chordGuide for a place of a
    // progression (its neighbours, the loop, the chord at the place, the colour) and the actions replaceChord, removeChord with a half and addChord over guideOffers.
    // Each check starts from a fresh session and start { variant: 5 } (A minor) with one progression. made() builds the chords it names by actions: the start's bars
    // removed down to one (removeChord at 0), the chords added (addChord; "+" before a chord: with half, into the last bar's second half), then the start's bar removed.
    int guideSessionWrong = 0, guideSessionChecks = 0, previewWrong = 0, previewChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what, const std::string& got) {
            ++guideSessionChecks;
            if (!ok) { ++guideSessionWrong; std::printf("FAIL: guide session: %s, got %s\n", what.c_str(), got.c_str()); }
        };
        struct Run { SequenceStorage storage; btg::Session session { storage }; };
        const auto act = [](Run& r, const Json& a) { return r.session.apply(a.dump()); };
        const auto state = [](const Run& r) { return Json::parse(r.session.state()); };
        const auto bars = [](const Run& r) { return Json::parse(r.session.track()).at("bars"); };
        const auto flagged = [](const btg::Session::Change& c) { return c.events || c.sound || c.voices || c.tempo || c.mix || c.restart || c.inPlace || c.profiles; };
        const auto barNames = [&](const Run& r) { // "Am | F G | C": a split bar with both its chords
            std::string out;
            for (const Json& b : bars(r))
                out += (out.empty() ? "" : " | ") + chordName(b.at("chord")).get<std::string>() + (b.contains("change") ? " " + chordName(b.at("change").at("chord")).get<std::string>() : "");
            return out;
        };
        const auto removeFirst = [&](Run& r, size_t keep) { while (bars(r).size() > keep) act(r, { { "action", "removeChord" }, { "index", 0 } }); };
        // "Am", "F", "E7", "+G" ...: root and quality
        const auto chordOf = [](std::string name) {
            const bool split = name.at(0) == '+';
            if (split) name.erase(0, 1);
            const size_t rootLength = name.size() > 1 && (name[1] == '#' || name[1] == 'b') ? 2 : 1;
            const std::string rest = name.substr(rootLength);
            return std::make_pair(Json::object({ { "root", name.substr(0, rootLength) }, { "quality", rest.empty() ? "maj" : rest == "m" ? "min" : rest == "7" ? "dom7" : rest } }), split);
        };
        const auto made = [&](const std::vector<std::string>& chords) {
            auto r = std::make_unique<Run>();
            r->session.apply(R"({"action":"start","variant":5})");
            r->session.apply(R"({"action":"setProgressionCount","count":1})");
            removeFirst(*r, 1);
            size_t whole = 1; // the start's bar
            for (const std::string& name : chords) {
                const auto [chord, split] = chordOf(name);
                Json a = { { "action", "addChord" }, { "root", chord.at("root") }, { "quality", chord.at("quality") } };
                if (split) a["half"] = true;
                else ++whole;
                act(*r, a);
            }
            removeFirst(*r, whole - 1);
            return r;
        };
        const auto guide = [](const Run& r, const Json& request) { const std::string text = r.session.chordGuide(request.dump()); return text.empty() ? Json() : Json::parse(text); };
        const auto nameOrNull = [](const Json& g, const char* f) { return g.at(f).is_null() ? std::string("null") : g.at(f).get<std::string>(); };
        // the neighbours of a place: before, after and the loop, with `at` and `half` as the answer gives them
        const auto place = [&](const Run& r, const Json& request, const std::string& before, const std::string& after, bool loop, const std::string& what) {
            const Json g = guide(r, request);
            if (g.is_null()) { check(false, what + ": the answer is empty", "empty"); return g; }
            const Json at = request.contains("at") ? request.at("at") : Json(), half = request.contains("half") ? request.at("half") : Json();
            check(nameOrNull(g, "before") == before && nameOrNull(g, "after") == after && g.at("loop") == loop && g.at("at") == at && g.at("half") == half && g.at("progression") == 0,
                  what + ": not before " + before + ", after " + after + ", loop " + std::to_string(loop) + ", at " + at.dump() + ", half " + half.dump(),
                  "before " + nameOrNull(g, "before") + ", after " + nameOrNull(g, "after") + ", loop " + g.at("loop").dump() + ", at " + g.at("at").dump() + ", half " + g.at("half").dump()
                      + ", progression " + g.at("progression").dump());
            return g;
        };
        const auto here = [](const Json& g) { std::string out; for (const char* list : { "inKey", "outside" }) for (const Json& row : g.at(list)) if (row.at("here") == true) out += row.at("name").get<std::string>(); return out; };
        const auto names = [](const Json& list) { std::string out; for (const Json& row : list) out += (out.empty() ? "" : " ") + row.at("name").get<std::string>(); return out; };
        const auto empty = [&](const Run& r, const std::string& request, const std::string& what) { const std::string text = r.session.chordGuide(request); check(text.empty(), what + " is not refused", text.substr(0, 80)); };
        const Json noFlags = changeOf(btg::Session::Change {});
        // the neighbours in Am, F, C, G
        {
            auto r = made({ "Am", "F", "C", "G" });
            check(barNames(*r) == "Am | F | C | G", "the progression is not Am | F | C | G", barNames(*r));
            place(*r, Json::object(), "G", "Am", true, "{} (append)");
            check(here(place(*r, { { "at", 0 } }, "G", "F", false, "{at: 0}")) == "Am", "at 0 the row Am is not here", "");
            place(*r, { { "at", 3 } }, "C", "Am", true, "{at: 3}");
            const Json at0 = guide(*r, { { "at", 0 } });
            check(at0.at("current").is_null() && at0.at("inKey").size() == 8 && at0.at("outside").size() == 2, "at 0 the answer is not Task 1's lists", at0.at("current").dump());
            // after setChordColor sevenths the F is Fmaj7: its row is here, and of its kinds only maj7 has the colour
            act(*r, { { "action", "setChordColor" }, { "color", "sevenths" } });
            const Json at1 = guide(*r, { { "at", 1 } });
            std::string coloured;
            for (const char* list : { "inKey", "outside" }) for (const Json& row : at1.at(list)) if (row.at("name") == "F") for (const Json& k : row.at("kinds")) if (k.at("colour") == true) coloured += k.at("quality").get<std::string>() + " ";
            check(here(at1) == "F" && coloured == "maj7 ", "with sevenths at 1 the row F is not here with only maj7 coloured", here(at1) + ", coloured " + coloured);
            // not valid: no progression 5, no bar 99 or -1, half 2, a half at a bar that is not split, no JSON, a half without a place, addHalf at a place
            for (const char* request : { R"({"progression":5})", R"({"at":99})", R"({"at":-1})", R"({"at":0,"half":0})", R"({"at":0.5})", R"({"half":0})", R"({"at":0,"addHalf":true})", "no json", "[]" })
                empty(*r, request, request);
        }
        // a split bar: Am | F G | C
        {
            auto r = made({ "Am", "F", "+G", "C" });
            check(barNames(*r) == "Am | F G | C", "the progression is not Am | F G | C", barNames(*r));
            check(here(place(*r, { { "at", 1 }, { "half", 0 } }, "Am", "G", false, "{at: 1, half: 0}")) == "F", "at 1, half 0 the row F is not here", "");
            check(here(place(*r, { { "at", 1 }, { "half", 1 } }, "F", "C", false, "{at: 1, half: 1}")) == "G", "at 1, half 1 the row G is not here", "");
            place(*r, { { "at", 2 } }, "G", "Am", true, "{at: 2} after the split bar");
            empty(*r, R"({"at":1})", "{at: 1} without half at the split bar");
            empty(*r, R"({"at":1,"half":2})", "{at: 1, half: 2}");
            // addHalf: before is the last bar's chord; not with a split last bar, nor in 3/4 (no half)
            place(*r, { { "addHalf", true } }, "C", "Am", true, "{addHalf: true}");
            place(*r, { { "addHalf", false } }, "C", "Am", true, "{addHalf: false}");
            act(*r, { { "action", "addChord" }, { "root", "E" }, { "quality", "maj" }, { "half", true } });
            check(barNames(*r) == "Am | F G | C E", "the last bar is not split into C E", barNames(*r));
            place(*r, Json::object(), "E", "Am", true, "{} after a split last bar");
            place(*r, { { "at", 2 }, { "half", 1 } }, "C", "Am", true, "{at: 2, half: 1} at the last bar");
            empty(*r, R"({"addHalf":true})", "{addHalf: true} with a split last bar");
            auto waltz = made({ "Am", "F", "C", "G" });
            act(*waltz, { { "action", "setMeter" }, { "meter", "3/4" } });
            empty(*waltz, R"({"addHalf":true})", "{addHalf: true} in 3/4");
        }
        // one chord: no neighbours, the list in the order of the rules without a chord before
        {
            auto r = made({ "Am" });
            const Json g = place(*r, { { "at", 0 } }, "null", "null", false, "{at: 0} at the only chord");
            check(names(g.at("inKey")) == "Am C Dm E F G Em Bdim" && here(g) == "Am", "the list at the only chord is not Am C Dm E F G Em Bdim with Am here", names(g.at("inKey")) + ", here " + here(g));
            place(*r, Json::object(), "Am", "Am", true, "{} at the only chord");
        }
        // replaceChord: the bar keeps its beats, the chords are held, the progression shows "*"; the same chord again changes nothing
        {
            auto r = made({ "Am", "F", "C", "G" });
            act(*r, { { "action", "toggleHold" }, { "field", "chords" } });
            check(state(*r).at("progressions").at(0).at("held").at("chords") == false, "the chords are still held", "");
            const btg::Session::Change c = act(*r, { { "action", "replaceChord" }, { "index", 1 }, { "root", "E" }, { "quality", "dom7" } });
            btg::Session::Change restart;
            restart.restart = restart.inPlace = true;
            const Json code = Json::parse(r->session.derived()).at("code").at("progressions").at(0);
            check(barNames(*r) == "Am | E7 | C | G" && bars(*r).at(1).at("beats") == 4 && state(*r).at("progressions").at(0).at("held").at("chords") == true && code.at("text") == "*"
                      && changeOf(c) == changeOf(restart),
                  "replaceChord 1 E7: not Am | E7 | C | G of 4 beats, held, \"*\", restart in place", barNames(*r) + ", held " + state(*r).at("progressions").at(0).at("held").dump() + ", text "
                      + code.at("text").dump() + ", flags " + changeOf(c).dump());
            const std::string before = r->session.state(), track = r->session.track();
            const btg::Session::Change again = act(*r, { { "action", "replaceChord" }, { "index", 1 }, { "root", "E" }, { "quality", "dom7" } });
            check(changeOf(again) == noFlags && r->session.state() == before && r->session.track() == track, "replaceChord with the chord that stands there changes something", changeOf(again).dump());
            // from outside the key: taken; a chord the rules do not know: refused
            act(*r, { { "action", "replaceChord" }, { "index", 2 }, { "root", "D" }, { "quality", "maj" } });
            check(barNames(*r) == "Am | E7 | D | G", "replaceChord 2 D (from outside) is not taken", barNames(*r));
            const std::string known = r->session.state();
            const btg::Session::Change refused = act(*r, { { "action", "replaceChord" }, { "index", 2 }, { "root", "A" }, { "quality", "dom7" } });
            check(!flagged(refused) && r->session.state() == known, "replaceChord 2 A7 (no candidate) is taken", barNames(*r));
            // not valid: no bar 4 or -1, no progression 1, a half at a bar that is not split, no root, a quality not in the register
            for (const Json& a : { Json({ { "index", 4 } }), Json({ { "index", -1 } }), Json({ { "index", 0 }, { "progression", 1 } }), Json({ { "index", 0 }, { "half", 0 } }),
                                   Json({ { "index", 0 }, { "root", nullptr } }), Json({ { "index", 0 }, { "quality", "nonesuch" } }) }) {
                Json full = { { "action", "replaceChord" }, { "root", "C" }, { "quality", "maj" } };
                for (auto it = a.begin(); it != a.end(); ++it) full[it.key()] = it.value();
                check(!flagged(act(*r, full)) && r->session.state() == known, full.dump() + " is not refused", barNames(*r));
            }
        }
        // a chord the rules do not know at the place: code 1.0.0.3 in A minor (pattern i-i-iv-V, spice secondaryDominant) puts A7 into the second half of the Am before Dm.
        // replaceChord with that A7 there is valid and changes nothing; chordGuide there gives it as `current` with `here`
        {
            auto r = made({ "Am" });
            act(*r, { { "action", "setProgressionCode" }, { "code", { 1, 0, 0, 3 } } });
            const Json list = bars(*r);
            size_t at = list.size();
            for (size_t i = 0; i < list.size() && at == list.size(); ++i)
                if (list[i].contains("change") && chordName(list[i].at("change").at("chord")) == "A7" && chordName(list[(i + 1) % list.size()].at("chord")).get<std::string>().rfind("Dm", 0) == 0) at = i;
            check(at < list.size(), "code 1.0.0.3 has no A7 before Dm", barNames(*r));
            if (at < list.size()) {
                const std::string before = r->session.state(), track = r->session.track();
                const btg::Session::Change c = act(*r, { { "action", "replaceChord" }, { "index", at }, { "half", 1 }, { "root", "A" }, { "quality", "dom7" } });
                check(!flagged(c) && r->session.state() == before && r->session.track() == track, "replaceChord with the A7 that stands there changes something", changeOf(c).dump());
                const Json g = guide(*r, { { "at", at }, { "half", 1 } });
                check(!g.is_null() && g.at("current").is_object() && g.at("current").at("name") == "A7" && g.at("current").at("here") == true && here(g).empty(),
                      "at the A7 the answer has no current A7 with here", g.is_null() ? "empty" : g.at("current").dump());
                act(*r, { { "action", "replaceChord" }, { "index", at }, { "half", 1 }, { "root", "E" }, { "quality", "dom7" } });
                const btg::Session::Change back = act(*r, { { "action", "replaceChord" }, { "index", at }, { "half", 1 }, { "root", "A" }, { "quality", "dom7" } });
                check(!flagged(back), "the A7 replaced comes back by hand", barNames(*r));
            }
        }
        // replaceChord at a split bar: the half named, the other stays; without half refused, a half at a bar that is not split refused
        {
            auto r = made({ "Am", "F", "+G", "C" });
            act(*r, { { "action", "replaceChord" }, { "index", 1 }, { "half", 1 }, { "root", "E" }, { "quality", "maj" } });
            check(barNames(*r) == "Am | F E | C", "replaceChord 1 half 1 E is not Am | F E | C", barNames(*r));
            act(*r, { { "action", "replaceChord" }, { "index", 1 }, { "half", 0 }, { "root", "D" }, { "quality", "min" } });
            check(barNames(*r) == "Am | Dm E | C" && bars(*r).at(1).at("change").at("at") == 2, "replaceChord 1 half 0 Dm is not Am | Dm E | C with the change at 2", barNames(*r));
            const std::string known = r->session.state();
            for (const char* a : { R"({"action":"replaceChord","index":1,"root":"C","quality":"maj"})", R"({"action":"replaceChord","index":0,"half":0,"root":"C","quality":"maj"})",
                                   R"({"action":"replaceChord","index":1,"half":2,"root":"C","quality":"maj"})" })
                check(!flagged(r->session.apply(a)) && r->session.state() == known, std::string(a) + " is not refused", barNames(*r));
        }
        // removeChord with a half: that half goes, the other fills the bar; without one as before (the second goes); at the only bar, split, each half alone
        {
            for (const auto& [half, want] : std::vector<std::pair<Json, std::string>> { { 0, "Am | G | C" }, { 1, "Am | F | C" }, { Json(), "Am | F | C" } }) {
                auto r = made({ "Am", "F", "+G", "C" });
                Json a = { { "action", "removeChord" }, { "index", 1 } };
                if (!half.is_null()) a["half"] = half;
                act(*r, a);
                check(barNames(*r) == want && !bars(*r).at(1).contains("change") && state(*r).at("progressions").at(0).at("held").at("chords") == true, "removeChord 1 half " + half.dump() + " is not " + want, barNames(*r));
            }
            for (const auto& [half, want] : std::vector<std::pair<int, std::string>> { { 0, "F" }, { 1, "Am" } }) {
                auto r = made({ "Am", "+F" });
                act(*r, { { "action", "removeChord" }, { "index", 0 }, { "half", half } });
                check(barNames(*r) == want, "removeChord 0 half " + std::to_string(half) + " at the only bar Am F is not " + want, barNames(*r));
                const std::string known = r->session.state();
                check(!flagged(act(*r, { { "action", "removeChord" }, { "index", 0 } })) && r->session.state() == known, "the only chord left is removed", barNames(*r));
            }
            auto r = made({ "Am", "F", "+G", "C" });
            const std::string known = r->session.state();
            for (const char* a : { R"({"action":"removeChord","index":0,"half":0})", R"({"action":"removeChord","index":1,"half":2})", R"({"action":"removeChord","index":1,"half":true})" })
                check(!flagged(r->session.apply(a)) && r->session.state() == known, std::string(a) + " is not refused", barNames(*r));
        }
        // addChord takes every candidate of the rules with its kinds, also from outside the key (D in A minor, which chordOptions does not offer); not A7
        {
            auto r = made({ "Am" });
            act(*r, { { "action", "addChord" }, { "root", "D" }, { "quality", "maj" } });
            check(barNames(*r) == "Am | D", "addChord D is not taken", barNames(*r));
            const std::string known = r->session.state();
            check(!flagged(act(*r, { { "action", "addChord" }, { "root", "A" }, { "quality", "dom7" } })) && r->session.state() == known, "addChord A7 is taken", barNames(*r));
        }
        // the second progression (B, behind A in track.bars): chordGuide to append and at a place (also a half), replaceChord and removeChord with a half on B; asking
        // changes nothing, and A stays as it is
        {
            Run r;
            r.session.apply(R"({"action":"start","variant":5})");
            act(r, { { "action", "setProgressionCount" }, { "count", 2 } });
            const auto spanOf = [&](size_t i) {
                const Json t = state(r).at("track");
                const Json& p = t.at("progressions").at(i);
                return Json(std::vector<Json>(t.at("bars").begin() + p.at("start").get<long>(), t.at("bars").begin() + p.at("start").get<long>() + p.at("length").get<long>()));
            };
            const auto namesB = [&] {
                std::string out;
                for (const Json& b : spanOf(1))
                    out += (out.empty() ? "" : " | ") + chordName(b.at("chord")).get<std::string>() + (b.contains("change") ? " " + chordName(b.at("change").at("chord")).get<std::string>() : "");
                return out;
            };
            // B made by actions: down to one whole bar, Am, then F, G into F's second half, C
            for (int step = 0; step < 64 && !(spanOf(1).size() == 1 && !spanOf(1).at(0).contains("change")); ++step) act(r, { { "action", "removeChord" }, { "progression", 1 }, { "index", 0 } });
            act(r, { { "action", "replaceChord" }, { "progression", 1 }, { "index", 0 }, { "root", "A" }, { "quality", "min" } });
            act(r, { { "action", "addChord" }, { "progression", 1 }, { "root", "F" }, { "quality", "maj" } });
            act(r, { { "action", "addChord" }, { "progression", 1 }, { "root", "G" }, { "quality", "maj" }, { "half", true } });
            act(r, { { "action", "addChord" }, { "progression", 1 }, { "root", "C" }, { "quality", "maj" } });
            const Json A = spanOf(0);
            check(namesB() == "Am | F G | C" && state(r).at("track").at("progressions").at(1).at("start").get<long>() > 0, "B is not Am | F G | C behind A", namesB());
            const std::string known = r.session.state();
            const Json append = guide(r, { { "progression", 1 } }), half = guide(r, { { "progression", 1 }, { "at", 1 }, { "half", 1 } }), first = guide(r, { { "progression", 1 }, { "at", 0 } });
            check(!append.is_null() && append.at("progression") == 1 && nameOrNull(append, "before") == "C" && nameOrNull(append, "after") == "Am" && append.at("loop") == true && here(append).empty(),
                  "B {} (append): not before C, after Am, looping", append.is_null() ? "empty" : append.dump().substr(0, 200));
            check(!half.is_null() && half.at("progression") == 1 && half.at("at") == 1 && half.at("half") == 1 && here(half) == "G" && nameOrNull(half, "before") == "F" && nameOrNull(half, "after") == "C",
                  "B {at: 1, half: 1}: not G here between F and C", half.is_null() ? "empty" : half.dump().substr(0, 200));
            check(!first.is_null() && first.at("progression") == 1 && here(first) == "Am", "B {at: 0}: the row Am is not here", first.is_null() ? "empty" : first.dump().substr(0, 200));
            check(r.session.state() == known, "chordGuide on B changes the state", "");
            act(r, { { "action", "toggleHold" }, { "field", "chords" }, { "progression", 1 } });
            act(r, { { "action", "replaceChord" }, { "progression", 1 }, { "index", 2 }, { "root", "E" }, { "quality", "maj" } });
            check(namesB() == "Am | F G | E" && spanOf(0) == A && state(r).at("progressions").at(1).at("held").at("chords") == true, "replaceChord on B 2 E: not Am | F G | E, held, A as it was",
                  namesB() + ", held " + state(r).at("progressions").at(1).at("held").dump());
            act(r, { { "action", "removeChord" }, { "progression", 1 }, { "index", 1 }, { "half", 0 } });
            check(namesB() == "Am | G | E" && spanOf(0) == A, "removeChord on B 1 half 0: not Am | G | E, A as it was", namesB());
        }
        // preview track (design 2026-12-09-akkordauswahl, section 4, "Prüfung": Vorschau): Session::previewTrack per kind: its bars, its layers, `strum`, and the one part of its
        // form (a copy of the first part of the song's form that plays the progression and is a verse, chorus or bridge; else the type of the progression's letter; never a
        // transition or a crash). Asking changes nothing (state, track, profiles, the stored texts). Every preview track of the block is valid and builds, in each of the
        // nine styles, with a form and without. Sessions as above (made); the form's checks with three progressions, so that B and C lie behind A in track.bars.
        try {
            const auto pcheck = [&](bool ok, const std::string& what, const std::string& got) {
                ++previewChecks;
                if (!ok) { ++previewWrong; std::printf("FAIL: preview track: %s, got %s\n", what.c_str(), got.c_str()); }
            };
            const auto preview = [&](Run& r, const Json& request) { // null where the answer is empty
                const std::string before = r.session.state(), track = r.session.track(), profiles = r.session.profiles();
                const auto files = r.storage.files;
                const size_t writes = r.storage.log.size();
                const std::string text = r.session.previewTrack(request.dump());
                pcheck(r.session.state() == before && r.session.track() == track && r.session.profiles() == profiles && r.storage.files == files && r.storage.log.size() == writes,
                       request.dump() + " changes the session", "");
                return text.empty() ? Json() : Json::parse(text);
            };
            const auto namesOf = [&](const Json& t) {
                if (t.is_null()) return std::string("empty");
                std::string out;
                for (const Json& b : t.at("bars"))
                    out += (out.empty() ? "" : " | ") + chordName(b.at("chord")).get<std::string>() + (b.contains("change") ? " " + chordName(b.at("change").at("chord")).get<std::string>() : "");
                return out;
            };
            const auto onlyChords = [](const Json& t) {
                for (auto it = t.at("layers").begin(); it != t.at("layers").end(); ++it) if (it.value() != (it.key() == "chords")) return false;
                return t.at("layers").size() == 6;
            };
            const auto partOf = [](const Json& t) { return t.at("form").at("sections").size() == 1 ? t.at("form").at("sections").at(0) : Json(); };
            // the shape every preview has: the song's key, tempo and seed, no progressions, the length its bars, one part as long, without a transition or a crash
            const auto shaped = [&](const Run& r, const Json& t, const std::string& what) {
                const Json song = state(r).at("track"), part = partOf(t);
                pcheck(t.at("key") == song.at("key") && t.at("bpm") == song.at("bpm") && t.at("seed") == song.at("seed") && t.at("tags") == song.at("tags") && t.at("voices") == song.at("voices")
                           && !t.contains("progressions") && t.at("length") == t.at("bars").size() && part.is_object() && part.at("bars") == t.at("bars").size()
                           && part.at("transition") == "none" && part.at("crash") == false,
                       what + ": not the song's key, tempo, seed, tags and voices, no progressions, one part of its length without transition and crash", t.dump().substr(0, 400));
            };
            const auto empty = [&](Run& r, const Json& request) { const Json t = preview(r, request); pcheck(t.is_null(), request.dump() + " is not refused", namesOf(t)); };
            const Json E7 = { { "root", "E" }, { "quality", "dom7" } }, A7 = { { "root", "A" }, { "quality", "dom7" } };
            for (const bool withForm : { true, false }) {
                const std::string form = withForm ? " (with a form)" : " (without a form)";
                auto r = made({ "Am", "F", "C", "G" });
                if (!withForm) act(*r, { { "action", "setFormTemplate" }, { "template", "off" } });
                pcheck(withForm == state(*r).at("track").contains("form") && barNames(*r) == "Am | F | C | G", "the session is not Am | F | C | G" + form, barNames(*r));
                // one chord: the one asked for, else the one at the place; one bar, strum, the chords alone, a verse
                Json t = preview(*r, { { "kind", "chord" }, { "chord", E7 } });
                pcheck(namesOf(t) == "E7" && t.at("strum") == true && onlyChords(t) && t.at("length") == 1 && partOf(t).at("type") == "verse", "{kind: chord, chord: E7}" + form, t.dump().substr(0, 300));
                shaped(*r, t, "{kind: chord, chord: E7}" + form);
                t = preview(*r, { { "kind", "chord" }, { "at", 1 } });
                pcheck(namesOf(t) == "F" && t.at("strum") == true && onlyChords(t), "{kind: chord, at: 1}" + form, namesOf(t));
                // the progression with the band: the layers of the state (the pad switched off), no strum; with the chords: the chords alone
                act(*r, { { "action", "toggleMute" }, { "layer", "pad" } });
                t = preview(*r, { { "kind", "progression" }, { "band", true } });
                pcheck(namesOf(t) == "Am | F | C | G" && t.at("layers") == state(*r).at("track").at("layers") && t.at("layers").at("pad") == false && t.at("layers").at("chords") == true
                           && !t.contains("strum") && t.at("length") == 4,
                       "{kind: progression, band: true}" + form, namesOf(t) + ", layers " + t.at("layers").dump());
                shaped(*r, t, "{kind: progression, band: true}" + form);
                t = preview(*r, { { "kind", "progression" }, { "band", false } });
                pcheck(namesOf(t) == "Am | F | C | G" && onlyChords(t) && !t.contains("strum"), "{kind: progression, band: false}" + form, namesOf(t) + ", layers " + t.at("layers").dump());
                // the band without the chords in the song: the chord instrument plays all the same (design section 4)
                act(*r, { { "action", "toggleMute" }, { "layer", "chords" } });
                t = preview(*r, { { "kind", "progression" }, { "band", true } });
                pcheck(t.at("layers").at("chords") == true && t.at("layers").at("pad") == false && t.at("layers").at("drums") == state(*r).at("track").at("layers").at("drums"),
                       "{kind: progression, band: true} with the chords muted" + form, t.at("layers").dump());
                // a chord appended (beyond the limit too: only for listening), at its place, into the last bar's second half
                t = preview(*r, { { "kind", "progression" }, { "chord", E7 } });
                pcheck(namesOf(t) == "Am | F | C | G | E7" && t.at("length") == 5, "{kind: progression, chord: E7}" + form, namesOf(t));
                shaped(*r, t, "{kind: progression, chord: E7}" + form);
                t = preview(*r, { { "kind", "progression" }, { "chord", E7 }, { "at", 1 } });
                pcheck(namesOf(t) == "Am | E7 | C | G" && t.at("length") == 4, "{kind: progression, chord: E7, at: 1}" + form, namesOf(t));
                t = preview(*r, { { "kind", "progression" }, { "chord", E7 }, { "addHalf", true } });
                pcheck(namesOf(t) == "Am | F | C | G E7" && t.at("bars").at(3).at("change").at("at") == 2 && t.at("length") == 4, "{kind: progression, chord: E7, addHalf: true}" + form, namesOf(t));
                // not valid: no kind, a kind unknown, A7 (no candidate in A minor), a chord without place nor chord, the places chordGuide refuses
                for (const Json& request : { Json::object(), Json({ { "kind", "nonesuch" }, { "at", 0 } }), Json({ { "kind", "chord" }, { "chord", A7 } }),
                                             Json({ { "kind", "progression" }, { "chord", A7 }, { "at", 1 } }), Json({ { "kind", "chord" } }), Json({ { "kind", "chord" }, { "at", 99 } }),
                                             Json({ { "kind", "chord" }, { "at", 0 }, { "half", 0 } }), Json({ { "kind", "progression" }, { "progression", 1 } }),
                                             Json({ { "kind", "progression" }, { "half", 0 } }), Json({ { "kind", "progression" }, { "at", 0 }, { "addHalf", true } }),
                                             Json({ { "kind", "progression" }, { "band", "yes" } }), Json({ { "kind", "chord" }, { "chord", "E7" } }), Json::array() })
                    empty(*r, request);
                pcheck(r->session.previewTrack("no json").empty(), "no json is not refused", "");
            }
            {
                // a split bar: one half alone, a whole bar long, not split; the bar without its half is no place
                auto r = made({ "Am", "F", "+G", "C" });
                Json t = preview(*r, { { "kind", "chord" }, { "at", 1 }, { "half", 1 } });
                pcheck(namesOf(t) == "G" && !t.at("bars").at(0).contains("change") && t.at("bars").at(0).at("beats") == 4, "{kind: chord, at: 1, half: 1} at F G", namesOf(t));
                t = preview(*r, { { "kind", "progression" }, { "at", 1 }, { "half", 0 }, { "chord", E7 } });
                pcheck(namesOf(t) == "Am | E7 G | C", "{kind: progression, at: 1, half: 0, chord: E7} at F G", namesOf(t));
                empty(*r, { { "kind", "chord" }, { "at", 1 } });
                act(*r, { { "action", "addChord" }, { "root", "E" }, { "quality", "maj" }, { "half", true } });
                empty(*r, { { "kind", "progression" }, { "addHalf", true }, { "chord", E7 } }); // the last bar is split already
            }
            {
                // a chord the rules do not know may be heard where it stands: the A7 of code 1.0.0.3 (see above)
                auto r = made({ "Am" });
                act(*r, { { "action", "setProgressionCode" }, { "code", { 1, 0, 0, 3 } } });
                const Json list = bars(*r);
                size_t at = list.size();
                for (size_t i = 0; i < list.size() && at == list.size(); ++i) if (list[i].contains("change") && chordName(list[i].at("change").at("chord")) == "A7") at = i;
                pcheck(at < list.size(), "code 1.0.0.3 has no A7", barNames(*r));
                if (at < list.size()) {
                    pcheck(namesOf(preview(*r, { { "kind", "chord" }, { "at", at }, { "half", 1 }, { "chord", A7 } })) == "A7", "{kind: chord, chord: A7} where it stands is refused", "");
                    empty(*r, { { "kind", "chord" }, { "at", at }, { "half", 0 }, { "chord", A7 } });
                }
            }
            {
                // the form's one part: three progressions; the first chorus (B) with level, density and attack of its own
                auto r = std::make_unique<Run>();
                r->session.apply(R"({"action":"start","variant":5})");
                act(*r, { { "action", "setProgressionCount" }, { "count", 3 } });
                const auto sections = [&] { return state(*r).at("track").at("form").at("sections"); };
                const auto partAt = [&](size_t i, const Json& fields) {
                    act(*r, { { "action", "selectPart" }, { "index", i } });
                    for (auto it = fields.begin(); it != fields.end(); ++it) act(*r, { { "action", "editPart" }, { "field", it.key() }, { "value", it.value() } });
                };
                const auto progressionBars = [&](size_t i) { // the span of progression i in track.bars
                    const Json t = state(*r).at("track");
                    const Json& span = t.at("progressions").at(i);
                    return Json(std::vector<Json>(t.at("bars").begin() + span.at("start").get<long>(), t.at("bars").begin() + span.at("start").get<long>() + span.at("length").get<long>()));
                };
                size_t chorus = sections().size();
                for (size_t i = 0; i < sections().size() && chorus == sections().size(); ++i) if (sections().at(i).at("type") == "chorus") chorus = i;
                pcheck(chorus < sections().size() && state(*r).at("progressions").size() == 3, "the song of variant 5 has no chorus or not three progressions", sections().dump());
                if (chorus < sections().size()) {
                    partAt(chorus, { { "level", -6 }, { "density", 30 }, { "attack", "pick" } });
                    const Json song = state(*r).at("track");
                    pcheck(sections().at(chorus).at("progression") == 1, "the first chorus does not play B", sections().at(chorus).dump());
                    Json t = preview(*r, { { "kind", "progression" }, { "progression", 1 }, { "band", true } });
                    const Json part = partOf(t);
                    // every preview has the song's feel without pauses: a pause would leave a bar without the chord instrument
                    Json feel = song.at("form").at("feel");
                    feel["pauses"] = 0;
                    pcheck(part.at("type") == "chorus" && part.at("level") == -6 && part.at("density") == 0.3 && part.at("attack") == "pick" && t.at("bars") == progressionBars(1)
                               && t.at("form").at("feel") == feel,
                           "{progression: 1, band: true}: not the first chorus's type, level, density and attack, B's bars, the song's feel without pauses", t.dump().substr(0, 400));
                    shaped(*r, t, "{progression: 1, band: true}");
                    t = preview(*r, { { "kind", "progression" }, { "progression", 1 } });
                    pcheck(t.at("form").at("feel") == feel && partOf(t).at("type") == "chorus", "{progression: 1}: not the song's feel without pauses", t.at("form").dump());
                    // a place of B and of C, behind A in track.bars
                    t = preview(*r, { { "kind", "chord" }, { "progression", 1 }, { "at", 0 } });
                    pcheck(t.at("bars").at(0).at("chord") == progressionBars(1).at(0).at("chord"), "{kind: chord, progression: 1, at: 0} is not B's first chord", namesOf(t));
                    t = preview(*r, { { "kind", "progression" }, { "progression", 2 }, { "at", 0 }, { "chord", E7 } });
                    Json c = progressionBars(2);
                    c[0]["chord"] = E7;
                    pcheck(t.at("bars") == c, "{progression: 2, at: 0, chord: E7} is not C with E7 first", namesOf(t));
                }
                // the first part an intro: A's part is the first verse; no bridge in the song: C's part is a bridge without values of its own. The intro and the first verse
                // that plays A have levels of their own: the part must carry the verse's (not the intro's, and not the bare verse of the letter's type)
                partAt(0, { { "type", "intro" }, { "level", -9 } });
                for (size_t i = 0; i < sections().size(); ++i) if (sections().at(i).at("type") == "bridge") partAt(i, { { "type", "verse" } });
                size_t verse = sections().size();
                for (size_t i = 1; i < sections().size() && verse == sections().size(); ++i)
                    if (sections().at(i).at("type") == "verse" && (!sections().at(i).contains("progression") || sections().at(i).at("progression") == 0)) verse = i;
                pcheck(verse < sections().size(), "the song of variant 5 has no verse of A behind its first part", sections().dump());
                if (verse < sections().size()) partAt(verse, { { "level", -4 } });
                Json t = preview(*r, { { "kind", "progression" }, { "progression", 0 } });
                pcheck(sections().at(0).at("type") == "intro" && partOf(t).at("type") == "verse" && partOf(t).value("level", Json()) == -4, "{progression: 0} after an intro is not the first verse of A",
                       t.at("form").dump());
                t = preview(*r, { { "kind", "progression" }, { "progression", 2 } });
                pcheck(partOf(t) == Json({ { "type", "bridge" }, { "bars", t.at("bars").size() }, { "transition", "none" }, { "crash", false } }), "{progression: 2} without a bridge in the song",
                       t.at("form").dump());
                // without a form: the type of the letter
                act(*r, { { "action", "setFormTemplate" }, { "template", "off" } });
                t = preview(*r, { { "kind", "progression" }, { "progression", 0 } });
                const Json b = preview(*r, { { "kind", "progression" }, { "progression", 1 } });
                pcheck(!state(*r).at("track").contains("form") && partOf(t).at("type") == "verse" && partOf(b).at("type") == "chorus", "without a form A is not a verse or B not a chorus",
                       t.at("form").dump() + " " + b.at("form").dump());
            }
            // every preview track of the block's kinds: valid and built, in each of the fourteen styles, with a form and without
            const Json styles = Json::parse(btg::Session::tables()).at("STYLE_PRESETS");
            pcheck(styles.size() == 14, "not fourteen styles", styles.dump());
            for (const Json& style : styles)
                for (const bool withForm : { true, false }) {
                    auto r = made({ "Am", "F", "C", "G" });
                    act(*r, { { "action", "setStyle" }, { "style", style.at("id") }, { "from", "play" } });
                    if (!withForm) act(*r, { { "action", "setFormTemplate" }, { "template", "off" } });
                    for (const Json& request : { Json({ { "kind", "chord" }, { "chord", E7 } }), Json({ { "kind", "chord" }, { "at", 1 } }), Json({ { "kind", "progression" }, { "band", true } }),
                                                 Json({ { "kind", "progression" } }), Json({ { "kind", "progression" }, { "chord", E7 } }), Json({ { "kind", "progression" }, { "chord", E7 }, { "at", 1 } }),
                                                 Json({ { "kind", "progression" }, { "chord", E7 }, { "addHalf", true } }) }) {
                        const Json t = preview(*r, request);
                        const std::string what = request.dump() + " in " + style.at("id").get<std::string>() + (withForm ? " with a form" : " without a form");
                        if (t.is_null()) { pcheck(false, what + " is empty", ""); continue; }
                        const std::string errors = btg::validateTrack(t.dump());
                        bool built = true;
                        try { btg::buildSong(t.dump()); } catch (...) { built = false; }
                        pcheck(errors == "[]" && built, what + ": not valid or not built", errors);
                    }
                }
            // no bar of a preview of the progression is without the chord instrument's notes (no pauses in any preview, also with the band): a progression of 4 bars and one
            // of 12, band on and off, in each of the fourteen styles, with a form and without
            for (const std::vector<std::string>& chords : { std::vector<std::string> { "Am", "F", "C", "G" }, std::vector<std::string> { "Am", "F", "C", "G", "Dm", "E", "Am", "F", "C", "G", "Dm", "E" } })
                for (const Json& style : styles)
                    for (const bool withForm : { true, false }) {
                        auto r = made(chords);
                        act(*r, { { "action", "setStyle" }, { "style", style.at("id") }, { "from", "play" } });
                        if (!withForm) act(*r, { { "action", "setFormTemplate" }, { "template", "off" } });
                        for (const bool band : { true, false }) {
                            const Json t = preview(*r, { { "kind", "progression" }, { "band", band } });
                            const std::string what = std::to_string(chords.size()) + " bars, band " + (band ? "on" : "off") + " in " + style.at("id").get<std::string>() + (withForm ? " with a form" : " without a form");
                            if (t.is_null()) { pcheck(false, what + " is empty", ""); continue; }
                            std::set<int> heard;
                            for (const btg::Event& e : btg::buildSong(t.dump()).events) if (e.type == btg::Event::Type::note && e.layer == "chords") heard.insert(e.bar);
                            std::string silent;
                            for (int bar = 0; bar < t.at("length").get<int>(); ++bar) if (!heard.contains(bar)) silent += (silent.empty() ? "" : " ") + std::to_string(bar);
                            pcheck(silent.empty(), what + ": a bar without the chord instrument", "bars " + silent + ", feel " + t.at("form").at("feel").dump());
                        }
                    }
        } catch (const std::exception& error) { std::printf("FAIL: the check of the preview track threw: %s\n", error.what()); ++previewWrong; }
    } catch (const std::exception& error) { std::printf("FAIL: the check of the guide session threw: %s\n", error.what()); ++guideSessionWrong; }
    std::printf("guide session: %d of %d checks wrong (Session::chordGuide for a place; replaceChord, removeChord with a half, addChord over guideOffers)\n", guideSessionWrong, guideSessionChecks);
    std::printf("preview track: %d of %d checks wrong (Session::previewTrack per kind: bars, layers, strum, the form's one part; valid and built in the fourteen styles)\n", previewWrong, previewChecks);
    // Task 32a: derived() after every step of every sequence (withoutDerived), and its time on the state of the sequences where its text is the longest
    double perCall = 0;
    if (largest) {
        const auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < 100; ++i) largest->derived();
        perCall = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 100;
    }
    if (!accept) std::printf("derived: %lld of %lld steps wrong (what derived() gives after each step of each sequence); the longest, %zu bytes, takes %.3f ms per call\n", derivedWrong, derivedChecks, largestBytes, perCall);
    if (derivedChecks == 0 && !accept) std::printf("FAIL: the reference has no sequence: derived() was not checked\n");
    // Task 32a: importLegacy (PROTOKOLL.md section 3a) on the texts the sequences stored for a new session, each by itself and those of one step together: a session on an
    // empty storage that got start and then the texts equals (state(), profiles(), every stored text) a session made on a storage that holds them and started alike; a text
    // that session finds unreadable or damaged changes nothing; a storage that holds the name already keeps it; sent twice, the second changes nothing
    int legacyWrong = 0, legacyChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++legacyChecks; if (!ok && ++legacyWrong <= 10) std::printf("FAIL: importLegacy: %s\n", what.c_str()); };
        const std::map<std::string, std::string> FIELD { { "profiles.json", "profiles" }, { "session.json", "session" }, { "mix.json", "mix" } };
        const std::string START = R"({"action":"start","variant":3})";
        const auto legacyOf = [&](const std::map<std::string, std::string>& texts) {
            json a = { { "action", "importLegacy" }, { "profiles", nullptr }, { "session", nullptr }, { "mix", nullptr } };
            for (const auto& [name, text] : texts) a[FIELD.at(name)] = text;
            return a.dump();
        };
        std::map<std::string, std::string> others; // what another session holds under each name
        {
            SequenceStorage st;
            btg::Session s(st);
            for (const char* a : { R"({"action":"saveProfile","name":"Z","folder":null,"parts":["tempo"],"id":"z"})", R"({"action":"rememberSession","bar":2,"at":3})",
                                   R"({"action":"setLevel","channel":"pad","value":20})" }) s.apply(a);
            others = st.files;
        }
        // state() without what importLegacy said of the texts (a session made on them says nothing), and what it said of each text that was sent; with `problems`
        // (state().storage), a text whose name it names is said failed (Task 32e: a newer tree the session took and named)
        const auto rest = [](const btg::Session& s) { json j = json::parse(s.state()); j.erase("legacy"); return j; };
        const auto said = [&](const btg::Session& s, const std::map<std::string, std::string>& texts, const char* want, const json& problems = json()) {
            const json legacy = json::parse(s.state()).at("legacy");
            bool all = legacy.is_object();
            for (const auto& [name, field] : FIELD)
                all = all && legacy.at(field) == (texts.count(name) ? json(problems.is_object() && !problems.at(field).is_null() ? "failed" : want) : json());
            return all;
        };
        std::set<std::map<std::string, std::string>> tried;
        for (const auto& group : storedGroups) {
            std::vector<std::map<std::string, std::string>> tries;
            std::map<std::string, std::string> all;
            for (const auto& [name, text] : group) if (FIELD.count(name)) { tries.push_back({ { name, text } }); all[name] = text; }
            if (tries.size() > 1) tries.push_back(all);
            for (const auto& texts : tries) {
                if (!tried.insert(texts).second) continue;
                const std::string what = " (" + legacyOf(texts).substr(0, 160) + ")";
                SequenceStorage made, empty;
                made.files = texts;
                btg::Session b(made), a(empty);
                b.apply(START);
                a.apply(START);
                const json stateBefore = rest(a);
                const std::string profilesBefore = a.profiles();
                const btg::Session::Change c = a.apply(legacyOf(texts));
                const json problems = json::parse(b.state()).at("storage");
                bool readable = true; // Task 32e: a newer tree is read (and named), not unreadable or damaged
                for (const auto& entry : texts) readable = readable && (problems.at(FIELD.at(entry.first)).is_null() || problems.at(FIELD.at(entry.first)) == "newer");
                if (readable)
                    check(rest(a) == rest(b) && a.profiles() == b.profiles() && empty.files == made.files && c.mix == (texts.count("mix.json") > 0) && said(a, texts, "taken"),
                          "a session that took the texts is not one made on them, or does not say taken" + what);
                else if (texts.size() == 1)
                    check(rest(a) == stateBefore && a.profiles() == profilesBefore && empty.files.empty() && changeOf(c) == changeOf({}) && said(a, texts, "damaged"),
                          "a text the constructor finds unreadable or damaged is taken, or not said damaged" + what);
                const json stateAfter = rest(a);
                const std::string profilesAfter = a.profiles();
                const auto filesAfter = empty.files;
                check(changeOf(a.apply(legacyOf(texts))) == changeOf({}) && rest(a) == stateAfter && a.profiles() == profilesAfter && empty.files == filesAfter && (!readable || said(a, texts, "stored", problems)),
                      "sent twice, the second changes something, or does not say stored" + what);
                if (texts.size() > 1) continue;
                const std::string& name = texts.begin()->first;
                SequenceStorage holds;
                holds.files[name] = others.at(name);
                btg::Session h(holds);
                h.apply(START);
                const json heldState = rest(h);
                const std::string heldProfiles = h.profiles();
                check(changeOf(h.apply(legacyOf(texts))) == changeOf({}) && rest(h) == heldState && h.profiles() == heldProfiles && holds.files == std::map<std::string, std::string> { { name, others.at(name) } }
                          && said(h, texts, problems.at(FIELD.at(name)) == "unreadable" ? "damaged" : "stored"), // a text above 20,000,000 bytes is judged before the storage is read
                      "a storage that holds the name does not keep it, or does not say stored" + what);
            }
        }
        if (legacyChecks == 0) check(false, "the reference brings no stored texts");
        // Task 32c: state().legacy says per text what the action did: taken, stored (the app's own), damaged (the old text), failed (a read that throws, a write that fails:
        // the page sends it again at the next load); a text not sent is null, and the next action sets it to null
        const std::map<std::string, std::string> DAMAGED { { "profiles.json", "kein JSON" }, { "session.json", R"({"parts":5})" }, { "mix.json", "[1]" } };
        const auto saidOf = [](const btg::Session& s) { return json::parse(s.state()).at("legacy"); };
        for (const auto& [name, field] : FIELD) {
            const auto one = [&, name = name, field = field](const std::string& how, const std::string& text, const std::function<void(SequenceStorage&)>& before, const char* want) {
                SequenceStorage st;
                before(st);
                btg::Session s(st);
                s.apply(START);
                if (how == "reads") st.failReads = "throw";
                if (how == "writes") st.failName = name;
                s.apply(legacyOf({ { name, text } }));
                st.failReads.clear();
                st.failName.clear();
                json expected = { { "profiles", nullptr }, { "session", nullptr }, { "mix", nullptr } };
                expected[field] = want;
                check(saidOf(s) == expected, "state().legacy of " + name + " (" + how + ") is " + saidOf(s).dump() + ", not " + want);
                s.apply(START);
                check(saidOf(s).is_null(), "state().legacy of " + name + " (" + how + ") stays after the next action");
            };
            const auto none = [](SequenceStorage&) {};
            one("taken", others.at(name), none, "taken");
            one("stored", others.at(name), [&, name = name](SequenceStorage& st) { st.files[name] = others.at(name); }, "stored");
            one("damaged", DAMAGED.at(name), none, "damaged");
            one("reads", others.at(name), none, "failed");
            one("writes", others.at(name), none, "failed");
            // fix round 1: the app's own text is stored but damaged (state().storage names it): doubtful, so failed, not stored
            one("stored, damaged", others.at(name), [&, name = name](SequenceStorage& st) { st.files[name] = DAMAGED.at(name); }, "failed");
        }
        {
            SequenceStorage st;
            btg::Session s(st);
            s.apply(START);
            st.failName = "profiles.json";
            s.apply(legacyOf(others));
            st.failName.clear();
            check(saidOf(s) == json { { "profiles", "failed" }, { "session", "failed" }, { "mix", "failed" } } && st.files.empty(), "a profiles.json that is not written leaves the others taken: " + saidOf(s).dump());
            SequenceStorage throwing;
            throwing.failReads = "throw";
            btg::Session t(throwing);
            throwing.failReads.clear();
            t.apply(START);
            t.apply(legacyOf({ { "profiles.json", others.at("profiles.json") } }));
            check(saidOf(t).at("profiles") == "failed" && throwing.files.empty(), "a profiles.json unreadable at the load is not named failed: " + saidOf(t).dump());
        }
    } catch (const std::exception& error) { std::printf("FAIL: the check of importLegacy threw: %s\n", error.what()); ++legacyWrong; }
    std::printf("legacy: %d of %d checks wrong (importLegacy takes a text of the old page as a session made on it does, a damaged one not, nothing over a stored one, nothing twice;"
                " state().legacy says per text taken, stored, damaged or failed)\n", legacyWrong, legacyChecks);
    // The shares of an instrument in the reverb and the echo (docs/superpowers/plans/2026-12-31-hall-je-instrument.md, Task 1): a song saved before there were any has the
    // usual ones, and their knobs work with every voice
    int sharesWrong = 0;
    {
        const auto check = [&](bool ok, const std::string& what) { if (!ok) { ++sharesWrong; std::printf("FAIL: shares in reverb and echo: %s\n", what.c_str()); } };
        const json old = json::parse(resolveTrackTimbre(Json::parse(R"({"seed":3,"tags":{},"timbre":{"bass":{"sub":0.3},"chords":{"length":0.7},"lead":{}}})")).dump());
        for (const char* layer : { "bass", "chords", "pad", "lead" }) {
            check(old.at(layer).value("reverb", -1.0) == 0.5 && old.at(layer).value("echo", -1.0) == (std::string(layer) == "bass" ? 0 : 0.5), std::string(layer) + " of a song from before has another share");
            for (const char* id : { "synth", "sample", "modeld" }) for (const char* field : { "reverb", "echo" })
                check(usesTimbreField(Json { { layer, { { "id", id } } } }, Json(std::string(layer) + "." + field)), std::string(layer) + "." + field + " does nothing with the voice " + id);
        }
        check(!old.at("drums").contains("reverb") && !old.contains("percussion"), "the drums have a second knob for the reverb");
        // the chord sound "reverberant" turns the chords' reverb up and nothing else
        json tagged = json::parse(resolveTimbre(Json::parse(R"({"chordSound":["reverberant"]})")).dump());
        const json untagged = json::parse(resolveTimbre(Json::object()).dump());
        check(std::abs(tagged.at("chords").at("reverb").get<double>() - 0.73) < 1e-9, "reverberant does not set the chords' reverb to 73 %");
        tagged["chords"]["reverb"] = untagged.at("chords").at("reverb");
        check(tagged == untagged, "reverberant changes more than the chords' reverb");
    }

    // Task 35a-1: the audition's fine values (PROTOKOLL.md section 3), cases of their own (the web's generator has no such state): set, held to the table's min and max,
    // refused (as every action that is not valid: nothing changes, every flag false), replaced (replaceKey), dropped; tuning() with and without the organ's values;
    // derived().tunables for a chosen voice with a table and without; the export with none, one and several changed values, laid over sound.json's entries; never stored:
    // after every one of these the stored texts, state(), the profile view and the session's export are byte for byte those of a twin session that got the same other
    // actions, and a new session on the same storage has none
    int tunablesWrong = 0, tunablesChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++tunablesChecks; if (!ok && ++tunablesWrong <= 10) std::printf("FAIL: fine values: %s\n", what.c_str()); };
        const Json sound = Json::parse(btg_sound_json, btg_sound_json + btg_sound_json_size).at("tunables");
        const auto set = [](const std::string& key, const std::string& name, const json& value) { return actionText("setTunable", { { "key", key }, { "name", name }, { "value", value } }); };
        const std::string RESET = actionText("resetTunables", json::object()), START = R"({"action":"start","variant":3})";
        SequenceStorage st, twinSt;
        btg::Session s(st), twin(twinSt);
        const auto same = [&](const std::string& what) {
            check(st.files == twinSt.files && s.state() == twin.state() && s.exportFile("session", "E") == twin.exportFile("session", "E") && s.profiles() == twin.profiles(),
                  "a fine value reached what the session stores or shows elsewhere (" + what + ")");
        };
        const auto both = [&](const std::string& a) { s.apply(a); twin.apply(a); same(a); };
        const auto only = [&](const std::string& a) { const btg::Session::Change c = s.apply(a); same(a); return changeOf(c); };
        // without what the style brings: the amps' values (amp/<layer>, checked on their own below) and its level (mix/style, checked here)
        const auto bare = [](const std::string& text) { json t = json::parse(text); for (const char* k : { "amp/chords", "amp/lead", "amp/bass", "mix/style" }) t.erase(k); return t; };
        const auto tuning = [&] { return bare(s.tuning()); };
        const auto tables = [&] { return Json::parse(s.derived()).at("tunables"); };
        const auto entry = [&](const std::string& key) { for (const Json& e : tables()) if (e.at("key") == key) return e; return Json(); };
        const auto valueOf = [&](const std::string& key, const std::string& name) {
            const Json e = entry(key);
            for (const Json& v : e.at("values")) if (v.at("name") == name) return v;
            return Json();
        };
        json soundOnly = changeOf({});
        soundOnly["sound"] = true;
        both(START);
        both(R"({"action":"setVoice","layer":"bass","id":"sample","variant":"finger"})");
        check(tuning() == json::object(), "tuning() at the start is not empty: " + s.tuning());
        for (const Json& style : musicTable().at("styles")) {
            SequenceStorage own;
            btg::Session session(own);
            session.apply(START);
            session.apply(actionText("setStyle", { { "style", style.at("id").get<std::string>() }, { "from", "start" } }));
            const Json t = Json::parse(session.tuning());
            Json level { { "db", style.value("level", 0.0) + (style.at("id") == "jazz" ? style.at("guitarLevel").get<double>() : 0) } }; // Jazz begins with a guitar
            if (style.contains("drumsLevel")) level["drums"] = style.at("drumsLevel");
            check(style.contains("level") ? t.value("mix/style", Json()) == level : !t.contains("mix/style"), "the level of " + style.at("id").get<std::string>() + ": " + session.tuning());
        }
        check(changeOf(s.apply(set("mix/style", "db", 3))) == changeOf({}), "setTunable takes the style's level");
        // the fine values a style brings (styles[].fine, docs/superpowers/plans/2026-12-31-hall-je-instrument.md, Task 3): each within its table's limits and on its steps, or
        // the hall's; in tuning() with the style and gone without it; the user's value goes before the style's, which keeps the others; no sample of an amp or synth has them
        {
            const std::map<std::string, std::pair<double, double>> hall { { "seconds", { 0.5, 6 } }, { "decay", { 0.5, 6 } }, { "tone", { 500, 20000 } } };
            int styled = 0;
            for (const Json& style : musicTable().at("styles")) {
                const Json fine = style.value("fine", Json::object());
                const std::string id = style.at("id").get<std::string>();
                SequenceStorage own;
                btg::Session session(own);
                session.apply(START);
                session.apply(actionText("setStyle", { { "style", id }, { "from", "start" } }));
                const Json t = Json::parse(session.tuning());
                for (const auto& [key, names] : fine.items()) for (const auto& [name, value] : names.items()) {
                    ++styled;
                    const double v = value.get<double>();
                    if (key == "mix/hall") check(hall.count(name) > 0 && ((v >= hall.at(name).first && v <= hall.at(name).second) || (name == "tone" && v == 0)), id + ": " + key + " " + name);
                    else {
                        const Json spec = sound.value(key, Json::object()).value(name, Json());
                        const double steps = spec.is_null() ? 0.5 : (v - spec.at("min").get<double>()) / spec.at("step").get<double>();
                        check(!spec.is_null() && v >= spec.at("min").get<double>() && v <= spec.at("max").get<double>() && std::fabs(steps - std::round(steps)) < 1e-9, id + ": " + key + " " + name);
                    }
                    check(t.value(key, Json::object()).value(name, Json()) == value, id + " does not bring " + key + " " + name + ": " + session.tuning());
                }
                const btg::Session::Change c = session.apply(actionText("setStyle", { { "style", id == "funk" ? "rock" : "funk" }, { "from", "start" } }));
                const Json after = Json::parse(session.tuning());
                for (const auto& [key, names] : fine.items()) check(!after.contains(key), key + " of " + id + " stays with the next style");
                check(fine.empty() || c.sound, "leaving " + id + " does not send the sound");
            }
            check(styled > 0, "no style brings fine values");
            SequenceStorage own;
            btg::Session session(own);
            session.apply(START);
            session.apply(actionText("setStyle", { { "style", "ballad" }, { "from", "start" } }));
            session.apply(set("chords/sample/guitar", "level", 2));
            const Json t = Json::parse(session.tuning()), guitar = t.value("chords/sample/guitar", Json::object());
            check(guitar.value("level", 0.0) == 2 && guitar.value("decay", -1.0) == 0 && guitar.contains("highDb"), "the user's level beside the ballad's values: " + session.tuning());
            check(changeOf(session.apply(set("mix/hall", "seconds", 3))) == changeOf({}), "setTunable takes the hall");
            const Json sample = Json::parse(session.probe(R"({"synth":"bass"})").tuning);
            check(!sample.contains("mix/hall") && !sample.contains("mix/style") && sample.value("chords/sample/guitar", Json()) == Json({ { "level", 2 } }), "a sample has the ballad's values: " + sample.dump());
            // what the page marks as changed, and what the export holds, is measured against the style's value: the ballad's guitar rings (decay 0, the table says 3)
            const auto decay = [&] {
                const Json all = Json::parse(session.derived()).at("tunables");
                for (const Json& e : all) if (e.at("key") == "chords/sample/guitar") for (const Json& v : e.at("values")) if (v.at("name") == "decay") return v;
                return Json();
            };
            const auto exported = [&] { return Json::parse(session.tunablesFile()).value("chords/sample/guitar", Json::object()).value("decay", Json::object()).value("value", Json()); };
            check(decay().at("value") == 0 && decay().at("now") == 0 && decay().at("changed") == false && exported().is_null(), "the ballad's own value: " + decay().dump());
            session.apply(set("chords/sample/guitar", "decay", 3));
            check(decay().at("value") == 0 && decay().at("now") == 3 && decay().at("changed") == true && exported() == 3, "the table's value over the ballad's: " + decay().dump() + session.tunablesFile());
            session.apply(set("chords/sample/guitar", "decay", 0));
            check(decay().at("changed") == false && exported().is_null(), "the ballad's value set by hand: " + decay().dump() + session.tunablesFile());
            session.apply(actionText("setStyle", { { "style", "rock" }, { "from", "start" } }));
            check(decay().at("value") == 3 && decay().at("now") == 0 && decay().at("changed") == true && exported() == 0, "the same value in another style: " + decay().dump() + session.tunablesFile());
        }
        // set and clamped
        check(only(set("bass/sample/finger", "level", 2)) == soundOnly && tuning() == json { { "bass/sample/finger", { { "level", 2 } } } }, "set: " + s.tuning());
        only(set("bass/sample/finger", "level", 100));
        check(tuning().at("bass/sample/finger").at("level") == 8, "not held to the max: " + s.tuning());
        only(set("bass/sample/finger", "level", -3));
        check(tuning().at("bass/sample/finger").at("level") == 0.05, "not held to the min: " + s.tuning());
        // refused: a key or a name that is no fine value, a value that is no number, a field missing; mix/timing and mix/art (they shape the event stream, which the
        // core's generator does not take them for: no fine values of the audition); a value between min and max off the table's steps (a switch at 0.5, a level
        // between two steps)
        const std::string tuned = s.tuning(), state = s.state();
        const std::vector<std::string> refused { set("bass/sample/none", "level", 2), set("bass/sample/finger", "loudness", 2), set("mix/pan", "level", 0), set("bass/sample/finger", "level", "2"),
                                                 set("bass/sample/finger", "level", nullptr), actionText("setTunable", { { "key", "bass/sample/finger" }, { "name", "level" } }),
                                                 actionText("setTunable", { { "key", 5 }, { "name", "level" }, { "value", 2 } }), set("mix/timing", "amount", 2), set("mix/art", "on", 0),
                                                 set("mix/bus", "on", 0.5), set("drums/synth/classic", "hatPedal", 0.5), set("bass/sample/finger", "level", 2.03) };
        for (const std::string& a : refused)
            check(only(a) == changeOf({}) && s.tuning() == tuned && s.state() == state && btg::Session::replaceKey(a).empty(), "not refused: " + a);
        // on the steps: a decimal step to its rounding (0.05 + 39 steps of 0.05 is 2.0000000000000004 in doubles), a switch at 1; outside min and max held (above)
        check(only(set("mix/bus", "on", 1)) == soundOnly && only(set("bass/sample/finger", "level", 0.05 + 39 * 0.05)) == soundOnly && tuning().at("mix/bus").at("on") == 1,
              "a value on the steps refused: " + s.tuning());
        only(RESET);
        // replaced: one key per table and name, none for one that is refused; the newer alone gives what both give
        const std::string k1 = btg::Session::replaceKey(set("bass/sample/finger", "level", 3)), k2 = btg::Session::replaceKey(set("bass/sample/finger", "level", 6));
        check(!k1.empty() && k1 == k2 && k1 != btg::Session::replaceKey(set("bass/sample/finger", "decay", 3)) && k1 != btg::Session::replaceKey(set("bass/sample/pick", "level", 3))
                  && btg::Session::replaceKey(set("bass/sample/finger", "loudness", 3)).empty() && btg::Session::replaceKey(set("bass/sample/finger", "level", "3")).empty(),
              "replaceKey: " + k1);
        check(sameWays(s, st, { set("bass/sample/finger", "level", 3), set("bass/sample/finger", "level", 6) }, { set("bass/sample/finger", "level", 6) }), "the newer alone is not both");
        // derived: per voice layer the table of its chosen voice if it has one, then the mix tables; per value its spec, the value in force, changed
        only(set("bass/sample/finger", "level", 2));
        only(set("bass/sample/finger", "decay", sound.at("bass/sample/finger").at("decay").at("value").get<double>())); // set to the table's own value: held, not changed
        const auto keysWanted = [&] {
            const Json voices = Json::parse(s.derived()).at("voices");
            Json want = Json::array();
            for (const std::string& layer : voiceLayers()) {
                const std::string key = layer + "/" + voices.at(layer).at("id").get<std::string>() + "/" + voices.at(layer).at("variant").get<std::string>();
                if (sound.contains(key)) want.push_back(key);
            }
            for (auto it = sound.begin(); it != sound.end(); ++it) // the mix tables but mix/timing and mix/art (they shape the event stream: no fine values of the audition)
                if (it.key().rfind("mix/", 0) == 0 && it.key() != "mix/timing" && it.key() != "mix/art") want.push_back(it.key());
            return want;
        };
        const auto keysGiven = [&] { Json keys = Json::array(); for (const Json& e : tables()) keys.push_back(e.at("key")); return keys; };
        const auto bassKeys = [&] { size_t n = 0; for (const Json& k : keysGiven()) n += k.get<std::string>().rfind("bass/", 0) == 0; return n; };
        check(keysGiven() == keysWanted() && keysGiven().size() >= 6 && !entry("bass/sample/finger").is_null() && bassKeys() == 1, "the tables' keys: " + keysGiven().dump());
        const Json bassTable = entry("bass/sample/finger");
        bool specs = bassTable.at("values").size() == sound.at("bass/sample/finger").size();
        for (const Json& v : bassTable.at("values")) {
            const std::string name = v.at("name");
            const Json& spec = sound.at("bass/sample/finger").at(name);
            specs = specs && v.at("min") == spec.at("min") && v.at("max") == spec.at("max") && v.at("step") == spec.at("step") && v.at("value") == spec.at("value")
                    && v.at("now").get<double>() == (name == "level" ? 2.0 : spec.at("value").get<double>()) && v.at("changed") == (name == "level");
        }
        check(specs, "the bass's table: " + entry("bass/sample/finger").dump());
        both(R"({"action":"setVoice","layer":"bass","id":"synth","variant":"classic"})"); // no table: the bass has no entry, its value stays held
        check(keysGiven() == keysWanted() && entry("bass/synth/classic").is_null() && bassKeys() == 0 && tuning().at("bass/sample/finger").at("level") == 2,
              "a voice without a table: " + keysGiven().dump());
        both(R"({"action":"setVoice","layer":"bass","id":"sample","variant":"finger"})");
        // with the organ's values: an override stands over the organ's while it is set, the organ's others stay
        both(R"({"action":"setVoice","layer":"chords","id":"organ","variant":"jazz"})");
        both(R"({"action":"setLeslie","mode":"fast"})");
        both(R"({"action":"setOrganDrive","value":70})");
        const json organ = bare(twin.tuning()); // the organ's alone
        check(organ.contains("chords/organ/jazz") && organ.at("chords/organ/jazz").at("drive") == 0.7, "the organ's tuning: " + twin.tuning());
        json withBass = organ;
        withBass["bass/sample/finger"] = { { "level", 2 }, { "decay", sound.at("bass/sample/finger").at("decay").at("value").get<double>() } };
        check(tuning() == withBass, "tuning() with the organ: " + s.tuning());
        check(only(set("chords/organ/jazz", "drive", 0.2)) == soundOnly && tuning().at("chords/organ/jazz").at("drive") == 0.2
                  && tuning().at("chords/organ/jazz").at("leslie") == organ.at("chords/organ/jazz").at("leslie") && tuning().at("chords/organ/rock") == organ.at("chords/organ/rock"),
              "an override over the organ's: " + s.tuning());
        check(valueOf("chords/organ/jazz", "drive").at("now") == 0.2 && valueOf("chords/organ/jazz", "drive").at("changed") == true
                  && valueOf("chords/organ/jazz", "leslie").at("now").get<double>() == organ.at("chords/organ/jazz").at("leslie").get<double>()
                  && valueOf("chords/organ/jazz", "leslie").at("changed") == false,
              "the organ's table: " + entry("chords/organ/jazz").dump());
        both(START); // a new song keeps the fine values: they hold for the app's run
        check(tuning().at("chords/organ/jazz").at("drive") == 0.2 && tuning().at("bass/sample/finger").at("level") == 2, "start dropped a fine value: " + s.tuning());
        both(R"({"action":"setVoice","layer":"chords","id":"organ","variant":"jazz"})");
        both(R"({"action":"setVoice","layer":"bass","id":"sample","variant":"finger"})");
        both(R"({"action":"setOrganDrive","value":70})");
        // what is stored with them held: the last session, a profile, the mixer
        both(R"({"action":"rememberSession","bar":3,"at":7})");
        both(R"({"action":"saveProfile","name":"P","folder":null,"parts":["tempo","voices","sound"],"id":"p"})");
        both(R"({"action":"setLevel","channel":"bass","value":40})");
        { SequenceStorage copy = st; btg::Session again(copy);
          check(bare(again.tuning()) == json::object() && copy.files == twinSt.files, "a new session on the storage has a fine value: " + again.tuning()); }
        // the export: the changed values in sound.json's order and form, laid over its entries a valid entry
        const auto laidOver = [&](const Json& file) {
            bool ok = file.is_object();
            for (auto key = file.begin(); ok && key != file.end(); ++key) {
                Json entryNow = sound.at(key.key());
                for (auto value = key.value().begin(); value != key.value().end(); ++value) {
                    const Json& spec = sound.at(key.key()).at(value.key());
                    const Json& given = value.value();
                    ok = ok && given.size() == 4 && given.at("min") == spec.at("min") && given.at("max") == spec.at("max") && given.at("step") == spec.at("step")
                         && given.at("value").get<double>() != spec.at("value").get<double>();
                    entryNow[value.key()] = given;
                }
                for (auto value = entryNow.begin(); ok && value != entryNow.end(); ++value)
                    ok = value.value().at("min").get<double>() <= value.value().at("value").get<double>() && value.value().at("value").get<double>() <= value.value().at("max").get<double>();
                ok = ok && entryNow.size() == sound.at(key.key()).size();
            }
            return ok;
        };
        const Json several = Json::parse(s.tunablesFile());
        check(laidOver(several) && several.size() == 2 && several.begin().key() == "bass/sample/finger" && several.at("bass/sample/finger").size() == 1
                  && several.at("bass/sample/finger").at("level").at("value") == 2 && several.at("chords/organ/jazz").at("drive").at("value") == 0.2
                  && s.tunablesFile().rfind("{\n  \"bass/sample/finger\": {\n    \"level\": {\n      \"min\": 0.05,", 0) == 0,
              "the export of several: " + s.tunablesFile());
        // dropped
        check(only(RESET) == soundOnly && s.tuning() == twin.tuning() && s.tunablesFile() == "{}" && valueOf("chords/organ/jazz", "drive").at("changed") == false
                  && valueOf("chords/organ/jazz", "drive").at("now") == 0.7, "dropped: " + s.tuning());
        check(only(RESET) == soundOnly, "a drop with nothing held does not call the player");
        only(set("mix/pan", "drums", 0.35));
        const Json one = Json::parse(s.tunablesFile());
        check(laidOver(one) && one.dump() == R"({"mix/pan":{"drums":{"min":-1,"max":1,"step":0.05,"value":0.35}}})", "the export of one: " + s.tunablesFile());
        SequenceStorage none;
        check(btg::Session(none).tunablesFile() == "{}" && none.files.empty(), "the export of none");
    } catch (const std::exception& error) { std::printf("FAIL: the check of the fine values threw: %s\n", error.what()); ++tunablesWrong; }
    std::printf("tunables: %d of %d checks wrong (the audition's fine values: set, held to min and max, refused, replaced, dropped, over the organ's, derived, the export; never stored)\n",
                tunablesWrong, tunablesChecks);
    // The amps (PROTOKOLL.md sections 3 and 4; amp_model.h): a style's defaults at the start and at a change of style, setAmp and setAmpKnob (a change of the sound,
    // the state and the tuning), refused where the layer, the preset, the knob or the voice does not allow them, replaced knob by knob, in the session's file
    // and in a factory profile, the tables
    int ampsWrong = 0, ampsChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++ampsChecks; if (!ok && ++ampsWrong <= 10) std::printf("FAIL: amps: %s\n", what.c_str()); };
        SequenceStorage st;
        btg::Session s(st);
        s.apply(R"({"action":"start","variant":3})");
        const auto state = [&] { return json::parse(s.state()); };
        const auto tuned = [&] { return json::parse(s.tuning()); };
        const auto act = [&](const json& a) { return changeOf(s.apply(a.dump())); };
        const json presets = json::parse(btg::Session::tables()).at("AMPS");
        const auto placeOf = [&](const std::string& id) { // the preset's place in sound.json: the guitar presets, then the bass presets
            int n = 0;
            for (const char* layer : { "chords", "bass" }) for (const json& p : presets.at(layer)) { if (p == "off") continue; if (p == id) return n; ++n; }
            return -1;
        };
        check(presets.at("chords").at(0) == "off" && presets.at("chords").size() == 10 && presets.at("bass").size() == 4 && presets.at("lead") == presets.at("chords"), "tables().AMPS: " + presets.dump());
        // funk: the JC-120 clean on the chords (the Gretsch plays), the clean on the lead, no bass amp; knobs in the middle
        const json a = state().at("amps");
        check(a.at("chords").at("preset") == "cleanjc" && a.at("lead").at("preset") == "clean" && a.at("bass").at("preset") == "off" && a.at("chords").at("gain") == 0.5
                  && a.at("bass").at("mix") == 0.5, "funk's amps: " + a.dump());
        check(tuned().at("amp/chords") == json { { "preset", placeOf("cleanjc") }, { "gain", 0 }, { "tone", 0 }, { "mix", 1 } } && !tuned().contains("amp/bass"), "funk's tuning: " + s.tuning());
        json c = act({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "crunch" } });
        check(c.at("sound") == true && state().at("amps").at("chords").at("preset") == "crunch" && tuned().at("amp/chords").at("preset") == placeOf("crunch"), "setAmp: " + c.dump() + " " + s.tuning());
        c = act({ { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "gain" }, { "value", 75 } });
        check(c.at("sound") == true && state().at("amps").at("chords").at("gain") == 0.75 && tuned().at("amp/chords").at("gain") == 12, "gain 75: " + s.tuning());
        act({ { "action", "setAmp" }, { "layer", "bass" }, { "preset", "bassgrowl" } });
        act({ { "action", "setAmpKnob" }, { "layer", "bass" }, { "knob", "mix" }, { "value", 30 } });
        check(tuned().at("amp/bass").at("preset") == placeOf("bassgrowl") && tuned().at("amp/bass").at("mix") == 0.3, "the bass's amp: " + s.tuning());
        // refused: nothing changes
        const std::string before = s.state();
        for (const json& bad : { json { { "action", "setAmp" }, { "layer", "pad" }, { "preset", "clean" } }, json { { "action", "setAmp" }, { "layer", "chords" }, { "preset", "bassdrive" } },
                                 json { { "action", "setAmp" }, { "layer", "bass" }, { "preset", "drive" } }, json { { "action", "setAmp" }, { "layer", "chords" }, { "preset", "loud" } },
                                 json { { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "mix" }, { "value", 50 } }, json { { "action", "setAmpKnob" }, { "layer", "chords" }, { "knob", "gain" }, { "value", 101 } },
                                 json { { "action", "setAmpKnob" }, { "layer", "lead" }, { "knob", "gain" }, { "value", 4.5 } } }) {
            const json r = act(bad);
            check(r == changeOf({}) && s.state() == before, "not refused: " + bad.dump());
        }
        // the organ on the chords: no amp to choose
        act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "organ" }, { "variant", "jazz" } });
        check(act({ { "action", "setAmp" }, { "layer", "chords" }, { "preset", "drive" } }) == changeOf({}), "an amp chosen for the organ");
        act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "sample" }, { "variant", "guitar" } });
        // one knob's steps replace each other; another knob, setAmp: not
        const auto key = [](const json& a) { return btg::Session::replaceKey(a.dump()); };
        const json g1 = { { "action", "setAmpKnob" }, { "layer", "lead" }, { "knob", "gain" }, { "value", 10 } }, g2 = { { "action", "setAmpKnob" }, { "layer", "lead" }, { "knob", "gain" }, { "value", 90 } };
        check(!key(g1).empty() && key(g1) == key(g2) && key(g1) != key({ { "action", "setAmpKnob" }, { "layer", "lead" }, { "knob", "tone" }, { "value", 10 } })
                  && key({ { "action", "setAmp" }, { "layer", "lead" }, { "preset", "clean" } }).empty(), "replaceKey of the amps");
        // the session's file and a style's factory profile hold them, a new style sets its own
        check(s.exportFile("session", "E").find("\"amps\"") != std::string::npos, "the session's file has no amps");
        check(s.exportFile("factory:rock", "Rock").find("\"drive\"") != std::string::npos, "the factory profile of rock has no amps: " + s.exportFile("factory:rock", "Rock").substr(0, 200));
        act({ { "action", "setStyle" }, { "style", "hardrock" }, { "from", "play" } });
        check(state().at("amps").at("chords").at("preset") == "highgain" && state().at("amps").at("bass").at("preset") == "bassdrive" && state().at("amps").at("chords").at("gain") == 0.5,
              "hardrock's amps: " + state().at("amps").dump());
    } catch (const std::exception& error) { std::printf("FAIL: the check of the amps threw: %s\n", error.what()); ++ampsWrong; }
    std::printf("amps: %d of %d checks wrong (a style's defaults, setAmp, setAmpKnob, refused, replaced, stored, the tables)\n", ampsWrong, ampsChecks);
    // Task TC-1: the corrections of the own songs' page in the storage (PROTOKOLL.md section 4d), cases of their own (the page kept them in the WebView's localStorage): none
    // before a song; stored after each change and only then; read back by a new instance; two songs kept apart, one name with another length kept apart, two lengths that round
    // alike one song; a write that fails or throws; a storage that cannot be read; damaged texts and partly usable ones; a newer version; the take-over (taken, stored, damaged,
    // failed, not said; nothing over a stored correction, nothing twice, nothing lost when the write fails; the song shown); displays with the scale in force
    int tracksWrong = 0, tracksChecks = 0;
    try {
        const auto check = [&](bool ok, const std::string& what) { ++tracksChecks; if (!ok && ++tracksWrong <= 12) std::printf("FAIL: tracks: %s\n", what.c_str()); };
        const auto act = [](const char* name, json fields = json::object()) { return actionText(name, std::move(fields)); };
        const auto shown = [](const btg::Corrections& c) { return json::parse(c.view()); };
        const auto song = [](const std::vector<std::string>& progression) { // bars of four beats at 120 bpm, one chord each, as btg::toJson writes an analysis
            json beats = json::array(), bars = json::array(), chords = json::array();
            for (size_t m = 0; m < progression.size(); ++m) {
                bars.push_back(4 * m);
                for (size_t k = 0; k < 4; ++k) beats.push_back(0.5 + 0.5 * static_cast<double>(4 * m + k));
                chords.push_back({ { "t", 0.5 + 2.0 * static_cast<double>(m) }, { "chord", progression[m] } });
            }
            return json { { "bpm", 120 }, { "beatsPerBar", 4 }, { "meter", "4/4" }, { "beat1", 0 }, { "bars", bars }, { "key", { { "root", "A" }, { "mode", "minor" } } },
                          { "scale", "minorPentatonic" }, { "beats", beats }, { "chords", chords } }.dump();
        };
        const std::string A = song({ "Am", "F", "C", "G", "Am", "F", "C", "G" }), B = song({ "Dm", "G", "Dm", "G" });
        const json none = { { "shift", 0 }, { "edits", json::object() } };
        const auto text = [](const char* fixes) { return std::string(R"({"format":"backingtrack-tracks","version":1,"tracks":[)") + fixes + "]}"; };
        const auto stored = [](const SequenceStorage& st) { return json::parse(st.files.at("tracks.json")).at("tracks"); };
        const auto legacy = [&](btg::Corrections& c, const json& entries) { c.apply(act("importLegacy", { { "entries", entries } })); return shown(c).at("legacy"); };
        {   // no song: the view's head, every action refused, nothing read or written
            SequenceStorage st;
            btg::Corrections c(st);
            check(c.view() == R"({"fix":null,"scale":null,"barChords":null,"storage":{"tracks":null,"version":null,"notStored":false},"legacy":null,"view":null})", "the view without a song: " + c.view());
            bool refused = true;
            for (const std::string& a : { act("oneOn"), act("oneBack"), act("tempoHalf"), act("tempoDouble"), act("reset"), act("setScale", { { "scale", "major" } }),
                                          act("enterChord", { { "at", 1 }, { "chord", "C" } }) }) refused = refused && !c.apply(a);
            check(refused && st.log.empty() && st.files.empty(), "an action without a song: " + st.log.dump());
        }
        {   // stored after each change and only then; the view's answer is trackView's; read back; songs kept apart
            SequenceStorage st;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            const std::string request = json { { "analysis", json::parse(A) }, { "seconds", 16.4 }, { "shift", 0 }, { "edits", json::object() } }.dump();
            const std::string tail = ",\"view\":" + btg::trackView(request) + "}";
            check(st.log.empty() && shown(c).at("fix") == none && shown(c).at("scale") == "minorPentatonic" && c.view().size() > tail.size()
                      && c.view().compare(c.view().size() - tail.size(), tail.size(), tail) == 0, "a song without corrections: " + c.view().substr(0, 300));
            // each failure message is built after the apply it checks (a message in the same call may be built first)
            const bool changed = c.apply(act("oneOn")) && st.log.size() == 1
                                 && st.files.at("tracks.json") == text(R"({"name":"a.mp3","seconds":16,"fix":{"shift":1,"edits":{}}})");
            check(changed, "the text after a change: " + st.log.dump());
            st.log = json::array();
            const bool entered = c.apply(act("enterChord", { { "at", 3 }, { "chord", "E" } })) && st.log.size() == 1 && stored(st).at(0).at("fix") == shown(c).at("fix");
            check(entered, "a chord entered: " + st.log.dump());
            st.log = json::array();
            const bool nothing = !c.apply(act("setScale", { { "scale", "minorPentatonic" } })) && !c.apply(act("enterChord", { { "at", 3 }, { "chord", "E" } })) && st.log.empty();
            check(nothing, "an action that changes nothing writes: " + st.log.dump());
            const json fixA = shown(c).at("fix");
            c.load("b.mp3", 8.4, B);
            const bool other = shown(c).at("fix") == none && c.apply(act("tempoDouble")) && stored(st).size() == 2;
            check(other, "another song: " + c.view().substr(0, 200));
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("fix") == fixA, "a song's corrections after another: " + shown(c).at("fix").dump());
            btg::Corrections again(st);
            again.load("a.mp3", 15.6, A);
            check(shown(again).at("fix") == fixA, "read back by a new instance, with a length that rounds alike: " + shown(again).at("fix").dump());
            again.load("a.mp3", 17, A);
            check(shown(again).at("fix") == none, "one name with another length: " + shown(again).at("fix").dump());
            again.load("b.mp3", 8.4, B);
            check(shown(again).at("fix").at("tempo") == 2 && shown(again).at("storage").at("tracks").is_null(), "the second song read back: " + shown(again).at("fix").dump());
        }
        for (const char* how : { "false", "throw" }) { // a write that fails: the correction holds for the run and is named; the next write that holds stores it
            SequenceStorage st;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            c.apply(act("oneOn"));
            const std::string before = st.files.at("tracks.json");
            st.failWrites = how;
            const bool held = c.apply(act("oneOn")) && shown(c).at("fix").at("shift") == 2 && shown(c).at("storage").at("notStored") == true && st.files.at("tracks.json") == before;
            check(held, std::string("a write that fails (") + how + "): " + c.view().substr(0, 200));
            st.failWrites.clear();
            { btg::Corrections other(st); other.load("a.mp3", 16.4, A); check(shown(other).at("fix").at("shift") == 1, "a failed write read back: " + shown(other).at("fix").dump()); }
            const bool next = c.apply(act("tempoHalf")) && shown(c).at("storage").at("notStored") == false && stored(st).at(0).at("fix") == shown(c).at("fix");
            check(next, "the next write: " + st.files.at("tracks.json"));
        }
        {   // a storage that cannot be read: the corrections hold for the run, nothing is written over the text; the next load reads it
            SequenceStorage st;
            st.files["tracks.json"] = text(R"({"name":"a.mp3","seconds":16,"fix":{"shift":3,"edits":{}}})");
            btg::Corrections c(st);
            st.failReads = "throw";
            c.load("a.mp3", 16.4, A);
            st.failReads.clear();
            check(shown(c).at("storage").at("tracks") == "unreadable" && shown(c).at("fix") == none, "unreadable: " + c.view().substr(0, 200));
            const bool held = c.apply(act("oneOn")) && shown(c).at("fix").at("shift") == 1 && shown(c).at("storage").at("notStored") == true && st.log.empty();
            check(held, "written over what could not be read: " + st.log.dump());
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("fix").at("shift") == 3 && shown(c).at("storage").at("tracks").is_null(), "read again: " + c.view().substr(0, 200));
        }
        for (const std::string& damaged : { std::string(R"({"format":"backingtrack-tracks","version":1,"tracks":[{"name":)"), std::string("[]"), std::string("null"),
                                            std::string(R"({"format":"other","version":1,"tracks":[]})"), std::string(R"({"format":"backingtrack-tracks","version":1,"tracks":{}})"),
                                            std::string(R"({"format":"other","version":3,"tracks":[]})") }) { // a version above this one's under another format's name: damaged
            SequenceStorage st; // damaged: kept as tracks.damaged.json before tracks.json is written; a keep that fails writes nothing over it
            st.files["tracks.json"] = damaged;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("storage").at("tracks") == "damaged" && shown(c).at("fix") == none && st.log.empty(), "damaged (" + damaged + "): " + c.view().substr(0, 200));
            st.failName = "tracks.damaged.json";
            const bool notKept = c.apply(act("oneOn")) && shown(c).at("storage").at("notStored") == true && st.files.at("tracks.json") == damaged && !st.files.count("tracks.damaged.json");
            check(notKept, "a damaged text not kept first: " + st.log.dump());
            st.failName.clear();
            st.log = json::array();
            const bool kept = c.apply(act("oneOn")) && st.files.at("tracks.damaged.json") == damaged && stored(st).at(0).at("fix").at("shift") == 2 && shown(c).at("storage").at("tracks") == "damagedKept"
                              && shown(c).at("storage").at("notStored") == false && st.log.size() == 2 && st.log[0][0] == "tracks.damaged.json";
            check(kept, "a damaged text kept: " + st.log.dump());
            st.log = json::array();
            const bool once = c.apply(act("oneOn")) && st.log.size() == 1;
            check(once, "kept twice: " + st.log.dump());
        }
        {   // partly usable: an entry that is no correction is left out, the others read, in the order the core writes them
            SequenceStorage st;
            st.files["tracks.json"] = text(R"(5,{"name":"a.mp3","seconds":16,"fix":{"shift":0.5,"edits":{}}},{"name":"a.mp3","seconds":16,"fix":{"scale":"blues","edits":{"12":"C","4":"D"},"tempo":2,"shift":-2}})");
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("storage").at("tracks").is_null() && c.view().rfind(R"({"fix":{"shift":-2,"tempo":2,"edits":{"4":"D","12":"C"},"scale":"blues"},"scale":"blues",)", 0) == 0,
                  "partly usable: " + c.view().substr(0, 200));
        }
        {   // a newer version: read as far as known, named, kept as tracks.newer.json before the first write over it
            SequenceStorage st;
            const std::string newer = R"({"format":"backingtrack-tracks","version":3,"tracks":[{"name":"a.mp3","seconds":16,"fix":{"shift":2,"edits":{}},"marks":[1]}],"more":true})";
            st.files["tracks.json"] = newer;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("fix").at("shift") == 2 && shown(c).at("storage").at("tracks") == "newer" && shown(c).at("storage").at("version") == 3 && st.log.empty(), "newer: " + c.view().substr(0, 200));
            const bool kept = c.apply(act("oneOn")) && st.files.at("tracks.newer.json") == newer && json::parse(st.files.at("tracks.json")).at("version") == 1
                              && stored(st).at(0).at("fix").at("shift") == 3 && shown(c).at("storage").at("tracks") == "newerKept" && shown(c).at("storage").at("version") == 3;
            check(kept, "newer kept: " + st.log.dump());
            btg::Corrections again(st);
            again.load("a.mp3", 16.4, A);
            check(shown(again).at("storage").at("tracks").is_null() && shown(again).at("fix").at("shift") == 3, "after the newer: " + again.view().substr(0, 200));
        }
        // the fix wave of Phase 8 (the user's word: "Die App soll melden, wenn das Profil aus einer neueren Version stammt"): a newer version in a shape this version cannot
        // read is named newer with its version, none of its entries read, and kept as tracks.newer.json before the first write over it
        for (const std::string& newer : { std::string(R"({"format":"backingtrack-tracks","version":3,"tracks":{"a.mp3":{}}})"), std::string(R"({"format":"backingtrack-tracks","version":3})") }) {
            SequenceStorage st;
            st.files["tracks.json"] = newer;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            const json named = shown(c).at("storage");
            const bool kept = named.at("tracks") == "newer" && named.at("version") == 3 && shown(c).at("fix") == none && st.log.empty() && c.apply(act("oneOn"))
                              && st.files.count("tracks.newer.json") && st.files.at("tracks.newer.json") == newer && stored(st).at(0).at("fix").at("shift") == 1
                              && shown(c).at("storage").at("tracks") == "newerKept";
            check(kept, "a newer text this version cannot read (" + newer + "): named " + named.dump() + ", written " + st.log.dump());
        }
        const json entries = { { "btg.track.a.mp3.16", R"({"shift":1,"edits":{"4":"C"},"scale":"blues"})" }, { "btg.track.b.mp3.8", R"({"edits":{},"shift":0,"tempo":2})" },
                               { "btg.track.c.mp3.9", "{" }, { "btg.track.d.mp3.9", "null" }, { "btg.track.e.mp3.9", R"({"shift":0.5,"edits":{}})" },
                               { "btg.track.f.mp3.09", R"({"shift":1,"edits":{}})" }, { "btg.track.7", R"({"shift":1,"edits":{}})" }, { "btg.video", "on" }, { "backingtrack.lang", "de" } };
        const json firstSaid = { { "btg.track.a.mp3.16", "taken" }, { "btg.track.b.mp3.8", "taken" }, { "btg.track.c.mp3.9", "damaged" }, { "btg.track.d.mp3.9", "damaged" },
                                 { "btg.track.e.mp3.9", "damaged" } };
        {   // taken, damaged, not said; read back; nothing twice; the next change ends what the view says of it
            SequenceStorage st;
            btg::Corrections c(st);
            const bool taken = legacy(c, entries) == firstSaid && st.log.size() == 1 && stored(st).size() == 2;
            check(taken, "the take-over: " + c.view().substr(0, 300));
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("fix") == json { { "shift", 1 }, { "edits", { { "4", "C" } } }, { "scale", "blues" } } && shown(c).at("legacy").is_null(), "taken, read back: " + c.view().substr(0, 200));
            st.log = json::array();
            json twice = firstSaid;
            twice["btg.track.a.mp3.16"] = twice["btg.track.b.mp3.8"] = "stored";
            const bool notTwice = legacy(c, entries) == twice && st.log.empty();
            check(notTwice, "taken twice: " + c.view().substr(0, 300));
            c.apply(act("oneBack"));
            check(shown(c).at("legacy").is_null() && stored(st).at(0).at("fix").at("shift") == 0, "a change after the take-over: " + c.view().substr(0, 300));
            check(!c.apply(act("importLegacy")) && !c.apply(act("importLegacy", { { "entries", json::array() } })) && !c.apply(act("importLegacy", { { "entries", { { "btg.track.a.mp3.16", 5 } } } })),
                  "a take-over that is not valid");
            const bool nothingSaid = legacy(c, { { "btg.video", "on" } }) == json::object();
            check(nothingSaid, "nothing to take: " + c.view().substr(0, 200));
        }
        {   // nothing over a stored correction
            SequenceStorage st;
            st.files["tracks.json"] = text(R"({"name":"a.mp3","seconds":16,"fix":{"shift":5,"edits":{}}})");
            const std::string before = st.files.at("tracks.json");
            btg::Corrections c(st);
            const json said = legacy(c, { { "btg.track.a.mp3.16", R"({"shift":1,"edits":{}})" } });
            check(said == json { { "btg.track.a.mp3.16", "stored" } } && st.files.at("tracks.json") == before && st.log.empty(), "over a stored correction: " + said.dump());
        }
        {   // a write that fails, a storage that cannot be read, a damaged tracks.json: nothing taken, nothing written, and the next try takes
            SequenceStorage st;
            btg::Corrections c(st);
            json failed = firstSaid;
            failed["btg.track.a.mp3.16"] = failed["btg.track.b.mp3.8"] = "failed";
            st.failWrites = "false";
            const bool refused = legacy(c, entries) == failed && st.files.empty();
            check(refused, "a take-over whose write fails: " + c.view().substr(0, 300));
            st.failWrites = "throw";
            check(legacy(c, entries) == failed && st.files.empty(), "a take-over whose write throws");
            st.failWrites.clear();
            st.failReads = "throw";
            check(legacy(c, entries) == failed && st.files.empty(), "a take-over on a storage that cannot be read");
            st.failReads.clear();
            st.files["tracks.json"] = "x";
            const bool overDamaged = legacy(c, entries) == failed && st.files.size() == 1 && st.files.at("tracks.json") == "x";
            check(overDamaged, "a take-over over a damaged tracks.json: " + json(st.files).dump());
            st.files.clear();
            check(legacy(c, entries) == firstSaid, "the next try");
        }
        {   // the song shown: taken, it shows them; with corrections not stored, or a load that found a problem, its entry is not taken
            SequenceStorage st;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            const bool shownTaken = legacy(c, entries).at("btg.track.a.mp3.16") == "taken" && shown(c).at("fix").at("shift") == 1 && shown(c).at("scale") == "blues";
            check(shownTaken, "the song shown, taken: " + c.view().substr(0, 200));
            SequenceStorage st2;
            btg::Corrections d(st2);
            d.load("a.mp3", 16.4, A);
            st2.failWrites = "false";
            d.apply(act("tempoHalf"));
            st2.failWrites.clear();
            const json said = legacy(d, entries);
            check(said.at("btg.track.a.mp3.16") == "failed" && said.at("btg.track.b.mp3.8") == "taken" && shown(d).at("fix").at("tempo") == 0.5 && stored(st2).size() == 1,
                  "the song shown with corrections not stored: " + said.dump());
            SequenceStorage st3;
            st3.files["tracks.json"] = "x";
            btg::Corrections e(st3);
            e.load("z.mp3", 16.4, A);
            const bool doubtful = legacy(e, entries).at("btg.track.b.mp3.8") == "failed" && st3.files.size() == 1;
            check(doubtful, "a load that found a problem: " + e.view().substr(0, 200));
            // the fix wave of Phase 8: once the damaged or newer text is kept aside, tracks.json is this version's again, and the take-over takes
            for (const std::string& kept : { std::string("x"), std::string(R"({"format":"backingtrack-tracks","version":3,"tracks":[]})") }) {
                SequenceStorage st4;
                st4.files["tracks.json"] = kept;
                btg::Corrections f(st4);
                f.load("z.mp3", 16.4, A);
                f.apply(act("oneOn"));
                const json afterKeep = legacy(f, entries);
                check(shown(f).at("storage").at("tracks") == (kept == "x" ? "damagedKept" : "newerKept") && afterKeep.at("btg.track.b.mp3.8") == "taken",
                      "the take-over after a kept text (" + kept + "): " + afterKeep.dump() + " " + f.view().substr(0, 200));
            }
        }
        {   // displays: the request's scale the one in force; without a song the request as it is
            SequenceStorage st;
            btg::Corrections c(st);
            const json request = { { "key", { { "root", "A" }, { "mode", "minor" } } }, { "scale", "minorPentatonic" }, { "chords", { "Am", "C" } }, { "current", "Am" }, { "next", "C" } };
            json blues = request;
            blues["scale"] = "blues";
            check(c.displays(request.dump()) == btg::chordDisplays(request.dump()), "displays without a song");
            c.load("a.mp3", 16.4, A);
            check(c.displays(blues.dump()) == btg::chordDisplays(request.dump()), "displays with the analysis's scale");
            c.apply(act("setScale", { { "scale", "blues" } }));
            check(c.displays(request.dump()) == btg::chordDisplays(blues.dump()) && c.displays(request.dump()) != btg::chordDisplays(request.dump()), "displays with the scale chosen");
        }
        // the chords entered move with their bars when the "one" or the tempo is moved, and the way back restores them
        const auto labels = [&](const btg::Corrections& c) { // { <first beat of a bar>: its label }
            const json view = shown(c).at("view");
            json out = json::object();
            for (const json& b : view.at("bars")) out[std::to_string(b.at("first").get<int>())] = b.at("label");
            return out;
        };
        {
            SequenceStorage st;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            const auto after = [&](const char* name) { c.apply(act(name)); return labels(c); };
            const auto enter = [&](double at, const char* chord) { c.apply(act("enterChord", { { "at", at }, { "chord", chord } })); };
            const json plain = labels(c);
            enter(3, "E");
            const json entered = shown(c).at("fix"), withE = labels(c);
            json moved = after("oneOn");
            check(moved.at("5") == "E" && moved.at("1") == "Am F" && moved.at("9") == "C G" && moved.at("0") == "Am", "the \"one\" moved on: " + moved.dump());
            check(shown(c).at("fix") == json { { "shift", 1 }, { "edits", json::object() }, { "earlier", { entered } } } && stored(st).at(0).at("fix") == shown(c).at("fix"),
                  "the \"one\" moved on, stored: " + shown(c).at("fix").dump());
            { btg::Corrections again(st); again.load("a.mp3", 16.4, A); check(labels(again) == moved && shown(again).at("fix") == shown(c).at("fix"), "read back: " + again.view().substr(0, 300)); }
            moved = after("oneBack");
            check(moved == withE && shown(c).at("fix") == entered, "the \"one\" moved on and back: " + shown(c).at("fix").dump());
            moved = after("oneBack");
            check(moved.at("3") == "E" && moved.at("7") == "F C", "the \"one\" moved back: " + moved.dump());
            moved = after("oneBack");
            check(moved.at("2") == "E", "the \"one\" moved back twice: " + moved.dump());
            after("oneBack");
            moved = after("oneBack");
            check(moved == withE, "the \"one\" moved a whole bar round: " + moved.dump());
            c.apply(act("reset"));
            check(labels(c) == plain && shown(c).at("fix") == none, "discarded: " + shown(c).at("fix").dump());
            enter(3, "E");
            moved = after("tempoHalf");
            check(moved.at("0") == "Am E" && moved.at("4") == "C G", "counted at half: " + moved.dump());
            moved = after("tempoDouble");
            check(moved == withE && shown(c).at("fix") == json { { "shift", 0 }, { "tempo", 1 }, { "edits", { { "4", "E" } } } }, "at half and back: " + shown(c).at("fix").dump());
            moved = after("tempoDouble");
            check(moved.at("8") == "E" && moved.at("12") == "E" && moved.at("4") == "Am" && moved.at("16") == "C", "counted at double: " + moved.dump());
            enter(3, "B"); // over the first half of the bar entered before
            check(labels(c).at("8") == "B" && labels(c).at("12") == "E", "entered over an earlier one: " + labels(c).dump());
            moved = after("oneOn");
            check(moved.at("9") == "B" && moved.at("13") == "E", "two layers moved: " + moved.dump());
            c.apply(act("reset"));
            for (const char* name : { "oneOn", "tempoDouble", "oneBack", "tempoHalf" }) c.apply(act(name));
            check(!shown(c).at("fix").contains("earlier"), "moved without a chord entered: " + shown(c).at("fix").dump());
            json dropped = json::parse(A); // a beat dropped in the second bar: the bars after it lie a beat earlier, and the chord still fills one bar
            dropped["bars"] = { 0, 4, 7, 11, 15, 19, 23, 27 };
            c.load("d.mp3", 16.4, dropped.dump());
            enter(4.2, "E"); // the bar from beat 7 on
            check(labels(c).at("7") == "E", "entered after a dropped beat: " + labels(c).dump());
            moved = after("oneBack");
            check(moved.at("3") == "Am F" && moved.at("7") == "E" && moved.at("10").get<std::string>().find('E') == std::string::npos, "moved back after a dropped beat: " + moved.dump());
        }
        // half bars, no chord ("N.C.") and as detected ("="): entered, stored in the shortest form, moved with their bars and back
        const auto enterIn = [&](btg::Corrections& c, double at, const std::string& chord, const json& half = json(), const json& others = json()) {
            json fields { { "at", at }, { "chord", chord } };
            if (!half.is_null()) fields["half"] = half;
            if (!others.is_null()) fields["others"] = others;
            return c.apply(act("enterChord", fields));
        };
        const auto editsOf = [&](const btg::Corrections& c) { return shown(c).at("fix").at("edits"); };
        {
            SequenceStorage st;
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            const auto after = [&](const char* name) { c.apply(act(name)); return labels(c); };
            const json plain = labels(c);
            check(enterIn(c, 3, "E", 2) && labels(c).at("4") == "F E" && editsOf(c) == json { { "4", ". E" } }, "the second half: " + shown(c).at("fix").dump());
            const json withHalf = labels(c), halfFix = shown(c).at("fix");
            { btg::Corrections again(st); again.load("a.mp3", 16.4, A); check(again.view() == c.view(), "a half read back: " + again.view().substr(0, 300)); }
            json moved = after("oneOn");
            check(moved.at("5") == "F E" && moved.at("1") == "Am F", "a half, the \"one\" moved on: " + moved.dump());
            check(after("oneBack") == withHalf && shown(c).at("fix") == halfFix, "a half, the \"one\" moved on and back: " + shown(c).at("fix").dump());
            moved = after("tempoHalf");
            check(moved.at("0") == "Am F E", "a half, counted at half: " + moved.dump());
            check(after("tempoDouble") == withHalf, "a half, counted at half and back: " + labels(c).dump());
            moved = after("tempoDouble");
            check(moved.at("4") == "Am" && moved.at("8") == "F" && moved.at("12") == "E" && moved.at("16") == "C", "a half, counted at double: " + moved.dump());
            check(after("tempoHalf") == withHalf, "a half, counted at double and back: " + labels(c).dump());
            check(enterIn(c, 3, "Am", 1) && labels(c).at("4") == "Am E" && editsOf(c) == json { { "4", "Am E" } }, "both halves: " + shown(c).at("fix").dump());
            check(enterIn(c, 3, "E", 1) && editsOf(c) == json { { "4", "E" } }, "two equal halves are a whole bar: " + shown(c).at("fix").dump());
            check(enterIn(c, 3, "C7", 1) && editsOf(c) == json { { "4", "C7 E" } }, "a half of a bar entered whole: " + shown(c).at("fix").dump());

            c.apply(act("reset"));
            check(enterIn(c, 3, "N.C.") && labels(c).at("4") == "N.C." && after("oneOn").at("5") == "N.C.", "no chord: " + labels(c).dump());
            c.apply(act("reset"));
            enterIn(c, 3, "E");
            check(enterIn(c, 3, "=") && shown(c).at("fix") == none && labels(c) == plain, "as detected, with nothing below: " + shown(c).at("fix").dump());
            st.log = json::array();
            check(!enterIn(c, 3, "=") && st.log.empty(), "as detected where nothing was entered");
            enterIn(c, 3, "E", 2);
            check(!enterIn(c, 3, "=", 1) && enterIn(c, 3, "=", 2) && shown(c).at("fix") == none, "one half as detected: " + shown(c).at("fix").dump());

            // over chords entered before the "one" was moved
            enterIn(c, 3, "E");
            const json withE = labels(c);
            after("oneOn");
            check(enterIn(c, 3.2, "=") && labels(c).at("5") == "F C" && editsOf(c) == json { { "5", "=" } }, "as detected over an earlier chord: " + shown(c).at("fix").dump());
            check(!enterIn(c, 3.2, "="), "as detected twice");
            check(after("oneBack") == plain, "as detected over an earlier chord, moved back: " + labels(c).dump());
            c.apply(act("reset"));
            enterIn(c, 3, "E");
            after("oneOn");
            check(enterIn(c, 3.2, "B", 1) && labels(c).at("5") == "B E" && editsOf(c) == json { { "5", "B ." } }, "a half over an earlier chord: " + shown(c).at("fix").dump());
            check(enterIn(c, 3.2, "=", 2) && labels(c).at("5") == "B F C" && editsOf(c) == json { { "5", "B =" } }, "a half as detected over an earlier chord: " + labels(c).dump());
            check(enterIn(c, 3.2, "=", 1) && editsOf(c) == json { { "5", "=" } }, "both halves as detected: " + shown(c).at("fix").dump());
            c.apply(act("reset"));
            after("tempoHalf");
            enterIn(c, 0.6, "E", 2); // counted at half the second half is the second bar as found, at double its third and fourth
            check(labels(c).at("0") == "Am E" && after("tempoDouble") == withE, "a half counted at half, as found: " + labels(c).dump());
            moved = after("tempoDouble");
            check(moved.at("4") == "Am" && moved.at("8") == "E" && moved.at("12") == "E" && moved.at("16") == "C", "a half counted at half, at double: " + moved.dump());
            c.apply(act("reset"));

            // the spelling follows the key, stored is what was entered
            enterIn(c, 3, "Db", 1);
            enterIn(c, 3, "Gb", 2);
            c.apply(act("setKey", { { "key", { { "root", "E" }, { "mode", "major" } } } }));
            check(labels(c).at("4") == "C# F#" && editsOf(c) == json { { "4", "Db Gb" } }, "two halves in the key's spelling: " + labels(c).dump());
            c.apply(act("reset"));

            // refused: nothing changes, nothing is written
            st.log = json::array();
            bool refused = !enterIn(c, 3, "C Am", 1) && !enterIn(c, 3, "", 1) && !enterIn(c, 3, ".") && !enterIn(c, 3, ".", 1);
            for (const json& half : { json(0), json(3), json(1.5), json("1"), json(true) }) refused = refused && !enterIn(c, 3, "C", half);
            check(refused && st.log.empty() && labels(c) == plain, "a half that is none: " + st.log.dump());
            after("oneOn"); // a bar of one beat in front, one of three at the end
            st.log = json::array();
            check(!enterIn(c, 0.6, "C", 1) && !enterIn(c, 16.2, "C", 2) && st.log.empty(), "a half of a short bar: " + shown(c).at("fix").dump());
            check(enterIn(c, 0.6, "Dm") && enterIn(c, 16.2, "Em") && labels(c).at("0") == "Dm" && labels(c).at("29") == "Em", "short bars entered whole: " + labels(c).dump());

            // every kind on every root, as the key spells it
            c.apply(act("reset"));
            bool every = true;
            const json roots = shown(c).at("barChords");
            for (int root = 0; root < 12; ++root)
                for (const char* kind : { "", "m", "7", "m7", "maj7", "sus4", "sus2", "5", "6", "m6", "add9", "9", "m9", "maj9", "dim", "dim7", "m7b5", "aug" }) {
                    const std::string name = roots.at(root).get<std::string>() + kind;
                    enterIn(c, 3, name);
                    const json seen = json::parse(c.displays(json { { "key", { { "root", "A" }, { "mode", "minor" } } }, { "chords", { name } }, { "current", name }, { "next", nullptr } }.dump()));
                    const bool ok = labels(c).at("4") == name && seen.at("name") == name && !seen.at("notes").is_null();
                    if (!ok) std::printf("tracks: %s: %s\n", name.c_str(), seen.at("name").dump().c_str());
                    every = every && ok;
                }
            check(every, "every kind on every root");
            const json key { { "root", "A" }, { "mode", "minor" } };
            check(btg::chordDisplays(json { { "key", key }, { "scale", "minorPentatonic" }, { "chords", { "Am", "N.C." } }, { "current", "N.C." }, { "next", "Am" } }.dump())
                      == btg::chordDisplays(json { { "key", key }, { "scale", "minorPentatonic" }, { "chords", { "Am" } }, { "current", nullptr }, { "next", "Am" } }.dump()), "no chord on the displays");
        }
        for (const auto& [per, halves] : { std::pair { 3, false }, { 5, false }, { 6, true }, { 12, true } }) { // which meters have halves
            SequenceStorage st;
            btg::Corrections c(st);
            json other = json::parse(A);
            other["beatsPerBar"] = per;
            other["meter"] = std::to_string(per) + (per > 5 ? "/8" : "/4");
            other["bars"] = json::array();
            for (int b = 0; b < 32; b += per) other["bars"].push_back(b);
            c.load("a.mp3", 16.4, other.dump());
            const std::string what = "halves in bars of " + std::to_string(per) + ": ";
            check(enterIn(c, 0.6, "E", 2) == halves && st.log.empty() == !halves, what + shown(c).at("fix").dump());
            if (halves) check(labels(c).at("0") == (per == 6 ? "Am E" : "Am F E"), what + labels(c).dump());
        }
        const auto forWindow = [](const btg::Corrections& c) { return json::parse(c.chords()); }; // what the chord window needs, per bar
        {   // per bar and per half: what stands, what was read, what is entered by hand, how many other rounds of the part hold the same there; a chord entered in all of them
            const std::string P = song({ "Am", "F", "C", "G", "Am", "Dm", "C", "G", "Am", "F", "C", "G", "Am", "F", "C", "G" });
            SequenceStorage st;
            btg::Corrections c(st);
            check(c.chords() == "[]", "the chord window without a song: " + c.chords());
            c.load("p.mp3", 32.4, P);
            const json plain = labels(c), found = forWindow(c);
            const auto entry = [](const json& now, const json& read, const json& hand, const json& others) { return json { { "now", now }, { "read", read }, { "hand", hand }, { "others", others } }; };
            check(found.size() == 16 && found.at(1) == entry({ "F", "F", "F" }, { "F", "F", "F" }, { false, false, false }, { 2, 2, 2 }) && found.at(5).at("others") == json { 0, 0, 0 },
                  "the chord window: " + found.dump().substr(0, 400));
            check(enterIn(c, 3, "Fm7", json(), true), "a chord in every round");
            json now = labels(c);
            check(now.at("4") == "Fm7" && now.at("36") == "Fm7" && now.at("52") == "Fm7" && now.at("20") == "Dm" && editsOf(c).size() == 3, "a chord in every round: " + editsOf(c).dump());
            check(forWindow(c).at(9) == entry({ "Fm7", "Fm7", "Fm7" }, { "F", "F", "F" }, { true, true, true }, { 2, 2, 2 }), "the chord window, entered: " + forWindow(c).at(9).dump());
            check(enterIn(c, 3, "=", json(), true) && shown(c).at("fix") == none && labels(c) == plain, "as detected in every round: " + shown(c).at("fix").dump());
            check(enterIn(c, 3, "C7", 2, true) && editsOf(c) == json { { "4", ". C7" }, { "36", ". C7" }, { "52", ". C7" } }, "a half in every round: " + editsOf(c).dump());
            check(forWindow(c).at(1) == entry({ "F C7", "F", "C7" }, { "F", "F", "F" }, { true, false, true }, { 2, 2, 2 }), "the chord window, a half: " + forWindow(c).at(1).dump());
            check(enterIn(c, 3, "Dm") && forWindow(c).at(5).at("others") == json { 1, 1, 1 } && enterIn(c, 20, "Bb", json(), false) && labels(c).at("4") == "Dm", "one bar of several: " + editsOf(c).dump());
            c.apply(act("reset"));
            enterIn(c, 3, "Dm"); // the third round's bar holds the analysis's Dm: as detected goes only where a chord was entered
            check(enterIn(c, 3, "=", json(), true) && shown(c).at("fix") == none, "as detected goes where a chord was entered: " + shown(c).at("fix").dump());
            st.log = json::array();
            check(!enterIn(c, 3, "C", json(), 1) && !enterIn(c, 3, "C", json(), "yes") && st.log.empty(), "others that is no truth value");
            c.apply(act("setKey", { { "key", { { "root", "F" }, { "mode", "major" } } } }));
            enterIn(c, 3, "A#");
            check(forWindow(c).at(1).at("now") == json { "Bb", "Bb", "Bb" }, "the chord window in the key's spelling: " + forWindow(c).at(1).dump());
            c.apply(act("reset"));
            c.apply(act("oneOn")); // a bar of one beat in front: no halves
            check(forWindow(c).at(0) == entry({ "Am" }, { "Am" }, { false }, { 0 }) && forWindow(c).at(1).at("read") == json { "Am F", "Am", "Am F" }, "the chord window, a short bar: " + c.chords().substr(0, 300));
            c.load("b.mp3", 16.4, song({ "Am", "F", "C", "G", "Dm", "E", "B", "Bb" })); // nothing repeats
            bool free = true;
            for (const json& bar : forWindow(c)) free = free && bar.at("others") == json { 0, 0, 0 };
            check(free, "the chord window in a part without a pattern: " + c.chords().substr(0, 300));
            json silent = json::parse(P);
            silent["chords"] = json::array();
            c.load("c.mp3", 32.4, silent.dump());
            check(c.chords() == "[]", "the chord window, an analysis without chords: " + c.chords());
        }
        {   // a text of three names (no version wrote one) is one name, as before
            SequenceStorage st;
            st.files["tracks.json"] = text(R"({"name":"a.mp3","seconds":16,"fix":{"shift":0,"edits":{"4":"C Am Dm","8":"Gm7 C"}}})");
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            check(labels(c).at("4") == "C Am Dm" && labels(c).at("8") == "Gm7 C" && shown(c).at("view").at("bars").at(1).at("beats").size() == 4, "texts of an older version: " + labels(c).dump());
            check(enterIn(c, 3, "E", 1) && editsOf(c).at("4") == "E .", "a half over three names: " + shown(c).at("fix").dump());
        }
        for (const char* bad : { "5", "[5]", R"([{"shift":0.5,"edits":{"4":"E"}}])", R"([{"shift":0,"tempo":3,"edits":{"4":"E"}}])", R"([{"shift":0,"edits":{"x":"E"}}])", R"([{"shift":0,"edits":{"4":5}}])" }) {
            SequenceStorage st;
            st.files["tracks.json"] = text((std::string(R"({"name":"a.mp3","seconds":16,"fix":{"shift":1,"edits":{},"earlier":)") + bad + "}}").c_str());
            btg::Corrections c(st);
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("fix") == none, std::string("earlier chords that are none (") + bad + "): " + shown(c).at("fix").dump());
        }
        {   // the key chosen: the scale follows its mode, the chords stay; the recognised key chosen again is none
            SequenceStorage st;
            btg::Corrections c(st);
            const auto setKey = [&](const char* root, const char* mode) { return c.apply(act("setKey", { { "key", { { "root", root }, { "mode", mode } } } })); };
            c.load("a.mp3", 16.4, A);
            const json before = labels(c);
            check(!setKey("A", "minor") && st.log.empty(), "the recognised key chosen: " + st.log.dump());
            const bool chosen = setKey("C", "major") && shown(c).at("fix") == json { { "shift", 0 }, { "edits", json::object() }, { "key", { { "root", "C" }, { "mode", "major" } } } }
                                && shown(c).at("scale") == "majorPentatonic" && labels(c) == before && stored(st).at(0).at("fix") == shown(c).at("fix");
            check(chosen, "a key chosen: " + c.view().substr(0, 300));
            { btg::Corrections again(st); again.load("a.mp3", 16.4, A); check(again.view() == c.view(), "the key read back: " + again.view().substr(0, 300)); }
            const json request = { { "key", { { "root", "A" }, { "mode", "minor" } } }, { "scale", "minorPentatonic" }, { "chords", { "Am", "C" } }, { "current", "Am" }, { "next", "C" } };
            json inC = request;
            inC["key"] = { { "root", "C" }, { "mode", "major" } };
            inC["scale"] = "majorPentatonic";
            check(c.displays(request.dump()) == btg::chordDisplays(inC.dump()), "displays in the key chosen");
            check(!setKey("C", "major"), "the key in force chosen again");
            check(setKey("D", "dorian") && shown(c).at("scale") == "dorian", "a dorian key: " + c.view().substr(0, 300));
            check(setKey("E", "minor") && shown(c).at("scale") == "minorPentatonic", "a minor key: " + c.view().substr(0, 300));
            c.apply(act("setScale", { { "scale", "blues" } }));
            check(setKey("G", "minor") && shown(c).at("scale") == "blues", "a scale chosen, another root: " + c.view().substr(0, 300));
            check(setKey("G", "major") && shown(c).at("scale") == "majorPentatonic" && !shown(c).at("fix").contains("scale"), "a scale chosen, another mode: " + c.view().substr(0, 300));
            check(setKey("A", "minor") && shown(c).at("fix") == none, "back to the recognised key: " + c.view().substr(0, 300));
            setKey("C", "major");
            c.apply(act("oneOn"));
            check(shown(c).at("fix").at("key").at("root") == "C", "the key after the \"one\" moved: " + c.view().substr(0, 300));
            c.apply(act("reset"));
            check(shown(c).at("fix") == none && shown(c).at("scale") == "minorPentatonic", "the key discarded: " + c.view().substr(0, 300));
            const std::string held = c.view();
            bool refused = !setKey("H", "minor") && !setKey("C#", "minor") && !setKey("C", "phrygian") && !setKey("C", "x") && !c.apply(act("setKey"));
            for (const json& bad : { json(5), json("C"), json { { "root", "C" } }, json { { "root", 5 }, { "mode", "major" } } }) refused = refused && !c.apply(act("setKey", { { "key", bad } }));
            check(refused && c.view() == held, "a key that is none: " + c.view().substr(0, 300));
            json sharp = json::parse(A);
            sharp["key"]["root"] = "C#"; // the analysis's spelling; the page's select has Db
            c.load("s.mp3", 16.4, sharp.dump());
            check(!setKey("Db", "minor") && setKey("D", "minor") && setKey("Db", "minor") && shown(c).at("fix") == none, "the recognised key by its other name: " + c.view().substr(0, 300));
            st.files["tracks.json"] = text(R"({"name":"a.mp3","seconds":16,"fix":{"shift":1,"edits":{},"key":{"root":"H","mode":"minor"}}})");
            c.load("a.mp3", 16.4, A);
            check(shown(c).at("fix") == none, "a stored key that is none: " + shown(c).at("fix").dump());
        }
        {   // the chords' names follow the key, and one chord under two names is one: the analysis names its roots one way, the wheel and the list the key's
            SequenceStorage st;
            btg::Corrections c(st);
            const auto in = [&](const char* root, const char* mode, const std::vector<std::string>& bars) {
                json a = json::parse(song(bars));
                a["key"] = { { "root", root }, { "mode", mode } };
                c.load(std::string(root) + mode, 16.4, a.dump());
                return shown(c);
            };
            const auto names = [](const json& v) {
                std::string out;
                for (const json& b : v.at("view").at("bars")) out += (out.empty() ? "" : " | ") + b.at("label").get<std::string>();
                return out;
            };
            json v = in("F", "minor", { "Fm", "C#maj7", "Ab", "Eb" });
            check(names(v) == "Fm | Dbmaj7 | Ab | Eb" && v.at("view").at("changes").at(1).at("chord") == "Dbmaj7", "f minor: " + names(v));
            v = in("E", "major", { "E", "Abm", "A", "B", "E", "Abm", "A", "B" });
            check(names(v) == "E | G#m | A | B | E | G#m | A | B" && v.at("view").at("legend").at(0).at("pattern") == json { "E", "G#m", "A", "B" }, "E major: " + v.at("view").at("legend").dump());
            const json list = v.at("barChords");
            check(list.size() == 24 && list.at(8) == "G#" && list.at(20) == "G#m" && list.at(0) == "C" && list.at(12) == "Cm", "the list of E major: " + list.dump());
            // the wheel's name for the bar's own chord, and the analysis's for the next bar: no second chord
            c.apply(act("enterChord", { { "at", 3.0 }, { "chord", "G#m" } }));
            c.apply(act("enterChord", { { "at", 5.0 }, { "chord", "Abm" } }));
            v = shown(c);
            check(names(v) == "E | G#m | G#m | B | E | G#m | A | B" && v.at("view").at("changes").size() == 7, "entered under both names: " + names(v) + " " + std::to_string(v.at("view").at("changes").size()));
            // another key chosen: the names follow at once
            c.apply(act("setKey", { { "key", { { "root", "Ab" }, { "mode", "minor" } } } }));
            check(names(shown(c)).find("Abm") != std::string::npos && shown(c).at("barChords").at(8) == "Ab", "a flat key chosen: " + names(shown(c)));
            // an analysis without a key: as it was read
            json bare = json::parse(song({ "Abm", "C#" }));
            bare.erase("key");
            c.load("bare", 4.4, bare.dump());
            check(names(shown(c)) == "Abm | C#" && shown(c).at("barChords").at(1) == "C#", "without a key: " + shown(c).dump().substr(0, 200));
        }
    } catch (const std::exception& error) { std::printf("FAIL: the check of the corrections' storage threw: %s\n", error.what()); ++tracksWrong; }
    std::printf("tracks: %d of %d checks wrong (the corrections of the own songs' page in tracks.json: stored at each change, read back, songs kept apart, failed writes, unreadable,"
                " damaged and newer texts, the take-over, displays, the chords through a move of the \"one\" and the tempo, the key)\n", tracksWrong, tracksChecks);
    // the replace check ran inside the sequences (playSession); a key it never met was not proven
    std::set<std::string> kinds; // setTimbre/<path> and setRhythmKnob/<knob> by their action, editPart's by field
    for (const std::string& key : replaceMet) kinds.insert(key.rfind("editPart/", 0) == 0 ? key : key.substr(0, key.find('/')));
    std::string met;
    for (const std::string& kind : kinds) met += (met.empty() ? "" : ", ") + kind;
    const bool replaceUnmet = kinds.size() != 6;
    std::printf("replace: %lld of %lld checks wrong (an action and, directly after it, a newer one of its replaceKey give what the newer alone gives; "
                "%zu keys of the kinds %s)\n", replaceWrong, replaceChecks, replaceMet.size(), met.c_str());
    if (replaceUnmet) std::printf("FAIL: the replace check met %zu kinds of key, the core gives 6 (setTimbre, setRhythmKnob, editPart level, density, transition, setTunable)\n", kinds.size());
    int untested = 0; // a function of the table that the file brings no case for was not checked
    for (const auto& entry : FUNCTIONS) if (!seen.count(entry.first)) { std::printf("no case for %s in %s\n", entry.first.c_str(), argv[1]); ++untested; }
    if (!accept) { // --accept compares no case: these counters would read 0 of 0
        std::printf("displays: %lld of %lld cases wrong (chordDisplays: what the displays of the own songs' page show, against the frozen cases);"
                    " %.3f ms per call, the longest %.3f ms\n", displaysWrong, displaysChecks, displaysChecks ? displaysMs / static_cast<double>(displaysChecks) : 0.0, displaysLongest);
        std::printf("songs: %lld of %lld cases wrong (trackView: the bars, chord changes, parts and tempo of the own songs' page, against the frozen cases);"
                    " %.3f ms per call, the longest %.3f ms (a request of %zu bytes)\n", songsWrong, songsChecks, songsChecks ? songsMs / static_cast<double>(songsChecks) : 0.0, songsLongest,
                    songsLongestBytes);
        std::printf("corrections: %lld of %lld cases wrong (Corrections: the corrections of the own songs' page and its view after each step, against the frozen cases)\n",
                    correctionsWrong, correctionsChecks);
        std::printf("logic: functions %zu, cases %zu, identical %lld, close %lld, different %lld\n", FUNCTIONS.size(), read, identical, close, different);
        std::printf("renderString: %lld of %d cases close, passed by the ruled exception (a C runtime function's last bit against V8's)\n", closeString, seen["renderString"]);
    }
    // A close is a difference in the last bits (possibly another platform's math library): it fails too. An exception has to be ruled
    // by the owner and named here (function and field, from the line above), not passed.
    if (close) std::printf("FAIL: %lld case(s) are only close, not bit for bit: a difference in the last bits, possibly another platform's math library; ruled exceptions are named in this test\n", close);
    if (!accept) std::printf("frozen: %zu cases checked of the %zu the set was frozen from, in the files of %s\n", read, frozenOf, argv[1]);
    if (structural) std::printf("FAIL: %d frozen file(s) or case(s) are not what they must be\n", structural);
    const bool failed = different || untested || close || deepWrong || seedWrong || styleWrong || shapesWrong || ledWrong || fullnessWrong || bandFieldWrong || keysFieldWrong || doubleWrong || namWrong || synthWrong || formWrong || outsideKeyWrong || progressionsWrong || storageWrong || viewWrong || outsideWrong || profileDepthWrong || replaceWrong || replaceUnmet
                        || derivedWrong || (derivedChecks == 0 && !accept) || legacyWrong || sharesWrong || tunablesWrong || ampsWrong || tracksWrong || generatorWrong || blocksOrderWrong || blocksWrong || codeOptionsWrong || spanWrong || codeSessionWrong || codeStorageWrong || holdsWrong
                        || progressionListWrong || partProgressionsWrong || progressionCountWrong || progressionStartsWrong
                        || outsideChordsWrong || guideWrong || guideSessionWrong || previewWrong || structural;
    if (accept) { // the frozen cases of the core as it is now; nothing is written when anything but a case's result is wrong
        if (failed) { std::printf("accept: something else than a frozen result is wrong: nothing written\n"); return 1; }
        size_t entries = 0, files = 0;
        for (const auto& [fn, set] : collected) {
            const std::string text = fileText(fn, set);
            std::ifstream old(acceptedFile.at(fn), std::ios::binary);
            const bool same = text == std::string((std::istreambuf_iterator<char>(old)), std::istreambuf_iterator<char>());
            const auto& at = acceptedAt[fn];
            if (!at.empty()) {
                std::printf("accept: %s: %zu of %zu entries changed", fn.c_str(), at.size(), set.entries.size());
                for (size_t k = 0; k < at.size() && k < 3; ++k) std::printf("%s %s", k ? ";" : ":", at[k].c_str());
                std::printf("\n");
            }
            entries += at.size();
            if (same) continue;
            if (!writeText(acceptedFile.at(fn), text)) { std::printf("accept: cannot write %s\n", acceptedFile.at(fn).c_str()); return 1; }
            ++files;
        }
        if (files == 0) std::printf("accept: nothing changed: %zu cases of %zu files read, the files keep their bytes\n", read, collected.size());
        else std::printf("accept: %zu of %zu cases changed, %zu of %zu files rewritten\n", entries, read, files, collected.size());
        return 0;
    }
    return failed ? 1 : 0;
}
