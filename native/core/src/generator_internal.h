#pragma once

// Shared by generator.cpp and articulation.cpp. The code follows the JavaScript line by line on purpose:
// the event stream must come out the same, so the order of every random draw and of every floating-point
// operation is the web app's. Names of the JavaScript functions are kept.

#include "btg/generator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace btg::detail {

// Math.round: halves go up, also below zero (std::round goes away from zero). Not floor(x + 0.5): that sum rounds
// the largest number below 0.5 up to 1.
inline double jsRound(double x) {
    const double f = std::floor(x);
    return x - f >= 0.5 ? f + 1 : f;
}
inline double r6(double x) { return jsRound(x * 1e6) / 1e6; }
inline double clamp(double x, double lo, double hi) { return std::min(hi, std::max(lo, x)); }
inline double roundVel(double x) { return jsRound(clamp(x, 0.05, 1.0) * 1e3) / 1e3; }

// src/core/rng.js: mulberry32, forks by FNV-1a over "<seed>:<label>".
class Rng {
public:
    explicit Rng(uint32_t seed) : base_(seed), state_(seed) {}
    double next() {
        state_ += 0x6d2b79f5u;
        uint32_t t = state_;
        t = (t ^ (t >> 15)) * (t | 1u);
        t ^= t + (t ^ (t >> 7)) * (t | 61u);
        return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
    }
    int integer(int min, int max) { return min + static_cast<int>(std::floor(next() * (max - min + 1))); }
    template <typename T> const T& pick(const std::vector<T>& items) { return items[static_cast<size_t>(std::floor(next() * static_cast<double>(items.size())))]; }
    Rng fork(const std::string& label) const {
        uint32_t h = 0x811c9dc5u;
        for (const char c : std::to_string(base_) + ":" + label) {
            h ^= static_cast<unsigned char>(c);
            h *= 0x01000193u;
        }
        return Rng(h);
    }

private:
    uint32_t base_, state_;
};

struct Chord {
    std::string root, quality;
    bool operator==(const Chord&) const = default;
};

struct Part { // one part of the song form as given
    std::string type;
    int bars = 0;
    std::optional<double> level, density;
    std::optional<std::string> transition;
    std::optional<bool> crash;
    std::optional<std::string> attack; // how the chords strike in the part: strum, pick, mix; none: as the style has it
    int progression = 0;               // the progression of track.progressions the part plays; one that is not there plays 0
};

struct Track {
    std::string keyRoot, keyMode;
    double bpm = 0.0;
    std::vector<std::pair<Chord, int>> bars; // chord, beats
    std::vector<std::optional<std::pair<int, Chord>>> changes; // per entry of bars: a second chord from a beat on (a half-bar chord)
    std::vector<std::pair<int, int>> spans;   // track.progressions: start and length in entries of bars; empty = one progression over all bars
    int length = 0;
    std::string meter;                        // "4/4"
    std::string groove;                       // empty = default of the meter
    std::optional<double> complexity, loose, ornaments, fullness;
    int band = 0;                             // plays by the band's plan (band.h), where the style and the meter have one: 1 funk and blues, 2 rock too, 3 reggae and country too, 4 psychedelic and dreamy too, 5 funk and blues in ways of their own
    int keys = 0;                             // 1: e-piano, organ, synth and pad play in ways of their own (keys.h), only where the band has a plan
    bool drumsOff = false;                    // the drums play into a closed switch (Session::track): the layers are all on, the band stops nowhere without them
    bool bassOff = false;                     // the same for the bass: the pad's drone takes its place (drone.h)
    bool variety = false;
    std::vector<std::pair<std::string, std::vector<std::string>>> tags; // in the order given: it decides the order of sums
    std::map<std::string, bool> layers;
    uint32_t seed = 1;
    struct Voice {
        std::string id, variant;
        bool electricPiano() const { return id == "epiano" || (id == "sample" && (variant == "epiano" || variant == "wurli" || variant == "cp80")); } // of the chords
    };
    std::map<std::string, Voice> voices;      // voices.<layer>: the rules ask which voice plays
    std::map<std::string, std::string> jobs;  // jobs.<layer>, for the layers that have jobs (all but the drums)
    bool strum = false;                       // a preview's one strike: the chords strike the whole chord on the one of every bar and hold it, nothing else
    bool hasForm = false;
    std::vector<Part> parts;
    double dynamics = 0.6, pauses = 0.4, randomness = 0.5; // form.feel

