#pragma once

// The harmony of the web app and the data its displays read, on JSON values, one function for each of the JavaScript's with its name:
// progressionFor (progressions.js), stepBase (music.js), colorChord and colorProgression (harmony.js), styleChordColor (tags.js), chordTimeline (timeline.js),
// fretboardNotes, nextDistinctChord, progressionRoles, romanDegree, beatsUntilChange and degreeLabel (fretboard.js). native/core/tests/test_logic.cpp
// compares them with the web app one by one. Control thread only.
//
// Each function says what the web app's callers hand it (its domain: src/ui/ and the profile loader) and what the core does outside it.
// Inside the domain, and for every input the JavaScript itself guards or throws on, the answer is the JavaScript's (the tests hold that). Outside:
//  - where the JavaScript throws, the core throws std::invalid_argument (the message is not the JavaScript's);
//  - where the JavaScript coerces a value (a text read as a number, `>>> 0` on a list) and goes on, the core does NOT rebuild the coercion: it throws
//    std::invalid_argument, so that it never answers differently without saying so. These places are named below and marked `shortcut:` in harmony.cpp.
// A missing value ("undefined") and null are the same null here where the JavaScript treats them alike (a default parameter is the exception:
// fretboardNotes takes an object, so that a missing tuning is not a null one).

#include "track_internal.h"

#include <cstdint>
#include <optional>

