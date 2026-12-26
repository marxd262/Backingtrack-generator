#pragma once

// One synth tone: a fixed graph of Web Audio nodes that a voice's play() builds the way its JavaScript builds it (phase-5-design.md 3), with
// Chromium's oscillator (osc.h), AudioParam timeline (param.h), BiquadFilterNode, AudioBufferSourceNode, GainNode and StereoPannerNode
// (patch.cpp names the files). Building and rendering allocate nothing, lock nothing and throw nothing; a graph larger than the fixed sizes
// is not built: the tone carries the overflow flag and stays silent.

#include "btg/engine.h"
#include "osc.h"
#include "param.h"
#include "sampler.h"
#include "modeld.h"
#include "voices/organ_chain.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace btg::detail {

// Where a tone differs from Chromium's Web Audio (the user chose it on 2026-11-28 after listening to both):
//   an oscillator starts at its time to the part of a frame, its phase advanced by that part, whatever its frequency does and wherever in a
//   render it starts: Chromium keeps a-rate oscillators on the render quantum's values in the first quantum of an oscillator and runs k-rate
//   ones in blocks on the 128-frame grid, the core does neither (SynthTone::osc);
//   a buffer source starts on its frame (its time rounded up), from its own first sample: Chromium reads it between two samples from that
//   much further on (SynthTone::buffer).

constexpr int NODES = 16, PARAMS = 6; // the pad's tone has 16 nodes; the e-piano's takes 5 params (amp, carrier, depth, bell, tremolo)
// The most frames one render() takes: the engine's chunk (engine.cpp CHUNK, which asserts that the two are equal).
constexpr int SYNTH_FRAMES = 256;
static_assert(SYNTH_FRAMES == CHAIN_FRAMES, "an organ chain processes the chunk its tones rendered");
// The organ chain slots (phase 5 ruling 2, eight since its fix wave): one voice instance's and seven ringing out.
// shortcut: a ninth organ instance ringing at once still cuts the oldest chain's tones in one frame, upgrade: fade the taken chain's tones
constexpr int CHAINS = 8;
// The Model D synth slots (voices/modeld.cpp): one per layer that plays it (bass, chords, pad, lead), the rest for those that ring out after a voice
// switch and for standing audition notes.
constexpr int MONOS = 8;
struct MonoSlot {
    ModelD synth;
    bool live = false;   // taken and not freed
    bool orphan = false; // no voice instance holds it any more: it rings out and is then free
    Engine::Layer layer = Engine::bass;
    uint8_t gen = 0;     // the generation of its layer's chains it rings through
    uint64_t serial = 0; // in the order of takes (Tones::serial)
};

enum class Filter : uint8_t { lowpass, highpass, bandpass }; // the BiquadFilterNode types of the synth voices

struct SynthTone {
    struct Scratch { float block[NODES][2][SYNTH_FRAMES]; float values[2][SYNTH_FRAMES]; }; // every node's output over the chunk; a node's params
    bool active = false; uint64_t serial = 0, voice = 0; Engine::Layer layer = Engine::drums;
    uint8_t gen = 0;                                    // its layer's chain generation at its start, as Tone::gen
    int bus = -1;                                       // -1: the layer's buffer; else the entry bus % 3 of Tones::chains[bus / 3] (the organ)
    int delay = 0;                                      // frames until its frame 0 (the event's frame in the chunk), as Tone::delay
    float panLeft = 1, panRight = 1;                    // the kit's balance (drums synth), as Tone
    double chokeGain = 1, chokeMul = 1, releaseSeconds = 0; long long chokeIn = -1; // stop; a jump falls over releaseSeconds
    long long age = 0, end = 0; // frames since frame 0; the last source's stop: inactive one chunk (SYNTH_FRAMES) after it
    const BasicWaves* basic = nullptr; // the basic waves at the engine's rate, for osc(Wave, ...)
    int quantum = 0;            // the place of frame 0 in its render quantum (Tones::startSynth); set before the graph is built
    double late = 0.0;          // [0, 1): the tone's time 0 lies this part of a frame after frame 0 (Tones::startSynth); set before the graph is
                                // built, every time the calls below take (sources' starts and stops, every param's events) is that much later
    std::shared_ptr<const void> hold; // what its buffer's data lives in (a string voice's buffers: Voice::held); the engine drops it once the
                                      // tone is inactive, and its keeper makes sure that this is never the last reference

