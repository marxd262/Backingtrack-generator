#pragma once

// The convolution of the engine's reverb and room, and their impulse responses as the web app makes them (src/audio/nodes.js noiseBuffer,
// synth.js 66 and 223) and as Chromium's ConvolverNode normalises them.

#include "generator_internal.h"

#include <string>
#include <vector>

namespace btg::detail {

// nodes.js noiseBuffer: `channels` channels of ceil(sampleRate * seconds) frames, channel after channel from `rng`:
// (rng.next() * 2 - 1) * exp((-decay * i) / sampleRate), rounded to float. Channel-major.
std::vector<std::vector<float>> noiseBuffer(Rng rng, double seconds, int channels, double decay, double sampleRate);
// Chromium reverb.cc, CalculateNormalizationScale: the factor a normalising ConvolverNode applies to its buffer (double arithmetic).
double normalizationScale(const std::vector<std::vector<float>>& response, double sampleRate);
// What synth.js gives its convolver, as the node holds it: noiseBuffer(Rng(1).fork(label), seconds, 2, decay) times its normalisation.
std::vector<std::vector<float>> normalizedNoise(const std::string& label, double seconds, double decay, double sampleRate);
// The engine's hall: the reverb's noise over `seconds`, at the level of the usual hall (2 s, decay 3: normalizedNoise("reverb", 2, 3) to the bit), so that a longer one is no
// louder at its start; `toneHz` > 0: two one-pole lowpasses take its highs.
std::vector<std::vector<float>> hallNoise(double seconds, double decay, double toneHz, double sampleRate);

// The Fourier transform of two real signals at once (one as the real, one as the imaginary part), in float, n a power of two from 4 on: Stockham's order,
// so that every loop runs over neighbouring values.
class PairFft {
public:
    explicit PairFft(int n);
    void forward(float* re, float* im);                         // in place
    void inverse(float* re, float* im) { forward(im, re); }     // times n

private:
    int n_;
    std::vector<float> wr_, wi_, tr_, ti_; // exp(-2 pi i k / n); room for one pass
};

// Two-channel convolution without latency (design section 5): left input with the left response, right with the right. Built on the
// control thread (allocates everything there); process() and reset() run on the audio thread and never allocate.
class Convolver {
public:
    static constexpr int BLOCK = 512, SMALL = 64;
    explicit Convolver(const std::vector<std::vector<float>>& response); // two channels of the same length
    void process(const float* inLeft, const float* inRight, float* outLeft, float* outRight, int count); // out = the convolution, any count
    void reset();          // silence
    int frames() const;     // taps per channel
    int partitions() const; // ceil((frames - BLOCK) / BLOCK), 0 when frames <= BLOCK

private:
    // The taps from `size` on in partitions of `size`: partition p holds taps (p + 1) * size .. (p + 2) * size - 1, so its block of delay is its offset and
    // nothing is late. Per channel the input of the last two blocks, the output for the current one, the spectra of the partitions (bins 0..size) and
    // the ring of the last input spectra.
    struct Stage {
        Stage(const std::vector<std::vector<float>>& response, int size, int end); // the taps size .. end - 1
        void block(); // a block of input is complete: the output for the next one
        void reset();
        int size, partitions, newest = 0;
        struct Channel { std::vector<float> input, tail, kernelRe, kernelIm, ringRe, ringIm, sumRe, sumIm; } channels[2];
        PairFft fft;
        std::vector<float> re, im;
    };
    int frames_ = 0, at_ = 0;
    std::vector<float> head_[2]; // the taps 0 .. SMALL - 1, played directly
    Stage small_, large_;        // SMALL .. BLOCK - 1, BLOCK .. the end
};

} // namespace btg::detail
