#pragma once

// The numbers of the web app's voices: native/core/data/sound.json, embedded by CMake; the file is the source now. It was written at
// the tag web-final by native/tools/export-events.mjs --data from src/audio (tunables.js, pack-id.js, sample-hits.js, synth.js). Control thread only.

#include "amp_params.h"

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace btg::detail {

struct Spec { double min = 0.0, max = 0.0, value = 0.0; };
// An amp preset of sound.json `amps` (amp_model.h): its id, guitar or bass, the gain it starts with (dB on its fit), the level that puts it
// beside the dry signal (dB; a guitar's as loud, K-weighted: amp_probe.h ampPresetMakeup), and the level to add at a gain moved from that start (dB at dB,
// linear between; it keeps a turned gain, and a voice quieter or louder than the probe, as loud)
struct AmpEntry {
    std::string id, kind;
    double gain = 0.0, level = 0.0;
    std::vector<std::pair<double, double>> gainLevels;
    AmpParams params;
};
double ampGainLevel(const AmpEntry& amp, double offsetDb); // gainLevels at offsetDb, held at the ends; 0 without a table
struct SoundData {
    std::map<std::string, std::map<std::string, Spec>> tunables; // "bass/sample/finger", "mix/pan", ... -> name -> spec
    std::map<std::string, std::string> packs;                     // every sample voice "layer/sample/variant" -> pack id
    std::map<std::string, std::map<std::string, int>> hitKeys;    // "drums", "percussion", "drums/sample/rimshot" -> hit name -> key
    std::map<std::string, double> trim;                           // layerAudio: layer -> trim
    std::set<std::string> roomLayers;                             // layerAudio: the layers with room: true (their sum goes into the reverb)
    std::set<std::string> echoLayers;                             // layerAudio: the layers with echo: true (chords, pad, lead: their trim output feeds the echo)
    std::map<std::string, double> kitPan;                        // synth.js KIT_PAN: hit name -> place in the kit (a hit not named stays in the middle)
    std::map<std::string, std::map<std::string, std::set<std::string>>> uses; // core/voices.js: layer -> voice id -> the timbre knobs it uses
    std::vector<AmpEntry> amps;                                    // the amp presets, in their order (the tuning's amp/<layer> preset is the place here)
    std::map<std::string, std::set<std::string>> ampVoices;       // layer -> the voice keys an amp plays on ("chords/sample/funk", ...)
    std::map<std::string, double> ampInput;                       // voice key -> dB into its amp, to the level the presets were fitted on (native/tools/amp-levels.mjs)
    std::map<std::string, double> ampLevel;                       // voice key (no bass) -> RMS (dBFS) at which it reaches its amp while it plays (the same tool)
    std::vector<std::string> namTags;                             // the NAM profiles' sound tags, in the order the page shows them (docs/superpowers/specs/2026-12-18-nam-manager-v2-design.md)
    std::set<std::string> namBassTags;                            // those of them that are a bass's
    std::map<std::string, std::string> presetTags;                // an amp preset -> the sound tag a style that chooses it looks for
    std::string namRecommended;                                   // the recommended amps of TONE3000, as JSON text (tables() NAM_RECOMMENDED)
    std::string synth;                                            // the Model D synth: { values, presets }, as JSON text (synth_values.cpp synthData)
    std::string namProbes;                                        // the sound samples, as JSON text: id -> { kinds, guitar?, bass? } (session.cpp namProbes)
};
const SoundData& soundData(); // parsed on first use
// synth.js 231, ownChorus: whether the voice `key` ("chords/synth/classic") of `layer` makes the chorus itself (its id's uses name
// "<layer>.chorus"), so that the layer's chain leaves it out. A key of another layer or an id the registry does not have: false.
bool ownsChorus(const std::string& layer, const std::string& key);
using Tuning = std::map<std::string, std::map<std::string, double>>;
// Overrides as the web app's setTuning takes them; only finite numbers inside objects count, anything else is left out. Never throws.
Tuning parseTuning(const std::string& json);
// tunables.js, tunedValue: the default of `name` for the voice `key`, overridden by tuning[key][name], clamped to [min, max];
// NaN when the voice has no such value (also when only the override names it).
double tunedValue(const std::string& key, const std::string& name, const Tuning& tuning);

} // namespace btg::detail