namespace btg::detail {

// form.js sectionAt(form, bar): the part the bar lies in, its index and the bar within it; none outside the form, for a bar that is no integer of at least 0, and for a part
// whose `bars` is no integer of at least 1 on the way. Never throws.
struct SectionHit { size_t index; double barInSection; };
std::optional<SectionHit> sectionAt(const Json& form, double bar);
// form.js chordIndex({ bars, form }, barIndex) for one track: the entry of `bars` for the bar; with a valid form every part starts the progression again. A number that is
// no index (below 0, or NaN) comes out as the JavaScript's does. The form is checked (isValidForm) and its parts' ends are summed once, when it is made, not for every bar
// (the session's position asks for hundreds of bars 30 times a second). Never throws.
class ChordIndex {
public:
    ChordIndex(const Json& bars, const Json& form);
    double operator()(double barIndex) const;
private:
    double count_;             // bars.length
    std::vector<double> ends_; // with a valid form, where each part ends (sectionAt's `start + section.bars`); empty without one
};

// rng.js createRng: `seed >>> 0`. A number of any value (a fraction, a negative one, beyond 2^32, not finite); null counts as 0. A seed that is a text, a boolean, a list or
// an object throws std::invalid_argument (the web takes 5, 1, 5 of them): see the shortcut comment in harmony.cpp.
uint32_t seedBase(const Json& seed);

// progressions.js. Domain: a valid key, an integer seed (a number of any value works as `seed >>> 0` does: a fraction, a negative one, beyond 2^32; null or
// missing is 0). Throws for a key that allowedChords throws for. A seed that is a text, a boolean, a list or an object throws (the web takes 5, 1, 5, ... of them).
// `style`: a style's id; a template's weight for it is its `styles` entry for that id, else its "*" entry, else 1 (music.json progressions).
// Without a style (null) only the templates whose weight is not 0 for "*" come, all equally likely, as before the styles had their own.
Json progressionFor(const Json& key, const Json& seed, const Json& style = Json());
// The pattern progressionFor takes: its place (from 0) in music.json progressions[mode], with the same draws. `style` "" is no style (progressionFor's null).
// Throws std::invalid_argument for a mode without patterns.
int patternFor(const std::string& mode, uint32_t seed, const std::string& style);

// Progressions from blocks (docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md, "Die Bausteine", "Die Zahl", "Würfeln"): a code [pattern, layout, ending,
// spice] names a progression in a key; the pattern counts from 1, the blocks (music.json blocks) from 0, which is none. Domain of all: a valid key; `beats` a whole
// number of at least 1 (a bar has a half where it is even and at least 4), else they throw std::invalid_argument; a colour as colorChord takes it.
// The full code of four places from a list of 1 to 4 whole numbers (the missing ones 0), or null where it is none, a place lies outside its list or `code` is no list.
Json normalizeCode(const Json& code, const Json& key);
// The bars { chord, beats, change? { at, chord } } of the code's progression in the colour: pattern, layout, ending, colour, spice; a block that does not fit (it
// changes nothing, splits a bar in a meter without a half, or makes more than 32 bars) is left out. Throws for a code that normalizeCode does not take.
Json barsFor(const Json& code, const Json& key, const Json& beats, const Json& color);
// A code rolled from `roll` (a whole number below 2^32; others count as a seed does): the style's pattern, then each block with a chance of `richness` (0 to 1)
// times its chance, among the entries that fit and keep the progression within blocks.rollMaxBars bars. `style` null is no style. Throws as barsFor.
Json rollCode(const Json& key, const Json& beats, const Json& color, double roll, const Json& style, double richness);
// What each place of the code can be: { pattern: [{ n, name }], layout, ending, spice: [{ n, id, applies }] }, `applies` whether the entry fits where only this
// place of `code` is set to it (n 0, "plain", always). A code that normalizeCode does not take (null) applies nowhere. Throws as barsFor.
Json codeOptions(const Json& code, const Json& key, const Json& beats, const Json& color);
// A code as text: [7,3,1,2] is "7.3.1.2". Domain: a list of whole numbers.
std::string codeText(const Json& code);
// The text of a code, without the space around it: 1 to 4 groups of 1 to 4 digits with dots between, as a list of these numbers (not filled up), else null. Never throws.
Json parseCode(const std::string& text);
// music.js stepBase: the base quality (maj, min, dim) of the step the chord belongs to in the key; none for an unknown quality or a root that is no step. Domain: a valid key
// and a chord whose root is a note name; throws where the web does (a null chord, a root that is no note name).
std::optional<std::string> stepBase(const Json& chord, const Json& key);
// harmony.js. Domain: a chord { root, quality }, one of the four colours, a valid key. Outside it equal to the JavaScript, which guards it: an unknown colour, quality
// or root, a root without a step in the key and an invalid key leave the chord as it is (a new object); null gives {}. Never throws. A chord outside the key (on no
// step of its root may its quality sit, by chords[quality].on: an E7 in C major, an E in A dorian) stays as it is too.
Json colorChord(const Json& chord, const Json& color, const Json& key);
// harmony.js. Domain: a list of bars { chord, beats } as in a track. Throws where the JavaScript's map does (no list, a null bar). The keys of a bar keep the
// input's order (the web puts integer-like keys first; bars have none).
Json colorProgression(const Json& bars, const Json& color, const Json& key);
// tags.js. Domain: the id of one of STYLE_PRESETS, an integer seed (the seed is read only with variety and a style that has an alternative colour, as in the web
// app; a seed that is no number throws, as in progressionFor). The web function takes the preset object: the core takes its id and finds the colours in
// music.json. Any other value is no preset (the web's `undefined`): "triads". A chordColor of "" counts as none (the web keeps it; no preset has one).
std::string styleChordColor(const Json& style, const Json& seed, bool variety);
// timeline.js. Domain: a track that normalizeTrack and validateTrack accept. A track they do not accept throws std::invalid_argument, but the exception has no
// list of errors (the web's has `.errors`): a caller that shows them calls validateTrack itself.
Json chordTimeline(const Json& track);

// fretboard.js. Domain: `options` is { key, scale, current, next }, as ui/fretboard.js hands it; tuning and frets are optional (a missing one is the standard,
// 22 frets). An invalid key or scale gives []; a current or next that is no usable chord counts as none; `options` null throws (as the web's destructuring),
// a value that is no object gives []. A tuning that is no list throws as in the web; a tuning entry that is no number, and frets that is neither a number nor null
// (null counts as 0, as in the web), throw where the web coerces them.
Json fretboardNotes(const Json& options);
// fretboard.js. Domain: a list of bars { chord, beats }, an integer length of at least 1, an integer barIndex or null, a form or null. The answer is the first
// chord after the one at `barIndex` that differs from it, going around over `length` bars; null if there is none and, as in the web, for everything it
// cannot compute (no list, a bar without a usable chord). Never throws. An input that is no integer length or barIndex is handled as the web does.
Json nextDistinctChord(const Json& bars, const Json& length, const Json& barIndex, const Json& form);
// fretboard.js. Domain: a track { bars (a list of { chord }), length, form }, `bar` null or an integer. Role of each bar entry: "now", "hold", "next" or "later".
// Throws where the web does (no track or bars, a bar without a usable chord on the way). A `bar` that is a text or other non-number, and a `length` that is
// a text, a boolean or other non-number (null and missing are as in the web), throw where the web coerces them. A number as `bar` of any value is the web's.
Json progressionRoles(const Json& track, const Json& bar);
// fretboard.js. Domain: a valid key and chord. The numeral of the chord's root in the key, lower case for a chord with a minor third. Throws where the web does
// (a root that is no note name, a null chord or key, a quality that is a name every object has: 'toString').
std::string romanDegree(const Json& key, const Json& chord);
// fretboard.js. Domain: a normalised track { bars, length, bpm, form } and a number of seconds (`songSec`). Whole beats to the next bar with another chord, at
// least 1; null if the track has only one chord, and for a length below 1 or none, as in the web. Throws where the web does (no bars, a bar that is no chord).
// A `length` that is a text, no or a non-numeric `bpm`, and a bar without numeric `beats` throw where the web goes on with NaN or a coerced text. NaN seconds
// give NaN (null in JSON, the same as "no change"; the web tells them apart).
Json beatsUntilChange(const Json& track, double songSec);
// fretboard.js. Domain: a key with a note name as root (it is called by fretboardNotes with integer pitch classes). Throws for a key without one, and for a pitch
// class that is no integer (the web answers `undefined`, which a JSON value cannot hold).
std::string degreeLabel(const Json& key, double pc);

} // namespace btg::detail
