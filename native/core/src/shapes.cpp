// Shapes of the rhythm guitar for led chords (docs/superpowers/specs/2026-12-10-gitarren-stimmfuehrung-design.md): a fret per string, generated
// on the four high strings from a list of rules, each the nearest to the shape before. The full strike adds the root below where it lies within
// the span. Nothing here draws a random number.
#include "generator_internal.h"

#include <set>

namespace btg {
namespace detail {
namespace {

constexpr int MAX_FRET = 12, MAX_SPAN = 3;

int toneOf(const Shape& s, size_t string) { return OPEN_STRINGS[string] + s[string]; }

std::set<int> pitchClasses(const Chord& chord) {
    std::set<int> out;
    for (const int t : chordTones(chord, 0)) out.insert(t % 12);
    return out;
}

std::pair<int, int> fretRange(const Shape& s) { // lowest and highest fret of the sounding strings
    int low = MAX_FRET + 1, high = -1;
    for (const int f : s) if (f >= 0) { low = std::min(low, f); high = std::max(high, f); }
    return { low, high };
}

// (1) E and A muted, D, G, B and e sound, each a tone of the chord
bool strings(const Shape& s, const Chord& chord) {
    if (s[0] != -1 || s[1] != -1) return false;
    const std::set<int> pcs = pitchClasses(chord);
    for (size_t i = 2; i < 6; ++i) if (s[i] < 0 || !pcs.count(toneOf(s, i) % 12)) return false;
    return true;
}
// (2) at most three frets between the highest and the lowest; an open string is fret 0
bool span(const Shape& s, const Chord&) { const auto [low, high] = fretRange(s); return high - low <= MAX_SPAN; }
// (3) nothing above the 12th fret
bool fret(const Shape& s, const Chord&) { return fretRange(s).second <= MAX_FRET; }
// (4) every tone of the chord but the root and the perfect fifth: the third, the seventh, the colour
bool kinds(const Shape& s, const Chord& chord) {
    std::set<int> have;
    for (size_t i = 0; i < 6; ++i) if (s[i] >= 0) have.insert(toneOf(s, i) % 12);
    const std::vector<int> tones = chordTones(chord, 0);
    for (const int t : tones) {
        const int interval = (t - tones[0]) % 12;
        if (interval != 0 && interval != 7 && !have.count(t % 12)) return false;
    }
    return true;
}
// (5) at least three different tones, or all of a chord with fewer
bool tones(const Shape& s, const Chord& chord) {
    std::set<int> have;
    for (size_t i = 0; i < 6; ++i) if (s[i] >= 0) have.insert(toneOf(s, i) % 12);
    return have.size() >= std::min<size_t>(3, pitchClasses(chord).size());
}

} // namespace

const std::vector<ShapeRule>& shapeRules() {
    static const std::vector<ShapeRule> RULES { { "strings", strings }, { "span", span }, { "fret", fret }, { "kinds", kinds }, { "tones", tones } };
    return RULES;
}

bool shapePasses(const Shape& shape, const Chord& chord) {
    for (const ShapeRule& rule : shapeRules()) if (!rule.passes(shape, chord)) return false;
    return true;
}

int shapeWay(const Shape& from, const Shape& to) {
    int way = 0;
    for (size_t i = 2; i < 6; ++i) way += std::abs(from[i] - to[i]) * (i == 5 ? 2 : 1); // the top voice is heard the most
    return way;
}

Shape startShape(const Chord& chord) {
    const int low = guitarChord(chord).front();
    const int p = low < 45 ? low - 40 : low - 45;
    return { -1, -1, p, p, p, p };
}

std::optional<Shape> nextShape(const Shape& prev, const Chord& chord) {
    // only frets that give a tone of the chord are tried (the rules would refuse the others); D outermost, so that a tie keeps the lower D
    const std::set<int> pcs = pitchClasses(chord);
    std::array<std::vector<int>, 4> frets;
    for (size_t i = 0; i < 4; ++i)
        for (int f = 0; f <= MAX_FRET; ++f) if (pcs.count((OPEN_STRINGS[i + 2] + f) % 12)) frets[i].push_back(f);
    std::optional<Shape> best;
    int bestWay = 0, bestSum = 0;
    for (const int d : frets[0])
        for (const int g : frets[1])
            for (const int b : frets[2])
                for (const int e : frets[3]) {
                    const Shape s { -1, -1, d, g, b, e };
                    if (!shapePasses(s, chord)) continue;
                    const int way = shapeWay(prev, s), sum = d + g + b + e;
                    if (!best || way < bestWay || (way == bestWay && sum < bestSum)) { best = s; bestWay = way; bestSum = sum; }
                }
    return best;
}

std::vector<int> shapeTones(const Shape& shape, const Chord& chord, bool withRoot) {
    std::vector<int> out;
    for (size_t i = 2; i < 6; ++i) out.push_back(toneOf(shape, i));
    if (!withRoot) return out;
    const int root = noteToPc(chord.root);
    const auto [low, high] = fretRange(shape);
    for (const size_t string : { size_t { 1 }, size_t { 0 } }) // the A string, else the E string
        for (int f = 0; f <= MAX_FRET; ++f)
            if ((OPEN_STRINGS[string] + f) % 12 == root && std::max(high, f) - std::min(low, f) <= MAX_SPAN) {
                out.insert(out.begin(), OPEN_STRINGS[string] + f);
                return out;
            }
    return out;
}

} // namespace detail
} // namespace btg
