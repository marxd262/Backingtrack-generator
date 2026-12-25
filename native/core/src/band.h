#pragma once

// The band's plan (docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md): one figure of two bars per kind of part that drums, bass and chords play together, and who
// ends a phrase. It is made once per song, before the players; they only read it. It knows steps and degrees, no tones and no events.
#include "generator_internal.h"
#include "track_internal.h"

namespace btg {
namespace detail {

// How a song is played: rock, hard rock and pop-punk (docs/superpowers/specs/2026-12-24-band-rock-design.md), reggae and country (2026-12-24-band-reggae-country-design.md),
// psychedelic (onward, circling, pulsing) and dreamy (2026-12-24-band-keys-design.md, 7 and 8); none: funk or blues.
enum class BandWay { none, straight, driving, figure, stops, riff, hardDriving, popRiff, punk, four, onTheOne, oneDrop, steppers, honkyTonk, countryRock, withKick, boomChick, train, onward, circling, pulsing, halfTime, calmBeat, floating };

struct BandBar {
    int figure = 0;                          // 0 verse (also intro, outro, build), 1 chorus, 2 bridge (also break)
    int half = 0;                            // which of the figure's two bars
    std::vector<int> kick, shared, ghosts;   // steps 0..15, ascending; `shared` is part of `kick`: where kick, bass and chords meet
    std::vector<BassStep> bass;              // the bar's whole pattern; degrees as in grooves.json, and 3, 6 and c (a colour tone)
    std::vector<int> chords, chucks;         // strikes; the muted strokes between them (funk)
    bool boogie = false, turnaround = false; // blues
    BandWay way = BandWay::none;
    std::vector<int> muted;                  // rock: the strikes of `chords` with the hand on the strings
    bool stopped = false;                    // rock: every strike of the guitar ends after an eighth
    std::vector<int> snare { 4, 12 };        // where the snare strikes
    std::vector<BassStep> low;               // country: the guitar's single low tones, "r" or "5"; not in `chords`, so that keys leave them out
    std::vector<int> strong;                 // reggae, country and the soft ways: the strikes of `chords` at the full level
    std::vector<std::pair<int, int>> picks;  // the soft ways: the part is picked, a tone (0 to 3) on each of these steps; then there are no `chords`
    std::string cymbal;                      // with a way: what keeps the time, "hat", "hatHalf", "ride" or "crash" ...
    std::vector<int> cymbals;                // ... and on which steps
    std::string end;                         // who ends the phrase here: "drums", "bass", "chords", "pause"; "stop": bass and chords rest from the last beat on; empty: nobody
    int fillBeats = 0;                       // with "drums": 1 inside a part, 2 at its end
    std::string pause;                       // with "pause": the layer that rests, "chords" or "pad"
    bool hasWay() const { return way != BandWay::none; }
    bool reggae() const { return way >= BandWay::onTheOne && way <= BandWay::steppers; }
    bool country() const { return way >= BandWay::honkyTonk && way <= BandWay::train; }
    bool soft() const { return way >= BandWay::onward; } // psychedelic and dreamy
    bool accent(int step) const { return std::find(shared.begin(), shared.end(), step) != shared.end() || (hasWay() && end == "chords" && step >= 12); }
    bool stressed(int step) const { return reggae() || country() || soft() ? std::find(strong.begin(), strong.end(), step) != strong.end() : accent(step); } // a strike of the chords
    // names a step of the figure for the draws that must be the same whenever the figure is played (Rng::fork)
    std::string key(int step) const { return std::to_string(figure) + ":" + std::to_string(half) + ":" + std::to_string(step); }
    bool operator==(const BandBar&) const = default;
};
// Off the shared hits kick, bass and chords play this much softer: the kick is at its full level already, so a hit cannot be made louder.
inline constexpr double BAND_SOFT = 0.9;

struct BandPlan { // one entry per bar of the song; empty: the song plays without a plan
    std::vector<BandBar> bars;
    bool swung = false; // the eighths are a shuffle, whatever the tags say (country's honky-tonk)
    explicit operator bool() const { return !bars.empty(); }
    const BandBar* at(int bar) const { return bars.empty() ? nullptr : &bars[static_cast<size_t>(bar)]; }
};

bool playsBand(const Track& track, const std::vector<Bar>& bars);
// What the plan of a way reads that no action takes for a change of the notes: hard rock by its mood, country by its sounds, the tempi the cymbals thin out at, hard rock
// without its drums. Empty without these rules. The session asks for new events when it changes, laneKey for new lanes.
std::string planKey(const Json& track);
int cymbalPace(double bpm); // 0 eighths, 1 quarters in some songs of hard rock, 2 quarters: at most six strikes a second
// `rng`: the plan's own stream. Its forks name the figure or the kind of part, never a bar's number: so a part keeps its figure when another one is edited.
BandPlan planBand(const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Groove& g, const Rng& rng);

} // namespace detail

// For the tests: the plan buildSong plays the track by (generator.cpp).
detail::BandPlan bandOf(const std::string& trackJson);

} // namespace btg
