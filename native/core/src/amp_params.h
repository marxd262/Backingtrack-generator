#pragma once

// The numbers of an amp preset (amp_model.h), apart from the code that plays them: sound_data.h reads them from sound.json.

#include <string>
#include <vector>

namespace btg::detail {

struct AmpFilter {
    std::string type; // "hp", "lp" (q), "peak" (gain, q), "lowshelf", "highshelf" (gain; slope 1)
    double hz = 1000.0, gain = 0.0, q = 0.707;
};
struct AmpParams {
    std::vector<AmpFilter> pre, post;
    double drive = 0.0; // dB into the saturation
    double bias = 0.0;  // offset of the curve's rest point (asymmetry, even harmonics)
    double knee = 2.0;  // hardness: y = x / (1 + |x|^knee)^(1/knee), 2 soft, 8 nearly hard clipping
    double out = 0.0;   // dB after the box
    // the sag before the saturation: a level follower without look-ahead (an attack lets a pick's attack through, as a power amp's supply
    // gives way only after it), reducing the level above `sagThreshold` (dBFS) by the ratio `sagRatio` (1: off)
    double sagThreshold = 0.0, sagRatio = 1.0, sagAttack = 0.01, sagRelease = 0.1; // dB, 1, s, s
};

} // namespace btg::detail
