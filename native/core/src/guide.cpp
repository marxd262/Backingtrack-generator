#include "guide.h"

#include "harmony.h"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace btg::detail {
namespace {

int mod12(int v) { return ((v % 12) + 12) % 12; }

constexpr std::string_view LETTERS = "CDEFGAB";
constexpr int LETTER_PC[7] { 0, 2, 4, 5, 7, 9, 11 };
int letterOf(const std::string& name) { return static_cast<int>(LETTERS.find(name.at(0))); }
// the pitch class written on a letter (0 = C, counted on beyond B): F# or Gb is the letter's choice; empty where that needs a double accidental or is Cb, Fb, E# or B#
std::string onLetter(int letter, int pc) {
    const int i = ((letter % 7) + 7) % 7;
    const int d = mod12(pc - LETTER_PC[i] + 6) - 6;
    if (d < -1 || d > 1) return "";
    std::string out(1, LETTERS[static_cast<size_t>(i)]);
    if (d != 0) out += d > 0 ? '#' : 'b';
    return out == "Cb" || out == "Fb" || out == "E#" || out == "B#" ? "" : out;
}

// a chord as the rules count it: a candidate of the key, or a neighbour (or the chord at the place) counted as one
struct Chord {
    std::string root, name, base, fn, why; // fn: home, move or tension; why: the reason of a borrowed chord (extra and outside), empty for a step of the key
    int pc = 0, degree = 0, semis = 0;      // semis: above the key's root
    std::vector<int> tones;                 // the base's pitch classes
    std::vector<std::string> toneNames;     // and their names
    bool mark = false, outside = false;
    double score = 0;

    Json namesOf(const std::vector<int>& pcs) const { // the names of some of its tones
        Json out = Json::array();
        for (const int t : pcs) out.push_back(toneNames[static_cast<size_t>(std::find(tones.begin(), tones.end(), t) - tones.begin())]);
        return out;
    }
};

Json reason(const std::string& key, Json params = Json()) {
    Json r = Json::object({ { "key", key } });
    if (!params.is_null()) r["params"] = std::move(params);
    return r;
}

const Json& kindOf(const Json& quality) { // the register's entry, chords.<quality>
    const Json& chords = musicTable().at("chords");
    if (!quality.is_string() || !chords.contains(quality.get<std::string>())) throw std::invalid_argument("Unknown chord quality");
    return chords.at(quality.get<std::string>());
}
bool standsOn(const Json& kind, const std::string& base) {
    const Json& on = kind.at("on");
    return std::find(on.begin(), on.end(), base) != on.end();
}
std::vector<int> tonesOf(int pc, const Json& kind) {
    std::vector<int> out;
    for (const Json& i : kind.at("intervals")) out.push_back(mod12(pc + i.get<int>()));
    return out;
}
bool has(const std::vector<int>& pcs, int pc) { return std::find(pcs.begin(), pcs.end(), pc) != pcs.end(); }
int rootOf(const Json& chord) {
    if (!chord.is_object() || !chord.contains("root") || !chord.contains("quality")) throw std::invalid_argument("A chord is { root, quality }");
    return noteToPcOf(chord.at("root"));
}
Json named(const std::string& root, const std::string& quality) { return Json::object({ { "root", root }, { "quality", quality } }); }

struct Context {
    const Json& key;
    std::string mode;
    int tonic = 0;
    const char* const* names = nullptr; // the key's spelling
    const Json* rules = nullptr;        // music.json guide.modes.<mode>
    std::vector<int> scale;
    int markPc = -1;                    // the tone that gives the mode its colour; none in minor and major
    Json keyName;
    std::vector<Chord> inKey, outside;

