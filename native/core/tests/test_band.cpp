// The band's plan (src/band.h, docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md): what the plan promises, and that the players keep to it.
//   btg_band_tests <track-funk.json> [--show <funk or blues> <variant>]   --show prints a song's plan and checks nothing
// Not part of btg_logic_tests, which runs for minutes: nothing here is frozen, the checks are properties over several songs.
#include "../src/band.h"
#include "../src/profiles.h"
#include "btg/generator.h"
#include "btg/track.h"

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

namespace {

const int VARIANTS[] = { 17, 42, 77, 101, 150, 203 };
Json base;                       // tests/track-funk.json
std::map<std::string, Json> styles; // tags, bpm and voices of a style

int wrong = 0, checks = 0;
void check(bool ok, const std::string& what) { ++checks; if (!ok) { std::printf("FAIL: %s\n", what.c_str()); ++wrong; } }
int failedBlocks = 0;
void block(const char* name, const std::function<void()>& body) {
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
    t["band"] = 1;
    t["tags"] = styles.at(style).at("tags");
    t["bpm"] = styles.at(style).at("bpm");
    t["layers"] = { { "drums", true }, { "bass", true }, { "chords", true }, { "pad", true }, { "lead", false }, { "percussion", false } };
    for (const auto& [layer, voice] : styles.at(style).at("voices").items()) t["voices"][layer] = voice;
    if (style == "blues") {
        t["key"] = { { "root", "A" }, { "mode", "mixolydian" } };
        t["bars"] = Json::array();
        for (const char* root : { "A", "D", "A", "A", "D", "D", "A", "A", "E", "D", "A", "E" }) t["bars"].push_back({ { "chord", chord(root, "dom7") }, { "beats", 4 } });
        formOf(t, { part("verse", 12), part("chorus", 12), part("verse", 12) }, randomness, pauses);
    } else formOf(t, { part("intro", 4), part("verse", 12), part("chorus", 8), part("verse", 12), part("bridge", 8), part("chorus", 8) }, randomness, pauses);
    return t;
}
BandPlan planOf(const Json& t) { return btg::bandOf(btg::normalizeTrack(t.dump())); }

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
        check(none([](Json& t) { t["tags"] = styles.at("rock").at("tags"); }), "rock has a plan");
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

// the plan of a song to look at: a bar a line, the sixteenths as columns. K a shared hit, k another kick; the bass by degree; G a strike, x a chuck; g a ghost note
void show(const std::string& style, int seed) {
    const Json t = songOf(style, seed);
    const auto places = placesOf(t);
    const BandPlan plan = planOf(t);
    for (size_t i = 0; i < plan.bars.size(); ++i) {
        const BandBar& b = plan.bars[i];
        std::string kick(16, '.'), bass(16, '.'), chords(16, '.');
        for (const int s : b.ghosts) kick[s] = 'g';
        for (const int s : b.kick) kick[s] = b.accent(s) ? 'K' : 'k';
        for (const BassStep& s : b.bass) bass[s.step] = s.degree == "b7" ? '7' : s.degree == "ap" ? '>' : s.degree[0];
        for (const int s : b.chucks) chords[s] = 'x';
        for (const int s : b.chords) chords[s] = b.boogie ? 'B' : 'G';
        std::printf("%-7s %2d  %s  %s  %s  %s%s%s\n", places[i].kind.c_str(), places[i].bar + 1, kick.c_str(), bass.c_str(), chords.c_str(), b.end.c_str(), b.end == "pause" ? (" " + b.pause).c_str() : "", b.turnaround ? " turnaround" : "");
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: btg_band_tests <track-funk.json> [--show <funk or blues> <variant>]\n"); return 2; }
    std::ifstream file(argv[1], std::ios::binary);
    base = Json::parse(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
    for (const char* id : { "funk", "blues", "rock" }) {
        const Json parts = factoryParts(id);
        styles[id] = { { "tags", parts.at("style").at("tags") }, { "bpm", parts.at("tempo").at("bpm") }, { "voices", parts.at("voices").at("voices") } };
    }
    if (argc > 4 && std::string(argv[2]) == "--show") { show(argv[3], std::atoi(argv[4])); return 0; }
    block("band plan", planChecks);
    block("band rhythm", rhythmChecks);
    block("band guitar", guitarChecks);
    block("band fills", fillChecks);
    return failedBlocks ? 1 : 0;
}
