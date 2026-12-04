#pragma once

#include "btg/analysis.h"

#include <functional>
#include <string>
#include <vector>

namespace btg {

// The notes of a track from the Basic Pitch model (Bittner et al., ICASSP 2022; Spotify, code and weights Apache-2.0),
// run through ONNX Runtime and decoded as its Python original 0.4.0 does with its defaults. `modelPath` (UTF-8) is the
// ONNX file that native/tools/get-models.mjs downloads. Returns no notes when the model is missing or fails (the reason
// in `error`) or when `progress` returns false.
std::vector<Note> findNotes(const float* mono, size_t frames, double sampleRate, const std::string& modelPath,
                            const std::function<bool(double)>& progress = {}, std::string* error = nullptr);

} // namespace btg
