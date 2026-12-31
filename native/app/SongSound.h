#pragma once

#include "WaveRenderer.h"

#include <btg/engine.h>
#include <btg/transport.h>

#include <juce_core/juce_core.h>

#include <memory>
#include <vector>

// A song's sound for a file, the song once and its tail, sample for sample as one btg::Engine alone renders it, but on several cores (btg::Engine::setShare):
// a thread plays the notes, one each runs the amp and the effects of bass, chords, pad and lead (and plays the notes of a Model D there, most of its
// work), some more play the network of a NAM amp, each every so many stretches of the song, one sums, one each plays the reverb and the room, and the thread
// that reads does what comes after them.
class SongSound {
public:
    static constexpr int block = 512; // the most frames one read() gives

    // How long the reverb rings on after the last bar with this tuning (Session::tuning): as long as the song's hall is, at least the usual 2 s
    static double tailSeconds (const std::string& tuning);

    // Throws std::exception where a voice cannot be built: its what() is "<layer>: <reason>". So does read(), for the threads.
    SongSound (const btg::Engine::PackSource& packs, const WaveRenderer::Song& song, double rate, double tailSeconds);
    ~SongSound();

    double bpm() const { return engine.bpm(); }
    double lengthBeats() const { return engine.lengthBeats(); }
    juce::int64 frames() const { return clock.total; }
    int read (float* left, float* right); // the next frames, how many; 0 after the last

private:
    // The song's blocks one after the other, the same ones for every engine
    struct Clock {
        void start (const btg::Engine& of, double sampleRate, double tailSeconds);
        bool next(); // false after the last frame
        btg::Transport transport;
        btg::Transport::Block now;
        double rate = 0;
        juce::int64 at = 0, songFrames = 0, total = 0;
        int index = -1; // of the block `now`
    };
    struct Pipe;
    struct Worker;
    using Pipes = std::vector<std::unique_ptr<Pipe>>; // by layer
    struct Networks;
    void close (const std::string& why);

    btg::Engine engine;
    Clock clock;
    Pipes notes, finished;                        // from the thread of the notes (none: a Model D), from the layer's own (none: it has no thread)
    std::vector<std::unique_ptr<Networks>> networks; // by layer; none: its thread plays the amp's network itself
    Pipes sends, returns;                         // by btg::Engine::Bus: from the thread that sums, from those of the reverb and the room
    std::vector<std::unique_ptr<Worker>> workers; // after the pipes: gone before them
};
