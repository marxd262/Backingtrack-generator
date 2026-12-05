#pragma once

#include <juce_graphics/juce_graphics.h>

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

    // The picture at `beats` of the song and `seconds` of the video: `now` the position there, `before` the position before the last change of
    // chord (fades out over 0.15 s), `sinceChange` the seconds since it.
    void paint (juce::Image& image, const juce::var& now, const juce::var& before, double beats, double seconds, double sinceChange) const;

    static constexpr int designWidth = 1920, designHeight = 1080;
    static constexpr int columns = 1760; // the waveform's columns (one per design pixel)

private:
    void paintStill (juce::Graphics& g, const juce::var& position) const;
    void paintNotes (juce::Graphics& g, const juce::var& fretboard, float alpha, float nextStrength) const;
    juce::Font font (float size, bool semibold) const;
    juce::Font mono (float size) const;
    float wireX (int n) const;
    float noteX (int fret) const;
    float secondsX (double seconds) const;
    double secondsOf (double beats) const { return beats * 60.0 / song.bpm; }

    int width, height;
    Song song;
    Fonts fonts;
    juce::Image still; // what stays: the frame's background, the board, the halos, the waveform not played yet
};
