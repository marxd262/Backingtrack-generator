#pragma once

// The harmony of the web app and the data its displays read, on JSON values, one function for each of the JavaScript's with its name:
// progressionFor (progressions.js), stepBase (music.js), colorChord and colorProgression (harmony.js), styleChordColor (tags.js), chordTimeline (timeline.js),
// fretboardNotes, progressionRoles, romanDegree and degreeLabel (fretboard.js; its nextDistinctChord and beatsUntilChange went when Session::position
// got one walk over the chords' starts). native/core/tests/test_logic.cpp compares them with the web app one by one. Control thread only.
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
// form.js chordIndex({ bars, form }, barIndex) for one track: the entry of `bars` for the bar; with a valid form every part starts its progression again. A number that is
// no index (below 0, or NaN) comes out as the JavaScript's does. The form is checked (isValidForm) and its parts' ends are summed once, when it is made, not for every bar
// (the session's position asks for hundreds of bars 30 times a second). Never throws.
// `progressions` is track.progressions (null where the track has none): with a valid list (isValidProgressions) a part plays the one its `progression` names (none, or
// one that is not there: 0) from that one's start, `start + (bar - the part's start) % length`; without a form only progression 0 plays. Without a valid list as before.
class ChordIndex {
public:
    ChordIndex(const Json& bars, const Json& form, const Json& progressions);
    double operator()(double barIndex) const;
private:
    double inProgression(size_t progression, double bar) const; // the entry for the bar-th bar of a progression
    double count_;                                      // bars.length
    std::vector<double> ends_;                          // with a valid form, where each part ends (sectionAt's `start + section.bars`); empty without one
    std::vector<size_t> parts_;                         // with a valid form, the progression each part plays
    std::vector<std::pair<double, double>> spans_;      // start and length of each progression; empty without a valid list (one over all bars)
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
// Throws std::invalid_argument for a mode without patterns. `others`: rollCode's others, as the places of their patterns (-1 for none); empty draws as before.
int patternFor(const std::string& mode, uint32_t seed, const std::string& style, const std::vector<int>& others = {});

// Progressions from blocks (docs/superpowers/specs/2026-12-06-folgen-bausteine-design.md, "Die Bausteine", "Die Zahl", "Würfeln"): a code [pattern, layout, ending,
// spice] names a progression in a key; the pattern counts from 1, the blocks (music.json blocks) from 0, which is none. Domain of all: a valid key; `beats` a whole
// number of at least 1 (a bar has a half where it is even and at least 4), else they throw std::invalid_argument; a colour as colorChord takes it.
// The full code of four places from a list of 1 to 4 whole numbers (the missing ones 0), or null where it is none, a place lies outside its list or `code` is no list.
Json normalizeCode(const Json& code, const Json& key);
// The bars { chord, beats, change? { at, chord } } of the code's progression in the colour: pattern, layout, ending, colour, spice; a block that does not fit (it
// changes nothing, splits a bar in a meter without a half, or makes more than 32 bars) is left out. Throws for a code that normalizeCode does not take.
Json barsFor(const Json& code, const Json& key, const Json& beats, const Json& color);
// A code rolled from `roll` (a whole number below 2^32; others count as a seed does): the style's pattern, then each block with a chance of `richness` (0 to 1)
// times its chance, among the entries that fit and keep the progression within blocks.rollMaxBars bars. `style` null is no style. `keep` null, or a list of four:
// per place null (rolled) or the number that stays there, also where it does not fit; a free place draws as without it, among the entries that fit with the
// held ones (keep null, or four nulls, is the code without it). `others` null, or the codes of the progressions before this one (design 2026-12-08-mehrere-folgen,
// "Eine weitere Folge würfeln"; an entry null where that one has none): a pattern one of them has drops out (unless none would be left), and a pattern whose first
// chord is that of the first one's pattern weighs blocks.sameStart times; null or empty is the code without it. Throws as barsFor.
Json rollCode(const Json& key, const Json& beats, const Json& color, double roll, const Json& style, double richness, const Json& keep = Json(), const Json& others = Json());
// What each place of the code can be: { pattern: [{ n, name, names }], layout, ending, spice: [{ n, id, applies, why, names }] }, `applies` whether the entry fits
// where only this place of `code` is set to it (n 0, "plain", always); `why` null where it fits, else the first reason the chain leaves it out: "patternSplit", "steps",
// "mode", "same", "tooLong", "needsHalf"; `names` the bars' chord names that code gives (a split bar "G E7"), null where it does not fit. A code that normalizeCode
// does not take (null) applies nowhere and has no reasons; its patterns give the pattern alone. Throws as barsFor.
Json codeOptions(const Json& code, const Json& key, const Json& beats, const Json& color);
// Whether the core builds spices of this `kind` (music.json blocks.spices); the test of the lists' order reads it. Never throws.
bool knowsSpiceKind(const std::string& kind);
// A code as text: [7,3,1,2] is "7.3.1.2". Domain: a list of whole numbers.
std::string codeText(const Json& code);
// The text of the codes of 1 to 3 progressions, without the space around it: per code 1 to 4 groups of 1 to 4 digits with dots between, the codes joined by "-"
// (design 2026-12-08-mehrere-folgen, section 4: "7.3.1.2-4.0.2.0"), as a list of these codes, each a list of its numbers (not filled up), else null ("*", the
// group of a progression edited by hand, is none). Never throws.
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
// The bars moved from one key to another (design 2026-12-08-mehrere-folgen, Setzung 19): each chord, the second of a split bar too, by the distance of the
// roots, its quality kept, its root named in the spelling of `toKey`. Domain: bars as in a track (a note name as each root), two valid keys; throws otherwise.
Json transposeBars(const Json& bars, const Json& fromKey, const Json& toKey);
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
// fretboard.js. Domain: a track { bars (a list of { chord }), length, form }, `bar` null or an integer. Role of each bar entry: "now", "hold", "next" or "later".
// Throws where the web does (no track or bars, a bar without a usable chord on the way). A `bar` that is a text or other non-number, and a `length` that is
// a text, a boolean or other non-number (null and missing are as in the web), throw where the web coerces them. A number as `bar` of any value is the web's.
Json progressionRoles(const Json& track, const Json& bar);
// fretboard.js. Domain: a valid key and chord. The numeral of the chord's root in the key, lower case for a chord with a minor third. Throws where the web does
// (a root that is no note name, a null chord or key, a quality that is a name every object has: 'toString').
std::string romanDegree(const Json& key, const Json& chord);
// fretboard.js. Domain: a key with a note name as root (it is called by fretboardNotes with integer pitch classes). Throws for a key without one, and for a pitch
// class that is no integer (the web answers `undefined`, which a JSON value cannot hold).
std::string degreeLabel(const Json& key, double pc);

} // namespace btg::detail
