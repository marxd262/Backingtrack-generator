#pragma once

// The guided chord choice (docs/superpowers/specs/2026-12-09-akkordauswahl-design.md, section 1, and its annex 2026-12-09-akkordauswahl-regeln.js): for a key and
// the chords around a place, the chords the list offers, in their groups and order, with their short word, the reasons of their explanation and their kinds. A reason
// is { key, params? }: the key of a text of the page (guide.*, mode.*, chord.*) and its values (a text, a list of texts, or a reason). The tables are music.json
// `guide`. Names: a tone of the scale in the key's spelling (spelledNames); a root outside the scale on the letter of its degree, a chord's tone outside it on its letter
// above the root (guide.letters), each in the key's spelling where that letter would need a double accidental or be Cb, Fb, E# or B#. Chords are compared by pitch class
// and base, never by name. native/core/tests/test_logic.cpp (block "guide") holds the annex's answers. A chord is { root, quality } or null. Control thread only.

#include "track_internal.h"

namespace btg::detail {

// The candidates of a key for a place between two chords. loop: `after` is the progression's first chord. color: the song's chord colour or null.
// current: the chord that stands at the place (when one is changed), or null.
// { current, inKey, outside }: a row { root, base, name, degree, group, words, explain, here, kinds [{ quality, name, tones, outside, colour, explain }] }; `current`
// is such a row (group "outside", no kinds) only for a chord at the place that is no candidate, else null. Throws std::invalid_argument for an invalid key and for a
// chord whose root is no note name or whose quality is not in the register.
Json chordGuide(const Json& key, const Json& before, const Json& after, bool loop, const Json& color, const Json& current);
// true when { root, quality } is one of the key's candidates (in the key or from outside) with one of its kinds
bool guideOffers(const Json& key, const Json& chord);

} // namespace btg::detail
