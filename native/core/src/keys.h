#pragma once

// The keys' and the pad's plan (docs/superpowers/specs/2026-12-24-band-keys-design.md): e-piano, organ and synth each play the band's figure in ways of their own, the pad
// adds two tones to the chords instead of doubling them. It reads the band's plan (band.h) and is made once per song; it knows steps, tones and levels, but no times.
#include "band.h"

namespace btg {
namespace detail {

// e-piano: figure, hold, through (and the skank); organ: lie, stabs (and reggae's bubble); synth: riff and broken, single tones, funk's chords, the blues' lie (and the skank).
// In psychedelic and dreamy everybody plays broken chords where the band's plan picks, the dreamy e-piano also elsewhere
enum class KeyWay { none, figure, hold, through, lie, stabs, riff, broken, chords, skank, bubble };

const double LEFT_HAND_LEVEL = 0.5; // of the bubble's left hand. An organ knows no velocity: there these tones carry the articulation "dead", which its voice plays at half the level

struct KeyNote {
    int step = 0;
    double until = 0;         // steps from the bar's start; over 16 the tone lies into the next bar
    int midi = 0;
    double level = 1;
    int place = 0, count = 1; // of the tone in its strike, from below
    bool operator==(const KeyNote&) const = default;
};

struct KeysPlan { // empty: the song plays without one
    std::string instrument;                              // "epiano", "organ", "synth"; empty: another voice plays the chords, only the pad has a plan
    KeyWay way = KeyWay::none;                           // the song's
    std::vector<std::vector<KeyNote>> chords, pad;       // one entry per bar, by step and tone; none where the part rests, and no `chords` where it is picked by the groove's pattern
    std::vector<std::array<std::vector<int>, 2>> shapes; // per bar the inversion of its chord and of a half-bar chord, for the picked parts
    int high = 127;                                      // the top of the instrument's place
    explicit operator bool() const { return !pad.empty(); }
    bool plays(int bar) const { return !instrument.empty() && !chords[static_cast<size_t>(bar)].empty(); } // else the notes there, if any, are picked
};

// `rng`: the plan's own stream. Like the band's its forks name the instrument and the figure, never a bar's number.
KeysPlan planKeys(const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const BandPlan& band, const Rng& rng);

} // namespace detail

// For the tests: the plan buildSong plays the track by (generator.cpp).
detail::KeysPlan keysOf(const std::string& trackJson);

} // namespace btg
