#pragma once

#include <juce_graphics/juce_graphics.h>

#include <functional>
#include <vector>

// One picture of the song's video (the export, PROTOKOLL.md section 7, message `exportAv`), as the preview the user approved drew it: the title
// line, the fretboard with the scale's halos and the chords' tones, the progression with the bar's fill, the beats and the countdown, and at the
// bottom the waveform with its parts and the playhead. Drawn in the preview's 1920 x 1080 and scaled to the video's size. What changes over
// the song comes from the session's position(beats) (PROTOKOLL.md section 4) of each picture; what stays is drawn once.
class ExportFrame {
public:
    struct Part { int from = 1, to = 1; juce::String label; }; // the form's parts, their bars 1-based and inclusive, named by the page
    struct Song {
        juce::String title, scale, barWord, inWord; // texts of the page: "Funk-Rock · Am · 100 bpm", "Tonleiter: A Moll-Pentatonik", "Takt", "in"
        std::vector<Part> parts;
        std::vector<double> barStarts; // the beat each bar of the loop starts on, and the loop's end after the last
        double bpm = 120.0, seconds = 0.0; // the song's tempo; the video's length (the song and its tail)
        std::vector<float> peaks;          // the loudest sample of each of the waveform's columns (0..1), over the video's length
        bool degrees = false;              // the fretboard says the tones' degrees (else their names)
        int frets = 15;
    };
    struct Fonts { juce::Typeface::Ptr regular, semibold, mono; };
    static Fonts loadFonts (const juce::File& folder); // barlow-400.ttf, barlow-600.ttf, share-tech-mono-400.ttf; a missing one: the system's

    // position: of the first picture (the scale's halos stand for the whole song)
    ExportFrame (int width, int height, Song song, Fonts fonts, const juce::var& position);
    void setPeaks (std::vector<float> peaks); // for a song made without them, before the first picture: all else can be ready before the sound is

    // What a picture shows: `now` the position at `beats` of the song and `seconds` of the video, `before` the position before the last change of
    // chord (fades out over 0.15 s), `sinceChange` the seconds since it.
    struct Moment { juce::var now, before; double beats = 0.0, seconds = 0.0, sinceChange = 1.0; };
    // Draws the picture of `moment` on the canvas and gives back where the canvas now holds the picture's pixels: with `shown`, the moment drawn on it
    // before, only where the two differ (beside it the canvas may hold anything), without it everywhere. Even in place and size: the video keeps its
    // colours per two by two pixels.
    juce::RectangleList<int> paint (juce::Image& canvas, const Moment& moment, const Moment* shown = nullptr) const;

    // an image to paint on whose pixels come back from the graphics card only when they are read, not after each drawing on it (JUCE's default)
    static juce::Image canvasOf (int width, int height);

    static constexpr int designWidth = 1920, designHeight = 1080;
    static constexpr int columns = 1760; // the waveform's columns (one per design pixel)

private:
    // a moment's figures: what the drawing and the search for changes both need
    struct Look {
        int bar = 0, beatNow = 0, countdown = 0;
        double barStart = 0.0, barEnd = 4.0, beatFrac = 0.0, chordEnd = -1.0, played = 0.0; // played: how much of the bar, 0..1
        bool ends = false, hasNext = false, lastBeat = false;
        float pulse = 0.0f, fade = 1.0f, nextStrength = 0.0f; // of the last beat before a change; of the tones after one; of the next chord's tones
        const juce::Array<juce::var>* chips = nullptr;        // the bars of the progression that sounds
    };
    Look lookOf (const Moment& moment) const;
    // Where two moments differ, and which groups must be drawn for it beside what always moves on, the chip that sounds, the waveform's end and the clock:
    // the tones, the other chips, the bar's beats with the countdown, and the rest, which stands for a bar
    // what paint() draws, in its order: always the chip that sounds and the playhead, then as far as something moves
    enum class Group { playing, notes, chips, beats, all };
    struct Changes {
        juce::RectangleList<int> places;
        Group last = Group::all;
    };
    Changes changes (const Moment& from, const Moment& to) const;
    void paintStill (juce::Graphics& g, const juce::var& position) const;
    void paintPeaks (juce::Graphics& g) const;
    void paintNotes (juce::Graphics& g, const juce::var& fretboard, float alpha, float nextStrength) const;
    juce::Font font (float size, bool semibold) const;
    juce::Font mono (float size) const;
    float wireX (int n) const;
    float noteX (int fret) const;
    float secondsX (double seconds) const;
    juce::AffineTransform scale() const { return juce::AffineTransform::scale (static_cast<float> (width) / designWidth, static_cast<float> (height) / designHeight); }
    double secondsOf (double beats) const { return beats * 60.0 / song.bpm; }

    int width, height;
    Song song;
    Fonts fonts;
    juce::Image still; // what stays: the frame's background, the board, the halos, the waveform not played yet
};

// The changed rectangles of picture after picture, gathered on one image: the pictures are drawn on the graphics card (JUCE's images on Windows), and
// to fetch pixels from it costs a wait, whatever their number. So they are fetched together: many pictures' pieces at a time, not one whole picture.
class PictureStrip {
public:
    PictureStrip (int width, int height); // a picture's size, the strip's too
    // Takes over the rectangles of the canvas as the next picture's. False: no room left, nothing taken; hand out first (one picture always fits an empty strip).
    bool add (const juce::Image& canvas, const juce::RectangleList<int>& changed);
    // For each picture in the order they came: `piece` for each of its rectangles, with the pixels (BGRA, 4 bytes each) of its top left corner, then `picture`.
    // Ends early where `picture` returns false. The strip is empty afterwards.
    void handOut (const std::function<void (const juce::uint8* pixels, int lineStride, juce::Rectangle<int> place)>& piece, const std::function<bool()>& picture);
    bool empty() const { return pictures.empty(); }

private:
    struct Piece { juce::Rectangle<int> place; juce::Point<int> at; };
    juce::Image strip;
    std::vector<std::vector<Piece>> pictures;
    int x = 0, y = 0, rowHeight = 0; // the next free place: rows from left to right, one below the other
};
