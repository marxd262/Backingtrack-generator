#pragma once

#include "ExportFrame.h"
#include "WaveRenderer.h"

#include <btg/session.h>

#include <atomic>
#include <memory>

// The export of the session's song as MP3 or MP4 (PROTOKOLL.md section 7, message `exportAv`): the song once, from bar 1 to the loop's end, with
// the mix as the player has it, then 2 s in which the reverb and the echo ring out (the layers muted: the engine would begin the song again).
// Beside the player, on threads and engines of its own at 48 kHz, from a copy of the session as it stood: the user plays and changes on meanwhile.
// The video's pictures are ExportFrame's, at the position(beats) of the copy. The file is written beside the target and takes its place only
// when it is whole; a cancel or a failure leaves an existing file as it was.
class AvExport final : private juce::Thread {
public:
    struct Settings {
        bool video = false;
        int audioKbps = 192;           // MP3: 128, 192, 256 or 320
        int height = 1080, fps = 30;   // MP4: 720, 1080, 1440 or 2160 lines (16:9), 30 or 60 pictures a second
        bool byQuality = true;         // MP4: the encoder keeps the quality `quality` (small files), else the fixed rate of the height
    };
    struct Job {
        WaveRenderer::Song song;                 // the session's texts for the engine
        std::unique_ptr<btg::Session> session;   // a copy of the session on noStorage(): its position(beats) for the pictures
        Settings settings;
        ExportFrame::Song frame;                 // the page's texts, the parts, the fretboard's labels and frets (the rest is filled here)
        juce::File file, fonts;                  // the target; the folder of the fonts (ui/assets/fonts)
    };
    static btg::Storage& noStorage(); // a storage that holds nothing and takes nothing: the copy never writes

    AvExport (btg::Engine::PackSource packs, Job job); // starts at once
    ~AvExport() override;                              // a running export is cancelled

    void cancel(); // any thread

    // phase: "audio" (the song is rendered), "video" (the pictures, MP4) or "encode" (MP3), then "saved", "cancelled" or "failed" (error: why);
    // progress 0..1 within the phase; version: counts the changes
    struct Status { juce::String phase, error; float progress = 0.0f; int version = 0; bool over = false; };
    Status status() const; // any thread

    static constexpr int rate = 48000;
    static constexpr double tailSeconds = 2.0;
    static constexpr int quality = 70; // the encoder's quality (1..100) when byQuality

private:
    void run() override;
    juce::String exportSong(); // empty: saved; "cancelled"; else the failure
    // what the pictures show; made beside the sound but for the waveform, `ready` when that is there too (or the export ends: `whole` is false)
    struct Scene {
        std::vector<ExportFrame::Moment> moments;
        std::unique_ptr<ExportFrame> frame;
        juce::WaitableEvent ready { true };
        std::atomic<bool> whole { false };
    };
    void prepare (Scene& scene, size_t count, double seconds, double bpm, double length); // `count` pictures over `seconds`; the song's tempo and beats
    // the pictures first to last - 1 into an MP4 of their own; any thread, empty when done
    juce::String pictures (Scene& scene, size_t first, size_t last, const juce::File& file);
    void report (const juce::String& phase, float progress);

    btg::Engine::PackSource packs;
    Job job;
    std::atomic<size_t> painted { 0 }; // pictures handed to their writers
    mutable juce::CriticalSection lock;
    Status state; // under lock
};