    // Each returns the node (-1 when the graph is full). Times are frames from the tone's time 0 (a stop of infinity: no stop); hz, cents,
    // value, q, pan the params' values before any event. An oscillator's hz is the node's frequency value, not its first event's: where the
    // JavaScript sets no `.value` (drums.js, percussion.js), the AudioParam's default 440, the value the param has before its first event
    // (Param::value). One input per param and one output per tone: where the web connects several nodes to a param or to `out`, a voice sums
    // them in a gain, which costs a node (the pad's tone uses 16 of 16).
    int osc(Wave wave, float hz, float cents, double start, double stop);
    int osc(const WaveTables& wave, float hz, float cents, double start, double stop); // the caller keeps `wave` alive while the tone can play
    int buffer(const float* data, int frames, double offset, bool loop, double start, double stop); // offset in frames of the buffer, rate 1;
                                                                                                     // the caller keeps `data` alive, as `wave`
    int gain(float value);
    int biquad(Filter type, float hz, float q);
    int panner(float pan);                    // a constant pan of a mono input
    Param& param(int node, int which = 0);    // osc: frequency, detune; gain: gain; biquad: frequency, Q
    void connect(int from, int to);           // a node sums its inputs; a mono input into a stereo node goes to both channels
    void modulate(int from, Param& p);        // `from` (mono) added to p at audio rate
    void output(int node);                    // the node the tone plays
    void choke(long long inFrames, double tc, double sr); // inFrames from the tone's own start, as Tone::choke; ends at 1e-7
    void release(double sr);                  // falls to 1e-4 over releaseSeconds, then ends
    void render(float* left, float* right, int count, Scratch&); // adds count frames, in calls of at most SYNTH_FRAMES; node by node;
                                                                 // right nullptr: the left channel alone (an organ chain's entry)
    bool overflow() const;                    // the graph asked for more than the fixed sizes, or was not wired right: silent

private:
    enum Kind : uint8_t { source, buffered, amp, filter, panning };
    struct Node {
        Kind kind = amp;
        Filter type = Filter::lowpass;
        uint8_t channels = 1;
        int slot[2] = { -1, -1 };      // the param slot of each of the node's params, -1: the constant
        float constant[2] = {};
        uint32_t inputs = 0;           // one bit per node
        long long start = 0, stop = 0; // sources: the frames, rounded up as Chromium does
        Oscillator oscillator;
        const float* data = nullptr;   // buffer
        int frames = 0;
        long long read = 0;            // the read index, a whole frame
        bool loop = false;
        Biquad state[2];               // biquad: coefficients and the state per channel
        float hz = 0.0f, q = 0.0f;     // the values the coefficients are for (NaN: none yet)
        float gainLeft = 0.0f, gainRight = 0.0f; // panner
    };
    int add(Kind kind);
    bool order();
    void process(int node, int count, Scratch& s);
    Node nodes_[NODES];
    Param params_[PARAMS], spare_;     // spare_: what param() gives when the slots are full
    int nodeCount_ = 0, paramCount_ = 0, out_ = -1;
    int sequence_[NODES] = {}, sequenceCount_ = 0;
    bool overflow_ = false, ordered_ = false;
    double releaseGain_ = 1, releaseMul_ = 1;
    long long releaseLeft_ = -1;
};

// The pool of tones of all layers: the sample tones and, as many, the synth tones (phase-5-design.md 3).
struct Tones {
    std::array<Tone, TONES> all;
    std::array<SynthTone, TONES> synth;
    SynthTone::Scratch scratch;        // shared by the synth tones: they render one after the other
    uint64_t serial = 0;               // of the last tone started, in either pool
    double sr = 48000.0;
    const BasicWaves* basic = nullptr; // the basic waves at sr (Engine::prepare); every synth tone gets them
    int quantum = 0;                   // the place of the chunk's first frame in its render quantum: frames since the play began, mod 128
    double late = 0.0;                 // the part of a frame from the frame a voice's play() gets to the event's time (the engine sets it,
                                       // a part below 1/2048 as 0: engine.cpp lateOf)
    uint8_t gen[Engine::layerCount] = {}; // per layer, the generation of its chains (0 or 1) a tone started now rings through (engine.cpp)
    std::array<OrganChain, CHAINS> chains; // the organ chains of the voice instances (VoiceState::chain) and of those that ring out
    std::array<MonoSlot, MONOS> monos;     // the Model D synths of the voice instances (VoiceState::mono) and of those that ring out
    std::vector<float> noise;          // synthNoise(sr) (Engine::prepare)

    Tone* start(const Note& n);
    // A free synth tone, else the oldest (as start), emptied and active, its time 0 `delay` + `late` frames into the chunk (`delay`: the
    // frame play() got, plus a glide's lead): its frame 0 on the whole frame (and its place in the quantum from there), the rest its late; a
    // jump lets it fall over releaseSeconds (every voice gives its own: 0 would cut it in one frame). The voice then builds its graph.
    SynthTone& startSynth(Engine::Layer layer, double delay, uint64_t voice, double releaseSeconds);
    // A chain slot for a new organ chain, which the voice then starts: one that is not live, else one whose orphan has rung out, else the
    // oldest orphan, whose tones are cut (all CHAINS busy: a voice instance and the others ringing out, each an instance that played and was
    // given up less than its held tones plus 0.3 s before; with one organ layer every other busy chain is an orphan then, without one the
    // oldest chain goes); -1 before the chains are prepared.
    int takeChain();
    // A Model D slot for a voice instance: one that is not live, else an orphan that has rung out, else the oldest orphan (cut), else the
    // oldest slot; live and held afterwards, its synth reset. -1 before the slots are prepared.
    int takeMono(Engine::Layer layer);
};

// Control thread (allocates): the synth voices' noise at `sampleRate`, synth.js 60: noiseBuffer(ctx, createRng(1).fork('noise'), 1), one
// second, mono. Engine::prepare and the tests make Tones::noise with it.
std::vector<float> synthNoise(double sampleRate);

} // namespace btg::detail
