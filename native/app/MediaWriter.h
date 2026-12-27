#pragma once

#include <juce_graphics/juce_graphics.h>

#include <memory>
#include <optional>
#include <vector>

// A song into a file of the system's encoders (Windows: Media Foundation's sink writer): MP3 or MP4 (H.264, AAC or both). The audio
// comes as 16-bit stereo at `rate`, the pictures as what changed since the one before, both in the order of their time; the caller interleaves them.
// Threads: one, the one that opened it (COM is initialised on it for the writer's life).
class MediaWriter {
public:
    // quality 1..100: the encoder keeps the picture's quality and spends bits where the picture changes (for the export's pictures, which mostly
    // stand, about a quarter of the fixed rate's size); 0: a fixed rate of `bitrate`
    static constexpr int keySeconds = 4; // by quality: so far apart lie the key pictures
    struct Video { int width = 1920, height = 1080, fps = 30, bitrate = 6'000'000, quality = 0; bool graphicsCard = true; }; // false: the system's encoder even where the card has one
    // aac, for an MP4: 192 kbit/s is the highest the system's encoder offers; else an MP3 without pictures, 128 to 320 kbit/s
    struct Audio { int rate = 48000, kbps = 192; bool aac = true; };
    // Nothing and `error` where it cannot: no encoder, the file cannot be made, another system than Windows.
    static std::unique_ptr<MediaWriter> open (const juce::File& file, std::optional<Audio> audio, std::optional<Video> video, juce::String& error);
    // One MP4 of the encoded pictures of `videos`, one after the other, and the encoded sound of `audio`, as they are. The parts come from open() with the
    // same Video, each but the last a whole number of key pictures' distances (keySeconds) long. False and `error` where it cannot.
    static bool join (const std::vector<juce::File>& videos, const juce::File& audio, const juce::File& file, juce::String& error);
    virtual ~MediaWriter() = default;

    virtual bool audio (const juce::int16* interleaved, int frames) = 0; // the next frames of the audio
    // The next picture takes these pixels (BGRA as JUCE's ARGB lies in memory, `lineStride` bytes a row) at `place`, even in place and size; the rest stays
    virtual void change (const juce::uint8* pixels, int lineStride, juce::Rectangle<int> place) = 0;
    virtual bool picture() = 0; // the picture as it stands now is the next one
    virtual bool finish() = 0;                                            // writes the file's end; nothing after it
    virtual juce::String error() const = 0;                               // the last failure, the system's words

    // The encoder's own colours: a byte of brightness a pixel, and a pair of colour bytes for two by two pixels. In whole numbers as Windows converts
    // (BT.709, 16 to 235, the four pixels' colours each rounded, then their mean): the writer does it itself for what changed, the system for every
    // picture whole. width and height even.
    static void toNv12 (const juce::uint8* bgra, int lineStride, int width, int height, juce::uint8* y, int yStride, juce::uint8* uv, int uvStride);
};