    bool tag(const std::string& category, const std::string& name) const {
        for (const auto& [id, list] : tags) if (id == category) return std::find(list.begin(), list.end(), name) != list.end();
        return false;
    }
    bool layer(const std::string& id) const { const auto it = layers.find(id); return it != layers.end() && it->second; }
    const Voice& voice(const std::string& layer) const {
        static const Voice none;
        const auto it = voices.find(layer);
        return it != voices.end() ? it->second : none;
    }
};

struct Bar { // src/core/timeline.js, barTimeline
    int index = 0;
    Chord chord, next;
    int beats = 0, sub = 0, steps = 0;
    double stepSec = 0.0, start = 0.0, end = 0.0, jitterScale = 1.0;
    double shuffle = 0.0; // Params::shuffle, for at()
    Chord second;         // the bar's second chord from changeStep on (a half-bar chord); changeStep -1: none
    int changeStep = -1;
    std::vector<int> tones, secondTones; // what the chords strike (voiceChords): for the bar's chord, and for its second chord from changeStep on
};
// the chord that sounds at a step of the bar
inline const Chord& chordAt(const Bar& b, int step) { return b.changeStep >= 0 && step >= b.changeStep ? b.second : b.chord; }
// the tones the chords strike at a step of the bar
inline const std::vector<int>& tonesAt(const Bar& b, int step) { return b.changeStep >= 0 && step >= b.changeStep ? b.secondTones : b.tones; }
// How far a grid step lies behind its place without groove (seconds): a shuffle puts the & of a 4/4 beat on 2/3 of it and the e and a on 1/3 and
// 5/6 (the real blues tracks: the & at 0.63 to 0.66); otherwise `swing` moves the sixteenths between the eighths. at() and the rules' slotTime.
inline double stepShift(const Bar& b, int step, double swing) {
    static const double TRIPLET[4] = { 0.0, 1.0 / 3, 2.0 / 3, 1.0 / 3 };
    if (b.sub != 4) return 0;
    if (b.shuffle > 0) return b.shuffle * TRIPLET[step % 4] * b.stepSec;
    return step % 2 ? (swing * b.stepSec) / 3 : 0;
}

struct Resolved { // src/core/form-types.js, resolveSection
    int bars = 0;
    std::vector<std::string> layers;
    double density[2] = { 0.0, 0.0 }, level[2] = { 0.0, 0.0 };
    std::string transition;
    bool crash = false;
    std::string attack; // strum, pick, mix; empty: as the style has it (the tag arpeggio picks)
};

// Whether the chords of a part strike their pattern (and the fullness counts) or pick it; `arp`: the song has the tag arpeggio.
inline bool strikes(const std::string& attack, bool arp) { return attack.empty() ? !arp : attack == "strum"; }

struct Section {
    int start = 0, bars = 0;
    std::map<std::string, bool> layers; // which layers play in it
    bool plays(const std::string& layer) const { const auto it = layers.find(layer); return it != layers.end() && it->second; }
    bool fillAtEnd = false;
    std::string kind;                 // type of the part, empty without a form
    int index = 0;
    bool hasResolved = false;
    Resolved resolved;
};

struct Params { // src/core/tags.js, resolveTags
    double drive = 0.5, swing = 0.0, syncopation = 0.5, bassLow = 0.5, bassMovement = 0.5, padWidth = 0.5;
    double shuffle = 0.0; // the eighths of a 4/4 bar towards triplets (1: 2:1, the & at 2/3 of the beat); `swing` moves the sixteenths
    bool arp = false, variety = false;
    std::string buildUp = "normal";
};

// grooves.json
struct DrumTier {
    std::vector<std::vector<int>> kicks;
    std::vector<int> snare, ghosts;
    std::vector<double> hat;
};
struct BassStep { int step; std::string degree; double len; bool operator==(const BassStep&) const = default; };
using BassPattern = std::vector<BassStep>;
using Fill = std::vector<std::string>; // empty name = rest

