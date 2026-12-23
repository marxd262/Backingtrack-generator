#pragma once

// The signal the amps are measured with, and the makeup of the amp presets measured with it (docs/superpowers/specs/2026-12-23-schrille-amps-design.md).
// Control thread and tools only.

#include "sound_data.h"

#include <utility>
#include <vector>

namespace btg::detail {

inline constexpr double AMP_PROBE_DB = -18.0; // its RMS, dBFS
inline constexpr double AMP_LOUD_DB = -24.0;  // the loudest sampled guitars there (the lead, the muted one)
inline constexpr double AMP_VOICE_DB = -28.0; // a guitar's usual level at its amp in the app (sound.json amps.level names each voice's)

// Two seconds of plucked chords, their harmonics up to 10 kHz as our dry guitar has them: an amp's distortion and its highs show on it as they do in a
// song. The same at every call. `bass`: the plucked single notes the basses' amps are measured with (NamRun::make), as they were before 2026-12-23.
std::vector<float> ampProbe(double rate, bool bass = false);

// A guitar preset's makeup, as sound.json holds it (level, gainLevels): dB to add so that it is as loud (K-weighted) as the dry signal, first at the probe's
// level and the preset's own gain, then what to add to that with so many dB more or less into the amp (a quieter voice and a turned gain alike)
std::pair<double, std::vector<std::pair<double, double>>> ampPresetMakeup(const AmpEntry& amp);
// The makeup of a voice that reaches its preset at voiceDb (RMS, dBFS), the gain turned by gainDb
double ampMakeupDb(const AmpEntry& amp, double voiceDb, double gainDb);

} // namespace btg::detail
