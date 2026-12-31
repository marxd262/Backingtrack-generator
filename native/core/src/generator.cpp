// Port of the event generator of the web app (src/core): events.js, event-helpers.js,
// timeline.js, tags.js, grooves.js, arrange.js, form-arrange.js, form-types.js, form.js (chordIndex),
// form-post.js, microtiming.js, music.js (chord tones, modes). All six layers; lead and percussion have their own
// files (lead.cpp, percussion.cpp), the articulation step too. See generator_internal.h for the rules of the port.
#include "articulation_internal.h"
#include "band.h"
#include "drone.h"
#include "keys.h"
#include "sequence.h"
#include "form_internal.h"
#include "generator_internal.h"

#include <nlohmann/json.hpp>

#include <array>
#include <limits>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>

extern const unsigned char btg_grooves_json[]; // native/core/data/grooves.json, embedded by CMake
extern const unsigned int btg_grooves_json_size;

namespace btg {
namespace detail {
namespace {

using json = nlohmann::ordered_json;

// ---------- data: meters, chords, grooves ----------

struct Meter { int beats, sub; };
const std::map<std::string, Meter> METERS { { "4/4", { 4, 4 } }, { "3/4", { 3, 4 } }, { "6/8", { 2, 3 } }, { "12/8", { 4, 3 } }, { "5/4", { 5, 4 } } };
const std::map<std::string, std::string> DEFAULT_GROOVE { { "4/4", "straight" }, { "3/4", "waltz" }, { "6/8", "ballad68" }, { "12/8", "shuffle" }, { "5/4", "fiveFour" } };

// src/core/chords.js: fifth and the tone the bass plays as seventh (10 where the chord has none)
const std::map<std::string, std::pair<int, int>> CHORD_BASS {
    { "maj", { 7, 10 } }, { "min", { 7, 10 } }, { "dim", { 6, 10 } }, { "aug", { 8, 10 } }, { "sus2", { 7, 10 } }, { "sus4", { 7, 10 } },
    { "power", { 7, 10 } }, { "dom7", { 7, 10 } }, { "maj7", { 7, 11 } }, { "min7", { 7, 10 } }, { "m7b5", { 6, 10 } }, { "dim7", { 6, 9 } },
    { "maj6", { 7, 9 } }, { "min6", { 7, 9 } }, { "add9", { 7, 10 } }, { "dom9", { 7, 10 } }, { "min9", { 7, 10 } }, { "maj9", { 7, 11 } },
};

const std::map<std::string, Groove>& grooves() {
    static const std::map<std::string, Groove> all = [] {
        const auto fillsOf = [](const json& list) {
            std::vector<Fill> out;
            for (const auto& fill : list) {
                out.emplace_back();
                for (const auto& name : fill) out.back().push_back(name.is_string() ? name.get<std::string>() : std::string());
            }
            return out;
        };
        const auto patternsOf = [](const json& tiers) {
            std::vector<std::vector<BassPattern>> out;
            for (const auto& tier : tiers) {
                out.emplace_back();
                for (const auto& pattern : tier) {
                    out.back().emplace_back();
                    for (const auto& s : pattern) out.back().back().push_back({ s[0].get<int>(), s[1].get<std::string>(), s[2].get<double>() });
                }
            }
            return out;
        };
        std::map<std::string, Groove> out;
        const json data = json::parse(btg_grooves_json, btg_grooves_json + btg_grooves_json_size);
        for (const auto& [id, j] : data.items()) {
            Groove g;
            g.meter = j.at("meter");
            g.fillBeats = j.at("fillBeats");
            g.cycle = METERS.at(g.meter).beats * METERS.at(g.meter).sub;
            const auto& d = j.at("drums");
            g.drumThresholds = d.at("thresholds").get<std::vector<double>>();
            for (const auto& t : d.at("tiers")) {
                g.drumTiers.push_back({ t.at("kicks").get<std::vector<std::vector<int>>>(), t.at("snare").get<std::vector<int>>(),
                                        t.at("ghosts").get<std::vector<int>>(), t.at("hat").get<std::vector<double>>() });
            }
            g.extraKicks = d.at("extraKicks").get<std::vector<std::vector<std::vector<int>>>>();
            g.offbeatKicks = d.at("offbeatKicks").get<std::vector<int>>();
            g.openHatStep = d.value("openHatStep", -1);
            g.fills = fillsOf(d.at("fills"));
            g.extraFills = fillsOf(d.at("extraFills"));
            g.bassThresholds = j.at("bass").at("thresholds").get<std::vector<double>>();
            g.bassTiers = patternsOf(j.at("bass").at("tiers"));
            g.bassExtra = patternsOf(j.at("bass").at("extra"));
            const auto& c = j.at("chords");
            g.stabs = c.at("stabs").get<std::vector<std::vector<int>>>();
            g.extraStabs = c.at("extraStabs").get<std::vector<std::vector<int>>>();
            g.arps = c.at("arps").get<std::vector<std::vector<int>>>();
            g.extraArps = c.at("extraArps").get<std::vector<std::vector<int>>>();
            g.offbeatStabs = c.at("offbeatStabs").get<std::vector<int>>();
            g.arpStep = c.at("arpStep");
            out[id] = std::move(g);
        }
        return out;
    }();
    return all;
}

// ---------- track ----------

Track parseTrack(const std::string& text) {
    const json j = json::parse(text);
    const auto number = [](const json& o, const char* key) -> std::optional<double> {
        return o.contains(key) && o[key].is_number() ? std::optional<double>(o[key].get<double>()) : std::nullopt;
    };
    Track t;
    t.keyRoot = j.at("key").at("root");
    t.keyMode = j.at("key").at("mode");
    t.bpm = j.at("bpm");
    for (const auto& b : j.at("bars")) {
        t.bars.push_back({ { b.at("chord").at("root"), b.at("chord").at("quality") }, b.at("beats").get<int>() });
        if (b.contains("change") && b.at("change").is_object())
            t.changes.push_back(std::pair<int, Chord>(b.at("change").at("at").get<int>(), { b.at("change").at("chord").at("root"), b.at("change").at("chord").at("quality") }));
        else t.changes.push_back(std::nullopt);
    }
    if (j.contains("progressions") && detail::isValidProgressions(j["progressions"], t.bars.size())) // as ChordIndex: a list that is not valid is none
        for (const auto& p : j["progressions"]) t.spans.emplace_back(p.at("start").get<int>(), p.at("length").get<int>());
    t.length = j.at("length");
    t.meter = std::to_string(j.at("meter")[0].get<int>()) + "/" + std::to_string(j.at("meter")[1].get<int>());
    if (j.contains("groove") && j["groove"].is_string()) t.groove = j["groove"];
    t.complexity = number(j, "complexity");
    t.loose = number(j, "loose");
    t.ornaments = number(j, "ornaments");
    t.fullness = number(j, "fullness");
    t.band = static_cast<int>(number(j, "band").value_or(0));
    t.keys = static_cast<int>(number(j, "keys").value_or(0));
    t.drumsOff = j.contains("drumsOff");
    t.bassOff = j.contains("bassOff");
    t.variety = j.contains("variety") && j["variety"].is_boolean() && j["variety"].get<bool>();
    for (const auto& [category, list] : j.at("tags").items()) t.tags.push_back({ category, list.get<std::vector<std::string>>() });
    for (const auto& [id, on] : j.at("layers").items()) t.layers[id] = on.is_boolean() && on.get<bool>();
    t.seed = static_cast<uint32_t>(static_cast<int64_t>(j.at("seed").get<double>())); // seed >>> 0
    for (const auto& [layer, voice] : j.at("voices").items()) t.voices[layer] = { voice.value("id", ""), voice.value("variant", "") };
    // completeJobs: the job given, else the first one of the layer
    t.jobs = { { "bass", "line" }, { "chords", "barre" }, { "pad", "pad" }, { "lead", "off" }, { "percussion", "mixed" } };
    if (j.contains("jobs") && j["jobs"].is_object())
        for (auto& [layer, job] : t.jobs) if (j["jobs"].contains(layer) && j["jobs"][layer].is_string()) job = j["jobs"][layer].get<std::string>();
    t.strum = j.contains("strum") && j["strum"].is_boolean() && j["strum"].get<bool>();
    if (j.contains("form") && j["form"].is_object()) {
        const auto& form = j["form"];
        t.hasForm = true;
        for (const auto& s : form.at("sections")) {
            Part p;
            p.type = s.at("type");
            p.bars = s.at("bars");
            p.level = number(s, "level");
            p.density = number(s, "density");
            if (s.contains("transition") && s["transition"].is_string()) p.transition = s["transition"].get<std::string>();
            if (s.contains("crash") && s["crash"].is_boolean()) p.crash = s["crash"].get<bool>();
            if (s.contains("attack") && s["attack"].is_string()) p.attack = s["attack"].get<std::string>();
            // as ChordIndex (harmony.h) reads it: a whole number that names one of the progressions, else 0
            if (const auto v = number(s, "progression"); v && *v >= 0 && std::floor(*v) == *v && *v < static_cast<double>(t.spans.size())) p.progression = static_cast<int>(*v);
            t.parts.push_back(std::move(p));
        }
        if (form.contains("feel") && form["feel"].is_object()) {
            t.dynamics = number(form["feel"], "dynamics").value_or(0.6);
            t.pauses = number(form["feel"], "pauses").value_or(0.4);
            t.randomness = number(form["feel"], "randomness").value_or(0.5);
        }
    }
    return t;
}

// src/core/form.js, chordIndex: every part starts its progression again (ChordIndex in harmony.h, which the displays use, gives the same entry)
int chordIndex(const Track& track, int barIndex) {
    const int n = static_cast<int>(track.bars.size());
    // the entry for the bar-th bar of a progression; without track.progressions one over all bars
    const auto in = [&](int progression, int bar) { return track.spans.empty() ? bar % n : track.spans[progression].first + bar % track.spans[progression].second; };
    if (!track.hasForm) return in(0, barIndex);
    int total = 0;
    for (const Part& p : track.parts) total += p.bars;
    int bar = barIndex % total, start = 0;
    for (const Part& p : track.parts) {
        if (bar < start + p.bars) return in(p.progression, bar - start);
        start += p.bars;
    }
    return in(0, barIndex);
}

std::vector<Bar> barTimeline(const Track& track) {
    const auto found = METERS.find(track.meter);
    const int sub = (found != METERS.end() ? found->second : METERS.at("4/4")).sub;
    std::vector<Bar> out;
    int startBeat = 0;
    for (int index = 0; index < track.length; ++index) {
        const int at = chordIndex(track, index);
        const auto& [chord, beats] = track.bars[static_cast<size_t>(at)];
        Bar b;
        b.index = index;
        b.chord = chord;
        if (const auto& change = track.changes[static_cast<size_t>(at)]) { b.second = change->second; b.changeStep = change->first * sub; }
        b.beats = beats;
        b.next = track.bars[chordIndex(track, index + 1)].first;
        b.sub = sub;
        b.steps = beats * sub;
        b.stepSec = 60 / track.bpm / sub;
        b.start = (startBeat * 60) / track.bpm;
        b.end = ((startBeat + beats) * 60) / track.bpm;
        startBeat += beats;
        out.push_back(b);
    }
    return out;
}

// ---------- tags ----------

double clamp01(double x) { return std::min(1.0, std::max(0.0, x)); }

Params resolveTags(const Track& track, Rng& rng) {
    std::vector<std::string> selected; // a Set in insertion order
    for (const auto& [category, list] : track.tags)
        for (const auto& tag : list)
            if (std::find(selected.begin(), selected.end(), tag) == selected.end()) selected.push_back(tag);
    static const std::pair<const char*, const char*> OPPOSITES[] = {
        { "driving", "loose" }, { "calm", "bouncy" }, { "calm", "heavy" }, { "buildsSlowly", "fullFromStart" }, { "straight", "swing" } };
    for (const auto& [a, b] : OPPOSITES) {
        const auto ia = std::find(selected.begin(), selected.end(), a), ib = std::find(selected.begin(), selected.end(), b);
        if (ia != selected.end() && ib != selected.end()) selected.erase(rng.next() < 0.5 ? ia : ib);
    }
    Params p;
    for (const auto& tag : selected) {
        if (tag == "driving") p.drive += 0.3;
        else if (tag == "loose") p.drive += -0.3;
        else if (tag == "halftime") p.drive += -0.15;
        else if (tag == "dry") p.drive += 0.1;
        else if (tag == "heavy") p.drive += 0.2;
        else if (tag == "deepFat") p.bassLow += 0.3;
        else if (tag == "deepSynths") p.bassLow += 0.15;
        else if (tag == "bouncy") p.bassMovement += 0.3;
        else if (tag == "calm") p.bassMovement += -0.3;
        else if (tag == "arpeggio") p.arp = true;
        else if (tag == "widePad") p.padWidth += 0.3;
        else if (tag == "shimmering") p.padWidth += 0.2;
        else if (tag == "dreamy") p.padWidth += 0.2;
        else if (tag == "swing") { p.swing += 0.5; p.shuffle += 0.9; }
        else if (tag == "funky") { p.swing += 0.25; p.syncopation += 0.25; }
        else if (tag == "syncopated") p.syncopation += 0.3;
        else if (tag == "straight") { p.swing += -1; p.syncopation += -0.3; p.shuffle += -1; }
        else if (tag == "buildsSlowly") p.buildUp = "slow";
        else if (tag == "fullFromStart") p.buildUp = "instant";
    }
    p.drive = clamp01(p.drive);
    p.swing = clamp01(p.swing);
    p.shuffle = clamp01(p.shuffle);
    p.syncopation = clamp01(p.syncopation);
    p.bassLow = clamp01(p.bassLow);
    p.bassMovement = clamp01(p.bassMovement);
    p.padWidth = clamp01(p.padWidth);
    return p;
}

Params driftParams(Params p, Rng& rng) {
    const auto spread = [&] { return (rng.next() * 2 - 1) * 0.12; };
    p.swing = clamp01(p.swing * (0.75 + 0.5 * rng.next()));
    p.syncopation = clamp01(p.syncopation + spread());
    p.bassMovement = clamp01(p.bassMovement + spread());
    return p;
}

Params applyComplexity(Params p, std::optional<double> complexity) {
    const double shift = complexity.value_or(0.5) - 0.5;
    p.drive = clamp01(p.drive + shift);
    p.bassMovement = clamp01(p.bassMovement + shift);
    p.syncopation = clamp01(p.syncopation + shift * 0.6);
    return p;
}

// ---------- arrangement ----------

// layers.js: lead plays where the chords play, percussion where the drums play (`follows`)
void setLayers(Section& sec, const std::vector<std::string>& on) {
    static const std::pair<const char*, const char*> FOLLOWS[] = {
        { "drums", "drums" }, { "bass", "bass" }, { "chords", "chords" }, { "pad", "pad" }, { "lead", "chords" }, { "percussion", "drums" } };
    for (const auto& [id, source] : FOLLOWS) sec.layers[id] = std::find(on.begin(), on.end(), source) != on.end();
}

// src/core/arrange.js: without a form, sections of 8 bars
std::vector<Section> buildArrangement(const Track& track, const Params& params, Rng& rng) {
    const int count = (track.length + 7) / 8;
    std::vector<std::string> slowOrder;
    if (params.buildUp == "slow") {
        slowOrder = { "bass", "drums", "chords", "pad" };
        if (rng.integer(0, 1) == 0) std::swap(slowOrder[2], slowOrder[3]); // shuffled(['chords', 'pad'])
    }
    std::vector<Section> out;
    for (int i = 0; i < count; ++i) {
        const bool isLast = i == count - 1;
        std::vector<std::string> on { "bass", "drums", "chords", "pad" };
        if (!isLast && params.buildUp == "slow") on.assign(slowOrder.begin(), slowOrder.begin() + std::min<size_t>(slowOrder.size(), static_cast<size_t>(i) + 2));
        else if (!isLast && params.buildUp != "instant") on = { "bass", "drums", "chords" };
        Section sec;
        sec.start = i * 8;
        sec.bars = std::min(8, track.length - sec.start);
        setLayers(sec, on);
        sec.fillAtEnd = !isLast;
        out.push_back(sec);
    }
    return out;
}

double ramp(const double v[2], int bars, int i) { return bars > 1 ? v[0] + ((v[1] - v[0]) * clamp(i, 0, bars - 1)) / (bars - 1) : v[0]; }

std::vector<Section> buildFormArrangement(const Track& track) {
    std::vector<Resolved> resolved;
    for (const Part& p : track.parts) {
        resolved.push_back(resolveSection(p, track.dynamics));
        if (track.band == 10) resolved.back().crash = p.crash.value_or(false); // Jazz has one where it is asked for only; session.cpp shows the same
    }
    std::vector<Section> out;
    int start = 0;
    for (size_t index = 0; index < track.parts.size(); ++index) {
        Section sec;
        sec.start = start;
        sec.bars = track.parts[index].bars;
        setLayers(sec, resolved[index].layers);
        sec.fillAtEnd = index + 1 < resolved.size() && resolved[index + 1].transition == "fill";
        sec.kind = track.parts[index].type;
        sec.index = static_cast<int>(index);
        sec.hasResolved = true;
        sec.resolved = resolved[index];
        start += sec.bars;
        out.push_back(sec);
    }
    return out;
}

// ---------- players (src/core/events.js, event-helpers.js) ----------

template <typename T> std::vector<const T*> pool(const std::vector<T>& base, const std::vector<T>& extra, const Params& params) {
    std::vector<const T*> out;
    for (const T& item : base) out.push_back(&item);
    if (params.variety) for (const T& item : extra) out.push_back(&item);
    return out;
}

struct DrumVoicing {
    const DrumTier* tier = nullptr;
    const std::vector<int>* kicks[2] = { nullptr, nullptr };
    bool openHat = false;
    const Fill* fill = nullptr;
};

DrumVoicing drumSection(const Params& params, Rng& rng, const Groove& g, const Section& sec) {
    const int step = levelOf(params.drive, g.drumThresholds);
    DrumVoicing v;
    v.tier = &g.drumTiers[step];
    const auto kicks = pool(v.tier->kicks, g.extraKicks[step], params);
    v.kicks[0] = rng.pick(kicks);
    v.kicks[1] = rng.pick(kicks);
    const bool drawn = rng.next() < 0.5;
    // with a form the open hi-hat is fixed in the chorus and missing in verse, break and intro; the draw stays
    v.openHat = sec.kind == "chorus" ? true : sec.kind == "verse" || sec.kind == "break" || sec.kind == "intro" ? false : drawn;
    v.fill = rng.pick(pool(g.fills, g.extraFills, params));
    return v;
}

// `fillBeats`: how many of the bar's last beats the fill takes, 0 without one. `plan`: the band's plan (band.h) gives kick, snare and ghost notes; without one they are drawn per bar
void playDrums(std::vector<Event>& events, const Bar& b, const DrumVoicing& v, Rng& rng, const Params& params, int fillBeats, const Groove& g, const BandBar* plan) {
    const bool fill = fillBeats > 0;
    const int fillStart = b.steps - b.sub * std::min(fillBeats, b.beats);
    const std::vector<int>& kick = plan ? plan->kick : *v.kicks[b.index % 2];
    std::set<int> kicks(kick.begin(), kick.end());
    if (!plan && rng.next() < 0.6 * params.syncopation) kicks.insert(rng.pick(g.offbeatKicks));
    const std::vector<int>& snare = plan ? plan->snare : v.tier->snare; // the thinnest tier has the snare on 3; real blues verses keep the backbeat
    struct Hit { int step; std::string name; double vel; };
    std::vector<Hit> hits;
    const auto has = [](const std::vector<int>& list, int p) { return std::find(list.begin(), list.end(), p) != list.end(); };
    const bool way = plan && plan->hasWay();
    static const std::map<std::string, double> CYMBALS { { "hat", 0.6 }, { "hatHalf", 0.5 }, { "ride", 0.55 }, { "crash", 0.2 } }; // on the beat; between the beats 0.7 of it. Metal's crash rings through whole songs: softer, or it is most of their highs
    const bool funk = plan && plan->funk(), even = plan && plan->synthwave(), jazz = plan && plan->jazz(), bossa = jazz && plan->way == BandWay::bossa;
    const auto cymbal = [&](const std::string& name, int step) { return !has(plan->cymbals, step) ? 0.0 : (plan->metal() && name == "crash" ? 0.07 : jazz && name == "ride" ? 0.82 : jazz && name == "hat" ? 0.45 : CYMBALS.at(name)) * ((funk || even) && step % 2 ? 0.5 : step % b.sub ? 0.7 : 1); };
    for (int s = 0; s < b.steps; ++s) {
        const int p = s % g.cycle;
        const double hat = way ? cymbal(s >= fillStart ? "hat" : plan->cymbal, s) : v.tier->hat[s % b.sub];
        if (s >= fillStart) { // under the fill the closed hi-hat keeps time
            if (hat > 0) hits.push_back({ s, "hat", hat });
            continue;
        }
        if (kicks.count(p)) hits.push_back({ s, "kick", jazz ? (plan->accent(p) ? 0.6 : 0.3) : plan && !plan->accent(p) ? BAND_SOFT : 1 });
        if (jazz && has(plan->pedal, p)) hits.push_back({ s, "hatPedal", bossa ? 0.3 : 0.35 });
        if (bossa && has(snare, p)) hits.push_back({ s, "sideStick", 0.55 });
        else if (jazz && has(snare, p)) hits.push_back({ s, "snare", 0.55 - 0.2 * (snare.back() - p) / std::max(1, snare.back() - snare.front()) }); // the end of a part: rising
        else if (has(snare, p)) hits.push_back({ s, "snare", 0.9 });
        else if (plan ? has(plan->ghosts, p) : has(v.tier->ghosts, p) && rng.next() < 0.6 * params.syncopation) hits.push_back({ s, "snare", 0.2 });
        if (hat > 0) hits.push_back(way && !has(plan->open, s) ? Hit { s, plan->cymbal, hat } : way || (v.openHat && p == g.openHatStep) ? Hit { s, "openHat", 0.5 } : Hit { s, "hat", hat });
    }
    if (fill) {
        const int from = g.fillBeats * b.sub - (b.steps - fillStart);
        const int length = static_cast<int>(v.fill->size()) - from;
        for (int k = 0; k < length; ++k) {
            const std::string& name = (*v.fill)[from + k];
            if (!name.empty()) hits.push_back({ fillStart + k, name, 0.7 + (0.25 * k) / (length - 1) });
        }
        hits.push_back({ fillStart, "kick", 0.9 });
        hits.push_back({ b.steps - (way && !funk ? 2 : 1), "kick", 0.9 }); // there the kick stays on the eighths
    }
    for (const Hit& h : hits) {
        Event e;
        e.t = at(b, h.step, rng, params.swing);
        e.bar = b.index;
        e.beat = static_cast<double>(h.step) / b.sub;
        e.type = Event::Type::hit;
        e.layer = "drums";
        e.name = h.name;
        e.vel = humanVel(h.vel, rng);
        events.push_back(e);
    }
}

// How often the bass approaches the next chord's root (a pattern's "ap" before a change), by the articulation's profile: the share of the
// changes the real backing tracks approach (blues about 55 %, groove 41 %, rock 30 %, ballad 18 %); otherwise the pattern plays the fifth there.
// Shuffle and country less: their articulation adds approaches of its own (bassProfile, 0.4), together about the real share.
double bassApproach(const std::string& profile) {
    static const std::map<std::string, double> SHARE { { "shuffle", 0.3 }, { "slowBlues", 0.55 }, { "country", 0.25 }, { "funk", 0.4 }, { "latin", 0.35 },
                                                       { "reggae", 0.3 }, { "rock", 0.3 }, { "ballad", 0.2 } };
    const auto found = SHARE.find(profile);
    return found != SHARE.end() ? found->second : 0.3;
}

// The chord's third as the bass plays it (minor 3, major 4); none for power and sus chords.
std::optional<int> bassThird(const std::string& quality) {
    if (quality == "power" || quality == "sus2" || quality == "sus4") return std::nullopt;
    return quality.rfind("min", 0) == 0 || quality == "dim" || quality == "dim7" || quality == "m7b5" ? 3 : 4;
}

// The bass's colours by the articulation's profile: `other`, the share of its roots, fifths and octaves between the beats it plays as another
// tone of the chord (the real basses: 14 to 31 % of their tones are no root, fifth or third; the generator's had 9 %); `fifths`, the share of its
// fifths it keeps (metal, rock in a dark mood: the root or its octave instead; the real metal basses play 4 % fifths).
struct BassColours { double other = 0.0, fifths = 1.0; };
BassColours bassColours(const Track& track) {
    static const std::map<std::string, double> OTHER { { "funk", 0.3 }, { "shuffle", 0.25 }, { "slowBlues", 0.25 }, { "country", 0.25 }, { "latin", 0.2 },
                                                       { "reggae", 0.2 }, { "rock", 0.2 }, { "ballad", 0.1 } };
    const std::string profile = profileOf(track);
    const auto found = OTHER.find(profile);
    if (profile == "rock" && track.tag("mood", "dark")) return { 0.12, 0.15 };
    return { found != OTHER.end() ? found->second : 0.2, 1.0 };
}
// the colour tones of a chord above its root: minor b7 and 4, dominant b7 and 6, major 6 and 9, power and sus b7 and 4
std::array<int, 2> colourTones(const std::string& quality) {
    if (quality == "dom7" || quality == "dom9") return { 10, 9 };
    if (quality.rfind("min", 0) == 0 || quality == "m7b5" || quality == "dim" || quality == "dim7" || quality == "power" || quality.rfind("sus", 0) == 0) return { 10, 5 };
    return { 9, 2 };
}

constexpr int BASS_MIN = 28, BASS_MAX = 52;
constexpr int RIFF_GUITAR = 36, RIFF_BASS = 24; // Metal: the lowest C of the guitar, tuned down, and of the bass an octave below
int lowestBass(const Params& params) { return BASS_MIN + static_cast<int>(jsRound((1 - params.bassLow) * 8)); }
// A degree of the chord that sounds on the step (root, octave, third or else the fifth, fifth, sixth or in minor the seventh, seventh, colour tone), from the bass's lowest tone up.
int bassMidi(const Bar& b, const std::string& d, int step, int lowest) {
    const Chord& c = chordAt(b, step);
    const auto& [fifth, seventh] = CHORD_BASS.at(c.quality);
    const bool minor = c.quality.rfind("min", 0) == 0 || c.quality.rfind("dim", 0) == 0 || c.quality == "m7b5";
    const int up = d == "r" ? 0 : d == "o" ? 12 : d == "3" ? bassThird(c.quality).value_or(fifth) : d == "5" ? fifth : d == "6" ? (minor ? seventh : 9) : d == "c" ? colourTones(c.quality)[0] : seventh;
    const int m = lowest + (((noteToPc(c.root) - lowest) % 12) + 12) % 12 + up;
    return m > BASS_MAX ? m - 12 : m;
}

// `thirds`: the share of a pattern's fifths the bass plays as the chord's third (the real basses: the third in 6 to 10 % of their tones)
void playBass(std::vector<Event>& events, const Bar& b, const BassPattern& pattern, Rng& rng, const Params& params, const Groove& g, double approach, double thirds,
              const BassColours& colours, const BandBar* plan, const Track& track) {
    const int lowest = lowestBass(params);
    const auto inRange = [&](const std::string& name) { return lowest + (((noteToPc(name) - lowest) % 12) + 12) % 12; };
    // the bar's last chord leads to the next bar (with a half-bar chord its second one)
    const Chord& last = b.changeStep >= 0 ? b.second : b.chord;
    const int nextRoot = inRange(b.next.root);
    const bool up = rng.next() < 0.3 || nextRoot - 1 < BASS_MIN;
    const bool hasApproach = std::any_of(pattern.begin(), pattern.end(), [](const BassStep& s) { return s.degree == "ap"; });
    const bool approaching = !hasApproach || nextRoot == inRange(last.root) || rng.next() < approach;
    Rng own = rng.fork("bassColours:" + std::to_string(b.index)); // the colours' own draws: the song's other choices stay as they were
    const auto walk = [&](int tones) { // so many tones of the scale before the next root, from the side of the present one
        const std::vector<int> scale = modePcs(track.keyRoot, track.keyMode);
        const auto from = [&](int side) {
            int m = nextRoot;
            for (int k = 0; k < tones; ++k) do m += side; while (std::find(scale.begin(), scale.end(), m % 12) == scale.end());
            return m;
        };
        const int below = from(-1); // none under the lowest string
        return inRange(last.root) > nextRoot || below < BASS_MIN ? from(1) : below;
    };
    const bool metal = plan && plan->metal(), walks = plan && !plan->walk.empty(); // walks: the plan has the tones themselves
    const std::vector<int> riffScale = metal ? modePcs(track.keyRoot, track.keyMode) : std::vector<int> {};
    const auto degree = [&](const std::string& d, int step) {
        if (d == "w1" || d == "w2") return walk(d == "w1" ? 1 : 2);
        const Chord& c = chordAt(b, step);
        if (metal) return riffTone(RIFF_BASS + noteToPc(c.root), d, riffScale);
        const int root = inRange(c.root);
        const int fifth = CHORD_BASS.at(c.quality).first;
        const std::optional<int> third = bassThird(c.quality);
        if ((d == "r" || d == "5" || d == "o") && step % b.sub != 0 && step != b.changeStep && colours.other > 0 && own.next() < colours.other) {
            const int m = root + colourTones(c.quality)[own.next() < 0.5 ? 0 : 1];
            return m > BASS_MAX ? m - 12 : m;
        }
        if (d == "5" && third && thirds > 0 && rng.next() < thirds) { const int t = root + *third; return t > BASS_MAX ? t - 12 : t; }
        const bool leads = d == "ap" && approaching; // to the next root; else the fifth
        const int m = leads ? (nextRoot == root ? root + 10 : up ? nextRoot + 1 : nextRoot - 1) : bassMidi(b, d == "ap" ? "5" : d, step, lowest);
        if ((leads ? m == root + fifth : d == "5" || d == "ap") && colours.fifths < 1 && own.next() >= colours.fifths) return own.next() < 0.5 && root + 12 <= BASS_MAX ? root + 12 : root; // metal: root or octave
        return m > BASS_MAX ? m - 12 : m;
    };
    int apStep = b.steps;
    for (const BassStep& s : pattern) if (s.degree == "ap") { apStep = b.steps - g.cycle + s.step; break; }
    std::vector<BassStep> steps;
    for (const BassStep& s : pattern) {
        if (s.degree == "ap") steps.push_back({ apStep, s.degree, s.len });
        else for (int at = s.step; at < apStep; at += g.cycle) steps.push_back({ at, s.degree, s.len }); // shorter bars cut off, longer ones repeat
    }
    std::stable_sort(steps.begin(), steps.end(), [](const BassStep& x, const BassStep& y) { return x.step < y.step; });
    // a half-bar chord's root sounds where it starts, if the pattern has no tone there
    if (b.changeStep >= 0 && b.changeStep < apStep && !metal && !walks && std::none_of(steps.begin(), steps.end(), [&](const BassStep& s) { return s.step == b.changeStep; })) {
        const auto after = std::find_if(steps.begin(), steps.end(), [&](const BassStep& s) { return s.step > b.changeStep; });
        const int until = after != steps.end() ? after->step : b.steps;
        steps.insert(after, { b.changeStep, "r", static_cast<double>(until - b.changeStep) });
    }
    std::vector<double> times;
    for (const BassStep& s : steps) times.push_back(at(b, s.step, rng, params.swing));
    for (size_t k = 0; k < steps.size(); ++k) {
        Event e;
        e.t = times[k];
        e.bar = b.index;
        e.beat = static_cast<double>(steps[k].step) / b.sub;
        e.type = Event::Type::note;
        e.layer = "bass";
        e.midi = degree(steps[k].degree, steps[k].step); // drawn always, so a half-bar chord leaves the song's other draws as they were
        if (steps[k].step == b.changeStep && (e.midi - inRange(b.second.root)) % 12 != 0) e.midi = inRange(b.second.root); // a chord starts on its root
        if (walks) e.midi = plan->walk[k];
        e.vel = humanVel(0.95 * (plan && !plan->accent(steps[k].step) ? BAND_SOFT : 1), rng);
        // one voice: a note ends at the latest where the next one really starts
        const double way = (k + 1 < times.size() ? times[k + 1] : b.end) - times[k], dur = walks ? 0.93 * way : std::min(steps[k].len * b.stepSec, way);
        e.dur = r6(std::min(dur, b.end - e.t));
        events.push_back(e);
    }
}

struct ChordPattern { // one of the two is set
    const std::vector<int>* arp = nullptr;
    const std::vector<int>* stabs = nullptr;
    bool mix = false; // with arp: the one of each bar strummed, the rest picked
};

// How a guitar comps (sample guitars only; keys strike their voicing). The real rhythm guitars strike the whole shape seldom (13 to 16 % of
// their strokes in the realism study, the generator 32 to 45 %): on the one and where a half-bar chord starts mostly, else a part of it.
// part: "high" two or three high strings (funk, country, reggae, ballad), "low" root and fifth (rock), "boogie" root and fifth on the beat,
// root and sixth between (shuffle, slow blues; with the tag funky "high": its chords have no root to build on, chordVoicing), "chug" the root alone
// (power chords: hard rock). drive: straight eighths (rock with the tag driving).
struct Comping { double full = 1.0; std::string part = "keys"; bool drive = false; }; // keys: every voice but a sampled guitar
Comping compingOf(const Track& track) {
    if (!guitarChords(track)) return {};
    if (track.band == 9) return { 1, "low", false }; // Metal
    if (track.band >= 6 || !softMood(track).empty()) return { 0.4, "high", false };
    const std::string profile = profileOf(track);
    const bool power = std::any_of(track.bars.begin(), track.bars.end(), [](const std::pair<Chord, int>& bar) { return bar.first.quality == "power"; });
    if (profile == "funk") return { 0.15, "high", false };
    if (profile == "rock") return { 0.2, power ? "chug" : "low", track.tag("drums", "driving") };
    if (profile == "shuffle" || profile == "slowBlues") return { 0.2, track.tag("rhythm", "funky") ? "high" : "boogie", false };
    return { 0.4, "high", false };
}

// `attack`: the part's way (strum, pick, mix); empty: as the style has it (the tag arpeggio picks)
ChordPattern chordsSection(const Params& params, Rng& rng, const Groove& g, const std::string& attack) {
    ChordPattern v;
    if (!strikes(attack, params.arp)) v.arp = rng.pick(pool(g.arps, g.extraArps, params));
    else v.stabs = rng.pick(pool(g.stabs, g.extraStabs, params));
    v.mix = attack == "mix";
    return v;
}

// `next`, `then`: the bar after and its plan, for the chord Jazz strikes ahead of it; nullptr in the last bar
void playChords(std::vector<Event>& events, const Bar& b, const ChordPattern& v, Rng& rng, const Params& params, const Groove& g, const Track& track, const BandBar* plan, const KeysPlan& keysPlan, const Bar* next,
                const BandBar* then) {
    // the tones of the chord that sounds at a step (a half-bar chord from its change on)
    const std::vector<int>& first = b.tones; // voiceChords
    const std::vector<int>& second = b.secondTones;
    const auto tone = [&](int step, double t, int midi, double vel, double dur) {
        Event e;
        e.t = t;
        e.bar = b.index;
        e.beat = static_cast<double>(step) / b.sub;
        e.type = Event::Type::note;
        e.layer = "chords";
        e.midi = midi;
        e.vel = vel;
        e.dur = r6(std::min(dur, b.end - t));
        return e;
    };
    if (track.strum) { // a preview's one strike: the whole chord on the one, as the mix strums it but without chance, held to the bar's end; draws nothing
        for (size_t i = 0; i < first.size(); ++i) {
            Event e = tone(0, b.start, first[i], 0.8, b.end - b.start);
            e.strum = std::pair<int, int> { static_cast<int>(i), static_cast<int>(first.size()) };
            events.push_back(e);
        }
        return;
    }
    const bool broken = plan && !plan->picks.empty();
    if (broken || (v.arp && !(plan && plan->picksItself()))) {
        // arpPool: the chord tones in a cycle over the octaves, one octave up
        const auto notesOf = [&](const std::vector<int>& tones) {
            const int n = static_cast<int>(tones.size());
            std::array<int, 4> notes {};
            // a guitar picks the bass string and the three high ones of its shape
            if (guitarChords(track) && n >= 4) for (int i = 0; i < 4; ++i) notes[i] = tones[i == 0 ? 0 : n - 4 + i];
            else if (keysPlan.instrument.empty()) for (int i = 0; i < 4; ++i) notes[i] = tones[i % n] + 12 * (i / n) + 12;
            else for (int i = 0; i < 4; ++i) { // keys with a plan stay in their place
                const int up = tones[i % n] + 12 * (i / n);
                notes[i] = up <= keysPlan.high ? up : tones[(i + 1) % n];
            }
            return notes;
        };
        const std::array<int, 4> notesFirst = notesOf(first), notesSecond = notesOf(second);
        const auto strum = [&](int step) { // mixed: the whole chord strummed, one beat long (on the one, and where a half-bar chord starts)
            const std::vector<int>& tones = tonesAt(b, step);
            const double t = at(b, step, rng, params.swing), vel = humanVel(0.8, rng);
            for (size_t i = 0; i < tones.size(); ++i) {
                Event e = tone(step, t, tones[i], vel, b.sub * b.stepSec);
                e.strum = std::pair<int, int> { static_cast<int>(i), static_cast<int>(tones.size()) };
                events.push_back(e);
            }
        };
        const auto pick = [&](int s, int which, double dur) {
            if (v.mix && (s == 0 || s == b.changeStep)) { strum(s); return; }
            const double t = at(b, s, rng, params.swing);
            const double vel = humanVel(s % b.sub ? 0.7 : 0.85, rng);
            const std::array<int, 4>& notes = b.changeStep >= 0 && s >= b.changeStep ? notesSecond : notesFirst;
            events.push_back(tone(s, t, notes[static_cast<size_t>(which)], vel, dur));
        };
        if (broken) for (size_t k = 0; k < plan->picks.size(); ++k) {
            const int s = plan->picks[k].first;
            const auto later = std::find_if(plan->picks.begin(), plan->picks.end(), [s](const auto& p) { return p.first > s; }); // the next step: two tones may share one
            // laid tones hold to their chord's end: before a stop chordRules lets nothing ring
            const int until = plan->way == BandWay::laid ? (s < b.changeStep ? b.changeStep : b.steps) : later != plan->picks.end() ? later->first : b.steps;
            pick(s, plan->picks[k].second, (until - s) * b.stepSec + stepShift(b, until, params.swing) - stepShift(b, s, params.swing));
        }
        else for (int s = 0; s < b.steps; s += g.arpStep) pick(s, (*v.arp)[static_cast<size_t>(s / g.arpStep) % v.arp->size()], g.arpStep * b.stepSec);
        return;
    }
    const auto has = [](const std::vector<int>& list, int p) { return std::find(list.begin(), list.end(), p) != list.end(); };
    const bool way = plan && plan->hasWay(), skank = plan && plan->reggae();
    const double len = (params.drive < 0.35 ? 4 : 1.5) * b.stepSec * (b.sub / 4.0);
    Comping comp = compingOf(track);
    if (plan && !plan->boogie && comp.part == "boogie") comp.part = "high"; // the blues' chorus and turnaround
    // the comping's own draws, so that the song's other choices stay as they were (where the chords play, the next section's pattern)
    Rng own = rng.fork("comping:" + std::to_string(b.index));
    // the tones a stroke takes (Comping); a stroke of a part a little softer
    // The track's fullness: 0.5 as the style has it; above, more strokes take the whole shape (1: all); below, fewer do (0: none but on the one and
    // where a half-bar chord starts), and up to 60 % of the others are a single tone. Those draw from a fork of their own: `own` times the driven eighths.
    // Keys, organ and synths strike the whole chord at 0.5; below, more strokes off the one take a part or a single tone; above, more double a tone.
    const bool keys = comp.part == "keys";
    std::vector<int> planned; // the plan's strikes; keys have no hand to lay on the strings and leave rock's muted ones out
    if (plan) for (const int s : plan->chords) if (!keys || !has(plan->muted, s)) planned.push_back(s);
    std::map<int, std::pair<int, double>> low, line; // the guitar's single tones, and how many steps they hold: country's low ones, funk's and blues' line; the keys leave them to the bass
    if (plan && !keys) {
        // the barre shape's root, or the fifth over it: a led shape may have its root on a high string
        for (const BassStep& s : plan->low) low[s.step] = { guitarChord(chordAt(b, s.step)).front() + (s.degree == "5" ? CHORD_BASS.at(chordAt(b, s.step).quality).first : 0), b.steps };
        const std::vector<int> scale = plan->metal() ? modePcs(track.keyRoot, track.keyMode) : std::vector<int> {};
        for (const BassStep& s : plan->line) { // the blues riff an octave over the bass, funk's line in one place on the middle strings
            if (plan->metal()) { line[s.step] = { riffTone(RIFF_GUITAR + noteToPc(chordAt(b, s.step).root), s.degree, scale), s.len }; continue; }
            const int midi = bassMidi(b, s.degree, s.step, lowestBass(params));
            line[s.step] = { plan->funk() ? 52 + (midi + 8) % 12 : midi + 12, s.len };
        }
        for (const auto* tones : { &low, &line }) for (const auto& [s, single] : *tones) planned.insert(std::upper_bound(planned.begin(), planned.end(), s), s);
    }
    if (skank && !keys) comp.full = 0;
    const double fullness = track.fullness.value_or(0.5), right = std::max(0.0, 2 * fullness - 1), left = std::max(0.0, 1 - 2 * fullness);
    Rng lone = rng.fork("fullness:" + std::to_string(b.index));
    const auto strike = [&](int s, const std::vector<int>& shape, double& vel) -> std::vector<int> {
        if (low.count(s)) return { low[s].first };
        if (line.count(s)) { const int m = line[s].first; return has(plan->power, s) ? std::vector<int> { m, m + 7, m + 12 } : std::vector<int> { m }; }
        const bool damped = way && has(plan->muted, s);
        // with a way the plan's accents are whole chords; from reggae on the ways say themselves which those are, the skank and Metal's chorus none (the keys' and Metal's whole chords come from comp.full), the boogie its one
        const bool one = skank || (plan && plan->metal()) ? false : way && plan->way >= BandWay::onTheOne && !plan->boogie ? plan->stressed(s) || s == b.changeStep : s == 0 || s == b.changeStep || (way && !plan->boogie && plan->accent(s));
        const double styled = one ? (keys ? 1 : 0.85) : comp.full * (1 - left);
        if ((!keys && shape.size() < 3) || (own.next() < styled + (1 - styled) * right && !damped)) {
            if (!keys || own.next() >= right) return shape;
            std::vector<int> doubled = shape; // the lowest tone whose octave lies above the chord, no semitone over its highest
            doubled.push_back(*std::find_if(shape.begin(), shape.end(), [&](int m) { return m + 12 > shape.back() + 1; }) + 12);
            return doubled;
        }
        vel = roundVel(vel * 0.85);
        const int root = shape.front();
        if (left > 0 && (lone.next() < 0.6 * left || shape.size() < 3)) return { comp.part == "high" || keys ? shape[shape.size() - (lone.next() < 0.5 ? 1 : 2)] : root };
        if (keys) return { shape[1], shape.back() }; // the third with the seventh, in a triad with the fifth
        if (comp.part == "chug") return { root };
        const int fifth = CHORD_BASS.at(chordAt(b, s).quality).first; // the chord's own, as the bass plays it
        if (comp.part == "low") return { root, root + fifth };
        if (comp.part == "boogie") return { root, root + (s % b.sub ? 9 : fifth) };
        if (skank) return std::vector<int>(shape.end() - 3, shape.end());
        // high: the three highest strings, or the two below the highest (two on the highest two read as one high tone and sound thin)
        return own.next() < 0.5 ? std::vector<int>(shape.end() - 3, shape.end()) : std::vector<int>(shape.end() - 3, shape.end() - 1);
    };
    for (int s = 0; s < b.steps; ++s) {
        const int p = s % g.cycle;
        const bool stab = plan ? has(planned, s) : has(*v.stabs, p) || (has(g.offbeatStabs, p) && rng.next() < 0.5 * params.syncopation);
        const bool driven = !plan && !stab && comp.drive && b.sub == 4 && s % 2 == 0; // driving rock: every eighth
        if (!stab && !driven) continue;
        Rng& draws = stab ? rng : own; // a driven eighth draws from the comping's own
        const double t = at(b, s, draws, params.swing);
        if (plan) { own = rng.fork("comping:" + plan->key(s)); lone = rng.fork("fullness:" + plan->key(s)); } // a figure is the same tones, not only the same places
        double vel = humanVel(driven ? 0.6 : plan && !plan->stressed(s) && !low.count(s) ? 0.8 * BAND_SOFT : 0.8, draws); // a driven eighth between the pattern's strokes: softer, as a real rhythm guitar's
        if (plan && has(plan->chords, s)) vel = roundVel(vel * plan->level);
        const bool ahead = plan && plan->push && s == 14 && next;
        const std::vector<int> tones = strike(s, ahead ? next->tones : tonesAt(b, s), vel);
        double dur = s < b.changeStep ? std::max(0.0, std::min(len, b.start + b.changeStep * b.stepSec - t)) : len; // ends where a half-bar chord starts
        if (line.count(s)) dur = line[s].second * b.stepSec;
        else if (way && !plan->funk()) { // open chords ring until the next strike, muted and stopped ones for an eighth, the blues' for a beat; funk's are short as ever
            const int until = plan->stopped || has(plan->muted, s) ? s + 2 : plan->end == "stop" ? 12 : plan->blues() && plan->way != BandWay::twelve ? std::min(s + 4, b.steps) : b.steps;
            dur = b.start + (s < b.changeStep ? std::min(until, b.changeStep) : until) * b.stepSec - t;
        }
        if (skank) dur = 0.5 * b.stepSec; // a skank is over at once
        if (plan) { // the plan's strokes are close: each ends where the next one starts
            const auto after = std::upper_bound(planned.begin(), planned.end(), s);
            if (after != planned.end()) dur = std::min(dur, b.start + *after * b.stepSec + stepShift(b, *after, params.swing) - t);
        }
        if (plan && plan->jazz()) {
            if (const int until = ahead ? pushEnd(*then, next->changeStep) : 0; ahead) dur = next->start + until * next->stepSec + stepShift(*next, until % b.steps, params.swing) - t;
            dur = std::min(dur, jazzHold(*plan) * b.sub * b.stepSec);
        }
        // strum: place and count of the tone in the stab, so that the voice can choose the direction of the stroke
        for (size_t i = 0; i < tones.size(); ++i) {
            Event e = tone(s, t, tones[i], vel, dur);
            e.strum = std::pair<int, int> { static_cast<int>(i), static_cast<int>(tones.size()) };
            if (ahead) e.dur = r6(dur); // over the bar line
            events.push_back(e);
        }
    }
}

// The keys' own part (keys.h): one time and one level a strike; a tone may end in a later bar.
void playKeys(std::vector<Event>& events, const std::vector<Bar>& bars, int bar, const std::vector<KeyNote>& notes, bool organ, Rng& rng, const Params& params) {
    const Bar& b = bars[static_cast<size_t>(bar)];
    const auto timeOf = [&](double until) { // between two steps in proportion
        const int whole = static_cast<int>(until), step = whole % b.steps;
        const size_t in = static_cast<size_t>(bar + whole / b.steps);
        if (in >= bars.size()) return bars.back().end;
        const auto on = [&](int s) { return s < bars[in].steps ? bars[in].start + s * bars[in].stepSec + stepShift(bars[in], s, params.swing) : bars[in].end; };
        return on(step) + (until - whole) * (on(step + 1) - on(step));
    };
    double t = 0, vel = 0;
    for (const KeyNote& n : notes) {
        if (n.place == 0) {
            t = at(b, n.step, rng, params.swing);
            vel = humanVel(0.8 * n.level, rng);
        }
        Event e;
        e.t = t;
        e.bar = bar;
        e.beat = static_cast<double>(n.step) / b.sub;
        e.type = Event::Type::note;
        e.layer = "chords";
        e.midi = n.midi;
        e.vel = vel;
        e.dur = r6(std::max(0.06, timeOf(n.until) - t)); // the microtiming takes up to 35 ms of it
        e.strum = std::pair<int, int> { n.place, n.count };
        if (organ && n.level == LEFT_HAND_LEVEL) e.art = "dead";
        events.push_back(e);
    }
}

// `plan`: the bar's two tones beside the chords (keys.h), nullptr without one
void playPad(std::vector<Event>& events, const Bar& b, Rng& rng, const Params& params, const std::vector<KeyNote>* plan) {
    const auto hold = [&](const std::vector<int>& midis, double from, double to, double beat, double level = 1) {
        const double t = r6(from);
        for (const int m : midis) {
            Event e;
            e.t = t;
            e.bar = b.index;
            e.beat = beat;
            e.type = Event::Type::note;
            e.layer = "pad";
            e.midi = m;
            e.vel = humanVel(0.6 * level, rng);
            e.dur = r6(std::min(to - from, to - t));
            events.push_back(e);
        }
    };
    if (plan) {
        for (const KeyNote& n : *plan) hold({ n.midi }, b.start + n.step * b.stepSec, b.start + n.until * b.stepSec, static_cast<double>(n.step) / b.sub, n.level);
        return;
    }
    const auto voiced = [&](const Chord& chord) {
        std::vector<int> midis = chordTones(chord, 3);
        if (params.padWidth > 0.6) // a wide pad doubles the voicing an octave up
            for (size_t i = 0, n = midis.size(); i < n; ++i) midis.push_back(midis[i] + 12);
        return midis;
    };
    // the bar's chord held, a half-bar chord's two one after the other
    if (b.changeStep < 0) { hold(voiced(b.chord), b.start, b.end, 0.0); return; }
    const double change = b.start + b.changeStep * b.stepSec;
    hold(voiced(b.chord), b.start, change, 0.0);
    hold(voiced(b.second), change, b.end, static_cast<double>(b.changeStep) / b.sub);
}

// The Model D plays four tones at once (modeld.h). Of a strike with more, tones that double a lower one go first, from the top, then the fifth, then the highest but one. On the
// finished events, so that everything else falls as it does for the other synth.
void atMostFour(std::vector<Event>& events, const std::string& layer, const std::vector<Bar>& bars) {
    std::map<double, std::vector<size_t>> strikes;
    for (size_t i = 0; i < events.size(); ++i) if (events[i].layer == layer && events[i].type == Event::Type::note) strikes[events[i].t].push_back(i);
    std::vector<bool> gone(events.size());
    for (auto& [at, tones] : strikes) {
        if (tones.size() <= 4) continue;
        std::sort(tones.begin(), tones.end(), [&](size_t a, size_t b) { return events[a].midi < events[b].midi; });
        const Bar& b = bars[static_cast<size_t>(events[tones[0]].bar)];
        const Chord& chord = chordAt(b, static_cast<int>(std::lround(events[tones[0]].beat.value_or(0) * b.sub)));
        const int fifth = (noteToPc(chord.root) + CHORD_BASS.at(chord.quality).first) % 12;
        while (tones.size() > 4) {
            size_t out = tones.size() - 2;
            for (size_t i = 1; i < tones.size(); ++i) if (events[tones[i]].midi % 12 == fifth) out = i;
            for (size_t i = 1; i < tones.size(); ++i)
                if (std::any_of(tones.begin(), tones.begin() + static_cast<std::ptrdiff_t>(i), [&](size_t low) { return events[low].midi % 12 == events[tones[i]].midi % 12; })) out = i;
            gone[tones[out]] = true;
            tones.erase(tones.begin() + static_cast<std::ptrdiff_t>(out));
        }
        for (size_t i = 0; i < tones.size(); ++i) if (events[tones[i]].strum) events[tones[i]].strum = std::pair<int, int> { static_cast<int>(i), 4 };
    }
    size_t i = 0;
    std::erase_if(events, [&](const Event&) { return gone[i++]; });
}

// ---------- song form on the finished stream (src/core/form-post.js) ----------

std::vector<Event> postProcess(std::vector<Event> out, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, Rng rng, const BandPlan& band) {
    static const std::vector<std::string> PAUSE_LAYERS { "chords", "pad", "lead", "percussion", "drums" };
    const double pauses = track.pauses;
    const auto transitionAfter = [&](const Section& sec) { return sec.index + 1 < static_cast<int>(sections.size()) ? sections[sec.index + 1].resolved.transition : std::string(); };
    const auto removable = [](const Event& e, const std::string& layer) {
        return e.layer == layer && isSound(e) && (layer != "drums" || !(e.name == "kick" || e.name == "hat" || e.name == "openHat")); // the drums never stop completely
    };
    std::map<int, std::string> paused;
    if (band) for (size_t i = 0; i < band.bars.size(); ++i) { if (band.bars[i].end == "pause") paused[static_cast<int>(i)] = band.bars[i].pause; }
    else for (const Section& sec : sections) {
        for (int i = 3; i < sec.bars; i += 4) {
            if (i == sec.bars - 1 && (sec.fillAtEnd || transitionAfter(sec) == "stop")) continue;
            if (rng.next() >= pauses * pauseFactor(sec.kind)) continue;
            const int bar = sec.start + i;
            std::vector<std::string> candidates;
            for (const auto& layer : PAUSE_LAYERS)
                if (std::any_of(out.begin(), out.end(), [&](const Event& e) { return e.bar == bar && removable(e, layer); })) candidates.push_back(layer);
            if (!candidates.empty()) paused[bar] = rng.pick(candidates);
        }
    }
    if (!paused.empty()) std::erase_if(out, [&](const Event& e) { const auto p = paused.find(e.bar); return p != paused.end() && removable(e, p->second); });

    for (const Section& sec : sections) {
        const int lastBar = sec.start + sec.bars - 1;
        const Bar& b = bars[lastBar];
        const std::string transition = transitionAfter(sec);
        if (transition == "roll" && track.layer("drums") && sec.plays("drums")) {
            const double half = b.beats / 2.0, unit = b.sub == 4 ? 2 : 1, mid = b.steps / 2.0;
            std::vector<double> steps;
            for (double s = mid; s < mid + (b.steps - mid) / 2; s += unit) steps.push_back(s);
            for (double s = mid + (b.steps - mid) / 2; s < b.steps; s += unit / 2) steps.push_back(s);
            std::erase_if(out, [&](const Event& e) { return e.bar == lastBar && isHit(e, "drums") && e.beat.value_or(0) >= half && e.name != "kick"; });
            for (size_t k = 0; k < steps.size(); ++k) {
                Event e;
                e.t = r6(std::min(b.start + steps[k] * b.stepSec, b.end - 0.001));
                e.bar = lastBar;
                e.beat = steps[k] / b.sub;
                e.type = Event::Type::hit;
                e.layer = "drums";
                e.name = "snare";
                e.vel = roundVel(0.45 + ((0.95 - 0.45) * static_cast<double>(k)) / static_cast<double>(steps.size() - 1));
                out.push_back(e);
            }
        }
        const int gap = std::min(pauses >= 0.6 ? 2 : 1, b.beats - 1);
        if (transition == "stop" && gap > 0) {
            const double from = b.end - (gap * 60) / track.bpm;
            std::vector<Event> kept;
            for (Event& e : out) {
                if (e.bar != lastBar || !isSound(e)) { kept.push_back(e); continue; }
                if (e.beat.value_or(0) >= b.beats - gap || e.t >= from - 0.01) continue;
                if (e.type == Event::Type::note && e.t + e.dur > from) e.dur = r6(from - e.t);
                kept.push_back(e);
            }
            out = std::move(kept);
        }
    }
    if (track.layer("drums")) {
        for (const Section& sec : sections) {
            if (!sec.resolved.crash || sec.start <= 0) continue;
            Event e;
            e.t = r6(bars[sec.start].start);
            e.bar = sec.start;
            e.beat = 0.0;
            e.type = Event::Type::hit;
            e.layer = "drums";
            e.name = "crash";
            e.vel = 0.9;
            out.push_back(e);
        }
    }
    std::map<int, double> gain;
    for (const Section& sec : sections)
        for (int i = 0; i < sec.bars; ++i) gain[sec.start + i] = std::pow(10.0, std::min(0.0, levelAt(sec.resolved, i)) / 20);
    const double crashFloor = std::pow(10.0, -3.0 / 20);
    for (Event& e : out)
        if (isSound(e)) e.vel = roundVel(e.vel * (e.name == "crash" ? std::max(gain[e.bar], crashFloor) : gain[e.bar]));
    sortByTime(out);
    return out;
}

// ---------- microtiming (src/core/microtiming.js) ----------

std::vector<Event> applyMicrotiming(std::vector<Event> out, const Track& track, const std::vector<Bar>& bars, Rng rng, double amount) {
    using Offsets = std::map<std::string, double>;
    static const Offsets STRAIGHT { { "snare", 5 }, { "ghost", 2 }, { "hat", -1 }, { "openHat", -1 }, { "bass", 3 }, { "chords", 2 } };
    static const Offsets FUNKY { { "snare", 3 }, { "ghost", 4 }, { "bass", 1 }, { "chords", -3 }, { "percussion", -2 } };
    static const Offsets SWING { { "snare", 9 }, { "ghost", 5 }, { "hat", -2 }, { "openHat", -2 }, { "bass", -3 }, { "chords", 4 } };
    static const Offsets LOFI { { "snare", 7 }, { "ghost", 7 }, { "hat", 5 }, { "openHat", 5 }, { "bass", 2 }, { "chords", 5 } }; // everybody drags behind the kick
    static const std::map<std::string, std::string> DRUM_FALLBACK { { "sideStick", "snare" }, { "rimshot", "snare" }, { "ride", "hat" }, { "rideBell", "hat" }, { "hatHalf", "openHat" }, { "hatPedal", "hat" } };
    const bool band = playsBand(track, bars), jazz = track.band == 10 && band, even = jazz && (jazzWay(track.seed) == BandWay::bossa || track.tag("rhythm", "straight"));
    const Offsets& offsets = track.band == 8 && band ? LOFI : jazz ? (even ? STRAIGHT : SWING) : (!bars.empty() && bars[0].sub != 4) || track.tag("rhythm", "swing") ? SWING : track.tag("rhythm", "funky") ? FUNKY : STRAIGHT;
    const double pi = 3.141592653589793;
    struct Drift { double ms, p1, p2, f1, f2; };
    std::map<std::string, Drift> drifts; // every layer draws, playing or not: the order is fixed
    for (const auto& [layer, ms] : std::vector<std::pair<std::string, double>> { { "drums", 2 }, { "bass", 4 }, { "chords", 5 }, { "lead", 5 }, { "percussion", 4 } }) {
        Drift d;
        d.ms = ms;
        d.p1 = 7 + 4 * rng.next();
        d.p2 = 2.5 + 1.5 * rng.next();
        d.f1 = 2 * pi * rng.next();
        d.f2 = 2 * pi * rng.next();
        drifts[layer] = d;
    }
    for (Event& e : out) {
        if (!(amount > 0) || e.layer.empty() || !e.beat) continue;
        const Bar& b = bars[e.bar];
        std::string name = e.layer;
        if (e.layer == "drums") {
            const auto basic = DRUM_FALLBACK.find(e.name);
            name = e.name == "snare" && e.vel < 0.3 ? "ghost" : basic != DRUM_FALLBACK.end() ? basic->second : e.name;
        }
        const auto offset = offsets.find(name);
        const auto found = drifts.find(e.layer); // the pad has none
        const Drift d = found != drifts.end() ? found->second : Drift { 0, 1, 1, 0, 0 };
        const double drift = d.ms * (0.6 * std::sin((2 * pi * e.t) / d.p1 + d.f1) + 0.4 * std::sin((2 * pi * e.t) / d.p2 + d.f2));
        const double ms = amount * (1 * (offset != offsets.end() ? offset->second : 0.0) + 1 * drift);
        const double t = r6(std::min(b.end - 0.001, std::max(b.start, e.t + ms / 1000)));
        if (e.type == Event::Type::note) e.dur = r6(std::max(0.001, e.t + e.dur - t));
        e.t = t;
    }
    sortByTime(out);
    // one voice (bass, lead): no note sounds into the next
    for (const char* layer : { "bass", "lead" }) {
        Event* previous = nullptr;
        for (Event& e : out) {
            if (!isNote(e, layer)) continue;
            if (previous && previous->t + previous->dur > e.t) previous->dur = r6(std::max(0.0, e.t - previous->t));
            previous = &e;
        }
    }
    return out;
}

} // namespace

std::pair<int, int> ownMeter(const std::string& meter) { const Meter& m = METERS.at(meter); return { m.beats, m.sub }; }
std::pair<int, int> ownChordBass(const std::string& quality) { return CHORD_BASS.at(quality); }
Params ownTags(const std::vector<std::string>& tags) {
    Track track;
    track.tags = { { "tags", tags } };
    Rng rng(1);
    return resolveTags(track, rng);
}

double densityAt(const Resolved& r, int barInSection) { return ramp(r.density, r.bars, barInSection); }
double levelAt(const Resolved& r, int barInSection) { return ramp(r.level, r.bars, barInSection); }

int levelOf(double value, const std::vector<double>& thresholds) {
    return static_cast<int>(std::count_if(thresholds.begin(), thresholds.end(), [&](double t) { return value >= t; }));
}

// src/core/form-types.js: TYPE_TABLE and resolveSection
Resolved resolveSection(const Part& part, double dynamics) {
    struct Row { std::vector<std::string> layers; double density[2], level[2]; const char* transition; bool crash; };
    static const std::map<std::string, Row> TYPE_TABLE {
        { "intro", { { "chords", "pad", "bass" }, { -0.25, -0.25 }, { -5, -5 }, "none", false } },
        { "verse", { { "bass", "drums", "chords" }, { -0.15, -0.15 }, { -3, -3 }, "fill", false } },
        { "build", { { "bass", "drums", "chords", "pad" }, { -0.1, 0.25 }, { -4, -1 }, "roll", false } },
        { "chorus", { { "drums", "bass", "chords", "pad" }, { 0.2, 0.2 }, { 0, 0 }, "fill", true } },
        { "bridge", { { "bass", "drums", "chords", "pad" }, { -0.05, -0.05 }, { -2, -2 }, "fill", false } },
        { "break", { { "pad", "chords" }, { -0.4, -0.4 }, { -7, -7 }, "stop", false } },
        { "outro", { { "bass", "chords", "pad", "drums" }, { -0.15, -0.3 }, { -4, -8 }, "none", false } },
    };
    const Row& row = TYPE_TABLE.at(part.type);
    const double factor = clamp(dynamics / 0.6, 0, 1.3 / 0.6);
    Resolved r;
    r.bars = part.bars;
    r.layers = row.layers;
    for (int k = 0; k < 2; ++k) {
        r.level[k] = part.level ? *part.level : clamp(0.0 + (row.level[k] - 0.0) * factor, -24, 0);
        r.density[k] = part.density ? *part.density : clamp(0.2 + (row.density[k] - 0.2) * factor, -1, 1);
    }
    r.transition = part.transition.value_or(row.transition);
    r.crash = part.crash.value_or(row.crash);
    r.attack = part.attack.value_or("");
    return r;
}

Params withSection(Params p, const Resolved& resolved, int barInSection, double randomness) {
    const double d = densityAt(resolved, barInSection);
    const double r = (randomness - 0.5) * 0.4;
    p.drive = clamp(clamp(p.drive, 0.2, 0.75) + d, 0, 1);
    p.bassMovement = clamp(clamp(p.bassMovement, 0.25, 0.6) + d * 0.6, 0, 1);
    p.syncopation = clamp(p.syncopation + d * 0.4 + r, 0, 1);
    return p;
}

// how often the knob for the rests counts in a kind of part (form-post.js)
double pauseFactor(const std::string& kind) {
    static const std::map<std::string, double> PAUSE_FACTOR { { "verse", 0.6 }, { "chorus", 0.25 }, { "bridge", 0.25 }, { "intro", 0.5 }, { "outro", 0.5 }, { "build", 0 }, { "break", 0 } };
    const auto factor = PAUSE_FACTOR.find(kind);
    return factor != PAUSE_FACTOR.end() ? factor->second : 0.0;
}

std::string grooveIdFor(const Track& track) {
    const std::string key = METERS.count(track.meter) ? track.meter : "4/4";
    const auto found = grooves().find(track.groove);
    if (found != grooves().end() && found->second.meter == key) return track.groove;
    return DEFAULT_GROOVE.at(key);
}

Resolved resolvePart(const json& section, const json& feel) {
    const auto number = [&](const char* key) { return section.contains(key) && section.at(key).is_number() ? std::optional<double>(section.at(key).get<double>()) : std::nullopt; };
    Part p;
    p.type = section.at("type").get<std::string>();
    p.bars = section.at("bars").get<int>();
    p.level = number("level");
    p.density = number("density");
    if (section.contains("transition") && section.at("transition").is_string()) p.transition = section.at("transition").get<std::string>();
    if (section.contains("crash") && section.at("crash").is_boolean()) p.crash = section.at("crash").get<bool>();
    if (section.contains("attack") && section.at("attack").is_string()) p.attack = section.at("attack").get<std::string>();
    const bool finite = feel.is_object() && feel.contains("dynamics") && feel.at("dynamics").is_number() && std::isfinite(feel.at("dynamics").get<double>()); // Number.isFinite(feel?.dynamics)
    return resolveSection(p, finite ? feel.at("dynamics").get<double>() : 0.6);
}

std::vector<std::pair<int, int>> phrasesOf(const Section& sec) {
    std::vector<std::pair<int, int>> out;
    for (int s = 0; s < sec.bars; s += 4) out.push_back({ sec.start + s, std::min(4, sec.bars - s) });
    return out;
}

int noteToPc(const std::string& name) {
    static const std::map<char, int> letters { { 'C', 0 }, { 'D', 2 }, { 'E', 4 }, { 'F', 5 }, { 'G', 7 }, { 'A', 9 }, { 'B', 11 } };
    const auto it = name.empty() ? letters.end() : letters.find(name[0]);
    if (it == letters.end()) throw std::runtime_error("Unknown note name: " + name);
    const int shift = name.size() > 1 ? (name[1] == '#' ? 1 : name[1] == 'b' ? -1 : 0) : 0;
    return (it->second + shift + 12) % 12;
}

// src/core/music.js, MODES: the steps of the mode from the key's root
std::vector<int> modePcs(const std::string& keyRoot, const std::string& keyMode) {
    static const std::map<std::string, std::vector<int>> STEPS {
        { "minor", { 0, 2, 3, 5, 7, 8, 10 } }, { "major", { 0, 2, 4, 5, 7, 9, 11 } }, { "dorian", { 0, 2, 3, 5, 7, 9, 10 } },
        { "phrygian", { 0, 1, 3, 5, 7, 8, 10 } }, { "lydian", { 0, 2, 4, 6, 7, 9, 11 } }, { "mixolydian", { 0, 2, 4, 5, 7, 9, 10 } },
    };
    const int root = noteToPc(keyRoot);
    std::vector<int> out;
    for (const int s : STEPS.at(keyMode)) out.push_back((root + s) % 12);
    return out;
}

int riffTone(int root, const std::string& degree, const std::vector<int>& scale) {
    if (degree == "o") return root + 12;
    int tone = root;
    if (degree[0] == 's') for (int n = degree[1] - '0'; n > 0; --n) do ++tone; while (std::find(scale.begin(), scale.end(), tone % 12) == scale.end());
    return tone;
}

double at(const Bar& b, int step, Rng& rng, double swing) {
    const double shift = stepShift(b, step, swing);
    // a tone's own spread, by the tempo: slow songs breathe with up to 20 ms times the looseness's tightness (6 ms by default; real players spread
    // about 5 to 15 ms), from 110 bpm on it stays at the web's 7 ms (2 ms by default): there more sounds messy (the user's listening, 2026-12-05);
    // between 90 and 110 bpm it slides
    const double bpm = 60.0 / (b.stepSec * b.sub);
    const double spread = 0.007 + (0.02 - 0.007) * std::clamp((110.0 - bpm) / 20.0, 0.0, 1.0);
    const double t = b.start + step * b.stepSec + shift + (rng.next() * 2 - 1) * spread * b.jitterScale;
    return r6(clamp(t, b.start, b.end - 0.001));
}
double humanVel(double base, Rng& rng) { return roundVel(base * (0.94 + rng.next() * 0.12)); }

std::vector<int> chordTones(const Chord& chord, int octave) {
    static const std::map<std::string, std::vector<int>> INTERVALS { // src/core/chords.js
        { "maj", { 0, 4, 7 } }, { "min", { 0, 3, 7 } }, { "dim", { 0, 3, 6 } }, { "aug", { 0, 4, 8 } }, { "sus2", { 0, 2, 7 } }, { "sus4", { 0, 5, 7 } },
        { "power", { 0, 7 } }, { "dom7", { 0, 4, 7, 10 } }, { "maj7", { 0, 4, 7, 11 } }, { "min7", { 0, 3, 7, 10 } }, { "m7b5", { 0, 3, 6, 10 } },
        { "dim7", { 0, 3, 6, 9 } }, { "maj6", { 0, 4, 7, 9 } }, { "min6", { 0, 3, 7, 9 } }, { "add9", { 0, 4, 7, 14 } }, { "dom9", { 0, 4, 7, 10, 14 } },
        { "min9", { 0, 3, 7, 10, 14 } }, { "maj9", { 0, 4, 7, 11, 14 } },
    };
    const int base = 12 * (octave + 1) + noteToPc(chord.root);
    std::vector<int> out;
    for (const int i : INTERVALS.at(chord.quality)) out.push_back(base + i);
    return out;
}

std::vector<int> guitarChord(const Chord& chord) {
    // barre shapes, intervals from the bass string's note (the real backing tracks strike chords between about B2 and F4)
    static const std::map<std::string, std::vector<int>> E_SHAPE {
        { "maj", { 0, 7, 12, 16, 19, 24 } }, { "min", { 0, 7, 12, 15, 19, 24 } }, { "dom7", { 0, 7, 10, 16, 19, 24 } }, { "maj7", { 0, 7, 11, 16, 19, 24 } },
        { "min7", { 0, 7, 10, 15, 19, 24 } }, { "sus4", { 0, 7, 12, 17, 19, 24 } }, { "power", { 0, 7, 12 } }, { "maj6", { 0, 7, 9, 16, 19, 24 } },
        { "min6", { 0, 7, 9, 15, 19, 24 } }, { "m7b5", { 0, 10, 15, 18 } },
    };
    static const std::map<std::string, std::vector<int>> A_SHAPE {
        { "maj", { 0, 7, 12, 16, 19 } }, { "min", { 0, 7, 12, 15, 19 } }, { "dom7", { 0, 7, 10, 16, 19 } }, { "maj7", { 0, 7, 11, 16, 19 } },
        { "min7", { 0, 7, 10, 15, 19 } }, { "sus4", { 0, 7, 12, 17, 19 } }, { "sus2", { 0, 7, 12, 14, 19 } }, { "power", { 0, 7, 12 } },
        { "maj6", { 0, 7, 9, 16, 19 } }, { "min6", { 0, 7, 9, 15, 19 } }, { "m7b5", { 0, 6, 10, 15 } }, { "dom9", { 0, 4, 10, 14, 19 } },
        { "min9", { 0, 3, 10, 14, 19 } }, { "add9", { 0, 7, 12, 14, 16 } }, { "dim7", { 0, 6, 9, 15 } }, { "maj9", { 0, 4, 11, 14, 19 } },
    };
    const int pc = noteToPc(chord.root), eFret = (pc - 4 + 12) % 12, aFret = (pc - 9 + 12) % 12;
    const bool e = eFret <= 4;
    const int bass = e ? 40 + eFret : 45 + aFret;
    const auto& shapes = e ? E_SHAPE : A_SHAPE;
    std::vector<int> out;
    if (const auto found = shapes.find(chord.quality); found != shapes.end())
        for (const int i : found->second) out.push_back(bass + i);
    else {
        const std::vector<int> close = chordTones(chord, 3);
        out.push_back(bass);
        for (const int t : close) out.push_back(bass + 12 + t - close[0]);
    }
    return out;
}

bool guitarChords(const Track& track) {
    const Track::Voice& voice = track.voice("chords");
    return voice.id == "sample" && guitarVariant(voice.variant);
}

std::vector<int> chordVoicing(const Track& track, const Chord& chord) {
    if (!guitarChords(track)) return chordTones(chord, 3);
    std::vector<int> shape = guitarChord(chord);
    // funk's comping sits on the high strings (the real groove tracks: about F3 to A4), and Jazz leaves the low ones to the bass
    if ((track.tag("rhythm", "funky") || track.band == 10) && shape.size() > 4) shape.erase(shape.begin(), shape.end() - 4);
    return shape;
}

bool ledChords(const Track& track) {
    const auto job = track.jobs.find("chords");
    if (job == track.jobs.end() || job->second != "led") return false;
    return compingOf(track).part == "high";
}

void voiceChords(std::vector<Bar>& bars, const std::vector<Section>& sections, const Track& track) {
    const bool low = track.band == 9 && guitarChords(track) && playsBand(track, bars); // Metal's power chords lie where its riff does
    const bool led = ledChords(track), withRoot = !track.tag("rhythm", "funky") && track.band != 10;
    std::vector<bool> plays(bars.size(), false);
    for (const Section& sec : sections)
        for (int i = sec.start; i < sec.start + sec.bars && i < static_cast<int>(bars.size()); ++i) plays[static_cast<size_t>(i)] = sec.plays("chords");
    std::optional<Shape> prev;
    const auto voice = [&](const Chord& chord) {
        if (const int root = RIFF_GUITAR + noteToPc(chord.root); low && chord.quality == "power") return std::vector<int> { root, root + 7, root + 12 };
        if (!led) return chordVoicing(track, chord);
        prev = nextShape(prev ? *prev : startShape(chord), chord);
        return prev ? shapeTones(*prev, chord, withRoot) : chordVoicing(track, chord);
    };
    for (size_t i = 0; i < bars.size(); ++i) {
        Bar& b = bars[i];
        if (!plays[i]) prev.reset(); // a part without the chords: the next shape starts anew
        b.tones = voice(b.chord);
        b.secondTones = b.changeStep >= 0 ? voice(b.second) : b.tones;
        if (!plays[i]) prev.reset();
    }
}

} // namespace detail

std::vector<Event> buildEvents(const std::string& trackJson) { return buildSong(trackJson).events; }

std::shared_ptr<const Song> songOf(const std::string& trackJson) {
    static std::mutex lock;
    static std::array<std::pair<std::string, std::shared_ptr<const Song>>, 2> kept; // the newest first
    {
        const std::lock_guard<std::mutex> hold(lock);
        for (const auto& [text, song] : kept) if (song && text == trackJson) return song;
    }
    auto song = std::make_shared<const Song>(buildSong(trackJson));
    const std::lock_guard<std::mutex> hold(lock);
    kept[1] = std::move(kept[0]);
    kept[0] = { trackJson, song };
    return song;
}

namespace detail {

namespace {

// What buildSong decides before the first player: shared with the tests' look at the band's plan.
struct SongSetup {
    Track track;
    Params params;
    const Groove* groove;
    std::vector<Section> sections;
    std::vector<Bar> bars;
    BandPlan band;
    KeysPlan keys;
};

SongSetup setupOf(const std::string& trackJson) {
    SongSetup out { parseTrack(trackJson), {}, nullptr, {}, {}, {}, {} };
    const Track& track = out.track;
    const Rng master(track.seed);
    Rng tagRng = master.fork("tags");
    Params params = resolveTags(track, tagRng);
    if (track.variety) {
        Rng driftRng = master.fork("drift");
        params = driftParams(params, driftRng);
        params.variety = true;
    }
    out.params = applyComplexity(params, track.complexity);
    out.groove = &grooves().at(grooveIdFor(track));
    Rng arrangementRng = master.fork("arrangement");
    out.sections = track.hasForm ? buildFormArrangement(track) : buildArrangement(track, out.params, arrangementRng);
    out.bars = barTimeline(track);
    if (playsBand(track, out.bars)) out.band = planBand(track, out.bars, out.sections, out.params, *out.groove, master.fork("band"));
    if (out.band.swing) out.params.swing = *out.band.swing;
    if (out.band && track.keys && !track.strum) out.keys = planKeys(track, out.bars, out.sections, out.params, out.band, master.fork("keys"));
    return out;
}

} // namespace

} // namespace detail

detail::BandPlan bandOf(const std::string& trackJson) { return detail::setupOf(trackJson).band; }
detail::KeysPlan keysOf(const std::string& trackJson) { return detail::setupOf(trackJson).keys; }

Song buildSong(const std::string& trackJson) {
    using namespace detail;
    SongSetup setup = setupOf(trackJson);
    const Track& track = setup.track;
    const Params& params = setup.params;
    const Groove& g = *setup.groove;
    const std::vector<Section>& sections = setup.sections;
    std::vector<Bar>& bars = setup.bars;
    const Rng master(track.seed);
    // microtiming.js, timingOf: strength and tightness from the looseness knob
    // a sequencer's style is on the grid until the knob is over its middle
    const double knob = track.loose.value_or(0.5), loose = setup.band && setup.band.bars.front().synthwave() ? std::max(0.0, 2 * knob - 1) : knob;
    const double amount = loose < 0.5 ? 3 * loose : 1.5 + 7 * (loose - 0.5);
    const double tight = loose < 0.5 ? 0.6 * loose : 0.3 + 1.4 * (loose - 0.5);
    // without a plan (3/4, 5/4) a new blues shuffles as it did with the tag swing
    const bool shuffles = setup.band ? setup.band.swung : isNewBlues(track) && !track.tag("rhythm", "straight");
    for (Bar& b : bars) { b.jitterScale = tight; b.shuffle = !shuffles ? params.shuffle : setup.band ? setup.band.shuffle : BAND_SHUFFLE; }
    voiceChords(bars, sections, track);
    const KeysPlan& keys = setup.keys;
    const bool ownKeys = !keys.instrument.empty();
    if (ownKeys) for (size_t i = 0; i < bars.size(); ++i) { bars[i].tones = keys.shapes[i][0]; bars[i].secondTones = keys.shapes[i][1]; } // for the picked parts

    std::vector<Event> events;
    events.reserve(bars.size() * 128); // most songs' events; growing moves them all
    for (const Bar& b : bars) {
        Event e;
        e.t = r6(b.start);
        e.bar = b.index;
        e.beat = 0.0;
        e.chordRoot = b.chord.root;
        e.chordQuality = b.chord.quality;
        events.push_back(e);
        if (b.changeStep >= 0) { // a half-bar chord: its own chord event where it starts
            Event c = e;
            c.t = r6(b.start + b.changeStep * b.stepSec);
            c.beat = static_cast<double>(b.changeStep) / b.sub;
            c.chordRoot = b.second.root;
            c.chordQuality = b.second.quality;
            events.push_back(c);
        }
    }
    for (const Section& sec : sections) {
        const int last = sec.start + sec.bars - 1;
        Event e;
        e.type = Event::Type::marker;
        if (track.hasForm) {
            e.t = r6(bars[sec.start].start);
            e.bar = sec.start;
            e.beat = 0.0;
            e.name = "section";
            e.kind = sec.kind;
            e.index = sec.index;
            events.push_back(e);
        }
        if (sec.fillAtEnd) {
            Event fill;
            fill.type = Event::Type::marker;
            fill.t = r6(bars[last].start);
            fill.bar = last;
            fill.name = "fill";
            events.push_back(fill);
        }
    }

    // One random stream per layer, in the order of the layers (it decides the order of events at the same time).
    // With a form: per 4-bar phrase a new pattern with probability `randomness` (the coin has its own stream), and
    // whenever the density ramps. Lead and percussion follow another layer and have no coin: they keep their state
    // over the whole part.
    const auto run = [&](const std::string& layer, auto section, auto play) {
        if (!track.layer(layer)) return;
        Rng rng = master.fork(layer);
        Rng coin = master.fork("form:" + layer);
        const bool tossed = track.hasForm && layer != "lead" && layer != "percussion";
        for (const Section& sec : sections) {
            if (!sec.plays(layer)) continue;
            const int last = sec.start + sec.bars - 1;
            const auto paramsAt = [&](int i) { return track.hasForm ? withSection(params, sec.resolved, i - sec.start, track.randomness) : params; };
            decltype(section(params, rng, sec)) v {};
            double prevDensity = std::numeric_limits<double>::quiet_NaN();
            const auto phrases = track.hasForm ? phrasesOf(sec) : std::vector<std::pair<int, int>> { { sec.start, sec.bars } };
            for (const auto& [start, count] : phrases) {
                const double density = track.hasForm ? densityAt(sec.resolved, start - sec.start) : 0.0;
                const bool coinHit = start != sec.start && tossed && coin.next() < track.randomness;
                if (start == sec.start || coinHit || (tossed && density != prevDensity)) v = section(paramsAt(start), rng, sec);
                prevDensity = density;
                for (int i = start; i < start + count; ++i) play(bars[i], v, rng, paramsAt(i), sec.fillAtEnd && i == last);
            }
        }
    };
    run("drums",
        [&](const Params& p, Rng& rng, const Section& sec) { return drumSection(p, rng, g, sec); },
        [&](const Bar& b, const DrumVoicing& v, Rng& rng, const Params& p, bool fill) {
            const BandBar* plan = setup.band.at(b.index);
            playDrums(events, b, v, rng, p, plan ? plan->fillBeats : fill ? g.fillBeats : 0, g, plan);
        });
    const double approach = bassApproach(profileOf(track));
    // a third for a third of the fifths; metal (rock in a dark mood) seldom (the real metal basses: 2 % thirds)
    const double thirds = profileOf(track) == "rock" && track.tag("mood", "dark") ? 0.1 : 0.35;
    const BassColours colours = bassColours(track);
    run("bass",
        [&](const Params& p, Rng& rng, const Section&) {
            const int step = levelOf(p.bassMovement, g.bassThresholds);
            return rng.pick(pool(g.bassTiers[step], g.bassExtra[step], p));
        },
        [&](const Bar& b, const BassPattern* v, Rng& rng, const Params& p, bool) {
            const BandBar* plan = setup.band.at(b.index);
            if (plan) playBass(events, b, plan->bass, rng, p, g, plan->end == "bass" || plan->hasWay() ? 1 : approach, 0, BassColours {}, plan, track); // the plan has its own thirds and colours, with a way its own chance for the approach
            else playBass(events, b, *v, rng, p, g, approach, thirds, colours, nullptr, track);
        });
    run("chords",
        [&](const Params& p, Rng& rng, const Section& sec) { return chordsSection(p, rng, g, sec.hasResolved ? sec.resolved.attack : std::string()); },
        [&](const Bar& b, const ChordPattern& v, Rng& rng, const Params& p, bool) {
            const BandBar* plan = setup.band.at(b.index);
            if (ownKeys && (plan->picksItself() ? !v.mix : !v.arp)) playKeys(events, bars, b.index, keys.chords[static_cast<size_t>(b.index)], keys.instrument == "organ", rng, p);
            else {
                const bool last = b.index + 1 == static_cast<int>(bars.size());
                playChords(events, b, v, rng, p, g, track, plan, keys, last ? nullptr : &b + 1, last ? nullptr : setup.band.at(b.index + 1));
            }
        });
    run("pad",
        [](const Params&, Rng&, const Section&) { return 0; }, // the pad has no pattern to choose
        [&](const Bar& b, int, Rng& rng, const Params& p, bool) { playPad(events, b, rng, p, keys ? &keys.pad[static_cast<size_t>(b.index)] : nullptr); });
    run("lead",
        [](const Params&, Rng&, const Section& sec) { LeadState v; v.start = sec.start; v.bars = sec.bars; return v; },
        [&](const Bar& b, LeadState& v, Rng& rng, const Params& p, bool fill) { playLead(events, b, v, rng, p, fill, g.arpStep, track); });
    run("percussion",
        [](const Params&, Rng&, const Section&) { return 0; },
        [&](const Bar& b, int, Rng& rng, const Params& p, bool) { playPercussion(events, b, rng, p, track.jobs.at("percussion"), g.drumThresholds, g.cycle, g.drumTiers[1].snare); });

    sortByTime(events);
    if (track.hasForm) events = postProcess(std::move(events), track, bars, sections, master.fork("form"), setup.band);
    events = articulate(events, track, bars, sections, params, master.fork("art"), setup.band, keys);
    Song song;
    song.events = applyMicrotiming(std::move(events), track, bars, master.fork("timing"), amount);
    for (const char* layer : { "chords", "pad" }) if (track.voice(layer).id == "modeld") atMostFour(song.events, layer, bars);
    playDrone(song.events, track, bars, sections, params, setup.band);
    playSequences(song.events, track, bars, sections, params, setup.band);
    song.bpm = track.bpm;
    song.seed = track.seed;
    for (const Bar& b : bars) song.barBeats.push_back(b.beats);
    return song;
}

} // namespace btg