struct Groove {
    std::string meter;
    int fillBeats = 0, cycle = 0;
    std::vector<double> drumThresholds, bassThresholds;
    std::vector<DrumTier> drumTiers;
    std::vector<std::vector<std::vector<int>>> extraKicks;
    std::vector<int> offbeatKicks;
    int openHatStep = -1;
    std::vector<Fill> fills, extraFills;
    std::vector<std::vector<BassPattern>> bassTiers, bassExtra;
    std::vector<std::vector<int>> stabs, extraStabs, arps, extraArps; // chords
    std::vector<int> offbeatStabs;
    int arpStep = 0;
};

int levelOf(double value, const std::vector<double>& thresholds); // how many thresholds the value reaches: the tier

inline int rank(const Event& e) { return e.type == Event::Type::chord ? 0 : e.type == Event::Type::marker ? 1 : 2; }
inline bool earlier(const Event& x, const Event& y) { return x.t < y.t || (x.t == y.t && rank(x) < rank(y)); }
// events.sort(byTime): JavaScript's sort is stable
inline void sortByTime(std::vector<Event>& events) {
    if (std::is_sorted(events.begin(), events.end(), earlier)) return;
    std::vector<uint32_t> order(events.size()); // an event is some 350 bytes: its place is sorted, itself moved once
    std::iota(order.begin(), order.end(), 0u);
    std::stable_sort(order.begin(), order.end(), [&](uint32_t x, uint32_t y) { return earlier(events[x], events[y]); });
    std::vector<Event> sorted;
    sorted.reserve(events.size());
    for (const uint32_t i : order) sorted.push_back(std::move(events[i]));
    events = std::move(sorted);
}
inline void sortByTime(std::vector<Event*>& events) { std::stable_sort(events.begin(), events.end(), [](const Event* x, const Event* y) { return earlier(*x, *y); }); }

inline bool isSound(const Event& e) { return e.type == Event::Type::note || e.type == Event::Type::hit; }
inline bool isHit(const Event& e, const char* layer) { return e.type == Event::Type::hit && e.layer == layer; }
inline bool isNote(const Event& e, const char* layer) { return e.type == Event::Type::note && e.layer == layer; }

