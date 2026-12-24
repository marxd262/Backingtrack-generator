#pragma once

// The band's plan (docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md): one figure of two bars per kind of part that drums, bass and chords play together, and who
// ends a phrase. It is made once per song, before the players; they only read it. It knows steps and degrees, no tones and no events.
#include "generator_internal.h"

namespace btg {
namespace detail {

struct BandBar {
    int figure = 0;                          // 0 verse (also intro, outro, build), 1 chorus, 2 bridge (also break)
    int half = 0;                            // which of the figure's two bars
    std::vector<int> kick, shared, ghosts;   // steps 0..15, ascending; `shared` is part of `kick`: where kick, bass and chords meet
    std::vector<BassStep> bass;              // the bar's whole pattern; degrees as in grooves.json, and 3, 6 and c (a colour tone)
    std::vector<int> chords, chucks;         // strikes; the muted strokes between them (funk)
    bool boogie = false, turnaround = false; // blues
    std::string end;                         // who ends the phrase here: "drums", "bass", "chords", "pause"; empty: nobody
    int fillBeats = 0;                       // with "drums": 1 inside a part, 2 at its end
    std::string pause;                       // with "pause": the layer that rests, "chords" or "pad"
    bool accent(int step) const { return std::find(shared.begin(), shared.end(), step) != shared.end(); }
    // names a step of the figure for the draws that must be the same whenever the figure is played (Rng::fork)
    std::string key(int step) const { return std::to_string(figure) + ":" + std::to_string(half) + ":" + std::to_string(step); }
    bool operator==(const BandBar&) const = default;
};
// Off the shared hits kick, bass and chords play this much softer: the kick is at its full level already, so a hit cannot be made louder.
inline constexpr double BAND_SOFT = 0.9;

struct BandPlan { // one entry per bar of the song; empty: the song plays without a plan
    std::vector<BandBar> bars;
    explicit operator bool() const { return !bars.empty(); }
    const BandBar* at(int bar) const { return bars.empty() ? nullptr : &bars[static_cast<size_t>(bar)]; }
};

bool playsBand(const Track& track, const std::vector<Bar>& bars);
// `rng`: the plan's own stream. Its forks name the figure or the kind of part, never a bar's number: so a part keeps its figure when another one is edited.
BandPlan planBand(const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Groove& g, const Rng& rng);

} // namespace detail

// For the tests: the plan buildSong plays the track by (generator.cpp).
detail::BandPlan bandOf(const std::string& trackJson);

} // namespace btg
