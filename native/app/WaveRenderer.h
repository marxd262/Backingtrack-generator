#pragma once

#include <juce_core/juce_core.h>

#include <btg/engine.h>

#include <atomic>
#include <optional>
#include <string>
#include <vector>

// The waveform of the session's song for the generator's page (PROTOKOLL.md section 7, message `wave`): the song rendered off the air, on a thread
// of its own with an engine of its own (the session's track, sound, fine values and mix, as the player gets them) at a low rate, and the loudest
// sample of every 10 ms kept as a byte. It renders from the focus on (the cursor or the playhead), to the song's end, then from the start up to
// where it began; a new focus moves on to the first part not yet rendered from there. A new song (any change of what sounds) starts it anew after
// a short quiet, so a dragged knob does not start it at every step.
class WaveRenderer final : private juce::Thread {
public:
    // the session's texts (its state: the mix, the pan and the layers that are on), and the NAM models its tuning names (id, text: Engine::setNamModel)
    struct Song { std::string track, sound, tuning, state; std::vector<std::pair<uint64_t, std::string>> nams = {}; };
    static void giveNams (btg::Engine& engine, const std::vector<std::pair<uint64_t, std::string>>& nams); // before setTuning
    explicit WaveRenderer (btg::Engine::PackSource source);
    ~WaveRenderer() override;

    // the mixer as the player has it (BackingtrackProcessor::mix), from the session's state: levels, places, the layers that are off muted, the master
    static void mixInto (btg::Engine& engine, const std::string& stateJson);

    void render (Song song);   // any thread: render this song anew
    void focus (double beats); // any thread: render from here first

    // peaks: base64 of a byte per 10 ms of the song (0..254, the loudest sample; 255: not rendered yet). number: counts the songs, version: every
    // change of the peaks (the shell sends them when it changed); done: all rendered.
    struct View { int number = 0, version = 0; double seconds = 0.0; std::string peaks; bool done = false; };
    View view() const;        // any thread
    int version() const;      // any thread, cheap: has the view changed?

    static constexpr double rate = 24000.0; // enough for the outline; half the work of 48 kHz
    static constexpr int perSecond = 100;   // peaks per second of the song
    static constexpr int quietMs = 250;     // a new song waits this long for a newer one

private:
    void run() override;

    btg::Engine::PackSource source;
    mutable juce::CriticalSection lock;
    std::optional<Song> pending;           // under lock: the newest song asked for, not taken yet
    juce::uint32 pendingAt = 0;            // under lock: when it was asked for (ms)
    int number = 0, changes = 0;           // under lock
    double seconds = 0.0;                  // under lock
    std::vector<juce::uint8> peaks;        // written by the thread under lock, read under lock
    bool done = false;                     // under lock
    std::atomic<int> asked { 0 };          // counts render(): a render in progress stops when it changes
    std::atomic<double> focused { 0.0 };
};
