#pragma once

// The old cassette and the old record on the sum (docs/superpowers/specs/2026-12-28-lofi-design.md): the knobs master.tape and master.crackle.
// One knob of the tape moves three things: the pitch wobbles, the highs get rounder, loud places are squeezed softly. No allocation, no lock once prepared.

#include "mod_fx.h"
#include "sampler.h"
#include "sound_model.h"

#include <cstdint>

namespace btg::detail {

struct TapeParams { double tape = 0, crackle = 0; bool operator==(const TapeParams&) const = default; }; // the knobs, 0 to 1
TapeParams tapeParams(const MasterTimbre&);

class Tape {
public:
    void prepare(double sampleRate); // allocates: the two delays; then the knobs' first values hold at once
    void clear();                    // the sound that is still in it is gone: the sum has gone quiet
    // A new play: wobble and crackle begin as they always do, so that an export sounds as the song played from its start. What the wobble lags behind by then
    // is made up within 50 ms: a jump would click in a tail that still rings.
    void start();
    // In place. `sounding`: the song plays; the crackle comes and goes with it within 20 ms. With both knobs at 0 it touches nothing.
    void process(float* left, float* right, int count, const TapeParams& target, bool sounding);

private:
    double wobble(int64_t frame) const; // the delay in seconds with the knob at 1, never below 0
    void nextPop();
    float noise(); // -1 to 1
    void addCrackle(float* left, float* right, int count, double knob, bool sounding);

    double sr_ = 48000.0;
    bool fresh_ = true;
    double tape_ = 0, crackle_ = 0; // the knobs where they are now
    ModDelay delay_[2];
    Biquad low_[2];
    double lowSet_ = -1; // the knob the lowpass is set for
    int64_t frame_ = 0;  // since the start: the clock of the wobble
    double from_ = 0, to_ = 0; // the wobble at the ends of the clock's current GRID frames
    double lag_ = 0, lagStep_ = 0, applied_ = 0; // seconds: what a start has left over, how fast it goes, the delay of the last frame
    uint32_t seed_ = 1;
    double fade_ = 0;    // of the crackle: 0 to 1
    double hiss_[2] = {};
    int64_t untilPop_ = 0;
    double pop_ = 0, popFall_ = 0, popSide_[2] = {};
};

} // namespace btg::detail
