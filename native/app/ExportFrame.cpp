#include "ExportFrame.h"

#include <algorithm>
#include <cmath>

namespace {

// the app's colours (app.css) and the preview's tints
const juce::Colour panel { 0xffe9e9e6 }, ink { 0xff2a2a2a }, inkSoft { 0xff5f5f5c }, pink { 0xffe3465e }, pinkSoft { 0xfff8d6dc }, teal { 0xff18a2a6 },
                   dots { 0xff8f8f8b }, chipBack { 0xfff4f4f1 }, black { 0xff111111 }, fretNumber { 0xff3c3c3a };
juce::Colour tint (float alpha) { return juce::Colour::fromFloatRGBA (42 / 255.0f, 38 / 255.0f, 34 / 255.0f, alpha); }
juce::Colour inkAlpha (float alpha) { return ink.withAlpha (alpha); }

// the fretboard's place (the preview's x0, x1, y0, sh) and the waveform's (wx0, wx1, wy, wh)
constexpr float x0 = 150, x1 = 1840, y0 = 262, stringGap = 62, boardTop = y0 - 28, boardHeight = stringGap * 5 + 56;
constexpr float wx0 = 80, wx1 = 1840, wy = 935, wh = 140;
constexpr float chipsX = 80, chipsWidth = 1200, chipY = 700, chipHeight = 120, rightX = 1310;
const int markers[] { 3, 5, 7, 9, 12, 15, 17, 19, 21 };

constexpr float dotY = chipY + 92, noteRoom = 36; // the beats' line; half the side of the square a tone with its ring and its name lies in

// the place of the chip `i` of `n`, and how much smaller than four chips' it is
struct ChipRow { float width, gap, k; };
ChipRow chipRow (int n) {
    float gap = 30, w = std::min (290.0f, (chipsWidth - gap * static_cast<float> (n - 1)) / static_cast<float> (n));
    if (w < 120) {
        gap = 10;
        w = (chipsWidth - gap * static_cast<float> (n - 1)) / static_cast<float> (n);
    }
    return { w, gap, std::max (0.4f, w / 290.0f) };
}
juce::Rectangle<float> chipPlace (const ChipRow& row, int i) { return { chipsX + static_cast<float> (i) * (row.width + row.gap), chipY, row.width, chipHeight }; }
bool sounds (const juce::var& chip) { const auto role = chip["role"].toString(); return role == "now" || role == "hold"; }

// the beats' dots of a bar
struct DotRow { int count; float spacing, r; };
DotRow dotRow (double beats) {
    const int count = std::max (1, static_cast<int> (std::lround (beats)));
    const float spacing = std::min (64.0f, 300.0f / static_cast<float> (count));
    return { count, spacing, std::min (22.0f, spacing * 0.34f) };
}
float dotX (const DotRow& row, int beat) { return rightX + 26 + static_cast<float> (beat) * row.spacing; }

juce::Rectangle<float> around (float x, float y, float room) { return { x - room, y - room, 2 * room, 2 * room }; }

float stringY (int string) { return y0 + static_cast<float> (string) * stringGap; }

juce::Path circle (float x, float y, float r) {
    juce::Path p;
    p.addEllipse (x - r, y - r, 2 * r, 2 * r);
    return p;
}

void strokeDashed (juce::Graphics& g, const juce::Path& path, float width, std::initializer_list<float> dashes, bool round) {
    juce::Path dashed;
    const std::vector<float> d (dashes);
    juce::PathStrokeType (width).createDashedStroke (dashed, path, d.data(), static_cast<int> (d.size()));
    g.strokePath (dashed, juce::PathStrokeType (width, juce::PathStrokeType::curved, round ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt));
}

// text centred on the line `y` (the canvas's textBaseline 'middle'), from `x` by the justification
void text (juce::Graphics& g, const juce::String& s, float x, float y, float width, juce::Justification j) {
    const float h = g.getCurrentFont().getHeight() * 1.4f;
    const float left = j.testFlags (juce::Justification::right) ? x - width : j.testFlags (juce::Justification::horizontallyCentred) ? x - width / 2 : x;
    g.drawText (s, juce::Rectangle<float> (left, y - h / 2, width, h), j, false);
}

juce::String clock (double seconds) {
    const int s = static_cast<int> (std::floor (std::max (0.0, seconds)));
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

bool flag (const juce::var& note, const char* name) { return static_cast<bool> (note[name]); }

} // namespace

ExportFrame::Fonts ExportFrame::loadFonts (const juce::File& folder) {
    const auto load = [&folder] (const char* name) -> juce::Typeface::Ptr {
        juce::MemoryBlock data;
        if (! folder.getChildFile (name).loadFileAsData (data)) return nullptr;
        return juce::Typeface::createSystemTypefaceFor (data.getData(), data.getSize());
    };
    return { load ("barlow-400.ttf"), load ("barlow-600.ttf"), load ("share-tech-mono-400.ttf") };
}

juce::Image ExportFrame::canvasOf (int width, int height) {
    juce::Image image (juce::Image::ARGB, width, height, true);
    if (auto* card = image.getPixelData()->getBackupExtensions()) card->setBackupEnabled (false);
    return image;
}

ExportFrame::ExportFrame (int w, int h, Song s, Fonts f, const juce::var& position)
    : width (w), height (h), song (std::move (s)), fonts (std::move (f)), still (juce::Image::RGB, w, h, true) {
    song.frets = std::clamp (song.frets, 5, 22);
    juce::Graphics g (still);
    g.addTransform (scale());
    paintStill (g, position);
    paintPeaks (g);
}

void ExportFrame::setPeaks (std::vector<float> peaks) {
    song.peaks = std::move (peaks);
    juce::Graphics g (still);
    g.addTransform (scale());
    paintPeaks (g);
}

juce::Font ExportFrame::font (float size, bool semibold) const {
    const auto& face = semibold ? fonts.semibold : fonts.regular;
    auto options = juce::FontOptions().withPointHeight (size);
    if (face != nullptr) options = options.withTypeface (face);
    else if (semibold) options = options.withStyle ("Bold");
    return juce::Font (options);
}

juce::Font ExportFrame::mono (float size) const {
    auto options = juce::FontOptions().withPointHeight (size);
    options = fonts.mono != nullptr ? options.withTypeface (fonts.mono) : options.withName (juce::Font::getDefaultMonospacedFontName());
    return juce::Font (options);
}

float ExportFrame::wireX (int n) const { return x0 + static_cast<float> (n) * (x1 - x0) / static_cast<float> (song.frets); }
float ExportFrame::noteX (int fret) const { return fret == 0 ? x0 - 60 : (wireX (fret - 1) + wireX (fret)) / 2; }
float ExportFrame::secondsX (double seconds) const {
    return wx0 + static_cast<float> ((wx1 - wx0) * std::clamp (song.seconds > 0 ? seconds / song.seconds : 0.0, 0.0, 1.0));
}

void ExportFrame::paintStill (juce::Graphics& g, const juce::var& position) const {
    g.fillAll (panel);
    // 1. the title line
    g.setColour (ink);
    g.setFont (font (84, true));
    text (g, song.title, 80, 100, 1300, juce::Justification::centredLeft);
    g.setColour (dots);
    g.fillRect (80.0f, 170.0f, 1760.0f, 3.0f);

    // 2. the fretboard: the scale's name with a sample of its halo, the board, its marks, wires, nut, strings and numbers, the halos
    g.setColour (tint (0.13f));
    g.fillPath (circle (x0 + 14, 206, 16));
    g.setColour (inkSoft);
    g.setFont (font (34, true));
    text (g, song.scale, x0 + 44, 207, 1600, juce::Justification::centredLeft);
    g.setColour (tint (0.04f));
    g.fillRect (x0, boardTop, x1 - x0, boardHeight);
    g.setColour (tint (0.1f));
    for (const int f : markers)
        if (f <= song.frets) g.fillRect (wireX (f - 1), boardTop, wireX (f) - wireX (f - 1), boardHeight);
    g.setColour (inkSoft);
    for (int f = 1; f <= song.frets; ++f) g.drawLine (wireX (f), boardTop, wireX (f), boardTop + boardHeight, 2.0f);
    g.setColour (ink);
    g.drawLine (x0, boardTop, x0, boardTop + boardHeight, 8.0f);
    g.setColour (inkSoft);
    for (int s = 0; s < 6; ++s) g.drawLine (x0 - 100, stringY (s), x1, stringY (s), 1.2f + static_cast<float> (s) * 0.5f);
    g.setColour (fretNumber);
    g.setFont (font (26, true));
    for (const int f : markers)
        if (f <= song.frets) text (g, juce::String (f), noteX (f), boardTop + boardHeight + 30, 80, juce::Justification::centred);
    g.setColour (tint (0.13f));
    if (const auto* notes = position["fretboard"].getArray())
        for (const auto& n : *notes)
            if (flag (n, "scale") && static_cast<int> (n["fret"]) <= song.frets) g.fillPath (circle (noteX (n["fret"]), stringY (n["string"]), 33));

    // 4. the waveform's parts, their tints and borders (the peaks in grey: paintPeaks)
    for (size_t k = 0; k < song.parts.size(); ++k) {
        const auto& part = song.parts[k];
        if (part.from < 1 || part.from > static_cast<int> (song.barStarts.size())) continue;
        const float xa = secondsX (secondsOf (song.barStarts[static_cast<size_t> (part.from - 1)]));
        const float xb = secondsX (secondsOf (song.barStarts[std::min (static_cast<size_t> (part.to), song.barStarts.size() - 1)]));
        if (k % 2 == 1) {
            g.setColour (tint (0.035f));
            g.fillRect (xa, wy - wh / 2 - 34, xb - xa, wh + 34);
        }
        if (part.from > 1) {
            g.setColour (inkAlpha (0.22f));
            g.fillRect (std::round (xa), wy - wh / 2 - 34, 1.0f, wh + 34);
        }
    }
}

void ExportFrame::paintPeaks (juce::Graphics& g) const { // on the parts' tints
    g.setColour (inkAlpha (0.25f));
    for (size_t i = 0; i < song.peaks.size(); ++i) {
        const float hh = song.peaks[i] * wh;
        g.fillRect (wx0 + static_cast<float> (i) * (wx1 - wx0) / static_cast<float> (song.peaks.size()), wy - hh / 2, 1.0f, hh);
    }
}

void ExportFrame::paintNotes (juce::Graphics& g, const juce::var& fretboard, float alpha, float nextStrength) const {
    const auto* notes = fretboard.getArray();
    if (notes == nullptr || alpha <= 0.0f) return;
    g.setFont (font (24, true));
    constexpr float r = 24;
    for (const auto& n : *notes) {
        const int fret = n["fret"];
        const bool inScale = flag (n, "scale"), isCur = flag (n, "current"), isNext = flag (n, "next") && nextStrength > 0.0f;
        if (fret > song.frets || (! inScale && ! isCur && ! isNext)) continue;
        const float x = noteX (fret), y = stringY (n["string"]);
        if (isCur && (flag (n, "root") || flag (n, "third") || flag (n, "seventh"))) { // the rings as in the app: root whole, third dashed, seventh dotted
            g.setColour (pink.withMultipliedAlpha (alpha));
            const auto ring = circle (x, y, r + 7);
            if (flag (n, "root")) g.strokePath (ring, juce::PathStrokeType (3));
            else if (flag (n, "third")) strokeDashed (g, ring, 3, { 9, 5 }, false);
            else strokeDashed (g, ring, 5, { 1, 7 }, true);
        }
        if (isCur && isNext) { // the left half now, the right half next
            juce::Path left, right;
            left.addPieSegment (x - r, y - r, 2 * r, 2 * r, juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi, 0);
            right.addPieSegment (x - r, y - r, 2 * r, 2 * r, 0, juce::MathConstants<float>::pi, 0);
            g.setColour (pink.withMultipliedAlpha (alpha));
            g.fillPath (left);
            g.setColour (teal.withMultipliedAlpha (alpha * nextStrength));
            g.fillPath (right);
        } else if (isCur) {
            g.setColour (pink.withMultipliedAlpha (alpha));
            g.fillPath (circle (x, y, r));
        } else if (isNext) {
            g.setColour (teal.withMultipliedAlpha (alpha * nextStrength));
            g.fillRoundedRectangle (x - r, y - r, 2 * r, 2 * r, 6);
        } else {
            g.setColour (panel.withMultipliedAlpha (alpha));
            g.fillPath (circle (x, y, r));
            g.setColour (ink.withMultipliedAlpha (alpha));
            g.strokePath (circle (x, y, r), juce::PathStrokeType (2));
        }
        if (! inScale) { // a chord tone outside the scale
            g.setColour (ink.withMultipliedAlpha (alpha));
            strokeDashed (g, circle (x, y, r + 1), 2, { 5, 4 }, false);
        }
        g.setColour ((isCur || isNext ? black : ink).withMultipliedAlpha (alpha));
        text (g, n[song.degrees ? "degree" : "name"].toString(), x, y + 1, 2 * r + 20, juce::Justification::centred);
    }
}

ExportFrame::Look ExportFrame::lookOf (const Moment& m) const {
    Look l;
    const auto& now = m.now;
    l.bar = std::clamp (static_cast<int> (now["bar"]), 0, std::max (0, static_cast<int> (song.barStarts.size()) - 2));
    l.barStart = song.barStarts.empty() ? 0.0 : song.barStarts[static_cast<size_t> (l.bar)];
    l.barEnd = song.barStarts.size() < 2 ? l.barStart + 4 : song.barStarts[static_cast<size_t> (l.bar + 1)];
    const double inBar = std::clamp (m.beats - l.barStart, 0.0, l.barEnd - l.barStart);
    l.played = inBar / (l.barEnd - l.barStart);
    l.beatNow = static_cast<int> (std::floor (inBar + 1e-6));
    l.beatFrac = m.beats - std::floor (m.beats);
    if (now["span"].isObject()) l.chordEnd = now["span"]["to"];
    // position() looks on across the loop's seam; the video ends there, so a change at the song's end never comes: nothing of it is announced
    l.ends = now["span"].isObject() && ! song.barStarts.empty() && l.chordEnd >= song.barStarts.back() - 1e-6;
    l.hasNext = ! l.ends && (now["countdown"].isInt() || now["countdown"].isDouble());
    if (l.hasNext) l.countdown = now["countdown"];
    l.lastBeat = l.countdown == 1;
    l.pulse = static_cast<float> (std::sin (l.beatFrac * juce::MathConstants<double>::pi));
    l.fade = static_cast<float> (std::min (1.0, m.sinceChange / 0.15));
    l.nextStrength = l.ends ? 0.0f : l.lastBeat ? 0.75f + 0.25f * l.pulse : 0.55f;
    const auto* lists = now["progressions"].getArray();
    const int playing = static_cast<int> (now["playing"]);
    if (lists != nullptr && playing >= 0 && playing < lists->size()) l.chips = lists->getReference (playing).getArray();
    return l;
}

// What moves within a bar, each with its place; a new element in paint() that does needs its own here (the test "a picture made from the one before")
ExportFrame::Changes ExportFrame::changes (const Moment& from, const Moment& to) const {
    const juce::Rectangle<int> whole (width, height);
    const auto a = lookOf (from), b = lookOf (to);
    if (a.bar != b.bar || ! juce::exactlyEqual (a.chordEnd, b.chordEnd)) return { juce::RectangleList<int> (whole) };
    Changes found { {}, Group::playing };
    auto& list = found.places;
    const float k = static_cast<float> (width) / designWidth; // the video is 16:9 as the design
    const auto add = [&] (juce::Rectangle<float> place) { // a pixel of room, on even pixels: the video's colours are kept per two by two
        const auto r = (place * k).getSmallestIntegerContainer().expanded (1);
        const int left = r.getX() & ~1, top = r.getY() & ~1;
        list.add (juce::Rectangle<int> (left, top, ((r.getRight() + 1) & ~1) - left, ((r.getBottom() + 1) & ~1) - top).getIntersection (whole));
    };

    if (a.fade < 1.0f || b.fade < 1.0f) {
        found.last = Group::notes;
        add ({ noteX (0) - noteRoom, stringY (0) - noteRoom, x1 - noteX (0) + 2 * noteRoom, stringY (5) - stringY (0) + 2 * noteRoom });
    } else if (! juce::exactlyEqual (a.nextStrength, b.nextStrength)) {
        found.last = Group::notes;
        if (const auto* notes = to.now["fretboard"].getArray())
            for (const auto& n : *notes)
                if (flag (n, "next") && static_cast<int> (n["fret"]) <= song.frets) add (around (noteX (n["fret"]), stringY (n["string"]), noteRoom));
    }
    if (b.chips != nullptr) {
        const auto row = chipRow (b.chips->size());
        for (int i = 0; i < b.chips->size(); ++i) {
            const auto chip = chipPlace (row, i);
            if (sounds (b.chips->getReference (i))) {
                const auto upTo = [&] (double played) { return chip.getX() + chip.getWidth() * static_cast<float> (played); };
                add ({ upTo (std::min (a.played, b.played)), chipY, upTo (std::max (a.played, b.played)) - upTo (std::min (a.played, b.played)), chipHeight });
            } else if ((a.lastBeat || b.lastBeat) && b.chips->getReference (i)["role"].toString() == "next") {
                found.last = Group::chips;
                add (chip.expanded (6)); // its border grows to 9
            }
        }
    }
    if (a.beatNow != b.beatNow || a.countdown != b.countdown) {
        found.last = Group::beats;
        add ({ rightX - 20, dotY - 44, designWidth - rightX + 20, 88 });
    } else if (a.beatFrac < 0.35 || b.beatFrac < 0.35) {
        found.last = Group::beats;
        const auto row = dotRow (b.barEnd - b.barStart);
        add (around (dotX (row, b.beatNow), dotY, row.r + 13));
    }
    const float xa = secondsX (std::min (from.seconds, to.seconds)), xb = secondsX (std::max (from.seconds, to.seconds));
    add ({ xa - 2, wy - wh / 2 - 6, xb - xa + 4, wh + 12 });
    if (clock (from.seconds) != clock (to.seconds)) add ({ wx1 - 400, wy + wh / 2 + 10, 402, 44 });
    return found;
}

// The groups up to the last one that moves are drawn whole, though only the changes are read: Direct2D smooths a shape a little differently when a clip region
// cuts through it or when other shapes come before it, which would show against a picture drawn anew.
juce::RectangleList<int> ExportFrame::paint (juce::Image& canvas, const Moment& moment, const Moment* shown) const {
    const auto changed = shown != nullptr ? changes (*shown, moment) : Changes { juce::RectangleList<int> (juce::Rectangle<int> (width, height)) };
    const auto moves = [&] (Group group) { return changed.last >= group; };
    juce::Graphics g (canvas);
    if (moves (Group::notes)) g.drawImageAt (still, 0, 0);
    else
        for (const auto& place : changed.places) {
            const juce::Graphics::ScopedSaveState saved (g);
            g.reduceClipRegion (place);
            g.drawImageAt (still, 0, 0);
        }
    g.addTransform (scale());

    const auto& now = moment.now;
    const auto& before = moment.before;
    const auto look = lookOf (moment);
    const int bar = look.bar;
    const bool ends = look.ends;

    // 1. the part on the right of the title line
    const Part* part = nullptr;
    for (const auto& p : song.parts)
        if (bar + 1 >= p.from && bar + 1 <= p.to) part = &p;
    if (part != nullptr && moves (Group::notes)) {
        g.setColour (inkSoft);
        g.setFont (font (52, true));
        text (g, part->label, 1840, 100, 600, juce::Justification::centredRight);
    }

    // 2. the tones: a change of chord fades in over 0.15 s; in the last beat before the next chord its tones grow stronger
    if (moves (Group::notes) && look.fade < 1.0f && before.isObject()) paintNotes (g, before["fretboard"], 1.0f - look.fade, 1.0f);
    if (moves (Group::notes)) paintNotes (g, now["fretboard"], look.fade, look.nextStrength);

    // 3. the progression that sounds (position().progressions[playing]): the chip that sounds fills over its bar, the next one pulses in the last beat
    const auto* lists = now["progressions"].getArray();
    const int playing = static_cast<int> (now["playing"]);
    const auto* entries = look.chips;
    if (moves (Group::chips) && lists != nullptr && lists->size() > 1 && entries != nullptr) { // as in the display: the sounding progression's letter on the left, the next one's (when it is another) as "> B" on the right
        const auto letter = [] (int index) { return juce::String::charToString (static_cast<juce::juce_wchar> ('A' + index)); };
        const float y = chipY - 34, right = chipsX + chipsWidth;
        g.setFont (font (46, true)); // the video's semibold: the mono face is too thin to read at a glance
        g.setColour (ink);
        text (g, letter (playing), chipsX, y, 80, juce::Justification::centredLeft);
        if (! ends && now["upcoming"].isInt() && static_cast<int> (now["upcoming"]) >= 0 && static_cast<int> (now["upcoming"]) < lists->size()) {
            g.setColour (teal);
            text (g, letter (now["upcoming"]), right, y, 40, juce::Justification::centredRight);
            juce::Path arrow; // a triangle drawn, not the sign in the font: the video's fonts do not have it
            arrow.addTriangle (right - 70, y - 13, right - 70, y + 13, right - 46, y);
            g.fillPath (arrow);
        }
    }
    if (entries != nullptr && ! entries->isEmpty()) {
        const auto row = chipRow (entries->size());
        const float k = row.k;
        for (int i = 0; i < entries->size(); ++i) {
            const auto& c = entries->getReference (i);
            const bool isNow = sounds (c), isNext = c["role"].toString() == "next" && ! ends;
            if (! moves (Group::chips) && ! isNow) continue;
            const auto chip = chipPlace (row, i);
            const float corner = 14 * std::min (1.0f, k * 1.5f);
            g.setColour (isNow ? pinkSoft : chipBack);
            g.fillRoundedRectangle (chip, corner);
            if (isNow) {
                juce::Path shape;
                shape.addRoundedRectangle (chip, corner);
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (shape);
                g.setColour (pink);
                g.fillRect (chip.withWidth (chip.getWidth() * static_cast<float> (look.played)));
            }
            g.setColour (isNext ? teal : isNow ? pink : inkSoft);
            g.drawRoundedRectangle (chip, corner, isNext ? (look.lastBeat ? 5 + 4 * look.pulse : 5.0f) : 2.0f);
            g.setColour (isNow ? black : ink);
            g.setFont (font (60 * k, true));
            g.drawFittedText (c["name"].toString(), chip.withHeight (80 * std::min (1.0f, k + 0.2f)).reduced (8, 0).toNearestInt().withY (static_cast<int> (chipY + 12)),
                              juce::Justification::centred, 1, 0.6f);
            g.setColour (isNow ? black : inkSoft);
            g.setFont (font (30 * std::max (k, 0.7f), false));
            text (g, c["degree"].toString(), chip.getCentreX(), chipY + 98, row.width - 8, juce::Justification::centred);
        }
    }
    // on the right: the bar, its beats (a pulse on each, stronger on the one), the countdown to the next chord
    if (moves (Group::beats)) {
        g.setColour (ink);
        g.setFont (font (46, true));
        text (g, song.barWord + " " + juce::String (bar + 1) + " / " + juce::String (std::max (1, static_cast<int> (song.barStarts.size()) - 1)), rightX, chipY + 30, 530,
              juce::Justification::centredLeft);
        const auto dotsRow = dotRow (look.barEnd - look.barStart);
        for (int b = 0; b < dotsRow.count; ++b) {
            const float x = dotX (dotsRow, b), y = dotY, dotR = dotsRow.r;
            if (b == look.beatNow) {
                const float pulse = static_cast<float> (std::max (0.0, 1 - look.beatFrac / 0.35)) * (b == 0 ? 12.0f : 7.0f) * dotR / 22;
                g.setColour (pink.withAlpha (0.35f));
                g.fillPath (circle (x, y, dotR + pulse));
                g.setColour (pink);
                g.fillPath (circle (x, y, dotR));
            } else {
                g.setColour (inkSoft);
                g.strokePath (circle (x, y, dotR), juce::PathStrokeType (3));
            }
        }
        if (look.hasNext && now["nextName"].isString()) {
            g.setColour (inkSoft);
            g.setFont (font (34, false));
            const float x = dotX (dotsRow, dotsRow.count);
            text (g, juce::String::fromUTF8 ("\xe2\x86\x92 ") + now["nextName"].toString() + " " + song.inWord + " " + juce::String (look.countdown), x, dotY,
                  1840 - x, juce::Justification::centredLeft);
        }
    }

    // 4. the waveform: the part that played in teal, the parts' names (the one that plays a touch stronger), the playhead, the time
    const float at = secondsX (moment.seconds);
    // the columns that came since the last picture, and those under the playhead with the room changes() leaves
    const float since = ! moves (Group::all) ? (secondsX (std::min (moment.seconds, shown->seconds)) - wx0 - 8) / (wx1 - wx0) * static_cast<float> (song.peaks.size()) : 0.0f;
    g.setColour (teal);
    for (size_t i = static_cast<size_t> (std::max (0.0f, since)); i < song.peaks.size(); ++i) {
        const float x = wx0 + static_cast<float> (i) * (wx1 - wx0) / static_cast<float> (song.peaks.size());
        if (x > at) break;
        const float hh = song.peaks[i] * wh;
        g.fillRect (x, wy - hh / 2, 1.0f, hh);
    }
    g.setFont (font (22, false));
    for (const auto& p : song.parts) {
        if (p.from < 1 || p.from > static_cast<int> (song.barStarts.size())) continue;
        g.setColour (inkAlpha (&p == part ? 0.6f : 0.35f));
        const float xa = secondsX (secondsOf (song.barStarts[static_cast<size_t> (p.from - 1)]));
        const float xb = secondsX (secondsOf (song.barStarts[std::min (static_cast<size_t> (p.to), song.barStarts.size() - 1)]));
        text (g, p.label, xa + 8, wy - wh / 2 - 18, std::max (0.0f, xb - xa - 12), juce::Justification::centredLeft);
    }
    g.setColour (pink);
    g.fillRect (at - 2, wy - wh / 2 - 6, 4.0f, wh + 12);
    g.setColour (ink);
    g.setFont (mono (30));
    text (g, clock (moment.seconds) + " / " + clock (song.seconds), wx1, wy + wh / 2 + 32, 400, juce::Justification::centredRight);
    return changed.places;
}

PictureStrip::PictureStrip (int width, int height) : strip (ExportFrame::canvasOf (width, height)) {}

bool PictureStrip::add (const juce::Image& canvas, const juce::RectangleList<int>& changed) {
    std::vector<Piece> pieces;
    int px = x, py = y, row = rowHeight;
    for (const auto& r : changed) {
        if (px + r.getWidth() > strip.getWidth()) {
            px = 0;
            py += row;
            row = 0;
        }
        if (py + r.getHeight() > strip.getHeight()) return false;
        pieces.push_back ({ r, { px, py } });
        px += r.getWidth();
        row = std::max (row, r.getHeight());
    }
    juce::Graphics g (strip);
    for (const auto& p : pieces) {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (p.place.withPosition (p.at));
        g.drawImageAt (canvas, p.at.x - p.place.getX(), p.at.y - p.place.getY());
    }
    pictures.push_back (std::move (pieces));
    x = px;
    y = py;
    rowHeight = row;
    return true;
}

void PictureStrip::handOut (const std::function<void (const juce::uint8*, int, juce::Rectangle<int>)>& piece, const std::function<bool()>& picture) {
    const juce::Image::BitmapData pixels (strip, juce::Image::BitmapData::readOnly);
    for (const auto& pieces : pictures) {
        for (const auto& p : pieces) piece (pixels.getPixelPointer (p.at.x, p.at.y), pixels.lineStride, p.place);
        if (! picture()) break;
    }
    pictures.clear();
    x = y = rowHeight = 0;
}
