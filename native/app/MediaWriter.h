#pragma once

#include <juce_graphics/juce_graphics.h>

#include <memory>
#include <optional>

// A song into a file of the system's encoders (Windows: Media Foundation's sink writer): MP3 (audio only) or MP4 (H.264 and AAC). The audio
// comes as 16-bit stereo at `rate`, the pictures as images of the video's size, both in the order of their time; the caller interleaves them.
// Threads: one, the one that opened it (COM is initialised on it for the writer's life).
class MediaWriter {
public:
    // quality 1..100: the encoder keeps the picture's quality and spends bits where the picture changes (for the export's pictures, which mostly
    // stand, about a quarter of the fixed rate's size); 0: a fixed rate of `bitrate`
    struct Video { int width = 1920, height = 1080, fps = 30, bitrate = 6'000'000, quality = 0; };
    // mp3: audioKbps 128 to 320; with `video` an MP4 (the audio AAC at 192 kbit/s, the highest the system's encoder offers). Nothing and `error`
    // where it cannot: no encoder, the file cannot be made, another system than Windows.
    static std::unique_ptr<MediaWriter> open (const juce::File& file, int rate, int audioKbps, std::optional<Video> video, juce::String& error);
    virtual ~MediaWriter() = default;

    virtual bool audio (const juce::int16* interleaved, int frames) = 0; // the next frames of the audio
    virtual bool picture (const juce::Image& image) = 0;                  // the next picture (RGB or ARGB, the video's size)
    virtual bool finish() = 0;                                            // writes the file's end; nothing after it
    virtual juce::String error() const = 0;                               // the last failure, the system's words
};