double densityAt(const Resolved& r, int barInSection);
double levelAt(const Resolved& r, int barInSection);
Params withSection(Params p, const Resolved& resolved, int barInSection, double randomness); // the parameters in a bar of a part
Resolved resolveSection(const Part& part, double dynamics);                                  // form-types.js: a part's own values, else its type's
double pauseFactor(const std::string& kind);
std::string grooveIdFor(const Track& track);
std::vector<std::pair<int, int>> phrasesOf(const Section& sec); // start, bars
std::vector<int> chordTones(const Chord& chord, int octave);
// A guitar's chord as a barre shape, its strings from low to high: the E shape with the root on the low E string up to the 4th fret, else
// the A shape; a kind without a shape: the root as bass, the chord's tones an octave above it.
std::vector<int> guitarChord(const Chord& chord);
// shapes.cpp, led chords (docs/superpowers/specs/2026-12-10-gitarren-stimmfuehrung-design.md): a shape is the fret per string (E A D G B e), -1 muted.
// A shape is made on D, G, B and e; it passes when every rule of shapeRules passes (a new rule is a new entry there), and the next one is the
// passing shape nearest to the one before (shapeWay; a tie: the lower frets, then the lower D). None of these draws a random number.
using Shape = std::array<int, 6>;
inline constexpr std::array<int, 6> OPEN_STRINGS { 40, 45, 50, 55, 59, 64 };
struct ShapeRule { const char* name; bool (*passes)(const Shape&, const Chord&); };
const std::vector<ShapeRule>& shapeRules();
bool shapePasses(const Shape& shape, const Chord& chord);
int shapeWay(const Shape& from, const Shape& to);                      // frets moved on D, G, B, plus twice those on e
Shape startShape(const Chord& chord);                                  // D to e at the fret of the barre shape guitarChord gives
std::optional<Shape> nextShape(const Shape& prev, const Chord& chord); // none: no shape passes (F5, F#5)
std::vector<int> shapeTones(const Shape& shape, const Chord& chord, bool withRoot); // MIDI, low to high; withRoot: the root below on A, else E, within the span
// The tones the chords' layer strikes: a guitar (a sampled one, as the articulation's rules know them) a barre shape, with the tag funky only
// its four high strings; keys and synths the close voicing of chordTones from octave 3.
bool guitarChords(const Track& track);
// The sampled guitars (music.json voices.chords.sample but the epiano): the chords' voices that strike barre shapes, have the guitar's articulation
// and whose strokes of many strings the sampler makes softer.
inline bool guitarVariant(const std::string& variant) {
    static const char* const GUITARS[] = { "guitar", "muted", "jazz", "funk", "steel", "nylon", "twelve", "freepats", "freepatsjazz", "legacyguitar", "legacyfunk", "legacyjazz" };
    for (const char* g : GUITARS) if (variant == g) return true;
    return false;
}
std::vector<int> chordVoicing(const Track& track, const Chord& chord);    // src/core/music.js: MIDI = 12 * (octave + 1) + pitch class + interval
// Led chords: a sampled guitar, the chords' job "led", and a style whose comping sits on the high strings (Comping "high": funk, latin, ballad,
// reggae, country, a shuffle with the tag funky). Elsewhere the job changes nothing.
bool ledChords(const Track& track);
// Sets every bar's tones and secondTones before the layers play. Not led: chordVoicing. Led: each chord's shape from the one before (a half-bar
// chord's second from its first), from startShape at the start and after a bar of a part without the chords; a chord without a shape strikes
// chordVoicing, and the next starts anew. The full strike adds the root below unless the tag funky keeps to the high strings.
void voiceChords(std::vector<Bar>& bars, const std::vector<Section>& sections, const Track& track);
int noteToPc(const std::string& name);
std::vector<int> modePcs(const std::string& keyRoot, const std::string& keyMode); // pitch classes of diatonicChords(key)
int riffTone(int root, const std::string& degree, const std::vector<int>& scale); // Metal's riff over `root` (MIDI): r, o an octave up, s1 to s6 so many tones of the scale up

// The generator's own copies of tables that native/core/data/music.json holds too: the core's logic test compares them with it entry by entry.
// ownMeter: beats and sub of a meter; ownChordBass: fifth and seventh the bass plays on a chord quality; ownTags: resolveTags on the given tags
// (one category); ownLeadScale: the lead's scale of a mode on C. The first two and the last throw std::out_of_range for a key they have not.
std::pair<int, int> ownMeter(const std::string& meter);
std::pair<int, int> ownChordBass(const std::string& quality);
Params ownTags(const std::vector<std::string>& tags);
std::vector<int> ownLeadScale(const std::string& mode);

// src/core/event-helpers.js
double at(const Bar& b, int step, Rng& rng, double swing); // time of a grid step with swing and jitter; draws once
double humanVel(double base, Rng& rng);                    // loudness spread by 6 %; draws once

// src/core/lead.js
struct LeadState { // what the jobs remember over a part
    int start = 0, bars = 0;
    std::optional<int> last;     // where the line was last
    int callBar = -1;            // callResponse: the bar of the call (-1 = none) and its rhythm
    std::vector<int> callRhythm;
};
// `arpStep` is the groove's (chords.arpStep). The job comes from track.jobs; `off` writes nothing and draws nothing.
void playLead(std::vector<Event>& events, const Bar& b, LeadState& v, Rng& rng, const Params& params, bool fill, int arpStep, const Track& track);

// src/core/percussion.js. From the groove: the thresholds of the drums, the length of its cycle in steps, and the
// backbeat (the snare steps of the second drum level).
void playPercussion(std::vector<Event>& events, const Bar& b, Rng& rng, const Params& params, const std::string& job,
                    const std::vector<double>& drumThresholds, int cycle, const std::vector<int>& backbeat);

struct BandPlan; // band.h
struct KeysPlan; // keys.h
std::vector<Event> articulate(const std::vector<Event>& events, const Track& track, const std::vector<Bar>& bars,
                              const std::vector<Section>& sections, const Params& params, const Rng& rng, const BandPlan& band, const KeysPlan& keys);

} // namespace btg::detail