    explicit Context(const Json& k) : key(k) {
        if (!isValidKeyValue(key)) throw std::invalid_argument("Invalid key");
        mode = key.at("mode").get<std::string>();
        tonic = noteToPcOf(key.at("root"));
        names = spelledNames(key);
        const Json& music = musicTable();
        rules = &music.at("guide").at("modes").at(mode);
        const Json& steps = music.at("modes").at(mode).at("steps");
        for (const Json& s : steps) scale.push_back(mod12(tonic + s.get<int>()));
        if (rules->contains("markStep")) markPc = scale.at(rules->at("markStep").get<size_t>());
        keyName = reason("guide.keyName", Json::object({ { "root", key.at("root") }, { "mode", reason("mode." + mode) } }));
        for (size_t d = 0; d < steps.size(); ++d) {
            inKey.push_back(make(static_cast<int>(d), steps[d].get<int>(), music.at("modes").at(mode).at("qualities")[d], rules->at("groups")[d]));
            inKey.back().mark = rules->at("mark").get<int>() == static_cast<int>(d);
        }
        for (const char* list : { "extra", "outside" })
            for (const Json& e : rules->at(list)) {
                Chord x = make(e.at("degree").get<int>(), e.at("semis").get<int>(), e.at("base"), e.at("group"));
                x.why = e.at("why").get<std::string>();
                x.outside = std::string(list) == "outside";
                (x.outside ? outside : inKey).push_back(std::move(x));
            }
    }
    // a tone of the scale in the key's spelling, another on the letter it stands on (the key's spelling where that letter cannot carry it)
    std::string spelled(int letter, int pc) const {
        const std::string own = has(scale, pc) ? "" : onLetter(letter, pc);
        return own.empty() ? names[pc] : own;
    }
    // the names of a kind's tones on the chord's root: each on its letter above the root's (music.json guide.letters)
    std::vector<std::string> spelledTones(const std::string& root, const std::string& kind, const std::vector<int>& pcs) const {
        const Json& letters = musicTable().at("guide").at("letters").at(kind);
        std::vector<std::string> out;
        for (size_t i = 0; i < pcs.size(); ++i) out.push_back(spelled(letterOf(root) + letters.at(i).get<int>(), pcs[i]));
        return out;
    }
    Chord make(int degree, int semis, const Json& base, const Json& group) const {
        Chord x;
        x.degree = degree;
        x.semis = semis;
        x.pc = mod12(tonic + semis);
        x.root = spelled(letterOf(key.at("root").get<std::string>()) + degree, x.pc); // on the letter of its degree
        x.base = base.get<std::string>();
        x.fn = x.base == "dim" ? "tension" : group.get<std::string>(); // a diminished base is always tension
        x.tones = tonesOf(x.pc, kindOf(base));
        x.toneNames = spelledTones(x.root, x.base, x.tones);
        x.name = chordName(named(x.root, x.base)).get<std::string>();
        return x;
    }
    Json tone(int pc) const { return names[pc]; }
    // the candidate with the chord's root (by pitch class) on whose base its kind may stand: in the key first, then outside
    const Chord* candidateOf(int pc, const Json& kind) const {
        for (const std::vector<Chord>* list : { &inKey, &outside })
            for (const Chord& x : *list) if (x.pc == pc && standsOn(kind, x.base)) return &x;
        return nullptr;
    }
    // a neighbour as the rules count it: its candidate, or one the key does not know as "move" from outside on the first base of its kind; named as it is
    Chord counted(const Json& chord) const {
        const int pc = rootOf(chord);
        const Json& kind = kindOf(chord.at("quality"));
        Chord x;
        const Chord* found = candidateOf(pc, kind);
        if (found) x = *found;
        else {
            x.pc = pc;
            x.semis = mod12(pc - tonic);
            x.base = kind.at("on")[0].get<std::string>();
            x.fn = "move";
            x.outside = true;
            x.tones = tonesOf(pc, kindOf(Json(x.base)));
        }
        x.root = chord.at("root").get<std::string>();
        x.name = chordName(chord).get<std::string>();
        if (!found) x.toneNames = spelledTones(x.root, x.base, x.tones);
        return x;
    }
};

std::string motion(const Chord& a, const Chord& b) {
    const int d = mod12(b.pc - a.pc);
    if (d == 0) return a.base == b.base ? "same" : "sameRoot";
    return d == 5 ? "fifthDown" : d == 7 ? "fifthUp" : d <= 2 ? "stepUp" : d >= 10 ? "stepDown" : d == 6 ? "tritone" : d <= 4 ? "thirdUp" : "thirdDown";
}
std::vector<int> common(const Chord& a, const Chord& b) { // a's tones that b has too
    std::vector<int> out;
    for (const int t : a.tones) if (has(b.tones, t)) out.push_back(t);
    return out;
}

double scoreOf(const Chord& x, const Chord* prev, const Chord* next) {
    const Json& order = musicTable().at("guide");
    double s = 0;
    if (prev) {
        s += order.at("motion").at(motion(*prev, x)).get<double>();
        if (const std::string flow = prev->fn + ">" + x.fn; order.at("flow").contains(flow)) s += order.at("flow").at(flow).get<double>();
    }
    if (x.base == "dim") s += order.at("diminished").get<double>();
    if (x.fn == "tension" && x.base == "min") s += order.at("softTension").get<double>(); // the soft dominant stands behind the one with a leading tone
    if (next && ((x.fn == "tension" && next->fn == "home") || motion(x, *next) == "fifthDown")) s += order.at("toNext").get<double>();
    return s;
}

// the short word of the row and at most one addition
Json wordsOf(const Context& c, const Chord& x, const Chord* prev) {
    if (prev && motion(*prev, x) == "same") return Json::array({ reason("guide.word.stays") });
    if (x.base == "dim") return Json::array({ reason("guide.word.awkward") });
    if (x.outside) return Json::array({ reason("guide.word.borrowed." + x.why) });
    Json out = Json::array({ reason(x.fn == "home" ? (prev && prev->fn == "tension" ? "guide.word.resolves" : "guide.word.home") : x.fn == "move" ? "guide.word.move" : "guide.word.tension") });
    const std::string type = c.rules->at("type").get<std::string>();
    std::string more;
    if (x.mark) out.push_back(reason("guide.word.typical", Json::object({ { "adj", reason("guide.adj." + c.mode) } })));
    else if (x.fn == "home" && x.degree != 0) more = x.base == "maj" ? (type == "minor" ? "guide.word.brighter" : "") : (type == "major" ? "guide.word.darker" : "");
    else if (x.fn == "move" && x.base == "min") more = type == "minor" ? "guide.word.darker" : "guide.word.softer";
    else if (x.fn == "tension" && x.base == "min") more = "guide.word.soft";
    if (!more.empty()) out.push_back(reason(more));
    return out;
}

Json stayOf(const Chord& a, const Chord& b) { // three common tones would be the same chord (step.same)
    const std::vector<int> k = common(a, b);
    if (k.empty()) return reason("guide.stay.none");
    return reason(k.size() == 1 ? "guide.stay.one" : "guide.stay.two", Json::object({ { "tones", a.namesOf(k) } }));
}
// part 1: the step from the chord before
Json stepReasons(const Chord& p, const Chord& x) {
    const std::string mo = motion(p, x);
    if (mo == "same") return Json::array({ reason("guide.step.same", Json::object({ { "to", x.name } })) });
    Json params = Json::object({ { "from", p.name }, { "to", x.name } });
    if (mo == "sameRoot" || mo == "tritone") return Json::array({ reason("guide.step." + mo, params) });
    if (mo == "fifthDown" || mo == "fifthUp") {
        params["fromRoot"] = p.root;
        params["toRoot"] = x.root;
        return Json::array({ reason("guide.step." + mo, params) });
    }
    params["stay"] = stayOf(p, x);
    if (mo == "stepUp" || mo == "stepDown") return Json::array({ reason("guide.step." + mo, params) });
    return Json::array({ reason(common(p, x).size() == 2 ? "guide.step.third" : "guide.step.thirdFar", params) });
}
// part 2 of a borrowed chord: the values of its sentence (where the tone outside comes from and what it does)
Json borrowedParams(const Context& c, const Chord& x) {
    Json p = Json::object({ { "name", x.name } });
    const Chord& tonic = c.inKey[0];
    if (x.why == "lead" || x.why == "dorianSixth" || x.why == "minorFour" || x.why == "secondary") p["third"] = x.toneNames[1];
    if (x.why == "lead" || x.why == "flatTwo") p["tonicNote"] = c.key.at("root");
    if (x.why == "lead") p["tonic"] = tonic.name;
    if (x.why == "dorianSixth") p["key"] = c.keyName;
    if (x.why == "minorFour") p["fifth"] = tonic.toneNames[2];
    if (x.why == "secondary") p["target"] = c.inKey[4].name;
    return p;
}
// part 2: the role in the key
Json roleReasons(const Context& c, const Chord& x, const Chord* prev) {
    if (!x.why.empty()) return Json::array({ reason("guide.borrowed." + x.why, borrowedParams(c, x)) });
    if (x.base == "dim") return Json::array({ reason("guide.role.dim", Json::object({ { "name", x.name } })) });
    const Chord& tonic = c.inKey[0];
    const Json mode = reason("mode." + c.mode);
    const Json tonicNote = c.key.at("root");
    Json mark = Json::array();
    if (x.mark) mark.push_back(reason("guide.role.mark", Json::object({ { "tone", c.tone(c.markPc) }, { "mode", mode } })));
    if (x.degree == 0) {
        Json out = Json::array({ reason("guide.role.tonic", Json::object({ { "name", x.name }, { "key", c.keyName } })) });
        if (prev && prev->fn == "tension" && motion(*prev, x) != "same") out.push_back(reason("guide.role.resolved", Json::object({ { "from", prev->name } })));
        return out;
    }
    if (x.fn == "home")
        return Json::array({ reason(x.base == "maj" ? "guide.role.relatedBrighter" : "guide.role.relatedDarker",
                                    Json::object({ { "name", x.name }, { "tonic", tonic.name }, { "tones", x.namesOf(common(x, tonic)) } })) });
    Json out = Json::array({ reason(x.fn == "move" ? "guide.role.move" : "guide.role.tension", Json::object({ { "name", x.name }, { "tonic", tonic.name } })) });
    if (x.fn == "tension") {
        // a tone a semitone above the key's root is always the root of the candidate (bII in phrygian)
        const int leadPc = mod12(c.tonic - 1), upperPc = mod12(c.tonic + 1);
        const bool lead = has(x.tones, leadPc), upper = has(x.tones, upperPc);
        out.push_back(lead ? reason("guide.role.pullLead", Json::object({ { "tone", x.namesOf({ leadPc })[0] }, { "tonicNote", tonicNote } }))
                    : reason(upper ? "guide.role.pullRoot" : "guide.role.pullNone", Json::object({ { "tonicNote", tonicNote } })));
        if (x.mark && upper && upperPc == c.markPc) mark = Json::array({ reason("guide.role.markThis", Json::object({ { "mode", mode } })) });
    }
    for (const Json& m : mark) out.push_back(m);
    return out;
}
// part 3: what comes after (when appending the first chord, as the progression runs in a circle)
Json nextReasons(const Chord& x, const Chord& next, bool loop) {
    const std::string mo = motion(x, next);
    const std::string tail = mo == "same" ? "same" : x.fn == "tension" && next.fn == "home" ? "resolves" : mo == "thirdUp" || mo == "thirdDown" ? "third" : mo;
    return Json::array({ reason(loop ? "guide.next.loop" : "guide.next.then", Json::object({ { "to", next.name }, { "tail", reason("guide.tail." + tail) } })) });
}

// the kinds of a candidate: those that may stand on its base, with their tones, the tones they add outside the scale, whether the colour gives them, their reasons
Json kindsOf(const Context& c, const Chord& x, const Json& color) {
    const Json colored = color.is_null() ? Json() : colorChord(named(x.root, x.base), color, c.key);
    Json out = Json::array();
    for (const auto& [id, kind] : musicTable().at("chords").items()) {
        if (!standsOn(kind, x.base)) continue;
        const std::vector<int> pcs = tonesOf(x.pc, kind);
        const std::vector<std::string> toneNames = c.spelledTones(x.root, id, pcs);
        Json tones = Json::array(), foreign = Json::array();
        bool all = true;
        for (size_t i = 0; i < pcs.size(); ++i) {
            tones.push_back(toneNames[i]);
            all = all && has(c.scale, pcs[i]);
            if (!has(c.scale, pcs[i]) && !has(x.tones, pcs[i])) foreign.push_back(toneNames[i]);
        }
        const std::string name = chordName(named(x.root, id)).get<std::string>();
        Json explain = Json::array({ Json::array({ reason("guide.kind.head", Json::object({ { "name", name }, { "kind", reason("chord." + id) }, { "tones", tones } })),
                                                   reason("guide.sound." + id) }) });
        const bool plain = pcs.size() == 3 && id == x.base;
        if (foreign.size() == 1) explain.push_back(Json::array({ reason("guide.fits.outsideOne", Json::object({ { "tone", foreign[0] }, { "key", c.keyName } })) }));
        else if (!foreign.empty()) explain.push_back(Json::array({ reason("guide.fits.outsideMany", Json::object({ { "tones", foreign }, { "key", c.keyName } })) }));
        else if (!plain && id != "power") explain.push_back(Json::array({ all ? reason("guide.fits.all") : reason("guide.fits.same", Json::object({ { "chord", x.name } })) }));
        if ((id == "dom7" || id == "dom9") && x.semis == 7) explain.push_back(Json::array({ reason("guide.fits.dominant", Json::object({ { "tonic", c.inKey[0].name } })) }));
        out.push_back(Json::object({ { "quality", id }, { "name", name }, { "tones", std::move(tones) }, { "outside", std::move(foreign) },
                                     { "colour", colored.is_object() && colored.value("quality", Json()) == id }, { "explain", std::move(explain) } }));
    }
    return out;
}

} // namespace

