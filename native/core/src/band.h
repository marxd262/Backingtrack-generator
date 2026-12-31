#pragma once

// The band's plan (docs/superpowers/specs/2026-12-23-band-zusammenspiel-design.md): one figure of two bars per kind of part that drums, bass and chords play together, and who
// ends a phrase. It is made once per song, before the players; they only read it. It knows steps and degrees, no tones and no events.
#include "generator_internal.h"
#include "track_internal.h"

namespace btg {
namespace detail {

// How a song is played: rock, hard rock and pop-punk (docs/superpowers/specs/2026-12-24-band-rock-design.md), reggae and country (2026-12-24-band-reggae-country-design.md),
// psychedelic (onward, circling, pulsing) and dreamy (2026-12-24-band-keys-design.md, 7 and 8), funk (syncopated to sparse) and blues (2026-12-25-band-funk-blues-spielarten-design.md),
// synthwave (cruising, galloping, machine; plans/2026-12-26-synthwave.md), ballad (laid to grand; plans/2026-12-26-ballad.md, 2026-12-31-hall-je-instrument.md), LoFi (dusty, sleepy, jazzy; plans/2026-12-28-lofi.md), Metal (chug to thrash; plans/2026-12-28-metal.md), Jazz (jazzSwing to bossa; plans/2026-12-29-jazz.md); none: funk or blues by the rules 1.
enum class BandWay { none, straight, driving, figure, stops, riff, hardDriving, popRiff, punk, four, onTheOne, oneDrop, steppers, honkyTonk, countryRock, withKick, boomChick, train, onward, circling, pulsing, halfTime, calmBeat, floating,
                      syncopated, busy, discoFunk, sparse, shuffle, walking, twelve, bluesRiff, boogie, cruising, galloping, machine, laid, plucked, strummed, grand, dusty, sleepy, jazzy, chug, groove, gallop, thrash, jazzSwing, bebop, jazzBallad, bossa };

struct BandBar {
    int figure = 0;                          // 0 verse (also intro, outro, build), 1 chorus, 2 bridge (also break)
    int half = 0;                            // which of the figure's two bars
    std::vector<int> kick, shared, ghosts;   // steps 0..15, ascending; `shared` is part of `kick`: where kick, bass and chords meet
    std::vector<BassStep> bass;              // the bar's whole pattern; degrees as in grooves.json, and 3, 6 and c (a colour tone)
    std::vector<int> chords, chucks;         // strikes; the muted strokes between them (funk)
    bool boogie = false, turnaround = false; // blues
    BandWay way = BandWay::none;
    std::vector<int> muted;                  // rock, Metal: the strikes of `chords` with the hand on the strings
    bool stopped = false;                    // rock: every strike of the guitar ends after an eighth
    std::vector<int> snare { 4, 12 };        // where the snare strikes
    std::vector<BassStep> low;               // country: the guitar's single low tones, "r" or "5"; not in `chords`, so that keys leave them out
    std::vector<BassStep> line;              // funk and blues: the guitar's single tones by degree; then there are `chords` at the end of a phrase only. Metal: the riff, its strikes also
                                             // in `chords` for the keys, its degrees r, o and s1 to s6 (so many tones of the scale above the chord's root)
    std::vector<int> power;                  // Metal: the strikes of `line` with the fifth and the octave above them
    std::vector<int> strong;                 // reggae, country, the soft ways, funk and blues, Metal: the strikes of `chords` at the full level
    std::vector<std::pair<int, int>> picks;  // the soft ways, the twelve-eight: the part is picked, a tone (0 to 3) on each of these steps (a laid chord has two on one); then there are no `chords`
    double level = 1;                        // funk and blues: how loud the strikes of `chords` are, so that a way of many strikes is no louder than one of few
    std::string cymbal;                      // with a way: what keeps the time, "hat", "hatHalf", "ride" or "crash" ...
    std::vector<int> cymbals;                // ... and on which steps
    std::vector<int> pedal;                  // Jazz: the hi-hat closed with the foot
    bool push = false;                       // Jazz: the strike of `chords` on 14 is the next bar's chord already
    std::vector<int> walk;                   // Jazz: the bass's tones (MIDI), one for each step of `bass`
    std::vector<int> open;                   // funk: those of `cymbals` the hi-hat is open on
    std::string end;                         // who ends the phrase here: "drums", "bass", "chords", "pause"; "stop": bass and chords rest from the last beat on; empty: nobody
    int fillBeats = 0;                       // with "drums": 1 inside a part, 2 at its end
    std::string pause;                       // with "pause": the layer that rests, "chords" or "pad"
    bool hasWay() const { return way != BandWay::none; }
    bool reggae() const { return way >= BandWay::onTheOne && way <= BandWay::steppers; }
    bool country() const { return way >= BandWay::honkyTonk && way <= BandWay::train; }
    bool ballad() const { return way >= BandWay::laid && way <= BandWay::grand; }
    bool lofi() const { return way >= BandWay::dusty && way <= BandWay::jazzy; }
    bool metal() const { return way >= BandWay::chug && way <= BandWay::thrash; }
    bool jazz() const { return way >= BandWay::jazzSwing; }
    bool soft() const { return (way >= BandWay::onward && way <= BandWay::floating) || ballad() || lofi(); } // psychedelic, dreamy, the ballad and LoFi: their chords ring
    bool funk() const { return way >= BandWay::syncopated && way <= BandWay::sparse; }
    bool blues() const { return way >= BandWay::shuffle && way <= BandWay::boogie; }
    bool synthwave() const { return way >= BandWay::cruising && way <= BandWay::machine; }
    bool picksItself() const { return soft() || synthwave() || metal() || jazz(); } // the plan, not the tag arpeggio, says which bars are picked
    bool accent(int step) const { return std::find(shared.begin(), shared.end(), step) != shared.end() || (hasWay() && end == "chords" && step >= 12); }
    bool stressed(int step) const { return way >= BandWay::onTheOne ? std::find(strong.begin(), strong.end(), step) != strong.end() : accent(step); } // a strike of the chords
    // names a step of the figure for the draws that must be the same whenever the figure is played (Rng::fork)
    std::string key(int step) const { return std::to_string(figure) + ":" + std::to_string(half) + ":" + std::to_string(step); }
    bool operator==(const BandBar&) const = default;
};
// Off the shared hits kick, bass and chords play this much softer: the kick is at its full level already, so a hit cannot be made louder.
inline constexpr double BAND_SOFT = 0.9;

inline constexpr double BAND_SHUFFLE = 0.9; // a swung plan's Bar::shuffle: as the tag swing

struct BandPlan { // one entry per bar of the song; empty: the song plays without a plan
    std::vector<BandBar> bars;
    bool swung = false; // the eighths are a shuffle of the strength `shuffle`, whatever the tags say (country's honky-tonk)
    double shuffle = BAND_SHUFFLE; // Bar::shuffle; Jazz: by its tempo, 0 when it is straight
    std::optional<double> swing; // LoFi: in place of Params::swing, whatever the tags say
    explicit operator bool() const { return !bars.empty(); }
    const BandBar* at(int bar) const { return bars.empty() ? nullptr : &bars[static_cast<size_t>(bar)]; }
};

bool playsBand(const Track& track, const std::vector<Bar>& bars);
// What the plan of a way reads that no action takes for a change of the notes: hard rock by its mood, country by its sounds, the tempi the cymbals thin out at, hard rock
// without its drums. Empty without these rules. The session asks for new events when it changes, laneKey for new lanes.
std::string planKey(const Json& track);
BandWay synthwaveWay(uint32_t seed); // of a song with the rules 6: the session gives its bass the job and its synths the sounds of the way
BandWay lofiWay(uint32_t seed); // the same with the rules 8: the session gives it the way's tempo and instruments
BandWay metalWay(uint32_t seed); // the same with the rules 9
BandWay jazzWay(uint32_t seed); // the same with the rules 10
int swingStep(double bpm); // Jazz: from 165 bpm on the swing follows the tempo, in steps of 5
double jazzHold(const BandBar& bar); // Jazz: how many beats a strike of the chords sounds at most; more than a bar: until the next one or the chord's end
bool compsFreely(const BandBar& bar); // Jazz: chords in the gaps over a walking bass, where a pianist has a tone on top, holds some and accents some (keys.cpp); not the four quarters, not the last bar
int pushEnd(const BandBar& next, int changeStep); // where in the bar after it (steps) a chord struck ahead of it ends at the latest: at the next strike, or at that bar's second chord
double swingAt(double bpm); // where in the beat the short note lies: at 0.68, in a fast song about 115 ms before the next beat
const char* wayName(int band, uint32_t seed); // the way's key in `ways` of music.json; empty with other rules
int cymbalPace(double bpm); // 0 eighths, 1 quarters in some songs of hard rock, 2 quarters: at most six strikes a second
int sixteenthsAt(double bpm); // how many sixteenths a bar of funk's hi-hat may add to its eighths, up to 6: at most six strikes a second too
// `rng`: the plan's own stream. Its forks name the figure or the kind of part, never a bar's number: so a part keeps its figure when another one is edited.
BandPlan planBand(const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Groove& g, const Rng& rng);

} // namespace detail

// For the tests: the plan buildSong plays the track by (generator.cpp).
detail::BandPlan bandOf(const std::string& trackJson);

} // namespace btg
