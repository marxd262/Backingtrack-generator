// The band's plan (src/band.h, docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md, 2026-12-24-band-rock-design.md and 2026-12-24-band-reggae-country-design.md): what the plan promises, and that the players keep to it.
//   btg_band_tests <track-funk.json> [--show <style> <variant>]   --show prints a song's plan and checks nothing
// Not part of btg_logic_tests, which runs for minutes: nothing here is frozen, the checks are properties over several songs.
#include "../src/band.h"
#include "../src/profiles.h"
#include "btg/generator.h"
#include "btg/session.h"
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
const std::vector<std::string> ROCKS { "rock", "hardrock", "poppunk" };
const std::vector<std::string> NEWEST { "reggae", "country" }; // the styles of the field's 3
bool isRock(const std::string& style) { return std::find(ROCKS.begin(), ROCKS.end(), style) != ROCKS.end(); }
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
    t["band"] = isRock(style) ? 2 : std::find(NEWEST.begin(), NEWEST.end(), style) != NEWEST.end() ? 3 : 1;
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
void show(const std::string& style, int seed) {
    const Json t = songOf(style, seed);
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
        if (b.end == "stop") for (std::string* line : { &bass, &chords }) (*line)[12] = '|';
        std::string cymbals(16, '.');
        for (const int s : b.snare) cymbals[s] = 's';
        for (const int s : b.cymbals) cymbals[s] = cymbals[s] == 's' ? 'S' : '*'; // S both
        std::printf("%-7s %2d  %s  %s  %s  %s%s%s%s%s\n", places[i].kind.c_str(), places[i].bar + 1, kick.c_str(), bass.c_str(), chords.c_str(), b.end.c_str(), b.end == "pause" ? (" " + b.pause).c_str() : "", b.turnaround ? " turnaround" : "", b.stopped ? " stopped" : "", b.hasWay() ? ("  " + cymbals + " " + b.cymbal).c_str() : "");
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

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: btg_band_tests <track-funk.json> [--show <style> <variant>]\n"); return 2; }
    std::ifstream file(argv[1], std::ios::binary);
    base = Json::parse(std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
    for (const char* id : { "funk", "blues", "rock", "hardrock", "poppunk", "reggae", "country" }) {
        const Json parts = factoryParts(id);
        styles[id] = { { "tags", parts.at("style").at("tags") }, { "bpm", parts.at("tempo").at("bpm") }, { "voices", parts.at("voices").at("voices") } };
    }
    if (argc > 4 && std::string(argv[2]) == "--show") { show(argv[3], std::atoi(argv[4])); return 0; }
    block("band plan", planChecks);
    block("rock plan", rockPlanChecks);
    block("reggae and country plan", newestPlanChecks);
    block("band rhythm", rhythmChecks);
    block("rock rhythm", rockRhythmChecks);
    block("reggae and country rhythm", newestRhythmChecks);
    block("band guitar", guitarChecks);
    block("rock guitar", rockGuitarChecks);
    block("reggae and country guitar", newestGuitarChecks);
    block("band fills", fillChecks);
    block("rock session", rockSessionChecks);
    block("reggae and country session", newestSessionChecks);
    return failedBlocks ? 1 : 0;
}
