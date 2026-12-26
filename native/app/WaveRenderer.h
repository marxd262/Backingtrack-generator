#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <btg/engine.h>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

// The waveform of the session's song for the generator's page (PROTOKOLL.md section 7, message `wave`): the song rendered off the air (the session's
// track, sound, fine values and mix, as the player gets them, but NAM amps at their small size) at a low rate, and the loudest sample of every 10 ms
// kept as a byte. Several threads share it, each with an engine of its own and a stretch of the song at a time, the ones from the focus on (the cursor
// or the playhead) first, those before it last. A new song (any change of what sounds) starts it anew after a short quiet, so a dragged knob does not
// start it at every step.
class WaveRenderer final {
public:
    // the session's texts (its state: the mix, the pan and the layers that are on), and the NAM models its tuning names (id, text: Engine::setNamModel)
    struct Song { std::string track, sound, tuning, state; std::vector<std::pair<uint64_t, std::string>> nams = {}; };
    static void giveNams (btg::Engine& engine, const std::vector<std::pair<uint64_t, std::string>>& nams); // before setTuning
    explicit WaveRenderer (btg::Engine::PackSource source);
    ~WaveRenderer();

    // the mixer as the player has it (BackingtrackProcessor::mix), from the session's state: levels, places, the layers that are off muted, the master
    static void mixInto (btg::Engine& engine, const std::string& stateJson);

    void render (Song song);   // any thread: render this song anew (builds it, where nobody has yet: btg::songOf)
    void halt();               // any thread: the song being rendered is out of date, a render() follows: the threads leave the processor to the engine until then
    void focus (double beats); // any thread: render from here first

    // peaks: base64 of a byte per 10 ms of the song (0..254, the loudest sample; 255: not rendered yet). number: counts the songs, version: every
    // change of the peaks (the shell sends them when it changed); done: all rendered.
    struct View { int number = 0, version = 0; double seconds = 0.0; std::string peaks; bool done = false; };
    View view() const;        // any thread
    int version() const;      // any thread, cheap: has the view changed?

    static constexpr double rate = 24000.0; // enough for the outline; half the work of 48 kHz
    static constexpr int perSecond = 100;   // peaks per second of the song
    static constexpr int quietMs = 100;     // a new song waits this long for a newer one
    static constexpr int handMs = 150;      // so much longer the other threads wait: while a hand moves a control in steps, one thread renders
    static constexpr int keepMs = 5000;     // so long after the last song the threads keep their engines
    static constexpr double leadSeconds = 2.0; // a stretch begins this much earlier, unseen: the tones and the reverb that reach into it

private:
    struct Worker;
    struct Stretch { int from, to; }; // peaks
    struct Job { Song song; double bpm = 120.0; int count = 0; };
    void work (Worker& me);
    void begin();                          // under lock: the pending job becomes the current one

    btg::Engine::PackSource source;
    mutable juce::CriticalSection lock;
    std::shared_ptr<const Job> pending, current; // under lock: the newest song asked for, not begun yet; the one being rendered
    juce::uint32 pendingAt = 0;            // under lock: when it was asked for (ms)
    int number = 0, changes = 0;           // under lock
    std::vector<juce::uint8> peaks;        // under lock
    std::vector<Stretch> open;             // under lock: not taken by a thread yet, from the focus the song began with on
    int remaining = 0;                     // under lock: peaks still to render
    juce::uint32 published = 0;            // under lock: when `changes` last counted (ms)
    std::atomic<double> focused { 0.0 };
    std::vector<std::unique_ptr<Worker>> workers; // the last member: their threads use the others
};