Json chordGuide(const Json& key, const Json& before, const Json& after, bool loop, const Json& color, const Json& current) {
    const Context c(key);
    std::optional<Chord> prev, next, here;
    if (!before.is_null()) prev = c.counted(before);
    if (!after.is_null()) next = c.counted(after);
    Json currentRow;
    if (!current.is_null()) {
        here = c.counted(current);
        if (!c.candidateOf(here->pc, kindOf(current.at("quality")))) {
            const std::string name = chordName(current).get<std::string>();
            currentRow = Json::object({ { "root", current.at("root") }, { "base", here->base }, { "name", name }, { "degree", romanDegree(key, named(here->root, here->base)) },
                                        { "group", "outside" }, { "words", Json::array({ reason("guide.word.unknown") }) },
                                        { "explain", Json::array({ Json::array({ reason("guide.role.unknown", Json::object({ { "name", name } })) }) }) }, { "here", true },
                                        { "kinds", Json::array() } });
        }
    }
    const auto rows = [&](std::vector<Chord> list) {
        for (Chord& x : list) x.score = scoreOf(x, prev ? &*prev : nullptr, next ? &*next : nullptr);
        std::stable_sort(list.begin(), list.end(), [](const Chord& a, const Chord& b) { return a.score != b.score ? a.score > b.score : a.degree < b.degree; });
        Json out = Json::array();
        for (const Chord& x : list) {
            Json explain = Json::array();
            if (prev) explain.push_back(stepReasons(*prev, x));
            explain.push_back(roleReasons(c, x, prev ? &*prev : nullptr));
            if (next) explain.push_back(nextReasons(x, *next, loop));
            // here: by pitch class and base, never by name (a block may have stored A# where the list says Bb)
            out.push_back(Json::object({ { "root", x.root }, { "base", x.base }, { "name", x.name }, { "degree", romanDegree(key, named(x.root, x.base)) },
                                         { "group", x.outside ? "outside" : x.fn }, { "words", wordsOf(c, x, prev ? &*prev : nullptr) }, { "explain", std::move(explain) },
                                         { "here", here && currentRow.is_null() && here->pc == x.pc && here->base == x.base }, { "kinds", kindsOf(c, x, color) } }));
        }
        return out;
    };
    return Json::object({ { "current", currentRow }, { "inKey", rows(c.inKey) }, { "outside", rows(c.outside) } });
}

bool guideOffers(const Json& key, const Json& chord) {
    try {
        const Context c(key);
        const int pc = rootOf(chord); // first: it checks that the chord is one
        return c.candidateOf(pc, kindOf(chord.at("quality"))) != nullptr;
    } catch (const std::invalid_argument&) { // no chord, an unknown kind or root, an invalid key
        return false;
    }
}

} // namespace btg::detail
