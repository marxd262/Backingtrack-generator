// The band's plan (src/band.h, docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md, 2026-12-24-band-rock-design.md and 2026-12-24-band-reggae-country-design.md): what the plan promises, and that the players keep to it.
//   btg_band_tests <track-funk.json> [--show <style> <variant> [epiano|organ|synth]]   --show prints a song's plan and checks nothing; --only <block> runs one block
// Not part of btg_logic_tests, which runs for minutes: nothing here is frozen, the checks are properties over several songs.
#include "../src/band.h"
#include "../src/form_internal.h"
#include "../src/keys.h"
#include "../src/profiles.h"
#include "../src/timbre.h"
#include "btg/generator.h"
#include "btg/session.h"
#include "btg/track.h"
#include "fnv.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

using Json = nlohmann::ordered_json;
using namespace btg::detail;

extern const unsigned char btg_music_json[]; // native/core/data/music.json, embedded by CMake
extern const unsigned int btg_music_json_size;

namespace {

const int VARIANTS[] = { 17, 42, 77, 101, 150, 203 };
const std::vector<std::string> ROCKS { "rock", "hardrock", "poppunk" };
const std::vector<std::string> NEWEST { "reggae", "country" }; // the styles of the field's 3
const std::vector<std::string> SOFT { "psych", "dreamy" };     // ... and 4
bool isRock(const std::string& style) { return std::find(ROCKS.begin(), ROCKS.end(), style) != ROCKS.end(); }
Json base;                       // tests/track-funk.json
std::map<std::string, Json> styles; // tags, bpm and voices of a style

int wrong = 0, checks = 0;
void check(bool ok, const std::string& what) { ++checks; if (!ok) { std::printf("FAIL: %s\n", what.c_str()); ++wrong; } }
int failedBlocks = 0;
std::string only; // --only <block>: the others are left out
void block(const char* name, const std::function<void()>& body) {
    if (!only.empty() && only != name) return;
    wrong = checks = 0;
    try { body(); } catch (const std::exception& e) { std::printf("FAIL: %s threw: %s\n", name, e.what()); ++wrong; }
    std::printf("%s: %d of %d checks wrong\n", name, wrong, checks);
    failedBlocks += wrong > 0;
}

Json chord(const char* root, const char* quality) { return { { "root", root }, { "quality", quality } }; }
Json part(const char* type, int bars) { return { { "type", type }, { "bars", bars } }; }
void formOf(Json& t, const std::vector<Json>& parts, double randomness = 0.5, double pauses = 0.4) {
    int length = 0;
    for (const Json& p : parts) length += p.at("bars").get<int>();
    t["form"] = { { "sections", parts }, { "feel", { { "structure", 0.6 }, { "dynamics", 0.6 }, { "pauses", pauses }, { "randomness", randomness } } } };
    t["length"] = length;
}
Json songOf(const std::string& style, int seed, double randomness = 0.5, double pauses = 0.4) {
    Json t = base;
    t["seed"] = seed;
    t["band"] = style == "jazz" ? 10 : style == "metal" ? 9 : style == "lofi" ? 8 : style == "ballad" ? 11 : style == "synthwave" ? 6 : isRock(style) ? 2 : std::find(NEWEST.begin(), NEWEST.end(), style) != NEWEST.end() ? 3 : std::find(SOFT.begin(), SOFT.end(), style) != SOFT.end() ? 4 : 1;
    t["tags"] = styles.at(style).at("tags");
    t["bpm"] = styles.at(style).at("bpm");
    t["layers"] = { { "drums", true }, { "bass", true }, { "chords", true }, { "pad", true }, { "lead", false }, { "percussion", false } };
    for (const auto& [layer, voice] : styles.at(style).at("voices").items()) t["voices"][layer] = voice;
    if (style == "blues") {
        t["tags"]["rhythm"] = { "swing" }; // as the style had it with the rules 1
        t["key"] = { { "root", "A" }, { "mode", "mixolydian" } };
        t["bars"] = Json::array();
        for (const char* root : { "A", "D", "A", "A", "D", "D", "A", "A", "E", "D", "A", "E" }) t["bars"].push_back({ { "chord", chord(root, "dom7") }, { "beats", 4 } });
        formOf(t, { part("verse", 12), part("chorus", 12), part("verse", 12) }, randomness, pauses);
    } else formOf(t, { part("intro", 4), part("verse", 12), part("chorus", 8), part("verse", 12), part("bridge", 8), part("chorus", 8) }, randomness, pauses);
    return t;
}
Json waySong(const std::string& style, int seed, double randomness = 0.5, double pauses = 0.4) { // a song by the rules 5, its tags as the style has them
    Json t = songOf(style, seed, randomness, pauses);
    t["band"] = 5;
    t["keys"] = 1;
    if (style == "blues") t["tags"]["rhythm"] = Json::array();
    return t;
}
BandPlan planOf(const Json& t) { return btg::bandOf(btg::normalizeTrack(t.dump())); }
// the keys, see src/keys.h
const std::map<std::string, Json> KEYS { { "epiano", { { "id", "epiano" }, { "variant", "rhodes" } } }, { "organ", { { "id", "organ" }, { "variant", "jazz" } } }, { "synth", { { "id", "synth" }, { "variant", "classic" } } } };
const std::map<KeyWay, std::string> WAY_NAMES { { KeyWay::none, "none" }, { KeyWay::figure, "figure" }, { KeyWay::hold, "hold" }, { KeyWay::through, "through" }, { KeyWay::lie, "lie" }, { KeyWay::stabs, "stabs" },
                                                { KeyWay::riff, "riff" }, { KeyWay::broken, "broken" }, { KeyWay::chords, "chords" }, { KeyWay::skank, "skank" }, { KeyWay::bubble, "bubble" } };
Json keysSong(const std::string& style, int seed, const std::string& instrument, double randomness = 0.5) {
    Json t = songOf(style, seed, randomness);
    t["keys"] = 1;
    if (KEYS.count(instrument)) t["voices"]["chords"] = KEYS.at(instrument);
    else if (style == "dreamy") t["voices"]["chords"] = { { "id", "sample" }, { "variant", "twelve" } }; // its own voice is an e-piano
    if (std::find(SOFT.begin(), SOFT.end(), style) != SOFT.end()) std::erase(t["tags"]["synths"].get_ref<Json::array_t&>(), Json("arpeggio")); // so that every part is struck; the picked ones: softPlayChecks
    return t;
}
// The Model D under the chords (docs/superpowers/plans/2026-12-25-poly-synth.md, Task 2) plays the synth's part, no strike of more than four tones; what it leaves out of one are octaves and the fifth.
void modelDChecks() {
    int strikes = 0, thinned = 0;
    for (const std::string style : { "funk", "blues", "rock", "dreamy", "psych", "reggae" }) for (int seed = 1; seed <= 12; ++seed) {
        Json t = keysSong(style, seed, "synth");
        t["layers"]["pad"] = true;
        t["tags"]["synths"] = { "widePad" };
        t["fullness"] = 1;
        if (seed % 2) for (const char* field : { "band", "keys" }) t.erase(field); // a song without the plan strikes the whole chord, a wide pad twice that
        Json d = t;
        t["voices"]["pad"] = { { "id", "synth" }, { "variant", "classic" } };
        for (const char* layer : { "chords", "pad" }) d["voices"][layer] = { { "id", "modeld" }, { "variant", "poly" } };
        const auto of = [](const Json& song) {
            std::map<std::tuple<std::string, double>, std::set<int>> out;
            for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(song.dump()))) if ((e.layer == "chords" || e.layer == "pad") && e.type == btg::Event::Type::note) out[{ e.layer, e.t }].insert(e.midi);
            return out;
        };
        const auto classic = of(t), poly = of(d);
        bool same = classic.size() == poly.size(), four = true, kept = true;
        for (const auto& [at, tones] : poly) {
            ++strikes;
            const auto was = classic.find(at);
            if (was == classic.end()) { same = false; continue; }
            if (tones.size() > 4) four = false;
            if (was->second.size() <= 4 ? tones != was->second : tones.size() != 4) same = false;
            if (was->second.size() > 4) {
                ++thinned;
                std::set<int> before, after;
                for (const int m : was->second) before.insert(m % 12);
                for (const int m : tones) { after.insert(m % 12); if (!was->second.count(m)) same = false; }
                if (*tones.begin() != *was->second.begin() || after.size() < std::min<size_t>(4, before.size())) kept = false;
            }
        }
        const std::string what = style + " " + std::to_string(seed);
        check(same, what + ": the Model D plays other strikes than the synth");
        check(four, what + ": more than four tones at once");
        check(kept, what + ": a tone is lost while an octave of another stays");
    }
    std::printf("modeld: %d strikes, %d of them thinned to four tones\n", strikes, thinned);
    check(strikes > 1000 && thinned > 50, "hardly a strike to thin");
}
KeysPlan keysPlanOf(const Json& t) { return btg::keysOf(btg::normalizeTrack(t.dump())); }
std::map<int, std::vector<KeyNote>> strokesOf(const std::vector<KeyNote>& bar) { std::map<int, std::vector<KeyNote>> out; for (const KeyNote& n : bar) out[n.step].push_back(n); return out; }

struct Place { std::string kind; int part = 0, bar = 0, bars = 0, rep = 0; }; // a bar of the song in its form
std::vector<Place> placesOf(const Json& t) {
    std::vector<Place> out;
    std::map<std::string, int> seen;
    int index = 0;
    for (const Json& p : t.at("form").at("sections")) {
        const std::string kind = p.at("type");
        const int rep = seen[kind]++, bars = p.at("bars");
        for (int i = 0; i < bars; ++i) out.push_back({ kind, index, i, bars, rep });
        ++index;
    }
    return out;
}
std::vector<int> stepsOf(const std::vector<BassStep>& pattern) { std::vector<int> out; for (const BassStep& s : pattern) out.push_back(s.step); return out; }
bool has(const std::vector<int>& list, int s) { return std::find(list.begin(), list.end(), s) != list.end(); }
bool within(const std::vector<int>& few, const std::vector<int>& many) { return std::all_of(few.begin(), few.end(), [&](int s) { return has(many, s); }); }
bool plain(const BandBar& b) { return b.end.empty() && !b.turnaround; }
bool sameSteps(const BandBar& a, const BandBar& b) { return a.kick == b.kick && a.shared == b.shared && a.ghosts == b.ghosts && stepsOf(a.bass) == stepsOf(b.bass) && a.chords == b.chords && a.chucks == b.chucks; }

void planChecks() {
    const auto forSongs = [](const std::function<void(const std::string&, const Json&, const std::string&)>& body, double randomness = 0.5) {
        for (const char* style : { "funk", "blues" }) for (const int seed : VARIANTS) body(style, songOf(style, seed, randomness), std::string(style) + " " + std::to_string(seed) + ": ");
    };
    // 1: which songs have a plan
    {
        const auto none = [](const std::function<void(Json&)>& change) { Json t = songOf("funk", 17); change(t); return !planOf(t); };
        check(static_cast<bool>(planOf(songOf("funk", 17))) && static_cast<bool>(planOf(songOf("blues", 17))), "funk or blues has no plan");
        check(none([](Json& t) { t.erase("band"); }), "a song without the field has a plan");
        for (const auto& [beats, unit] : std::vector<std::pair<int, int>> { { 6, 8 }, { 5, 4 }, { 12, 8 }, { 3, 4 } })
            check(none([&](Json& t) { t["meter"] = { beats, unit }; const int pulses = unit == 8 ? beats / 3 : beats; for (Json& b : t["bars"]) b["beats"] = pulses; }), "a song in " + std::to_string(beats) + " has a plan");
        check(none([](Json& t) { t["bars"][1]["beats"] = 2; }), "a song with a bar of two beats has a plan");
        check(none([](Json& t) { t["groove"] = "latin"; }), "the latin groove has a plan");
        check(none([](Json& t) { t["tags"] = styles.at("rock").at("tags"); }), "rock has a plan by the rules of funk and blues");
    }
    // 2 and 7: a figure keeps its kick and its shared hits, whatever the knob says
    forSongs([](const std::string&, const Json& t, const std::string& name) {
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        std::map<std::pair<int, int>, const BandBar*> first;
        bool same = true, inKick = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const auto [it, isNew] = first.try_emplace({ b.figure, places[i].bar % 2 }, &b);
            same = same && it->second->kick == b.kick && it->second->shared == b.shared;
            inKick = inKick && within(b.shared, b.kick) && has(b.kick, 0) && std::is_sorted(b.kick.begin(), b.kick.end());
        }
        check(plan.bars.size() == places.size() && same, name + "a figure's kick or shared hits move");
        check(inKick, name + "a shared hit without the kick, or a bar without a kick on the one");
        for (const auto& [key, b] : first) if (key.second == 0) {
            std::vector<int> off;
            for (const BandBar* half : { b, first.at({ key.first, 1 }) }) for (const int s : half->shared) if (s % 4) off.push_back(s);
            check(has(b->shared, 0) && !has(first.at({ key.first, 1 })->shared, 0) && off.size() == 1, name + "figure " + std::to_string(key.first) + " has not its one and one unaccented shared hit");
        }
    }, 1.0);
    // 3: with the knob to the left a kind of part is the same bar for bar
    forSongs([](const std::string&, const Json& t, const std::string& name) {
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        std::map<std::pair<std::string, int>, const BandBar*> first;
        bool same = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) if (plain(plan.bars[i])) {
            const auto [it, isNew] = first.try_emplace({ places[i].kind, places[i].bar % 2 }, &plan.bars[i]);
            same = same && sameSteps(*it->second, plan.bars[i]);
        }
        check(same, name + "a part plays another figure where nothing may change");
    }, 0.0);
    // 4: in the middle about every fifth of the free places changes when a part returns
    for (const char* style : { "funk", "blues" }) {
        int own = 0, moved = 0;
        for (int seed = 1; seed <= 40; ++seed) {
            const Json t = songOf(style, seed);
            const BandPlan plan = planOf(t);
            const int one = std::string(style) == "funk" ? 4 : 0, two = 24; // the first bars of the two verses
            for (int k = 0; k < 2; ++k) {
                const BandBar &a = plan.bars[one + k], &b = plan.bars[two + k];
                const auto count = [&](const std::vector<int>& before, const std::vector<int>& after) { for (const int s : before) if (!has(a.kick, s) && s % 4) { ++own; moved += !has(after, s); } };
                count(stepsOf(a.bass), stepsOf(b.bass));
                count(a.chords, b.chords);
            }
        }
        std::printf("band plan: %s: %d of %d free places move when the verse returns\n", style, moved, own);
        check(moved > 0.1 * own && moved < 0.3 * own, std::string(style) + ": not about every fifth free place moves");
    }
    // ... and far to the right it is another selection, no thinner one
    for (const char* style : { "funk", "blues" }) {
        size_t before = 0, after = 0, others = 0;
        for (int seed = 1; seed <= 40; ++seed) {
            const BandPlan plan = planOf(songOf(style, seed, 1, 0));
            const int one = std::string(style) == "funk" ? 4 : 0, two = 24;
            bool other = false;
            for (int k = 0; k < 2; ++k) {
                const BandBar &a = plan.bars[one + k], &b = plan.bars[two + k];
                before += a.bass.size() + a.chords.size();
                after += b.bass.size() + b.chords.size();
                other = other || !sameSteps(a, b);
            }
            others += other;
        }
        std::printf("band plan: %s: %d of 40 returning verses are others with the knob to the right, %d strikes before, %d after\n", style, static_cast<int>(others), static_cast<int>(before), static_cast<int>(after));
        check(others >= 20 && after > 0.97 * before && after < 1.03 * before, std::string(style) + ": a returning verse gets thinner, or stays the same with the knob to the right");
    }
    // 5: editing one part leaves the others their figures
    forSongs([](const std::string& style, const Json& t, const std::string& name) {
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const int edited = style == "funk" ? 1 : 0;
        for (const auto& [field, value] : std::vector<std::pair<std::string, Json>> { { "density", 0.6 }, { "density", -0.6 }, { "level", -9 }, { "attack", "pick" } }) {
            Json u = t;
            u["form"]["sections"][edited][field] = value;
            const BandPlan other = planOf(u);
            bool same = other.bars.size() == plan.bars.size();
            for (size_t i = 0; same && i < plan.bars.size(); ++i) if (places[i].part != edited) same = plan.bars[i] == other.bars[i];
            check(same, name + field + " of one part changes another");
        }
        Json u = t;
        u["form"]["sections"][edited]["bars"] = 24;
        u["length"] = t.at("length").get<int>() + 12;
        const BandPlan other = planOf(u);
        const auto moved = placesOf(u);
        bool same = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) for (size_t k = 0; k < moved.size(); ++k)
            if (moved[k].part == places[i].part && moved[k].bar == places[i].bar) same = same && plan.bars[i].kick == other.bars[k].kick && plan.bars[i].shared == other.bars[k].shared;
        check(same, name + "a longer part changes a figure");
    });
    // 6: a thinner part plays the same figure with fewer places
    forSongs([](const std::string& style, const Json& t, const std::string& name) {
        const int edited = style == "funk" ? 1 : 0;
        Json thin = t, dense = t;
        thin["form"]["sections"][edited]["density"] = -0.5;
        dense["form"]["sections"][edited]["density"] = 0.6;
        const BandPlan few = planOf(thin), many = planOf(dense);
        const auto places = placesOf(t);
        bool subset = true;
        size_t less = 0, more = 0;
        for (size_t i = 0; i < places.size(); ++i) if (places[i].part == edited && plain(few.bars[i]) && plain(many.bars[i])) {
            const BandBar &a = few.bars[i], &b = many.bars[i];
            subset = subset && within(stepsOf(a.bass), stepsOf(b.bass)) && within(a.chords, b.chords) && within(a.ghosts, b.ghosts);
            less += a.bass.size() + a.chords.size() + a.ghosts.size();
            more += b.bass.size() + b.chords.size() + b.ghosts.size();
        }
        check(subset && less < more, name + "a thinner part is no selection of the denser one");
    });
    // 8 and 9: the styles' figures
    forSongs([](const std::string& style, const Json& t, const std::string& name) {
        bool onKick = true, count = true, backbeat = true, gaps = true, chucks = true, even = true, quarters = true;
        for (const BandBar& b : planOf(t).bars) {
            const std::vector<int> bass = stepsOf(b.bass);
            if (!b.end.empty() || b.turnaround) continue;
            if (style == "funk") {
                onKick = onKick && within(b.kick, bass);
                count = count && bass.size() >= 4 && bass.size() <= 7;
                for (const int s : { 4, 12 }) backbeat = backbeat && (has(b.kick, s) || !has(bass, s));
                for (const int s : b.chords) gaps = gaps && (has(b.shared, s) || !has(bass, s));
                chucks = chucks && b.chucks.size() <= (16 - b.chords.size()) / 2 && !b.chucks.empty() && std::none_of(b.chucks.begin(), b.chucks.end(), [&](int s) { return has(b.chords, s); });
            } else {
                for (const int s : b.kick) even = even && s % 2 == 0;
                for (const int s : { 0, 4, 8, 12 }) quarters = quarters && has(bass, s);
                chucks = chucks && b.chucks.empty();
            }
        }
        check(onKick && count && backbeat, name + "the funk bass misses a kick, has too many or too few tones or plays the backbeat");
        check(gaps && chucks, name + "the guitar strikes into the bass, or its chucks are wrong");
        check(even && quarters, name + "the blues has a kick between the eighths or a quarter without the bass");
    });
    // 10 and 11: one player ends a phrase
    {
        std::map<std::string, std::pair<int, int>> fills; // bars with a drum fill, bars
        int middle = 0, right = 0;
        for (const char* style : { "funk", "blues" }) for (int seed = 1; seed <= 40; ++seed) {
            for (const double pauses : { 0.0, 0.4, 1.0 }) {
                Json t = songOf(style, seed, 0.5, pauses);
                if (pauses == 1) { // a long picked part: the bass alone could end one phrase after the other
                    Json& picked = t["form"]["sections"][1];
                    t["length"] = t.at("length").get<int>() + 24 - picked.at("bars").get<int>();
                    picked["bars"] = 24;
                    picked["attack"] = "pick";
                }
                const BandPlan plan = planOf(t);
                const auto places = placesOf(t);
                bool places4 = true, alternate = true, layers = true, rests = false;
                std::string before;
                for (size_t i = 0; i < plan.bars.size(); ++i) {
                    const BandBar& b = plan.bars[i];
                    const bool last = places[i].bar + 1 == places[i].bars;
                    if (!b.end.empty()) places4 = places4 && (places[i].bar % 4 == 3 || last);
                    layers = layers && (b.end == "pause" ? b.pause == "chords" || b.pause == "pad" : b.pause.empty()) && (b.end == "drums") == (b.fillBeats > 0);
                    if (places[i].bar % 4 == 3 || last) {
                        alternate = alternate && (b.end.empty() || b.end == "pause" || b.end != before);
                        before = last ? "" : b.end;
                    }
                    if (pauses == 0) { rests = rests || b.end == "pause"; fills[style].first += b.fillBeats > 0; ++fills[style].second; }
                    else (pauses < 1 ? middle : right) += b.end == "pause";
                }
                check(places4 && alternate && layers, std::string(style) + " " + std::to_string(seed) + ": a phrase's end in the wrong place, twice by the same player or without its layer");
                check(!rests, std::string(style) + ": a rest with the knob at 0");
            }
        }
        for (const auto& [style, share] : fills) {
            const double part = 100.0 * share.first / share.second;
            std::printf("band plan: %s: %.1f %% of the bars with a drum fill\n", style.c_str(), part);
            check(part >= 10 && part <= 15, style + ": the drums fill too often or too seldom");
        }
        check(right > middle && middle > 0, "the knob for the rests does nothing");
    }
    // 12: the turnaround of a twelve-bar blues
    {
        const auto turns = [](const Json& t) { std::vector<int> out; const BandPlan plan = planOf(t); for (size_t i = 0; i < plan.bars.size(); ++i) if (plan.bars[i].turnaround) out.push_back(static_cast<int>(i)); return out; };
        Json twice = songOf("blues", 17);
        formOf(twice, { part("verse", 24), part("chorus", 12) });
        check(turns(twice) == std::vector<int> { 10, 11, 22, 23, 34, 35 }, "the turnaround is not in the last two bars of every round");
        Json eight = songOf("blues", 17);
        eight["bars"].erase(eight["bars"].begin() + 8, eight["bars"].end());
        check(turns(eight).empty(), "a progression of eight bars has a turnaround");
        Json sixteen = songOf("blues", 17);
        formOf(sixteen, { part("verse", 16), part("chorus", 16) });
        check(turns(sixteen).empty(), "a part of 16 bars has a turnaround");
        const BandBar eleven = planOf(twice).bars[10];
        check(eleven.chords == std::vector<int> { 0, 4, 8 } && stepsOf(eleven.bass) == std::vector<int> { 0, 4, 8 }, "bass and chords do not meet on the first three beats of bar 11");
    }
    // 13: the variants differ
    for (const char* style : { "funk", "blues" }) {
        std::set<std::vector<std::vector<int>>> figures;
        for (const int seed : VARIANTS) {
            const BandPlan plan = planOf(songOf(style, seed));
            std::vector<std::vector<int>> figure;
            for (const int i : { 4, 5 }) for (const auto& steps : { plan.bars[i].kick, stepsOf(plan.bars[i].bass), plan.bars[i].chords }) figure.push_back(steps);
            figures.insert(figure);
        }
        check(figures.size() >= 5, std::string(style) + ": six variants have " + std::to_string(figures.size()) + " figures");
    }
    // 14: a song without a form
    for (const int seed : VARIANTS) {
        Json t = songOf("funk", seed);
        t.erase("form");
        t["length"] = 32;
        const BandPlan plan = planOf(t);
        bool ok = plan.bars.size() == 32;
        for (size_t i = 0; ok && i < 32; ++i) ok = plan.bars[i].figure == 0 && plan.bars[i].end != "pause" && (plan.bars[i].fillBeats == 2) == (i % 8 == 7 && i != 31);
        check(ok, "a song without a form has no plan, rests, or no fill at the end of its eights");
    }
}

// ---------- rock, hard rock and pop-punk ----------

const std::vector<int> EIGHTHS { 0, 2, 4, 6, 8, 10, 12, 14 };
const std::map<std::string, std::vector<std::pair<BandWay, double>>> WAYS {
    { "rock", { { BandWay::straight, 0.4 }, { BandWay::driving, 0.3 }, { BandWay::figure, 0.3 } } },
    { "hardrock", { { BandWay::stops, 0.4 }, { BandWay::riff, 0.4 }, { BandWay::hardDriving, 0.2 } } },
    { "poppunk", { { BandWay::popRiff, 0.45 }, { BandWay::punk, 0.4 }, { BandWay::four, 0.15 } } },
    { "reggae", { { BandWay::onTheOne, 0.5 }, { BandWay::oneDrop, 0.3 }, { BandWay::steppers, 0.2 } } },
    { "country", { { BandWay::honkyTonk, 0.3 }, { BandWay::countryRock, 0.25 }, { BandWay::withKick, 0.2 }, { BandWay::boomChick, 0.15 }, { BandWay::train, 0.1 } } } };
BandWay wayOf(const Json& t) { return planOf(t).bars.at(0).way; }
bool chorusOf(const BandBar& b) { return b.figure == 1; }
void forRocks(const std::function<void(const std::string&, const Json&, const std::string&)>& body, double randomness = 0.5) {
    for (const std::string& style : ROCKS) for (const int seed : VARIANTS) body(style, songOf(style, seed, randomness), style + " " + std::to_string(seed) + ": ");
}

void rockPlanChecks() {
    // 1: which songs have a plan
    for (const std::string& style : ROCKS) {
        const auto with = [&](const std::function<void(Json&)>& change) { Json t = songOf(style, 17); change(t); return static_cast<bool>(planOf(t)); };
        check(with([](Json&) {}), style + " has no plan");
        check(!with([](Json& t) { t["band"] = 1; }) && !with([](Json& t) { t.erase("band"); }), style + " has a plan with the field at 1 or without it");
        check(!with([](Json& t) { t["bars"][1]["beats"] = 2; }) && !with([](Json& t) { t["groove"] = "latin"; }), style + " has a plan in a bar of two beats or in latin");
        for (const int seed : VARIANTS) {
            Json t = songOf(style, seed);
            const BandPlan one = planOf(t);
            t["band"] = 3;
            check(one.bars == planOf(t).bars, style + " has another plan with the field at 3");
        }
    }
    for (const char* style : { "funk", "blues" }) for (const int seed : VARIANTS) {
        Json t = songOf(style, seed);
        const BandPlan one = planOf(t);
        for (const int band : { 2, 3 }) {
            t["band"] = band;
            check(one.bars == planOf(t).bars && !one.bars.at(0).hasWay(), std::string(style) + " has another plan with the field at " + std::to_string(band));
        }
    }
    // 2: the way to play follows from the variant and the style alone
    {
        using enum BandWay;
        const std::map<std::string, std::vector<BandWay>> expected { { "rock", { straight, driving, driving, figure, straight, figure } }, { "hardrock", { stops, riff, riff, hardDriving, stops, riff } },
                                                                     { "poppunk", { popRiff, punk, popRiff, four, popRiff, punk } } };
        for (const std::string& style : ROCKS) for (size_t k = 0; k < std::size(VARIANTS); ++k) {
            const Json t = songOf(style, VARIANTS[k]);
            bool same = wayOf(t) == expected.at(style)[k];
            for (const double bpm : { 60.0, 200.0 }) { Json u = t; u["bpm"] = bpm; same = same && wayOf(u) == wayOf(t); }
            for (const double knob : { 0.0, 1.0 }) { Json u = t; u["complexity"] = knob; same = same && wayOf(u) == wayOf(t); }
            Json u = t;
            formOf(u, { part("chorus", 16) });
            check(same && wayOf(u) == wayOf(t), style + " " + std::to_string(VARIANTS[k]) + ": another way to play than its variant's");
        }
    }
    // 3: ... and in many variants the ways have their shares
    for (const std::string& style : ROCKS) {
        std::map<BandWay, int> count;
        Json t = songOf(style, 1);
        formOf(t, { part("verse", 4) });
        for (int seed = 1; seed <= 200; ++seed) { t["seed"] = seed; ++count[wayOf(t)]; }
        for (const auto& [way, share] : WAYS.at(style)) check(std::abs(count[way] / 200.0 - share) <= 0.08, style + ": way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 200 variants");
    }
    // 4 and 6: what holds in every bar
    forRocks([](const std::string&, const Json& t, const std::string& name) {
        bool even = true, meet = true, muted = true, stopped = true, figure = true, lengths = true;
        for (const BandBar& b : planOf(t).bars) {
            const std::vector<int> bass = stepsOf(b.bass);
            for (const std::vector<int>* steps : std::initializer_list<const std::vector<int>*> { &b.kick, &bass, &b.chords, &b.cymbals }) even = even && within(*steps, EIGHTHS) && std::is_sorted(steps->begin(), steps->end());
            const bool stop = b.end == "stop";
            meet = meet && has(b.kick, 0) && has(b.shared, 0) && within(b.shared, b.kick) && (stop || b.end == "bass" || within(b.kick, bass)) && (stop || b.end == "chords" || within(b.shared, b.chords));
            if (stop) meet = meet && within(bass, { 0, 2, 4, 6, 8, 10 }) && within(b.chords, { 0, 2, 4, 6, 8, 10 }) && b.bass.back().step + b.bass.back().len <= 12;
            muted = muted && within(b.muted, b.chords) && std::none_of(b.muted.begin(), b.muted.end(), [&](int s) { return b.accent(s); }) && (!chorusOf(b) || b.muted.empty());
            stopped = stopped && b.stopped == (b.way == BandWay::stops && !chorusOf(b));
            const bool shaped = b.way == BandWay::figure || b.way == BandWay::riff || b.way == BandWay::popRiff;
            if (shaped && !chorusOf(b) && b.end.empty()) figure = figure && bass == b.chords;
            for (size_t k = 0; k < b.bass.size(); ++k) {
                const double until = (k + 1 < b.bass.size() ? b.bass[k + 1].step : stop ? 12 : 16) - b.bass[k].step;
                lengths = lengths && (b.bass[k].len == until || (b.way == BandWay::riff && !chorusOf(b) && has(b.muted, b.bass[k].step) && b.bass[k].len == 2));
            }
        }
        check(even, name + "a strike between the eighths");
        check(meet, name + "a bar where kick, bass and guitar do not meet, or that plays on through its stop");
        check(muted, name + "a muted stroke in the chorus, on a shared hit or where the guitar does not strike");
        check(stopped, name + "stopped chords in the wrong place");
        check(figure, name + "bass and guitar play two figures");
        check(lengths, name + "a bass tone ends before the next one");
    });
    // 5: a part that returns
    for (const double randomness : { 0.0, 1.0 }) forRocks([&](const std::string&, const Json& t, const std::string& name) {
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        std::map<std::pair<std::string, int>, const BandBar*> first, plainFirst;
        bool kick = true, all = true;
        int other = 0;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const std::pair<std::string, int> place { places[i].kind, places[i].bar % 2 };
            const BandBar& a = *first.try_emplace(place, &b).first->second;
            kick = kick && a.kick == b.kick && a.shared == b.shared;
            if (!b.end.empty()) continue;
            const BandBar& c = *plainFirst.try_emplace(place, &b).first->second;
            const bool same = sameSteps(b, c) && b.muted == c.muted && b.stopped == c.stopped && b.cymbal == c.cymbal && (places[i].bar == 0 || c.cymbals.empty() || within(c.cymbals, b.cymbals));
            all = all && same;
            other += !same;
        }
        check(kick, name + "a figure's kick or shared hits move");
        if (randomness == 0) check(all, name + "a part plays another figure where nothing may change");
        const BandWay way = plan.bars[0].way;
        if (randomness == 1 && (way == BandWay::straight || way == BandWay::figure || way == BandWay::riff || way == BandWay::popRiff)) check(other > 0, name + "a returning part stays the same with the knob to the right");
    }, randomness);
    // 7: the cymbals stay calm at every tempo, and the chorus is not busier than the verse
    for (const double bpm : { 40.0, 105.0, 139.0, 140.0, 180.0, 181.0, 200.0 }) {
        std::map<std::string, std::set<std::string>> kinds;
        forRocks([&](const std::string& style, const Json& song, const std::string& name) {
            Json t = song;
            t["bpm"] = bpm;
            const BandPlan plan = planOf(t);
            size_t verse = 0, chorus = 0;
            bool calm = true;
            for (const BandBar& b : plan.bars) {
                calm = calm && static_cast<double>(b.cymbals.size()) * bpm / 240 <= 6;
                (chorusOf(b) ? chorus : verse) = std::max(chorusOf(b) ? chorus : verse, b.cymbals.size());
                kinds[style].insert(b.cymbal);
            }
            check(calm && chorus > 0 && chorus <= verse, name + "more than six strikes a second on the cymbals, or more in the chorus than in the verse, at " + std::to_string(bpm));
            check(!has(plan.bars[16].cymbals, 0) && has(plan.bars[17].cymbals, 0), name + "the ride strikes with the crash that starts the chorus");
        });
        check(kinds["rock"] == std::set<std::string> { "hat", "ride", "hatHalf" } && kinds["hardrock"] == std::set<std::string> { "hat", "ride", "crash" } && kinds["poppunk"] == std::set<std::string> { "hat", "hatHalf" }, "a style's cymbals");
    }
    // 8: hard rock stops, the others run
    {
        std::map<std::string, std::map<std::string, int>> ends;
        for (const std::string& style : ROCKS) for (int seed = 1; seed <= 40; ++seed) {
            Json t = songOf(style, seed);
            formOf(t, { part("intro", 8), part("verse", 16), part("chorus", 16), part("break", 8), part("bridge", 8), part("chorus", 8) });
            const auto places = placesOf(t);
            const BandPlan plan = planOf(t);
            bool drums = true;
            for (size_t i = 0; i < plan.bars.size(); ++i) { ++ends[style][plan.bars[i].end]; if (plan.bars[i].end == "stop") drums = drums && places[i].kind != "intro" && places[i].kind != "break"; }
            check(drums, style + " " + std::to_string(seed) + ": everybody stops where no drums play");
            t["layers"]["drums"] = false;
            for (const BandBar& b : planOf(t).bars) drums = drums && b.end != "stop" && b.end != "drums";
            check(drums, style + " " + std::to_string(seed) + ": everybody stops with the drums switched off");
        }
        check(ends["hardrock"]["stop"] > 40 && !ends["hardrock"]["bass"] && !ends["hardrock"]["chords"], "hard rock does not stop, or bass or guitar run there");
        for (const char* style : { "rock", "poppunk" }) check(ends[style]["bass"] > 40 && ends[style]["chords"] > 40 && !ends[style]["stop"], std::string(style) + " stops, or bass and guitar do not take turns");
    }
    // ... and the runs: two eighths, the guitar's open
    forRocks([](const std::string&, const Json& t, const std::string& name) {
        bool runs = true;
        const auto tail = [](const std::vector<int>& list) { std::vector<int> out; for (const int s : list) if (s >= 12) out.push_back(s); return out; };
        for (const BandBar& b : planOf(t).bars) {
            if (b.end == "bass") runs = runs && tail(stepsOf(b.bass)) == std::vector<int> { 12, 14 } && b.bass[b.bass.size() - 2].degree == "5" && (b.bass.back().degree == "ap" || b.bass.back().degree == "o");
            if (b.end == "chords") runs = runs && tail(b.chords) == std::vector<int> { 12, 14 } && tail(b.muted).empty() && b.accent(12) && b.accent(14);
        }
        check(runs, name + "a phrase does not end in two eighths");
    });
    // 9: the drums fill as in funk and blues
    for (const std::string& style : ROCKS) {
        int fills = 0, bars = 0;
        for (int seed = 1; seed <= 40; ++seed) for (const BandBar& b : planOf(songOf(style, seed, 0.5, 0)).bars) { fills += b.fillBeats > 0; ++bars; }
        const double share = 100.0 * fills / bars;
        std::printf("rock plan: %s: %.1f %% of the bars with a drum fill\n", style.c_str(), share);
        check(share >= 8 && share <= 17, style + ": the drums fill too often or too seldom");
    }
    // 10: the variants differ
    for (const std::string& style : ROCKS) {
        std::set<std::vector<std::vector<int>>> figures;
        for (const int seed : VARIANTS) {
            const BandPlan plan = planOf(songOf(style, seed));
            std::vector<std::vector<int>> figure;
            for (const int i : { 4, 5 }) for (const auto& steps : { plan.bars[i].kick, stepsOf(plan.bars[i].bass), plan.bars[i].chords, plan.bars[i].muted }) figure.push_back(steps);
            figures.insert(figure);
        }
        check(figures.size() >= 5, style + ": six variants have " + std::to_string(figures.size()) + " figures");
    }
    // 11: a half-bar chord, a picked part, a song without a form
    forRocks([](const std::string&, const Json& song, const std::string& name) {
        for (const int at : { 1, 2, 3 }) {
            Json t = song;
            for (Json& bar : t["bars"]) bar["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
            bool struck = true;
            for (const BandBar& b : planOf(t).bars) {
                struck = struck && has(b.chords, 4 * at) && !has(b.muted, 4 * at) && has(stepsOf(b.bass), 4 * at);
                if (b.end == "stop") struck = struck && b.bass.back().step + b.bass.back().len <= 12;
                if (b.way == BandWay::riff && !chorusOf(b) && b.end.empty()) struck = struck && stepsOf(b.bass) == b.chords;
            }
            check(struck, name + "a half-bar chord on beat " + std::to_string(at + 1) + " is not struck by bass and guitar, or muted");
        }
        Json picked = song;
        picked["form"]["sections"][1]["attack"] = "pick";
        const BandPlan plan = planOf(picked);
        const auto places = placesOf(picked);
        bool empty = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) if (places[i].part == 1) empty = empty && plan.bars[i].chords.empty() && plan.bars[i].muted.empty() && !plan.bars[i].stopped && plan.bars[i].end != "chords" && plan.bars[i].end != "stop";
        check(empty, name + "a picked part strikes, or ends a phrase with the guitar");
        Json loose = song;
        loose.erase("form");
        loose["length"] = 32;
        const BandPlan flat = planOf(loose);
        bool ok = flat.bars.size() == 32;
        for (size_t i = 0; ok && i < 32; ++i) ok = flat.bars[i].figure == 0 && flat.bars[i].end != "pause" && (flat.bars[i].fillBeats == 2) == (i % 8 == 7 && i != 31);
        check(ok, name + "a song without a form has no plan, rests, or no fill at the end of its eights");
    });
    // 12: a song has two patterns for the kick (and a kick on the & of 3 where neither bar of a figure has one off the beat)
    for (const std::string& style : ROCKS) for (int seed = 1; seed <= 40; ++seed) {
        const BandPlan plan = planOf(songOf(style, seed));
        const BandWay way = plan.bars[0].way;
        if (way == BandWay::figure || way == BandWay::riff || way == BandWay::popRiff || way == BandWay::four) continue;
        std::set<std::vector<int>> kicks;
        for (const BandBar& b : plan.bars) kicks.insert(b.kick);
        std::erase_if(kicks, [&](std::vector<int> kick) { const bool added = std::erase(kick, 10) > 0; return added && kicks.count(kick) > 0; });
        check(kicks.size() <= 2, style + " " + std::to_string(seed) + ": " + std::to_string(kicks.size()) + " kick patterns");
    }
    // a part's density: the ways with strikes of their own play fewer or more of them
    for (const auto& [style, seed] : std::vector<std::pair<std::string, int>> { { "rock", 17 }, { "rock", 150 }, { "hardrock", 17 }, { "hardrock", 150 } }) {
        Json thin = songOf(style, seed), dense = thin;
        thin["form"]["sections"][1]["density"] = -0.6;
        dense["form"]["sections"][1]["density"] = 0.6;
        const BandPlan few = planOf(thin), many = planOf(dense);
        bool subset = true;
        size_t less = 0, more = 0;
        for (size_t i = 4; i < 16; ++i) if (few.bars[i].end.empty()) {
            const BandBar &a = few.bars[i], &b = many.bars[i];
            subset = subset && a.kick == b.kick && within(stepsOf(a.bass), stepsOf(b.bass)) && within(a.chords, b.chords);
            less += a.chords.size();
            more += b.chords.size();
        }
        check(subset && less < more, style + " " + std::to_string(seed) + ": a thinner part is no selection of the denser one");
    }
}

// ---------- reggae and country ----------

const std::vector<int> SKANK { 2, 6, 10, 14 }, QUARTERS { 0, 4, 8, 12 };
Json withRhythm(Json t, const char* tag) { t["tags"]["rhythm"] = Json::array({ tag }); return t; }
void forNewest(const std::function<void(const std::string&, const Json&, const std::string&)>& body, double randomness = 0.5) { // country also with the tags that choose among its ways
    for (const int seed : VARIANTS) {
        for (const std::string& style : NEWEST) body(style, songOf(style, seed, randomness), style + " " + std::to_string(seed) + ": ");
        for (const char* tag : { "straight", "swing" }) body("country", withRhythm(songOf("country", seed, randomness), tag), std::string("country, ") + tag + " " + std::to_string(seed) + ": ");
    }
}
std::vector<int> meetOf(const std::vector<int>& a, const std::vector<int>& b) { std::vector<int> out; for (const int s : a) if (has(b, s)) out.push_back(s); return out; }
std::vector<int> plus(std::vector<int> list, const std::vector<int>& more) { for (const int s : more) if (!has(list, s)) list.push_back(s); std::sort(list.begin(), list.end()); return list; }
std::string degreesOf(const std::vector<BassStep>& pattern) { std::string out; for (const BassStep& s : pattern) out += (out.empty() ? "" : " ") + s.degree; return out; }
int widest(const std::vector<int>& steps) { int gap = 0; for (size_t k = 0; k < steps.size(); ++k) gap = std::max(gap, (k + 1 < steps.size() ? steps[k + 1] : 16) - steps[k]); return gap; }
Json shortSong(const std::string& style, int seed) { Json t = songOf(style, seed, 0.5, 0); formOf(t, { part("verse", 3), part("chorus", 3), part("bridge", 3) }, 0.5, 0); return t; } // three bars: nobody ends a phrase, the drums the parts

void newestPlanChecks() {
    using enum BandWay;
    // which songs have a plan
    for (const std::string& style : NEWEST) {
        const auto with = [&](const std::function<void(Json&)>& change) { Json t = songOf(style, 17); if (style == "country") t = withRhythm(t, "straight"); change(t); return static_cast<bool>(planOf(t)); };
        check(with([](Json&) {}), style + " has no plan");
        for (const int band : { 0, 1, 2 }) check(!with([&](Json& t) { if (band) t["band"] = band; else t.erase("band"); }), style + " has a plan with the field at " + std::to_string(band));
        for (const auto& [beats, unit] : { std::pair(3, 4), std::pair(6, 8) }) check(!with([&](Json& t) { t["meter"] = { beats, unit }; for (Json& b : t["bars"]) b["beats"] = unit == 8 ? 2 : 3; }), style + " has a plan in " + std::to_string(beats) + "/" + std::to_string(unit));
    }
    // the way to play follows from the variant, and the ways have their shares
    for (const std::string& style : NEWEST) for (const char* tag : { "", "straight", "swing" }) {
        if (style == "reggae" && *tag) continue;
        std::map<BandWay, int> count;
        Json t = songOf(style, 1);
        if (*tag) t = withRhythm(t, tag);
        formOf(t, { part("verse", 4) });
        for (int seed = 1; seed <= 200; ++seed) { t["seed"] = seed; const BandPlan plan = planOf(t); ++count[plan.bars.at(0).way]; if (plan.swung != (plan.bars[0].way == honkyTonk)) count[none] = 200; }
        const std::string name = style + (*tag ? std::string(", ") + tag : "") + ": ";
        check(!count[none], name + "swung eighths in the wrong way to play");
        for (const auto& [way, share] : WAYS.at(style)) {
            const double wanted = std::string(tag) == "swing" ? way == honkyTonk : std::string(tag) == "straight" ? (way == honkyTonk ? 0 : share / 0.7) : share;
            check(std::abs(count[way] / 200.0 - wanted) <= (wanted == 0 || wanted == 1 ? 0 : 0.08), name + "way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 200 variants");
        }
    }
    forNewest([](const std::string&, const Json& t, const std::string& name) {
        bool same = true;
        for (const double bpm : { 40.0, 121.0, 181.0, 200.0 }) { Json u = t; u["bpm"] = bpm; same = same && wayOf(u) == wayOf(t); }
        for (const double knob : { 0.0, 1.0 }) { Json u = t; u["complexity"] = knob; same = same && wayOf(u) == wayOf(t); }
        Json u = t;
        formOf(u, { part("chorus", 16) });
        check(same && wayOf(u) == wayOf(t), name + "another way to play than its variant's");
    });
    // reggae: the kick, the skank and the bass
    int doubled = 0, late = 0;
    std::map<double, double> tones;
    for (const double knob : { 0.0, 0.5, 1.0 }) for (int seed = 1; seed <= 200; ++seed) {
        Json t = shortSong("reggae", seed);
        t["complexity"] = knob;
        const std::string name = "reggae " + std::to_string(seed) + ", " + std::to_string(knob) + ": ";
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        const bool twice = plan.bars[3].chords.size() == 8;
        bool kick = true, skank = true, bass = true, lengths = true, meet = true;
        for (const BandBar& b : plan.bars) {
            const std::vector<int> played = stepsOf(b.bass), &k = b.kick;
            kick = kick && k == plan.bars[0].kick && b.snare == std::vector<int> { 4, 12 } && b.ghosts.empty() && b.low.empty() && (way == oneDrop ? k == std::vector<int> { 4, 12 } : way == steppers ? k == QUARTERS : within({ 0, 8 }, k) && within(k, { 0, 6, 8, 14 }) && k.size() <= 3);
            skank = skank && b.strong == SKANK && b.chords == (twice && chorusOf(b) ? plus(SKANK, { 3, 7, 11, 15 }) : SKANK) && b.muted.empty();
            bass = bass && played.size() >= 5 && played.size() <= 8 && widest(played) >= 4 && (played[0] == 0 ? plan.bars[0].bass[0].step == 0 : played[0] <= 4) && (way != oneDrop || has(played, 12)) && b.bass[0].degree == "r";
            for (size_t n = 0; n < b.bass.size(); ++n) lengths = lengths && b.bass[n].len <= 2 && b.bass[n].len < (n + 1 < b.bass.size() ? played[n + 1] : 16) - played[n] && b.bass[n].len > 0.5 && within({ b.bass[n].degree == "r" || b.bass[n].degree == "5" || b.bass[n].degree == "3" || b.bass[n].degree == "6" }, { 1 });
            meet = meet && b.shared == meetOf(k, played);
            if (!chorusOf(b)) tones[knob] += static_cast<double>(played.size()) / 1200;
        }
        check(kick, name + "kick, snare or ghost notes that are not its way's");
        check(skank, name + "a chord on a beat, or a missing off-beat");
        check(bass, name + "a bass without its rest, its first root or five to eight tones");
        check(lengths, name + "a bass tone longer than an eighth or up to the next one, or another degree");
        check(meet, name + "the shared hits are not those of kick and bass");
        if (knob == 0.5) { doubled += twice; late += plan.bars[0].bass[0].step > 0; }
    }
    std::printf("reggae and country plan: %.1f / %.1f / %.1f bass tones a bar in reggae's verse by the knob, a late bass in %d and a doubled skank in %d of 200 songs\n", tones[0], tones[0.5], tones[1], late, doubled);
    check(std::abs(tones[0] - 5) < 0.01 && tones[0.5] >= 6 && tones[0.5] <= 7 && std::abs(tones[1] - 8) < 0.01, "reggae's bass has not five, six to seven and eight tones by the knob");
    check(late >= 34 && late <= 66, "a bass that starts late in " + std::to_string(late) + " of 200 songs");
    check(doubled >= 18 && doubled <= 50, "a doubled skank in " + std::to_string(doubled) + " of 200 songs");
    // country: the tables
    std::set<std::string> lines;
    for (const double knob : { 0.0, 0.5, 1.0 }) for (int seed = 1; seed <= 200; ++seed) {
        Json t = shortSong("country", seed);
        t["complexity"] = knob;
        for (Json& bar : t["bars"]) bar["chord"] = chord("E", "maj"); // no walks
        const std::string name = "country " + std::to_string(seed) + ", " + std::to_string(knob) + ": ";
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        const bool alternates = way == honkyTonk || way == boomChick || way == train;
        bool kick = true, bass = true, chords = true, strong = true, even = true, lengths = true;
        for (const BandBar& b : plan.bars) {
            const std::vector<int> played = stepsOf(b.bass), low = stepsOf(b.low), offs = way == boomChick || way == honkyTonk ? SKANK : EIGHTHS;
            const std::string degrees = degreesOf(b.bass), under = degreesOf(b.low);
            const bool chorus = chorusOf(b), second = b.half == 1;
            const size_t more = b.chords.size(), few = static_cast<size_t>(knob), lot = static_cast<size_t>(std::ceil(knob)); // what the knob may add to a count, at least and at most
            for (const std::vector<int>* steps : std::initializer_list<const std::vector<int>*> { &b.kick, &played, &b.chords, &low, &b.strong, &b.cymbals, &b.snare }) even = even && within(*steps, EIGHTHS) && std::is_sorted(steps->begin(), steps->end());
            switch (way) {
            case honkyTonk:
                kick = kick && b.kick == std::vector<int> { 0, 8 };
                bass = bass && (chorus ? played == QUARTERS && (degrees == "r 3 5 3" || degrees == "r 3 5 6" || degrees == "r r r r" || degrees == "r 3 5 r") : played == std::vector<int> { 0, 8 } && degrees == "r 5");
                if (chorus) lines.insert(degrees);
                chords = chords && (chorus ? within(QUARTERS, b.chords) && low.empty() && more >= 4 + 2 * few && more <= 4 + 2 * lot : b.chords == std::vector<int> { 4, 12 } && low == std::vector<int> { 0, 8 } && under == "r 5");
                break;
            case countryRock:
                kick = kick && (b.kick == std::vector<int> { 0, 8 } || b.kick == std::vector<int> { 0, 6, 8 } || b.kick == std::vector<int> { 0, 8, 10 } || b.kick == std::vector<int> { 0, 8, 10, 14 });
                bass = bass && played == EIGHTHS && std::count_if(b.bass.begin(), b.bass.end(), [](const BassStep& s) { return s.degree != "r"; }) <= 1 && b.bass[0].degree == "r";
                chords = chords && low.empty() && (chorus ? within({ 0, 4, 12 }, b.chords) && more >= 6 : has(b.chords, 0) && more >= 5 + few && more <= 5 + lot);
                if (chorus && b.half == plan.bars[0].half) chords = chords && within(plan.bars[0].chords, b.chords) && more > plan.bars[0].chords.size() - (more == 8);
                break;
            case withKick:
                kick = kick && b.kick == std::vector<int> { 0, 6, 8 };
                bass = bass && (played == std::vector<int> { 0, 6, 8, 12 } || played == std::vector<int> { 0, 6, 8, 14 }) && played == stepsOf(plan.bars[0].bass) && b.bass[0].degree == "r" && b.bass[1].degree == "r";
                chords = chords && low.empty() && (chorus ? within({ 0, 4, 12 }, b.chords) && more >= 6 + few && more <= 6 + lot : has(b.chords, 0) && !has(b.chords, 2) && !has(b.chords, 4) && more >= 2 + few && more <= 2 + lot);
                break;
            case boomChick:
                kick = kick && (b.kick == std::vector<int> { 0, 8 } || (second && b.kick == std::vector<int> { 0, 6, 8 }));
                bass = bass && played == std::vector<int> { 0, 8 } && (degrees == "r r" || degrees == "r 5") && degrees == degreesOf(plan.bars[0].bass);
                chords = chords && low == std::vector<int> { 0, 8 } && under == "r 5" && within({ 4, 12 }, b.chords) && more >= 2 + (chorus ? 1 + 2 * few : few) && more <= 2 + (chorus ? 1 + 2 * lot : lot);
                break;
            default:
                kick = kick && b.kick == QUARTERS && b.snare == SKANK && b.ghosts.size() == 12 && meetOf(b.ghosts, SKANK).empty();
                bass = bass && played == QUARTERS && degrees == "r 5 r 5";
                chords = chords && low == QUARTERS && under == "r 5 r 5" && b.chords == SKANK;
            }
            if (way != train) kick = kick && b.snare == std::vector<int> { 4, 12 } && b.ghosts.empty();
            if (way == honkyTonk || way == boomChick) chords = chords && within(b.chords, plus(QUARTERS, offs));
            strong = strong && b.strong == (way == train ? (chorus ? SKANK : std::vector<int> {}) : alternates || chorus ? std::vector<int> { 4, 12 } : std::vector<int> { 0 }) && within(b.strong, b.chords) && meetOf(b.chords, low).empty() && b.muted.empty();
            for (size_t n = 0; n < b.bass.size(); ++n) lengths = lengths && std::abs(b.bass[n].len - (way == countryRock ? 0.75 : 0.92) * ((n + 1 < b.bass.size() ? played[n + 1] : 16) - played[n])) < 1e-9;
        }
        check(kick, name + "kick, snare or ghost notes that are not its way's");
        check(bass, name + "the bass plays another table");
        check(chords, name + "the guitar plays another table");
        check(strong, name + "the full strokes are elsewhere, or under a low tone");
        check(even, name + "a strike between the eighths");
        check(lengths, name + "a bass tone of another length");
    }
    check(lines.size() == 4, "honky-tonk has " + std::to_string(lines.size()) + " bass lines");
    // kick and bass meet
    for (const std::string& style : NEWEST) {
        double met = 0, kicks = 0;
        for (int seed = 1; seed <= 200; ++seed) for (const BandBar& b : planOf(shortSong(style, seed)).bars) { met += static_cast<double>(meetOf(b.kick, stepsOf(b.bass)).size()); kicks += static_cast<double>(b.kick.size()); }
        std::printf("reggae and country plan: %s: the bass plays on %.0f %% of the kicks\n", style.c_str(), 100 * met / kicks);
        check(met / kicks >= (style == "reggae" ? 0.65 : 0.9), style + ": the bass misses too many kicks");
    }
    // the cymbals: at most six strikes a second at every tempo; reggae's chorus has two more than its verse as long as there is room
    for (const double bpm : { 40.0, 76.0, 120.0, 121.0, 180.0, 181.0, 200.0 }) {
        int sixteenths = 0;
        for (const std::string& style : NEWEST) for (int seed = 1; seed <= 40; ++seed) {
            Json t = songOf(style, seed);
            t["bpm"] = bpm;
            const BandPlan plan = planOf(t);
            bool calm = true, right = true;
            for (const BandBar& b : plan.bars) {
                calm = calm && static_cast<double>(b.cymbals.size()) * bpm / 240 <= 6;
                right = right && (b.way == train ? b.cymbals.empty() && b.cymbal.empty() : b.cymbal == "hat" && meetOf(b.cymbals, EIGHTHS) == (bpm > 180 ? meetOf(b.cymbals, QUARTERS) : meetOf(EIGHTHS, b.cymbals)) && b.cymbals.size() >= (bpm > 180 ? 3u : 7u));
            }
            const size_t verse = plan.bars[5].cymbals.size(), chorus = plan.bars[17].cymbals.size();
            right = right && chorus == verse + (style == "reggae" && bpm <= 120 ? 2 : 0) && !(style == "country" && verse > 8);
            sixteenths += verse == 10;
            if (plan.bars[0].way != train) right = right && !has(plan.bars[16].cymbals, 0) && has(plan.bars[17].cymbals, 0);
            check(calm && right, style + " " + std::to_string(seed) + " at " + std::to_string(bpm) + ": other cymbals than its table's, or more than six strikes a second");
        }
        check(bpm > 120 ? sixteenths == 0 : sixteenths >= 6 && sixteenths <= 21, std::to_string(sixteenths) + " of 40 reggae songs with sixteenths in the verse at " + std::to_string(bpm));
    }
    // who ends the phrases
    std::map<std::string, std::map<std::string, int>> ends;
    for (const std::string& style : NEWEST) for (int seed = 1; seed <= 40; ++seed) {
        Json t = songOf(style, seed);
        formOf(t, { part("intro", 8), part("verse", 16), part("chorus", 16), part("break", 8), part("bridge", 8), part("chorus", 8) });
        const auto places = placesOf(t);
        const BandPlan plan = planOf(t);
        bool fills = true, runs = true, rests = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            ++ends[style][b.end];
            fills = fills && (b.fillBeats == 0 || (b.fillBeats == 2 && places[i].bar == places[i].bars - 1)) && (b.fillBeats > 0) == (b.end == "drums");
            if (b.end == "bass") runs = runs && b.bass.size() >= 3 && b.bass[b.bass.size() - 2].step == 12 && b.bass[b.bass.size() - 2].degree == "5" && b.bass.back().step == 14 && b.bass.back().degree == "ap" && b.bass.back().len <= 2; // every bar moves to another root here
            if (b.end == "chords") rests = rests && (b.chords.empty() || b.chords.back() < 12) && b.strong == std::vector<int> { 2, 6, 10 };
        }
        check(fills, style + " " + std::to_string(seed) + ": a drum fill inside a part");
        check(runs, style + " " + std::to_string(seed) + ": the bass does not lead over in two eighths");
        check(rests, style + " " + std::to_string(seed) + ": the guitar does not leave the end of its phrase open");
        for (const char* layer : { "drums", "bass", "chords", "pad" }) {
            Json u = t;
            u["layers"][layer] = false;
            for (const BandBar& b : planOf(u).bars) rests = rests && b.end != layer && b.pause != layer;
        }
        check(rests, style + " " + std::to_string(seed) + ": a layer that is switched off ends a phrase");
    }
    check(ends["reggae"]["bass"] > 40 && ends["reggae"]["chords"] > 40 && !ends["reggae"]["stop"], "in reggae bass and guitar do not take turns");
    check(!ends["country"]["bass"] && !ends["country"]["chords"] && !ends["country"]["stop"] && ends["country"]["drums"] > 40, "country ends a phrase with bass or guitar, or never with the drums");
    // the walks to another root
    std::map<bool, std::pair<double, double>> walks;
    for (int seed = 1; seed <= 200; ++seed) {
        Json t = songOf("country", seed, 0.5, 0);
        t["bars"] = Json::array();
        for (const char* root : { "E", "E", "A", "B" }) t["bars"].push_back({ { "chord", chord(root, "maj") }, { "beats", 4 } });
        const auto places = placesOf(t);
        const BandPlan plan = planOf(t);
        bool still = true, shape = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const std::string degrees = degreesOf(b.bass);
            const bool walk = degrees.find('w') != std::string::npos, moves = places[i].bar % 4 != 0;
            still = still && (moves || !walk);
            if (walk) shape = shape && b.bass.back().degree == "w1" && (b.way == honkyTonk ? b.bass.size() >= 3 && b.bass[b.bass.size() - 2].degree == "w2" && b.bass[b.bass.size() - 2].step == 8 && b.bass.back().step == 12 : degrees.find("w2") == std::string::npos && (b.way == boomChick || b.way == train ? b.bass.back().step == 12 : b.bass.back().step >= 12));
            if (moves) { auto& [n, of] = walks[b.way == honkyTonk]; n += walk; ++of; }
        }
        check(still && shape, "country " + std::to_string(seed) + ": a walk to the same root, or one of another shape");
    }
    for (const auto& [honky, share] : walks) check(std::abs(share.first / share.second - (honky ? 0.5 : 0.2)) <= 0.1, std::string(honky ? "honky-tonk" : "country") + " walks in " + std::to_string(share.first / share.second) + " of the changes");
    // a part that returns
    for (const double randomness : { 0.0, 1.0 }) {
        std::map<std::string, std::pair<int, int>> moved; // songs in which a part changes, songs
        for (const std::string& style : NEWEST) for (int seed = 1; seed <= 40; ++seed) {
            Json t = songOf(style, seed, randomness);
            for (Json& bar : t["bars"]) bar["chord"] = chord("E", "min");
            const BandPlan plan = planOf(t);
            const auto places = placesOf(t);
            std::map<std::pair<std::string, int>, const BandBar*> first;
            bool still = true, all = true;
            for (size_t i = 0; i < plan.bars.size(); ++i) {
                const BandBar& b = plan.bars[i];
                if (!plain(b)) continue;
                const BandBar& a = *first.try_emplace({ places[i].kind, places[i].bar % 2 }, &b).first->second;
                still = still && a.kick == b.kick && a.snare == b.snare && a.strong == b.strong && a.low == b.low && (style == "country" || a.chords == b.chords) && a.chords.size() == b.chords.size() && a.bass.size() == b.bass.size() && (style == "reggae" || a.bass == b.bass);
                if (style == "reggae") still = still && widest(stepsOf(b.bass)) >= 4 && (b.way != oneDrop || has(stepsOf(b.bass), 12)) && has(stepsOf(b.bass), 8) == has(stepsOf(a.bass), 8) && b.bass[0].step == a.bass[0].step;
                all = all && a.bass == b.bass && a.chords == b.chords;
            }
            check(still, style + " " + std::to_string(seed) + ": a returning part moves its kick, its full strokes or the frame of the bass");
            const BandWay way = plan.bars[0].way;
            if (way == train || way == honkyTonk || way == boomChick) continue; // little or nothing of their own
            moved[style].first += !all;
            ++moved[style].second;
        }
        for (const auto& [style, n] : moved) check(randomness == 0 ? n.first == 0 : n.first >= 0.75 * n.second, style + ": a returning part changes in " + std::to_string(n.first) + " of " + std::to_string(n.second) + " songs with the knob at " + std::to_string(randomness));
    }
    // a part's density: a thinner part plays a selection
    std::map<std::string, std::pair<int, int>> less;
    for (const std::string& style : NEWEST) for (int seed = 1; seed <= 40; ++seed) {
        Json thin = songOf(style, seed), dense = thin;
        thin["form"]["sections"][1]["density"] = -0.6;
        dense["form"]["sections"][1]["density"] = 0.6;
        const BandPlan few = planOf(thin), many = planOf(dense);
        bool subset = true;
        size_t a = 0, b = 0;
        for (size_t i = 4; i < 16; ++i) if (few.bars[i].end.empty()) {
            const BandBar &x = few.bars[i], &y = many.bars[i];
            subset = subset && x.kick == y.kick && x.strong == y.strong && x.low == y.low && within(stepsOf(x.bass), stepsOf(y.bass)) && within(x.chords, y.chords) && (style == "country" || widest(stepsOf(y.bass)) >= 4);
            a += x.chords.size() + x.bass.size();
            b += y.chords.size() + y.bass.size();
        }
        check(subset, style + " " + std::to_string(seed) + ": a thinner part is no selection of the denser one");
        if (few.bars[0].way != train) { less[style].first += a < b; ++less[style].second; }
    }
    for (const auto& [style, n] : less) check(n.first == n.second, style + ": a thinner part plays less in " + std::to_string(n.first) + " of " + std::to_string(n.second) + " songs");
    // a half-bar chord, a picked part, a song without a form
    forNewest([](const std::string& style, const Json& song, const std::string& name) {
        for (const int at : { 1, 2, 3 }) {
            Json t = song;
            for (Json& bar : t["bars"]) bar["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
            bool struck = true, skank = true;
            for (const BandBar& b : planOf(t).bars) {
                const auto tone = std::find_if(b.bass.begin(), b.bass.end(), [&](const BassStep& s) { return s.step == 4 * at; });
                const auto low = std::find_if(b.low.begin(), b.low.end(), [&](const BassStep& s) { return s.step == 4 * at; });
                const bool closed = b.end == "bass" && at == 3; // the bass's own run starts there, on the fifth ... of the new chord
                struck = struck && tone != b.bass.end() && (tone->degree == "r" || closed);
                if (style == "country") struck = struck && (low != b.low.end() ? low->degree == "r" : has(b.chords, 4 * at)) && std::is_sorted(b.chords.begin(), b.chords.end());
                else skank = skank && meetOf(b.chords, QUARTERS).empty();
            }
            check(struck, name + "a half-bar chord on beat " + std::to_string(at + 1) + " is not struck on its root by the bass, or not by the guitar");
            check(skank, name + "a half-bar chord moves the skank to a beat");
        }
        Json picked = song;
        picked["form"]["sections"][1]["attack"] = "pick";
        const BandPlan plan = planOf(picked);
        const auto places = placesOf(picked);
        bool empty = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) if (places[i].part == 1) empty = empty && plan.bars[i].chords.empty() && plan.bars[i].low.empty() && plan.bars[i].strong.empty() && plan.bars[i].end != "chords";
        check(empty, name + "a picked part strikes, or ends a phrase with the guitar");
        Json loose = song;
        loose.erase("form");
        loose["length"] = 32;
        const BandPlan flat = planOf(loose);
        bool ok = flat.bars.size() == 32;
        for (size_t i = 0; ok && i < 32; ++i) ok = flat.bars[i].figure == 0 && flat.bars[i].end != "pause" && (flat.bars[i].fillBeats == 2) == (i % 8 == 7 && i != 31);
        check(ok, name + "a song without a form has no plan, rests, or no fill at the end of its eights");
    });
    // the variants differ
    for (const std::string& style : NEWEST) {
        std::set<std::vector<std::vector<int>>> figures;
        for (const int seed : VARIANTS) {
            const BandPlan plan = planOf(songOf(style, seed));
            std::vector<std::vector<int>> figure;
            for (const int i : { 4, 5, 17, 18 }) for (const auto& steps : { plan.bars[i].kick, stepsOf(plan.bars[i].bass), plan.bars[i].chords }) figure.push_back(steps);
            figures.insert(figure);
        }
        check(figures.size() >= 5, style + ": six variants have " + std::to_string(figures.size()) + " figures");
    }
}

using Events = std::vector<btg::Event>;
Events eventsOf(const Json& t) { return btg::buildEvents(btg::normalizeTrack(t.dump())); }
int stepOf(const btg::Event& e) { return static_cast<int>(std::lround(e.beat.value_or(-1) * 4)); }
int pc(const std::string& root) { static const std::map<char, int> letters { { 'C', 0 }, { 'D', 2 }, { 'E', 4 }, { 'F', 5 }, { 'G', 7 }, { 'A', 9 }, { 'B', 11 } }; return (letters.at(root[0]) + (root.size() > 1 ? (root[1] == '#' ? 1 : 11) : 0)) % 12; }
bool minorChord(const std::string& quality) { return quality.rfind("min", 0) == 0; }
const Json& entryOf(const Json& t, const Place& place) { const Json& bars = t.at("bars"); return bars.at(static_cast<size_t>(place.bar) % bars.size()); } // every part starts the progression again
struct BarEvents { std::map<int, double> kick, snare, ghost, bass; std::map<int, int> bassTone; std::map<int, std::string> hits; std::set<std::string> layers; }; // by step: loudness, tone, a hit's name (not the hats')
std::vector<BarEvents> byBar(const Json& t) {
    std::vector<BarEvents> out(t.at("length").get<size_t>());
    for (const btg::Event& e : eventsOf(t)) {
        if (e.type != btg::Event::Type::note && e.type != btg::Event::Type::hit) continue;
        BarEvents& b = out[static_cast<size_t>(e.bar)];
        b.layers.insert(e.layer);
        const int s = stepOf(e);
        if (e.layer == "bass") { b.bass[s] = e.vel; b.bassTone[s] = e.midi; }
        if (e.layer != "drums" || e.name == "crash" || e.name == "hat" || e.name == "openHat" || e.name == "ride" || e.name == "hatPedal") continue;
        if (e.name == "kick") b.kick[s] = e.vel;
        else { b.hits[s] = e.name; (e.vel >= 0.3 ? b.snare : b.ghost)[s] = e.vel; }
    }
    return out;
}
template <typename V> std::vector<int> keysOf(const std::map<int, V>& m) { std::vector<int> out; for (const auto& [k, v] : m) out.push_back(k); return out; }
std::vector<int> below(const std::vector<int>& list, int step) { std::vector<int> out; for (const int s : list) if (s < step) out.push_back(s); return out; }

void rhythmChecks() {
    double tones = 0, toneBars = 0;
    std::map<std::string, std::pair<double, int>> loud, soft; // by layer, in the chorus (its level is 0 dB)
    for (const char* style : { "funk", "blues" }) for (const int seed : VARIANTS) {
        const std::string name = std::string(style) + " " + std::to_string(seed) + ": ";
        Json t = songOf(style, seed);
        t["ornaments"] = 0;
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const auto bars = byBar(t);
        bool kick = true, backbeat = true, ghosts = true, fills = true, bass = true;
        for (size_t i = 0; i < bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const BarEvents& e = bars[i];
            if (e.layers.count("drums")) {
                const int from = 16 - 4 * b.fillBeats; // where a fill starts
                kick = kick && below(keysOf(e.kick), from) == below(b.kick, from);
                for (const int s : { 4, 12 }) backbeat = backbeat && (s >= from || e.snare.count(s));
                ghosts = ghosts && below(keysOf(e.ghost), from) == below(b.ghosts, from) && below(keysOf(e.snare), from).size() == (from > 12 ? 2u : 1u);
                if (b.fillBeats) fills = fills && e.hits.lower_bound(from) != e.hits.end() && e.kick.count(from) && e.kick.count(15);
                if (places[i].kind == "chorus" && !b.fillBeats) for (const auto& [s, vel] : e.kick) { auto& sum = (b.accent(s) ? loud : soft)["kick"]; sum.first += vel; ++sum.second; }
            }
            if (e.layers.count("bass")) {
                bass = bass && keysOf(e.bass) == stepsOf(b.bass);
                if (std::string(style) == "funk") { tones += static_cast<double>(e.bass.size()); ++toneBars; }
                if (places[i].kind == "chorus") for (const auto& [s, vel] : e.bass) { auto& sum = (b.accent(s) ? loud : soft)["bass"]; sum.first += vel; ++sum.second; }
            }
        }
        check(kick, name + "the kick leaves the figure");
        check(backbeat, name + "a bar without the snare on 2 and 4");
        check(ghosts, name + "a ghost note or a snare that is not the plan's");
        check(fills, name + "a fill that does not fill its beats");
        check(bass, name + "the bass leaves its pattern");
    }
    std::printf("band rhythm: %.1f bass tones a bar in funk\n", tones / toneBars);
    check(tones / toneBars >= 5 && tones / toneBars <= 6, "the funk bass has not five to six tones a bar");
    for (const char* layer : { "kick", "bass" }) {
        const double ratio = (loud[layer].first / loud[layer].second) / (soft[layer].first / soft[layer].second);
        check(ratio > 1.08 && ratio < 1.14, std::string(layer) + ": a shared hit is " + std::to_string(ratio) + " times as loud as the others");
    }
    // the bass's degrees over every kind of chord, a half-bar chord too
    for (const char* style : { "funk", "blues" }) for (const char* quality : { "min7", "maj", "dom7", "power", "sus4" }) for (const int seed : VARIANTS) {
        Json t = songOf(style, seed);
        t["ornaments"] = 0;
        for (Json& bar : t["bars"]) bar["chord"]["quality"] = quality;
        const bool split = std::string(quality) == "min7";
        if (split) t["bars"][0]["change"] = { { "at", 2 }, { "chord", chord("G", "maj") } };
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const auto bars = byBar(t);
        bool right = true, range = true, change = true;
        for (size_t i = 0; i < bars.size(); ++i) {
            if (bars[i].bass.empty()) continue;
            const Json& entry = entryOf(t, places[i]);
            const bool splits = entry.contains("change");
            for (const auto& [s, midi] : bars[i].bassTone) {
                range = range && midi >= 28 && midi <= 52;
                const Json& c = splits && s >= 8 ? entry.at("change").at("chord") : entry.at("chord");
                const std::string q = c.at("quality");
                const int up = ((midi - pc(c.at("root"))) % 12 + 12) % 12;
                const auto degree = std::find_if(plan.bars[i].bass.begin(), plan.bars[i].bass.end(), [&, step = s](const BassStep& x) { return x.step == step; });
                if (splits && s == 8) { change = change && up == 0; continue; }
                if (degree == plan.bars[i].bass.end()) { right = false; continue; }
                const bool open = q == "power" || q == "sus4", minor = minorChord(q);
                if (degree->degree == "3") right = right && up == (open ? 7 : minor ? 3 : 4);
                if (degree->degree == "6") right = right && up == (minor ? 10 : 9);
                if (degree->degree == "r" || degree->degree == "o") right = right && up == 0;
                if (degree->degree == "5") right = right && up == 7;
            }
            if (splits) change = change && bars[i].bassTone.count(8);
        }
        check(right && range, std::string(style) + ", " + quality + ": the bass plays another degree than the plan's, or leaves its range");
        if (split) check(change, std::string(style) + ": a half-bar chord does not start on the bass's root");
    }
    // the rests: one bar, the layer the plan names, and nobody else's notes move with the knob
    for (const char* style : { "funk", "blues" }) for (const int seed : VARIANTS) {
        const auto song = [&](double pauses) {
            Json t = songOf(style, seed, 0.5, pauses);
            t["ornaments"] = 0;
            t["layers"]["percussion"] = true;
            t["layers"]["lead"] = true;
            t["jobs"]["lead"] = "melody";
            return t;
        };
        const Json t = song(1);
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const auto bars = byBar(t);
        static const std::map<std::string, std::set<std::string>> PLAYS { { "intro", { "chords", "pad", "bass" } }, { "verse", { "bass", "drums", "chords" } }, { "chorus", { "drums", "bass", "chords", "pad" } }, { "bridge", { "bass", "drums", "chords", "pad" } } };
        bool rests = true;
        int count = 0;
        for (size_t i = 0; i < bars.size(); ++i) for (const std::string& layer : PLAYS.at(places[i].kind)) {
            const bool resting = plan.bars[i].end == "pause" && plan.bars[i].pause == layer;
            count += resting;
            rests = rests && (bars[i].layers.count(layer) == 0) == resting;
        }
        check(rests && count > 0, std::string(style) + " " + std::to_string(seed) + ": a layer rests where the plan does not say so, or plays through its rest");
        const auto others = [](const Json& u) { std::vector<std::pair<double, int>> out; for (const btg::Event& e : eventsOf(u)) if (e.layer == "lead" || e.layer == "percussion") out.push_back({ e.t, e.midi }); return out; };
        check(others(t) == others(song(0)), std::string(style) + " " + std::to_string(seed) + ": lead or percussion rest with the band");
    }
    // a fill stays on the snare and the toms, also where a quiet blues plays the side stick
    int sticks = 0, inFill = 0, wrongName = 0;
    bool backbeat = true;
    for (const int seed : VARIANTS) {
        Json t = songOf("blues", seed, 0.5, 0);
        t["ornaments"] = 0.5;
        t["form"]["sections"][0]["density"] = -0.6;
        const BandPlan plan = planOf(t);
        const auto bars = byBar(t);
        for (size_t i = 0; i < 12; ++i) {
            const int from = 16 - 4 * plan.bars[i].fillBeats;
            for (const auto& [s, hit] : bars[i].hits) { if (s >= from) { ++inFill; wrongName += hit == "sideStick"; } else sticks += hit == "sideStick"; }
            for (const int s : { 4, 12 }) backbeat = backbeat && (s >= from || bars[i].snare.count(s));
        }
    }
    check(sticks > 0 && inFill > 0 && wrongName == 0 && backbeat, "a fill plays the side stick, or the quiet blues has no backbeat");
}

struct Stroke { double t = 0, end = 0, vel = 0; std::vector<int> tones; }; // the tones with one time, from low to high
std::vector<std::map<int, Stroke>> strokesOf(const Json& t, bool chucks = false) { // per bar by step; the chucks (muted strokes) or the others
    std::vector<std::map<int, Stroke>> out(t.at("length").get<size_t>());
    for (const btg::Event& e : eventsOf(t)) {
        if (e.type != btg::Event::Type::note || e.layer != "chords" || (e.art == "chuck") != chucks) continue;
        Stroke& s = out[static_cast<size_t>(e.bar)][stepOf(e)];
        s.t = e.t;
        s.end = std::max(s.end, e.t + e.dur);
        s.vel = e.vel;
        s.tones.push_back(e.midi);
        std::sort(s.tones.begin(), s.tones.end());
    }
    return out;
}

// rock, hard rock and pop-punk with every kind of part: the song stops before the break and rolls into the chorus
Json fullSong(const std::string& style, int seed) {
    Json t = songOf(style, seed);
    formOf(t, { part("intro", 4), part("verse", 12), part("build", 4), part("chorus", 8), part("break", 4), part("verse", 12), part("bridge", 8), part("chorus", 8) });
    return t;
}
struct Song { // its events by bar, and which bars do not play the plan alone
    std::vector<std::vector<btg::Event>> drums, bass, chords;
    std::vector<bool> stop, roll;
    double beat = 0; // seconds
    explicit Song(const Json& t) : beat(60 / t.at("bpm").get<double>()) {
        const auto places = placesOf(t);
        for (auto* list : { &drums, &bass, &chords }) list->resize(places.size());
        for (size_t i = 0; i < places.size(); ++i) {
            const bool last = i + 1 < places.size() && places[i].bar + 1 == places[i].bars;
            stop.push_back(last && places[i + 1].kind == "break");
            roll.push_back(last && places[i + 1].kind == "build");
        }
        for (const btg::Event& e : eventsOf(t)) if (e.type == btg::Event::Type::note || e.type == btg::Event::Type::hit) {
            if (e.layer == "drums") drums[static_cast<size_t>(e.bar)].push_back(e);
            if (e.layer == "bass") bass[static_cast<size_t>(e.bar)].push_back(e);
            if (e.layer == "chords") chords[static_cast<size_t>(e.bar)].push_back(e);
        }
    }
};

void rockRhythmChecks() {
    const std::set<std::string> CYMBALS { "hat", "openHat", "hatHalf", "ride", "crash", "hatPedal" };
    int stops = 0;
    forRocks([&](const std::string& style, const Json& song, const std::string& what) {
        for (const double ornaments : { 0.5, 1.0 }) {
            Json t = fullSong(style, song.at("seed"));
            t["ornaments"] = ornaments;
            t["voices"]["bass"] = { { "id", "sample" }, { "variant", "pick" } };
            const std::string name = what + "ornaments " + std::to_string(ornaments).substr(0, 3) + ": ";
            const BandPlan plan = planOf(t);
            const auto places = placesOf(t);
            const Song played(t);
            bool kicks = true, cymbals = true, fill = true, snare = true, art = true, rings = true, stopped = true;
            for (size_t i = 0; i < plan.bars.size(); ++i) {
                const BandBar& b = plan.bars[i];
                const int from = 16 - 4 * b.fillBeats;
                std::vector<int> time, backbeat;
                for (const btg::Event& e : played.drums[i]) {
                    const int s = stepOf(e);
                    if (e.name == "kick") kicks = kicks && s % 2 == 0;
                    if ((e.name == "snare" || e.name == "rimshot") && e.vel >= 0.3 && e.art != "flam") backbeat.push_back(s);
                    if (!CYMBALS.count(e.name)) continue;
                    if (places[i].bar == 0 && s == 0 && e.name == "crash" && e.vel > 0.7) continue; // the one that starts the part
                    if (s >= from) fill = fill && e.name == "hat" && has(b.cymbals, s);
                    else { cymbals = cymbals && (e.name == b.cymbal || played.stop[i]); time.push_back(s); }
                }
                std::sort(time.begin(), time.end());
                const bool alone = !played.stop[i] && !played.roll[i];
                if (!played.drums[i].empty() && alone) {
                    cymbals = cymbals && time == below(b.cymbals, from);
                    for (const int s : { 4, 12 }) snare = snare && (s >= from || std::count(backbeat.begin(), backbeat.end(), s) == 1);
                }
                const auto& bass = played.bass[i];
                for (size_t k = 0; k < bass.size(); ++k) {
                    const btg::Event& e = bass[k];
                    const double until = (k + 1 < bass.size() ? *bass[k + 1].beat : b.end == "stop" ? 3 : 4) - *e.beat, dur = e.dur / played.beat;
                    if (b.end == "stop") { ++stops; stopped = stopped && *e.beat + dur < 3.1; }
                    if (played.stop[i]) continue;
                    art = art && e.art != "staccato" && e.art != "palmMute" && e.art != "dead";
                    if (!(b.way == BandWay::riff && !chorusOf(b) && has(b.muted, stepOf(e)))) rings = rings && dur >= 0.9 * until;
                }
            }
            check(kicks, name + "a kick between the eighths");
            check(cymbals, name + "the cymbals are not the plan's");
            check(fill, name + "under a fill another cymbal than the closed hi-hat");
            check(snare, name + "a bar without the snare on 2 and 4");
            check(art, name + "a short, muted or dead bass tone");
            check(rings, name + "a bass tone ends before the next one");
            check(stopped, name + "a bass tone sounds into the stop");
        }
    });
    check(stops > 0, "no stop to check");
    // a half-bar chord starts on its root, where the figure rests too
    forRocks([](const std::string&, const Json& song, const std::string& name) {
        for (const int at : { 1, 2, 3 }) {
            Json t = song;
            t["ornaments"] = 0;
            for (Json& bar : t["bars"]) bar["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
            const Song played(t);
            bool root = true;
            for (const auto& bass : played.bass) root = root && (bass.empty() || std::any_of(bass.begin(), bass.end(), [&](const btg::Event& e) { return stepOf(e) == 4 * at && e.midi % 12 == 11; }));
            check(root, name + "the bass does not start the half-bar chord on beat " + std::to_string(at + 1));
        }
    });
    // by the rules of funk and blues nothing changes for rock
    for (const std::string& style : ROCKS) for (const int seed : VARIANTS) {
        Json t = songOf(style, seed), before = t;
        t["band"] = 1;
        before.erase("band");
        const Events now = eventsOf(t), then = eventsOf(before);
        bool same = now.size() == then.size();
        for (size_t i = 0; same && i < now.size(); ++i) same = now[i].t == then[i].t && now[i].layer == then[i].layer && now[i].name == then[i].name && now[i].midi == then[i].midi && now[i].dur == then[i].dur && now[i].vel == then[i].vel && now[i].art == then[i].art;
        check(same, style + " " + std::to_string(seed) + ": with the field at 1 the song changes");
    }
}

double middle(std::vector<double> list) { std::sort(list.begin(), list.end()); return list.empty() ? 0 : list[list.size() / 2]; }

void newestRhythmChecks() {
    std::map<std::string, int> seen; // what the songs below really have: a check of nothing checks nothing
    std::vector<double> shares;
    for (const std::string& style : NEWEST) for (int seed = 1; seed <= 12; ++seed) for (const double ornaments : { 0.0, 0.5, 1.0 }) {
        Json t = fullSong(style, seed);
        t["ornaments"] = ornaments;
        const std::string name = style + " " + std::to_string(seed) + ", ornaments " + std::to_string(ornaments).substr(0, 3) + ": ";
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const Song played(t);
        const bool train = plan.bars[0].way == BandWay::train;
        bool kick = true, snare = true, soft = true, cymbals = true, tones = true, art = true, lengths = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            if (played.stop[i] || played.roll[i]) continue;
            const int from = 16 - 4 * b.fillBeats;
            const std::string time = style == "country" && chorusOf(b) && ornaments > 0 ? "ride" : "hat"; // with the knob at 0 the drums keep hi-hat and snare
            std::vector<int> kicks, strikes, ghosts, beats;
            for (const btg::Event& e : played.drums[i]) {
                const int s = stepOf(e);
                if (e.name == "crash" && s == 0 && places[i].bar == 0) continue; // the one that starts the part
                if (e.name == "hat" || e.name == "ride" || e.name == "crash" || e.name == "openHat") { cymbals = cymbals && e.name == time; beats.push_back(s); ++seen[style + " " + e.name]; }
                if (e.name == "hatPedal") cymbals = cymbals && time == "ride";
                if (s >= from || e.art == "flam") continue;
                if (e.name == "kick") kicks.push_back(s);
                if (e.name == "snare" || e.name == "sideStick" || e.name == "rimshot") {
                    (e.vel < 0.3 ? ghosts : strikes).push_back(s);
                    if (e.vel >= 0.3) snare = snare && e.name == (train || ornaments == 0 ? "snare" : "sideStick");
                }
            }
            for (std::vector<int>* list : { &kicks, &strikes, &ghosts, &beats }) std::sort(list->begin(), list->end());
            if (!played.drums[i].empty()) {
                kick = kick && kicks == below(b.kick, from);
                snare = snare && strikes == below(b.snare, from);
                soft = soft && ghosts == below(b.ghosts, from);
                cymbals = cymbals && beats == b.cymbals;
                seen[style + " fills"] += b.fillBeats > 0;
            }
            const auto& bass = played.bass[i];
            std::vector<int> places16;
            for (size_t k = 0; k < bass.size(); ++k) {
                const btg::Event& e = bass[k];
                places16.push_back(stepOf(e));
                const double until = (k + 1 < bass.size() ? bass[k + 1].t : static_cast<double>(i + 1) * 4 * played.beat) - e.t, share = e.dur / until;
                art = art && e.art != "dead" && e.art != "staccato" && e.art != "legato" && e.art != "approach" && e.art != "palmMute";
                if (style == "reggae") { lengths = lengths && share <= 0.8; shares.push_back(share); }
                else lengths = lengths && share >= 0.68 && share <= 1;
            }
            if (!bass.empty()) tones = tones && places16 == stepsOf(b.bass);
        }
        check(kick, name + "the kick is not the plan's");
        check(snare, name + "the snare is not the plan's, or not the side stick (the train: the snare)");
        check(soft, name + "ghost notes that are not the plan's");
        check(cymbals, name + "other cymbals than the plan's, or a ride in reggae");
        check(tones, name + "the bass leaves its pattern");
        check(art, name + "a dead, held, chopped or added bass tone");
        check(lengths, name + "a bass tone of another length than the plan's");
    }
    check(middle(shares) >= 0.55 && middle(shares) <= 0.75, "reggae's bass sounds for " + std::to_string(middle(shares)) + " of the way to the next tone");
    for (const char* what : { "reggae hat", "country hat", "country ride", "reggae fills", "country fills" }) check(seen[what] > 0, std::string("no ") + what);
    // a chord ends the tone before it: with a half-bar chord too, and that one starts on its root
    forNewest([](const std::string&, const Json& song, const std::string& name) {
        for (const int at : { 1, 2, 3 }) {
            Json t = song;
            for (Json& bar : t["bars"]) bar["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
            const Song played(t);
            const BandPlan plan = planOf(t);
            bool root = true, over = true;
            for (size_t i = 0; i < played.bass.size(); ++i) {
                const auto& bass = played.bass[i];
                const auto first = std::find_if(bass.begin(), bass.end(), [&](const btg::Event& e) { return stepOf(e) == 4 * at; });
                if (!bass.empty()) root = root && first != bass.end() && (first->midi % 12 == 11);
                if (first != bass.end()) for (const btg::Event& e : bass) over = over && (e.t >= first->t || e.t + e.dur <= first->t + 1e-6);
            }
            check(root && over, name + "the bass does not start the half-bar chord on beat " + std::to_string(at + 1) + " on its root, or holds the old one into it");
        }
    });
    // the walk: along the scale to the next root, from the side the bass comes from
    int walks = 0;
    for (const char* key : { "E", "F", "Bb", "D" }) for (int seed = 1; seed <= 60; ++seed) {
        Json t = songOf("country", seed, 0.5, 0);
        t["key"]["root"] = key;
        t["ornaments"] = 0;
        std::set<int> scale;
        for (const int s : { 0, 2, 3, 5, 7, 8, 10 }) scale.insert((pc(key) + s) % 12);
        static const char* const NAMES[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        t["bars"] = Json::array();
        for (const int up : { 0, 5, 8, 10 }) t["bars"].push_back({ { "chord", chord(NAMES[(pc(key) + up) % 12], up ? "maj" : "min") }, { "beats", 4 } });
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const auto bars = byBar(t);
        bool right = true;
        for (size_t i = 0; i + 1 < bars.size(); ++i) for (const BassStep& s : plan.bars[i].bass) {
            if ((s.degree != "w1" && s.degree != "w2") || !bars[i].bassTone.count(s.step) || !bars[i + 1].bassTone.count(0)) continue;
            const int tone = bars[i].bassTone.at(s.step), next = bars[i + 1].bassTone.at(0), from = bars[i].bassTone.at(0), way = std::abs(tone - next);
            right = right && scale.count(tone % 12) && tone >= 28 && tone <= 52 && (s.degree == "w1" ? way >= 1 && way <= 2 : way >= 3 && way <= 4) && ((tone < next) == (from < next) || next - 4 < 28);
            if (s.degree == "w2") right = right && (tone < next) == (bars[i].bassTone.at(12) < next);
            ++walks;
        }
        check(right, "country in " + std::string(key) + " " + std::to_string(seed) + ": a walk that is not the scale's, or that jumps");
    }
    check(walks > 300, "only " + std::to_string(walks) + " tones of a walk");
    // honky-tonk swings without a tag, and nothing else does
    for (const char* tag : { "", "straight" }) for (int seed = 1; seed <= 200; ++seed) {
        Json t = shortSong("country", seed);
        t["ornaments"] = 0;
        if (*tag) t = withRhythm(t, tag);
        const bool swung = wayOf(t) == BandWay::honkyTonk;
        std::vector<double> offs;
        const double beat = 60 / t.at("bpm").get<double>();
        for (const btg::Event& e : eventsOf(t)) if (e.layer == "drums" || e.layer == "chords") if (e.beat && stepOf(e) % 4 == 2) offs.push_back(e.t / beat - std::floor(e.t / beat));
        const double place = middle(offs);
        check(swung ? place >= 0.6 && place <= 0.7 && !*tag : place >= 0.45 && place <= 0.55, std::string("country ") + tag + " " + std::to_string(seed) + ": the \"and\" at " + std::to_string(place) + " of the beat");
    }
}

// Under a drum fill nobody adds to the plan: the bass has no dead note and no approach of its own there.
void fillChecks() {
    for (const char* style : { "funk", "blues" }) for (const int seed : VARIANTS) {
        Json t = songOf(style, seed);
        t["ornaments"] = 0.5;
        const BandPlan plan = planOf(t);
        std::vector<std::vector<int>> steps(plan.bars.size());
        for (const btg::Event& e : eventsOf(t)) if (e.type == btg::Event::Type::note && e.layer == "bass") steps[static_cast<size_t>(e.bar)].push_back(stepOf(e));
        int added = 0;
        for (size_t i = 0; i < steps.size(); ++i) {
            const BandBar& b = plan.bars[i];
            for (const int s : steps[i]) added += b.fillBeats && s >= 16 - 4 * b.fillBeats && !has(stepsOf(b.bass), s);
        }
        check(added == 0, std::string(style) + " " + std::to_string(seed) + ": the bass adds " + std::to_string(added) + " notes under the drum fills");
    }
}

void guitarChecks() {
    const auto songs = [](const std::function<void(const std::string&, const Json&, const std::string&)>& body) {
        for (const char* style : { "funk", "blues" }) for (const char* shapes : { "barre", "led" }) for (const int seed : VARIANTS) {
            Json t = songOf(style, seed);
            t["ornaments"] = 0;
            t["jobs"]["chords"] = shapes;
            body(style, t, std::string(style) + " " + shapes + " " + std::to_string(seed) + ": ");
        }
    };
    // 1 to 3: the strokes are the plan's, every tone is the sounding chord's, a half-bar chord starts where it starts
    songs([](const std::string& style, const Json& song, const std::string& name) {
        for (const int change : { 0, 2, 3 }) for (const char* voice : { "", "epiano" }) {
            Json t = song;
            if (*voice) t["voices"]["chords"] = { { "id", "epiano" }, { "variant", "rhodes" } };
            if (change) t["bars"][0]["change"] = { { "at", change }, { "chord", chord("B", "min7") } };
            const BandPlan plan = planOf(t);
            const auto places = placesOf(t);
            const auto bars = strokesOf(t);
            bool planned = true, tones = true, ends = true;
            for (size_t i = 0; i < bars.size(); ++i) {
                const BandBar& b = plan.bars[i];
                planned = planned && keysOf(bars[i]) == (b.end == "pause" && b.pause == "chords" ? std::vector<int> {} : b.chords);
                const Json& entry = entryOf(t, places[i]);
                const bool splits = entry.contains("change");
                if (splits && !(b.end == "pause" && b.pause == "chords")) ends = ends && bars[i].count(4 * change);
                for (const auto& [s, stroke] : bars[i]) {
                    const Json& c = splits && s >= 4 * change ? entry.at("change").at("chord") : entry.at("chord");
                    std::set<int> allowed;
                    for (const int m : chordTones({ c.at("root"), c.at("quality") }, 3)) allowed.insert(m % 12);
                    if (b.boogie && s % 4 && !*voice) allowed.insert((pc(c.at("root")) + 9) % 12);
                    for (const int m : stroke.tones) tones = tones && allowed.count(m % 12);
                    if (splits && s < 4 * change) { const auto second = bars[i].find(4 * change); ends = ends && second != bars[i].end() && stroke.end <= second->second.t + 0.03; } // 0.03: both are placed loosely in time
                }
            }
            check(planned, name + voice + " the chords leave the plan's strikes (change at " + std::to_string(change) + ")");
            check(tones, name + voice + " a tone outside the chord (change at " + std::to_string(change) + ")");
            check(ends, name + voice + " a half-bar chord is not struck at its start, or the first one sounds on (change at " + std::to_string(change) + ")");
        }
    });
    // 4 and 5: the parts of the shape
    int whole = 0, off = 0;
    for (const int seed : VARIANTS) {
        for (const double fullness : { 0.0, 0.15 }) {
            Json t = songOf("funk", seed);
            t["ornaments"] = 0;
            t["fullness"] = fullness;
            for (const auto& bar : strokesOf(t)) for (const auto& [s, stroke] : bar) {
                if (s == 0) continue;
                if (fullness == 0) check(stroke.tones.size() <= 3, "funk: a whole shape off the one with the fullness to the left");
                else { ++off; whole += stroke.tones.size() > 3; }
            }
        }
        Json t = songOf("blues", seed);
        t["ornaments"] = 0;
        t["fullness"] = 0;
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const auto bars = strokesOf(t);
        bool boogie = true, high = true;
        for (size_t i = 0; i < bars.size(); ++i) for (const auto& [s, stroke] : bars[i]) {
            if (s == 0) continue;
            const Json& c = entryOf(t, places[i]).at("chord");
            const std::vector<int> shape = guitarChord({ c.at("root"), c.at("quality") });
            if (plan.bars[i].boogie) boogie = boogie && stroke.tones.front() == shape.front() && (stroke.tones.size() == 1 || (stroke.tones.size() == 2 && stroke.tones[1] - stroke.tones[0] == (s % 4 ? 9 : 7)));
            else high = high && within(stroke.tones, { shape.end() - 3, shape.end() });
        }
        check(boogie, "blues " + std::to_string(seed) + ": the verse is no boogie");
        check(high, "blues " + std::to_string(seed) + ": the chorus leaves the high strings");
    }
    check(off > 0 && whole < 0.15 * off, "funk: " + std::to_string(whole) + " of " + std::to_string(off) + " strokes off the one take the whole shape");
    // 6 and 7: the chucks of the plan, and the guitar plays on under the drum fill
    for (const int seed : VARIANTS) {
        Json t = songOf("funk", seed);
        t["ornaments"] = 0.5;
        const BandPlan plan = planOf(t);
        const auto chucks = strokesOf(t, true), strokes = strokesOf(t);
        bool planned = true, under = true;
        for (size_t i = 0; i < chucks.size(); ++i) {
            const bool rests = plan.bars[i].end == "pause" && plan.bars[i].pause == "chords";
            planned = planned && keysOf(chucks[i]) == (rests ? std::vector<int> {} : plan.bars[i].chucks);
            if (plan.bars[i].end == "drums") under = under && keysOf(strokes[i]) == plan.bars[i].chords;
        }
        check(planned, "funk " + std::to_string(seed) + ": the chucks are not the plan's");
        check(under, "funk " + std::to_string(seed) + ": the guitar rests under the drum fill");
    }
    // the shared hits stand out: off them the chords are softer (the piano: a guitar's upstrokes are softer anyway)
    for (const char* style : { "funk", "blues" }) {
        double sum = 0; int count = 0; // within a bar: a louder part has other places
        for (const int seed : VARIANTS) {
            Json t = songOf(style, seed);
            t["ornaments"] = 0;
            t["fullness"] = 1;
            t["voices"]["chords"] = { { "id", "epiano" }, { "variant", "rhodes" } };
            const BandPlan plan = planOf(t);
            const auto bars = strokesOf(t);
            for (size_t i = 0; i < bars.size(); ++i) for (const auto& [s, stroke] : bars[i])
                if (bars[i].count(0) && plan.bars[i].accent(0) && !plan.bars[i].accent(s)) { sum += stroke.vel / bars[i].at(0).vel; ++count; }
        }
        const double ratio = sum / count;
        check(ratio > 0.86 && ratio < 0.94, std::string(style) + ": off the shared hits the chords have " + std::to_string(ratio) + " of the level");
    }
    // a stroke ends where the next one starts: the boogie's fifth and sixth are one string
    songs([](const std::string&, const Json& t, const std::string& name) {
        int over = 0;
        const Stroke* before = nullptr;
        const auto bars = strokesOf(t);
        for (const auto& bar : bars) for (const auto& [s, stroke] : bar) { over += before && before->end > stroke.t + 0.03; before = &stroke; }
        check(over == 0, name + std::to_string(over) + " strokes sound into the next");
    });
    // 8: the guitar plays the same with the others switched off, and nobody fills for a layer that is off
    songs([](const std::string&, const Json& t, const std::string& name) {
        Json alone = t;
        alone["layers"]["drums"] = alone["layers"]["bass"] = false;
        const auto chords = [](const Json& u) { std::vector<std::pair<double, int>> out; for (const btg::Event& e : eventsOf(u)) if (e.layer == "chords") out.push_back({ e.t, e.midi }); return out; };
        bool ends = true;
        for (const BandBar& b : planOf(alone).bars) ends = ends && b.end != "drums" && b.end != "bass" && b.fillBeats == 0;
        check(chords(alone) == chords(t) && ends, name + "without drums and bass the guitar plays something else, or a silent layer fills");
    });
    // 9: a picked part keeps its picking
    for (const char* style : { "funk", "blues" }) for (const char* attack : { "pick", "mix" }) for (const int seed : VARIANTS) {
        Json t = songOf(style, seed);
        t["ornaments"] = 0;
        t["form"]["feel"]["pauses"] = 0;
        t["form"]["sections"][1]["attack"] = attack;
        Json before = t;
        before.erase("band");
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const auto now = strokesOf(t), then = strokesOf(before);
        bool same = true;
        for (size_t i = 0; i < now.size(); ++i) if (places[i].part == 1) same = same && !now[i].empty() && keysOf(now[i]) == keysOf(then[i]) && plan.bars[i].end != "chords";
        check(same, std::string(style) + " " + attack + ": the picked part changes, or ends a phrase");
        t["ornaments"] = before["ornaments"] = 0.5;
        const auto chucks = strokesOf(t, true), chucksThen = strokesOf(before, true);
        bool muted = true;
        for (size_t i = 0; i < chucks.size(); ++i) if (places[i].part == 1) muted = muted && keysOf(chucks[i]) == keysOf(chucksThen[i]);
        check(muted, std::string(style) + " " + attack + ": the picked part's chucks change");
    }
    // 10: a figure is the same tones, not only the same places
    for (const char* style : { "funk", "blues" }) for (const int seed : VARIANTS) {
        Json t = songOf(style, seed, 0);
        t["ornaments"] = 0;
        t["fullness"] = 0.5;
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const auto bars = strokesOf(t);
        std::map<std::string, std::vector<std::vector<int>>> first;
        bool same = true;
        for (size_t i = 0; i < bars.size(); ++i) {
            if (!plain(plan.bars[i])) continue;
            std::vector<std::vector<int>> tones;
            for (const auto& [s, stroke] : bars[i]) tones.push_back(stroke.tones);
            const auto [it, isNew] = first.try_emplace(places[i].kind + std::to_string(places[i].bar % 2) + entryOf(t, places[i]).at("chord").dump(), tones);
            same = same && it->second == tones;
        }
        check(same, std::string(style) + " " + std::to_string(seed) + ": the same bar over the same chord has other tones");
    }
}

// the plan of a song to look at: a bar a line, the sixteenths as columns. K a shared hit, k another kick; the bass by degree; G a strike (g a light one in reggae and country), t a low tone of the guitar, m a muted one, x a chuck, | the stop; g a ghost note; * what keeps the time, s the snare, both where the song has a way
void show(const std::string& style, int seed, const std::string& instrument) { // with an instrument also what it and the pad play by keys.h
    Json t = instrument.empty() ? songOf(style, seed) : keysSong(style, seed, instrument);
    if (style == "funk" || style == "blues") { t = waySong(style, seed); if (!instrument.empty()) t["voices"]["chords"] = KEYS.at(instrument); }
    const KeysPlan keys = keysPlanOf(t);
    if (keys) std::printf("%s: %s\n", instrument.c_str(), WAY_NAMES.at(keys.way).c_str());
    const auto places = placesOf(t);
    const BandPlan plan = planOf(t);
    for (size_t i = 0; i < plan.bars.size(); ++i) {
        const BandBar& b = plan.bars[i];
        std::string kick(16, '.'), bass(16, '.'), chords(16, '.');
        for (const int s : b.ghosts) kick[s] = 'g';
        for (const int s : b.kick) kick[s] = b.accent(s) ? 'K' : 'k';
        for (const BassStep& s : b.bass) bass[s.step] = s.degree == "b7" ? '7' : s.degree == "ap" || s.degree == "w1" ? '>' : s.degree[0];
        for (const int s : b.chucks) chords[s] = 'x';
        for (const int s : b.chords) chords[s] = b.boogie ? 'B' : has(b.muted, s) ? 'm' : (b.reggae() || b.country()) && !b.stressed(s) ? 'g' : 'G';
        for (const BassStep& s : b.low) chords[s.step] = 't';
        for (const BassStep& s : b.line) chords[s.step] = s.degree == "b7" ? '7' : s.degree[0];
        for (const auto& [step, tone] : b.picks) chords[step] = static_cast<char>('0' + tone);
        if (b.end == "stop") for (std::string* line : { &bass, &chords }) (*line)[12] = '|';
        std::string cymbals(16, '.');
        for (const int s : b.snare) cymbals[s] = 's';
        for (const int s : b.cymbals) cymbals[s] = cymbals[s] == 's' ? 'S' : has(b.open, s) ? 'o' : '*'; // S both
        std::printf("%-7s %2d  %s  %s  %s  %s%s%s%s%s\n", places[i].kind.c_str(), places[i].bar + 1, kick.c_str(), bass.c_str(), chords.c_str(), b.end.c_str(), b.end == "pause" ? (" " + b.pause).c_str() : "", b.turnaround ? " turnaround" : "", b.stopped ? " stopped" : "", b.hasWay() ? ("  " + cymbals + " " + b.cymbal).c_str() : "");
        if (keys) for (const auto& [what, notes] : { std::pair { "keys", &keys.chords[i] }, std::pair { "pad", &keys.pad[i] } }) {
            std::string line(16, '.'), tones;
            for (const KeyNote& n : *notes) for (int s = n.step; s < std::min(16.0, n.until); ++s) if (s == n.step || line[s] == '.') line[s] = s > n.step ? '-' : n.level == 1 ? 'X' : 'x';
            for (const auto& [s, strike] : strokesOf(*notes)) { tones += "  "; for (const KeyNote& n : strike) tones += (n.place ? "/" : "") + std::to_string(n.midi) + (n.until > 16 ? "~" : ""); }
            if (!notes->empty()) std::printf("  %-4s %44s%s%s\n", what, "", line.c_str(), tones.c_str());
        }
    }
}

struct Strike { std::vector<btg::Event> tones; bool muted() const { return tones[0].art == "palmMute"; } double end(double beat) const { double e = 0; for (const btg::Event& t : tones) e = std::max(e, *t.beat + t.dur / beat); return e; } }; // end in beats
std::map<int, Strike> strikesOf(const std::vector<btg::Event>& bar) { std::map<int, Strike> out; for (const btg::Event& e : bar) out[stepOf(e)].tones.push_back(e); return out; }

void rockGuitarChecks() {
    const auto minus = [](const std::vector<int>& list, const std::vector<int>& less) { std::vector<int> out; for (const int s : list) if (!has(less, s)) out.push_back(s); return out; };
    const auto rests = [](const BandBar& b) { return b.end == "pause" && b.pause == "chords"; };
    int muted = 0, some = 0, accents = 0, whole = 0, stops = 0, shortened = 0;
    forRocks([&](const std::string& style, const Json& song, const std::string& what) {
        const int seed = song.at("seed");
        for (const auto& [ornaments, fullness] : std::vector<std::pair<double, double>> { { 0, 0.5 }, { 0.25, 0.5 }, { 0.5, 0.5 }, { 1, 1 }, { 0.5, 0 } }) {
            Json t = fullSong(style, seed);
            t["ornaments"] = ornaments;
            t["fullness"] = fullness;
            const std::string name = what + "ornaments " + std::to_string(ornaments).substr(0, 4) + ", fullness " + std::to_string(fullness).substr(0, 3) + ": ";
            const BandPlan plan = planOf(t);
            const Song played(t);
            bool planned = true, palm = true, same = true, small = true, rings = true, stopped = true, down = true;
            std::map<std::string, bool> hand;
            for (size_t i = 0; i < plan.bars.size(); ++i) {
                const BandBar& b = plan.bars[i];
                const auto strikes = strikesOf(played.chords[i]);
                if (played.stop[i]) continue;
                planned = planned && keysOf(strikes) == (rests(b) ? std::vector<int> {} : b.chords);
                const std::vector<int> steps = keysOf(strikes);
                for (size_t k = 0; k < steps.size(); ++k) {
                    const int s = steps[k];
                    const Strike& e = strikes.at(s);
                    const bool damped = has(b.muted, s);
                    if (ornaments >= 0.5) palm = palm && e.muted() == damped;
                    else if (ornaments == 0) palm = palm && !e.muted();
                    else { palm = palm && (damped || !e.muted()); some += e.muted(); muted += damped; }
                    if (damped) same = same && hand.try_emplace(b.key(s), e.muted()).first->second == e.muted();
                    const double length = e.end(played.beat) - s / 4.0, next = (k + 1 < steps.size() ? steps[k + 1] : b.end == "stop" ? 12 : 16) / 4.0 - s / 4.0;
                    if (damped) small = small && e.tones.size() <= 2 && length <= 0.55;
                    else if (b.stopped) { stopped = stopped && length <= 0.55; ++shortened; }
                    else rings = rings && length >= 0.9 * next;
                    if (b.end == "stop") { ++stops; stopped = stopped && e.end(played.beat) <= 3.05 && std::none_of(e.tones.begin(), e.tones.end(), [](const btg::Event& x) { return x.ring; }); }
                    if (ornaments > 0 && (b.accent(s) || damped)) down = down && e.tones[0].strumUp == 0;
                    if (b.accent(s) && fullness == 0.5) { ++accents; whole += e.tones.size() > 2; }
                }
            }
            check(planned, name + "the strikes are not the plan's");
            check(palm && same, name + "the hand lies on other strokes than the plan's, or not always on the same");
            check(small, name + "a muted stroke with more than two tones, or longer than an eighth");
            check(rings, name + "an open chord ends before the next one");
            check(stopped, name + "a chord sounds into a stop");
            check(down, name + "an accent or a muted stroke struck upwards");
        }
    });
    check(some > 0.3 * muted && some < 0.7 * muted, "with half the ornaments " + std::to_string(some) + " of " + std::to_string(muted) + " strokes are muted");
    check(whole >= 0.75 * accents, "only " + std::to_string(whole) + " of " + std::to_string(accents) + " accents take the whole shape");
    check(stops > 0 && shortened > 0, "no stop to check");
    // a chord change, also in the middle of a bar: struck open, and nothing sounds over it
    forRocks([&](const std::string&, const Json& song, const std::string& name) {
        for (const int at : { 1, 2, 3 }) {
            Json t = song;
            for (size_t k = 0; k < t["bars"].size(); ++k) if (k % 2 == 0) t["bars"][k]["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
            const BandPlan plan = planOf(t);
            const auto places = placesOf(t);
            const Song played(t);
            bool struck = true, over = true, tones = true;
            for (size_t i = 0; i < plan.bars.size(); ++i) {
                if (played.chords[i].empty()) continue;
                const Json& entry = entryOf(t, places[i]);
                const bool splits = entry.contains("change");
                const auto strikes = strikesOf(played.chords[i]);
                struck = struck && (!splits || (strikes.count(4 * at) && !strikes.at(4 * at).muted()));
                for (const auto& [s, e] : strikes) {
                    const bool second = splits && s >= 4 * at;
                    over = over && e.end(played.beat) <= (splits && !second ? at : 4) + 0.05;
                    const Json& c = second ? entry.at("change").at("chord") : entry.at("chord");
                    std::set<int> allowed;
                    for (const int m : chordTones({ c.at("root"), c.at("quality") }, 3)) allowed.insert(m % 12);
                    for (const btg::Event& x : e.tones) tones = tones && allowed.count(x.midi % 12);
                }
            }
            check(struck && over && tones, name + "a chord on beat " + std::to_string(at + 1) + " is not struck open, or the one before sounds on");
        }
    });
    // the muted guitar of older songs, and keys and synths
    forRocks([&](const std::string& style, const Json& song, const std::string& name) {
        Json t = fullSong(style, song.at("seed"));
        t["voices"]["chords"] = { { "id", "sample" }, { "variant", "muted" } };
        const BandPlan plan = planOf(t);
        const Song old(t);
        bool open = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) if (chorusOf(plan.bars[i])) for (const auto& [s, e] : strikesOf(old.chords[i])) open = open && !e.muted();
        check(open, name + "the muted guitar plays the chorus with the hand on the strings");
        for (const auto& [id, variant] : std::vector<std::pair<std::string, std::string>> { { "epiano", "rhodes" }, { "organ", "rock" }, { "synth", "classic" } }) {
            t["voices"]["chords"] = { { "id", id }, { "variant", variant } };
            const Song keys(t);
            bool planned = true, stops = true;
            for (size_t i = 0; i < plan.bars.size(); ++i) if (plan.bars[i].end == "stop") for (const auto& [s, e] : strikesOf(keys.chords[i])) stops = stops && e.end(keys.beat) <= 3.05;
            check(stops, name + id + " sounds into the stop");
            for (size_t i = 0; i < plan.bars.size(); ++i) if (!keys.stop[i]) planned = planned && keysOf(strikesOf(keys.chords[i])) == (rests(plan.bars[i]) ? std::vector<int> {} : minus(plan.bars[i].chords, plan.bars[i].muted));
            check(planned, name + id + " does not play the open strokes alone");
        }
    });
    // picked parts stay as they were, and the guitar does not listen to who else is on
    forRocks([&](const std::string& style, const Json& song, const std::string& name) {
        for (const char* attack : { "pick", "mix" }) {
            Json t = song;
            t["form"]["feel"]["pauses"] = 0;
            for (Json& p : t["form"]["sections"]) p["attack"] = attack; // all of them: a struck part before it draws other numbers, and with them another picking
            Json before = t;
            before.erase("band");
            const Song now(t), then(before);
            bool same = true;
            for (size_t i = 0; i < now.chords.size(); ++i) {
                same = same && !now.chords[i].empty() && now.chords[i].size() == then.chords[i].size();
                for (size_t k = 0; same && k < now.chords[i].size(); ++k) same = now.chords[i][k].midi == then.chords[i][k].midi && now.chords[i][k].beat == then.chords[i][k].beat && now.chords[i][k].art == then.chords[i][k].art;
            }
            check(same, name + attack + ": a picked part changes");
        }
        for (const char* off : { "bass", "drums" }) {
            Json t = fullSong(style, song.at("seed"));
            const BandPlan full = planOf(t);
            const Song all(t);
            t["layers"][off] = false;
            const BandPlan less = planOf(t);
            const Song alone(t);
            bool same = true;
            for (size_t i = 0; i < full.bars.size(); ++i) if (full.bars[i].end == less.bars[i].end) same = same && keysOf(strikesOf(all.chords[i])) == keysOf(strikesOf(alone.chords[i]));
            check(same, name + "without the " + off + " the guitar plays something else");
        }
    });
}

struct Nowhere : btg::Storage {
    std::optional<std::string> read(const std::string&) override { return std::nullopt; }
    bool write(const std::string&, const std::string&) override { return true; }
};

struct Kept : btg::Storage {
    std::map<std::string, std::string> files;
    std::optional<std::string> read(const std::string& name) override { const auto it = files.find(name); return it == files.end() ? std::nullopt : std::optional<std::string>(it->second); }
    bool write(const std::string& name, const std::string& text) override { files[name] = text; return true; }
};
// The app started again: the last song and a profile of one's own bring back the same notes, in every style.
void restartChecks() {
    for (const auto& [id, _] : styles) {
        Kept storage;
        const auto act = [](btg::Session& s, const Json& a) { s.apply(a.dump()); };
        const auto notes = [](const btg::Session& s) { return btg::eventsJson(btg::buildSong(s.track()).events); };
        btg::Session first(storage);
        act(first, { { "action", "start" }, { "variant", 17 } });
        act(first, { { "action", "setStyle" }, { "style", id }, { "from", "start" } });
        act(first, { { "action", "newVariant" }, { "variant", 5 } });
        act(first, { { "action", "rememberSession" }, { "bar", 0 }, { "at", 1 } });
        act(first, { { "action", "profileSelect" }, { "key", "session" } });
        act(first, { { "action", "saveProfile" }, { "name", "mine" }, { "folder", nullptr }, { "parts", PART_IDS() }, { "id", "77" } });
        const std::string before = notes(first);
        btg::Session resumed(storage), loaded(storage);
        act(resumed, { { "action", "start" }, { "variant", 3 } });
        act(resumed, { { "action", "resume" }, { "playing", nullptr } });
        check(notes(resumed) == before, id + ": the song resumed after a restart plays something else");
        act(loaded, { { "action", "start" }, { "variant", 3 } });
        act(loaded, { { "action", "profileSelect" }, { "key", "77" } });
        act(loaded, { { "action", "loadProfile" } });
        check(notes(loaded) == before, id + ": the profile loaded after a restart plays something else");
    }
}

// The way the app goes: Session::track() to the engine, and only when an action raises `events` or `restart`; the lanes follow laneKey. So neither may miss a change of the plan.
struct Played {
    Nowhere storage;
    btg::Session session { storage };
    std::string name;
    auto act(const Json& a) { return session.apply(a.dump()); }
    Played(const std::string& style, int variant) : name(style + " " + std::to_string(variant) + ": ") {
        act({ { "action", "start" }, { "variant", 17 } });
        act({ { "action", "setStyle" }, { "style", style }, { "from", "start" } });
        act({ { "action", "newVariant" }, { "variant", variant } });
    }
    std::set<std::string> notes(bool cymbals) { // what is struck where, without what a tempo change moves by milliseconds
        std::set<std::string> out;
        const Json events = Json::parse(btg::eventsJson(btg::buildSong(session.track()).events));
        for (const Json& e : events) {
            const std::string what = e.contains("name") ? e.at("name").dump() : e.contains("midi") ? e.at("midi").dump() : "";
            if (cymbals && what != "\"hat\"" && what != "\"hatHalf\"" && what != "\"ride\"" && what != "\"crash\"") continue;
            if (!what.empty() && e.contains("layer")) out.insert(e.at("bar").dump() + e.at("layer").dump() + what + "@" + std::to_string(std::lround(e.at("beat").get<double>() * 4)));
        }
        return out;
    }
    bool follows(const Json& action, bool cymbals) { // whether the action changed what is played
        const auto before = notes(cymbals);
        const auto plan = btg::bandOf(session.track()).bars;
        const std::string lanes = btg::laneKey(session.track());
        const auto change = act(action);
        const bool changed = notes(cymbals) != before || btg::bandOf(session.track()).bars != plan;
        check(!changed || change.events || change.restart, name + action.dump() + " changes the song, the engine is not told");
        check(!changed || btg::laneKey(session.track()) != lanes, name + action.dump() + " changes the song, the lanes are not");
        return changed;
    }
};

void rockSessionChecks() {
    int sounds = 0; // with both sounds and "straight" a song is country and has no plan by the rules 2
    for (const std::string& style : ROCKS) for (const int variant : { 6, 17, 42, 101 }) {
        Played song(style, variant);
        const auto stops = [&] { const auto plan = btg::bandOf(song.session.track()); return std::count_if(plan.bars.begin(), plan.bars.end(), [](const BandBar& b) { return b.end == "stop"; }); };
        const Json drums { { "action", "toggleMute" }, { "layer", "drums" } };
        const auto stopped = stops();
        song.follows(drums, false);
        check((style == "hardrock") == (stopped > 0) && stops() == 0, song.name + "everybody stops with the drums switched off");
        song.follows(drums, false);
        check(stops() == stopped, song.name + "the stops do not come back with the drums");
        check(!song.act({ { "action", "toggleMute" }, { "layer", "chords" } }).events, song.name + "the switch of the chords asks for new events");
        song.act({ { "action", "toggleMute" }, { "layer", "chords" } });
        for (const int bpm : { 100, 145, 200, 120 }) song.follows({ { "action", "setTempo" }, { "bpm", bpm }, { "from", "play" } }, true);
        check(!song.act({ { "action", "setTempo" }, { "bpm", 121 }, { "from", "play" } }).events, song.name + "every step of the tempo asks for new events");
        const Json dark { { "action", "toggleTag" }, { "category", "mood" }, { "tag", "dark" } };
        check(song.follows(dark, false), song.name + "\"dark\" changes nothing: this check checks nothing");
        song.follows(dark, false);
        for (int k = 0; k < 2; ++k) for (const auto& [category, tag] : { std::pair("chordSound", "ringing"), std::pair("bassSound", "plucky") }) sounds += song.follows({ { "action", "toggleTag" }, { "category", category }, { "tag", tag } }, false);
    }
    check(sounds > 0, "the sounds change nothing in rock: this check checks nothing");
}

void newestSessionChecks() {
    std::map<std::string, int> changed; // how often an action changed the song: a check that never does checks nothing
    for (const std::string& style : NEWEST) for (const int variant : { 6, 17, 42, 101 }) {
        Played song(style, variant);
        check(btg::bandOf(song.session.track()).at(0) != nullptr, song.name + "the style plays without a plan");
        const Json sounds[] = { { "rhythm", "swing" }, { "rhythm", "straight" }, { "chordSound", "ringing" }, { "bassSound", "plucky" }, { "drums", "driving" }, { "drums", "halftime" }, { "rhythm", "funky" }, { "mood", "dreamy" } };
        for (const Json& tag : sounds) for (const char* way : { "there", "back" }) changed[style + tag[1].get<std::string>() + way] += song.follows({ { "action", "toggleTag" }, { "category", tag[0] }, { "tag", tag[1] } }, false);
        for (const char* way : { "", "straight", "swing" }) { // the sounds one after the other: with one of the two it is still country
            if (*way) song.act({ { "action", "toggleTag" }, { "category", "rhythm" }, { "tag", way } });
            for (int k = 0; k < 2; ++k) for (const auto& [category, tag] : { std::pair("chordSound", "ringing"), std::pair("bassSound", "plucky") }) song.follows({ { "action", "toggleTag" }, { "category", category }, { "tag", tag } }, false);
            if (*way) song.act({ { "action", "toggleTag" }, { "category", "rhythm" }, { "tag", way } });
        }
        for (const int bpm : { 119, 121, 119, 179, 181, 100 }) changed[style + "tempo" + std::to_string(bpm)] += song.follows({ { "action", "setTempo" }, { "bpm", bpm }, { "from", "play" } }, true);
        check(!song.act({ { "action", "setTempo" }, { "bpm", 101 }, { "from", "play" } }).events, song.name + "every step of the tempo asks for new events");
    }
    for (const char* what : { "reggaehalftimethere", "reggaetempo121", "reggaetempo181", "countryswingthere", "countrytempo181" }) check(changed[what] > 0, std::string(what) + " changes nothing: this check checks nothing");
}

// The guitar and the keys of reggae and country. `whole`: the same song at the full end of the knob, where every stroke takes the whole shape
void newestGuitarChecks() {
    struct Voice { const char *id, *variant; bool guitar; };
    const std::vector<Voice> VOICES { { "sample", "guitar", true }, { "sample", "muted", true }, { "sample", "steel", true }, { "epiano", "rhodes", false }, { "organ", "rock", false }, { "synth", "classic", false } };
    const auto rests = [](const BandBar& b) { return b.end == "pause" && b.pause == "chords"; };
    const auto tonesOf = [](const Strike& e) { std::vector<int> out; for (const btg::Event& x : e.tones) out.push_back(x.midi); std::sort(out.begin(), out.end()); return out; };
    const auto lengthOf = [](const Strike& e) { double d = 0; for (const btg::Event& x : e.tones) d = std::max(d, x.dur); return d; };
    // reggae: the skank is short at every tempo, with every voice
    for (const Voice& voice : VOICES) for (const double bpm : { 40.0, 76.0, 200.0 }) for (const double ornaments : { 0.0, 1.0 }) for (const int seed : { 1, 17, 101 }) {
        Json t = fullSong("reggae", seed);
        t["bpm"] = bpm;
        t["ornaments"] = ornaments;
        t["fullness"] = 0.5;
        t["voices"]["chords"] = { { "id", voice.id }, { "variant", voice.variant } };
        Json full = t;
        full["fullness"] = 1;
        const std::string name = "reggae " + std::to_string(seed) + ", " + voice.variant + " at " + std::to_string(static_cast<int>(bpm)) + ", ornaments " + std::to_string(ornaments).substr(0, 3) + ": ";
        const BandPlan plan = planOf(t);
        const Song played(t), whole(full);
        bool places = true, shape = true, brief = true, down = true; // the microtiming moves a start by some milliseconds, not the end
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            if (played.stop[i]) continue;
            const auto strikes = strikesOf(played.chords[i]), large = strikesOf(whole.chords[i]);
            places = places && keysOf(strikes) == (rests(b) ? std::vector<int> {} : b.chords);
            for (const auto& [s, e] : strikes) {
                brief = brief && lengthOf(e) <= 0.5 * played.beat / 4 + 0.012 && std::none_of(e.tones.begin(), e.tones.end(), [](const btg::Event& x) { return x.ring; });
                if (!voice.guitar || !large.count(s)) continue;
                const std::vector<int> all = tonesOf(large.at(s));
                shape = shape && tonesOf(e) == std::vector<int>(all.end() - static_cast<std::ptrdiff_t>(std::min<size_t>(3, all.size())), all.end());
                if (ornaments > 0 && b.stressed(s)) down = down && e.tones[0].strumUp == 0;
            }
        }
        check(places, name + "the strokes are not the plan's");
        check(shape, name + "a skank that is not the three highest strings");
        check(brief, name + "a skank longer than half a sixteenth");
        check(down, name + "a skank struck upwards");
    }
    // country: the low tone alone, the chord rings to the next stroke, the stressed ones take the whole shape
    std::pair<int, int> strong, light;
    int lows = 0;
    for (const Voice& voice : VOICES) for (int seed = 1; seed <= 16; ++seed) for (const double ornaments : { 0.0, 1.0 }) {
        Json t = fullSong("country", seed);
        t["ornaments"] = ornaments;
        t["fullness"] = 0.5;
        t["voices"]["chords"] = { { "id", voice.id }, { "variant", voice.variant } };
        Json full = t;
        full["fullness"] = 1;
        const std::string name = "country " + std::to_string(seed) + ", " + voice.variant + ", ornaments " + std::to_string(ornaments).substr(0, 3) + ": ";
        const BandPlan plan = planOf(t);
        const auto where = placesOf(t);
        const Song played(t), whole(full);
        bool places = true, single = true, rings = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            if (played.stop[i]) continue;
            const auto strikes = strikesOf(played.chords[i]), large = strikesOf(whole.chords[i]);
            places = places && keysOf(strikes) == (rests(b) ? std::vector<int> {} : voice.guitar ? plus(b.chords, stepsOf(b.low)) : b.chords);
            if (strikes.empty()) continue;
            const int root = pc(entryOf(t, where[i]).at("chord").at("root"));
            const std::vector<int> all = tonesOf(large.at(b.chords.back())); // a shape of the bar's chord
            const auto lowest = std::find_if(all.begin(), all.end(), [&](int m) { return m % 12 == root; });
            for (auto it = strikes.begin(); it != strikes.end(); ++it) {
                const auto& [s, e] = *it;
                const double until = (std::next(it) != strikes.end() ? std::next(it)->second.tones[0].t : static_cast<double>(i + 1) * 4 * played.beat) - e.tones[0].t;
                rings = rings && lengthOf(e) >= 0.85 * until && lengthOf(e) <= until + 0.03;
                const auto low = std::find_if(b.low.begin(), b.low.end(), [step = s](const BassStep& x) { return x.step == step; });
                if (low != b.low.end()) {
                    ++lows;
                    single = single && e.tones.size() == 1 && (e.tones[0].midi % 12) == (low->degree == "r" ? root : (root + 7) % 12);
                    if (ornaments == 0 && lowest != all.end()) single = single && e.tones[0].midi == *lowest + (low->degree == "r" ? 0 : 7);
                } else if (voice.guitar && ornaments == 0) {
                    auto& [n, of] = b.stressed(s) ? strong : light;
                    n += e.tones.size() == large.at(s).tones.size();
                    ++of;
                }
            }
        }
        check(places, name + "the strokes are not the plan's, or keys play the low tones");
        check(single, name + "a low tone that is not the root or the fifth over it, alone");
        check(rings, name + "a stroke ends before the next one, or sounds into it");
    }
    std::printf("reggae and country guitar: country: %d of %d stressed and %d of %d light strokes take the whole shape, %d low tones\n", strong.first, strong.second, light.first, light.second, lows);
    check(strong.first >= 0.8 * strong.second && light.first <= 0.5 * light.second && lows > 0, "country's stressed strokes are not whole, or the light ones are");
    // a chord in the middle of a bar: in all eight ways
    std::set<BandWay> ways;
    for (const std::string& style : NEWEST) for (int seed = 1; seed <= 24; ++seed) for (const int at : { 1, 2, 3 }) for (const char* variant : { "guitar", "epiano" }) {
        Json t = songOf(style, seed);
        t["voices"]["chords"] = { { "id", "sample" }, { "variant", variant } };
        for (Json& bar : t["bars"]) bar["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
        const BandPlan plan = planOf(t);
        const auto where = placesOf(t);
        const Song played(t);
        ways.insert(plan.bars[0].way);
        const bool guitar = std::string(variant) == "guitar";
        bool over = true, tones = true, struck = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const auto strikes = strikesOf(played.chords[i]);
            if (strikes.empty()) continue;
            if (style == "reggae") struck = struck && !strikes.count(4 * at);
            else if (guitar || has(b.chords, 4 * at)) struck = struck && strikes.count(4 * at) && std::any_of(strikes.at(4 * at).tones.begin(), strikes.at(4 * at).tones.end(), [&](const btg::Event& x) { return has(stepsOf(b.low), 4 * at) ? x.midi % 12 == 11 : true; });
            for (const auto& [s, e] : strikes) {
                const bool second = s >= 4 * at;
                over = over && e.end(played.beat) <= (second ? 4 : at) + 0.05;
                const Json& entry = entryOf(t, where[i]);
                const Json& c = second ? entry.at("change").at("chord") : entry.at("chord");
                std::set<int> allowed;
                for (const int m : chordTones({ c.at("root"), c.at("quality") }, 3)) allowed.insert(m % 12);
                for (const btg::Event& x : e.tones) tones = tones && allowed.count(x.midi % 12);
            }
        }
        check(struck && over && tones, style + " " + std::to_string(seed) + ", " + variant + ": a chord on beat " + std::to_string(at + 1) + " is not struck in country, moves the skank, or the one before sounds on");
    }
    check(ways.size() == 8, "only " + std::to_string(ways.size()) + " of the eight ways were heard");
    // picked parts stay as they were; the knob for the fullness changes tones, not strokes
    for (const std::string& style : NEWEST) for (const int seed : VARIANTS) {
        const std::string name = style + " " + std::to_string(seed) + ": ";
        const Json song = style == "country" ? withRhythm(songOf(style, seed), "straight") : songOf(style, seed); // with the tag it is country without the plan, too
        for (const char* attack : { "pick", "mix" }) {
            Json t = song;
            t["form"]["feel"]["pauses"] = 0;
            for (Json& p : t["form"]["sections"]) p["attack"] = attack;
            Json before = t;
            before.erase("band");
            const Song now(t), then(before);
            bool same = true;
            for (size_t i = 0; i < now.chords.size(); ++i) {
                same = same && !now.chords[i].empty() && now.chords[i].size() == then.chords[i].size();
                for (size_t k = 0; same && k < now.chords[i].size(); ++k) same = now.chords[i][k].midi == then.chords[i][k].midi && now.chords[i][k].beat == then.chords[i][k].beat && now.chords[i][k].art == then.chords[i][k].art;
            }
            check(same, name + attack + ": a picked part changes");
        }
        for (const char* id : { "sample", "epiano", "organ" }) {
            size_t tones[3] {};
            std::vector<std::vector<int>> strokes[3];
            for (int k = 0; k < 3; ++k) {
                Json t = song;
                t["fullness"] = k / 2.0;
                if (std::string(id) != "sample") t["voices"]["chords"] = { { "id", id }, { "variant", std::string(id) == "organ" ? "rock" : "rhodes" } };
                for (const auto& bar : Song(t).chords) { tones[k] += bar.size(); strokes[k].push_back(keysOf(strikesOf(bar))); }
            }
            check(tones[0] < tones[1] && tones[1] < tones[2] && strokes[0] == strokes[1] && strokes[1] == strokes[2], name + id + ": the fullness moves the strokes, or does nothing");
        }
    }
    // led shapes often have their root on a high string: the low tone stays a low one, under the chord that answers it
    int answered = 0;
    for (int seed = 1; seed <= 24; ++seed) for (const char* shapes : { "barre", "led" }) {
        Json t = songOf("country", seed);
        t["jobs"]["chords"] = shapes;
        const char* names[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
        const std::pair<int, const char*> changes[] = { { 0, "maj" }, { 9, "min" }, { 5, "maj" }, { 7, "maj" } }; // I vi IV V in every key, as triads: with sevenths it is rare
        for (size_t i = 0; i < t["bars"].size(); ++i) t["bars"][i]["chord"] = chord(names[(static_cast<size_t>(seed) + changes[i % 4].first) % 12], changes[i % 4].second);
        const BandPlan plan = planOf(t);
        const Song played(t);
        bool under = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const std::vector<int> lows = stepsOf(plan.bars[i].low);
            const auto strikes = strikesOf(played.chords[i]);
            for (auto it = strikes.begin(); it != strikes.end() && std::next(it) != strikes.end(); ++it) {
                if (!has(lows, it->first) || has(lows, std::next(it)->first)) continue;
                ++answered;
                under = under && it->second.tones[0].midi < 60 && it->second.tones[0].midi < tonesOf(std::next(it)->second).back();
            }
        }
        check(under, "country " + std::to_string(seed) + ", " + shapes + ": a low tone lies above the chord that answers it");
    }
    check(answered > 0, "no low tone was heard before a chord");
    // an older song that takes a new variant: country keeps its tag and never swings, reggae keeps its muted guitar and plays the skank
    Played country("country", 6), reggae("reggae", 6);
    country.act({ { "action", "toggleTag" }, { "category", "rhythm" }, { "tag", "straight" } });
    reggae.act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "sample" }, { "variant", "muted" } });
    for (int variant = 1; variant <= 40; ++variant) {
        for (Played* song : { &country, &reggae }) song->act({ { "action", "newVariant" }, { "variant", variant } });
        const BandPlan straight = btg::bandOf(country.session.track()), off = btg::bandOf(reggae.session.track());
        check(straight && !straight.swung && straight.bars[0].country(), "country with the tag straight swings, or has no plan, in variant " + std::to_string(variant));
        const Json t = Json::parse(reggae.session.track());
        bool skank = off && off.bars[0].reggae() && t.at("voices").at("chords").at("variant") == "muted";
        for (const auto& bar : Song(t).chords) for (const auto& [s, e] : strikesOf(bar)) skank = skank && s % 4 != 0;
        check(skank, "reggae with the muted guitar plays no skank in variant " + std::to_string(variant));
    }
}

// ---------- the keys' and the pad's plan (src/keys.h, docs/superpowers/specs/2026-12-24-band-keys-design.md) ----------

const std::vector<std::string> PLANNED { "funk", "blues", "rock", "hardrock", "poppunk", "country", "reggae", "psych", "dreamy" };
bool isSoft(const std::string& style) { return std::find(SOFT.begin(), SOFT.end(), style) != SOFT.end(); }
std::map<KeyWay, double> sharesOf(const std::string& style, const std::string& instrument) {
    using W = KeyWay;
    if (style == "reggae") return { { instrument == "organ" ? W::bubble : W::skank, 1 } };
    if (style == "dreamy") return instrument == "epiano" ? std::map<W, double> { { W::hold, 0.5 }, { W::broken, 0.3 }, { W::figure, 0.2 } }
        : instrument == "organ" ? std::map<W, double> { { W::lie, 0.7 }, { W::stabs, 0.3 } } : std::map<W, double> { { W::broken, 0.6 }, { W::lie, 0.4 } };
    if (instrument == "epiano") return style == "funk" ? std::map<W, double> { { W::figure, 0.75 }, { W::hold, 0.25 } } : style == "blues" ? std::map<W, double> { { W::figure, 0.65 }, { W::hold, 0.1 }, { W::through, 0.25 } }
        : style == "poppunk" ? std::map<W, double> { { W::figure, 0.5 }, { W::through, 0.5 } } : style == "country" ? std::map<W, double> { { W::figure, 0.65 }, { W::hold, 0.15 }, { W::through, 0.2 } }
        : std::map<W, double> { { W::figure, 0.6 }, { W::hold, 0.15 }, { W::through, 0.25 } };
    if (instrument == "organ") { const double lies = style == "funk" || style == "psych" ? 0.4 : style == "poppunk" ? 0.8 : style == "country" ? 0.7 : 0.6; return { { W::lie, lies }, { W::stabs, 1 - lies } }; }
    return style == "funk" ? std::map<W, double> { { W::riff, 0.6 }, { W::chords, 0.4 } } : style == "blues" ? std::map<W, double> { { W::riff, 0.6 }, { W::lie, 0.4 } } : std::map<W, double> { { W::riff, 0.45 }, { W::broken, 0.55 } };
}
Json& withChords(Json& t, const std::vector<std::pair<const char*, const char*>>& chords, int at = 0) { // `at`: the beat a half-bar chord starts on, the next chord of the list; 0: none
    t["bars"] = Json::array();
    for (size_t i = 0; i < chords.size(); ++i) {
        t["bars"].push_back({ { "chord", chord(chords[i].first, chords[i].second) }, { "beats", 4 } });
        const auto& other = chords[(i + 1) % chords.size()];
        if (at) t["bars"].back()["change"] = { { "at", at }, { "chord", chord(other.first, other.second) } };
    }
    return t;
}
const std::vector<std::pair<const char*, const char*>> MIXED { { "A", "min7" }, { "D", "dom9" }, { "G", "maj" }, { "Bb", "maj7" }, { "E", "sus4" }, { "F#", "m7b5" }, { "C", "maj6" }, { "Eb", "min" } },
                                                       POWER { { "E", "power" }, { "G", "power" }, { "A", "power" }, { "C", "power" } };
const Json& chordOf(const Json& t, const Place& where, int step) {
    const Json& entry = entryOf(t, where);
    return entry.contains("change") && step >= 4 * entry.at("change").at("at").get<int>() ? entry.at("change").at("chord") : entry.at("chord");
}
std::set<int> classesAt(const Json& t, const Place& where, int step) {
    const Json& c = chordOf(t, where, step);
    std::set<int> out;
    for (const int m : chordTones({ c.at("root"), c.at("quality") }, 3)) out.insert(m % 12);
    return out;
}
void forKeys(const std::function<void(const std::string&, const std::string&, const Json&, const std::string&)>& body, double randomness = 0.5, const std::vector<int>& seeds = { 17, 42, 77, 101, 150, 203 }) {
    for (const std::string& style : PLANNED) for (const auto& [instrument, voice] : KEYS) for (const int seed : seeds)
        body(style, instrument, keysSong(style, seed, instrument, randomness), style + " " + std::to_string(seed) + ", " + instrument + ": ");
}
double loudOf(const KeysPlan& plan, bool soft) { // a strong strike's level: fewer tones louder, held ones softer, the lying synth of a quiet song most
    return plan.way == KeyWay::riff || plan.way == KeyWay::broken ? 1.17 : plan.way == KeyWay::hold ? 0.9 : soft && plan.way == KeyWay::lie && plan.instrument == "synth" ? 0.8 : 1;
}
std::vector<int> firstSeeds(int n) { std::vector<int> out; for (int k = 1; k <= n; ++k) out.push_back(k); return out; }

void keysPlanChecks() {
    // the share of each way; it follows from the variant, the style and the instrument alone
    std::map<std::pair<std::string, std::string>, std::map<KeyWay, int>> ways;
    forKeys([&](const std::string& style, const std::string& instrument, const Json& t, const std::string&) { ++ways[{ style, instrument }][keysPlanOf(t).way]; }, 0.5, firstSeeds(200));
    for (auto& [who, counted] : ways) {
        const auto shares = sharesOf(who.first, who.second);
        for (const auto& [way, n] : counted) {
            const auto share = shares.find(way);
            check(share != shares.end() && std::abs(n / 200.0 - share->second) <= 0.08, who.first + ", " + who.second + ": " + WAY_NAMES.at(way) + " in " + std::to_string(n) + " of 200 songs");
        }
        check(counted.size() == shares.size(), who.first + ", " + who.second + ": " + std::to_string(counted.size()) + " ways instead of " + std::to_string(shares.size()));
    }
    forKeys([](const std::string&, const std::string& instrument, const Json& t, const std::string& name) {
        const KeysPlan plan = keysPlanOf(t);
        check(plan.instrument == instrument && plan.way != KeyWay::none, name + "no way of its own");
        for (const auto& [field, value] : std::vector<std::pair<std::string, Json>> { { "bpm", 40 }, { "bpm", 200 }, { "complexity", 0 }, { "complexity", 1 }, { "fullness", 0 }, { "fullness", 1 } }) {
            Json u = t;
            u[field] = value;
            check(keysPlanOf(u).way == plan.way, name + field + " " + value.dump() + " changes the way");
        }
        Json u = t;
        formOf(u, { part("chorus", 8), part("verse", 8) });
        check(keysPlanOf(u).way == plan.way, name + "another form changes the way");
        u = t;
        u["layers"]["drums"] = u["layers"]["pad"] = false;
        check(keysPlanOf(u).way == plan.way, name + "a layer that is switched off changes the way");
    });
    check(keysPlanOf(keysSong("rock", 17, "guitar")).instrument.empty() && keysPlanOf(keysSong("rock", 17, "guitar")), "a guitar has a way of the keys, or its pad no plan");
    for (const char* variant : { "epiano", "wurli", "cp80" }) {
        Json t = keysSong("rock", 17, "epiano");
        const KeysPlan rhodes = keysPlanOf(t);
        t["voices"]["chords"] = { { "id", "sample" }, { "variant", variant } };
        const KeysPlan sampled = keysPlanOf(t);
        check(sampled.instrument == "epiano" && sampled.chords == rhodes.chords, std::string(variant) + " plays other notes than the rhodes");
    }

    // how many strikes a bar has, and how long they are
    std::map<std::pair<KeyWay, int>, std::pair<double, double>> mean; // rock's, by the knob for the complexity
    for (const int c : { 0, 1, 2 }) forKeys([&](const std::string& style, const std::string& instrument, Json t, const std::string& what) {
        if (style != "rock" && t.at("seed") > 40) return;
        t["complexity"] = c / 2.0;
        const std::string name = what + "complexity " + std::to_string(c) + "/2: ";
        const KeysPlan plan = keysPlanOf(t);
        const BandPlan band = planOf(t);
        const auto places = placesOf(t);
        const bool funk = style == "funk";
        bool counts = true, lengths = true, order = true;
        for (size_t i = 0; i < plan.chords.size(); ++i) {
            const BandBar& b = band.bars[i];
            const auto strokes = strokesOf(plan.chords[i]);
            const int n = static_cast<int>(strokes.size()), chorus = b.figure == 1;
            const auto between = [&](int low, int high) { return n >= (c == 2 ? high : low) && n <= (c == 0 ? low : high); };
            auto& [sum, bars] = mean[{ plan.way, c }];
            if (style == "rock" && n) { sum += n; ++bars; }
            for (const auto& [s, tones] : strokes) for (size_t k = 0; k < tones.size(); ++k) order = order && tones[k].place == static_cast<int>(k) && tones[k].count == static_cast<int>(tones.size()) && (!k || tones[k].midi > tones[k - 1].midi || plan.way == KeyWay::bubble);
            if (!plain(b)) continue;
            switch (plan.way) {
            case KeyWay::figure: counts = counts && (between(2 + chorus, 4 + chorus) || (n == 3 && b.shared.size() > 2)); break;
            case KeyWay::hold: counts = counts && n == 2 + chorus && strokes.count(0); break;
            case KeyWay::through: counts = counts && n == (chorus ? 8 : 4); break;
            case KeyWay::stabs: case KeyWay::chords: counts = counts && between(1 + chorus, 3) && std::none_of(strokes.begin(), strokes.end(), [](const auto& s) { return s.first % 4 == 0; }); break;
            case KeyWay::broken: counts = counts && n == (chorus ? 7 : 6) && strokes.count(0); break;
            case KeyWay::riff:
                if (places[i].bar % 2 == 0 && places[i].bar + 1 < places[i].bars && plain(band.bars[i + 1])) {
                    const auto next = strokesOf(plan.chords[i + 1]);
                    const int two = n + static_cast<int>(next.size()), low = chorus ? 8 : 6;
                    counts = counts && two >= (c == 2 ? low + 2 : low) && two <= (c == 0 ? low : low + 2);
                }
                break;
            case KeyWay::skank: counts = counts && keysOf(strokes) == b.chords; break;
            case KeyWay::bubble: { std::vector<int> all; for (int s = 1; s < 16; ++s) if (s % 2 || s % 4 == 2) all.push_back(s); counts = counts && keysOf(strokes) == all; break; }
            default: break;
            }
            for (auto it = strokes.begin(); it != strokes.end(); ++it) {
                const int s = it->first, next = std::next(it) == strokes.end() ? 16 : std::next(it)->first;
                const double len = it->second[0].until - s, level = it->second[0].level;
                const double loud = loudOf(plan, isSoft(style));
                const bool shared = level == loud;
                const auto upTo = [&](double most) { return len == std::min<double>(most, next - s); };
                bool right = true;
                switch (plan.way) {
                case KeyWay::figure: right = upTo(funk ? 1.5 : shared ? 4 : 2); break;
                case KeyWay::hold: right = len == next - s && shared == (s == 0); break;
                case KeyWay::through: right = std::abs(len - (next - s - 0.4)) < 1e-9 && shared == (s == 4 || s == 12); break;
                case KeyWay::stabs: case KeyWay::chords: right = upTo(shared ? 2 : 1.5); break;
                case KeyWay::riff: right = upTo(funk ? 2 : 4); break;
                case KeyWay::broken:
                    if (isSoft(style) && instrument != "epiano") right = upTo(16);
                    else if (instrument == "epiano") { // the pedal: until the tone comes again, or to the bar's end
                        int again = 16;
                        for (const auto& [later, others] : strokes) if (later > s && later < again && others[0].midi == it->second[0].midi) again = later;
                        right = it->second[0].until == again;
                    } else right = upTo(2);
                    break;
                case KeyWay::skank: case KeyWay::bubble: right = len == 0.5; break;
                default: break;
                }
                lengths = lengths && right && (level == loud || level == loud * BAND_SOFT || (plan.way == KeyWay::bubble && s % 2 && level == 0.5));
                if (plan.way == KeyWay::figure || plan.way == KeyWay::stabs || plan.way == KeyWay::chords) lengths = lengths && (!shared || has(b.shared, s));
            }
        }
        check(counts, name + WAY_NAMES.at(plan.way) + " has another number of strikes");
        check(lengths, name + WAY_NAMES.at(plan.way) + " has other lengths or levels");
        check(order, name + "the tones of a strike are out of order");
    }, 0.5, firstSeeds(200));
    for (const auto& [who, expected] : std::map<std::pair<KeyWay, int>, double> { { { KeyWay::figure, 0 }, 2.6 }, { { KeyWay::figure, 1 }, 3.6 }, { { KeyWay::figure, 2 }, 4.5 }, { { KeyWay::stabs, 0 }, 1.6 }, { { KeyWay::stabs, 1 }, 2.4 }, { { KeyWay::stabs, 2 }, 3.1 } }) {
        const double now = mean[who].first / std::max(1.0, mean[who].second);
        std::printf("keys plan: rock, %s, complexity %d/2: %.1f strikes a bar\n", WAY_NAMES.at(who.first).c_str(), who.second, now);
        check(std::abs(now - expected) <= 0.4, "rock's " + WAY_NAMES.at(who.first) + " has " + std::to_string(now) + " strikes a bar");
    }

    // lying: struck where the chord changes, every two bars and in the bar before a chorus; in the verse only what is new
    int lying = 0;
    for (const int at : { 0, 2 }) forKeys([&](const std::string&, const std::string&, Json t, const std::string& what) {
        withChords(t, { { "A", "min7" }, { "A", "min7" }, { "F", "maj7" }, { "D", "min7" }, { "G", "maj" }, { "C", "maj" } }, at);
        const KeysPlan plan = keysPlanOf(t);
        if (plan.way != KeyWay::lie) return;
        ++lying;
        const std::string name = what + (at ? "half-bar chords: " : "");
        const BandPlan band = planOf(t);
        const auto places = placesOf(t);
        std::map<int, int> sounds; // tone, until (in steps of the song)
        double strikes = 0;
        bool length = true, fresh = true, belongs = true, whole = true, inside = true, covered = true;
        for (size_t i = 0; i < plan.chords.size(); ++i) {
            const auto strokes = strokesOf(plan.chords[i]);
            const BandBar& b = band.bars[i];
            const int from = static_cast<int>(i) * 16, end = from + (places[i].bars - places[i].bar) * 16;
            const bool rests = b.end == "pause" && b.pause == "chords";
            strikes += static_cast<double>(strokes.size());
            const auto count = [&] { int now = 0; for (const auto& [m, until] : sounds) now += until > from; covered = covered && now == (rests ? 0 : 3); };
            if (strokes.empty() || strokes.begin()->first) count();
            for (const auto& [s, tones] : strokes) {
                const bool again = s == 0 && (places[i].bar % 2 == 0 || (i + 1 < places.size() && places[i].kind != "chorus" && places[i + 1].kind == "chorus")); // the organ's lead into a chorus
                std::set<int> held;
                for (const auto& [m, until] : sounds) if (until > from + s) held.insert(m);
                for (const KeyNote& n : tones) {
                    length = length && n.until - n.step <= 32 && n.until > n.step;
                    fresh = fresh && (again || b.figure == 1 || !sounds.count(n.midi) || sounds.at(n.midi) < from + s); // not struck again while it belongs to both chords
                    inside = inside && from + n.until <= end && !(b.end == "stop" && from + n.until > from + 12);
                    sounds[n.midi] = from + static_cast<int>(n.until);
                    held.insert(n.midi);
                }
                if (again) whole = whole && tones.size() == 3;
                for (const int m : held) belongs = belongs && classesAt(t, places[i], s).count(m % 12);
                if (!s) count();
            }
        }
        check(length, name + "a tone lies longer than two bars, or not at all");
        check(fresh, name + "a common tone is struck again");
        check(belongs, name + "a tone lies on that the new chord has not");
        check(whole, name + "the chord is not struck whole every two bars");
        check(inside, name + "a tone lies over the end of its part or over the stop");
        check(covered, name + "the chord does not sound, or sounds in a pause");
        check(strikes / static_cast<double>(plan.chords.size()) <= (at ? 2 : 1), name + std::to_string(strikes / static_cast<double>(plan.chords.size())) + " strikes a bar");
    });
    check(lying >= 20, "only " + std::to_string(lying) + " songs lay");

    // single tones: a ladder of four chord tones, the synth's and the e-piano's
    for (const auto& list : { MIXED, POWER }) forKeys([&](const std::string& style, const std::string& instrument, Json t, const std::string& name) {
        withChords(t, list);
        const KeysPlan plan = keysPlanOf(t);
        if (plan.way != KeyWay::riff && plan.way != KeyWay::broken) return;
        const bool power = std::string(list[0].second) == "power", funkRiff = style == "funk" && plan.way == KeyWay::riff;
        const auto places = placesOf(t);
        const BandPlan band = planOf(t);
        bool ladder = true, gap = true, moves = true;
        for (size_t i = 0; i < plan.chords.size(); ++i) {
            std::set<int> classes = classesAt(t, places[i], 0), used;
            const Json& c = entryOf(t, places[i]).at("chord");
            if (funkRiff && (c.at("quality") == "maj" || c.at("quality") == "min")) classes.insert((pc(c.at("root")) + 10) % 12);
            std::vector<int> rungs;
            for (int m = power || instrument == "epiano" ? 52 : 57; rungs.size() < 4; ++m) if (classes.count(m % 12)) rungs.push_back(m);
            std::vector<double> on;
            for (const KeyNote& n : plan.chords[i]) { ladder = ladder && has(rungs, n.midi); used.insert(n.midi); on.push_back(n.step); }
            if (plan.way == KeyWay::broken && plain(band.bars[i])) moves = moves && used.size() >= 3;
            if (plan.way == KeyWay::riff && plain(band.bars[i]) && !on.empty()) {
                double widest = on[0] + 16 - on.back();
                for (size_t k = 1; k < on.size(); ++k) widest = std::max(widest, on[k] - on[k - 1]);
                gap = gap && widest >= 4;
            }
        }
        check(ladder, name + WAY_NAMES.at(plan.way) + " leaves the ladder of its chord");
        check(gap, name + "the riff leaves no gap");
        check(moves, name + "the broken chord has fewer than three tones");
    }, 0.5, firstSeeds(40));

    // every tone belongs to the chord that sounds, in the instrument's place; the knob for the fullness gives fewer or more of them
    std::map<std::string, std::array<double, 3>> tones;
    for (const auto& [list, at] : std::vector<std::pair<std::vector<std::pair<const char*, const char*>>, int>> { { MIXED, 0 }, { MIXED, 2 }, { MIXED, 1 }, { POWER, 2 } }) for (const int f : { 0, 1, 2 })
        forKeys([&](const std::string& style, const std::string& instrument, Json t, const std::string& what) {
            withChords(t, list, at)["fullness"] = f / 2.0;
            const std::string name = what + (at ? "half-bar chords, " : "") + std::string(list[0].second) + ", fullness " + std::to_string(f) + "/2: ";
            const KeysPlan plan = keysPlanOf(t);
            const auto places = placesOf(t);
            const bool single = plan.way == KeyWay::riff || plan.way == KeyWay::broken;
            const auto [low, high] = instrument == "epiano" ? (single ? std::pair { 52, 76 } : std::pair { 48, 69 }) : instrument == "organ" ? std::pair { 65, 79 } : single ? std::pair { 52, 76 } : style == "reggae" ? std::pair { 62, 76 } : std::pair { 57, 69 };
            bool belongs = true, placed = true, ends = true, rootless = true;
            double n = 0, struck = 0;
            for (size_t i = 0; i < plan.chords.size(); ++i) for (const auto& [s, all] : strokesOf(plan.chords[i])) {
                std::set<int> classes = classesAt(t, places[i], s);
                if (single && style == "funk") for (const Json* c : { &entryOf(t, places[i]).at("chord"), entryOf(t, places[i]).contains("change") ? &entryOf(t, places[i]).at("change").at("chord") : nullptr })
                    if (c && (c->at("quality") == "maj" || c->at("quality") == "min")) classes.insert((pc(c->at("root")) + 10) % 12);
                ++struck;
                n += static_cast<double>(all.size());
                if (style == "funk" && !single && f == 1 && classes.size() > 3) rootless = rootless && std::none_of(all.begin(), all.end(), [&](const KeyNote& k) { const Json& e = entryOf(t, places[i]); return k.midi % 12 == pc((at && s >= 4 * at ? e.at("change").at("chord") : e.at("chord")).at("root")); });
                for (const KeyNote& k : all) {
                    belongs = belongs && classes.count(k.midi % 12);
                    const bool left = plan.way == KeyWay::bubble && s % 2;
                    placed = placed && k.midi <= (left ? 68 : high) && k.midi >= (left ? 57 : low) - (f == 2 ? 12 : 0);
                    ends = ends && k.until > k.step && (!at || plan.way == KeyWay::lie || s >= 4 * at || k.until <= 4 * at);
                }
            }
            if (!single && !at) tones[instrument + (plan.way == KeyWay::lie ? " lying" : "")][static_cast<size_t>(f)] += n / std::max(1.0, struck);
            if (!single && std::string(list[0].second) != "power" && f == 1 && plan.way != KeyWay::lie && plan.way != KeyWay::bubble) check(n == struck * (style == "reggae" && instrument == "synth" ? 2 : 3), name + "not three tones a strike");
            if (single && f < 2) check(n == struck, name + "more than one tone at a time");
            check(rootless, name + "funk plays the root of a seventh chord");
            check(belongs, name + "a tone of another chord");
            check(placed, name + "a tone out of the instrument's place");
            check(ends, name + "a tone without length, or one that sounds into the next chord");
            // a half-bar chord is struck where it starts, but the skank and the bubble keep their places
            if (at && plan.way != KeyWay::skank && plan.way != KeyWay::bubble && plan.way != KeyWay::lie) {
                const BandPlan band = planOf(t);
                bool there = true;
                for (size_t i = 0; i < plan.chords.size(); ++i) if (!(band.bars[i].end == "pause" && band.bars[i].pause == "chords")) there = there && strokesOf(plan.chords[i]).count(4 * at) && strokesOf(plan.chords[i]).at(4 * at)[0].level == loudOf(plan, isSoft(style));
                check(there, name + "a half-bar chord is not struck where it starts");
            }
        });
    for (const auto& [who, n] : tones) check(n[0] < n[1] && n[1] < n[2], who + ": the knob for the fullness does not change the tones");

    // different players
    std::map<std::string, std::pair<double, double>> strikes, same; // sum, bars
    for (const std::string& style : PLANNED) for (int seed = 1; seed <= 200; ++seed) {
        std::map<std::string, KeysPlan> plans;
        for (const auto& [instrument, voice] : KEYS) plans[instrument] = keysPlanOf(keysSong(style, seed, instrument));
        const auto places = placesOf(songOf(style, seed));
        for (auto a = plans.begin(); a != plans.end(); ++a) {
            if (style != "reggae") for (auto b = std::next(a); b != plans.end(); ++b) for (size_t i = 0; i < places.size(); ++i) {
                std::set<int> sa, sb, all;
                std::set<std::pair<int, int>> ta, tb, tones2;
                for (const KeyNote& n : a->second.chords[i]) { sa.insert(n.step); ta.insert({ n.step, n.midi }); }
                for (const KeyNote& n : b->second.chords[i]) { sb.insert(n.step); tb.insert({ n.step, n.midi }); }
                if (sa.empty() || sb.empty()) continue;
                all = sa; all.insert(sb.begin(), sb.end());
                tones2 = ta; tones2.insert(tb.begin(), tb.end());
                auto& [ss, sn] = strikes[style];
                auto& [ts, tn] = same[style];
                ss += static_cast<double>(sa.size() + sb.size() - all.size()) / static_cast<double>(all.size()); ++sn;
                ts += static_cast<double>(ta.size() + tb.size() - tones2.size()) / static_cast<double>(tones2.size()); ++tn;
            }
        }
    }
    for (const auto& [style, s] : strikes) {
        std::printf("keys plan: %s: two keys share %.0f %% of the strikes and %.0f %% of the tones\n", style.c_str(), 100 * s.first / s.second, 100 * same[style].first / same[style].second);
        check(s.first / s.second <= 0.6 && same[style].first / same[style].second <= 0.3, style + ": two of the keys play the same");
    }
    // the pad beside them, with the styles' own chords
    std::pair<double, double> doubled { 0, 0 };
    for (const std::string& style : PLANNED) for (int variant = 1; variant <= 40; ++variant) {
        Json t = Json::parse(Played(style, variant).session.track());
        for (const auto& [instrument, voice] : KEYS) {
            t["voices"]["chords"] = voice;
            t["fullness"] = 0.5;
            const KeysPlan plan = keysPlanOf(t);
            std::set<int> before; // a lying tone may have begun in the bar before
            for (size_t i = 0; i < plan.pad.size(); ++i) {
                std::set<int> sounds = plan.way == KeyWay::lie ? before : std::set<int> {};
                before.clear();
                for (const KeyNote& n : plan.chords[i]) { sounds.insert(n.midi); if (n.until > 16) before.insert(n.midi); }
                for (const KeyNote& n : plan.pad[i]) { doubled.first += sounds.count(n.midi); ++doubled.second; }
            }
        }
    }
    std::printf("keys plan: the chords play %.0f %% of the pad's tones too\n", 100 * doubled.first / doubled.second);
    check(doubled.first / doubled.second <= 0.45, "the pad doubles the chords");

    // the pad: two tones that tell the chord, one where the chords lie; a wide pad adds an octave, above in the seven styles, below in psychedelic and dreamy, whose pad
    // carries the sound: with the octave above it had nothing below C4 and up to 5.7 dB more above 2 kHz
    for (const auto& list : { MIXED, POWER }) for (const int at : { 0, 2 }) forKeys([&](const std::string& style, const std::string& instrument, Json t, const std::string& name) {
        withChords(t, list, at);
        for (const bool wide : { false, true }) {
            t["tags"]["synths"] = Json::array();
            t["tags"]["padSound"] = Json::array();
            if (!wide && style == "dreamy") continue; // the mood alone makes the pad wide
            if (wide) t["tags"]["synths"] = { "widePad" };
            const KeysPlan plan = keysPlanOf(t);
            const BandPlan band = planOf(t);
            const auto places = placesOf(t);
            const size_t count = (plan.way == KeyWay::lie ? 1 : 2) + wide;
            const int low = instrument == "synth" ? 64 : 60;
            bool right = true, held = true;
            for (size_t i = 0; i < plan.pad.size(); ++i) {
                const bool plays = places[i].kind != "verse" && !(band.bars[i].end == "pause" && band.bars[i].pause == "pad");
                const auto strokes = strokesOf(plan.pad[i]);
                held = held && keysOf(strokes) == (!plays ? std::vector<int> {} : at ? std::vector<int> { 0, 4 * at } : std::vector<int> { 0 });
                for (const auto& [s, tones2] : strokes) {
                    right = right && tones2.size() == count;
                    for (size_t k = 0; k < tones2.size(); ++k) {
                        const int octave = !wide ? 0 : isSoft(style) ? (k == 0 ? -12 : 0) : k + 1 == tones2.size() ? 12 : 0;
                        right = right && classesAt(t, places[i], s).count(tones2[k].midi % 12) && tones2[k].midi - octave >= low && tones2[k].midi - octave <= low + 12
                            && (!octave || tones2[k].midi == tones2[octave > 0 ? k - 1 : 1].midi + octave);
                        held = held && tones2[k].until == (at && !s ? 4 * at : 16) && tones2[k].level == (plan.way == KeyWay::lie ? 1.55 : isSoft(style) ? 1.4 : 1.1);
                    }
                }
            }
            check(right, name + (wide ? "wide: " : "") + "the pad plays other tones than its two");
            check(held, name + (wide ? "wide: " : "") + "the pad does not hold its tones, or plays where it rests");
        }
    });

    // a part that returns: the same without the knob, with it an own strike moves, a shared one never
    forKeys([](const std::string& style, const std::string&, const Json& t, const std::string& name) {
        const KeysPlan plan = keysPlanOf(t);
        const BandPlan band = planOf(t);
        const int one = style == "blues" ? 0 : 4, two = 24;
        bool same = true;
        for (int k = 0; k < 8; ++k) if (plain(band.bars[one + k]) && plain(band.bars[two + k])) same = same && keysOf(strokesOf(plan.chords[one + k])) == keysOf(strokesOf(plan.chords[two + k]));
        check(same, name + "a returning part plays other strikes where nothing may change");
    }, 0);
    int moved = 0, songs = 0;
    forKeys([&](const std::string& style, const std::string&, const Json& t, const std::string& name) {
        const KeysPlan plan = keysPlanOf(t);
        const bool may = plan.way == KeyWay::figure || plan.way == KeyWay::stabs || plan.way == KeyWay::chords;
        const BandPlan band = planOf(t);
        const int one = style == "blues" ? 0 : 4, two = 24;
        bool same = true, kept = true;
        for (int k = 0; k < 8; ++k) if (plain(band.bars[one + k]) && plain(band.bars[two + k])) {
            const auto a = strokesOf(plan.chords[one + k]), b = strokesOf(plan.chords[two + k]);
            same = same && keysOf(a) == keysOf(b);
            for (const auto& [s, tones2] : a) if (tones2[0].level == 1) kept = kept && b.count(s) && b.at(s)[0].level == 1;
            kept = kept && a.size() == b.size();
        }
        songs += may;
        moved += may && !same;
        check(may || same, name + WAY_NAMES.at(plan.way) + " changes when the part returns");
        check(kept, name + "a shared strike moves when the part returns, or the part gets thinner");
    }, 1, firstSeeds(40));
    std::printf("keys plan: %d of %d returning verses are others with the knob to the right\n", moved, songs);
    check(moved > songs / 3, "the knob for the randomness moves nothing");

    // a thinner part plays a strike less, a denser one one more; no bar goes silent
    forKeys([](const std::string& style, const std::string&, const Json& t, const std::string& name) {
        const int edited = style == "blues" ? 0 : 1, one = style == "blues" ? 0 : 4;
        const auto with = [&](double density) { Json u = t; u["form"]["sections"][edited]["density"] = density; return keysPlanOf(u); };
        const KeysPlan thin = with(-0.6), middle = with(0), dense = with(0.6);
        const BandPlan band = planOf(t);
        size_t n[3] {};
        bool silent = false;
        for (int k = 0; k < 3; ++k) {
            n[0] += strokesOf(thin.chords[one + k]).size(); n[1] += strokesOf(middle.chords[one + k]).size(); n[2] += strokesOf(dense.chords[one + k]).size();
            silent = silent || (thin.way != KeyWay::lie && thin.way != KeyWay::skank && thin.chords[one + k].empty() && band.bars[one + k].end != "pause");
        }
        const bool may = middle.way == KeyWay::figure || middle.way == KeyWay::stabs || middle.way == KeyWay::chords;
        check(may ? n[0] <= n[1] && n[1] < n[2] : n[0] == n[1] && n[1] == n[2], name + WAY_NAMES.at(middle.way) + ": " + std::to_string(n[0]) + ", " + std::to_string(n[1]) + ", " + std::to_string(n[2]) + " strikes by the density");
        check(!silent, name + "a thin part has a bar without a strike");
    });

    // who ends a phrase, the pauses, the turnaround
    int ended = 0, turns = 0, paused = 0, stopped = 0;
    forKeys([&](const std::string&, const std::string&, Json t, const std::string& name) {
        t["form"]["feel"]["pauses"] = 0.6;
        const KeysPlan plan = keysPlanOf(t);
        const BandPlan band = planOf(t);
        const KeyWay w = plan.way;
        bool right = true, rests = true, turn = true;
        for (size_t i = 0; i < plan.chords.size(); ++i) {
            const BandBar& b = band.bars[i];
            const std::vector<int> steps = keysOf(strokesOf(plan.chords[i]));
            std::vector<int> late, tail;
            for (const int s : steps) if (s >= 12) late.push_back(s);
            for (const int s : b.chords) if (s >= 12) tail.push_back(s);
            if (b.end == "pause" && b.pause == "chords") { ++paused; rests = rests && steps.empty(); continue; }
            if (b.end == "stop") { ++stopped; rests = rests && late.empty(); for (const KeyNote& n : plan.chords[i]) rests = rests && n.until <= 12; }
            if (b.end == "chords") {
                ++ended;
                if (w == KeyWay::skank || w == KeyWay::bubble) right = right && late.empty();
                if (w == KeyWay::stabs) tail.erase(tail.begin(), tail.end() - std::min<std::ptrdiff_t>(2, static_cast<std::ptrdiff_t>(tail.size())));
                if (w == KeyWay::figure || w == KeyWay::stabs || w == KeyWay::chords || w == KeyWay::riff) right = right && late == tail && !tail.empty();
            }
            if (b.turnaround && (w == KeyWay::figure || w == KeyWay::hold || w == KeyWay::through)) { ++turns; turn = turn && steps == b.chords; }
            if (b.turnaround && w == KeyWay::stabs) turn = turn && !has(steps, 0) && steps.size() + has(b.chords, 0) == b.chords.size();
        }
        check(right, name + WAY_NAMES.at(w) + " does not end the phrase as the band does");
        check(rests, name + "a strike or a tone where the chords rest");
        check(turn, name + "another turnaround than the band's");
    }, 0.5, firstSeeds(20));
    check(ended > 0 && turns > 0 && paused > 0 && stopped > 0, "a phrase's end was not met: " + std::to_string(ended) + ", " + std::to_string(turns) + ", " + std::to_string(paused) + ", " + std::to_string(stopped));

    // alone, in the preview of a progression, everybody but the skank and the bubble starts on the one
    forKeys([](const std::string&, const std::string&, Json t, const std::string& name) {
        t["layers"]["drums"] = t["layers"]["bass"] = false;
        t["form"]["feel"]["pauses"] = 0;
        const KeysPlan plan = keysPlanOf(t);
        if (plan.way == KeyWay::skank || plan.way == KeyWay::bubble || plan.way == KeyWay::lie) return;
        check(std::all_of(plan.chords.begin(), plan.chords.end(), [](const auto& bar) { return strokesOf(bar).count(0) > 0; }), name + WAY_NAMES.at(plan.way) + " alone does not start on the one");
        if (plan.way != KeyWay::riff) return;
        bool whole = true;
        for (const auto& bar : plan.chords) whole = whole && std::count_if(bar.begin(), bar.end(), [](const KeyNote& n) { return n.step == 0; }) >= 2;
        check(whole, name + "alone the riff lets no chord be heard");
    });

    // the gospel organ, with every drawbar pulled, plays the same an octave lower
    for (const std::string& style : PLANNED) for (const int seed : { 17, 42 }) {
        Json t = keysSong(style, seed, "organ");
        const KeysPlan jazz = keysPlanOf(t);
        t["voices"]["chords"]["variant"] = "gospel";
        const KeysPlan full = keysPlanOf(t);
        bool place = true, steps = full.way == jazz.way, below = true;
        for (size_t i = 0; i < full.chords.size(); ++i) {
            for (const KeyNote& n : full.chords[i]) place = place && n.midi <= 67 && n.midi >= 53 - 12;
            if (full.way != KeyWay::lie) steps = steps && keysOf(strokesOf(full.chords[i])) == keysOf(strokesOf(jazz.chords[i]));
            if (full.way == KeyWay::bubble) for (const KeysPlan* plan : { &jazz, &full }) for (const KeyNote& left : plan->chords[i]) if (left.level == LEFT_HAND_LEVEL)
                for (const KeyNote& right : plan->chords[i]) below = below && (right.level == LEFT_HAND_LEVEL || left.midi < right.midi);
        }
        check(place && steps, style + " " + std::to_string(seed) + ": the gospel organ screams, or plays something else");
        check(below, style + " " + std::to_string(seed) + ": the bubble's left hand is not below the right one");
    }

    // picked parts have no strikes, but the inversions to pick from
    forKeys([](const std::string& style, const std::string& instrument, Json t, const std::string& name) {
        withChords(t, MIXED, 2);
        t["form"]["sections"][0]["attack"] = isSoft(style) ? "mix" : "pick"; // there the keys break the chords of a picked part by their plan
        const KeysPlan plan = keysPlanOf(t);
        const auto places = placesOf(t);
        const auto [low, high] = instrument == "epiano" ? std::pair { 48, 69 } : instrument == "organ" ? std::pair { 65, 79 } : style == "reggae" ? std::pair { 62, 76 } : std::pair { 57, 69 };
        bool empty = true, shapes = plan.shapes.size() == places.size();
        for (size_t i = 0; i < places.size(); ++i) {
            if (places[i].part == 0) empty = empty && plan.chords[i].empty();
            for (const int half : { 0, 1 }) {
                const std::vector<int>& shape = plan.shapes[i][static_cast<size_t>(half)];
                shapes = shapes && shape.size() >= 2 && std::is_sorted(shape.begin(), shape.end()) && shape.front() >= low && shape.back() <= high;
                for (const int m : shape) shapes = shapes && classesAt(t, places[i], 8 * half).count(m % 12);
            }
        }
        check(empty, name + "a picked part has strikes");
        check(shapes, name + "no inversions in the instrument's place");
    });

    // without the field, without the band's plan, in other meters: nothing
    forKeys([](const std::string&, const std::string&, const Json& t, const std::string& name) {
        const auto none = [&](const std::function<void(Json&)>& change) { Json u = t; change(u); return !keysPlanOf(u); };
        check(static_cast<bool>(keysPlanOf(t)), name + "no plan");
        check(none([](Json& u) { u.erase("keys"); }), name + "a plan without the field");
        check(none([](Json& u) { u.erase("band"); }), name + "a plan without the band's");
        for (const auto& [beats, unit] : std::vector<std::pair<int, int>> { { 6, 8 }, { 3, 4 } })
            check(none([&](Json& u) { u["meter"] = { beats, unit }; const int pulses = unit == 8 ? beats / 3 : beats; for (Json& b : u["bars"]) b["beats"] = pulses; }), name + "a plan in " + std::to_string(beats));
    }, 0.5, { 17 });
}

// ---------- the keys and the pad play their plan ----------

Json keysFull(const std::string& style, int seed, const std::string& instrument) { // every kind of part, with a stop before the break
    Json t = keysSong(style, seed, instrument);
    formOf(t, { part("intro", 4), part("verse", 12), part("build", 4), part("chorus", 8), part("break", 4), part("verse", 12), part("bridge", 8), part("chorus", 8), part("outro", 4) });
    return t;
}
Json picked(Json t, const char* attack) { for (Json& p : t["form"]["sections"]) if (p["type"] == "verse" || p["type"] == "break") p["attack"] = attack; return t; }
std::vector<std::vector<btg::Event>> layerOf(const Events& events, const std::string& layer, size_t bars) {
    std::vector<std::vector<btg::Event>> out(bars);
    for (const btg::Event& e : events) if (e.type == btg::Event::Type::note && e.layer == layer) out[static_cast<size_t>(e.bar)].push_back(e);
    return out;
}
std::vector<std::vector<btg::Event>> layerOf(const Json& t, const std::string& layer) { return layerOf(eventsOf(t), layer, t.at("length").get<size_t>()); }
std::vector<std::string> linesOf(const Events& events, const std::function<bool(const btg::Event&)>& of) {
    std::vector<std::string> out;
    for (const btg::Event& e : events) if ((e.type == btg::Event::Type::note || e.type == btg::Event::Type::hit) && of(e))
        out.push_back(e.layer + e.name + std::to_string(e.midi) + "@" + std::to_string(e.t) + "+" + std::to_string(e.dur) + "v" + std::to_string(e.vel) + e.art);
    return out;
}
struct Grid { // where a step sounds, also in a swung song: read from what the band plays there
    double step, late[4] {}, bar;
    Grid(const Json& t, const Events& events) : step(15 / t.at("bpm").get<double>()), bar(16 * step) {
        std::vector<double> seen[4];
        for (const btg::Event& e : events) if (e.beat && (e.layer == "drums" || e.layer == "bass")) { const int s = stepOf(e); if (std::abs(*e.beat * 4 - s) < 0.01) seen[s % 4].push_back(e.t - e.bar * bar - s * step); }
        for (int k = 1; k < 4; ++k) late[k] = middle(seen[k]);
        if (seen[1].empty()) late[1] = late[3]; // both lie the same way beside the eighths
        if (seen[3].empty()) late[3] = late[1];
    }
    double at(int bars, double steps) const { // between two steps in proportion
        const auto on = [&](int s) { return s * step + late[s % 4]; };
        const int whole = static_cast<int>(steps);
        return bars * bar + on(whole) + (steps - whole) * (on(whole + 1) - on(whole));
    }
};
struct Form { bool last = false, stop = false, into = false; }; // the last bar of its part, before a stop, before a chorus
std::vector<Form> formAt(const std::vector<Place>& places) {
    std::vector<Form> out(places.size());
    for (size_t i = 0; i < places.size(); ++i) {
        out[i].last = places[i].bar + 1 == places[i].bars;
        out[i].stop = out[i].last && i + 1 < places.size() && places[i + 1].kind == "break";
        out[i].into = i + 1 < places.size() && places[i].kind != "chorus" && places[i + 1].kind == "chorus";
    }
    return out;
}

void keysPlayChecks() {
    std::map<std::string, int> seen; // what the songs below really have: a check of nothing checks nothing
    // the notes are the plan's
    forKeys([&](const std::string&, const std::string& instrument, const Json& song, const std::string& what) {
        for (const double ornaments : { 0.0, 0.5, 1.0 }) {
            Json t = keysFull(what.substr(0, what.find(' ')), song.at("seed"), instrument);
            t["ornaments"] = ornaments;
            const std::string name = what + "ornaments " + std::to_string(ornaments).substr(0, 3) + ": ";
            const KeysPlan plan = keysPlanOf(t);
            const Events events = eventsOf(t);
            const Grid grid(t, events);
            const auto places = placesOf(t);
            const auto form = formAt(places);
            for (const std::string layer : { "chords", "pad" }) {
                const auto& planned = layer == "pad" ? plan.pad : plan.chords;
                const auto played = layerOf(events, layer, places.size());
                bool same = true, lengths = true, one = true, strums = true, quiet = true, swells = true, pads = true;
                for (size_t i = 0; i < places.size(); ++i) {
                    std::map<std::pair<int, int>, const KeyNote*> want;
                    for (const KeyNote& n : planned[i]) if (!form[i].stop || n.step < 12) want[{ n.step, n.midi }] = &n;
                    std::map<int, std::set<double>> levels;
                    size_t found = 0;
                    for (const btg::Event& e : played[i]) {
                        if (e.art == "crush") { ++seen["crush"]; continue; }
                        const auto note = want.find({ stepOf(e), e.midi });
                        if (note == want.end()) { same = false; continue; }
                        ++found;
                        const KeyNote& n = *note->second;
                        const double end = grid.at(static_cast<int>(i), n.until), is = e.t + e.dur;
                        lengths = lengths && is <= end + 0.06 && (is >= end - 0.06 || form[i].stop);
                        if (layer == "pad") { if (places[i].kind == "chorus") pads = pads && std::abs(e.vel / (0.6 * n.level) - 1) < 0.07; swells = swells && (e.art == "swell") == (ornaments > 0 && places[i].bar == 0 && n.step == 0); continue; }
                        levels[n.step].insert(e.vel);
                        strums = strums && e.strum && *e.strum == std::pair { n.place, n.count };
                        if (instrument == "organ") quiet = quiet && (e.art == "dead") == (plan.way == KeyWay::bubble && n.step % 2 == 1);
                        seen[WAY_NAMES.at(plan.way)]++;
                        seen["over"] += n.until > 16;
                    }
                    same = same && found == want.size();
                    if (ornaments == 0) for (const auto& [step, vels] : levels) one = one && vels.size() == 1;
                }
                check(same, name + layer + " plays other notes than the plan's");
                check(lengths, name + layer + " has notes of another length than the plan's");
                check(one, name + "a strike with several levels");
                check(strums, name + "a tone without its place in the strike");
                check(quiet, name + "the bubble's left hand is not marked as the quiet one, or another tone is");
                check(pads, name + "the pad is not as loud as planned");
                check(swells, name + "the pad does not swell where a part starts, and only there");
            }
        }
    });
    for (const auto& [way, count] : WAY_NAMES) if (way != KeyWay::none) check(seen[count] > 0, "no song plays " + count);
    check(seen["crush"] > 0 && seen["over"] > 0, "no grace note, or no tone over a bar line");

    // nobody else changes
    for (const std::string& style : PLANNED) for (const int seed : { 17, 42, 101 }) {
        const std::string name = style + " " + std::to_string(seed) + ": ";
        std::vector<std::string> band;
        for (const std::string instrument : { "guitar", "epiano", "organ", "synth" }) {
            Json t = keysFull(style, seed, instrument);
            t["layers"]["percussion"] = t["layers"]["lead"] = true;
            t["jobs"]["lead"] = "melody";
            Json before = t;
            before.erase("keys");
            const auto others = [&](const btg::Event& e) { return e.layer != "pad" && (e.layer != "chords" || instrument == "guitar"); };
            const Events now = eventsOf(t);
            check(linesOf(now, others) == linesOf(eventsOf(before), others), name + "with " + instrument + " others change with the field");
            const auto rhythm = linesOf(now, [](const btg::Event& e) { return e.layer == "drums" || e.layer == "bass"; });
            if (band.empty()) band = rhythm;
            check(band == rhythm, name + "with " + instrument + " drums or bass play something else");
        }
    }

    // a half-bar chord comes where it starts, and nothing of the old one that is not its own sounds on; over a bar line neither
    forKeys([&](const std::string& style, const std::string& instrument, const Json& song, const std::string& what) {
        for (const int at : { 1, 2, 3 }) {
            Json t = keysFull(style, song.at("seed"), instrument);
            withChords(t, MIXED, at);
            const std::string name = what + "a chord on beat " + std::to_string(at + 1) + ": ";
            const KeysPlan plan = keysPlanOf(t);
            const BandPlan band = planOf(t);
            const auto places = placesOf(t);
            const auto form = formAt(places);
            const Events events = eventsOf(t);
            const Grid grid(t, events);
            for (const std::string layer : { "chords", "pad" }) {
                const auto played = layerOf(events, layer, places.size());
                bool foreign = false, comes = true;
                for (size_t i = 0; i < places.size(); ++i) {
                    for (const btg::Event& e : played[i]) for (size_t j = i; j < std::min(places.size(), i + 3); ++j) for (const int step : { 0, 4 * at }) {
                        const double change = grid.at(static_cast<int>(j), step);
                        if (e.art == "crush" || change < e.t + 0.03 || e.t + e.dur < change + 0.06) continue;
                        auto classes = classesAt(t, places[j], step);
                        foreign = foreign || !classes.count(e.midi % 12);
                    }
                    const bool rests = played[i].empty() || (band.bars[i].end == "pause" && band.bars[i].pause == layer), stops = (band.bars[i].end == "stop" || form[i].stop) && at == 3;
                    if (rests || stops || (layer == "chords" && (plan.way == KeyWay::skank || plan.way == KeyWay::bubble))) continue;
                    comes = comes && std::any_of(played[i].begin(), played[i].end(), [&](const btg::Event& e) { return stepOf(e) == 4 * at; });
                    ++seen["changes"];
                }
                check(!foreign, name + layer + " holds a tone into a chord it does not belong to");
                check(comes, name + layer + " does not strike the chord where it starts");
            }
        }
    }, 0.5, { 17, 42, 77 });
    check(seen["changes"] > 1000, "hardly a change to check");

    // a tone that lies over a bar line ends where the chords rest, at a stop and with its part
    for (const std::string& style : PLANNED) if (style != "reggae") for (const std::string instrument : { "organ", "synth" }) for (const int seed : firstSeeds(20)) {
        Json t = keysFull(style, seed, instrument);
        t["form"]["feel"]["pauses"] = 1;
        const KeysPlan plan = keysPlanOf(t);
        if (plan.way != KeyWay::lie) continue;
        const std::string name = style + " " + std::to_string(seed) + ", " + instrument + ": ";
        const BandPlan band = planOf(t);
        const auto places = placesOf(t);
        const auto form = formAt(places);
        const Events events = eventsOf(t);
        const Grid grid(t, events);
        const auto played = layerOf(events, "chords", places.size());
        const auto rests = [&](size_t i) { return band.bars[i].end == "pause" && band.bars[i].pause == "chords"; };
        bool ends = true, anew = true;
        for (size_t i = 0; i < places.size(); ++i) {
            if (places[i].bar % 2 == 0 && !rests(i)) anew = anew && std::any_of(played[i].begin(), played[i].end(), [](const btg::Event& e) { return stepOf(e) == 0; });
            for (const btg::Event& e : played[i]) {
                const double end = e.t + e.dur;
                size_t j = i; // the bar it ends in
                while (j + 1 < places.size() && end > grid.at(static_cast<int>(j) + 1, 0) + 0.03) ++j;
                ends = ends && places[j].part == places[i].part && !(j > i && rests(j)) && end <= grid.at(static_cast<int>(j) + 1, 0) + 0.03;
                if (band.bars[j].end == "stop") { ends = ends && end <= grid.at(static_cast<int>(j), 12) + 0.03; ++seen["stops"]; }
                if (form[j].stop) { ends = ends && end <= grid.at(static_cast<int>(j), 8) + 0.03; ++seen["silences"]; } // pauses 1: two beats
                seen["lies over"] += j > i;
                seen["before a rest"] += j + 1 < places.size() && places[j + 1].part == places[j].part && rests(j + 1);
            }
        }
        check(ends, name + "a lying tone sounds into a rest, a stop or the next part");
        check(anew, name + "after a jump into the song the chords are silent for more than two bars");
    }
    for (const char* what : { "stops", "silences", "lies over", "before a rest" }) check(seen[what] > 0, std::string("lying: no ") + what);

    // picked parts: the same steps as before, in the instrument's place
    forKeys([&](const std::string& style, const std::string& instrument, const Json& song, const std::string& what) {
        for (const std::string attack : { "pick", "mix", "arpeggio" }) {
            if (isSoft(style) && attack != "mix") continue; // softPlayChecks
            Json t = keysFull(style, song.at("seed"), instrument);
            withChords(t, MIXED, 2);
            t["ornaments"] = 0;
            if (attack == "arpeggio") t["tags"]["synths"].push_back("arpeggio");
            else t = picked(t, attack.c_str());
            Json before = t;
            before.erase("keys");
            const KeysPlan plan = keysPlanOf(t);
            if (!plan) { ++seen["without a plan"]; continue; }
            const auto places = placesOf(t);
            const auto now = layerOf(t, "chords"), then = layerOf(before, "chords");
            const int high = instrument == "epiano" ? 69 : instrument == "organ" ? 79 : style == "reggae" ? 76 : 69;
            bool steps = true, tones = true, whole = true;
            for (size_t i = 0; i < places.size(); ++i) {
                if (attack != "arpeggio" && places[i].kind != "verse" && places[i].kind != "break") continue;
                std::set<int> a, b;
                std::map<int, std::vector<int>> strikes;
                for (const btg::Event& e : now[i]) { a.insert(stepOf(e)); strikes[stepOf(e)].push_back(e.midi); }
                for (const btg::Event& e : then[i]) b.insert(stepOf(e));
                steps = steps && a == b;
                for (auto& [s, list] : strikes) {
                    const std::vector<int>& shape = plan.shapes[i][s >= 8];
                    std::vector<int> allowed = shape;
                    if (shape.size() > 3 || shape.empty()) { tones = false; continue; }
                    if (shape[0] + 12 <= high) allowed.push_back(shape[0] + 12);
                    std::sort(list.begin(), list.end());
                    tones = tones && within(list, allowed);
                    if (attack == "mix" && (s == 0 || s == 8)) whole = whole && list == shape;
                    else tones = tones && list.size() == 1;
                    ++seen[attack];
                }
            }
            check(steps, what + attack + ": other steps than without the field");
            check(tones, what + attack + ": tones that are not the inversion's in the instrument's place");
            check(whole, what + attack + ": the one of a mixed bar is not the whole inversion");
        }
    });
    for (const char* attack : { "pick", "mix", "arpeggio" }) check(seen[attack] > 0, std::string("no part with ") + attack);

    // the ends of the knobs
    forKeys([](const std::string& style, const std::string& instrument, const Json& song, const std::string& what) {
        for (int ends = 0; ends < 16; ++ends) {
            Json t = keysFull(style, song.at("seed"), instrument);
            withChords(t, ends % 3 ? MIXED : POWER, ends % 3 == 2 ? 2 : 0);
            t["fullness"] = ends & 1;
            t["complexity"] = (ends >> 1) & 1;
            t["ornaments"] = (ends >> 2) & 1;
            t["bpm"] = ends & 8 ? 200 : 40;
            t["loose"] = 1;
            const KeysPlan plan = keysPlanOf(t);
            const auto places = placesOf(t);
            const auto form = formAt(places);
            bool sounds = true, strikes = true;
            for (const std::string layer : { "chords", "pad" }) {
                const auto played = layerOf(t, layer);
                for (size_t i = 0; i < places.size(); ++i) {
                    std::set<int> steps;
                    for (const btg::Event& e : played[i]) { if (e.art != "crush") sounds = sounds && e.dur >= 0.02 && e.vel > 0 && e.midi >= (ends & 1 ? 40 : 48) && e.midi <= 88; steps.insert(stepOf(e)); }
                    for (const KeyNote& n : (layer == "pad" ? plan.pad : plan.chords)[i]) strikes = strikes && (steps.count(n.step) || (form[i].stop && n.step >= 12));
                }
            }
            check(sounds, what + "knobs " + std::to_string(ends) + ": a tone without a length, or far out of place");
            check(strikes, what + "knobs " + std::to_string(ends) + ": a strike without a tone");
        }
    }, 0.5, { 17, 77 });

    // the swell pedal opens over a phrase while the organ lies
    for (const std::string& style : PLANNED) for (const int seed : firstSeeds(12)) {
        Json t = keysFull(style, seed, "organ"), before = t;
        before.erase("keys");
        const KeysPlan plan = keysPlanOf(t);
        const auto places = placesOf(t);
        const auto form = formAt(places);
        const auto now = layerOf(t, "chords"), then = layerOf(before, "chords");
        std::map<std::pair<int, int>, double> part; // the pedal of a part's bar without the field
        bool right = true;
        for (size_t i = 0; i < places.size(); ++i) for (const btg::Event& e : now[i]) {
            if (then[i].empty()) continue;
            const double level = then[i].front().swell.value_or(0), more = plan.way == KeyWay::lie && !form[i].into && places[i].kind != "chorus" ? places[i].bar % 4 - 3 : 0;
            right = right && std::abs(e.swell.value_or(0) - level - more) < 1e-6;
            seen["pedal"] += more < 0;
        }
        check(right, style + " " + std::to_string(seed) + ": the swell pedal does not follow the phrase");
        // into a chorus: the speaker turns fast and the pedal glides over the bar to where the chorus stands
        const BandPlan band = planOf(t);
        bool sounds = true, fast = true, glides = true, stays = true;
        for (size_t i = 0; i + 1 < places.size(); ++i) {
            if (!form[i].into || (band.bars[i].end == "pause" && band.bars[i].pause == "chords")) continue;
            ++seen["into a chorus"];
            sounds = sounds && std::any_of(now[i].begin(), now[i].end(), [&](const btg::Event& e) { return plan.way != KeyWay::lie || stepOf(e) == 0; });
            const bool opens = std::any_of(then[i].begin(), then[i].end(), [](const btg::Event& e) { return e.art == "swell"; });
            const double end = 240 / t.at("bpm").get<double>() * static_cast<double>(i + 1);
            for (const btg::Event& e : now[i]) {
                fast = fast && e.leslie == 1;
                if (opens) { ++seen["glides"]; glides = glides && std::abs(e.t + e.artTime.value_or(0) - end) < 0.06; }
                for (const btg::Event& next : now[i + 1]) stays = stays && std::abs(next.swell.value_or(0) - e.swell.value_or(0)) < 1e-6;
            }
        }
        const std::string name = style + " " + std::to_string(seed) + ", " + WAY_NAMES.at(plan.way) + ": before a chorus ";
        check(sounds, name + "the organ strikes nothing: neither the speaker nor the pedal can move");
        check(fast, name + "the speaker does not turn fast");
        check(glides, name + "the pedal jumps");
        check(stays, name + "the pedal opens and falls back on the chorus's one");
    }
    check(seen["pedal"] > 0 && seen["into a chorus"] > 50 && seen["glides"] > 50, "no pedal to check");
}

void keysSessionChecks() {
    std::map<std::string, int> changed;
    const auto voice = [](const std::string& instrument) { return Json { { "action", "setVoice" }, { "layer", "chords" }, { "id", KEYS.at(instrument).at("id") }, { "variant", KEYS.at(instrument).at("variant") } }; };
    for (const std::string& style : PLANNED) for (const int variant : { 6, 17, 101 }) {
        Played song(style, variant);
        const auto rhythm = [&] { return linesOf(btg::buildSong(song.session.track()).events, [](const btg::Event& e) { return e.layer == "drums" || e.layer == "bass"; }); };
        const auto follows = [&](const Json& action, const std::string& what) {
            const KeysPlan plan = btg::keysOf(song.session.track());
            const std::string lanes = btg::laneKey(song.session.track());
            const auto change = song.act(action);
            const KeysPlan now = btg::keysOf(song.session.track());
            const bool other = now.instrument != plan.instrument || now.chords != plan.chords || now.pad != plan.pad || now.shapes != plan.shapes;
            check(!other || change.events || change.restart, song.name + action.dump() + " changes the keys, the engine is not told");
            check(!other || btg::laneKey(song.session.track()) != lanes, song.name + action.dump() + " changes the keys, the lanes are not");
            changed[what] += other;
        };
        for (const std::string instrument : { "organ", "synth", "epiano" }) {
            const auto before = rhythm();
            follows(voice(instrument), "voice");
            check(btg::keysOf(song.session.track()).instrument == instrument, song.name + instrument + " has no plan of its own");
            check(rhythm() == before, song.name + "with " + instrument + " drums or bass play something else");
            for (const char* knob : { "fullness", "complexity" }) for (const int value : { 0, 100, 50 }) follows({ { "action", "setRhythmKnob" }, { "knob", knob }, { "value", value } }, knob);
            for (int k = 0; k < 2; ++k) follows({ { "action", "toggleTag" }, { "category", "synths" }, { "tag", "widePad" } }, "wide pad");
            for (int k = 0; k < 2; ++k) follows({ { "action", "toggleTag" }, { "category", "synths" }, { "tag", "arpeggio" } }, "arpeggio");
            for (const int part : { 0, 1, 2 }) {
                song.act({ { "action", "selectPart" }, { "index", part } });
                for (const int value : { -100, 100, 0 }) follows({ { "action", "editPart" }, { "field", "density" }, { "value", value } }, "density");
                for (const char* attack : { "pick", "mix", "strum" }) follows({ { "action", "editPart" }, { "field", "attack" }, { "value", attack } }, "attack");
            }
        }
        for (int k = 0; k < 2; ++k) follows({ { "action", "toggleAllVoices" } }, "all voices");
        // the preview of the progression without the band starts on the one
        for (const std::string instrument : { "organ", "epiano", "synth" }) {
            song.act(voice(instrument));
            const KeysPlan plan = btg::keysOf(song.session.track());
            if (plan.way == KeyWay::skank || plan.way == KeyWay::bubble) continue;
            const Events events = btg::buildSong(song.session.previewTrack(R"({"kind":"progression","band":false})")).events;
            check(std::any_of(events.begin(), events.end(), [](const btg::Event& e) { return e.layer == "chords" && e.type == btg::Event::Type::note && e.bar == 0 && stepOf(e) == 0; }), song.name + instrument + ": the preview does not start on the one");
            check(std::none_of(events.begin(), events.end(), [](const btg::Event& e) { return e.type == btg::Event::Type::note && e.layer != "chords"; }), song.name + "the preview without the band plays more than the chords");
            const bool split = Json::parse(song.session.track()).at("bars").at(0).contains("change"); // then the place needs its half
            const Events single = btg::buildSong(song.session.previewTrack(split ? R"({"kind":"chord","at":0,"half":0})" : R"({"kind":"chord","at":0})")).events; // one strike of the whole chord, held to the bar's end
            size_t tones = 0;
            bool one = true;
            for (const btg::Event& e : single) if (e.type == btg::Event::Type::note) { ++tones; one = one && stepOf(e) == 0 && e.dur > 0.8; }
            check(one && tones >= 2, song.name + instrument + ": a single chord's preview is not one held strike");
        }
    }
    for (const char* what : { "voice", "fullness", "complexity", "wide pad", "arpeggio", "density", "attack", "all voices" }) check(changed[what] > 0, std::string(what) + " changes nothing: this check checks nothing");
    int late = 0;
    for (int variant = 1; variant <= 40; ++variant) for (const std::string instrument : { "organ", "epiano" }) {
        Played song("country", variant);
        song.act(voice(instrument));
        const Events events = btg::buildSong(song.session.previewTrack(R"({"kind":"progression","band":false})")).events;
        late += std::none_of(events.begin(), events.end(), [](const btg::Event& e) { return e.layer == "chords" && e.type == btg::Event::Type::note && e.bar == 0 && stepOf(e) == 0; });
    }
    check(late == 0, "country's preview starts late in " + std::to_string(late) + " of 80 songs");
}

// ---------- psychedelic and dreamy ----------

const std::map<std::string, std::map<BandWay, double>> SOFT_WAYS { { "psych", { { BandWay::onward, 0.4 }, { BandWay::circling, 0.35 }, { BandWay::pulsing, 0.25 } } },
                                                                   { "dreamy", { { BandWay::halfTime, 0.5 }, { BandWay::calmBeat, 0.3 }, { BandWay::floating, 0.2 } } } };
std::vector<int> picksOf(const BandBar& b) { std::vector<int> out; for (const auto& [step, tone] : b.picks) if (out.empty() || out.back() != step) out.push_back(step); return out; }
std::vector<int> struckOf(const BandBar& b) { return b.picks.empty() ? b.chords : picksOf(b); }
double alikeOf(const std::vector<std::vector<double>>& songs) { // how alike two songs are: the median correlation of their mean bars
    std::vector<double> all;
    for (size_t a = 0; a < songs.size(); ++a) for (size_t b = a + 1; b < songs.size(); ++b) {
        double ma = 0, mb = 0, ab = 0, aa = 0, bb = 0;
        for (int s = 0; s < 16; ++s) { ma += songs[a][s] / 16; mb += songs[b][s] / 16; }
        for (int s = 0; s < 16; ++s) { ab += (songs[a][s] - ma) * (songs[b][s] - mb); aa += (songs[a][s] - ma) * (songs[a][s] - ma); bb += (songs[b][s] - mb) * (songs[b][s] - mb); }
        all.push_back(ab / std::sqrt(aa * bb));
    }
    std::nth_element(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(all.size() / 2), all.end());
    return all[all.size() / 2];
}
Json guitarSong(const std::string& style, int seed) { Json t = songOf(style, seed); t["voices"]["chords"] = { { "id", "sample" }, { "variant", "twelve" } }; return t; }

void softPlanChecks() {
    using enum BandWay;
    // which songs have a plan
    for (const std::string& style : SOFT) {
        const auto wayWith = [&](const std::function<void(Json&)>& change) { Json t = songOf(style, 17); change(t); const BandPlan plan = planOf(t); return plan ? plan.bars[0].way : none; };
        const auto softWith = [&](const std::function<void(Json&)>& change) { return wayWith(change) >= onward; };
        check(softWith([](Json&) {}), style + " has no plan");
        for (const int band : { 0, 1, 2, 3 }) check(!softWith([&](Json& t) { if (band) t["band"] = band; else t.erase("band"); }), style + " has its plan with the field at " + std::to_string(band));
        for (const char* tag : { "funky", "swing" }) check(!softWith([&](Json& t) { t["tags"]["rhythm"] = Json::array({ tag }); }), style + " has its plan with the tag " + tag);
        for (const auto& [beats, unit] : { std::pair(3, 4), std::pair(6, 8) }) check(!planOf([&] { Json t = songOf(style, 17); t["meter"] = { beats, unit }; for (Json& b : t["bars"]) b["beats"] = unit == 8 ? 2 : 3; return t; }()), style + " has a plan in " + std::to_string(beats));
        check(wayWith([](Json& t) { t["tags"]["mood"] = Json::array({ "psychedelic", "dreamy" }); }) >= halfTime, style + ": dreamy does not go before psychedelic");
        check(softWith([](Json& t) { t["tags"]["chordSound"] = Json::array({ "ringing" }); t["tags"]["rhythm"] = Json::array({ "syncopated" }); }), style + " is another style by its sounds");
    }
    for (const std::string& style : SOFT) if (!planOf(songOf(style, 17))) return; // nothing more to look at
    // the ways have their shares, and a song keeps its own
    for (const std::string& style : SOFT) {
        std::map<BandWay, int> count;
        for (int seed = 1; seed <= 200; ++seed) {
            Json t = songOf(style, seed);
            const BandWay way = planOf(t).bars[0].way;
            ++count[way];
            if (seed > 20) continue;
            bool same = true;
            for (const double knob : { 0.0, 1.0 }) { Json u = t; u["complexity"] = knob; same = same && planOf(u).bars[0].way == way; }
            for (const double bpm : { 40.0, 200.0 }) { Json u = t; u["bpm"] = bpm; same = same && planOf(u).bars[0].way == way; }
            check(same, style + " " + std::to_string(seed) + ": another way to play than its variant's");
        }
        for (const auto& [way, share] : SOFT_WAYS.at(style)) check(std::abs(count[way] / 200.0 - share) <= 0.08, style + ": way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 200 variants");
    }
    // the tables, bar by bar where nobody ends a phrase
    std::map<std::string, int> seen;
    for (const std::string& style : SOFT) for (const double knob : { 0.0, 0.5, 1.0 }) for (int seed = 1; seed <= 200; ++seed) for (const bool arpeggio : { true, false }) {
        Json t = guitarSong(style, seed);
        t["complexity"] = knob;
        formOf(t, { part("verse", 3), part("chorus", 3), part("bridge", 3) }, 0.5, 0);
        t["tags"]["synths"] = arpeggio ? Json::array({ "arpeggio" }) : Json::array();
        const std::string name = style + " " + std::to_string(seed) + ", " + std::to_string(knob) + (arpeggio ? ", arpeggio: " : ": ");
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        const std::vector<int> &home = plan.bars[0].kick;
        bool kick = true, snare = true, cymbals = true, bass = true, chords = true, meet = true, even = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const bool chorus = i >= 3 && i < 6, first = i % 3 == 0 && i > 0;
            const std::vector<int> played = stepsOf(b.bass), struck = struckOf(b);
            const std::string degrees = degreesOf(b.bass);
            const size_t size = struck.size();
            const auto oneMore = [&](const std::vector<int>& list, const std::vector<int>& others) { return list.size() == 2 && list[0] == 0 && has(others, list[1]); };
            const bool halfTimes = way == halfTime || (way == floating && chorus);
            switch (way) {
            case onward: kick = kick && b.kick == home && (home == std::vector<int> { 0, 6, 8 } || home == std::vector<int> { 0, 8, 14 }); break;
            case circling: kick = kick && b.kick == std::vector<int> { 0, 6, 8 }; break;
            case pulsing: kick = kick && b.kick == QUARTERS; break;
            case calmBeat: kick = kick && within({ 0, 8 }, b.kick) && b.kick.size() <= (b.half ? 3 : 2); seen["late kick"] += b.kick.size() == 3; break;
            default: kick = kick && (halfTimes ? oneMore(b.kick, { 6, 10, 14, 3, 7, 11, 15 }) : b.kick == std::vector<int> { 0 }); seen["second kick"] += halfTimes; seen["odd second kick"] += halfTimes && b.kick[1] % 2;
            }
            snare = snare && b.snare == (halfTimes ? std::vector<int> { 8 } : way == floating ? std::vector<int> {} : std::vector<int> { 4, 12 }) && b.ghosts.empty();
            const std::string cymbal = style == "dreamy" ? (way == floating && !chorus ? "ride" : "hat") : chorus ? plan.bars[3].cymbal : "hat";
            const std::vector<int> time = (way == floating && !chorus) || cymbal == "hatHalf" ? QUARTERS : EIGHTHS;
            cymbals = cymbals && b.cymbal == cymbal && plus(b.cymbals, first ? std::vector<int> { 0 } : std::vector<int> {}) == time && (style == "dreamy" || !chorus || cymbal == "ride" || cymbal == "hatHalf");
            if (chorus && style == "psych") ++seen[cymbal];
            switch (way) {
            case onward: bass = bass && played.size() >= 6 && played.size() <= 7 && played == stepsOf(plan.bars[0].bass) && within(b.kick, played) && degrees.find_first_not_of("r ") == std::string::npos; break;
            case pulsing: bass = bass && played == EIGHTHS && degrees == "r o r o r o r o"; break;
            case circling: bass = bass && within(b.kick, played) && played.size() >= 4 + static_cast<size_t>(knob) + chorus && played.size() <= 4 + static_cast<size_t>(std::ceil(knob)) + chorus && b.bass[0].degree == "r"
                               && within(stepsOf(plan.bars[b.half].bass), stepsOf(plan.bars[3 + b.half].bass)); break;
            case calmBeat: bass = bass && played == b.kick; break;
            default: bass = bass && played[0] == 0 && played.size() <= (way == floating ? 1u : 2u) && (played.size() < 2 || played[1] == 8 || played[1] == b.kick[1]); seen["one tone"] += way == halfTime && played.size() == 1; seen["half time bars"] += way == halfTime;
            }
            for (size_t n = 0; n < b.bass.size(); ++n) bass = bass && std::abs(b.bass[n].len - (way == onward || way == pulsing ? 0.85 : 0.95) * ((n + 1 < b.bass.size() ? played[n + 1] : 16) - played[n])) < 1e-9;
            const bool table = way == pulsing || (way == onward ? !chorus : chorus), picks = style == "psych" ? arpeggio && table : arpeggio || !plan.bars[0].picks.empty();
            chords = chords && b.picks.empty() != picks && (picks ? b.chords.empty() : !b.chords.empty()) && has(struck, 0) && b.muted.empty() && b.low.empty() && has(b.strong, 0);
            if (picks) {
                chords = chords && size >= (style == "psych" ? 6 : 5) && size <= 7 && within(struck, EIGHTHS);
                for (const auto& [step, tone] : b.picks) chords = chords && tone >= 0 && tone <= 3;
                if (i % 3 == 1) chords = chords && b.picks == plan.bars[i - 1].picks; // the gaps are the figure's
            } else if (way == circling && !chorus) chords = chords && size <= (b.half ? 2u : 1u);
            else if (style == "psych") chords = chords && size >= 4 + 2 * static_cast<size_t>(knob) && size <= 4 + 2 * static_cast<size_t>(std::ceil(knob));
            else { chords = chords && size >= 1 + static_cast<size_t>(knob) + chorus && size <= 1 + static_cast<size_t>(std::ceil(knob)) + chorus; }
            meet = meet && b.shared == meetOf(b.kick, played);
            for (const std::vector<int>* steps : std::initializer_list<const std::vector<int>*> { &b.kick, &played, &struck, &b.strong, &b.cymbals }) even = even && std::is_sorted(steps->begin(), steps->end()) && (style == "dreamy" || within(*steps, EIGHTHS));
        }
        if (style == "dreamy" && !arpeggio && knob == 0.5) { ++seen["guitars"]; seen["picked guitars"] += !plan.bars[0].picks.empty(); }
        check(kick, name + "another kick than its way's");
        check(snare, name + "another snare than its way's");
        check(cymbals, name + "other cymbals than its way's");
        check(bass, name + "another bass than its way's");
        check(chords, name + "the guitar plays another table");
        check(meet, name + "the shared hits are not those of kick and bass");
        check(even, name + "a strike out of order, or a sixteenth in psychedelic");
    }
    const auto share = [&](const char* what, const char* of, double low, double high) { const double x = static_cast<double>(seen[what]) / seen[of]; check(x >= low && x <= high, std::string(what) + " in " + std::to_string(x) + " of " + of); };
    share("odd second kick", "second kick", 0.4, 0.6);
    share("picked guitars", "guitars", 0.42, 0.58);
    share("ride", "hatHalf", 0.75, 1.35);
    share("one tone", "half time bars", 0.15, 0.35);
    check(seen["late kick"] > 0, "no late kick in the calm beat");
    // a half-bar chord comes where it starts, on a gap of the picks and beside a late kick too; no cymbal faster than six a second
    for (const std::string& style : SOFT) for (int seed = 1; seed <= 60; ++seed) for (const bool arpeggio : { true, false }) {
        Json t = guitarSong(style, seed);
        t["tags"]["synths"] = arpeggio ? Json::array({ "arpeggio" }) : Json::array();
        withChords(t, MIXED, 2);
        const std::string name = style + " " + std::to_string(seed) + ": ";
        bool there = true, clear = true;
        const BandPlan plan = planOf(t);
        check(static_cast<bool>(plan), name + "no plan with half-bar chords: this check checks nothing");
        for (const BandBar& b : plan.bars) {
            if (b.end == "pause" || b.end == "stop") continue;
            const auto tone = std::find_if(b.bass.begin(), b.bass.end(), [](const BassStep& s) { return s.step == 8; });
            const auto pick = std::find_if(b.picks.begin(), b.picks.end(), [](const auto& p) { return p.first == 8; });
            there = there && tone != b.bass.end() && tone->degree == "r" && (b.picks.empty() ? has(b.chords, 8) : pick != b.picks.end() && pick->second == 0) && has(b.strong, 8);
            clear = clear && !has(stepsOf(b.bass), 7);
        }
        check(there, name + "a half-bar chord does not come where it starts");
        check(clear, name + "the bass strikes the old chord a sixteenth before the new one");
        for (const double bpm : { 40.0, 180.0, 181.0, 200.0 }) { Json u = t; u["bpm"] = bpm; bool slow = true; for (const BandBar& b : planOf(u).bars) slow = slow && static_cast<double>(b.cymbals.size()) * bpm / 240 <= 6; check(slow, name + "more than six cymbals a second at " + std::to_string(bpm)); }
    }
    // without a form the song is one long verse: it still has a backbeat, and with the tag it picks
    for (const std::string& style : SOFT) for (int seed = 1; seed <= 60; ++seed) {
        Json t = guitarSong(style, seed);
        t.erase("form");
        t["length"] = 32;
        t["tags"]["synths"] = { "arpeggio" };
        const std::string name = style + " " + std::to_string(seed) + " without a form: ";
        const BandPlan plan = planOf(t);
        check(static_cast<bool>(plan), name + "no plan");
        check(std::all_of(plan.bars.begin(), plan.bars.end(), [](const BandBar& b) { return !b.snare.empty(); }), name + "a bar without a snare");
        check(std::none_of(plan.bars.begin(), plan.bars.end(), [](const BandBar& b) { return b.picks.empty(); }), name + "the tag picks nothing");
    }
    // the part's own attack goes before the way, the tag decides the rest; drums and bass play the same whatever plays the chords
    for (const std::string& style : SOFT) for (const int seed : VARIANTS) {
        const std::string name = style + " " + std::to_string(seed) + ": ";
        for (const char* attack : { "pick", "mix", "strum" }) for (const bool arpeggio : { true, false }) {
            Json t = guitarSong(style, seed);
            t["tags"]["synths"] = arpeggio ? Json::array({ "arpeggio" }) : Json::array();
            for (Json& p : t["form"]["sections"]) p["attack"] = attack;
            bool right = true;
            for (const BandBar& b : planOf(t).bars) right = right && b.picks.empty() == (attack == std::string("strum")) && b.chords.empty() != b.picks.empty();
            check(right, name + "the attack " + attack + " is not what the part plays");
        }
        for (const bool arpeggio : { true, false }) for (const auto& [instrument, voice] : KEYS) {
            Json t = guitarSong(style, seed);
            t["tags"]["synths"] = arpeggio ? Json::array({ "arpeggio" }) : Json::array();
            const BandPlan guitar = planOf(t);
            t["voices"]["chords"] = voice;
            const BandPlan plan = planOf(t);
            bool same = plan.bars.size() == guitar.bars.size();
            for (size_t i = 0; same && i < plan.bars.size(); ++i) { const BandBar &a = plan.bars[i], &b = guitar.bars[i]; same = a.kick == b.kick && a.snare == b.snare && a.cymbals == b.cymbals && a.cymbal == b.cymbal && degreesOf(a.bass) == degreesOf(b.bass) && stepsOf(a.bass) == stepsOf(b.bass) && a.end == b.end && a.fillBeats == b.fillBeats; }
            check(same, name + "drums or bass play something else with " + instrument);
        }
        // a thin part and a dense one, the ends of the knobs: no bar of the chords is empty
        for (const double x : { -1.0, 1.0 }) for (const double knob : { 0.0, 1.0 }) {
            Json t = guitarSong(style, seed);
            t["complexity"] = knob;
            t["form"]["feel"]["randomness"] = knob;
            t["tags"]["synths"] = Json::array();
            for (Json& p : t["form"]["sections"]) p["density"] = x;
            bool sounds = true;
            for (const BandBar& b : planOf(t).bars) sounds = sounds && !struckOf(b).empty() && !b.bass.empty();
            check(sounds, name + "an empty bar at density " + std::to_string(x));
        }
    }
    // two songs differ, a song repeats itself
    for (const std::string& style : SOFT) {
        std::vector<std::vector<double>> songs[3];
        int same = 0, bars = 0, ends[4] {};
        for (int seed = 1; seed <= 200; ++seed) {
            const BandPlan plan = planOf(guitarSong(style, seed));
            for (auto& list : songs) list.emplace_back(16, 0.0);
            for (size_t i = 0; i < plan.bars.size(); ++i) {
                const BandBar& b = plan.bars[i];
                for (const int s : b.kick) songs[0].back()[s] += 1;
                for (const int s : stepsOf(b.bass)) songs[1].back()[s] += 1;
                for (const int s : struckOf(b)) songs[2].back()[s] += 1;
                if (i >= 2) { ++bars; same += b.kick == plan.bars[i - 2].kick; }
                ends[0] += b.end == "drums"; ends[1] += b.end == "bass"; ends[2] += b.end == "chords"; ends[3] += b.end == "pause";
            }
        }
        const double alike[] = { alikeOf(songs[0]), alikeOf(songs[1]), alikeOf(songs[2]) }, repeats = static_cast<double>(same) / bars;
        std::printf("soft plan: %s: two songs alike: kick %.2f, bass %.2f, guitar %.2f; the kick of the bar before last %.0f %%; phrases ended by drums %d, bass %d, chords %d, a pause %d\n",
                    style.c_str(), alike[0], alike[1], alike[2], 100 * repeats, ends[0], ends[1], ends[2], ends[3]);
        check(alike[0] <= 0.75 && alike[1] <= 0.8 && alike[2] <= (style == "psych" ? 0.8 : 0.75), style + ": two songs are too alike");
        check(repeats >= 0.6, style + ": the kick does not repeat");
        check(style == "psych" ? ends[1] > 0 && ends[2] > 0 : ends[1] + ends[2] == 0, style + ": the wrong players end a phrase");
    }
    // the tag and the tempo that switch the plan are in planKey
    for (const auto& [a, b] : { std::pair("psychedelic", "dreamy"), std::pair("psychedelic", "bright"), std::pair("dreamy", "bright") }) {
        Json x = songOf("psych", 17), y = x;
        x["tags"]["mood"] = Json::array({ a });
        y["tags"]["mood"] = Json::array({ b });
        check(planKey(x) != planKey(y), std::string("planKey does not see ") + a + " and " + b);
    }
}

// guitar and keys pick and strum by the plan, whatever says that a part is picked: its own attack before the tag, the tag before the way
void softPlayChecks() {
    std::map<std::string, int> seen;
    for (const std::string& style : SOFT) for (const int seed : VARIANTS) for (const std::string instrument : { "guitar", "epiano", "organ", "synth" })
        for (const std::string attack : { "", "strum", "pick", "mix" }) for (const bool arpeggio : { false, true }) for (const int at : { 0, 2, 3 }) {
            Json t = keysFull(style, seed, instrument);
            if (instrument == "guitar") t["voices"]["chords"] = { { "id", "sample" }, { "variant", "twelve" } };
            withChords(t, at == 3 ? POWER : MIXED, at == 3 ? 0 : at);
            t["tags"]["synths"] = arpeggio ? Json::array({ "arpeggio" }) : Json::array();
            if (!attack.empty()) for (Json& p : t["form"]["sections"]) p["attack"] = attack;
            const std::string name = style + " " + std::to_string(seed) + ", " + instrument + (attack.empty() ? "" : ", " + attack) + (arpeggio ? ", arpeggio" : "") + (at == 3 ? ", power chords" : at ? ", half-bar chords" : "") + ": ";
            const BandPlan band = planOf(t);
            const KeysPlan plan = keysPlanOf(t);
            const auto places = placesOf(t);
            const auto form = formAt(places);
            const Events events = eventsOf(t);
            const Grid grid(t, events);
            const auto played = layerOf(events, "chords", places.size());
            const int change = at == 2 ? 8 : -1, low = instrument == "epiano" ? 52 : instrument == "organ" ? (at == 3 ? 53 : 65) : instrument == "synth" ? (at == 3 ? 52 : 57) : 40, high = instrument == "guitar" ? 88 : low + 24;
            bool where = true, single = true, own = true, belongs = true, rings = true, placed = true, clean = true, broken = true;
            for (size_t i = 0; i < places.size(); ++i) {
                const BandBar& b = band.bars[i];
                const bool picks = !b.picks.empty();
                if ((b.end == "pause" && b.pause == "chords") || form[i].stop) { if (!form[i].stop) where = where && played[i].empty(); continue; }
                std::map<int, std::vector<const btg::Event*>> strokes;
                for (const btg::Event& e : played[i]) strokes[stepOf(e)].push_back(&e);
                const std::vector<int> steps = keysOf(strokes);
                if (instrument != "guitar" && picks && attack != "mix") { // the keys break the chord in an order of their own
                    broken = broken && has(steps, 0) && within(steps, EIGHTHS) && steps.size() >= 6 && (change < 0 || has(steps, change)) && keysOf(strokesOf(plan.chords[i])) == steps;
                    std::set<int> tones;
                    for (const btg::Event& e : played[i]) tones.insert(e.midi);
                    broken = broken && tones.size() >= (change < 0 ? 3u : 2u);
                } else if (instrument == "guitar" || picks) where = where && steps == struckOf(b);
                else own = own && (plan.way == KeyWay::lie || keysOf(strokesOf(plan.chords[i])) == steps);
                for (auto it = strokes.begin(); it != strokes.end(); ++it) {
                    const auto& [s, tones] = *it;
                    const bool whole = attack == "mix" && (s == 0 || s == change);
                    const double next = std::next(it) == strokes.end() ? 16 : std::next(it)->first, chord = change > s ? change : 16;
                    if (picks) { single = single && (whole ? tones.size() >= 2 : tones.size() == 1); ++seen[whole ? "whole" : "picked " + instrument]; }
                    else if (instrument == "guitar" && at != 3) { const std::string kind = b.stressed(s) ? "strong" : "light"; ++seen[kind]; seen[kind + " whole"] += tones.size() > 3; }
                    const auto classes = classesAt(t, places[i], s);
                    for (const btg::Event* e : tones) {
                        belongs = belongs && classes.count(e->midi % 12);
                        placed = placed && (!picks || whole || attack == "mix" || (e->midi >= low && e->midi <= high));
                        clean = clean && e->art != "chuck" && e->art != "palmMute";
                        const double end = e->t + e->dur;
                        if (!picks || whole) { if (instrument == "guitar" && !picks) rings = rings && end >= grid.at(static_cast<int>(i), std::min(next, chord)) - 0.06 && end <= grid.at(static_cast<int>(i), chord) + 0.06; continue; }
                        double again = chord; // the e-piano's pedal
                        const bool pedal = instrument == "epiano"; // in a mixed part by its own rules, as before
                        if (pedal && attack != "mix") { for (const auto& [later, others] : strokes) if (later > s && others[0]->midi == e->midi) again = std::min<double>(again, later); }
                        else if (!pedal && instrument != "guitar") again = std::min(next, chord);
                        rings = rings && end <= grid.at(static_cast<int>(i), again) + 0.06 && end >= grid.at(static_cast<int>(i), instrument == "guitar" || attack == "mix" ? std::min(next, chord) : again) - 0.06;
                    }
                }
            }
            check(where, name + "the chords strike somewhere else than the plan says");
            check(own, name + "a struck part of the keys is not their own");
            check(broken, name + "a picked part of the keys is no broken chord in eighths");
            check(single, name + "a picked part strikes more than one tone at a time, or a mixed one no chord on its one");
            check(belongs, name + "a tone of another chord");
            check(rings, name + "a tone ends early, or sounds into the next chord");
            check(placed, name + "a picked tone out of the instrument's place");
            check(clean, name + "a muted stroke in a part that rings");
        }
    // a part set to strike strikes chords, also where the keys' own way is one of single tones
    for (const std::string& style : SOFT) for (int seed = 1; seed <= 40; ++seed) for (const auto& [instrument, voice] : KEYS) {
        Json t = keysFull(style, seed, instrument);
        for (Json& p : t["form"]["sections"]) p["attack"] = "strum";
        bool chords = true;
        for (const std::vector<KeyNote>& bar : keysPlanOf(t).chords) {
            const auto strokes = strokesOf(bar);
            chords = chords && std::count_if(strokes.begin(), strokes.end(), [](const auto& s) { return s.second.size() == 1; }) <= 2; // a lying chord moves on by one tone, a light strike may have one
        }
        check(chords, style + " " + std::to_string(seed) + ", " + instrument + ": the attack strum breaks the chords");
    }
    for (const char* what : { "whole", "picked guitar", "picked epiano", "picked organ", "picked synth", "strong", "light" }) check(seen[what] > 100, std::string("hardly a stroke: ") + what);
    const double strong = static_cast<double>(seen["strong whole"]) / seen["strong"], light = static_cast<double>(seen["light whole"]) / seen["light"];
    std::printf("soft play: the guitar takes the whole chord in %.0f %% of the strong strokes and %.0f %% of the others\n", 100 * strong, 100 * light);
    check(strong >= 0.75 && light >= 0.25 && light <= 0.6, "the guitar's strokes are not whole and high ones as planned");
}

void softSessionChecks() {
    std::map<std::string, int> changed;
    for (const std::string& style : SOFT) for (const int variant : { 6, 17, 42, 101 }) {
        Played song(style, variant);
        const BandPlan first = btg::bandOf(song.session.track());
        check(first && first.bars[0].soft(), song.name + "the style plays without its plan");
        for (const auto& [category, tag] : { std::pair("mood", "psychedelic"), std::pair("mood", "dreamy"), std::pair("rhythm", "funky"), std::pair("rhythm", "swing"), std::pair("synths", "arpeggio") })
            for (const char* way : { "there", "back" }) changed[std::string(tag) + way] += song.follows({ { "action", "toggleTag" }, { "category", category }, { "tag", tag } }, false);
        for (const int bpm : { 179, 181, 100 }) changed["tempo" + std::to_string(bpm)] += song.follows({ { "action", "setTempo" }, { "bpm", bpm }, { "from", "play" } }, true);
        if (variant != 17 && variant != 42) continue;
        // the knob for the fullness is there where a part is struck, and only there it does something
        for (const char* voice : { "guitar", "epiano", "organ", "synth" }) {
            const Json v = std::string(voice) == "guitar" ? Json { { "id", "sample" }, { "variant", "twelve" } } : KEYS.at(voice);
            song.act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", v.at("id") }, { "variant", v.at("variant") } });
            for (int k = 0; k < 2; ++k) {
                song.act({ { "action", "toggleTag" }, { "category", "synths" }, { "tag", "arpeggio" } });
                for (const char* attack : { "auto", "pick", "mix", "strum" }) {
                    const size_t parts = Json::parse(song.session.track()).at("form").at("sections").size();
                    for (size_t p = 0; p < parts; ++p) {
                        const Json edit { { "action", "editPart" }, { "field", "attack" }, { "value", *attack == 'a' ? Json() : Json(attack) } };
                        song.act({ { "action", "selectPart" }, { "index", p } });
                        if (p == 1 && variant == 17) changed["attack"] += song.follows(edit, false); else song.act(edit);
                    }
                    const bool uses = Json::parse(song.session.derived()).at("usesFullness") == true;
                    const auto with = [&](int value) { song.act({ { "action", "setRhythmKnob" }, { "knob", "fullness" }, { "value", value } }); return song.notes(false); };
                    const bool matters = with(0) != with(100);
                    with(50);
                    check(uses == matters, song.name + voice + ", " + attack + (uses ? ": the knob for the fullness does nothing" : ": the knob for the fullness is off, but would do something"));
                    ++changed[uses ? "fullness" : "no fullness"];
                }
            }
        }
    }
    for (const char* what : { "psychedelicthere", "dreamythere", "funkythere", "swingthere", "arpeggiothere", "tempo181", "attack", "fullness", "no fullness" }) check(changed[what] > 0, std::string(what) + " changes nothing: this check checks nothing");
}

} // namespace

// ---------- funk in four ways, blues in five ----------

const std::map<std::string, std::map<BandWay, double>> OWN_WAYS { { "funk", { { BandWay::syncopated, 0.35 }, { BandWay::busy, 0.25 }, { BandWay::discoFunk, 0.25 }, { BandWay::sparse, 0.15 } } },
    { "blues", { { BandWay::shuffle, 0.3 }, { BandWay::walking, 0.15 }, { BandWay::twelve, 0.15 }, { BandWay::bluesRiff, 0.25 }, { BandWay::boogie, 0.15 } } } };
const std::vector<int> TRIPLETS { 0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14 };
bool swings(BandWay way) { return way == BandWay::shuffle || way == BandWay::walking || way == BandWay::twelve; }
std::vector<int> guitarOf(const BandBar& b) { std::vector<int> out = struckOf(b); for (const BassStep& s : b.line) if (!has(out, s.step)) out.push_back(s.step); std::sort(out.begin(), out.end()); return out; }
int restOf(const std::vector<int>& steps) { int most = 0; for (size_t k = 0; k < steps.size(); ++k) most = std::max(most, (k + 1 < steps.size() ? steps[k + 1] : 16) - steps[k]); return most; }
bool even(const std::vector<int>& steps) { return std::all_of(steps.begin(), steps.end(), [](int s) { return s % 2 == 0; }); }

void wayPlanChecks() {
    using enum BandWay;
    for (const char* style : { "funk", "blues" }) {
        if (!planOf(waySong(style, 17)).bars[0].hasWay()) { check(false, std::string(style) + " has no way of its own by the rules 5"); return; }
        for (const int band : { 1, 2, 3, 4 }) { Json t = songOf(style, 17); t["band"] = band; check(!planOf(t).bars[0].hasWay(), std::string(style) + " has a way of its own by the rules " + std::to_string(band)); }
    }
    // the ways have their shares, funk's three guitars too, and a song keeps its own at every tempo and with every knob
    for (const auto& [style, ways] : OWN_WAYS) {
        std::map<BandWay, int> count;
        int lines = 0, scratches = 0;
        for (int seed = 1; seed <= 200; ++seed) {
            const Json t = waySong(style, seed);
            const BandPlan plan = planOf(t);
            const BandWay way = plan.bars[0].way;
            ++count[way];
            check(plan.swung == swings(way) && std::all_of(plan.bars.begin(), plan.bars.end(), [&](const BandBar& b) { return b.way == way; }), style + " " + std::to_string(seed) + ": the bars play in several ways");
            const BandBar& verse = *std::find_if(plan.bars.begin(), plan.bars.end(), [](const BandBar& b) { return plain(b); });
            lines += !verse.line.empty();
            scratches += verse.line.empty() && verse.chords.size() >= 6;
            if (seed > 20) continue;
            bool same = true;
            for (const double bpm : { 60.0, 100.0, 121.0, 181.0 }) {
                Json u = t; u["bpm"] = bpm;
                const BandPlan other = planOf(u);
                for (size_t i = 0; i < other.bars.size(); ++i) same = same && other.bars[i].way == way && other.bars[i].kick == plan.bars[i].kick && stepsOf(other.bars[i].bass) == stepsOf(plan.bars[i].bass);
            }
            for (const double knob : { 0.0, 1.0 }) { Json u = t; u["complexity"] = knob; same = same && planOf(u).bars[0].way == way; }
            check(same, style + " " + std::to_string(seed) + ": another way or figure at another tempo or complexity");
        }
        for (const auto& [way, share] : ways) check(std::abs(count[way] / 200.0 - share) <= 0.08, style + ": way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 200 variants");
        if (style == "funk") check(std::abs(lines / 200.0 - 0.3) <= 0.08 && std::abs(scratches / 200.0 - 0.35) <= 0.08, "funk: " + std::to_string(lines) + " guitars with single tones, " + std::to_string(scratches) + " that scratch, of 200");
    }
    // the tags swing and straight choose among the blues' ways; with both swing counts
    for (const auto& [tags, swung] : { std::pair(Json::array({ "swing" }), true), std::pair(Json::array({ "straight" }), false), std::pair(Json::array({ "swing", "straight" }), true) }) {
        std::set<BandWay> seen;
        bool fits = true;
        for (int seed = 1; seed <= 100; ++seed) {
            Json t = waySong("blues", seed);
            t["tags"]["rhythm"] = tags;
            const BandPlan plan = planOf(t);
            seen.insert(plan.bars[0].way);
            fits = fits && plan.swung == swung && swings(plan.bars[0].way) == swung;
        }
        check(fits && seen.size() == (swung ? 3u : 2u), "blues with " + tags.dump() + ": " + std::to_string(seen.size()) + " ways, or one that swings against the tag");
    }
    // the tables, bar by bar where nobody ends a phrase
    for (const auto& [style, ways] : OWN_WAYS) for (const double knob : { 0.0, 0.5, 1.0 }) for (int seed = 1; seed <= 120; ++seed) {
        Json t = waySong(style, seed);
        t["complexity"] = knob;
        t["bpm"] = 100;
        const std::string name = style + " " + std::to_string(seed) + ", " + std::to_string(knob) + ": ";
        const BandPlan plan = planOf(t);
        const std::vector<Place> places = placesOf(t);
        const BandWay way = plan.bars[0].way;
        bool kick = true, bass = true, meet = true, guitar = true, cymbals = true, strong = true, alone = true, line = true, straight = true, turn = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const bool chorus = places[i].kind == "chorus";
            const std::vector<int> played = stepsOf(b.bass), hand = guitarOf(b);
            const std::string degrees = degreesOf(b.bass);
            const size_t n = b.kick.size();
            alone = alone && !hand.empty() && (b.line.empty() || b.chords.empty() || (b.end == "chords" && b.chords[0] >= 12)) && (b.picks.empty() || (b.line.empty() && b.chords.empty()));
            straight = straight && (style == "funk" || swings(way) || (even(b.kick) && even(played) && even(hand) && even(b.cymbals) && even(b.ghosts)));
            strong = strong && within(b.strong, plus(plus(b.chords, stepsOf(b.line)), picksOf(b)));
            if (b.turnaround) { // as by the rules 1
                const bool last = places[i].bar % 12 == 11;
                turn = turn && b.line.empty() && b.picks.empty() && !b.boogie && (b.end == "bass" ? within({ 0, 4, 8 }, played) : last ? degrees == "r r 5 5" && played == QUARTERS : degrees == "r 3 5" && played == std::vector<int> { 0, 4, 8 })
                    && within(last ? std::vector<int> { 0, 4 } : std::vector<int> { 0, 4, 8 }, b.chords);
                continue;
            }
            if (!plain(b)) continue;
            const auto between = [](size_t x, size_t low, size_t high) { return x >= low && x <= high; };
            switch (way) {
            case syncopated: kick = kick && has(b.kick, 0) && between(n, 3, 4); bass = bass && between(played.size(), 5, 7); break;
            case busy: kick = kick && has(b.kick, 0) && between(n, 3, 5); bass = bass && between(played.size(), 7, 10); break;
            case discoFunk: kick = kick && b.kick == QUARTERS; bass = bass && between(played.size(), 6, 8); break;
            case sparse: kick = kick && has(b.kick, 0) && between(n, 2, 3); bass = bass && between(played.size(), 3, 5); break;
            case bluesRiff: kick = kick && has(b.kick, 0) && between(n, 2, 4); bass = bass && between(played.size(), 3, 6) && restOf(played) >= 4; break;
            case walking: kick = kick && (b.kick == std::vector<int> { 0, 8 } || b.kick == std::vector<int> { 0, 8, 14 } || b.kick == std::vector<int> { 0, 6, 8 }); bass = bass && (played == QUARTERS || (b.half == 1 && played == plus(QUARTERS, { 14 }))); break;
            case twelve: kick = kick && within({ 0, 8, 14 }, b.kick) && even(b.kick); bass = bass && (played == EIGHTHS || played == plus(QUARTERS, { 14 })); break;
            case BandWay::boogie: kick = kick && within({ 0, 8, 10 }, b.kick) && n <= 4 && even(b.kick); bass = bass && played == EIGHTHS; break;
            default: kick = kick && within({ 0, 8 }, b.kick) && n <= 4 && even(b.kick); bass = bass && played == EIGHTHS;
            }
            bass = bass && has(played, 0);
            if (style == "funk" || way == bluesRiff) { size_t missed = 0; for (const int s : b.kick) missed += !has(played, s); meet = meet && missed <= 1; }
            if (style == "blues" && way != bluesRiff) for (size_t k = 0; k + 1 < b.bass.size(); ++k) if (played == EIGHTHS && k % 2 == 0) bass = bass && b.bass[k].degree == b.bass[k + 1].degree; // each tone twice
            const size_t size = hand.size();
            if (style == "funk") {
                if (!b.line.empty()) { guitar = guitar && between(size, 6, 7) && b.chucks.empty() && b.muted == hand; line = line && b.chords.empty(); }
                else guitar = guitar && between(size, 3, 10) && !b.chucks.empty();
            } else {
                line = line && (b.line.empty() || (way == bluesRiff && !chorus && b.line.size() == b.bass.size() && stepsOf(b.line) == played && degreesOf(b.line) == degrees));
                if (way == shuffle || way == BandWay::boogie) guitar = guitar && b.boogie == (way == BandWay::boogie || !chorus) && within(b.boogie ? (way == BandWay::boogie && chorus ? EIGHTHS : QUARTERS) : std::vector<int> { 4, 12 }, b.chords);
                if (way == walking) guitar = guitar && b.stopped && within(chorus ? QUARTERS : std::vector<int> { 4, 12 }, b.chords) && size <= (chorus ? 7u : 4u);
                if (way == twelve) guitar = guitar && (b.picks.empty() ? within({ 0, 8 }, b.chords) && size <= 4 : chorus && picksOf(b) == TRIPLETS);
                if (way == bluesRiff && b.line.empty()) guitar = guitar && between(size, 3, 8);
            }
            const std::vector<int> time = i > 0 && places[i].bar == 0 ? plus(b.cymbals, { 0 }) : b.cymbals;
            cymbals = cymbals && b.snare == std::vector<int> { 4, 12 } && (way == twelve ? time == TRIPLETS : style == "blues" ? time == EIGHTHS : within(EIGHTHS, time) && time.size() <= 14 && (!chorus || time.size() >= 12))
                && (b.cymbal == "hat" || (b.cymbal == "ride" && (way == shuffle || way == walking))) && (b.open.empty() || (way == discoFunk && b.open == std::vector<int> { 2, 6, 10, 14 }));
        }
        check(kick, name + "the kick is not its way's");
        check(bass, name + "the bass is not its way's");
        check(meet, name + "the bass misses more than one kick of a bar");
        check(guitar, name + "the guitar is not its way's");
        check(line, name + "the single tones are not the way's");
        check(cymbals, name + "snare, cymbals or open hi-hat are not the way's");
        check(strong, name + "an accent has no strike");
        check(alone, name + "a bar without chords, or two ways to play them at once");
        check(straight, name + "a straight way has a step between its eighths");
        check(turn, name + "the turnaround is not the one of the rules 1");
    }
    // a half-bar chord starts with bass and guitar, and no tone of the old one goes over it
    for (const auto& [style, ways] : OWN_WAYS) for (const int beat : { 1, 2, 3 }) for (int seed = 1; seed <= 120; ++seed) {
        Json t = waySong(style, seed);
        for (size_t i = 0; i < t["bars"].size(); i += 2) t["bars"][i]["change"] = { { "at", beat }, { "chord", chord("F", "dom7") } };
        const int step = 4 * beat;
        bool bass = true, guitar = true;
        const BandPlan plan = planOf(t);
        for (size_t i = 0; i < plan.bars.size(); i += 2) {
            const BandBar& b = plan.bars[i];
            const auto at = std::find_if(b.bass.begin(), b.bass.end(), [&](const BassStep& s) { return s.step == step; });
            bass = bass && at != b.bass.end() && at->degree == "r" && std::all_of(b.bass.begin(), b.bass.end(), [&](const BassStep& s) { return s.step >= step || s.step + s.len <= step; });
            guitar = guitar && has(guitarOf(b), step) && (b.picks.empty() || std::find(b.picks.begin(), b.picks.end(), std::pair(step, 0)) != b.picks.end());
            for (const BassStep& s : b.line) guitar = guitar && (s.step != step || s.degree == "r") && (s.step >= step || s.step + s.len <= step);
        }
        check(bass, style + " " + std::to_string(seed) + ": the bass misses the chord on beat " + std::to_string(beat + 1) + " or plays over it");
        check(guitar, style + " " + std::to_string(seed) + ": the guitar misses the chord on beat " + std::to_string(beat + 1));
    }
    // at the thresholds of the tempo only the cymbals thin out: at most six strikes a second
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 60; ++seed) for (const double bpm : { 40.0, 92.0, 104.0, 120.0, 121.0, 140.0, 180.0, 181.0, 200.0 }) {
        Json t = waySong(style, seed);
        t["bpm"] = bpm;
        const BandPlan plan = planOf(t);
        bool few = true, inside = true;
        for (const BandBar& b : plan.bars) { few = few && static_cast<double>(b.cymbals.size()) * bpm / 240 <= 6; inside = inside && within(b.open, b.cymbals) && (bpm <= 180 || within(b.cymbals, QUARTERS)) && (b.way != twelve || bpm <= 120 || even(b.cymbals)); }
        check(few && inside, style + " " + std::to_string(seed) + " at " + std::to_string(bpm) + ": more than six cymbals a second, or an open one where none is");
    }
    // the knobs at their ends and the attack of a part
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 40; ++seed) for (const double knob : { 0.0, 1.0 }) for (const char* attack : { "", "strum", "pick", "mix" }) {
        Json t = waySong(style, seed, knob, knob);
        t["complexity"] = knob;
        for (Json& p : t["form"]["sections"]) { p["density"] = knob; if (*attack) p["attack"] = attack; }
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        bool marks = true, chords = true;
        for (const BandBar& b : plan.bars) {
            const std::vector<int> played = stepsOf(b.bass);
            if (plain(b)) marks = marks && (way != discoFunk || b.kick == QUARTERS) && (way != walking || within(QUARTERS, played)) && ((way != shuffle && way != BandWay::boogie) || played == EIGHTHS) && (way != bluesRiff || restOf(played) >= 4);
            const bool picks = *attack && attack != std::string("strum");
            chords = chords && (picks ? guitarOf(b).empty() && b.chucks.empty() && b.strong.empty() : !guitarOf(b).empty()) && (*attack == 0 || b.picks.empty());
        }
        check(marks, style + " " + std::to_string(seed) + ": a knob takes the way its mark");
        check(chords, style + " " + std::to_string(seed) + ", attack \"" + attack + "\": the plan's strikes do not follow it");
    }
    // one part edited leaves the others; with keys drums and bass stay, and the guitar's single tones and broken chords are chords
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 60; ++seed) {
        const Json t = waySong(style, seed);
        const BandPlan plan = planOf(t);
        Json u = t;
        const int first = t["form"]["sections"][0]["bars"];
        u["form"]["sections"][0]["attack"] = "pick";
        u["form"]["sections"][0]["density"] = 1;
        const BandPlan edited = planOf(u);
        check(std::equal(plan.bars.begin() + first, plan.bars.end(), edited.bars.begin() + first), style + " " + std::to_string(seed) + ": an edited part changes the others");
        u = t;
        u["voices"]["chords"] = KEYS.at("organ");
        const BandPlan organ = planOf(u);
        bool same = true, struck = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar &a = plan.bars[i], &b = organ.bars[i];
            same = same && a.kick == b.kick && a.shared == b.shared && a.bass == b.bass && a.cymbals == b.cymbals && a.end == b.end;
            struck = struck && b.line.empty() && b.picks.empty() && !b.chords.empty();
        }
        check(same, style + " " + std::to_string(seed) + ": the organ changes drums or bass");
        check(struck, style + " " + std::to_string(seed) + ": the organ gets a guitar's single tones");
    }
    // two songs are two songs: the numbers of the design, over the forms of 200 variants
    for (const auto& [style, ways] : OWN_WAYS) {
        std::vector<std::vector<double>> songs[3];
        std::vector<double> tones, meets, riffs;
        int four = 0;
        for (int seed = 1; seed <= 200; ++seed) {
            const BandPlan plan = planOf(waySong(style, seed));
            std::vector<double> mean[3] { std::vector<double>(16), std::vector<double>(16), std::vector<double>(16) };
            double count = 0, hit = 0, kicks = 0;
            int quarters = 0;
            for (const BandBar& b : plan.bars) {
                const std::vector<int> played = stepsOf(b.bass);
                for (const int s : b.kick) { ++mean[0][s]; ++kicks; hit += has(played, s); }
                for (const int s : played) ++mean[1][s];
                for (const int s : guitarOf(b)) ++mean[2][s];
                count += static_cast<double>(played.size());
                quarters += within(QUARTERS, b.kick);
            }
            for (int k = 0; k < 3; ++k) songs[k].push_back(mean[k]);
            tones.push_back(count / static_cast<double>(plan.bars.size()));
            (plan.bars[0].way == bluesRiff ? riffs : meets).push_back(hit / kicks);
            four += quarters * 2 > static_cast<int>(plan.bars.size());
        }
        const auto at = [](std::vector<double> v, double q) { std::sort(v.begin(), v.end()); return v[static_cast<size_t>(q * static_cast<double>(v.size() - 1))]; };
        const bool funk = style == "funk";
        const double kick = alikeOf(songs[0]), bass = alikeOf(songs[1]), guitar = alikeOf(songs[2]);
        std::printf("funk blues plan: %s: two songs alike: kick %.2f, bass %.2f, guitar %.2f; bass tones a bar %.1f to %.1f; kicks with the bass %.2f, riff %.2f; kick on every beat %.1f %%\n",
                    style.c_str(), kick, bass, guitar, at(tones, 0.1), at(tones, 0.9), at(meets, 0.5), riffs.empty() ? 0 : at(riffs, 0.5), four / 2.0);
        check(kick <= (funk ? 0.7 : 0.8) && bass <= (funk ? 0.6 : 0.8) && guitar <= (funk ? 0.4 : 0.8), style + ": two songs are too alike");
        check(at(tones, 0.1) <= (funk ? 4.05 : 4.5) && at(tones, 0.9) >= (funk ? 7.5 : 7.2), style + ": the bass is always about as dense"); // eighths in ten of twelve bars, then the turnaround: 7.25
        check(at(meets, 0.5) >= (funk ? 0.75 : 0.9) && (funk || at(riffs, 0.5) >= 0.75), style + ": the bass leaves the kick alone too often");
        check(funk ? four >= 34 && four <= 66 : four >= 10 && four <= 30, style + ": the kick on every beat in " + std::to_string(four) + " of 200 songs");
    }
}

Json wayFull(const std::string& style, int seed) { // every kind of part, a stop and a roll
    Json t = waySong(style, seed);
    const int n = style == "blues" ? 12 : 8;
    formOf(t, { part("intro", 4), part("verse", 12), part("build", 4), part("chorus", n), part("break", 4), part("verse", 12), part("bridge", n), part("chorus", n) });
    return t;
}
double lengthOf(BandWay way) { // how long the bass holds, by the time to its next tone
    static const std::map<BandWay, double> LENGTHS { { BandWay::syncopated, 0.75 }, { BandWay::busy, 0.67 }, { BandWay::discoFunk, 0.7 }, { BandWay::sparse, 0.8 }, { BandWay::shuffle, 0.68 },
        { BandWay::walking, 0.86 }, { BandWay::twelve, 0.88 }, { BandWay::bluesRiff, 0.73 }, { BandWay::boogie, 0.92 } };
    return LENGTHS.at(way);
}

void wayRhythmChecks() {
    std::map<std::string, int> seen;
    std::map<BandWay, std::vector<double>> shares;
    std::map<std::string, std::vector<double>> offs, loud; // where the steps of a beat lie; how loud the cymbals are against the bar's first
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 24; ++seed) for (const double ornaments : { 0.0, 0.5, 1.0 }) {
        const bool funk = style == "funk";
        Json t = wayFull(style, seed);
        t["ornaments"] = ornaments;
        const std::string name = style + " " + std::to_string(seed) + ", ornaments " + std::to_string(ornaments).substr(0, 3) + ": ";
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const Song played(t);
        const BandWay way = plan.bars[0].way;
        bool kick = true, snare = true, soft = true, cymbals = true, named = true, fills = true, tones = true, art = true, lengths = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            if (played.stop[i] || played.roll[i]) continue;
            const int from = 16 - 4 * b.fillBeats;
            const bool rides = !funk && places[i].kind == "chorus" && ornaments > 0;
            std::vector<int> kicks, strikes, ghosts, beats;
            double first = 0;
            for (const btg::Event& e : played.drums[i]) if (stepOf(e) == 0 && (e.name == "hat" || e.name == "ride")) first = e.vel;
            bool filled = false;
            for (const btg::Event& e : played.drums[i]) {
                const int s = stepOf(e);
                if ((e.name == "crash" && s == 0 && places[i].bar == 0) || e.art == "flam") continue;
                if (e.name != "hatPedal" && e.beat) offs[(swings(way) ? "swung " : "straight ") + std::to_string(s % 4)].push_back(e.t / played.beat - static_cast<double>(4 * i) - s / 4);
                if (e.name == "hat" || e.name == "ride" || e.name == "openHat") {
                    const std::string is = rides ? "ride" : s >= from ? "hat" : has(b.open, s) ? "openHat" : b.cymbal;
                    named = named && e.name == is;
                    beats.push_back(s);
                    ++seen[style + " " + e.name];
                    if (first && s && ornaments == 0) loud[funk && s % 2 ? "sixteenth" : e.name == "openHat" ? "open" : s % 4 ? "off" : "on"].push_back(e.vel / first);
                    continue;
                }
                if (e.name == "hatPedal") { named = named && ornaments > 0 && (rides || s == 0 || !b.open.empty()); continue; }
                if (s >= from) { filled = filled || (e.name != "kick" && e.vel > 0.3); if (e.name == "kick") kicks.push_back(s); continue; }
                if (e.name == "kick") kicks.push_back(s);
                else if (e.name == "snare" || (!funk && e.name == "sideStick")) (e.vel < 0.3 ? ghosts : strikes).push_back(s);
                else named = false;
            }
            for (std::vector<int>* list : { &kicks, &strikes, &ghosts, &beats }) std::sort(list->begin(), list->end());
            if (!played.drums[i].empty()) {
                std::vector<int> wanted = below(b.kick, from);
                if (b.fillBeats) { wanted.push_back(from); wanted.push_back(funk ? 15 : 14); fills = fills && filled; ++seen["fill " + std::to_string(static_cast<int>(way))]; }
                kick = kick && kicks == wanted;
                snare = snare && strikes == below(b.snare, from);
                soft = soft && ghosts == below(b.ghosts, from);
                cymbals = cymbals && beats == b.cymbals;
            }
            const auto& bass = played.bass[i];
            std::vector<int> places16;
            for (size_t k = 0; k < bass.size(); ++k) {
                const btg::Event& e = bass[k];
                const int s = stepOf(e), next = k + 1 < bass.size() ? stepOf(bass[k + 1]) : 16;
                places16.push_back(s);
                offs[(swings(way) ? "swung " : "straight ") + std::to_string(s % 4)].push_back(e.t / played.beat - static_cast<double>(4 * i) - s / 4);
                const double share = e.dur / ((k + 1 < bass.size() ? bass[k + 1].t : static_cast<double>(i + 1) * 4 * played.beat) - e.t);
                art = art && e.art != "dead" && e.art != "staccato" && e.art != "legato" && e.art != "approach" && e.art != "palmMute";
                lengths = lengths && share <= 1 + 1e-4;
                if (ornaments == 0 && next - s <= (way == BandWay::sparse ? 6 : 4) && b.end != "bass") shares[way].push_back(share);
            }
            if (!bass.empty()) tones = tones && places16 == stepsOf(b.bass);
        }
        check(kick, name + "the kick is not the plan's, or not the fill's on its first and last place");
        check(snare, name + "the snare is not the plan's");
        check(soft, name + "ghost notes that are not the plan's");
        check(cymbals, name + "the cymbals are not on the plan's steps");
        check(named, name + "another cymbal or drum than the plan's (open hi-hat, ride in a chorus of the blues only)");
        check(fills, name + "a fill without snare or toms");
        check(tones, name + "the bass leaves its pattern");
        check(art, name + "a dead, held, chopped or added bass tone");
        check(lengths, name + "a bass tone sounds into the next one");
    }
    for (auto& [way, list] : shares) {
        std::sort(list.begin(), list.end());
        const double low = list[list.size() / 10], mid = middle(list), high = list[list.size() * 9 / 10], wanted = lengthOf(way);
        check(std::abs(mid - wanted) <= 0.03 && low >= wanted - 0.08 && high <= wanted + 0.08, "way " + std::to_string(static_cast<int>(way)) + ": the bass holds " + std::to_string(low) + ", " + std::to_string(mid) + ", " + std::to_string(high) + " of the way to its next tone, not " + std::to_string(wanted));
    }
    check(shares.size() == 9, "a way without a bass tone");
    for (const char* what : { "funk hat", "funk openHat", "blues hat", "blues ride" }) check(seen[what] > 0, std::string("no ") + what);
    check(seen["funk ride"] == 0, "a ride in funk");
    for (const auto& [style, ways] : OWN_WAYS) for (const auto& [way, share] : ways) check(seen["fill " + std::to_string(static_cast<int>(way))] > 0, "no fill in way " + std::to_string(static_cast<int>(way)));
    // the triplets lie on the thirds of the beat, the straight ways' eighths on its half
    static const std::map<std::string, double> OFFS { { "swung 0", 0 }, { "swung 1", 0.325 }, { "swung 2", 0.65 }, { "straight 0", 0 }, { "straight 2", 0.5 } };
    for (const auto& [where, place] : OFFS) check(!offs[where].empty() && std::abs(middle(offs[where]) - place) <= 0.02, where + ": the step lies at " + std::to_string(offs[where].empty() ? -1 : middle(offs[where])) + " of the beat");
    static const std::map<std::string, double> LOUD { { "on", 1 }, { "off", 0.7 }, { "sixteenth", 0.5 }, { "open", 0.83 } };
    for (const auto& [what, level] : LOUD) check(!loud[what].empty() && std::abs(middle(loud[what]) - level) <= 0.05, "the cymbals: " + what + " at " + std::to_string(loud[what].empty() ? -1 : middle(loud[what])) + " of the bar's first");
    // at every tempo six strikes a second at most
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 20; ++seed) for (const double bpm : { 60.0, 100.0, 120.0, 121.0, 150.0, 180.0, 181.0, 200.0 }) {
        Json t = waySong(style, seed);
        t["bpm"] = bpm;
        const Song played(t);
        size_t most = 0;
        for (const auto& bar : played.drums) most = std::max(most, static_cast<size_t>(std::count_if(bar.begin(), bar.end(), [](const btg::Event& e) { return e.name == "hat" || e.name == "openHat" || e.name == "ride"; })));
        check(most >= 4 && static_cast<double>(most) * bpm / 240 <= 6.7, style + " " + std::to_string(seed) + " at " + std::to_string(static_cast<int>(bpm)) + ": " + std::to_string(most) + " strikes of the cymbals a bar");
    }
    // a chord ends the tone before it, and starts on its root; every degree is the chord's
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 24; ++seed) for (const char* quality : { "min7", "maj", "dom7", "power", "sus4" }) for (const int at : { 1, 2, 3 }) {
        Json t = waySong(style, seed);
        t["ornaments"] = 0;
        for (Json& bar : t["bars"]) { bar["chord"]["quality"] = quality; bar["change"] = { { "at", at }, { "chord", chord("B", quality) } }; }
        const BandPlan plan = planOf(t);
        const Song played(t);
        const auto places = placesOf(t);
        const std::string q = quality;
        const bool open = q == "power" || q == "sus4", minor = minorChord(q);
        const std::map<std::string, int> up { { "r", 0 }, { "o", 0 }, { "5", 7 }, { "3", open ? 7 : minor ? 3 : 4 }, { "6", minor ? 10 : 9 }, { "b7", 10 } };
        bool root = true, over = true, right = true;
        for (size_t i = 0; i < played.bass.size(); ++i) {
            const auto& bass = played.bass[i];
            const auto first = std::find_if(bass.begin(), bass.end(), [&](const btg::Event& e) { return stepOf(e) == 4 * at; });
            if (bass.empty()) continue;
            root = root && first != bass.end() && first->midi % 12 == 11;
            if (first == bass.end()) continue;
            for (const btg::Event& e : bass) {
                over = over && (e.t >= first->t || e.t + e.dur <= first->t + 1e-6);
                const auto step = std::find_if(plan.bars[i].bass.begin(), plan.bars[i].bass.end(), [&](const BassStep& x) { return x.step == stepOf(e); });
                if (step == plan.bars[i].bass.end() || step->degree == "ap") continue;
                const int from = stepOf(e) >= 4 * at ? 11 : pc(entryOf(t, places[i]).at("chord").at("root"));
                right = right && e.midi >= 28 && e.midi <= 52 && ((e.midi - from) % 12 + 12) % 12 == up.at(step->degree);
            }
        }
        check(root && over && right, style + " " + std::to_string(seed) + ", " + quality + ", a chord on beat " + std::to_string(at + 1) + ": the bass misses its root, holds the old one into it, or plays another degree");
    }
}

void wayGuitarChecks() {
    const auto rests = [](const BandBar& b) { return b.end == "pause" && b.pause == "chords"; };
    const auto lineAt = [](const BandBar& b, int s) -> const BassStep* { for (const BassStep& x : b.line) if (x.step == s) return &x; return nullptr; };
    const auto struck = [](const std::vector<btg::Event>& bar) { std::vector<btg::Event> out; for (const btg::Event& e : bar) if (e.art != "chuck") out.push_back(e); return strikesOf(out); };
    const auto chucksOf = [](const std::vector<btg::Event>& bar) { std::set<int> out; for (const btg::Event& e : bar) if (e.art == "chuck") out.insert(stepOf(e)); return std::vector<int>(out.begin(), out.end()); };
    struct Hand { const char* variant; double ornaments, fullness; };
    const std::vector<Hand> HANDS { { "funk", 0, 0.5 }, { "guitar", 0.5, 0.5 }, { "steel", 1, 0.5 }, { "jazz", 0, 0 }, { "muted", 0.5, 1 }, { "twelve", 1, 1 } };
    std::map<std::string, int> seen;
    std::map<double, std::vector<double>> levels; // the planned level against the played one, in choruses
    int strong = 0, whole = 0;
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 24; ++seed) for (const Hand& hand : HANDS) {
        Json t = wayFull(style, seed);
        t["ornaments"] = hand.ornaments;
        t["fullness"] = hand.fullness;
        t["voices"]["chords"] = { { "id", "sample" }, { "variant", hand.variant } };
        const std::string name = style + " " + std::to_string(seed) + ", " + hand.variant + ", ornaments " + std::to_string(hand.ornaments).substr(0, 3) + ": ";
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const Song played(t);
        bool steps = true, chucks = true, single = true, degrees = true, octave = true, palm = true, clean = true, lengths = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            if (played.stop[i]) continue;
            const auto strikes = struck(played.chords[i]);
            steps = steps && keysOf(strikes) == (rests(b) ? std::vector<int> {} : guitarOf(b));
            chucks = chucks && chucksOf(played.chords[i]) == (hand.ornaments == 0 || rests(b) ? std::vector<int> {} : b.chucks);
            const Json& c = entryOf(t, places[i]).at("chord");
            const int root = pc(c.at("root"));
            const bool minor = minorChord(c.at("quality"));
            const std::map<std::string, int> up { { "r", 0 }, { "o", 0 }, { "5", 7 }, { "3", minor ? 3 : 4 }, { "6", minor ? 10 : 9 }, { "b7", 10 } };
            for (auto it = strikes.begin(); it != strikes.end(); ++it) {
                const auto& [s, e] = *it;
                const btg::Event& first = e.tones[0];
                const double next = std::next(it) == strikes.end() ? 4 : std::next(it)->second.tones[0].t / played.beat - 4.0 * static_cast<double>(i);
                palm = palm && e.muted() == (hand.ornaments > 0 && has(b.muted, s));
                if (const BassStep* tone = lineAt(b, s)) {
                    single = single && e.tones.size() == 1;
                    clean = clean && first.art != "choke" && first.strumUp.value_or(0) == 0;
                    degrees = degrees && ((first.midi - root) % 12 + 12) % 12 == up.at(tone->degree) && (style == "blues" || (first.midi >= 52 && first.midi <= 63));
                    lengths = lengths && (first.ring || first.dur / played.beat <= tone->len / 4 + 0.02);
                    if (style == "blues") for (const btg::Event& x : played.bass[i]) if (stepOf(x) == s && !(b.end == "bass" && s >= 12)) { octave = octave && first.midi == x.midi + 12; ++seen["riff"]; }
                    ++seen[style + " line"];
                } else if (std::any_of(b.picks.begin(), b.picks.end(), [at = s](const auto& pick) { return pick.first == at; })) { single = single && e.tones.size() == 1; ++seen["picks"]; }
                else {
                    ++seen["strikes"];
                    if (b.boogie && s % 4 && hand.fullness == 0.5) { ++seen["boogie"]; seen["boogie whole"] += e.tones.size() > 2; }
                    if (!b.boogie && b.stressed(s) && hand.fullness == 0.5) { ++strong; whole += e.tones.size() > 3; }
                    if (b.stressed(s) && e.tones.size() > 3 && hand.ornaments == 0 && hand.fullness == 0.5 && places[i].kind == "chorus") levels[b.level].push_back(first.vel);
                    if (style == "blues" && !first.ring) lengths = lengths && e.end(played.beat) <= std::min(next, b.stopped ? s / 4.0 + 0.5 : b.way == BandWay::twelve ? 4 : s / 4.0 + 1) + 0.05;
                }
            }
        }
        check(steps, name + "the guitar strikes elsewhere than the plan says");
        check(chucks, name + "muted strokes that are not the plan's");
        check(single, name + "a line or a broken chord with more than one tone at a time");
        check(degrees, name + "the line plays another degree than the plan's, or leaves its place");
        check(octave, name + "the riff is not an octave over the bass");
        check(palm, name + "the hand lies on other strokes than the line's, or on them without ornaments");
        check(clean, name + "a single tone is choked or struck upwards");
        check(lengths, name + "a stroke is longer than planned");
    }
    for (const char* what : { "funk line", "blues line", "riff", "picks", "strikes", "boogie" }) check(seen[what] > 100, std::string("hardly a stroke: ") + what);
    check(seen["boogie whole"] <= 0.3 * seen["boogie"], "between the beats the boogie strikes the whole shape " + std::to_string(seen["boogie whole"]) + " of " + std::to_string(seen["boogie"]) + " times");
    check(levels.size() >= 4, "every way's guitar has the same level");
    for (const auto& [level, played] : levels) check(std::abs(middle(played) / 0.8 - level) <= 0.05, "strikes of the level " + std::to_string(level) + " played at " + std::to_string(middle(played)));
    check(whole >= 0.75 * strong, "only " + std::to_string(whole) + " of " + std::to_string(strong) + " strong strokes take the whole shape");

    // a part set to be picked, mixed or struck, with and without the arpeggio, is never empty, whatever the way
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 24; ++seed) for (const char* attack : { "", "strum", "pick", "mix" }) for (const bool arpeggio : { false, true }) {
        Json t = waySong(style, seed, 0.5, 0);
        t["ornaments"] = seed % 2 ? 0.5 : 0;
        t["tags"]["synths"] = arpeggio ? Json::array({ "arpeggio" }) : Json::array();
        if (*attack) for (Json& p : t["form"]["sections"]) p["attack"] = attack;
        const std::string how = attack;
        const bool strums = how == "strum" || (how.empty() && !arpeggio);
        const BandPlan plan = planOf(t);
        const Song played(t);
        bool sounds = true, own = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const auto strikes = struck(played.chords[i]);
            sounds = sounds && !strikes.empty();
            if (strums) own = own && keysOf(strikes) == guitarOf(plan.bars[i]) && (how.empty() || plan.bars[i].picks.empty());
            else for (const auto& [s, e] : strikes) own = own && (e.tones.size() == 1 || (how == "mix" && s == 0));
        }
        check(sounds && own, style + " " + std::to_string(seed) + ", " + how + (arpeggio ? ", arpeggio" : "") + ": an empty bar, or a part that is not played as it is set");
    }

    // keys play their own plan in every way, and drums and bass do not hear who plays the chords
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 24; ++seed) {
        Json t = wayFull(style, seed);
        const auto band = [](const Song& song) { std::vector<std::tuple<double, double, double, int, std::string>> out; for (const auto* layer : { &song.drums, &song.bass }) for (const auto& bar : *layer) for (const btg::Event& e : bar) out.push_back({ e.t, e.dur, e.vel, e.midi, e.name + e.art }); return out; };
        const auto guitar = band(Song(t));
        for (const auto& [instrument, voice] : KEYS) {
            t["voices"]["chords"] = voice;
            const std::string name = style + " " + std::to_string(seed) + ", " + instrument + ": ";
            const BandPlan plan = planOf(t);
            const KeysPlan keys = keysPlanOf(t);
            const Song played(t);
            bool own = true, sounds = true, lines = true;
            double end = 0;
            for (size_t i = 0; i < plan.bars.size(); ++i) {
                lines = lines && plan.bars[i].line.empty() && plan.bars[i].picks.empty() && plan.bars[i].muted.empty();
                if (played.stop[i]) { end = 0; continue; }
                std::set<int> steps;
                for (const btg::Event& e : played.chords[i]) { steps.insert(stepOf(e)); end = std::max(end, e.t + e.dur); }
                if (keys.way != KeyWay::lie) own = own && std::vector<int>(steps.begin(), steps.end()) == keysOf(strokesOf(keys.chords[i]));
                if (!rests(plan.bars[i])) sounds = sounds && (!steps.empty() || end > (4.0 * static_cast<double>(i) + 1) * played.beat);
            }
            check(lines && own && sounds, name + "a silent bar, a line of the guitar's, or not the keys' own plan");
            check(band(played) == guitar, name + "drums or bass play something else than beside a guitar");
        }
    }

    // a chord in the middle of a bar is struck where it starts, and nothing sounds over it
    std::set<std::string> split;
    for (const auto& [style, ways] : OWN_WAYS) for (int seed = 1; seed <= 40; ++seed) for (const int at : { 1, 2, 3 }) for (const double ornaments : { 0.0, 1.0 }) {
        Json t = waySong(style, seed);
        t["ornaments"] = ornaments;
        for (size_t k = 0; k < t["bars"].size(); ++k) if (k % 2 == 0) t["bars"][k]["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const Song played(t);
        bool starts = true, over = true, tones = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            if (played.chords[i].empty()) continue;
            const bool splits = entryOf(t, places[i]).contains("change");
            const auto strikes = struck(played.chords[i]);
            if (splits) split.insert(!plan.bars[i].line.empty() ? style + " line" : !plan.bars[i].picks.empty() ? "picks" : plan.bars[i].boogie ? "boogie" : plan.bars[i].stopped ? "stopped" : "strikes");
            starts = starts && (!splits || strikes.count(4 * at));
            for (const auto& [s, e] : strikes) {
                const bool second = splits && s >= 4 * at;
                over = over && e.end(played.beat) <= (splits && !second ? at : 4) + 0.05;
                std::set<int> allowed = classesAt(t, places[i], s);
                const Json& c = second ? entryOf(t, places[i]).at("change").at("chord") : entryOf(t, places[i]).at("chord");
                for (const int up : { 7, 9, 10 }) if (plan.bars[i].boogie || lineAt(plan.bars[i], s)) allowed.insert((pc(c.at("root")) + up) % 12); // the boogie's sixth, the line's sixth and seventh
                for (const btg::Event& x : e.tones) tones = tones && allowed.count(x.midi % 12);
            }
        }
        check(starts && over && tones, style + " " + std::to_string(seed) + ", ornaments " + std::to_string(ornaments).substr(0, 3) + ": a chord on beat " + std::to_string(at + 1) + " is not struck, or the one before sounds on");
    }
    for (const char* what : { "funk line", "blues line", "picks", "boogie", "stopped", "strikes" }) check(split.count(what), std::string("no half-bar chord in ") + what);
}

// what a new song of the two styles gets from the session beside its plan
// Arpeggio and sequence (docs/superpowers/plans/2026-12-26-sequence.md): lead and bass play one bar's fixed pattern over every chord, on the grid; every other layer plays what it plays without.
void sequenceChecks() {
    const std::set<std::string> LEAD { "01234321", "0123", "3210", "012" }, BASS8 { "rorororo", "rrrrrrrr", "rr5rorso" }, BASS16 { "r-oor-oor-oor-oo", "r-rrr-rrr-rrr-rr", "rrrrrrrrrrrrrrrr", "r.ror.srr.ro5.so" };
    std::map<std::string, std::set<std::string>> met; // which patterns came, per layer and job
    int songs = 0, bars = 0, halves = 0, stopped = 0, silent = 0;
    const std::map<std::string, std::pair<int, int>> METER { { "4/4", { 4, 4 } }, { "3/4", { 3, 4 } }, { "5/4", { 5, 4 } }, { "6/8", { 2, 3 } }, { "12/8", { 4, 3 } } };
    for (const std::string style : { "funk", "blues", "rock", "dreamy", "psych", "reggae" }) for (int seed = 1; seed <= 24; ++seed) {
        Json t = keysSong(style, seed, "synth");
        const std::string meter = style != "rock" || seed % 2 ? "4/4" : seed % 8 == 0 ? "3/4" : seed % 8 == 2 ? "5/4" : seed % 8 == 4 ? "6/8" : "12/8";
        const auto [beats, sub] = METER.at(meter);
        t["meter"] = { sub == 3 ? beats * 3 : beats, sub == 3 ? 8 : 4 };
        for (Json& b : t["bars"]) b["beats"] = beats;
        if (meter == "4/4") for (size_t i = 0; i < t["bars"].size(); i += 3) t["bars"][i]["change"] = { { "at", 2 }, { "chord", chord("F", i % 2 ? "maj7" : "min") } };
        if (style == "rock" && seed % 3 == 0) for (Json& b : t["bars"]) { b["chord"]["quality"] = "power"; if (b.contains("change")) b["change"]["chord"]["quality"] = "power"; }
        if (seed % 4 == 0) formOf(t, { part("intro", 4), part("verse", 8), part("break", 4), part("chorus", 8), part("outro", 4) }, 0.5, seed % 8 ? 0.4 : 0.8);
        t["layers"]["lead"] = true;
        t["jobs"] = { { "bass", "line" }, { "lead", "off" } };
        const auto events = [](const Json& song) { return btg::buildEvents(btg::normalizeTrack(song.dump())); };
        const auto plain = events(t);
        const auto places = placesOf(t);
        const BandPlan plan = planOf(t);
        for (const std::string job : { "seq8", "seq16" }) {
            ++songs;
            Json d = t;
            d["jobs"] = { { "bass", job }, { "lead", job } };
            const auto seq = events(d);
            const std::string name = style + " " + meter + " " + std::to_string(seed) + ", " + job + ": ";
            const auto others = [](const Events& all) { Events out; for (const btg::Event& e : all) if (e.layer != "bass" && e.layer != "lead") out.push_back(e); return btg::eventsJson(out); };
            check(others(plain) == others(seq), name + "another layer plays something else");
            check(btg::eventsJson(seq) == btg::eventsJson(events(d)), name + "not the same twice");
            std::map<int, std::vector<const btg::Event*>> chords;
            for (const btg::Event& e : seq) if (e.type == btg::Event::Type::chord) chords[e.bar].push_back(&e);
            const double stepSec = 60 / d.at("bpm").get<double>() / sub;
            for (const std::string layer : { "bass", "lead" }) {
                std::map<int, std::vector<const btg::Event*>> per;
                for (const btg::Event& e : seq) if (e.layer == layer && e.type == btg::Event::Type::note) per[e.bar].push_back(&e);
                std::set<int> before;
                for (const btg::Event& e : plain) if (e.layer == layer) before.insert(e.bar);
                const std::set<std::string>& shapes = layer == "lead" ? LEAD : job == "seq8" && sub == 4 ? BASS8 : BASS16;
                std::set<std::string> fits = shapes; // the patterns every bar of the song agrees with
                bool grid = true, tones = true, range = true, one = true, rest = true, rhythm = true, exact = true;
                const btg::Event* last = nullptr;
                for (size_t bar = 0; bar < places.size(); ++bar) {
                    const auto& notes = per[static_cast<int>(bar)];
                    if (layer == "bass" && !before.count(static_cast<int>(bar))) { silent += 1; rest = rest && notes.empty(); continue; }
                    if (notes.empty()) { rhythm = rhythm && layer == "lead"; continue; } // a part without the lead
                    ++bars;
                    halves += chords[static_cast<int>(bar)].size() > 1;
                    const bool stops = (plan && plan.bars[bar].end == "stop") || (places[bar].bar == places[bar].bars - 1 && bar + 1 < places.size() && places[bar + 1].kind == "break");
                    std::map<int, const btg::Event*> at; // by step
                    for (const btg::Event* e : notes) {
                        const double step = e->beat.value_or(-1) * sub;
                        at[static_cast<int>(std::lround(step))] = e;
                        grid = grid && std::fabs(step - std::lround(step)) < 1e-6 && e->t >= chords[static_cast<int>(bar)][0]->t + step * stepSec - 1e-4
                            && e->t <= chords[static_cast<int>(bar)][0]->t + step * stepSec + 0.67 * stepSec + 1e-4; // shuffle and swing at most
                        range = range && (layer == "bass" ? e->midi >= 28 && e->midi <= 51 : e->midi >= 64 && e->midi <= 86); // the lead guitar's samples end there
                        exact = exact && e->art == "step"; // the synth's glide keeps out of its way
                        one = one && (last == nullptr || last->t + last->dur <= e->t + 1e-6) && e->dur > 0.02;
                        last = e;
                        if (stops) { ++stopped; rest = rest && e->t + e->dur <= chords[static_cast<int>(bar)][0]->t + (beats - 1) * sub * stepSec + 1e-3; }
                    }
                    for (auto it = fits.begin(); it != fits.end();) {
                        bool ok = true;
                        for (int s = 0; s < beats * sub && ok; ++s) {
                            const btg::Event& c = *chords[static_cast<int>(bar)].back();
                            const btg::Event& sounding = c.beat.value_or(0) * sub <= s ? c : *chords[static_cast<int>(bar)][0];
                            std::vector<int> pcs; // of the chord, its root first
                            for (const int m : chordTones(Chord { sounding.chordRoot, sounding.chordQuality }, 3)) pcs.push_back(m % 12);
                            char want = '.';
                            if (layer == "bass") want = sub == 3 ? (*it)[static_cast<size_t>(s / 3 % 4 * 4 + (s % 3 ? s % 3 + 1 : 0))] : job == "seq8" ? s % 2 ? '-' : (*it)[static_cast<size_t>(s / 2 % 8)] : (*it)[static_cast<size_t>(s % 16)];
                            else if (sub == 3 || job == "seq16" || s % 2 == 0) want = (*it)[static_cast<size_t>((sub == 3 || job == "seq16" ? s : s / 2) % static_cast<int>(it->size()))];
                            const auto e = at.find(s);
                            const bool sounds = want != '.' && want != '-';
                            if (e == at.end()) { ok = !sounds || stops; continue; }
                            const int over = ((e->second->midi - pcs[0]) % 12 + 12) % 12;
                            if (!sounds) ok = false;
                            else if (layer == "bass") ok = want == 'r' ? over == 0 && e->second->midi < 40 : want == 'o' ? over == 0 && e->second->midi >= 40 : want == '5' ? over >= 6 && over <= 8 : over >= 9 || over == 0;
                            else {
                                std::vector<int> run; // the chord's tones from E4 up
                                for (int m = 64; run.size() < 5; ++m) if (std::find(pcs.begin(), pcs.end(), m % 12) != pcs.end()) run.push_back(m);
                                ok = e->second->midi == run[static_cast<size_t>(pcs.size() < 3 ? (want - '0') % 3 : want - '0')]; // over a power chord root, fifth and octave
                            }
                        }
                        it = ok ? std::next(it) : fits.erase(it);
                    }
                    if (layer == "bass") tones = tones && at.count(0) && at[0]->midi % 12 == noteToPc(chords[static_cast<int>(bar)][0]->chordRoot);
                }
                if (sub == 3 && fits.count("rrrrrrrrrrrrrrrr")) fits.erase("r-rrr-rrr-rrr-rr"); // the same there
                check(fits.size() == 1, name + layer + ": " + std::to_string(fits.size()) + " patterns fit every bar");
                check(grid, name + layer + " leaves the grid");
                check(tones, name + "the bass does not begin the bar on the root");
                check(range, name + layer + " leaves its place");
                check(one, name + layer + ": a tone sounds into the next");
                check(exact, name + layer + ": a tone without its mark");
                check(rest, name + layer + " plays where it rests or into the band's stop");
                check(rhythm, name + "a bar without the bass' sequence");
                if (fits.size() == 1) met[layer + (sub == 3 ? "" : " " + job)].insert(*fits.begin());
            }
        }
    }
    for (const auto& [key, want] : std::map<std::string, std::set<std::string>> { { "lead seq8", LEAD }, { "lead seq16", LEAD }, { "bass seq8", BASS8 }, { "bass seq16", BASS16 } })
        check(met[key] == want, key + ": " + std::to_string(met[key].size()) + " patterns came");
    // a part's level is the sequence's too
    Json t = songOf("rock", 5);
    t["layers"]["lead"] = true;
    t["jobs"] = { { "bass", "seq8" }, { "lead", "seq8" } };
    formOf(t, { part("verse", 4), part("chorus", 4) });
    t["form"]["sections"][0]["level"] = -12;
    std::map<std::string, std::pair<double, double>> loudest;
    for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(t.dump()))) if (e.layer == "bass" || e.layer == "lead") { auto& [quiet, loud] = loudest[e.layer]; (e.bar < 4 ? quiet : loud) = std::max(e.bar < 4 ? quiet : loud, e.vel); }
    for (const char* layer : { "bass", "lead" }) check(loudest[layer].first > 0 && loudest[layer].second > 1.5 * loudest[layer].first, std::string(layer) + ": the quiet part is as loud");
    std::printf("sequence: %d songs, %d bars, %d with two chords, %d tones before a stop, %d bars at rest\n", songs, bars, halves, stopped, silent);
}

// The pad's drones (docs/superpowers/plans/2026-12-26-pad-drone.md, Task 1): the root of each chord, or the key's root and fifth; every other layer plays what it plays over the pad.
void droneChecks() {
    static const char* const NAMES[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    const auto pcOf = [](const Json& root) { for (int pc = 0; pc < 12; ++pc) if (root == NAMES[pc]) return pc; return noteToPc(root.get<std::string>()); };
    // chords of the key's own scale, as a rolled song has them: three tones or the seventh too, every third bar split
    const auto inMode = [&](Json& t, int root, const std::string& mode, int seed) {
        const std::vector<int> scale = modePcs(NAMES[root], mode);
        t["key"] = { { "root", NAMES[root] }, { "mode", mode } };
        Rng rng(static_cast<uint32_t>(seed));
        const auto draw = [&] {
            const size_t k = static_cast<size_t>(rng.next() * 7);
            const auto over = [&](size_t n) { return (scale[(k + n) % 7] - scale[k] + 12) % 12; };
            const bool seventh = rng.next() < 0.4;
            const char* quality = over(4) == 6 ? "dim" : over(2) == 4 ? (!seventh ? "maj" : over(6) == 11 ? "maj7" : "dom7") : seventh ? "min7" : "min";
            return chord(NAMES[scale[k]], quality);
        };
        for (Json& b : t["bars"]) { b["chord"] = draw(); b.erase("change"); if (rng.next() < 0.33 && b.at("beats") == 4) b["change"] = { { "at", 2 }, { "chord", draw() } }; }
    };
    int songs = 0, rubbing = 0, resting = 0, halves = 0;
    for (const std::string style : { "funk", "blues", "rock", "dreamy", "psych", "reggae" }) for (const char* mode : { "major", "phrygian", "minor" }) for (int seed = 1; seed <= 20; ++seed) {
        Json t = keysSong(style, seed, "synth");
        inMode(t, seed * 5 % 12, mode, seed);
        t["tags"]["synths"] = Json::array();
        if (seed % 6 == 0) formOf(t, { part("verse", 8), part("break", 4), part("chorus", 8), part("outro", 4) }, 0.5, seed % 12 ? 0.4 : 0.8); // the band stops before a break
        const bool tagged = seed % 4 == 0, wide = tagged || style == "dreamy", bass = seed % 3 != 0;
        if (tagged) t["tags"]["synths"] = { "widePad" };
        if (!bass) t["bassOff"] = true;
        if (seed % 5 == 0) for (const char* field : { "band", "keys" }) t.erase(field);
        const auto events = [](const Json& song) { return btg::buildEvents(btg::normalizeTrack(song.dump())); };
        const auto plain = events(t);
        for (const char* job : { "follow", "stay" }) {
            ++songs;
            Json d = t;
            d["jobs"]["pad"] = job;
            const auto drone = events(d);
            const std::string name = style + " " + mode + " " + std::to_string(seed) + ", " + job + ": ";
            const auto others = [](const Events& all) { Events out; for (const btg::Event& e : all) if (e.layer != "pad") out.push_back(e); return btg::eventsJson(out); };
            check(others(plain) == others(drone), name + "another layer plays something else");
            const int low = bass ? 45 : 28, key = pcOf(d.at("key").at("root")), fifth = (key + 7) % 12;
            // what sounds at each chord: its events, and until when
            std::vector<const btg::Event*> chords;
            for (const btg::Event& e : drone) if (e.type == btg::Event::Type::chord) chords.push_back(&e);
            bool place = true, tones = true, gaps = true, quiet = true, rest = true;
            const double end = drone.empty() ? 0 : [&] { double last = 0; for (const btg::Event& e : drone) if (e.type == btg::Event::Type::note) last = std::max(last, e.t + e.dur); return last; }();
            const auto places = placesOf(t);
            const BandPlan plan = planOf(d);
            for (size_t i = 0; i < chords.size(); ++i) {
                const btg::Event& c = *chords[i];
                const double from = c.t, to = i + 1 < chords.size() ? chords[i + 1]->t : end;
                halves += c.beat.value_or(0) > 0;
                std::map<int, const btg::Event*> now; // what sounds in the chord's middle; a drone that keeps its tones over a split bar strikes once
                const double at = from + std::min(0.05, (to - from) / 2);
                for (const btg::Event& e : drone) if (e.layer == "pad" && e.t <= at && e.t + e.dur > at) now[e.midi] = &e;
                const auto& p = places[static_cast<size_t>(c.bar)];
                const bool stops = (plan && plan.bars[static_cast<size_t>(c.bar)].end == "stop") || (p.bar == p.bars - 1 && c.bar + 1 < static_cast<int>(places.size()) && places[static_cast<size_t>(c.bar + 1)].kind == "break");
                if (now.empty()) { gaps = gaps && stops && c.beat.value_or(0) >= 2; continue; } // a stop of two beats takes the second chord with it
                const int root = std::string(job) == "stay" ? key : pcOf(c.chordRoot), lowest = now.begin()->first;
                place = place && lowest >= low && lowest < low + 12 && now.rbegin()->first <= lowest + 12;
                std::set<int> sounding;
                bool rough = false, rubs = false;
                for (const int m : chordTones(Chord { c.chordRoot, c.chordQuality }, 3)) sounding.insert(m % 12);
                const auto against = [&](int pc) { return sounding.count((pc + 1) % 12) || (sounding.count((pc + 11) % 12) && !sounding.count(pc)); };
                rough = std::string(job) == "stay" && against(key);
                rubs = against(fifth);
                rubbing += rough;
                resting += std::string(job) == "stay" && rubs;
                std::set<int> want { root };
                if (std::string(job) == "stay" && !rubs) want.insert(fifth);
                std::set<int> have;
                for (const auto& [midi, e] : now) have.insert(midi % 12);
                tones = tones && have == want && lowest % 12 == root && now.size() == (std::string(job) == "stay" ? want.size() : wide ? 2u : 1u);
                // the root is quieter by half where it rubs, against the same part's other bars
                for (size_t j = 0; j < i; ++j) if (places[static_cast<size_t>(chords[j]->bar)].part == p.part && p.kind != "build" && p.kind != "outro") {
                    for (const btg::Event& e : drone) if (e.layer == "pad" && e.midi == lowest && e.t <= chords[j]->t + 0.001 && e.t + e.dur > chords[j]->t + 0.001) {
                        std::set<int> then;
                        for (const int m : chordTones(Chord { chords[j]->chordRoot, chords[j]->chordQuality }, 3)) then.insert(m % 12);
                        const bool was = std::string(job) == "stay" && (then.count((key + 1) % 12) || (then.count((key + 11) % 12) && !then.count(key)));
                        const double ratio = now.begin()->second->vel / e.vel;
                        quiet = quiet && std::abs(ratio - (rough == was ? 1 : rough ? 0.5 : 2)) < 0.12;
                    }
                }
                // no gap up to the next chord, but where the band stops
                double until = from;
                for (const btg::Event& e : drone) if (e.layer == "pad" && e.midi == lowest && e.t <= until + 1e-4) until = std::max(until, e.t + e.dur);
                gaps = gaps && (stops || until >= to - 1e-3);
                if (stops) for (const btg::Event& e : drone) if (e.layer == "pad" && e.bar == c.bar) rest = rest && e.t + e.dur <= from + (4 - c.beat.value_or(0)) * 60 / t.at("bpm").get<double>() - 0.9 * 60 / t.at("bpm").get<double>();
            }
            check(place, name + "the lowest tone lies outside its octave");
            check(tones, name + "other tones than the root (and the key's fifth)");
            check(quiet, name + "a root that rubs is not half as loud");
            check(gaps, name + "a gap where the band does not stop");
            check(rest, name + "a tone sounds into the band's stop");
            // the Model D gives each new tone the nearest one that lies, in the events' order: the octave slides as far as the root, not across it
            std::map<double, std::vector<int>> strikes;
            for (const btg::Event& e : drone) if (e.layer == "pad") strikes[e.t].push_back(e.midi);
            std::vector<int> lying;
            int farthest = 0;
            for (const auto& [at, now] : strikes) {
                if (lying.size() == now.size()) {
                    std::vector<int> left = lying;
                    for (const int m : now) {
                        const auto near = std::min_element(left.begin(), left.end(), [&](int x, int y) { return std::abs(x - m) < std::abs(y - m); });
                        farthest = std::max(farthest, std::abs(*near - m));
                        left.erase(near);
                    }
                }
                lying = now;
            }
            check(farthest <= 11, name + "a tone slides over " + std::to_string(farthest) + " semitones");
        }
    }
    std::printf("drone: %d songs, the root rubs under %d chords, the fifth rests under %d, %d second halves\n", songs, rubbing, resting, halves);
    check(rubbing > 100 && resting > 100 && halves > 100, "hardly a chord that rubs, or a split bar");
}
void waySessionChecks() {
    std::map<std::string, int> seen;
    // "Akkorde": the chord instrument alone lets a progression be heard, whatever the song's guitar plays
    for (const auto& [style, ways] : OWN_WAYS) for (int variant = 1; variant <= 60; ++variant) {
        Played song(style, variant);
        song.act({ { "action", "setRhythmKnob" }, { "knob", "fullness" }, { "value", 50 } }); // below, the knob itself leaves single strings of a strike
        const std::string track = song.session.previewTrack(R"({"kind":"progression"})");
        const BandPlan inSong = btg::bandOf(song.session.track()), alone = btg::bandOf(track);
        ++seen[style + (std::any_of(inSong.bars.begin(), inSong.bars.end(), [](const BandBar& b) { return !b.line.empty(); }) ? " line" : " chords")];
        if (std::any_of(alone.bars.begin(), alone.bars.end(), [](const BandBar& b) { return !b.picks.empty(); })) { ++seen["picks"]; continue; } // a broken chord lets all its tones be heard
        std::vector<std::map<int, std::set<int>>> bars(Json::parse(track).at("bars").size());
        for (const btg::Event& e : btg::buildSong(track).events) if (e.layer == "chords" && e.midi && e.art != "chuck") bars[static_cast<size_t>(e.bar)][stepOf(e)].insert(e.midi);
        check(std::all_of(bars.begin(), bars.end(), [](const auto& bar) { return std::any_of(bar.begin(), bar.end(), [](const auto& at) { return at.second.size() >= 2; }); }),
              song.name + "listening to the progression strikes no chord in a bar");
    }
    check(seen["funk line"] > 5 && seen["blues line"] > 1, "no song with single tones: this check checks nothing");
    // the rhythm of another song, also of one from before the plan, leaves a new blues its way
    for (const char* other : { "rock", "funk", "" }) for (const int variant : { 3, 9, 10 }) {
        Played song("blues", variant);
        const Json open { { "track", Json::parse(song.session.state()).at("track") }, { "style", "blues" } };
        const Json rhythm = *other ? captureParts(Json { { "track", Json::parse(Played(other, 17).session.state()).at("track") }, { "style", other } }, Json::array({ "rhythm" })) : Json { { "rhythm", { { "complexity", 0.5 } } } };
        const BandPlan now = btg::bandOf(btg::normalizeTrack(applyParts(open, rhythm).at("session").at("track").dump()));
        check(now && now.bars[0].way == btg::bandOf(song.session.track()).bars[0].way, song.name + "the rhythm of " + (*other ? other : "an older song") + " takes its way");
    }
    // a blues in 3/4 or 5/4 has no plan and shuffles as it did with the tag swing; funk does not
    for (const auto& [style, ways] : OWN_WAYS) for (const char* meter : { "3/4", "5/4" }) for (const int variant : { 6, 17, 42 }) {
        Played song(style, variant);
        song.act({ { "action", "setMeter" }, { "meter", meter } });
        const auto offbeat = [&] { // where the second eighth of a beat lies
            const Json t = Json::parse(song.session.track());
            const double beat = 60 / t.at("bpm").get<double>();
            std::vector<double> at;
            for (const btg::Event& e : btg::buildSong(t.dump()).events) if ((e.layer == "drums" || e.layer == "bass" || e.layer == "chords") && e.beat && stepOf(e) % 4 == 2) at.push_back(e.t / beat - std::floor(e.t / beat));
            std::sort(at.begin(), at.end());
            return at.empty() ? 0.0 : at[at.size() / 2];
        };
        const std::string name = song.name + meter + ": ";
        const auto is = [&](bool shuffles, const std::string& how) { const double at = offbeat(); check(at > 0 && std::abs(at - (shuffles ? 0.65 : 0.5)) < 0.03, name + how + "the second eighth lies at " + std::to_string(at)); };
        const auto toggle = [&](const char* category, const char* tag) {
            const double before = offbeat();
            const auto change = song.act({ { "action", "toggleTag" }, { "category", category }, { "tag", tag } });
            check(std::abs(offbeat() - before) < 0.05 || change.events || change.restart, name + tag + " changes the shuffle, the engine is not told");
        };
        const bool blues = style == "blues";
        check(!btg::bandOf(song.session.track()), name + "has a plan");
        is(blues, "");
        toggle("rhythm", "straight");
        is(false, "straight, ");
        toggle("rhythm", "straight");
        toggle("rhythm", "swing");
        is(true, "swing, ");
        toggle("rhythm", "swing");
        for (const char* tag : { "driving", "halftime" }) { toggle("drums", tag); is(false, std::string(tag) + ", "); toggle("drums", tag); }
        if (blues) for (const auto& [category, tag] : { std::pair("chordSound", "mellow"), std::pair("bassSound", "round"), std::pair("chordSound", "mellow"), std::pair("bassSound", "round") }) toggle(category, tag);
        is(blues, "as at first, ");
    }
}

// Where the chords that sound differ from the plan's: a picked bar plays its picks; a struck one plays, `strikes`, just its strikes, else it is no broken chord of one tone at a time.
std::string besideThePlan(const Events& all, const BandPlan& plan, bool strikes) {
    std::map<int, std::map<int, int>> tones; // bar, step: how many
    for (const btg::Event& e : all) if (e.layer == "chords" && e.type == btg::Event::Type::note) ++tones[e.bar][static_cast<int>(std::lround(*e.beat * 4))];
    int struck = 0, single = 0;
    for (size_t i = 0; i + 2 < plan.bars.size(); ++i) {
        const BandBar& b = plan.bars[i];
        std::vector<int> steps;
        int most = 0;
        for (const auto& [step, n] : tones[static_cast<int>(i)]) { steps.push_back(step); most = std::max(most, n); }
        if (!b.end.empty()) continue;
        if ((!b.picks.empty() || strikes) && steps != struckOf(b)) return "the chords do not play the plan in bar " + std::to_string(i);
        if (b.picks.empty()) { struck += !steps.empty(); single += most == 1 && steps.size() > 5; }
    }
    return single * 2 > struck ? "the chords are broken in " + std::to_string(single) + " of " + std::to_string(struck) + " bars the plan strikes" : "";
}

// ---------- synthwave (docs/superpowers/plans/2026-12-26-synthwave.md) ----------
const std::map<BandWay, double> SYNTH_WAYS { { BandWay::cruising, 0.4 }, { BandWay::galloping, 0.35 }, { BandWay::machine, 0.25 } };
const std::vector<int> OFFBEATS { 2, 6, 10, 14 };
std::vector<int> everyStep() { std::vector<int> out(16); for (int s = 0; s < 16; ++s) out[static_cast<size_t>(s)] = s; return out; }

void synthwavePlanChecks() {
    using enum BandWay;
    const auto wayWith = [&](const std::function<void(Json&)>& change) { Json t = songOf("synthwave", 17); change(t); const BandPlan plan = planOf(t); return plan ? plan.bars[0].way : none; };
    const BandWay own = wayWith([](Json&) {});
    check(own >= cruising && own <= machine, "no plan");
    if (own < cruising) return;
    // the number is the style: no tag makes it another one, and no other number has its plan
    for (const auto& [category, tag] : { std::pair("mood", "dreamy"), std::pair("mood", "psychedelic"), std::pair("mood", "dark"), std::pair("rhythm", "funky"), std::pair("rhythm", "swing"), std::pair("rhythm", "syncopated"),
             std::pair("drums", "halftime"), std::pair("drums", "loose"), std::pair("chordSound", "ringing"), std::pair("chordSound", "mellow"), std::pair("bassSound", "round"), std::pair("bassSound", "plucky") })
        check(wayWith([&, c = category, g = tag](Json& t) { t["tags"][c] = Json::array({ g }); }) == own, std::string("another plan with the tag ") + tag);
    for (const int band : { 0, 1, 2, 3, 4, 5, 7, 8 }) { const BandWay other = wayWith([&](Json& t) { if (band) t["band"] = band; else t.erase("band"); }); check(other < cruising || other > machine, "its plan with the field at " + std::to_string(band)); }
    for (const auto& [beats, unit] : { std::pair(3, 4), std::pair(6, 8) }) {
        Json t = songOf("synthwave", 17);
        t["meter"] = { beats, unit };
        for (Json& b : t["bars"]) b["beats"] = unit == 8 ? 2 : 3;
        check(!planOf(t) && !btg::buildEvents(btg::normalizeTrack(t.dump())).empty(), "a plan in another meter, or nothing plays");
    }
    std::map<BandWay, int> count;
    std::map<std::string, int> seen;
    for (int seed = 1; seed <= 400; ++seed) for (const double bpm : { 104.0, 128.0 }) for (const bool arpeggio : { true, false }) {
        Json t = songOf("synthwave", seed);
        t["bpm"] = bpm;
        t["complexity"] = seed % 3 / 2.0;
        t["tags"]["synths"] = arpeggio ? Json { "arpeggio" } : Json::array();
        formOf(t, { part("verse", 6), part("chorus", 6), part("bridge", 6) }, 0.5, 0);
        const std::string name = "synthwave " + std::to_string(seed) + ", " + std::to_string(static_cast<int>(bpm)) + (arpeggio ? ", arpeggio: " : ": ");
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        if (bpm < 120 && arpeggio) ++count[way];
        check(way == btg::detail::synthwaveWay(static_cast<uint32_t>(seed)), name + "the session would think of another way");
        bool kick = true, snare = true, cymbals = true, chords = true, bass = true, alone = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const bool chorus = i >= 6 && i < 12, first = i % 6 == 0 && i > 0;
            const std::vector<std::vector<int>> usual = way == cruising ? std::vector<std::vector<int>> { { 0, 8 }, { 0, 6, 8 }, { 0, 8, 10 }, QUARTERS } : way == galloping ? std::vector<std::vector<int>> { QUARTERS }
                                                                       : std::vector<std::vector<int>> { QUARTERS, { 0, 6, 10 }, { 0, 3, 8, 10 } };
            kick = kick && std::find(usual.begin(), usual.end(), b.kick) != usual.end() && (b.kick == plan.bars[0].kick || (chorus && b.kick == QUARTERS)) && (way != machine || !chorus || b.kick == QUARTERS);
            if (way == machine && i == 0) { seen["machine on the floor"] += b.kick == QUARTERS; ++seen["machine"]; }
            snare = snare && b.snare == std::vector<int> { 4, 12 } && b.ghosts.empty();
            const std::vector<int> time = plus(b.cymbals, first ? std::vector<int> { 0 } : std::vector<int> {}), offbeats = plus(OFFBEATS, first ? std::vector<int> { 0 } : std::vector<int> {});
            cymbals = cymbals && b.cymbal == "hat" && (time == EIGHTHS || (time == QUARTERS && way == cruising) || (time == offbeats && way != cruising) || (time == everyStep() && bpm <= 120 && way != machine))
                && (b.open.empty() || (b.open == OFFBEATS && way != cruising && time == offbeats) || (b.half && b.open == std::vector<int> { 14 })) && within(b.open, b.cymbals);
            if (bpm < 120) ++seen[time == EIGHTHS ? "eighths" : time == QUARTERS ? "quarters" : time == everyStep() ? "sixteenths" : "offbeats"];
            const std::vector<int> struck = struckOf(b);
            chords = chords && has(struck, 0) && b.picks.empty() != b.chords.empty() && (arpeggio || b.picks.empty()) && has(b.strong, 0) && b.muted.empty() && b.low.empty() && b.stopped == (way == machine);
            if (!b.picks.empty()) {
                chords = chords && way != machine && struck == (way == cruising ? everyStep() : EIGHTHS);
                for (const auto& [step, tone] : b.picks) chords = chords && tone >= 0 && tone <= 3;
            } else chords = chords && struck.size() <= (way == cruising ? 2u : 6u) && (way == cruising || struck.size() >= 3);
            if (arpeggio) {
                const std::string where = std::to_string(static_cast<int>(way)) + (chorus ? " chorus" : " verse");
                seen[where] += !b.picks.empty();
                ++seen[where + " of"];
            }
            bass = bass && !b.bass.empty() && b.bass[0].step == 0 && b.bass[0].degree == "r";
            alone = alone && (b.end.empty() || (b.end == "drums" && i % 6 == 5));
        }
        check(kick, name + "another kick than its way's");
        check(snare, name + "another snare than on two and four");
        check(cymbals, name + "other cymbals than its way's, or faster than eight a second");
        check(chords, name + "the chords play another table");
        check(bass, name + "the bass line does not begin on the root");
        check(alone, name + "somebody but the drums ends a phrase");
    }
    for (const auto& [way, share] : SYNTH_WAYS) check(std::abs(count[way] / 400.0 - share) <= 0.07, "way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 400 variants");
    for (const char* time : { "eighths", "quarters", "sixteenths", "offbeats" }) check(seen[time] > 200, std::string("hardly a song with ") + time);
    const auto picked = [&](BandWay way, const char* where) { const std::string key = std::to_string(static_cast<int>(way)) + " " + where; return static_cast<double>(seen[key]) / seen[key + " of"]; };
    check(seen["machine on the floor"] > 0.5 * seen["machine"], "the rough way's kick is seldom on the floor");
    check(picked(cruising, "verse") == 1 && picked(cruising, "chorus") > 0.3 && picked(cruising, "chorus") < 0.5, "the cruising arpeggio lies elsewhere");
    check(picked(galloping, "verse") > 0.4 && picked(galloping, "verse") < 0.6 && picked(galloping, "chorus") == 0, "the galloping arpeggio lies elsewhere");
}

void synthwavePlayChecks() {
    using enum BandWay;
    const std::map<BandWay, std::set<std::string>> PATTERNS { { galloping, { "x.xxx.xxx.xxx.xx" } }, { machine, { "xxxxxxxxxxxxxxxx", "x.xxx.xxx.xxx.xx" } } }; // both gallops have one rhythm, and the machine's rests lie where the gallop's tones go on
    std::map<BandWay, std::set<std::string>> met;
    std::map<BandWay, std::set<KeyWay>> ways;
    int both = 0;
    for (int seed = 1; seed <= 120; ++seed) for (const std::string instrument : { "synth", "epiano", "organ", "guitar" }) {
        Json t = songOf("synthwave", seed, 0.5, 0);
        t["keys"] = 1;
        t["voices"]["chords"] = instrument == "guitar" ? Json { { "id", "sample" }, { "variant", "funk" } } : KEYS.at(instrument);
        const BandPlan plan = planOf(t);
        if (!plan) { check(false, "no plan"); return; }
        const BandWay way = plan.bars[0].way;
        t["jobs"] = { { "bass", way == cruising ? "seq8" : "seq16" } };
        const std::string name = "synthwave " + std::to_string(seed) + ", " + instrument + ": ";
        const Events all = btg::buildEvents(btg::normalizeTrack(t.dump()));
        // on the grid, until the looseness is turned over its middle
        const double step = 60 / t.at("bpm").get<double>() / 4;
        const auto off = [&](const Events& events) {
            double worst = 0;
            for (const btg::Event& e : events)
                if ((e.type == btg::Event::Type::note || e.type == btg::Event::Type::hit) && (e.layer == "drums" || e.layer == "bass" || e.layer == "chords")) worst = std::max(worst, std::fabs(e.t / step - std::lround(e.t / step)) * step);
            return worst;
        };
        check(off(all) < 0.0011, name + "a tone " + std::to_string(off(all) * 1000) + " ms beside the grid");
        if (seed <= 5) {
            Json u = t;
            u["loose"] = 0.0;
            check(off(btg::buildEvents(btg::normalizeTrack(u.dump()))) < 0.0011, name + "beside the grid with the looseness down");
            u["loose"] = 1.0;
            check(off(btg::buildEvents(btg::normalizeTrack(u.dump()))) > 0.004, name + "the looseness does nothing");
        }
        const bool rough = way == machine && instrument == "synth", riff = rough && btg::keysOf(btg::normalizeTrack(t.dump())).way == KeyWay::riff; // a riff's single tones on every eighth are no broken chord
        if (const std::string beside = besideThePlan(all, plan, instrument == "guitar" || (instrument == "synth" && way == galloping)); !riff && !beside.empty()) check(false, name + beside);
        std::map<int, std::set<std::string>> odd; // who plays between the eighths
        std::map<int, std::string> bars;
        std::map<int, std::set<int>> strikes; // of the chords
        std::map<std::pair<int, int>, const btg::Event*> picks;
        for (const btg::Event& e : all) {
            if (e.type != btg::Event::Type::note || (e.layer != "bass" && e.layer != "chords")) continue;
            const int s = static_cast<int>(std::lround(*e.beat * 4));
            if (s % 2) odd[e.bar].insert(e.layer);
            if (e.layer == "chords") strikes[e.bar].insert(s);
            if (e.layer == "bass") { std::string& bar = bars[e.bar]; bar.resize(16, '.'); bar[static_cast<size_t>(s)] = 'x'; }
            else if (instrument == "synth" && !plan.bars[static_cast<size_t>(e.bar)].picks.empty()) check(e.dur < (way == cruising ? 1.05 : 2.05) * step, name + "the arpeggio's tones run into each other");
        }
        for (const auto& [bar, who] : odd) both += who.size() > 1;
        if (rough) { // it drives: a riff runs on nearly every eighth, a figure strikes three times at least
            const size_t least = riff ? 5 : 3;
            for (size_t i = 0; i < plan.bars.size(); ++i) if (plan.bars[i].end.empty()) check(strikes[static_cast<int>(i)].size() >= least, name + "only " + std::to_string(strikes[static_cast<int>(i)].size()) + " strikes in bar " + std::to_string(i));
        }
        if (way != cruising) for (const auto& [bar, played] : bars) { check(PATTERNS.at(way).count(played) > 0, name + "another pattern than its way's: " + played); met[way].insert(played); }
        if (instrument == "synth") ways[way].insert(btg::keysOf(btg::normalizeTrack(t.dump())).way);
        for (const char* layer : { "chords", "bass", "drums" }) check(std::any_of(all.begin(), all.end(), [&](const btg::Event& e) { return e.layer == layer; }), name + layer + " is silent");
    }
    check(both == 0, "bass and chords both run in sixteenths in " + std::to_string(both) + " bars");
    check(met == PATTERNS, "a pattern of the bass never comes");
    const std::map<BandWay, std::set<KeyWay>> want { { cruising, { KeyWay::lie } }, { galloping, { KeyWay::figure } }, { machine, { KeyWay::riff, KeyWay::figure } } };
    check(ways == want, "the synth plays other ways");
}

// ---------- ballad (docs/superpowers/plans/2026-12-26-ballad.md) ----------
const std::map<BandWay, double> BALLAD_WAYS { { BandWay::laid, 0.4 }, { BandWay::plucked, 0.2 }, { BandWay::strummed, 0.2 }, { BandWay::grand, 0.2 } }; // by the rules 11
// the laid chord (docs/superpowers/plans/2026-12-31-hall-je-instrument.md, Task 4): step and tone, 0 the lowest; the second for every fourth bar of a part
const std::vector<std::pair<int, int>> LAID { { 0, 0 }, { 2, 1 }, { 3, 2 }, { 3, 3 }, { 5, 1 }, { 6, 2 }, { 7, 3 } };
const std::vector<std::pair<int, int>> LAID_FOURTH { { 0, 0 }, { 2, 1 }, { 3, 2 }, { 3, 3 }, { 6, 1 }, { 7, 2 }, { 12, 3 }, { 14, 2 } };
const std::vector<std::vector<int>> BALLAD_KICKS { { 0, 8 }, { 0, 6, 8 }, { 0, 7, 8 }, { 0, 8, 10 }, { 0, 7, 8, 10 }, { 0, 8, 14 } };

void balladPlanChecks() {
    using enum BandWay;
    const auto wayWith = [&](const std::function<void(Json&)>& change) { Json t = songOf("ballad", 17); change(t); const BandPlan plan = planOf(t); return plan ? plan.bars[0].way : none; };
    const BandWay own = wayWith([](Json&) {});
    check(own >= laid && own <= grand, "no plan");
    if (own < laid) return;
    // the number is the style: no tag makes it another one, and no other number has its plan
    for (const auto& [category, tag] : { std::pair("mood", "dreamy"), std::pair("mood", "psychedelic"), std::pair("mood", "dark"), std::pair("rhythm", "funky"), std::pair("rhythm", "swing"), std::pair("rhythm", "syncopated"),
             std::pair("drums", "halftime"), std::pair("drums", "loose"), std::pair("chordSound", "ringing"), std::pair("chordSound", "mellow"), std::pair("bassSound", "round"), std::pair("bassSound", "plucky") })
        check(wayWith([&, c = category, g = tag](Json& t) { t["tags"][c] = Json::array({ g }); }) == own, std::string("another plan with the tag ") + tag);
    for (const int band : { 0, 1, 2, 3, 4, 5, 6, 8, 9, 10 }) { const BandWay other = wayWith([&](Json& t) { if (band) t["band"] = band; else t.erase("band"); }); check(other < laid || other > grand, "its plan with the field at " + std::to_string(band)); }
    for (const auto& [beats, unit] : { std::pair(3, 4), std::pair(6, 8) }) {
        Json t = songOf("ballad", 17);
        t["meter"] = { beats, unit };
        for (Json& b : t["bars"]) b["beats"] = unit == 8 ? 2 : 3;
        check(!planOf(t) && !btg::buildEvents(btg::normalizeTrack(t.dump())).empty(), "a plan in another meter, or nothing plays");
    }
    std::map<BandWay, int> count;
    std::map<std::string, int> seen;
    for (int seed = 1; seed <= 400; ++seed) for (const double bpm : { 72.0, 120.0 }) {
        Json t = songOf("ballad", seed);
        t["bpm"] = bpm;
        t["complexity"] = seed % 3 / 2.0;
        formOf(t, { part("verse", 6), part("chorus", 6), part("bridge", 6) }, 0.5, 0);
        const std::string name = "ballad " + std::to_string(seed) + ", " + std::to_string(static_cast<int>(bpm)) + ": ";
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        if (bpm < 80) ++count[way];
        bool kick = true, snare = true, cymbals = true, chords = true, bass = true, alone = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const bool chorus = i >= 6 && i < 12, first = i % 6 == 0 && i > 0, waits = way == grand && !chorus;
            kick = kick && std::find(BALLAD_KICKS.begin(), BALLAD_KICKS.end(), b.kick) != BALLAD_KICKS.end() && (way == grand ? (b.kick == BALLAD_KICKS[0]) == !chorus : b.kick == plan.bars[0].kick);
            snare = snare && b.snare == std::vector<int> { 4, 12 } && b.ghosts.empty();
            const std::vector<int> time = plus(b.cymbals, first ? std::vector<int> { 0 } : std::vector<int> {});
            cymbals = cymbals && (chorus ? b.cymbal == "ride" || b.cymbal == (way == grand ? "hatHalf" : "hat") : b.cymbal == "hat") && b.open.empty()
                && (time == EIGHTHS || time == QUARTERS || (time == everyStep() && bpm <= 80 && b.cymbal == "hat"));
            if (bpm < 80 && b.cymbal == "hat") ++seen[time == EIGHTHS ? "eighths" : time == QUARTERS ? "quarters" : "sixteenths"];
            if (chorus) { seen["ride"] += b.cymbal == "ride"; ++seen["ride of"]; }
            const std::vector<int> struck = struckOf(b);
            chords = chords && b.picks.empty() != b.chords.empty() && has(struck, 0) && has(b.strong, 0) && b.muted.empty() && b.low.empty() && !b.stopped;
            if (way == laid) chords = chords && b.picks == (i % 6 == 3 ? LAID_FOURTH : LAID); // in the chorus as in the verse
            else if (!b.picks.empty()) {
                chords = chords && way != strummed && (way == plucked || waits) && (struck == EIGHTHS || (struck == everyStep() && way == plucked && bpm < 90));
                if (bpm < 80 && way == plucked) ++seen[struck == EIGHTHS ? "picked eighths" : "picked sixteenths"];
                for (const auto& [step, tone] : b.picks) chords = chords && tone >= 0 && tone <= 3;
            } else chords = chords && !waits && within(way == grand ? std::vector<int> { 0, 8 } : QUARTERS, struck) && struck.size() <= (way == grand ? 4u : 8u);
            if (way == plucked && chorus) { seen["picked chorus"] += !b.picks.empty(); ++seen["picked chorus of"]; }
            std::vector<int> tones;
            for (const auto& s : b.bass) tones.push_back(s.step);
            const std::vector<int> on = waits ? std::vector<int> { 0 } : b.kick;
            const bool runs = way == grand && chorus && tones == EIGHTHS;
            bass = bass && b.bass[0].step == 0 && b.bass[0].degree == "r" && (runs || tones == on || (tones.back() == 14 && tones == plus(on, { 14 }) && (b.bass.back().degree == "ap" || has(on, 14))));
            for (const auto& s : b.bass) bass = bass && s.len > 0.9;
            if (way == grand && chorus) { seen["runs"] += runs; ++seen["runs of"]; }
            seen["other tone"] += std::any_of(b.bass.begin(), b.bass.end(), [](const auto& s) { return s.degree != "r"; });
            alone = alone && (b.end.empty() || (b.end == "drums" && i % 6 == 5));
        }
        check(kick, name + "another kick than its way's");
        check(snare, name + "another snare than on two and four");
        check(cymbals, name + "other cymbals than its way's, or sixteenths too fast");
        check(chords, name + "the chords play another table");
        check(bass, name + "the bass does not lie on the kick");
        check(alone, name + "somebody but the drums ends a phrase");
    }
    const auto share = [&](const char* what) { return static_cast<double>(seen[what]) / seen[std::string(what) + " of"]; };
    for (const auto& [way, part] : BALLAD_WAYS) check(std::abs(count[way] / 400.0 - part) <= 0.07, "way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 400 variants");
    for (const char* time : { "eighths", "quarters", "sixteenths", "picked eighths", "picked sixteenths", "other tone" }) check(seen[time] > 200, std::string("hardly a song with ") + time);
    check(share("ride") > 0.38 && share("ride") < 0.54, "the ride in " + std::to_string(share("ride")) + " of the choruses");
    check(share("picked chorus") > 0.25 && share("picked chorus") < 0.45 && share("runs") > 0.38 && share("runs") < 0.62, "a chorus is picked, or its bass runs, more or less often than it should");
}

// A session keeps the events it plays while the tempo changes, unless planKey says that the plan is another one: so it has to see every tempo a plan changes at.
void tempoChecks() {
    for (const auto& [style, parts] : styles) for (int seed = 1; seed <= 24; ++seed) {
        Json t = songOf(style, seed);
        formOf(t, { part("verse", 4), part("chorus", 4) }, 0.5, 0);
        const auto at = [&](int bpm) { t["bpm"] = bpm; return std::pair(planOf(t).bars, planKey(t)); };
        auto before = at(40);
        for (int bpm = 41; bpm <= 200; ++bpm) {
            auto now = at(bpm);
            check(now.first == before.first || now.second != before.second, style + " " + std::to_string(seed) + ": another plan from " + std::to_string(bpm) + " bpm on, and planKey does not see it");
            before = std::move(now);
        }
    }
}

// The laid chord: the guitar puts its tones down from below in the first half of the bar and lets them ring.
void balladLaidChecks() {
    using enum BandWay;
    std::vector<int> laidSeeds;
    for (int seed = 1; seed <= 40 && laidSeeds.size() < 8; ++seed) if (planOf(songOf("ballad", seed)).bars[0].way == laid) laidSeeds.push_back(seed);
    check(laidSeeds.size() == 8, "hardly a laid song");
    for (const int seed : laidSeeds) {
        const std::string name = "laid ballad " + std::to_string(seed) + ": ";
        for (const int at : { 1, 2, 3 }) { // with a second chord: the tones before it, then its own from below, as many as the bar holds
            Json t = songOf("ballad", seed);
            for (Json& bar : t["bars"]) bar["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
            formOf(t, { part("verse", 8) }, 0.5, 0);
            const BandPlan plan = planOf(t);
            for (size_t i = 0; i < plan.bars.size(); ++i) {
                std::vector<std::pair<int, int>> want;
                for (const auto& tone : i % 4 == 3 ? LAID_FOURTH : LAID) if (tone.first < at * 4) want.push_back(tone);
                for (int k = 0; k < 4 && at * 4 + k < 16; ++k) want.push_back({ at * 4 + k, k });
                check(plan.bars[i].picks == want, name + "other tones with a second chord on beat " + std::to_string(at) + " in bar " + std::to_string(i));
            }
        }
        // every tone rings to the end of its bar (or of the part), and the first is the lowest
        Json t = songOf("ballad", seed, 0.5, 0);
        const BandPlan plan = planOf(t);
        const Events all = btg::buildEvents(btg::normalizeTrack(t.dump()));
        const double bar = 4 * 60 / t.at("bpm").get<double>();
        std::map<int, std::vector<const btg::Event*>> tones;
        for (const btg::Event& e : all) if (e.layer == "chords" && e.type == btg::Event::Type::note) tones[e.bar].push_back(&e);
        int rung = 0;
        for (size_t i = 0; i + 2 < plan.bars.size(); ++i) {
            if (!plan.bars[i].end.empty()) continue;
            const auto& played = tones[static_cast<int>(i)];
            check(played.size() == plan.bars[i].picks.size(), name + std::to_string(played.size()) + " tones in bar " + std::to_string(i));
            for (const btg::Event* e : played) {
                rung += e->ring && e->t + e->dur > bar * static_cast<double>(i + 1) - 0.1;
                check(e->dur > 0.05, name + "a tone without a length in bar " + std::to_string(i));
                check(e->midi >= played.front()->midi, name + "a tone below the first in bar " + std::to_string(i));
                if (!(e->ring && e->t + e->dur > bar * static_cast<double>(i + 1) - 0.1)) check(false, name + "a tone does not ring out in bar " + std::to_string(i));
            }
        }
        check(rung > 100, name + "hardly a tone rings");
        // before a stop too: every tone holds until its chord ends or the band stops
        for (const int at : { 0, 1, 2 }) {
            Json u = songOf("ballad", seed);
            if (at) for (Json& one : u["bars"]) one["change"] = { { "at", at }, { "chord", chord("B", "min7") } };
            formOf(u, { part("verse", 8), part("break", 4), part("chorus", 8) }, 0.5, 0);
            const double beat = 60 / u.at("bpm").get<double>(), stop = 31 * beat, change = at ? (28 + at) * beat : stop;
            int before = 0;
            for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(u.dump()))) {
                if (e.layer != "chords" || e.type != btg::Event::Type::note || e.bar != 7) continue;
                const double end = *e.beat < at ? change : stop;
                ++before;
                check(std::abs(e.t + e.dur - end) < 0.1, name + "before the stop a tone ends " + std::to_string(end - e.t - e.dur) + " s early, second chord on beat " + std::to_string(at));
            }
            check(before >= 4, name + "hardly a tone before the stop");
        }
        // a part set to strike strikes whole chords
        t["form"]["sections"][2]["attack"] = "strum"; // the chorus, bars 16 to 23
        const BandPlan struck = planOf(t);
        for (size_t i = 0; i < struck.bars.size(); ++i) check((i >= 16 && i < 24) == struck.bars[i].picks.empty(), name + "bar " + std::to_string(i) + " with the chorus set to strike");
        // another instrument picks, and the band around it plays the same
        for (const auto& [id, voice] : KEYS) {
            Json keys = songOf("ballad", seed, 0.5, 0);
            keys["voices"]["chords"] = voice;
            const BandPlan other = planOf(keys);
            bool same = other.bars[0].way == plucked;
            for (size_t i = 0; i < plan.bars.size() && same; ++i) {
                const BandBar &a = plan.bars[i], &b = other.bars[i];
                same = a.kick == b.kick && a.snare == b.snare && a.cymbal == b.cymbal && a.cymbals == b.cymbals && a.bass == b.bass && a.end == b.end;
            }
            check(same, name + "with " + id + " no picked chords, or another band around them");
        }
    }
    for (int seed = 1; seed <= 200; ++seed) { Json t = songOf("ballad", seed); t["band"] = 7; check(planOf(t).bars[0].way >= plucked, "a song with the rules 7 lays its chords, variant " + std::to_string(seed)); }
}

// Songs saved with the rules 7 play as they did before the rules 11: the notes of forty, as one checksum.
void balladOldChecks() {
    btg::test::Fnv sum;
    for (int seed = 1; seed <= 40; ++seed) {
        Json t = songOf("ballad", seed);
        t["band"] = 7;
        t["keys"] = 1;
        t["bpm"] = 62 + seed % 5 * 5;
        t["tags"] = { { "drums", Json::array() }, { "bass", { "calm" } }, { "synths", { "widePad" } }, { "rhythm", Json::array() }, { "mood", Json::array() }, { "development", { "buildsSlowly" } }, { "drumSound", { "roomy" } },
                      { "bassSound", { "round" } }, { "chordSound", { "chorused" } }, { "padSound", { "swelling" } } };
        for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(t.dump()))) {
            sum.str(e.layer);
            sum.str(e.name);
            sum.i64(e.midi);
            for (const double v : { std::round(e.t * 1e6), std::round(e.dur * 1e6), std::round(e.vel * 1e6) }) sum.f64(v);
        }
    }
    check(sum.hex() == "d6710bf63b3c356e", "the forty songs with the rules 7 play other notes than before: " + sum.hex());
}

void balladPlayChecks() {
    std::map<std::string, std::set<KeyWay>> ways;
    int sticks = 0, thinner = 0, songs = 0;
    for (int seed = 1; seed <= 100; ++seed) for (const std::string instrument : { "guitar", "synth", "epiano", "organ" }) {
        Json t = songOf("ballad", seed, 0.5, 0);
        t["keys"] = 1;
        if (instrument != "guitar") t["voices"]["chords"] = KEYS.at(instrument);
        const BandPlan plan = planOf(t);
        const std::string name = "ballad " + std::to_string(seed) + ", " + instrument + ": ";
        const Events all = btg::buildEvents(btg::normalizeTrack(t.dump()));
        for (const char* layer : { "chords", "bass", "drums", "pad" }) check(std::any_of(all.begin(), all.end(), [&](const btg::Event& e) { return e.layer == layer; }), name + layer + " is silent");
        if (const std::string beside = instrument == "guitar" ? besideThePlan(all, plan, true) : ""; !beside.empty()) check(false, name + beside);
        std::map<int, int> strikes; // of the chords, by bar
        for (const btg::Event& e : all) {
            sticks += e.layer == "drums" && e.name == "sideStick";
            if (e.layer == "chords" && e.type == btg::Event::Type::note) ++strikes[e.bar];
        }
        if (instrument != "guitar" && btg::keysOf(btg::normalizeTrack(t.dump())).way != KeyWay::broken) { // a way of whole chords is played as one
            std::map<int, std::map<double, int>> tones; // by bar and beat
            for (const btg::Event& e : all) if (e.layer == "chords" && e.type == btg::Event::Type::note) ++tones[e.bar][std::round(*e.beat * 4)];
            const auto single = [](const auto& bar) { return bar.second.size() >= 5 && std::all_of(bar.second.begin(), bar.second.end(), [](const auto& strike) { return strike.second == 1; }); };
            const auto broken = std::count_if(tones.begin(), tones.end(), single);
            check(broken == 0, name + "single picked tones in " + std::to_string(broken) + " bars of a way of whole chords");
        }
        for (size_t i = 0; i < plan.bars.size(); ++i) check(strikes.count(static_cast<int>(i)) > 0 || instrument == "organ" || instrument == "synth" || i >= plan.bars.size() - 2, name + "no chord in bar " + std::to_string(i));
        if (instrument != "guitar") ways[instrument].insert(btg::keysOf(btg::normalizeTrack(t.dump())).way);
        if (instrument == "guitar" && plan.bars[0].way == BandWay::grand) { // the verse waits: bass tones in the first verse against the first chorus
            const auto tones = [&](int from, int to) { return std::count_if(all.begin(), all.end(), [&](const btg::Event& e) { return e.layer == "bass" && e.type == btg::Event::Type::note && e.bar >= from && e.bar < to; }) / double(to - from); };
            ++songs;
            thinner += tones(4, 16) < tones(16, 24);
        }
    }
    check(sticks == 0, "the snare is a stick " + std::to_string(sticks) + " times");
    check(songs > 15 && thinner == songs, "the grand verse has as many bass tones as its chorus in " + std::to_string(songs - thinner) + " of " + std::to_string(songs) + " songs");
    const std::map<std::string, std::set<KeyWay>> want { { "epiano", { KeyWay::figure, KeyWay::through, KeyWay::broken, KeyWay::hold } }, { "organ", { KeyWay::lie, KeyWay::stabs } }, { "synth", { KeyWay::broken, KeyWay::lie } } };
    check(ways == want, "the keys play other ways");
}

// ---------- LoFi (docs/superpowers/plans/2026-12-28-lofi.md) ----------
const std::map<BandWay, double> LOFI_WAYS { { BandWay::dusty, 0.4 }, { BandWay::sleepy, 0.3 }, { BandWay::jazzy, 0.3 } };
const std::map<BandWay, std::vector<std::vector<int>>> LOFI_KICKS { { BandWay::dusty, { { 0, 10 }, { 0, 7, 8, 10 }, { 0, 7, 8 }, { 0, 8, 10 }, { 0, 10, 15 } } }, { BandWay::sleepy, { { 0, 8 }, { 0, 10 }, { 0 } } },
                                                                   { BandWay::jazzy, { { 0, 10 }, { 0, 7, 10 }, { 0, 8 } } } };
Json lofiSong(int seed, double pauses = 0.4) {
    Json t = songOf("lofi", seed, 0.5, pauses);
    t["keys"] = 1;
    return t;
}

void lofiPlanChecks() {
    using enum BandWay;
    const auto wayWith = [&](const std::function<void(Json&)>& change) { Json t = lofiSong(17); change(t); const BandPlan plan = planOf(t); return plan ? plan.bars[0].way : none; };
    const BandWay own = wayWith([](Json&) {});
    check(own >= dusty, "no plan");
    if (own < dusty) return;
    for (const auto& [category, tag] : { std::pair("mood", "dreamy"), std::pair("mood", "psychedelic"), std::pair("mood", "dark"), std::pair("rhythm", "funky"), std::pair("rhythm", "swing"), std::pair("rhythm", "straight"),
             std::pair("rhythm", "syncopated"), std::pair("drums", "halftime"), std::pair("drums", "loose"), std::pair("chordSound", "ringing"), std::pair("chordSound", "mellow"), std::pair("bassSound", "round"), std::pair("bassSound", "plucky") }) {
        Json t = lofiSong(17), u = t;
        u["tags"][category] = Json::array({ tag });
        check(planOf(t).bars == planOf(u).bars, std::string("another plan with the tag ") + tag);
    }
    for (const int band : { 0, 1, 2, 3, 4, 5, 6, 7 }) check(wayWith([&](Json& t) { if (band) t["band"] = band; else t.erase("band"); }) < dusty, "its plan with the field at " + std::to_string(band));
    for (const auto& [beats, unit] : { std::pair(3, 4), std::pair(6, 8) }) {
        Json t = lofiSong(17);
        t["meter"] = { beats, unit };
        for (Json& b : t["bars"]) b["beats"] = unit == 8 ? 2 : 3;
        check(!planOf(t) && !btg::buildEvents(btg::normalizeTrack(t.dump())).empty(), "a plan in another meter, or nothing plays");
    }
    std::map<BandWay, int> count;
    std::map<std::string, int> seen;
    for (int seed = 1; seed <= 400; ++seed) {
        Json t = lofiSong(seed, 0);
        t["complexity"] = seed % 3 / 2.0;
        formOf(t, { part("verse", 6), part("chorus", 6), part("bridge", 6) }, 0.5, 0);
        const std::string name = "lofi " + std::to_string(seed) + ": ";
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        ++count[way];
        check(way == btg::detail::lofiWay(static_cast<uint32_t>(seed)), name + "the session would think of another way");
        const std::vector<std::vector<int>>& kicks = LOFI_KICKS.at(way);
        const std::vector<int> song = plan.bars[0].kick;
        std::set<std::vector<int>> times;
        bool kick = std::find(kicks.begin(), kicks.end(), song) != kicks.end(), snare = true, cymbals = true, chords = true, bass = true, ends = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const bool chorus = i >= 6 && i < 12, first = i % 6 == 0 && i > 0, last = i == 5 || i == 11;
            const auto early = [&](std::vector<int> list) { if (last) std::erase_if(list, [](int s) { return s >= 12; }); return list; };
            kick = kick && b.kick == early(song);
            ends = ends && b.end.empty() && b.fillBeats == 0;
            if (last) { // the drums rest on the four, or the snare alone plays it
                const bool rests = b.snare == std::vector<int> { 4 };
                ends = ends && (rests || b.snare == std::vector<int> { 4, 12, 15 }) && b.ghosts == early(b.ghosts);
                seen["rests"] += rests;
                ++seen["rests of"];
            } else {
                snare = snare && b.snare == std::vector<int> { 4, 12 } && (way == jazzy ? !b.ghosts.empty() && b.ghosts.size() <= 2 && within(b.ghosts, { 7, 9, 15 }) : b.ghosts.empty());
                times.insert(plus(b.cymbals, first ? std::vector<int> { 0 } : std::vector<int> {}));
            }
            cymbals = cymbals && b.cymbal == (way == jazzy && i >= 6 ? "ride" : "hat") && b.open.empty() && (!last || b.cymbals == early(b.cymbals));
            chords = chords && b.picks.empty() && has(b.chords, 0) && b.strong == std::vector<int> { 0 } && b.muted.empty() && b.low.empty() && !b.stopped;
            const std::vector<int> beside(b.chords.begin() + 1, b.chords.end());
            chords = chords && (way == dusty ? beside == std::vector<int> { 7 } || beside == std::vector<int> { 9 } : way == sleepy ? beside.empty()
                                             : (beside.size() == 1 || beside.size() == 2) && within(beside, { 6, 8, 10, 12, 14 }) && (has(beside, 6) || has(beside, 10) || has(beside, 14)));
            if (way == dusty) seen["at 7"] += has(beside, 7), ++seen["at 7 of"];
            const std::vector<int> tones = stepsOf(b.bass);
            bass = bass && tones[0] == 0 && b.bass[0].degree == "r";
            if (way == dusty) {
                std::vector<int> others;
                for (const BassStep& s : b.bass) if (has(song, s.step)) bass = bass && s.degree == "r"; else { others.push_back(s.step); bass = bass && (s.degree == "5" || s.degree == "3" || s.degree == "o"); }
                bass = bass && within(song, tones) && (others.size() == 1 || others.size() == 2) && within(others, { 3, 6, 11, 12, 14 });
            } else if (way == sleepy) bass = bass && tones.size() == 2 && has({ 8, 10, 11 }, tones[1]) && (b.bass[1].degree == "r" || b.bass[1].degree == "5");
            else {
                bass = bass && (tones == std::vector<int> { 0, 8 } || (tones == std::vector<int> { 0, 8, 14 } && b.bass[2].degree == "ap")) && (b.bass[1].degree == "r" || b.bass[1].degree == "5");
                seen["approach"] += tones.size() == 3;
                ++seen["approach of"];
            }
        }
        check(kick, name + "another kick than the song's");
        check(snare, name + "another snare than on two and four, or other ghosts");
        check(cymbals && times.size() == 1, name + "another cymbal than its way's, or not the same all song");
        const std::vector<int> time = *times.begin(), pickups = plus({}, [&] { std::vector<int> out; for (const int s : time) if (s % 2) out.push_back(s); return out; }());
        std::vector<int> even = time;
        std::erase_if(even, [](int s) { return s % 2; });
        check((even == EIGHTHS || (way == sleepy && even == QUARTERS)) && (pickups.empty() || (way == dusty && pickups.size() <= 2 && within(pickups, { 3, 7, 11, 15 }))), name + "the hi-hat plays another table");
        if (way == dusty) { seen["pickups"] += !pickups.empty(); ++seen["pickups of"]; }
        if (way == sleepy) { seen["quarters"] += even == QUARTERS; ++seen["quarters of"]; }
        check(chords, name + "the chords play another table");
        check(bass, name + "the bass plays another table");
        check(ends, name + "a part does not end with a rest or two strokes of the snare, or somebody ends a phrase");
    }
    const auto share = [&](const char* what, double low, double high) { const double x = static_cast<double>(seen[what]) / seen[std::string(what) + " of"]; check(x > low && x < high, std::string(what) + " in " + std::to_string(x)); };
    for (const auto& [way, part] : LOFI_WAYS) check(std::abs(count[way] / 400.0 - part) <= 0.07, "way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 400 variants");
    share("rests", 0.35, 0.65);
    share("at 7", 0.5, 0.7);
    share("pickups", 0.23, 0.44);
    share("quarters", 0.28, 0.52);
    share("approach", 0.2, 0.65);
    // a part that is asked to pick does, and a denser part strikes more
    Json t = lofiSong(17);
    t["form"]["sections"][1]["attack"] = "pick";
    const BandPlan picked = planOf(t);
    check(picked.bars[5].picks.size() == 8 && picked.bars[5].chords.empty() && picked.bars[17].picks.empty(), "a part that is to pick strikes, or the others pick");
    for (int seed = 1; seed <= 30; ++seed) {
        const auto strikes = [&](double density) { Json u = lofiSong(seed); u["form"]["sections"][1]["density"] = density; size_t n = 0; for (const BandBar& b : planOf(u).bars) n += b.chords.size(); return n; };
        check(strikes(1) > strikes(0), "lofi " + std::to_string(seed) + ": a denser part does not strike more");
    }
}

// One swing for the whole band, read from the notes that are played: the share of an eighth its first sixteenth takes.
void lofiSwingChecks() {
    const auto offbeats = [](const Json& t) { // by layer, bar and step: the first event there
        const double step = 60 / t.at("bpm").get<double>() / 4;
        std::map<std::string, std::set<double>> out;
        std::map<std::tuple<std::string, int, int>, double> first;
        for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(t.dump()))) {
            if ((e.type != btg::Event::Type::note && e.type != btg::Event::Type::hit) || e.layer == "lead") continue;
            if (const long s = std::lround(*e.beat * 4); std::fabs(*e.beat * 4 - static_cast<double>(s)) < 0.01) first.try_emplace({ e.layer, e.bar, static_cast<int>(s) }, e.t); // the last chord may be broken beside the grid
        }
        for (const auto& [where, at] : first) if (const auto& [layer, bar, s] = where; s % 2) out[layer].insert((at - (16 * bar + s - 1) * step) / (2 * step));
        return out;
    };
    double low = 1, high = 0;
    std::map<std::string, int> layers;
    for (int seed = 1; seed <= 100; ++seed) for (const char* tag : { "", "straight" }) {
        Json t = lofiSong(seed);
        t["loose"] = 0.0;
        if (seed % 2) t["voices"]["chords"] = { { "id", "sample" }, { "variant", "jazz" } };
        if (*tag) t["tags"]["rhythm"] = { tag };
        const std::string name = "lofi " + std::to_string(seed) + " " + tag + ": ";
        std::set<double> all;
        for (const auto& [layer, places] : offbeats(t)) { all.insert(places.begin(), places.end()); ++layers[layer]; }
        if (all.empty()) continue; // a sleepy song without a sixteenth
        check(*all.rbegin() - *all.begin() < 0.002, name + "the band swings between " + std::to_string(*all.begin()) + " and " + std::to_string(*all.rbegin()));
        if (*tag) check(std::fabs(*all.begin() - 0.5) < 0.002, name + "swings at " + std::to_string(*all.begin()));
        else {
            check(*all.begin() > 0.579 && *all.rbegin() < 0.661, name + "swings at " + std::to_string(*all.begin()));
            low = std::min(low, *all.begin());
            high = std::max(high, *all.begin());
        }
    }
    check(high - low >= 0.06, "all songs swing alike: " + std::to_string(low) + " to " + std::to_string(high));
    for (const char* layer : { "drums", "bass", "chords" }) check(layers[layer] > 40, std::string(layer) + " hardly plays a sixteenth");
    for (int seed = 1; seed <= 30; ++seed) { // the tag swing on top: no step comes before the one ahead of it
        Json t = lofiSong(seed);
        t["loose"] = 0.0;
        t["tags"]["rhythm"] = { "swing" };
        std::map<std::pair<std::string, int>, std::map<int, double>> bars;
        for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(t.dump())))
            if ((e.type == btg::Event::Type::note || e.type == btg::Event::Type::hit) && e.layer != "lead") bars[{ e.layer, e.bar }].try_emplace(static_cast<int>(std::lround(*e.beat * 4)), e.t);
        bool ordered = true;
        for (const auto& [where, steps] : bars) { double before = -1; for (const auto& [step, at] : steps) { ordered = ordered && at > before; before = at; } }
        check(ordered, "lofi " + std::to_string(seed) + " with the tag swing: a step comes before the one ahead of it");
    }
}

// A chord that changes inside the bar: nothing of the old one starts after it, and the new one is struck where it starts.
void lofiHalfBarChecks() {
    for (int seed = 1; seed <= 60; ++seed) for (const std::string instrument : { "epiano", "organ", "synth", "guitar" }) for (const int at : { 1, 2, 3 }) {
        Json t = lofiSong(seed, 0);
        if (instrument == "guitar") t["voices"]["chords"] = { { "id", "sample" }, { "variant", "jazz" } }; else t["voices"]["chords"] = KEYS.at(instrument);
        withChords(t, { { "D", "min7" }, { "G", "dom7" }, { "C", "maj9" }, { "A", "min7" } }, at);
        const std::string name = "lofi " + std::to_string(seed) + ", " + instrument + ", a chord on beat " + std::to_string(at + 1) + ": ";
        const auto places = placesOf(t);
        const Events events = eventsOf(t);
        const Grid grid(t, events);
        for (const std::string layer : { "chords", "bass" }) {
            const auto played = layerOf(events, layer, places.size());
            bool old = false, comes = true;
            for (size_t i = 0; i < places.size(); ++i) {
                if (played[i].empty()) continue;
                const auto before = classesAt(t, places[i], 0), after = classesAt(t, places[i], 4 * at);
                const double change = grid.at(static_cast<int>(i), 4 * at);
                for (const btg::Event& e : played[i]) old = old || (e.t > change + 0.05 && before.count(e.midi % 12) && !after.count(e.midi % 12) && stepOf(e) < 14); // from 14 on the bass leads to the next chord
                comes = comes && std::any_of(played[i].begin(), played[i].end(), [&](const btg::Event& e) { return stepOf(e) == 4 * at; });
            }
            check(!old, name + layer + " starts a tone of the old chord after the change");
            check(comes, name + layer + " does not strike the new chord where it starts");
        }
        const BandPlan plan = planOf(t);
        check(static_cast<bool>(plan), name + "no plan");
        for (const BandBar& b : plan.bars) check(!has(stepsOf(b.bass), 4 * at - 1) && !has(b.chords, 4 * at - 1), name + "the old chord is struck a sixteenth before the new one");
    }
}

// By hand at 140: no sixteenth of the hi-hat, and planKey tells the session where the plan changes.
void lofiFastChecks() {
    int thinned = 0;
    for (int seed = 1; seed <= 60; ++seed) {
        Json t = lofiSong(seed, 0);
        const auto at = [&](int bpm) { t["bpm"] = bpm; return std::pair(planOf(t).bars, planKey(t)); };
        const auto usual = at(100), fast = at(140);
        thinned += usual.first != fast.first;
        for (const BandBar& b : fast.first) check(within(b.cymbals, EIGHTHS), "lofi " + std::to_string(seed) + ": a sixteenth of the hi-hat at 140 bpm");
        auto before = at(40);
        for (int bpm = 41; bpm <= 200; ++bpm) {
            auto now = at(bpm);
            check(now.first == before.first || now.second != before.second, "lofi " + std::to_string(seed) + ": another plan from " + std::to_string(bpm) + " bpm on, and planKey does not see it");
            check(now.second == before.second || bpm == 101, "lofi " + std::to_string(seed) + ": new notes for nothing at " + std::to_string(bpm) + " bpm");
            before = std::move(now);
        }
    }
    check(thinned >= 3, "hardly a song has sixteenths to leave out");
}

void lofiPlayChecks() {
    using enum BandWay;
    const std::map<std::string, Json> voices { { "epiano", KEYS.at("epiano") }, { "piano", { { "id", "sample" }, { "variant", "cp80" } } }, { "organ", KEYS.at("organ") }, { "synth", KEYS.at("synth") }, { "guitar", { { "id", "sample" }, { "variant", "jazz" } } } };
    std::map<std::string, std::pair<double, int>> late; // ms behind the grid with the looseness at its middle: the sum, how many
    int sticks = 0, strokes = 0;
    for (int seed = 1; seed <= 100; ++seed) for (const auto& [instrument, voice] : voices) for (const double loose : { 0.0, 0.5 }) {
        Json t = lofiSong(seed, 0);
        t["voices"]["chords"] = voice;
        t["loose"] = loose;
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        const std::string name = "lofi " + std::to_string(seed) + ", " + instrument + ", looseness " + std::to_string(loose).substr(0, 3) + ": ";
        const Events all = btg::buildEvents(btg::normalizeTrack(t.dump()));
        const double step = 60 / t.at("bpm").get<double>() / 4;
        for (const char* layer : { "chords", "bass", "drums", "pad" }) check(std::any_of(all.begin(), all.end(), [&](const btg::Event& e) { return e.layer == layer; }), name + layer + " is silent");
        const bool keys = instrument != "guitar", lies = instrument == "organ" || instrument == "synth";
        if (const std::string beside = besideThePlan(all, plan, !lies); !beside.empty()) check(false, name + beside);
        if (keys) {
            const KeyWay played = btg::keysOf(btg::normalizeTrack(t.dump())).way, wants = lies ? KeyWay::lie : way == sleepy ? KeyWay::hold : KeyWay::figure;
            check(played == wants, name + "the keys play " + WAY_NAMES.at(played));
        }
        std::map<std::pair<int, int>, std::pair<double, double>> chords; // by bar and step: the first tone's begin, the last one's
        std::map<std::pair<int, int>, double> rings;                     // until when its shortest tone sounds
        bool beside = false, cymbals = true, snare = true, onTime = true;
        for (const btg::Event& e : all) {
            if ((e.type != btg::Event::Type::note && e.type != btg::Event::Type::hit) || e.bar >= static_cast<int>(plan.bars.size()) - 1) continue; // the last chord is the song's end
            const BandBar& b = plan.bars[static_cast<size_t>(e.bar)];
            const int s = static_cast<int>(std::lround(*e.beat * 4));
            const double off = 1000 * (e.t - (16 * e.bar + s + (s % 2 ? *plan.swing / 3 : 0)) * step);
            if (e.layer == "chords" && !has(struckOf(b), s)) beside = true;
            if (e.layer == "chords") {
                const auto at = chords.try_emplace({ e.bar, s }, std::pair(e.t, e.t)).first;
                at->second = { std::min(at->second.first, e.t), std::max(at->second.second, e.t) };
                const auto until = rings.try_emplace({ e.bar, s }, e.t + e.dur).first;
                until->second = std::min(until->second, e.t + e.dur);
            }
            if (e.layer == "drums") {
                cymbals = cymbals && (e.name == "kick" || e.name == "snare" || e.name == "sideStick" || e.name == "crash" || (e.name == b.cymbal && has(b.cymbals, s)));
                const bool verse = b.figure == 0, stick = e.name == "sideStick";
                if (stick || (e.name == "snare" && e.vel >= 0.3)) { snare = snare && stick == (way == sleepy && verse) && has(b.snare, s); sticks += stick; ++strokes; }
            }
            const std::string what = e.layer != "drums" ? e.layer : e.name == "snare" ? e.vel >= 0.3 ? "snare" : "ghost" : e.name;
            const bool rolled = e.layer == "chords" && way == sleepy && !lies && keys;
            if (loose == 0 && e.layer != "pad" && !rolled) onTime = onTime && std::fabs(off) < 1.5;
            else if (loose > 0 && !rolled && instrument != "guitar") { late[what].first += off; ++late[what].second; }
        }
        check(!beside, name + "a chord beside the plan's steps");
        check(cymbals, name + "another cymbal than the plan's");
        check(snare, name + "a stick where the snare belongs, or the other way round");
        check(onTime, name + "beside the grid with the looseness down");
        if (lies) continue;
        bool rolls = true, sounds = true;
        for (const auto& [where, at] : chords) {
            const double roll = at.second - at.first;
            if (keys && way == sleepy) rolls = rolls && roll > 0.029 && roll < 0.091; else if (keys) rolls = rolls && roll < 0.002;
            const auto next = chords.upper_bound(where);
            const double end = next != chords.end() && next->first.first == where.first ? next->second.first : (where.first + 1) * 16 * step;
            if (keys) sounds = sounds && rings.at(where) > end - 0.08;
        }
        check(rolls, name + "a chord is not rolled in 30 to 90 ms where it should be, or it is elsewhere");
        check(sounds, name + "a chord ends before the next one");
    }
    check(sticks > 500 && strokes > 2 * sticks, "hardly a stick");
    for (const auto& [what, from, to] : { std::tuple("snare", 9.0, 12.0), std::tuple("hat", 6.0, 9.0), std::tuple("ride", 6.0, 9.0), std::tuple("chords", 6.0, 9.0), std::tuple("kick", -2.0, 2.0) }) {
        const double mean = late[what].first / late[what].second;
        check(late[what].second > 100 && mean > from && mean < to, std::string(what) + " lies " + std::to_string(mean) + " ms behind the grid");
    }
}

// A way brings its tempo and its instruments, as long as they are the style's; one chosen by hand, rolled or loaded stays.
void lofiSessionChecks() {
    using enum BandWay;
    using Voices = std::map<std::string, std::string>;
    const auto stateOf = [](const Played& p) { return Json::parse(p.session.state()); };
    const auto voicesOf = [&](const Played& p) { Voices out; const Json all = completeVoices(stateOf(p).at("track").at("voices")); for (const char* layer : { "drums", "bass", "chords" }) out[layer] = all.at(layer).at("id").get<std::string>() + "/" + all.at(layer).at("variant").get<std::string>(); return out; };
    const auto bpmOf = [&](const Played& p) { return stateOf(p).at("track").at("bpm").get<double>(); };
    const auto wayOf = [](int variant) { return btg::detail::lofiWay(static_cast<uint32_t>(variant)); };
    const auto first = [&](BandWay way, int from = 1) { int v = from; while (wayOf(v) != way) ++v; return v; };
    const auto next = [](Played& p, int variant) { p.act({ { "action", "newVariant" }, { "variant", variant } }); };
    const Voices usual { { "drums", "sample/standard" }, { "bass", "sample/finger" }, { "chords", "epiano/rhodes" } }, jazz { { "drums", "sample/brushes" }, { "bass", "sample/upright" }, { "chords", "sample/jazz" } };
    const auto expected = [&](int variant) { return wayOf(variant) == jazzy ? jazz : usual; };
    const auto tempo = [&](int variant) { return wayOf(variant) == dusty ? 82 : wayOf(variant) == sleepy ? 70 : 78; };
    const auto levelOf = [](const Played& p) { return Json::parse(p.session.tuning()).at("mix/style").at("db").get<double>(); };
    const auto level = [&](int variant, bool guitar) { return (wayOf(variant) == sleepy ? 1 : 0) + (guitar ? 5 : 0); }; // a guitar plays softly here, its songs are quieter (measured, music.json)
    const auto fits = [&](const Played& p, int variant, const std::string& what) {
        check(levelOf(p) == level(variant, wayOf(variant) == jazzy), p.name + what + ": another level than its way's, " + std::to_string(levelOf(p)));
        check(voicesOf(p) == expected(variant), p.name + what + ": other instruments than its way's: " + Json(voicesOf(p)).dump());
        check(bpmOf(p) == tempo(variant), p.name + what + ": another tempo than its way's, " + std::to_string(bpmOf(p)));
        const Json amp = stateOf(p).at("amps").at("chords").at("preset"), low = stateOf(p).at("amps").at("bass").at("preset");
        check((amp == "off") == (wayOf(variant) != jazzy), p.name + what + ": the chords play through the amp " + amp.dump());
        check(low == (wayOf(variant) == jazzy ? "off" : "basswarm"), p.name + what + ": the bass plays through the amp " + low.dump()); // a double bass has none
    };
    // the style, chosen: the way of the variant that is there, and the knobs of the tag
    for (const BandWay way : { dusty, sleepy, jazzy }) {
        const int v = first(way);
        Played song("funk", v);
        const Json before = stateOf(song);
        song.act({ { "action", "setStyle" }, { "style", "lofi" }, { "from", "play" } });
        fits(song, v, "the style chosen");
        const Json master = btg::detail::resolveTimbre(stateOf(song).at("track").at("tags")).at("master");
        check(master.at("tape") == 0.25 && master.at("crackle") == 0.35, song.name + "tape and crackle stand elsewhere");
        check(btg::bandOf(song.session.track()).bars.front().way == way, song.name + "plays another way");
        // and back: the song and its sound as they were
        song.act({ { "action", "setStyle" }, { "style", "funk" }, { "from", "play" } });
        Json after = stateOf(song);
        check(Json::diff(before.at("track"), after.at("track")).empty() && Json::diff(before.at("amps"), after.at("amps")).empty() && !after.contains("voicesFromStyle") && !after.contains("tempoFromStyle"), song.name + "funk is another one after LoFi: " + Json::diff(before, after).dump().substr(0, 900));
    }
    {
        Played song("lofi", 1);
        std::set<BandWay> met;
        for (int v = 1; v <= 60; ++v) {
            const double before = levelOf(song);
            const auto told = song.act({ { "action", "newVariant" }, { "variant", v } });
            check(told.restart && (told.sound || levelOf(song) == before), song.name + "the engine is not told");
            fits(song, v, "variant " + std::to_string(v));
            met.insert(wayOf(v));
        }
        check(met.size() == 3, "a way never comes");
    }
    { // brushes by hand stay, the others go on with the way; the next style takes them back
        Played song("lofi", first(dusty));
        song.act({ { "action", "setVoice" }, { "layer", "drums" }, { "id", "sample" }, { "variant", "brushes" } });
        for (int v = 1; v <= 30; ++v) {
            next(song, v);
            Voices want = expected(v);
            want["drums"] = "sample/brushes";
            check(voicesOf(song) == want, song.name + "variant " + std::to_string(v) + ": the brushes chosen by hand go, or the others do not follow");
        }
        song.act({ { "action", "setStyle" }, { "style", "rock" }, { "from", "play" } });
        song.act({ { "action", "setStyle" }, { "style", "lofi" }, { "from", "play" } });
        next(song, first(dusty));
        fits(song, first(dusty), "after another style");
        song.act({ { "action", "toggleAllVoices" } });
        const Voices all = voicesOf(song);
        next(song, first(jazzy));
        check(voicesOf(song) == all, song.name + "all voices switched by hand, and the way takes them back");
    }
    { // the level goes with the instrument that plays the chords, not with the way
        Played song("lofi", first(dusty));
        const auto chords = [&](const char* id, const char* variant) { return song.act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", id }, { "variant", variant } }); };
        check(chords("sample", "nylon").sound, "the engine is not told that a guitar plays now");
        for (const auto& [id, variant, guitar] : { std::tuple("sample", "nylon", true), std::tuple("sample", "wurli", false), std::tuple("epiano", "rhodes", false) }) {
            chords(id, variant);
            for (const int v : { first(jazzy), first(sleepy), first(dusty) }) {
                next(song, v);
                check(levelOf(song) == level(v, guitar), song.name + variant + " by hand, variant " + std::to_string(v) + ": the level " + std::to_string(levelOf(song)));
            }
        }
    }
    { // a profile of the instruments alone, loaded into another style, keeps them (Review Focus 4)
        Played song("lofi", first(jazzy));
        song.act({ { "action", "saveProfile" }, { "name", "J" }, { "folder", nullptr }, { "parts", Json::array({ "voices" }) }, { "id", "j" } });
        song.act({ { "action", "profileSelect" }, { "key", "session" } });
        song.act({ { "action", "saveProfile" }, { "name", "All" }, { "folder", nullptr }, { "parts", Json::array({ "tempo", "rhythm", "style", "sound", "voices", "variant" }) }, { "id", "all" } });
        const auto load = [&](const char* id) { song.act({ { "action", "profileSelect" }, { "key", id } }); song.act({ { "action", "loadProfile" } }); };
        song.act({ { "action", "setStyle" }, { "style", "funk" }, { "from", "play" } });
        load("j");
        check(voicesOf(song) == jazz, "the profile does not bring its instruments");
        check(stateOf(song).at("track").at("band") == 5, "funk takes the rules of a LoFi profile");
        // in every style, also where the style rolls synths of its own, and with the synths a style had rolled in the profile's song
        song.act({ { "action", "setStyle" }, { "style", "synthwave" }, { "from", "play" } });
        song.act({ { "action", "profileSelect" }, { "key", "session" } });
        song.act({ { "action", "saveProfile" }, { "name", "S" }, { "folder", nullptr }, { "parts", Json::array({ "sound", "voices" }) }, { "id", "s" } });
        const Voices synths = voicesOf(song);
        check(std::ranges::any_of(synths, [](const auto& v) { return v.second.starts_with("modeld/"); }), "synthwave rolls no synth: the check says nothing");
        for (const char* style : { "funk", "psych", "dreamy", "blues", "reggae", "synthwave", "ballad" }) for (const auto& [id, voices] : { std::pair("j", jazz), std::pair("s", synths) }) {
            song.act({ { "action", "setStyle" }, { "style", style }, { "from", "play" } });
            load(id);
            const Json read = sanitizeParts(captureParts(stateOf(song), Json::array({ "sound", "voices" })));
            check(read.at("skipped") == 0, std::string(style) + ": the song with the profile " + id + " is not read back as it was saved");
            for (int v = 1; v <= 12; ++v) { next(song, v); check(voicesOf(song) == voices, std::string(style) + ", variant " + std::to_string(v) + " takes the instruments of the profile " + id + " back: " + Json(voicesOf(song)).dump()); }
        }
        // the whole song: its instruments are the style's again
        load("all");
        fits(song, first(jazzy), "the profile of the whole song");
        next(song, first(dusty));
        fits(song, first(dusty), "after the profile of the whole song");
    }
    { // an amp chosen by hand for the bass stays when the double bass comes; in another style the double bass by hand goes without the style's
        Played song("lofi", first(dusty));
        song.act({ { "action", "setAmp" }, { "layer", "bass" }, { "preset", "bassdrive" } });
        const Json chosen = stateOf(song).at("amps").at("bass").at("preset");
        next(song, first(jazzy));
        check(chosen != "basswarm" && stateOf(song).at("amps").at("bass").at("preset") == chosen, "the double bass takes an amp chosen by hand away");
        // also one that is what the style chooses for the other way's instrument
        for (const auto& [layer, here, there, preset] : { std::tuple("bass", dusty, jazzy, "off"), std::tuple("bass", jazzy, dusty, "basswarm"), std::tuple("chords", jazzy, dusty, "off") }) {
            Played hand("lofi", first(here));
            const auto now = [&] { return stateOf(hand).at("amps").at(layer).at("preset"); };
            check(now() != preset, std::string(layer) + ": the style chooses the same amp, the check says nothing");
            hand.act({ { "action", "setAmp" }, { "layer", layer }, { "preset", preset } });
            next(hand, first(there));
            next(hand, first(here));
            check(now() == preset, std::string("the amp ") + preset + " chosen by hand for the " + layer + " goes with the next way: " + now().dump());
        }
        Played country("country", 4);
        const auto amp = [&] { return stateOf(country).at("amps").at("bass").at("preset"); };
        const Json styles = amp(), voice = completeVoices(stateOf(country).at("track").at("voices")).at("bass");
        country.act({ { "action", "setVoice" }, { "layer", "bass" }, { "id", "sample" }, { "variant", "upright" } });
        check(styles != "off" && amp() == "off", "a double bass chosen by hand plays through country's amp " + amp().dump());
        country.act({ { "action", "setVoice" }, { "layer", "bass" }, { "id", voice.at("id") }, { "variant", voice.at("variant") } });
        check(amp() == styles, "country's bass does not get its amp back");
    }
    { // a profile's list of what comes from the style: layers alone, and only with instruments
        const auto kept = [](const Json& part) { return btg::detail::sanitizeParts(Json::object({ { "voices", part } })); };
        const Json bass = Json::object({ { "bass", "sample" } });
        check(kept({ { "voices", bass }, { "voicesFromStyle", Json::array({ "bass", "drums" }) } }).at("parts").at("voices").at("voicesFromStyle").size() == 2, "a profile loses the list");
        for (const Json& bad : { Json("bass"), Json::array({ "bass", "kazoo" }), Json::array({ 1 }), Json::object() }) {
            const Json r = kept({ { "voices", bass }, { "voicesFromStyle", bad } });
            check(r.at("skipped") == 1 && !r.at("parts").at("voices").contains("voicesFromStyle"), "a profile takes the list " + bad.dump());
        }
    }
    { // "Weiterwürfeln" with the instruments kept, and without
        const auto roll = [&](Played& p, int variant) { p.act({ { "action", "rollOn" }, { "variant", variant }, { "style", 0.5 }, { "tempo", 0.5 }, { "scale", 0.5 }, { "root", 0.5 } }); };
        Played song("lofi", first(dusty));
        song.act({ { "action", "setRollOn" }, { "on", true }, { "keep", Json::array({ "style", "instruments" }) } });
        const auto before = btg::bandOf(song.session.track()).bars;
        roll(song, first(jazzy));
        check(voicesOf(song) == usual && btg::bandOf(song.session.track()).bars != before, "rolling on does not keep the instruments, or the pattern stays");
        song.act({ { "action", "setRollOn" }, { "keep", Json::array({ "style" }) } });
        Played other("lofi", first(dusty));
        other.act({ { "action", "setRollOn" }, { "on", true }, { "keep", Json::array({ "style" }) } });
        roll(other, first(jazzy));
        check(voicesOf(other) == jazz, "rolling on does not bring the instruments of the way");
    }
    { // the surprise rolls the variant after the style
        for (int v = 1; v <= 40; ++v) {
            Played song("lofi", v % 7 + 1);
            song.act({ { "action", "setStyle" }, { "style", "lofi" }, { "from", "start" } });
            song.act({ { "action", "surprise" }, { "variant", v }, { "style", 0.1 }, { "tempo", 0.5 }, { "scale", 0.1 }, { "root", 0.1 } });
            const int now = stateOf(song).at("track").at("seed").get<int>();
            check(voicesOf(song) == expected(now), song.name + "a surprise with the instruments of another way");
        }
    }
    // the progressions: LoFi rolls its own, the others none of them; and its colours
    const std::map<std::string, std::pair<int, int>> before { { "major", { 17, 22 } }, { "minor", { 24, 27 } } }; // its own are the last ones but Metal's: from, up to
    std::map<std::string, std::set<std::string>> met;
    int jazzColour = 0, colours = 0;
    for (const auto& [id, parts] : styles) for (const auto& [mode, old] : before) {
        Played song(id, 1);
        song.act({ { "action", "setScale" }, { "scale", mode }, { "from", "play" } });
        for (int v = 1; v <= 300; ++v) {
            next(song, v);
            const Json state = stateOf(song);
            for (const Json& p : state.at("progressions")) if (const Json& code = p.at("code"); code.is_array() && code[0] > old.first && code[0] <= old.second) met[id].insert(mode + code[0].dump());
            if (id == "lofi") { ++colours; const Json colour = state.at("chordColor"); jazzColour += colour == "jazz"; check(colour == "jazz" || colour == "sevenths", "LoFi rolls the colour " + colour.dump()); }
        }
    }
    check(met["lofi"].size() == 8, "LoFi rolls " + std::to_string(met["lofi"].size()) + " of its 8 progressions");
    for (const auto& [id, names] : met) check(id == "lofi" || id == "jazz" || names.empty(), id + " rolls a progression of LoFi"); // Jazz shares the turnarounds
    check(jazzColour > 0.18 * colours && jazzColour < 0.32 * colours, "the colour jazz in " + std::to_string(jazzColour) + " of " + std::to_string(colours) + " variants");
}

// ---------- Metal (docs/superpowers/plans/2026-12-28-metal.md) ----------
const std::map<BandWay, double> METAL_WAYS { { BandWay::chug, 0.3 }, { BandWay::groove, 0.3 }, { BandWay::gallop, 0.2 }, { BandWay::thrash, 0.2 } };
Json metalSong(int seed, double pauses = 0.4) { return songOf("metal", seed, 0.5, pauses); }
std::vector<int> halfOf(const std::vector<int>& steps, int h) { std::vector<int> out; for (const int s : steps) if (s / 8 == h) out.push_back(s - 8 * h); return out; }
std::vector<int> beatOf(const std::vector<int>& steps, int beat) { std::vector<int> out; for (const int s : steps) if (s / 4 == beat) out.push_back(s - 4 * beat); return out; }
std::vector<int> minus(std::vector<int> list, const std::vector<int>& others) { std::erase_if(list, [&](int s) { return has(others, s); }); return list; }
std::vector<int> accentsOf(const BandBar& b) { return minus(stepsOf(b.line), b.muted); }
// the tone of a degree over a root, as a number of semitones from C, found here by itself
int metalTone(const std::string& degree, int root, const std::vector<int>& scale) {
    if (degree == "r" || degree == "o") return root + (degree == "o" ? 12 : 0);
    int tone = root;
    for (int n = degree[1] - '0'; n > 0; --n) do ++tone; while (std::find(scale.begin(), scale.end(), tone % 12) == scale.end());
    return tone;
}
bool metalDegree(const std::string& d) { return d == "r" || d == "o" || (d.size() == 2 && d[0] == 's' && d[1] >= '1' && d[1] <= '6'); }

void metalPlanChecks() {
    using enum BandWay;
    const auto wayWith = [&](const std::function<void(Json&)>& change) { Json t = metalSong(17); change(t); const BandPlan plan = planOf(t); return plan ? plan.bars[0].way : none; };
    check(wayWith([](Json&) {}) >= chug, "no plan");
    if (wayWith([](Json&) {}) < chug) return;
    for (const auto& [category, tag] : { std::pair("mood", "dreamy"), std::pair("mood", "psychedelic"), std::pair("mood", "bright"), std::pair("rhythm", "funky"), std::pair("rhythm", "swing"), std::pair("rhythm", "straight"),
             std::pair("drums", "halftime"), std::pair("drums", "driving"), std::pair("chordSound", "ringing"), std::pair("chordSound", "mellow"), std::pair("bassSound", "plucky"), std::pair("synths", "arpeggio") }) {
        Json t = metalSong(17), u = t;
        u["tags"][category] = Json::array({ tag });
        check(planOf(t).bars == planOf(u).bars && planKey(t) == planKey(u), std::string("another plan with the tag ") + tag);
    }
    for (int band = 0; band <= 8; ++band) check(wayWith([&](Json& t) { if (band) t["band"] = band; else t.erase("band"); }) < chug, "its plan with the field at " + std::to_string(band));
    for (const auto& [beats, unit] : { std::pair(3, 4), std::pair(6, 8) }) {
        Json t = metalSong(17);
        t["meter"] = { beats, unit };
        for (Json& b : t["bars"]) b["beats"] = unit == 8 ? 2 : 3;
        check(!planOf(t) && !btg::buildEvents(btg::normalizeTrack(t.dump())).empty(), "a plan in another meter, or nothing plays");
    }
    std::map<BandWay, int> count;
    std::map<std::string, std::pair<double, int>> seen; // the sum, how many
    const auto note = [&](const std::string& what, double x) { seen[what].first += x; ++seen[what].second; };
    for (int seed = 1; seed <= 400; ++seed) {
        Json t = metalSong(seed, 0);
        t["complexity"] = seed % 3 / 2.0;
        formOf(t, { part("verse", 4), part("chorus", 4), part("verse", 4), part("bridge", 4), part("chorus", 4) }, 0.5, 0);
        withChords(t, { { "D", "power" }, { "D", "power" }, { "F", "power" }, { "C", "power" } });
        const std::string name = "metal " + std::to_string(seed) + ": ";
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        ++count[way];
        check(way == btg::detail::metalWay(static_cast<uint32_t>(seed)), name + "the session would think of another way");
        const bool breakdown = plan.bars[12].cymbal == "crash" && plan.bars[12].snare == std::vector<int> { 8 } && way != groove;
        if (way != groove) note("breakdown", breakdown);
        bool all = true, strikes = true, kick = true, snare = true, cymbals = true, accents = true, bass = true, open = true, ends = true;
        std::set<std::string> times;
        int kicks = 0, met = 0;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const bool chorus = b.figure == 1, first = i % 4 == 0 && i > 0, last = i % 4 == 3 && i + 1 < plan.bars.size(), heavy = way == groove || (breakdown && b.figure == 2);
            const std::vector<int> played = chorus ? b.chords : stepsOf(b.line), backbeat = heavy ? std::vector<int> { 8 } : std::vector<int> { 4, 12 };
            all = all && b.way == way && b.picks.empty() && b.ghosts.empty() && b.low.empty() && b.chucks.empty() && b.open.empty() && !b.stopped && has(played, 0) && has(b.strong, 0);
            ends = ends && (b.end.empty() || (b.end == "drums" && b.fillBeats == 2 && last)) && b.pause.empty();
            snare = snare && b.snare == backbeat;
            // the guitar's strikes, the bass on every one of them with the same degree
            if (!chorus) {
                strikes = strikes && b.chords == played;
                if (heavy) {
                    static const std::set<std::vector<int>> CELLS { { 0, 6 }, { 0, 3, 6 }, { 0, 4 }, { 0, 2, 4 }, { 0, 2, 4, 6 } };
                    for (int h = 0; h < 2; ++h) strikes = strikes && CELLS.count(halfOf(played, h));
                    if (!breakdown) { const bool even = played == EIGHTHS; strikes = strikes && even == (plan.bars[0].chords == EIGHTHS); if (i == 0) note("groove eighths", even); }
                } else if (way == chug) {
                    static const std::set<std::vector<int>> CELLS { { 0, 2, 4, 6 }, { 0, 2, 3, 4, 6 }, { 0, 4, 6 }, { 0, 3, 6 }, { 0, 2, 6 } };
                    for (int h = 0; h < 2; ++h) strikes = strikes && CELLS.count(halfOf(played, h));
                    strikes = strikes && played.size() >= 6 && played.size() <= 9 && !within(EIGHTHS, played);
                } else if (way == gallop) {
                    int opened = 0;
                    for (int beat = 0; beat < 4; ++beat) {
                        const std::vector<int> cell = beatOf(played, beat), marks = beatOf(accentsOf(b), beat);
                        const bool isOpen = cell == std::vector<int> { 0, 2 };
                        opened += isOpen;
                        strikes = strikes && (isOpen ? beat > 0 && marks == cell : cell == std::vector<int> { 0, 2, 3 } && marks.empty());
                    }
                    strikes = strikes && (opened == 1 || opened == 2);
                } else strikes = strikes && played == EIGHTHS;
                bass = bass && b.bass.size() == b.line.size();
                for (size_t k = 0; bass && k < b.line.size(); ++k) bass = b.bass[k].step == b.line[k].step && b.bass[k].degree == b.line[k].degree;
                const std::vector<int> marks = accentsOf(b);
                for (const BassStep& s : b.line) {
                    accents = accents && metalDegree(s.degree) && (s.degree == "r") == has(b.muted, s.step) && has(b.strong, s.step) == (s.step == 0 || has(marks, s.step));
                    const int next = [&] { for (const int x : played) if (x > s.step) return x; return 16; }();
                    open = open && (has(b.muted, s.step) ? s.len < next - s.step : s.len == next - s.step);
                }
                accents = accents && !marks.empty() && !has(marks, 0) && 2 * marks.size() <= played.size() && within(b.power, played);
                note("accents", static_cast<double>(marks.size()));
                for (const int s : marks) note("power accents", has(b.power, s));
                if (i == 0) note("power root", has(b.power, 0));
            } else {
                strikes = strikes && b.line.empty() && b.muted.empty() && b.power.empty() && played.size() >= 2 && played.size() <= 3 && within(played, { 0, 6, 8, 10, 14 });
                for (const BassStep& s : b.bass) bass = bass && s.degree == "r";
                bass = bass && stepsOf(b.bass) == (way == gallop ? std::vector<int> { 0, 2, 3, 4, 6, 7, 8, 10, 11, 12, 14, 15 } : EIGHTHS);
                note("chorus strikes", static_cast<double>(played.size()));
            }
            // the kick
            const bool feet = b.kick.size() == 16;
            if (feet) { kick = kick && way == thrash && chorus; }
            else if (chorus) {
                const std::vector<int> beside = minus(b.kick, played);
                kick = kick && has(b.kick, 0) && within(minus(played, backbeat), b.kick) && !beside.empty() && beside.size() <= 2 && within(beside, stepsOf(b.bass)) && minus(b.kick, backbeat) == b.kick;
            } else if (heavy) kick = kick && b.kick.size() == 3 && has(b.kick, 0) && !has(b.kick, 8) && within(b.kick, played);
            else if (way == chug) kick = kick && has(b.kick, 0) && b.kick.size() == std::min<size_t>(6, minus(played, { 4, 12 }).size()) && within(b.kick, minus(played, { 4, 12 }));
            else if (way == gallop) { const bool along = b.kick == minus(played, { 4, 12 }); kick = kick && (along || b.kick == std::vector<int> { 0, 2, 3, 8, 10, 11 }); if (i == 0) note("kick along", along); }
            else kick = kick && b.kick == std::vector<int> { 0, 2, 6, 8, 10, 14 };
            if (way == thrash && i == 4) note("feet", feet);
            if (!feet) { kicks += static_cast<int>(b.kick.size()); met += static_cast<int>(b.kick.size() - minus(b.kick, played).size()); }
            // what keeps the time
            const std::vector<int> time = plus(b.cymbals, first ? std::vector<int> { 0 } : std::vector<int> {});
            if (chorus || (breakdown && b.figure == 2)) cymbals = cymbals && b.cymbal == "crash" && time == QUARTERS;
            else if (way == groove) { cymbals = cymbals && (b.cymbal == "hat" || b.cymbal == "crash") && time == QUARTERS; if (i == 0) note("groove crash", b.cymbal == "crash"); }
            else cymbals = cymbals && b.cymbal == (way == chug ? "hatHalf" : "hat") && time == EIGHTHS;
        }
        check(all, name + "another way inside the song, something it does not play, or no strike on the one");
        check(strikes, name + "the guitar plays another table");
        check(bass, name + "the bass does not play the guitar's riff, or no pedal in the chorus");
        check(accents, name + "an accent on the one, too many or none, an unknown degree, or the muted strikes are not those on the root");
        check(open, name + "a muted strike rings, or an open one ends before the next");
        check(kick, name + "the kick plays another table");
        check(snare, name + "the snare plays another table");
        check(cymbals, name + "another cymbal than its way's");
        check(ends, name + "somebody else than the drums ends a phrase, or inside a part");
        check(met >= 0.7 * kicks, name + "only " + std::to_string(met) + " of " + std::to_string(kicks) + " kicks on a strike of the guitar");
        // the riff is one of two bars, the same in every verse
        const auto same = [&](size_t a, size_t b) { return plan.bars[a].line == plan.bars[b].line && plan.bars[a].power == plan.bars[b].power && plan.bars[a].kick == plan.bars[b].kick; };
        check(same(0, 8) && same(1, 9), name + "the verses have another riff");
        check(halfOf(stepsOf(plan.bars[0].line), 0) == halfOf(stepsOf(plan.bars[1].line), 0), name + "the riff's second bar begins with other strikes");
        note("second bar", !(plan.bars[0].line == plan.bars[1].line));
    }
    const auto share = [&](const char* what, double low, double high) { const double x = seen[what].first / seen[what].second; check(x > low && x < high, std::string(what) + ": " + std::to_string(x)); };
    for (const auto& [way, part] : METAL_WAYS) check(std::abs(count[way] / 400.0 - part) <= 0.07, "way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 400 variants");
    share("accents", 2, 3.5);
    share("power accents", 0.3, 0.6); // half of them, less those whose fifth is no tone of the scale
    share("power root", 0.4, 0.6);
    share("second bar", 0.8, 1.01);
    share("breakdown", 0.25, 0.42);
    share("groove eighths", 0.36, 0.64);
    share("groove crash", 0.36, 0.64);
    share("kick along", 0.34, 0.66);
    share("feet", 0.2, 0.47);
    share("chorus strikes", 2.3, 2.7);
    // a denser part strikes more accents; a part that is asked to pick does; the bass leaves the first half of the intro to the guitar
    for (int seed = 1; seed <= 30; ++seed) {
        const auto marks = [&](double density) { Json u = metalSong(seed); u["form"]["sections"][1]["density"] = density; size_t n = 0; for (const BandBar& b : planOf(u).bars) n += accentsOf(b).size(); return n; };
        const size_t few = marks(0), many = marks(1); // gallop's accents are its open beats, and a bar of few strikes has no place for another one
        check(many >= few, "metal " + std::to_string(seed) + ": a denser part has fewer accents");
        if (const BandWay way = metalWay(static_cast<uint32_t>(seed)); way == chug || way == thrash) note("denser", many > few);
        const BandPlan plan = planOf(metalSong(seed));
        check(plan.bars[0].bass.empty() && plan.bars[1].bass.empty() && !plan.bars[2].bass.empty() && !plan.bars[4].bass.empty(), "metal " + std::to_string(seed) + ": the bass does not begin in the middle of the intro");
    }
    share("denser", 0.8, 1.01);
    Json t = metalSong(17);
    t["form"]["sections"][1]["attack"] = "pick";
    const BandPlan picked = planOf(t);
    check(picked.bars[5].picks.size() == 8 && picked.bars[5].chords.empty() && picked.bars[5].line.empty() && picked.bars[17].picks.empty(), "a part that is to pick strikes, or the others pick");
}

// Every accent and every fifth over one is a tone of the scale: in all of them, in the twelve keys, on roots that are none of its tones too (the builder allows them).
void metalScaleChecks() {
    static const char* const NAMES[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    int accents = 0, powers = 0;
    for (const char* mode : { "minor", "major", "dorian", "phrygian", "lydian", "mixolydian" }) for (const char* key : NAMES) for (int seed = 1; seed <= 12; ++seed) {
        Json t = metalSong(seed, 0);
        t["key"] = { { "root", key }, { "mode", mode } };
        const int at = pc(key);
        withChords(t, { { key, "power" }, { NAMES[(at + 1) % 12], "power" }, { NAMES[(at + 6) % 12], "power" }, { NAMES[(at + 11) % 12], "maj" } }, seed % 2 ? 0 : 2);
        const std::vector<int> scale = modePcs(key, mode);
        const auto in = [&](int tone) { return std::find(scale.begin(), scale.end(), tone % 12) != scale.end(); };
        const auto places = placesOf(t);
        const BandPlan plan = planOf(t);
        bool tones = static_cast<bool>(plan), fifths = tones;
        for (size_t i = 0; i < plan.bars.size(); ++i) for (const BassStep& s : plan.bars[i].line) {
            const int root = pc(chordOf(t, places[i], s.step).at("root").get<std::string>()), tone = metalTone(s.degree, root, scale);
            if (s.degree[0] == 's') { tones = tones && in(tone); ++accents; }
            if (has(plan.bars[i].power, s.step)) { fifths = fifths && in(tone + 7); ++powers; }
        }
        const std::string name = std::string("metal ") + std::to_string(seed) + " in " + key + " " + mode + ": ";
        check(tones, name + "an accent beside the scale");
        check(fifths, name + "a fifth beside the scale");
    }
    check(accents > 10000 && powers > 10000, "hardly an accent or a fifth");
}

// A chord that starts inside the bar is struck there, open, with the kick, on its root.
void metalHalfBarChecks() {
    for (int seed = 1; seed <= 100; ++seed) for (const int at : { 1, 2, 3 }) {
        Json t = metalSong(seed, 0);
        withChords(t, { { "D", "power" }, { "F", "power" }, { "C", "power" }, { "G", "power" } }, at);
        const int step = 4 * at;
        bool open = true, kick = true, bass = true;
        const BandPlan plan = planOf(t);
        for (const BandBar& b : plan.bars) {
            open = open && has(b.chords, step) && has(b.strong, step) && !has(b.muted, step);
            if (b.figure != 1) open = open && std::any_of(b.line.begin(), b.line.end(), [&](const BassStep& s) { return s.step == step && s.degree == "r"; });
            kick = kick && has(b.kick, step);
            bass = bass && (b.bass.empty() || std::any_of(b.bass.begin(), b.bass.end(), [&](const BassStep& s) { return s.step == step && s.degree == "r"; }));
        }
        const std::string name = "metal " + std::to_string(seed) + ", a chord on beat " + std::to_string(at + 1) + ": ";
        check(static_cast<bool>(plan) && open, name + "no open strike on its root");
        check(kick, name + "no kick");
        check(bass, name + "the bass does not play its root");
    }
}

// By hand from 40 to 240: at most eleven strikes of the guitar and six of a cymbal a second, and planKey tells the session where the plan changes.
void metalFastChecks() {
    int thinned = 0;
    for (int seed = 1; seed <= 40; ++seed) {
        Json t = metalSong(seed, 0);
        const std::string name = "metal " + std::to_string(seed) + ": ";
        const auto at = [&](int bpm) { t["bpm"] = bpm; return std::pair(planOf(t).bars, planKey(t)); };
        const auto closest = [](const std::vector<BandBar>& bars, const std::function<std::vector<int>(const BandBar&)>& of) {
            int last = -100, gap = 100;
            for (size_t i = 0; i < bars.size(); ++i) for (const int s : of(bars[i])) { const int here = 16 * static_cast<int>(i) + s; gap = std::min(gap, here - last); last = here; }
            return gap;
        };
        auto before = at(40);
        for (int bpm = 41; bpm <= 240; ++bpm) {
            auto now = at(bpm);
            const double sixteenth = 15.0 / bpm;
            check(closest(now.first, [](const BandBar& b) { return b.chords; }) * sixteenth >= 1 / 11.01, name + "the guitar strikes too fast at " + std::to_string(bpm) + " bpm");
            check(closest(now.first, [](const BandBar& b) { return b.cymbals; }) * sixteenth >= 1 / 6.01, name + "the cymbal strikes too fast at " + std::to_string(bpm) + " bpm");
            check(now.first == before.first || now.second != before.second, name + "another plan from " + std::to_string(bpm) + " bpm on, and planKey does not see it");
            check(now.second == before.second || bpm == 166 || bpm == 181 || bpm == 201, name + "new notes for nothing at " + std::to_string(bpm) + " bpm");
            thinned += now.first != before.first;
            before = std::move(now);
        }
    }
    check(thinned >= 40, "hardly a song has strikes to leave out");
}

// What the players make of the plan, read from the played notes: the low register, one riff on guitar and bass, its muted and its open strikes, the chorus's chords, the keys.
void metalPlayChecks() {
    static const char* const NAMES[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const auto keyed = [&](int seed, const std::string& quality, int at) { // i, i, VI, VII of a minor key, another key every variant
        Json t = metalSong(seed, 0);
        const int root = seed % 12;
        t["key"] = { { "root", NAMES[root] }, { "mode", seed % 5 ? "minor" : "phrygian" } };
        const char* minor = quality == "power" ? "power" : "min", * major = quality == "power" ? "power" : "maj";
        return withChords(t, { { NAMES[root], minor }, { NAMES[root], minor }, { NAMES[(root + 8) % 12], major }, { NAMES[(root + 10) % 12], seed % 5 ? major : minor } }, at);
    };
    int muted = 0, open = 0, whole = 0;
    std::map<std::pair<std::string, KeyWay>, int> ways;
    // four crashes a bar ring into each other: far below the one that starts a part, or they are most of the song's highs
    std::vector<double> ridden;
    for (int seed = 1; seed <= 20; ++seed) for (const btg::Event& e : eventsOf(keyed(seed, "power", 0))) if (e.layer == "drums" && e.name == "crash" && e.vel < 0.5) ridden.push_back(e.vel);
    check(!ridden.empty() && middle(ridden) >= 0.05 && middle(ridden) <= 0.08, "the crash in quarters is at " + std::to_string(ridden.empty() ? -1 : middle(ridden)));
    for (int seed = 1; seed <= 100; ++seed) for (const int at : { 0, 1, 2, 3 }) {
        const Json t = keyed(seed, "power", at);
        const std::string name = "metal " + std::to_string(seed) + (at ? ", a chord on beat " + std::to_string(at + 1) : "") + ": ";
        const std::vector<int> scale = modePcs(t.at("key").at("root").get<std::string>(), t.at("key").at("mode").get<std::string>());
        const BandPlan plan = planOf(t);
        const auto places = placesOf(t);
        const Events events = eventsOf(t);
        const auto guitar = layerOf(events, "chords", places.size()), bass = layerOf(events, "bass", places.size());
        const double beat = 60 / t.at("bpm").get<double>();
        const auto rootAt = [&](size_t i, int s) { return pc(chordOf(t, places[i], s).at("root").get<std::string>()); };
        bool riff = true, follows = true, chorus = true, pedal = true, hand = true, rings = true, down = true, alone = true;
        int low = 127, lowBass = 127;
        for (size_t i = 0; i + 1 < places.size(); ++i) { // the last bar ends the song
            const BandBar& b = plan.bars[i];
            const std::map<int, Strike> strikes = strikesOf(guitar[i]), tones = strikesOf(bass[i]);
            for (const btg::Event& e : guitar[i]) { low = std::min(low, e.midi); down = down && e.strumUp == 0.0; }
            for (const btg::Event& e : bass[i]) lowBass = std::min(lowBass, e.midi);
            const bool silent = places[i].kind == "intro" && places[i].bar < places[i].bars / 2;
            alone = alone && silent == bass[i].empty();
            std::vector<int> played, basses;
            for (const auto& [s, strike] : strikes) played.push_back(s);
            for (const auto& [s, strike] : tones) basses.push_back(s);
            const auto notesOf = [](const Strike& strike) { std::vector<int> out; for (const btg::Event& e : strike.tones) out.push_back(e.midi); std::sort(out.begin(), out.end()); return out; };
            if (b.figure == 1) {
                chorus = chorus && played == b.chords;
                for (const auto& [s, strike] : strikes) { const int root = 36 + rootAt(i, s); chorus = chorus && notesOf(strike) == std::vector<int> { root, root + 7, root + 12 } && !strike.muted(); ++whole; }
                for (const auto& [s, strike] : tones) pedal = pedal && notesOf(strike) == std::vector<int> { 24 + rootAt(i, s) };
                pedal = pedal && basses == stepsOf(b.bass);
                continue;
            }
            riff = riff && played == stepsOf(b.line);
            follows = follows && (silent || basses == played);
            for (size_t k = 0; riff && k < b.line.size(); ++k) {
                const BassStep& s = b.line[k];
                const Strike& strike = strikes.at(s.step);
                const int tone = metalTone(s.degree, 36 + rootAt(i, s.step), scale);
                riff = notesOf(strike) == (has(b.power, s.step) ? std::vector<int> { tone, tone + 7, tone + 12 } : std::vector<int> { tone });
                for (const int m : notesOf(strike)) riff = riff && std::find(scale.begin(), scale.end(), m % 12) != scale.end();
                if (!silent && follows) follows = notesOf(tones.at(s.step)) == std::vector<int> { tone - 12 };
                const bool stops = s.degree == "r" && !(at && s.step == 4 * at);
                (stops ? muted : open) += 1;
                hand = hand && strike.muted() == stops;
                const double next = k + 1 < b.line.size() ? *strikes.at(b.line[k + 1].step).tones[0].beat : 4;
                rings = rings && (stops ? strike.end(beat) < next - 0.03 : strike.end(beat) > next - 0.1 && strike.end(beat) < next + 0.1);
            }
        }
        check(low >= 36 && low <= 47 && lowBass == low - 12, name + "the guitar's lowest tone is " + std::to_string(low) + ", the bass's " + std::to_string(lowBass));
        check(riff, name + "the guitar does not play the riff, or beside the scale");
        check(follows, name + "the bass does not play the guitar's riff an octave below");
        check(chorus, name + "the chorus has no whole power chords on the plan's strikes");
        check(pedal, name + "the bass has no pedal on the root in the chorus");
        check(hand, name + "the muted strikes are not those on the root");
        check(rings, name + "a muted strike sounds up to the next one, or an open one does not");
        check(down, name + "the guitar strikes upwards");
        check(alone, name + "the guitar is not alone in the first half of the intro, or the bass is silent elsewhere");
        if (at == 1 || at == 3) continue;

        // without the drums guitar and bass play the same tones
        const auto tonesOf = [&](const Events& all, const std::string& layer) { std::vector<std::vector<int>> out; for (const btg::Event& e : all) if (e.type == btg::Event::Type::note && e.layer == layer) out.push_back({ e.bar, stepOf(e), e.midi }); std::sort(out.begin(), out.end()); return out; };
        Json quiet = t;
        quiet["layers"]["drums"] = false;
        const Events without = eventsOf(quiet);
        check(tonesOf(without, "chords") == tonesOf(events, "chords") && tonesOf(without, "bass") == tonesOf(events, "bass"), name + "without the drums guitar or bass play other tones");

        // triads sound in the chorus, the riff stays
        const Json triads = keyed(seed, "triad", at);
        const auto coloured = layerOf(triads, "chords");
        bool third = true, same = true;
        for (size_t i = 0; i + 1 < places.size(); ++i) {
            const auto all = [](const std::vector<btg::Event>& bar) { return linesOf(bar, [](const btg::Event&) { return true; }); };
            if (plan.bars[i].figure != 1) { same = same && all(coloured[i]) == all(guitar[i]); continue; }
            std::set<int> classes;
            for (const btg::Event& e : coloured[i]) if (stepOf(e) == 0) classes.insert(e.midi % 12);
            third = third && classes.count((rootAt(i, 0) + (minorChord(chordOf(triads, places[i], 0).at("quality").get<std::string>()) ? 3 : 4)) % 12);
        }
        check(third, name + "no third of the triads in the chorus");
        check(same, name + "with triads another riff");

        // a progression previewed alone is struck as the chorus: each chord tells its colour on the one
        Json preview = triads;
        for (const char* layer : { "drums", "bass", "pad" }) preview["layers"][layer] = false;
        bool tells = true;
        const auto heard = layerOf(preview, "chords");
        for (size_t i = 0; i + 1 < places.size(); ++i) {
            std::set<int> classes;
            for (const btg::Event& e : heard[i]) if (stepOf(e) == 0) classes.insert(e.midi % 12);
            tells = tells && classes.size() == 3;
        }
        check(tells, name + "alone, a chord of the progression cannot be told");

        // the keys leave the muted strikes out, the band beside them stays
        for (const std::string instrument : { "epiano", "piano", "organ", "synth" }) {
            Json u = t;
            u["voices"]["chords"] = instrument == "piano" ? Json { { "id", "sample" }, { "variant", "cp80" } } : KEYS.at(instrument);
            u["keys"] = 1;
            const Events keys = eventsOf(u);
            const KeyWay way = btg::keysOf(btg::normalizeTrack(u.dump())).way;
            ++ways[{ instrument, way }];
            const auto struck = layerOf(keys, "chords", places.size());
            bool leaves = true, every = true;
            for (size_t i = 0; i + 1 < places.size(); ++i) {
                std::vector<int> steps;
                for (const auto& [s, strike] : strikesOf(struck[i])) steps.push_back(s);
                for (const int s : steps) leaves = leaves && (!has(plan.bars[i].muted, s) || way == KeyWay::lie);
                if (way != KeyWay::lie) every = every && steps == minus(plan.bars[i].chords, plan.bars[i].muted);
            }
            check(leaves, name + instrument + " strikes where the guitar has its hand on the strings");
            check(every, name + instrument + " leaves out an open strike");
            for (const char* layer : { "chords", "bass", "drums", "pad" }) check(std::any_of(keys.begin(), keys.end(), [&](const btg::Event& e) { return e.layer == layer; }), name + instrument + ": " + layer + " is silent");
            const auto band = [](const btg::Event& e) { return e.layer == "drums" || e.layer == "bass"; };
            check(linesOf(keys, band) == linesOf(events, band), name + instrument + ": drums or bass play something else");
        }
    }
    check(muted > 10000 && open > 5000 && whole > 1000, "hardly a muted, an open strike or a chord");
    for (const char* instrument : { "epiano", "piano" }) check(ways[{ instrument, KeyWay::figure }] == 200, std::string(instrument) + " plays another way than the figure");
    check(ways[{ "organ", KeyWay::lie }] == 200, "the organ does not lie");
    const int lying = ways[{ "synth", KeyWay::lie }], figures = ways[{ "synth", KeyWay::figure }];
    check(lying + figures == 200 && lying > 60 && figures > 60, "the synth lies in " + std::to_string(lying) + " of 200 songs, " + std::to_string(figures) + " figures");
}

// The style in the app: every way at its tempo, the guitar doubled until one says otherwise, its progressions on the low tone.
void metalSessionChecks() {
    using enum BandWay;
    const auto stateOf = [](const Played& p) { return Json::parse(p.session.state()); };
    const auto wayOf = [](int variant) { return metalWay(static_cast<uint32_t>(variant)); };
    const auto first = [&](BandWay way) { int v = 1; while (wayOf(v) != way) ++v; return v; };
    const auto tempo = [&](int variant) { return std::map<BandWay, int> { { chug, 136 }, { groove, 160 }, { gallop, 124 }, { thrash, 176 } }.at(wayOf(variant)); };
    const auto doubled = [&](const Played& p) { return Json::parse(p.session.tuning()).value("amp/chords", Json::object()).value("double", 0.0) == 1; };
    const auto next = [](Played& p, int variant) { p.act({ { "action", "newVariant" }, { "variant", variant } }); };
    const auto style = [](Played& p, const char* id) { p.act({ { "action", "setStyle" }, { "style", id }, { "from", "play" } }); };
    const auto fits = [&](const Played& p, int variant, const std::string& what) {
        const Json state = stateOf(p), & t = state.at("track");
        check(t.at("bpm") == tempo(variant), p.name + what + ": another tempo than its way's, " + t.at("bpm").dump());
        check(doubled(p) && state.at("pan").at("chords") == 0, p.name + what + ": the guitar is not doubled, or not in the middle");
        check(t.at("layers").at("pad") == false && t.at("layers").at("lead") == false, p.name + what + ": pad or lead play");
        const BandPlan plan = btg::bandOf(p.session.track());
        check(plan && plan.bars.front().way == wayOf(variant), p.name + what + ": another way");
    };
    for (const BandWay way : { chug, groove, gallop, thrash }) {
        Played song("funk", first(way));
        const Json before = stateOf(song);
        style(song, "metal");
        fits(song, first(way), "the style chosen");
        style(song, "funk"); // the song and its sound as they were
        const Json after = stateOf(song);
        check(!doubled(song) && Json::diff(before.at("track"), after.at("track")).empty() && Json::diff(before.at("amps"), after.at("amps")).empty() && before.at("pan") == after.at("pan"),
              song.name + "funk is another one after Metal: " + Json::diff(before, after).dump().substr(0, 300));
    }
    int power = 0;
    std::set<BandWay> met;
    Played song("metal", 1);
    for (int v = 1; v <= 60; ++v) {
        next(song, v);
        fits(song, v, "variant " + std::to_string(v));
        met.insert(wayOf(v));
        power += stateOf(song).at("chordColor") == "power";
    }
    check(met.size() == 4 && power > 36 && power < 60, "a way never comes, or the colour power in " + std::to_string(power) + " of 60 variants");
    // what is set by hand stays: the tempo, the single guitar, both guitars again after another style
    song.act({ { "action", "setTempo" }, { "bpm", 144 }, { "from", "play" } });
    song.act({ { "action", "setAmpDouble" }, { "layer", "chords" }, { "double", false } });
    for (int v = 1; v <= 30; ++v) {
        next(song, v);
        check(stateOf(song).at("track").at("bpm") == 144 && !doubled(song), song.name + "variant " + std::to_string(v) + " takes the tempo or the single guitar chosen by hand back");
    }
    style(song, "funk");
    check(!doubled(song), "funk with a doubled guitar");
    style(song, "metal");
    check(doubled(song), "back in Metal the guitar is single");
    // keys and back: the notes as they were
    const std::string notes = btg::eventsJson(btg::buildSong(song.session.track()).events);
    const Json guitar = completeVoices(stateOf(song).at("track").at("voices")).at("chords");
    song.act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "organ" }, { "variant", "jazz" } });
    check(btg::eventsJson(btg::buildSong(song.session.track()).events) != notes, "an organ plays the guitar's notes");
    song.act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", guitar.at("id") }, { "variant", guitar.at("variant") } });
    check(doubled(song) && btg::eventsJson(btg::buildSong(song.session.track()).events) == notes, "back on the guitar it plays other notes, or once");
    // a profile of the whole song brings the style back into another one
    song.act({ { "action", "saveProfile" }, { "name", "M" }, { "folder", nullptr }, { "parts", Json::array({ "tempo", "rhythm", "style", "sound", "voices", "variant" }) }, { "id", "m" } });
    const Json saved = stateOf(song);
    style(song, "country");
    song.act({ { "action", "profileSelect" }, { "key", "m" } });
    song.act({ { "action", "loadProfile" } });
    check(stateOf(song).at("track").at("band") == 9 && doubled(song) && stateOf(song).at("track").at("bpm") == saved.at("track").at("bpm"), "a profile does not bring Metal back");
    // the progressions: its own are the last of their lists; the low tone holds at least half of every one it rolls; the others roll none of its own
    const std::map<std::string, std::pair<int, size_t>> own { { "minor", { 27, 3 } }, { "phrygian", { 6, 1 } } };
    const Json lists = Json::parse(btg_music_json, btg_music_json + btg_music_json_size).at("progressions");
    for (const auto& [id, parts] : styles) for (const auto& [mode, from] : own) {
        Played p(id, 1);
        p.act({ { "action", "setScale" }, { "scale", mode }, { "from", "play" } });
        std::set<int> rolled;
        int home = 0, all = 0;
        for (int v = 1; v <= 300; ++v) {
            next(p, v);
            const Json state = stateOf(p);
            for (const Json& q : state.at("progressions")) if (const Json& code = q.at("code"); code.is_array()) {
                if (code[0] > from.first && code[0] <= from.first + static_cast<int>(from.second)) rolled.insert(code[0].get<int>());
                if (id != "metal") continue;
                const Json& degrees = lists.at(mode).at(code[0].get<size_t>() - 1).at("degrees");
                size_t low = 0;
                for (const Json& d : degrees) low += d == 0;
                check(2 * low >= degrees.size(), "Metal in " + mode + " rolls " + degrees.dump());
            }
            for (const Json& b : state.at("track").at("bars")) { home += b.at("chord").at("root") == state.at("track").at("key").at("root"); ++all; }
        }
        check(rolled.size() == (id == "metal" ? from.second : 0), id + " rolls " + std::to_string(rolled.size()) + " of Metal's progressions in " + mode);
        if (id == "metal") check(home > 0.5 * all && home < 0.75 * all, "Metal in " + mode + " is on its low tone in " + std::to_string(home) + " of " + std::to_string(all) + " bars");
    }
}

// ---------- Jazz (docs/superpowers/plans/2026-12-29-jazz.md) ----------
const std::map<BandWay, double> JAZZ_WAYS { { BandWay::jazzSwing, 0.4 }, { BandWay::bebop, 0.2 }, { BandWay::jazzBallad, 0.2 }, { BandWay::bossa, 0.2 } };
const std::vector<int> RIDE { 0, 4, 6, 8, 12, 14 };
Json jazzSong(int seed) {
    return songOf("jazz", seed);
}
std::vector<Json> standard(int bars) { // A A B A, eight bars each, over and over
    std::vector<Json> out;
    for (int i = 0; i < bars / 8; ++i) out.push_back(part(i % 4 == 2 ? "chorus" : "verse", 8));
    return out;
}
struct Tally { // sums and how many, by name
    std::map<std::string, std::pair<double, int>> seen;
    void note(const std::string& what, double x) { seen[what].first += x; ++seen[what].second; }
    double of(const std::string& what) { return seen[what].first / std::max(1, seen[what].second); }
    void in(const std::string& what, double low, double high) { const double x = of(what); check(x >= low && x <= high, what + ": " + std::to_string(x)); }
};

void jazzPlanChecks() {
    using enum BandWay;
    const auto wayWith = [&](const std::function<void(Json&)>& change) { Json t = jazzSong(17); change(t); const BandPlan plan = planOf(t); return plan ? plan.bars[0].way : none; };
    check(wayWith([](Json&) {}) >= jazzSwing, "no plan");
    if (wayWith([](Json&) {}) < jazzSwing) return;
    for (int band = 0; band <= 9; ++band) check(wayWith([&](Json& t) { if (band) t["band"] = band; else t.erase("band"); }) < jazzSwing, "its plan with the field at " + std::to_string(band));
    for (const auto& [beats, unit] : { std::pair(3, 4), std::pair(6, 8) }) {
        Json t = jazzSong(17);
        t["meter"] = { beats, unit };
        for (Json& b : t["bars"]) b["beats"] = unit == 8 ? 2 : 3;
        check(!planOf(t) && !btg::buildEvents(btg::normalizeTrack(t.dump())).empty(), "a plan in another meter, or nothing plays");
    }
    const std::set<std::vector<int>> TIMES { RIDE, QUARTERS, { 0, 4, 8, 12, 14 }, { 0, 4, 6, 8, 12 } }, CLOSES { { 12, 14 }, { 10, 12, 14 }, { 8, 10, 12, 14 } };
    std::map<BandWay, int> count;
    Tally tally;
    for (int seed = 1; seed <= 400; ++seed) {
        Json t = jazzSong(seed);
        t["complexity"] = seed % 3 / 2.0;
        const int length = seed % 4 ? 64 : 32;
        formOf(t, standard(length));
        const std::string name = "jazz " + std::to_string(seed) + ": ";
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        ++count[way];
        check(way == jazzWay(static_cast<uint32_t>(seed)), name + "the session would think of another way");
        const bool stomp = way == jazzSwing && plan.bars[1].chords == QUARTERS && plan.bars[2].chords == QUARTERS && plan.bars[3].chords == QUARTERS, onHat = way != bossa && plan.bars[0].cymbal == "hat",
                   two = !has(stepsOf(plan.bars[1].bass), 4) && way == jazzSwing;
        if (way == jazzSwing) { tally.note("quarters", stomp); tally.note("verse on the hi-hat", onHat); if (length >= 64) tally.note("in two", two); else check(!two, name + "a short song begins in two"); }
        bool all = true, cymbals = true, foot = true, snare = true, kick = true, bass = true, chords = true, ahead = true, alike = false, idea = true;
        for (size_t i = 0; i < plan.bars.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const bool last = i + 1 == plan.bars.size(), closing = i % 8 == 7;
            if (way == bebop && !last) { // a part begins with its idea, the same in every verse, and comes back to it; the bars between answer or rest
                idea = idea && !(b.chords.empty() && i % 2 == 0) && (i % 8 || (b.chords.size() > 1 && b.chords == plan.bars[b.figure ? 16 : 0].chords)
                    || (plan.bars[i - 1].chords == plan.bars[b.figure ? 16 : 0].chords && plan.bars[i - 2].chords == plan.bars[i - 1].chords)); // no three bars alike
                tally.note("bebop: empty bars", b.chords.empty());
                if (i % 8 >= 2 && !b.chords.empty() && !plan.bars[i - 2].chords.empty()) tally.note("bebop: as two bars before", b.chords == plan.bars[i - 2].chords);
            }
            all = all && b.way == way && b.picks.empty() && b.line.empty() && b.low.empty() && b.chucks.empty() && b.open.empty() && b.muted.empty() && b.power.empty() && b.fillBeats == 0 && b.end.empty() && b.strong == b.chords;
            if (last) {
                all = all && b.kick == std::vector<int> { 0 } && b.chords == std::vector<int> { 0 } && b.cymbals == std::vector<int> { 0 } && stepsOf(b.bass) == std::vector<int> { 0 } && b.snare.empty() && b.ghosts.empty() && b.pedal.empty() && !b.push;
                continue;
            }
            cymbals = cymbals && b.cymbal == (way == bossa || (onHat && b.figure == 0) ? "hat" : "ride")
                && (way == bossa ? b.cymbals == EIGHTHS : two && i < 32 ? b.cymbals == QUARTERS : way == jazzBallad ? b.cymbals == RIDE || b.cymbals == QUARTERS : TIMES.count(b.cymbals) > 0);
            foot = foot && b.pedal == (b.cymbal == "hat" && way != bossa ? std::vector<int> {} : std::vector<int> { 4, 12 });
            if (way == bossa) snare = snare && b.ghosts.empty() && (b.snare == std::vector<int> { 0, 6, 12 } || b.snare == std::vector<int> { 4, 10 }) && b.snare != plan.bars[i + 1].snare;
            else {
                snare = snare && b.ghosts.size() <= (way == jazzSwing ? 3u : way == bebop ? 2u : 1u) && !has(b.ghosts, 0) && (b.snare.empty() || (closing && way != jazzBallad && b.ghosts.empty() && CLOSES.count(b.snare)));
                if (way != jazzBallad && closing) tally.note("the snare closes", !b.snare.empty());
            }
            if (way == bossa) kick = kick && b.kick == std::vector<int> { 0, 6, 8, 14 };
            else tally.note(way == jazzSwing ? "kicks" : way == bebop ? "bebop kicks" : "ballad kicks", static_cast<double>(b.kick.size()));
            bass = bass && has(stepsOf(b.bass), 0) && (way == jazzBallad ? within({ 0, 8 }, stepsOf(b.bass)) : way == bossa ? stepsOf(b.bass) == std::vector<int> { 0, 6, 8, 14 } : within(two && i < 32 ? std::vector<int> { 0, 8 } : QUARTERS, stepsOf(b.bass)));
            chords = chords && within(b.chords, EIGHTHS) && b.chords.size() <= (stomp ? 4u : 3u) && !(b.chords.empty() && (i % 8 == 0 || way == bossa));
            ahead = ahead && b.push == (has(b.chords, 14) && !stomp) && !(b.push && closing) && (!b.push || (has(b.kick, 14) && b.shared == std::vector<int> { 14 } && !has(plan.bars[i + 1].chords, 0)));
            alike = alike || (!stomp && way != bossa && i >= 2 && b.chords == plan.bars[i - 1].chords && b.chords == plan.bars[i - 2].chords);
            if (way == jazzSwing && !stomp) { tally.note("empty bars", b.chords.empty()); if (!b.chords.empty()) tally.note("strikes", static_cast<double>(b.chords.size())); }
            if (way == jazzSwing && !stomp && i > 0) tally.note("as the bar before", b.chords == plan.bars[i - 1].chords);
        }
        check(all, name + "another way inside the song, something it does not play, or the last bar goes on");
        check(cymbals, name + "another cymbal or another figure on it");
        check(foot, name + "the foot is not on two and four, or it is while the hi-hat keeps the time");
        check(snare, name + "the snare plays another table");
        check(kick, name + "the kick plays another table");
        check(bass, name + "the bass does not walk");
        check(chords, name + "too many strikes, one between the eighths, or a part begins without a chord");
        check(ahead, name + "a chord ahead of the bar without the kick, across a part's end, or struck again on the one");
        check(!alike, name + "three bars alike");
        check(idea, name + "a part does not begin with its idea, or rests where it belongs");
        check(plan.swung && *plan.swing == 0, name + "the sixteenths swing");
    }
    for (const auto& [way, share] : JAZZ_WAYS) check(std::abs(count[way] / 400.0 - share) <= 0.07, "way " + std::to_string(static_cast<int>(way)) + " in " + std::to_string(count[way]) + " of 400 variants");
    tally.in("strikes", 1.7, 2.5);
    tally.in("empty bars", 0.09, 0.15);
    tally.in("as the bar before", 0.05, 0.3);
    tally.in("bebop: as two bars before", 0.22, 0.4); // 18 pianists: 0.27, by chance 0.17
    tally.in("bebop: empty bars", 0.09, 0.17);
    tally.in("kicks", 1.6, 2.6);
    tally.in("bebop kicks", 0.8, 1.6);
    tally.in("ballad kicks", 1.6, 2.4);
    tally.in("verse on the hi-hat", 0.2, 0.4);
    tally.in("quarters", 0.05, 0.16);
    tally.in("in two", 0.12, 0.28);
    tally.in("the snare closes", 0.4, 0.6);
    // a half-bar chord is struck too, unless the bar is empty; a part that is asked to pick does
    int halves = 0;
    for (int seed = 1; seed <= 60; ++seed) {
        Json t = jazzSong(seed);
        t["bars"] = Json::array();
        for (const auto& [root, second] : { std::pair("D", "G"), std::pair("C", "A") }) t["bars"].push_back({ { "chord", chord(root, "min7") }, { "beats", 4 }, { "change", { { "at", 2 }, { "chord", chord(second, "dom7") } } } });
        const BandPlan plan = planOf(t);
        for (const BandBar& b : plan.bars) if (!b.chords.empty() && &b != &plan.bars.back()) { ++halves; check(b.chords.back() >= 8 && (!b.push || (b.chords.size() > 1 && b.chords[b.chords.size() - 2] >= 8)), "jazz " + std::to_string(seed) + ": the bar's second chord is not struck"); }
    }
    check(halves > 1500, "hardly a bar with two chords");
    Json t = jazzSong(17);
    t["form"]["sections"][1]["attack"] = "pick";
    const BandPlan picked = planOf(t);
    check(picked.bars[5].picks.size() == 8 && picked.bars[5].chords.empty() && !picked.bars[5].push && picked.bars[17].picks.empty(), "a part that is to pick strikes, or the others pick");
}

// The snare answers: on a step the chords strike there are at most half as many soft strokes as on one they leave free.
void jazzListensChecks() {
    std::map<bool, std::pair<double, double>> strokes; // on a strike of the chords, or not: strokes, places
    for (int seed = 1; seed <= 300; ++seed) {
        Json t = jazzSong(seed);
        formOf(t, standard(32));
        const BandPlan plan = planOf(t);
        if (!plan || (plan.bars[0].way != BandWay::jazzSwing && plan.bars[0].way != BandWay::bebop) || plan.bars[1].chords == QUARTERS) continue;
        for (const BandBar& b : plan.bars) if (b.snare.empty() && !b.pedal.empty()) for (int s = 2; s < 16; s += 2) { auto& [n, places] = strokes[has(b.chords, s)]; n += has(b.ghosts, s); ++places; }
    }
    const auto rate = [&](bool on) { return strokes[on].first / std::max(1.0, strokes[on].second); };
    check(rate(false) > 0.05 && rate(true) <= 0.5 * rate(false), "the snare on the chords " + std::to_string(rate(true)) + ", beside them " + std::to_string(rate(false)));
}

// Review Focus 3: the tempo by hand, from 40 to 200.
void jazzTempoChecks() {
    for (int bpm = 40; bpm <= 200; ++bpm) {
        const double at = swingAt(bpm), rest = (1 - at) * 60000 / bpm;
        check(bpm <= 165 ? std::fabs(at - 0.68) <= 0.005 && swingStep(bpm) == 0 : rest >= 114 && rest <= 119, "at " + std::to_string(bpm) + " bpm the short note lies at " + std::to_string(at) + ", " + std::to_string(rest) + " ms");
    }
    int steps = 0;
    for (int seed = 1; seed <= 24; ++seed) {
        Json t = jazzSong(seed);
        const auto at = [&](int bpm) { t["bpm"] = bpm; return std::pair(planOf(t), planKey(t)); };
        auto before = at(40);
        for (int bpm = 40; bpm <= 200; ++bpm) {
            auto now = at(bpm);
            const std::string name = "jazz " + std::to_string(seed) + " at " + std::to_string(bpm) + " bpm: ";
            const bool same = now.first.bars == before.first.bars && now.first.shuffle == before.first.shuffle && now.first.swung == before.first.swung;
            check(same || now.second != before.second, name + "another plan, and planKey does not see it");
            steps += now.second != before.second;
            check(now.first.shuffle == (now.first.bars[0].way == BandWay::bossa ? 0 : 6 * (swingAt(bpm) - 0.5)), name + "another swing");
            size_t most = 0;
            for (const BandBar& b : now.first.bars) most = std::max(most, b.cymbals.size());
            check(static_cast<double>(most) <= 6 * 240.0 / bpm + 1e-9, name + std::to_string(most) + " strikes of the cymbal in a bar");
            before = std::move(now);
        }
    }
    check(steps <= 24 * 8, "the plan changes " + std::to_string(steps / 24.0) + " times between 40 and 200 bpm");
}

// Where the band's off-beats lie, in the notes: at the place of its tempo, straight with the tag and in a bossa. No other tag changes the plan.
void jazzStraightChecks() {
    int places = 0;
    for (int seed = 1; seed <= 60; ++seed) for (const char* tag : { "", "straight", "swing" }) for (const int bpm : { 70, 130, 200 }) {
        Json t = jazzSong(seed);
        t["loose"] = 0.0;
        t["bpm"] = bpm;
        if (*tag) t["tags"]["rhythm"] = { tag };
        const BandPlan plan = planOf(t);
        if (!plan) { check(false, "no plan"); return; }
        const bool even = *tag == 's' && tag[1] == 't' ? true : plan.bars[0].way == BandWay::bossa;
        std::map<int, double> first; // the cymbal's or the kick's stroke on each off-beat
        for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(t.dump()))) if (e.layer == "drums" && (e.name == "ride" || e.name == "hat" || e.name == "kick")) if (const long s = std::lround(*e.beat * 4); s % 4 == 2) first.try_emplace(16 * e.bar + static_cast<int>(s), e.t);
        double low = 1, high = 0;
        for (const auto& [step, at] : first) { const double x = at * bpm / 60 - (step - 2) / 4.0; low = std::min(low, x); high = std::max(high, x); ++places; }
        const double want = even ? 0.5 : swingAt(bpm);
        check(first.empty() || (low > want - 0.01 && high < want + 0.01), "jazz " + std::to_string(seed) + " " + tag + " at " + std::to_string(bpm) + ": the off-beats lie at " + std::to_string(low) + " to " + std::to_string(high));
    }
    check(places > 20000, "hardly an off-beat");
    for (const auto& [category, tag] : { std::pair("mood", "dreamy"), std::pair("mood", "psychedelic"), std::pair("mood", "dark"), std::pair("rhythm", "funky"), std::pair("rhythm", "swing"), std::pair("drums", "halftime"), std::pair("drums", "driving"),
             std::pair("chordSound", "ringing"), std::pair("chordSound", "mellow"), std::pair("bassSound", "plucky"), std::pair("synths", "arpeggio") }) for (int seed = 1; seed <= 12; ++seed) {
        Json t = jazzSong(seed), u = t;
        u["tags"][category] = Json::array({ tag });
        const BandPlan a = planOf(t), b = planOf(u);
        check(a.bars == b.bars && a.shuffle == b.shuffle && planKey(t) == planKey(u), std::string("another plan with the tag ") + tag);
    }
}

// The walking bass, from the notes as they are played: bar by bar, a tone for each step it plays.
using Walk = std::vector<std::map<int, int>>;
Walk walkOf(const Json& t, size_t bars) {
    Walk out(bars);
    for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(t.dump()))) if (e.layer == "bass") out[static_cast<size_t>(e.bar)][static_cast<int>(std::lround(*e.beat * 4))] = e.midi;
    return out;
}
Json walkSong(int seed, const std::vector<Json>& parts) { // the bass alone: the plan is the same, the song built sooner
    Json t = jazzSong(seed);
    t["complexity"] = 0.5;
    for (const char* layer : { "drums", "chords", "pad" }) t["layers"][layer] = false;
    formOf(t, parts);
    return t;
}
std::vector<int> onBeats(const std::map<int, int>& bar) { std::vector<int> out; for (const auto& [step, tone] : bar) if (step % 4 == 0) out.push_back(tone); return out; }

void walkRules(const std::string& name, const Json& t, Tally& tally) {
    using enum BandWay;
    const auto places = placesOf(t);
    const BandPlan plan = planOf(t);
    const Walk walk = walkOf(t, places.size());
    const std::vector<int> keyScale = modePcs(t.at("key").at("root").get<std::string>(), t.at("key").at("mode").get<std::string>());
    const auto rootAt = [&](size_t i, int s) { return pc(chordOf(t, places[i], s).at("root").get<std::string>()); };
    const auto lowThree = [&](size_t i, int s) { // the chord's root, third (none in an open chord) and fifth
        std::set<int> out;
        for (const int m : chordTones({ chordOf(t, places[i], s).at("root"), chordOf(t, places[i], s).at("quality") }, 3)) if (const int up = (m - rootAt(i, s) + 144) % 12; up == 0 || up == 3 || up == 4 || (up >= 6 && up <= 8)) out.insert(m % 12);
        return out;
    };
    const auto split = [&](size_t i) { return entryOf(t, places[i]).contains("change"); };
    const BandWay way = plan.bars[0].way;
    const bool two = way == jazzSwing && !has(stepsOf(plan.bars[0].bass), 4);
    bool beats = true, one = true, second = true, range = true, leaps = true, repeats = true, leading = true, clash = true, own = true, rests = true;
    for (size_t i = 0; i < walk.size(); ++i) {
        const auto& bar = walk[i];
        const bool last = i + 1 == walk.size(), walks = (way == jazzSwing || way == bebop) && !(two && i < 32) && !last;
        std::vector<int> planned = plan.bars[i].walk, played;
        for (const auto& [step, tone] : bar) played.push_back(tone);
        own = own && planned == played && planned.size() == plan.bars[i].bass.size();
        if (!bar.count(0)) { beats = false; continue; }
        const bool fresh = places[i].bar == 0 || !walks || chordOf(t, places[i], 0) != chordOf(t, places[i - 1], 12);
        one = one && (bar.at(0) % 12 == rootAt(i, 0) || (!fresh && lowThree(i, 0).count(bar.at(0) % 12)));
        if (!fresh) tally.note("roots on a chord that stays", bar.at(0) % 12 == rootAt(i, 0));
        if (last) { rests = bar.size() == (split(i) ? 2u : 1u) && (!split(i) || (bar.count(8) && bar.at(8) % 12 == rootAt(i, 8))); range = range && bar.at(0) >= 28 && bar.at(0) <= 48; continue; }
        if (split(i)) second = second && bar.count(8) && bar.at(8) % 12 == rootAt(i, 8);
        // the tones in a row, with the one they lead to
        std::vector<std::pair<int, int>> line(bar.begin(), bar.end());
        if (!walk[i + 1].count(0)) { beats = false; continue; }
        line.emplace_back(16, walk[i + 1].at(0));
        for (size_t k = 0; k + 1 < line.size(); ++k) {
            const auto [step, tone] = line[k];
            const auto next = line[k + 1];
            range = range && tone >= 28 && tone <= 48;
            leaps = leaps && std::abs(next.second - tone) <= 12;
            const bool ahead = way == bossa && step == 14; // the bossa's last tone is the next chord's
            const std::set<int> chord = ahead ? classesAt(t, places[i + 1], 0) : classesAt(t, places[i], step);
            const bool ornament = walks && step % 4 != 0;
            if (!ornament && !chord.count(tone % 12) && !has(keyScale, tone % 12)) {
                const auto to = line[k + 1].first % 4 ? line[k + 2] : next;
                leading = leading && (to.first == 16 || (to.first == 8 && split(i))) && std::abs(to.second - tone) == 1;
            }
        }
        if (walks) {
            const std::vector<int> four = onBeats(bar);
            beats = beats && four.size() == 4 && bar.size() <= 5;
            if (four.size() != 4) continue;
            for (const auto& [step, tone] : bar) if (step % 4) repeats = repeats && step % 2 == 0 && tone == four[static_cast<size_t>(step / 4)];
            for (int k = 0; k < 4; ++k) {
                const int to = k < 3 ? four[static_cast<size_t>(k + 1)] : line.back().second, step = std::abs(to - four[static_cast<size_t>(k)]);
                repeats = repeats && step > 0;
                tally.note("small steps", step <= 2);
                if (k > 0) tally.note("turns", (to > four[static_cast<size_t>(k)]) != (four[static_cast<size_t>(k)] > four[static_cast<size_t>(k - 1)]));
                if (k == 3) tally.note("a semitone into the one", step == 1);
            }
            if (!split(i)) for (const int k : { 1, 2 }) { // no tone of the scale beside one of the chord that is not in it
                const std::set<int> chord = classesAt(t, places[i], 4 * k);
                const int tone = four[static_cast<size_t>(k)] % 12;
                if (!chord.count(tone)) for (const int c : chord) clash = clash && (has(keyScale, c) || ((c - tone + 12) % 12 != 1 && (tone - c + 12) % 12 != 1));
                const int root = rootAt(i, 4 * k), up = (tone - root + 12) % 12, other = up == 3 || up == 10 ? up + 1 : up == 4 || up == 11 ? up - 1 : -1; // Ab7 over Abm7
                clash = clash && (chord.count(tone) || other < 0 || !chord.count((root + other) % 12));
            }
            tally.note("ornaments", bar.size() == 5);
        } else if (way == bossa) {
            const std::set<int> next = classesAt(t, places[i + 1], 0);
            beats = beats && bar.size() == 4 && bar.count(6) && bar.count(8) && bar.count(14);
            if (bar.size() == 4) one = one && lowThree(i, 6).count(bar.at(6) % 12) && bar.at(6) % 12 != rootAt(i, 6) && (split(i) || bar.at(8) == bar.at(6)) && next.count(bar.at(14) % 12);
        } else {
            beats = beats && bar.count(8) && bar.size() == (bar.count(14) ? 3u : 2u);
            if (bar.count(8)) one = one && lowThree(i, 8).count(bar.at(8) % 12) && (split(i) || bar.at(8) % 12 != rootAt(i, 8));
            tally.note("leading tones in two", bar.count(14) > 0);
        }
    }
    check(own, name + "the bass plays other tones than the plan's");
    check(beats, name + "a beat without a tone, or too many");
    check(one, name + "a new chord without its root, or a tone that is none of the chord's low three");
    check(second, name + "the bar's second chord without its root");
    check(range, name + "outside 28 to 48");
    check(leaps, name + "a leap over an octave");
    check(repeats, name + "a tone twice in a row, or an ornament on another tone");
    check(leading, name + "a tone foreign to scale and chord leads nowhere");
    check(clash, name + "a tone of the scale beside a foreign one of the chord");
    check(rests, name + "the last bar goes on");
}

void jazzWalkChecks() {
    static const char* const NAMES[] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    Tally tally;
    // the seventh chord on a tone of the scale
    const auto seventh = [&](const std::vector<int>& scale, int k) {
        const auto up = [&](int n) { return (scale[static_cast<size_t>((k + n) % 7)] - scale[static_cast<size_t>(k)] + 12) % 12; };
        return std::pair(NAMES[scale[static_cast<size_t>(k)]], up(2) == 4 ? (up(6) == 11 ? "maj7" : "dom7") : up(4) == 6 ? "m7b5" : "min7");
    };
    for (const char* mode : { "minor", "major", "dorian", "phrygian", "lydian", "mixolydian" }) for (const char* key : NAMES) {
        const std::vector<int> scale = modePcs(key, mode);
        const auto on = [&](int k) { return seventh(scale, k); };
        const std::vector<std::vector<std::pair<const char*, const char*>>> lists { { on(1), on(4), on(0), on(5) }, { on(1), on(1), on(4), on(4), on(0), on(0) }, { on(2), on(5), on(1), on(4) } };
        for (int seed = 1; seed <= 20; ++seed) {
            Json t = walkSong(seed, seed % 5 ? standard(32) : standard(64));
            t["key"] = { { "root", key }, { "mode", mode } };
            const int list = seed % 3;
            walkRules(std::string("jazz walk ") + std::to_string(seed) + " in " + key + " " + mode + ", list " + std::to_string(list) + ": ", withChords(t, lists[static_cast<size_t>(list)], list == 2 ? 2 : 0), tally);
        }
    }
    tally.in("small steps", 0.35, 0.55);
    tally.in("turns", 0.35, 0.6);
    tally.in("a semitone into the one", 0.3, 0.5);
    tally.in("ornaments", 0.25, 0.45);
    tally.in("roots on a chord that stays", 0.42, 0.58);
    tally.in("leading tones in two", 0.2, 0.45);
    // Review Focus 2: chords by hand that are not the key's, one or two a bar; and chords of every kind
    for (int seed = 1; seed <= 20; ++seed) for (const int at : { 0, 2 }) {
        Json t = walkSong(seed, standard(32));
        t["key"] = { { "root", "C" }, { "mode", "major" } };
        const std::string name = "jazz walk " + std::to_string(seed) + (at ? ", two a bar, " : ", ");
        walkRules(name + "foreign chords: ", withChords(t, { { "F#", "dom7" }, { "Bb", "maj7" }, { "Ab", "min7" } }, at), tally);
        walkRules(name + "mixed chords: ", withChords(t, MIXED, at), tally);
        walkRules(name + "open chords: ", withChords(t, { { "C", "sus2" }, { "D", "power" }, { "B", "dim7" }, { "G", "aug" }, { "C", "maj" } }, at), tally);
    }
    // Review Focus 1: one chord over 32 bars stays in motion
    for (int seed = 1; seed <= 60; ++seed) {
        Json t = walkSong(seed, { part("verse", 32) });
        t["key"] = { { "root", "C" }, { "mode", "major" } };
        withChords(t, { { "D", "min7" } });
        const std::string name = "jazz walk " + std::to_string(seed) + " on Dm7: ";
        walkRules(name, t, tally);
        if (const BandWay way = planOf(t).bars[0].way; way != BandWay::jazzSwing && way != BandWay::bebop) continue;
        std::set<std::vector<int>> bars;
        int low = 99, high = 0, alike = 0;
        std::vector<int> before;
        for (const auto& bar : walkOf(t, 32)) {
            const std::vector<int> tones = onBeats(bar);
            alike += tones == before;
            bars.insert(before = tones);
            for (const int m : tones) { low = std::min(low, m); high = std::max(high, m); }
        }
        check(bars.size() >= 12, name + "only " + std::to_string(bars.size()) + " different bars");
        check(alike == 0, name + std::to_string(alike) + " bars like the one before");
        check(high - low >= 12, name + "it moves over " + std::to_string(high - low) + " semitones only");
    }
    // a part edited: the others keep their bass, but for the beat that leads into the part and out of it
    for (int seed = 1; seed <= 40; ++seed) {
        Json t = walkSong(seed, standard(32));
        const Walk before = walkOf(t, 32);
        t["form"]["sections"][1]["bars"] = 12;
        t["length"] = 36;
        const Walk longer = walkOf(t, 36);
        t["form"]["sections"][1]["bars"] = 8;
        t["length"] = 32;
        const size_t own = t.at("bars").size();
        t["bars"].push_back({ { "chord", chord("Eb", "maj7") }, { "beats", 4 } });
        t["progressions"] = { { { "start", 0 }, { "length", own } }, { { "start", own }, { "length", 1 } } };
        t["form"]["sections"][1]["progression"] = 1;
        const Walk other = walkOf(t, 32);
        bool same = true;
        for (size_t i = 0; i < 32; ++i) {
            if (i >= 8 && i < 16) continue;
            const auto until = [&](const Walk& w, size_t at) { std::map<int, int> out = w[at]; if (i == 7) std::erase_if(out, [](const auto& s) { return s.first >= 12; }); return out; };
            same = same && until(other, i) == until(before, i) && until(longer, i < 8 ? i : i + 4) == until(before, i);
        }
        check(same, "jazz walk " + std::to_string(seed) + ": an edit of one part changes the bass of another");
        check(other[8].at(0) % 12 == 3, "jazz walk " + std::to_string(seed) + ": the edited part plays its old chords");
    }
    // each tone lasts nearly to the next
    for (int seed = 1; seed <= 20; ++seed) {
        Json t = walkSong(seed, standard(32));
        t["loose"] = 0.0;
        std::vector<btg::Event> notes;
        for (const btg::Event& e : btg::buildEvents(btg::normalizeTrack(t.dump()))) if (e.layer == "bass") notes.push_back(e);
        bool held = true;
        for (size_t k = 0; k + 1 < notes.size(); ++k) { const double way = notes[k + 1].t - notes[k].t; held = held && notes[k].dur >= 0.85 * way && notes[k].dur <= 0.97 * way; }
        check(held, "jazz walk " + std::to_string(seed) + ": a tone breaks off, or sounds into the next");
    }
}

// What the players make of the plan, from the notes; `loose` at 0, so that every note is where it is written.
struct PlayedBar { std::map<int, std::vector<btg::Event>> chords; std::multiset<std::string> drums; }; // one bar: the chords by step, "name@step" of the drums
std::vector<PlayedBar> playedBy(const Events& events, size_t bars) {
    std::vector<PlayedBar> out(bars);
    for (const btg::Event& e : events) {
        if (e.layer == "chords" && e.type == btg::Event::Type::note) out[static_cast<size_t>(e.bar)].chords[static_cast<int>(std::lround(*e.beat * 4))].push_back(e);
        if (e.layer == "drums" && e.type == btg::Event::Type::hit) out[static_cast<size_t>(e.bar)].drums.insert(e.name + "@" + std::to_string(std::lround(*e.beat * 400) / 100.0));
    }
    return out;
}
const std::map<std::string, Json> COMPERS { { "guitar", { { "id", "sample" }, { "variant", "jazz" } } }, { "piano", { { "id", "sample" }, { "variant", "cp80" } } }, { "epiano", { { "id", "epiano" }, { "variant", "rhodes" } } },
                                            { "organ", { { "id", "organ" }, { "variant", "jazz" } } }, { "synth", { { "id", "synth" }, { "variant", "classic" } } } };
Json compedBy(int seed, const std::string& who, bool split = false) {
    Json t = jazzSong(seed);
    t["loose"] = 0.0;
    t["keys"] = 1;
    t["voices"]["chords"] = COMPERS.at(who);
    formOf(t, standard(32));
    return withChords(t, { { "D", "min7" }, { "G", "dom7" }, { "C", "maj7" }, { "A", "m7b5" } }, split ? 2 : 0);
}

void jazzPlayChecks() {
    using enum BandWay;
    const auto notesOf = [](const Json& t) { return btg::buildEvents(btg::normalizeTrack(t.dump())); };
    std::pair<double, int> kicks, rides, hats, time, feet, guitar, keys; // time: the ride between the beats too
    int pushes = 0, strikes = 0;
    for (int seed = 1; seed <= 100; ++seed) for (const auto& [who, voice] : COMPERS) for (const bool split : { false, true }) {
        const Json t = compedBy(seed, who, split);
        const std::string name = "jazz " + std::to_string(seed) + ", " + who + (split ? ", two a bar: " : ": ");
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        const auto places = placesOf(t);
        const Events events = notesOf(t);
        const std::vector<PlayedBar> played = playedBy(events, places.size());
        const double beat = 60.0 / t.at("bpm").get<double>();
        if (who == "guitar") { // the drums are the plan's, no stroke more and none less
            bool drums = true, closes = true;
            for (size_t i = 0; i < played.size(); ++i) {
                const BandBar& b = plan.bars[i];
                std::multiset<std::string> want;
                const auto on = [&](const std::string& what, const std::vector<int>& steps) { for (const int s : steps) want.insert(what + "@" + std::to_string(std::lround(s * 100) / 100.0)); };
                on("kick", b.kick); on(b.cymbal, b.cymbals); on("hatPedal", b.pedal); on("snare", b.ghosts); on(way == bossa ? "sideStick" : "snare", b.snare);
                drums = drums && played[i].drums == want;
            }
            double last = 0;
            for (const btg::Event& e : events) if (e.layer == "drums" && e.type == btg::Event::Type::hit) {
                const int s = static_cast<int>(std::lround(*e.beat * 4));
                const BandBar& b = plan.bars[static_cast<size_t>(e.bar)];
                if (e.name == "kick" && !has(b.shared, s)) { kicks.first += e.vel; ++kicks.second; }
                if (e.name == "ride" && s % 4 == 0) { rides.first += e.vel; ++rides.second; }
                if (e.name == "hat" && s % 4 == 0) { hats.first += e.vel; ++hats.second; }
                if (e.name == "ride") { time.first += e.vel; ++time.second; }
                if (e.name == "hatPedal" && way != bossa) { feet.first += e.vel; ++feet.second; }
                if (e.name == "snare" && has(b.snare, s)) { closes = closes && e.vel < 0.6 && (s == b.snare.front() || e.vel > last); last = e.vel; }
            }
            check(drums, name + "the drums play something else than the plan");
            check(closes, name + "the snare's last strokes do not rise, or are loud");
        }
        const bool lies = who == "organ" || who == "synth";
        bool figure = true, tones = true, ahead = true, length = true, over = true, rootless = true;
        for (size_t i = 0; i < played.size(); ++i) {
            const BandBar& b = plan.bars[i];
            const int change = split ? 8 : 16;
            std::vector<int> steps;
            for (const auto& [s, notes] : played[i].chords) steps.push_back(s);
            if (!lies) figure = figure && steps == b.chords;
            for (const auto& [s, notes] : played[i].chords) {
                const bool pushed = !lies && b.push && s == 14;
                const std::set<int> chord = pushed ? classesAt(t, places[i + 1], 0) : classesAt(t, places[i], s);
                const int root = pc((pushed ? chordOf(t, places[i + 1], 0) : chordOf(t, places[i], s)).at("root").get<std::string>());
                ++strikes;
                pushes += pushed;
                tones = tones && notes.size() <= 4 && notes.size() >= 1;
                for (const btg::Event& e : notes) {
                    (pushed ? ahead : tones) = (pushed ? ahead : tones) && chord.count(e.midi % 12);
                    if (who != "guitar") rootless = rootless && e.midi % 12 != root;
                }
                if (lies) continue;
                for (const btg::Event& e : notes) { auto& hand = who == "guitar" ? guitar : keys; hand.first += e.vel; ++hand.second; }
                // how long: to the next strike or the chord's end at most, in the ballad all the way there, else short
                const auto next = std::find_if(b.chords.begin(), b.chords.end(), [&](int x) { return x > s; });
                const auto timeOf = [&](size_t bar, int step) { return (4 * static_cast<double>(bar) + step / 4.0 + (step % 4 == 2 && plan.shuffle > 0 ? swingAt(t.at("bpm")) - 0.5 : 0)) * beat; };
                const std::vector<int>* then = i + 1 < played.size() ? &plan.bars[i + 1].chords : nullptr;
                const double from = timeOf(i, s), until = pushed ? timeOf(i + 1, std::min(split ? 8 : 16, then->empty() ? 16 : then->front())) : timeOf(i, std::min(s < change ? change : 16, next == b.chords.end() ? 16 : *next));
                for (const btg::Event& e : notes) {
                    const double most = who != "guitar" && (way == jazzSwing || way == bebop) && b.level == 1 ? 2.25 : way == jazzSwing ? 0.92 : way == bebop ? 0.62 : way == bossa ? 0.77 : 99;
                    const bool rings = way == jazzBallad || i + 1 == played.size();
                    length = length && std::abs(e.t - from) < 0.002 && e.t + e.dur <= until + 0.01 && (rings ? e.t + e.dur >= until - 0.01 : e.dur <= most * beat && e.dur >= 0.1 * beat);
                    if (pushed) over = over && e.t + e.dur > 4 * beat * static_cast<double>(i + 1) + 0.02;
                }
            }
        }
        check(figure, name + "the chords do not play the plan's figure");
        check(tones, name + "a tone of another chord, or more than four");
        check(ahead, name + "a chord ahead of the bar that is not the next one");
        check(length, name + "a chord too long or too short");
        check(over, name + "a chord ahead of the bar ends with it");
        check(rootless, name + "the keys play the root");
        // the last bar
        const auto& end = played.back();
        double rests = 0;
        for (const btg::Event& e : events) if (e.bar + 1 == static_cast<int>(places.size()) && e.layer == "bass") rests = std::max(rests, e.t + e.dur);
        check(!end.chords.empty() && end.drums.count("kick@0.000000") == 1 && end.drums.size() == 2 && end.chords.rbegin()->first == (split ? 8 : 0) && rests > (4 * static_cast<double>(places.size()) - 0.5) * beat, name + "the last bar does not ring out");
    }
    check(strikes > 20000 && pushes > 1500, "hardly a chord, or none ahead of the bar: " + std::to_string(strikes) + ", " + std::to_string(pushes));
    check(kicks.first / kicks.second <= 0.65 * rides.first / rides.second, "the kick at " + std::to_string(kicks.first / kicks.second) + ", the ride at " + std::to_string(rides.first / rides.second));
    // 26 recordings of five drummers: the ride at 0.6 of the full strength. Softer, and nobody hears the time under the bass. The hi-hat, by foot or by stick, lies under it (heard on 2026-12-29: too loud at 0.8 and 0.6)
    const double onRide = rides.first / rides.second, onHat = hats.first / hats.second, byFoot = feet.first / feet.second;
    check(std::abs(time.first / time.second - 0.6) <= 0.05, "the ride at " + std::to_string(time.first / time.second));
    check(byFoot > 0.4 * onRide && byFoot < 0.6 * onRide && onHat > 0.45 * onRide && onHat < 0.65 * onRide, "the ride on the beat at " + std::to_string(onRide) + ", the hi-hat at " + std::to_string(onHat) + ", the foot at " + std::to_string(byFoot));
    check(std::abs(keys.first / keys.second / (guitar.first / guitar.second) - 0.7) <= 0.08, "the keys at " + std::to_string(keys.first / keys.second) + ", the guitar at " + std::to_string(guitar.first / guitar.second)); // as strong as the guitar they are 4 dB over the bass and 8 over the drums
    // Review Focus 4: who does not play changes nothing for the others, and the guitar comes back as it was; a led guitar has no root below its four tones
    const auto lines = [&](const Json& t, const std::string& without) {
        std::vector<std::string> out;
        for (const btg::Event& e : notesOf(t)) if (e.layer != without && (without != "chords" || e.layer != "pad") && (e.type == btg::Event::Type::note || e.type == btg::Event::Type::hit)) out.push_back(e.layer + e.name + std::to_string(e.midi) + " " + std::to_string(e.t) + " " + std::to_string(e.dur) + " " + std::to_string(e.vel));
        std::sort(out.begin(), out.end());
        return out;
    };
    for (int seed = 1; seed <= 100; ++seed) {
        const Json t = compedBy(seed, "guitar", seed % 2 == 0);
        const std::string name = "jazz " + std::to_string(seed) + ": ";
        for (const char* layer : { "bass", "drums" }) {
            Json u = t;
            u["layers"][layer] = false;
            check(lines(u, layer) == lines(t, layer), name + "without " + layer + " the others play something else");
        }
        for (const char* who : { "piano", "organ" }) check(lines(compedBy(seed, who, seed % 2 == 0), "chords") == lines(t, "chords"), name + "with " + who + " the others play something else");
        Json led = t;
        led["jobs"]["chords"] = "led";
        bool four = true;
        for (const PlayedBar& bar : playedBy(notesOf(led), 32)) for (const auto& [s, notes] : bar.chords) four = four && notes.size() <= 4 && notes.front().midi >= 50;
        check(four, name + "the led guitar plays low");
        // a part's crash sounds when it is asked for only; the preview of the progression has every chord on its own one
        Json loud = t;
        loud["form"]["sections"][2]["crash"] = true;
        const auto crashes = [&](const Json& x) { const Events all = notesOf(x); return std::count_if(all.begin(), all.end(), [](const btg::Event& e) { return e.name == "crash"; }); };
        check(crashes(t) == 0 && crashes(loud) == 1, name + "a crash nobody asked for, or none where it was");
        Json alone = t;
        alone["layers"]["drums"] = alone["layers"]["bass"] = alone["layers"]["pad"] = false;
        alone["form"]["feel"]["pauses"] = 0;
        for (const char* who : { "guitar", "piano", "organ" }) {
            alone["voices"]["chords"] = COMPERS.at(who);
            bool heard = true;
            const auto bars = playedBy(notesOf(alone), 32);
            for (const PlayedBar& bar : bars) heard = heard && (std::string(who) == "organ" ? &bar != &bars.front() || bar.chords.count(0) : bar.chords.count(0) && bar.chords.size() == (seed % 2 ? 1u : 2u));
            check(heard, name + "the preview leaves out a chord with " + who);
        }
        Json both = alone;
        both["layers"]["bass"] = true;
        check(planKey(alone) != planKey(both), name + "planKey does not see that the chords are alone");
    }
}

// The hands of a pianist where the bass walks, as counted in 76 songs of 18 pianists (C:/dev/song-study, results/jazz-piano.txt; the numbers beside the bounds): a tone on top that moves
// though the chord stays, long strikes only where there is room, accents that differ. The ballad, the bossa and the four quarters keep their three tones.
void jazzPianoChecks() {
    using enum BandWay;
    Tally tally;
    for (int seed = 1; seed <= 200; ++seed) for (const char* who : { "piano", "epiano" }) for (const bool stays : { false, true }) {
        Json t = compedBy(seed, who);
        if (stays) t = withChords(t, { { "C", "maj7" } }, 0);
        const std::string name = "jazz piano " + std::to_string(seed) + ", " + who + (stays ? ", one chord: " : ": ");
        const BandPlan plan = planOf(t);
        const BandWay way = plan.bars[0].way;
        const bool free = (way == jazzSwing || way == bebop) && plan.bars[1].level == 1;
        const auto played = playedBy(btg::buildEvents(btg::normalizeTrack(t.dump())), 32);
        const double beat = 60.0 / t.at("bpm").get<double>();
        bool tones = true, room = true;
        for (size_t start = 0; start < 32; start += 8) {
            std::vector<double> accents;
            int top = 0;
            size_t of = 0; // the bar of the strike before
            for (size_t i = start; i < std::min<size_t>(start + 8, 31); ++i) for (auto it = played[i].chords.begin(); it != played[i].chords.end(); ++it) {
                std::vector<int> midi;
                for (const btg::Event& e : it->second) midi.push_back(e.midi);
                std::sort(midi.begin(), midi.end());
                if (!free) { tones = tones && midi.size() == 3; continue; }
                tones = tones && midi.size() == 4 && midi[3] >= 63 && midi[3] <= 77 && midi[3] - midi[2] >= 3;
                const bool push = plan.bars[i].push && it->first == 14;
                const int until = push ? 16 + pushEnd(plan.bars[i + 1], -1) : std::next(it) == played[i].chords.end() ? 16 : std::next(it)->first;
                const bool held = it->second.front().dur > 1.1 * beat;
                room = room && (!held || until - it->first >= 6);
                if (until - it->first >= 6) tally.note("held where there is room", held);
                accents.push_back(it->second.front().vel);
                if (top) { tally.note("the top tone stays", midi[3] == top); tally.note("the top tone leaps", std::abs(midi[3] - top) > 5); }
                if (top && of == i && !push) tally.note("another top tone on the same chord", midi[3] != top);
                top = midi[3];
                of = i;
            }
            if (accents.size() < 6) continue;
            double sum = 0, square = 0;
            for (const double v : accents) { sum += v; square += v * v; }
            const double mean = sum / static_cast<double>(accents.size());
            tally.note("accents", std::sqrt(square / static_cast<double>(accents.size()) - mean * mean) / mean);
        }
        check(tones, name + (free ? "a strike without a tone on top, or that one out of its place" : "another hand than three tones"));
        check(room, name + "a chord is held where the next one is near");
    }
    tally.in("held where there is room", 0.38, 0.55);          // 0.40 to 0.53, by how much room there is
    tally.in("accents", 0.09, 0.15);                           // 0.12
    tally.in("the top tone stays", 0.2, 0.5);                  // 0.30
    tally.in("the top tone leaps", 0, 0.2);                    // 0.17
    tally.in("another top tone on the same chord", 0.4, 0.65); // 0.47
}

// The style in the app: every way at its tempo and with its chord instrument, nothing taken back that was set by hand, the crash only where one is set.
void jazzSessionChecks() {
    using enum BandWay;
    const auto stateOf = [](const Played& p) { return Json::parse(p.session.state()); };
    const auto wayOf = [](int variant) { return jazzWay(static_cast<uint32_t>(variant)); };
    const auto first = [&](BandWay way) { int v = 1; while (wayOf(v) != way) ++v; return v; };
    const auto next = [](Played& p, int variant) { p.act({ { "action", "newVariant" }, { "variant", variant } }); };
    const auto style = [](Played& p, const char* id) { p.act({ { "action", "setStyle" }, { "style", id }, { "from", "play" } }); };
    const std::map<BandWay, std::pair<int, std::string>> own { { jazzSwing, { 126, "sample/jazz" } }, { bebop, { 184, "sample/cp80" } }, { jazzBallad, { 70, "epiano/rhodes" } }, { bossa, { 130, "sample/jazz" } } };
    const auto voicesOf = [&](const Played& p) { const Json all = completeVoices(stateOf(p).at("track").at("voices")); std::map<std::string, std::string> out; for (const char* layer : { "drums", "bass", "chords" }) out[layer] = all.at(layer).at("id").get<std::string>() + "/" + all.at(layer).at("variant").get<std::string>(); return out; };
    const auto fits = [&](const Played& p, int variant, const std::string& what) {
        const Json state = stateOf(p), & t = state.at("track");
        const auto& [bpm, chords] = own.at(wayOf(variant));
        check(t.at("bpm") == bpm, p.name + what + ": another tempo than its way's, " + t.at("bpm").dump());
        check(voicesOf(p) == std::map<std::string, std::string> { { "drums", "sample/standard" }, { "bass", "sample/meat" }, { "chords", chords } }, p.name + what + ": other instruments than its way's: " + Json(voicesOf(p)).dump());
        check((state.at("amps").at("chords").at("preset") == "off") == (chords != "sample/jazz"), p.name + what + ": the chords play through the amp " + state.at("amps").at("chords").at("preset").dump());
        check(t.at("layers").at("pad") == false && t.at("layers").at("lead") == false, p.name + what + ": pad or lead play");
        check(state.at("chordColor") == "sevenths" || state.at("chordColor") == "jazz", p.name + what + ": the colour " + state.at("chordColor").dump());
        check(t.at("form").at("template") == "jazz", p.name + what + ": the form " + t.at("form").at("template").dump());
        check(btg::bandOf(p.session.track()).bars.front().way == wayOf(variant), p.name + what + ": another way");
    };
    for (const auto& [way, _] : own) {
        Played song("funk", first(way));
        const Json before = stateOf(song);
        style(song, "jazz");
        fits(song, first(way), "the style chosen");
        const Json there = stateOf(song);
        style(song, "funk"); // the song and its sound as they were, and Jazz as it was
        const Json after = stateOf(song);
        check(Json::diff(before.at("track"), after.at("track")).empty() && Json::diff(before.at("amps"), after.at("amps")).empty(), song.name + "funk is another one after Jazz: " + Json::diff(before, after).dump().substr(0, 300));
        style(song, "jazz");
        const Json again = stateOf(song);
        check(Json::diff(there.at("track"), again.at("track")).empty() && Json::diff(there.at("amps"), again.at("amps")).empty(), song.name + "Jazz is another one after funk: " + Json::diff(there, again).dump().substr(0, 300));
    }
    // the band strikes softly: the drums sound louder by the style's `drumsLevel`, whatever kit plays, or the time would lie under the bass; the kit's own fine value stays its own
    for (const Json& kit : { Json { { "id", "sample" }, { "variant", "brushes" } }, Json { { "id", "synth" }, { "variant", "classic" } } }) for (const char* id : { "jazz", "blues" }) {
        Played p(id, 1);
        p.act({ { "action", "setVoice" }, { "layer", "drums" }, { "id", kit.at("id") }, { "variant", kit.at("variant") } });
        const Json tuning = Json::parse(p.session.tuning());
        check(tuning.at("mix/style").value("drums", 0.0) == (std::string(id) == "jazz" ? 5 : 0) && !tuning.contains("drums/sample/brushes"), std::string(id) + " with " + kit.dump() + ": " + tuning.dump());
    }
    std::set<BandWay> met;
    int second = 0;
    Played song("jazz", 1);
    for (int v = 1; v <= 60; ++v) {
        next(song, v);
        fits(song, v, "variant " + std::to_string(v));
        met.insert(wayOf(v));
        const Json state = stateOf(song);
        const size_t many = state.at("progressions").size();
        second += many > 1;
        for (const Json& p : state.at("track").at("form").at("sections")) check(p.value("progression", 0) == (p.at("type") == "chorus" && many > 1 ? 1 : 0), song.name + "variant " + std::to_string(v) + ": a part plays another progression than its own");
    }
    check(met.size() == 4 && second > 20, "a way never comes, or a second progression only in " + std::to_string(second) + " of 60 variants");
    // what is set by hand stays: the tempo and an instrument, the others go on with the way
    song.act({ { "action", "setTempo" }, { "bpm", 144 }, { "from", "play" } });
    song.act({ { "action", "setVoice" }, { "layer", "chords" }, { "id", "organ" }, { "variant", "jazz" } });
    for (int v = 1; v <= 30; ++v) {
        next(song, v);
        check(stateOf(song).at("track").at("bpm") == 144 && voicesOf(song).at("chords") == "organ/jazz", song.name + "variant " + std::to_string(v) + " takes the tempo or the organ chosen by hand back");
    }
    { // the crash: the inspector shows none until one is set, and that one is played; in Metal the same part has one of its own
        Played one("jazz", first(jazzSwing));
        const auto shown = [&] { std::vector<bool> out; const Json derived = Json::parse(one.session.derived()); for (const Json& p : derived.at("form").at("parts")) out.push_back(p.at("crash")); return out; };
        const auto played = [&] { std::set<int> bars; for (const btg::Event& e : btg::buildEvents(one.session.track())) if (e.name == "crash") bars.insert(e.bar); return bars; };
        check(std::ranges::count(shown(), true) == 0 && played().empty(), "Jazz shows or plays a crash nobody asked for: " + Json(shown()).dump() + Json(played()).dump() + stateOf(one).at("track").at("form").dump());
        one.act({ { "action", "selectPart" }, { "index", 2 } });
        one.act({ { "action", "editPart" }, { "field", "crash" }, { "value", true } });
        check(shown().at(2) && std::ranges::count(shown(), true) == 1 && played() == std::set<int> { 16 }, "the crash set for the third part is not shown, or not played");
        one.act({ { "action", "editPart" }, { "field", "crash" }, { "value", false } });
        check(!shown().at(2) && played().empty(), "the crash stays after it is taken away");
    }
    std::set<BandWay> filled;
    for (int v = 1; v <= 24; ++v) { // the transition set by hand: with "fill" the snare always closes the part before, with "none" never, and nothing else changes; in every way of playing
        Played one("jazz", v);
        one.act({ { "action", "selectPart" }, { "index", 2 } });
        const auto barsWith = [&](const char* transition) {
            one.act({ { "action", "editPart" }, { "field", "transition" }, { "value", transition } });
            std::map<int, std::multiset<std::string>> bars;
            for (const btg::Event& e : btg::buildEvents(one.session.track())) if (!e.layer.empty()) bars[e.bar].insert(e.layer + e.name + std::to_string(*e.beat) + "/" + std::to_string(e.midi));
            return bars;
        };
        const auto none = barsWith("none");
        const BandPlan without = planOf(stateOf(one).at("track"));
        auto fill = barsWith("fill");
        const BandPlan with = planOf(stateOf(one).at("track"));
        const BandWay way = with.bars[0].way;
        const std::vector<int>& close = with.bars[15].snare;
        filled.insert(way);
        check(close.size() >= 2 && close.back() == 14 && close.front() >= 8 && (way == bossa || without.bars[15].snare.empty()), song.name + std::to_string(v) + ": the fill set by hand is not played, or one is where none is wanted");
        check(fill.at(15) != none.at(15), song.name + std::to_string(v) + ": the fill set by hand cannot be heard");
        fill[15] = none.at(15);
        check(fill == none, song.name + std::to_string(v) + ": the fill changes other bars");
    }
    check(filled.size() == 4, "not every way of playing was tried with a fill");
    // the progressions: Jazz rolls each of its own and none it has no weight for; the others roll none of its own; it leads into a minor chord with its dominant more often than country
    const std::map<std::string, std::pair<int, int>> last { { "major", { 22, 3 } }, { "minor", { 30, 1 } } }; // where its own begin, and how many
    const Json lists = Json::parse(btg_music_json, btg_music_json + btg_music_json_size).at("progressions");
    std::map<std::string, int> led;
    for (const auto& [id, parts] : styles) for (const auto& [mode, from] : last) {
        Played p(id, 1);
        p.act({ { "action", "setScale" }, { "scale", mode }, { "from", "play" } });
        std::set<int> rolled;
        for (int v = 1; v <= 300; ++v) {
            next(p, v);
            const Json state = stateOf(p);
            for (const Json& q : state.at("progressions")) if (const Json& code = q.at("code"); code.is_array()) {
                if (code[0] > from.first) rolled.insert(code[0].get<int>());
                led[id] += code[3] == 3;
                if (id != "jazz") continue;
                const Json weights = lists.at(mode).at(code[0].get<size_t>() - 1).value("styles", Json::object());
                check(weights.value("jazz", weights.value("*", 1.0)) > 0, "Jazz rolls " + lists.at(mode).at(code[0].get<size_t>() - 1).at("name").dump() + " in " + mode);
                check(code[3] != 1, "Jazz begins on a sus2 chord");
            }
        }
        check(rolled.size() == (id == "jazz" ? static_cast<size_t>(from.second) : 0), id + " rolls " + std::to_string(rolled.size()) + " of Jazz's progressions in " + mode);
    }
    check(led["jazz"] > 1.5 * led["country"] && led["country"] > 0, "a dominant before a minor chord: Jazz " + std::to_string(led["jazz"]) + ", country " + std::to_string(led["country"]));
}

// A A B A, eight bars each, whatever is rolled; what is locked stays.
void jazzFormChecks() {
    const auto roll = [](int target, int seed, const Json& previous = Json()) {
        return rollForm(Json { { "template", "auto" }, { "style", "jazz" }, { "targetBars", target }, { "seed", seed }, { "tags", styles.at("jazz").at("tags") }, { "previous", previous },
                               { "feel", { { "structure", seed % 5 / 4.0 }, { "dynamics", 0.6 }, { "pauses", 0.4 }, { "randomness", 0.5 } } } }).at("sections");
    };
    const auto letters = [](const Json& sections) { std::string out; for (const Json& p : sections) out += p.at("bars") != 8 ? '?' : p.at("type") == "verse" ? 'A' : p.at("type") == "chorus" ? 'B' : '?'; return out; };
    for (int seed = 1; seed <= 60; ++seed) for (const int target : { 24, 32, 48, 64, 96, 128, 192 }) {
        const Json sections = roll(target, seed);
        const std::string name = "the form " + std::to_string(seed) + " of " + std::to_string(target) + " bars: ", form = letters(sections);
        std::string whole;
        while (whole.size() * 8 < static_cast<size_t>(target)) whole += "AABA";
        check(form.size() * 8 == static_cast<size_t>(target) && (target % 32 == 0 ? form == whole : target == 48 ? form.starts_with("AABA") : form[0] == 'A') && form.find('?') == std::string::npos, name + form);
        for (const Json& p : sections) check(p.value("transition", "none") != "stop", name + "a stop");
    }
    for (int seed = 1; seed <= 20; ++seed) for (int at = 0; at < 8; ++at) for (int second = at; second < 8; ++second) { // one or two parts of the form locked: the others stay where they belong
        Json before = Json::array();
        for (int i = 0; i < 8; ++i) { before.push_back(part(i % 4 == 2 ? "chorus" : "verse", 8)); if (i == at || i == second) before.back()["locked"] = true; }
        const std::string form = letters(roll(64, seed, Json { { "template", "jazz" }, { "sections", before } }));
        check(form == "AABAAABA", "locked at " + std::to_string(at) + " and " + std::to_string(second) + ": " + form);
    }
    for (int seed = 1; seed <= 4; ++seed) for (int at = 0; at < 8; ++at) for (const char* type : { "intro", "verse", "chorus", "bridge", "break", "outro" }) for (const int bars : { 4, 6, 16 }) {
        Json before = Json::array();
        for (int i = 0; i < 8; ++i) before.push_back(part(i % 4 == 2 ? "chorus" : "verse", 8));
        before[static_cast<size_t>(at)] = part(type, bars);
        before[static_cast<size_t>(at)]["locked"] = true;
        const Json sections = roll(64, seed, Json { { "template", "jazz" }, { "sections", before } });
        const std::string name = std::string("a locked ") + type + " of " + std::to_string(bars) + " bars at place " + std::to_string(at);
        check(sections.size() > static_cast<size_t>(at) && sections[static_cast<size_t>(at)] == before[static_cast<size_t>(at)], name + " goes: " + sections.dump().substr(0, 300));
        for (const Json& p : sections) check(p.at("bars") >= 2 && (p.contains("locked") || (p.at("bars") == 8 && p.value("transition", "none") != "stop")), name + ": beside it " + p.dump());
    }
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: btg_band_tests <track-funk.json> [--show <style> <variant> [epiano|organ|synth]]\n"); return 2; }
    std::ifstream file(argv[1], std::ios::binary);
    base = Json::parse(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
    for (const char* id : { "funk", "blues", "rock", "hardrock", "poppunk", "reggae", "country", "psych", "dreamy", "synthwave", "ballad", "lofi", "metal", "jazz" }) {
        const Json parts = factoryParts(id);
        styles[id] = { { "tags", parts.at("style").at("tags") }, { "bpm", parts.at("tempo").at("bpm") }, { "voices", parts.at("voices").at("voices") } };
    }
    if (argc > 4 && std::string(argv[2]) == "--show") { show(argv[3], std::atoi(argv[4]), argc > 5 ? argv[5] : ""); return 0; }
    if (argc > 3 && std::string(argv[2]) == "--only") only = argv[3];
    block("band plan", planChecks);
    block("rock plan", rockPlanChecks);
    block("reggae and country plan", newestPlanChecks);
    block("keys plan", keysPlanChecks);
    block("keys play", keysPlayChecks);
    block("modeld", modelDChecks);
    block("drone", droneChecks);
    block("sequence", sequenceChecks);
    block("synthwave plan", synthwavePlanChecks);
    block("synthwave play", synthwavePlayChecks);
    block("ballad plan", balladPlanChecks);
    block("ballad play", balladPlayChecks);
    block("ballad laid", balladLaidChecks);
    block("ballad old", balladOldChecks);
    block("lofi plan", lofiPlanChecks);
    block("lofi swing", lofiSwingChecks);
    block("lofi play", lofiPlayChecks);
    block("lofi half bar", lofiHalfBarChecks);
    block("lofi fast", lofiFastChecks);
    block("lofi session", lofiSessionChecks);
    block("metal plan", metalPlanChecks);
    block("metal scale", metalScaleChecks);
    block("metal half bar", metalHalfBarChecks);
    block("metal fast", metalFastChecks);
    block("metal play", metalPlayChecks);
    block("metal session", metalSessionChecks);
    block("jazz plan", jazzPlanChecks);
    block("jazz listens", jazzListensChecks);
    block("jazz tempo", jazzTempoChecks);
    block("jazz straight", jazzStraightChecks);
    block("jazz walk", jazzWalkChecks);
    block("jazz play", jazzPlayChecks);
    block("jazz piano", jazzPianoChecks);
    block("jazz session", jazzSessionChecks);
    block("jazz form", jazzFormChecks);
    block("restart", restartChecks);
    block("plans and tempo", tempoChecks);
    block("band rhythm", rhythmChecks);
    block("rock rhythm", rockRhythmChecks);
    block("reggae and country rhythm", newestRhythmChecks);
    block("band guitar", guitarChecks);
    block("rock guitar", rockGuitarChecks);
    block("reggae and country guitar", newestGuitarChecks);
    block("band fills", fillChecks);
    block("rock session", rockSessionChecks);
    block("reggae and country session", newestSessionChecks);
    block("keys session", keysSessionChecks);
    block("soft plan", softPlanChecks);
    block("soft play", softPlayChecks);
    block("soft session", softSessionChecks);
    block("funk blues plan", wayPlanChecks);
    block("funk blues rhythm", wayRhythmChecks);
    block("funk blues guitar", wayGuitarChecks);
    block("funk blues session", waySessionChecks);
    return failedBlocks ? 1 : 0;
}
