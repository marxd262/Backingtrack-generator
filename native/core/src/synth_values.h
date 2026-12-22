#pragma once

// The front of the Model D synth as the session and the player see it (sound.json synth; docs/superpowers/plans/2026-12-20-synth-model-d.md,
// Task 2): the session keeps the front's values (knobs, choices as names, switches as booleans), the player gets them as numbers only
// (parseTuning keeps nothing else), and modelDParams turns those numbers into the synth block's units.

#include "modeld.h"
#include "track_internal.h"

#include <map>
#include <optional>
#include <string>

namespace btg::detail {

const Json& synthData();                          // sound.json synth: { values, presets }
Json synthTuningValues(const Json& values);       // every key of synth.values as a number: a choice as its index, a switch as 0/1, clamped
ModelDParams modelDParams(const std::map<std::string, double>& tuned); // missing keys take their default; never throws
bool validSynthValue(const std::string& key, const Json& value); // a value the front can hold: within the range (whole for `int`), one of the choices, a boolean switch
const Json* factorySynthPreset(const std::string& id);    // sound.json synth.presets by id, nullptr if none
const Json& firstSynthPreset(const std::string& kind);    // the first factory preset of a kind ("bass", "lead")
bool validSynthValues(const Json& values);                 // an object of every key, each valid
// values of another front (a key missing: an earlier version; a key unknown: a later one): every key of this front, a valid value kept, else its
// default; unknown keys dropped. Not an object: null.
Json normalizeSynthValues(const Json& values);
// state.synths as a profile or a session may carry it: { bass|lead: { values, preset: { id, source, name }, auto?, hand?, before? } }
bool validSynths(const Json& synths);
std::optional<Json> normalizedSynths(const Json& synths); // the same shape checks, its values normalized; nullopt if the shape is wrong

} // namespace btg::detail
