// Basic Pitch in C++, after its Python original 0.4.0 (Spotify AB, Apache-2.0; basic_pitch/inference.py and
// basic_pitch/note_creation.py) with its defaults: the track at 22050 Hz in windows of 43844 samples that overlap by
// 30 frames, the model's note and onset activations (86 frames a second, 88 pitches from A0), then its polyphonic
// note decoding with inferred onsets and the "melodia trick". Pitch bends are left out: the analysis needs pitches only.
#include "btg/note_model.h"

#include "resample.h"

#include <onnxruntime_cxx_api.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>

namespace btg {
namespace {

const int HOP = 256, WINDOW = 43844, OVERLAP_FRAMES = 30, OVERLAP = OVERLAP_FRAMES * HOP, STEP = WINDOW - OVERLAP;
const int WINDOW_FRAMES = 172, PITCHES = 88, LOWEST = 21, MIN_LENGTH = 11, ENERGY_TOLERANCE = 11;
const double ONSET_THRESHOLD = 0.5, FRAME_THRESHOLD = 0.3;

using Matrix = std::vector<double>; // rows = frames, PITCHES values each

// The time of a frame as the reference gives it: frames of 256 samples, less what each whole window of 172 frames is
// shorter than 172 frames, and its "magic" 1.8 ms.
double timeOf(int frame) {
    const double offset = static_cast<double>(HOP) / detail::MODEL_RATE * (WINDOW_FRAMES - static_cast<double>(WINDOW) / HOP) + 0.0018;
    return static_cast<double>(frame) * HOP / detail::MODEL_RATE - offset * std::floor(static_cast<double>(frame) / WINDOW_FRAMES);
}

// Onsets also where a pitch's activation grows a lot within one and two frames (get_infered_onsets, n_diff 2).
void inferOnsets(Matrix& onsets, const Matrix& frames, int count) {
    Matrix grown(frames.size(), 0.0);
    double most = 0.0, top = 0.0;
    for (int t = 2; t < count; ++t)
        for (int p = 0; p < PITCHES; ++p) {
            const size_t at = static_cast<size_t>(t) * PITCHES + p;
            const double one = frames[at] - frames[at - PITCHES], two = frames[at] - frames[at - 2 * PITCHES];
            grown[at] = std::max(0.0, std::min(one, two));
            most = std::max(most, grown[at]);
        }
    for (const double v : onsets) top = std::max(top, v);
    if (most <= 0) return;
    for (size_t i = 0; i < onsets.size(); ++i) onsets[i] = std::max(onsets[i], top * grown[i] / most);
}

// output_to_notes_polyphonic: notes from the onsets, latest first, each running while its activation stays above the
// frame threshold (allowing ENERGY_TOLERANCE frames below it); then the strongest remaining activation grows into a
// note both ways, until nothing above the threshold is left.
std::vector<Note> decode(const Matrix& frames, Matrix onsets, int count) {
    inferOnsets(onsets, frames, count);
    Matrix left = frames;
    std::vector<Note> notes;
    const auto at = [](int t, int p) { return static_cast<size_t>(t) * PITCHES + static_cast<size_t>(p); };
    const auto clear = [&](int t, int p) { // the pitch and its neighbours at one frame
        left[at(t, p)] = 0;
        if (p + 1 < PITCHES) left[at(t, p + 1)] = 0;
        if (p > 0) left[at(t, p - 1)] = 0;
    };
    const auto add = [&](int from, int to, int p) {
        double sum = 0.0;
        for (int t = from; t < to; ++t) sum += frames[at(t, p)];
        notes.push_back({ timeOf(from), timeOf(to), p + LOWEST, static_cast<float>(sum / (to - from)) });
    };
    for (int t = count - 2; t >= 1; --t) { // strict maxima in time (argrelmax leaves out the first and last frame)
        for (int p = PITCHES - 1; p >= 0; --p) {
            const double o = onsets[at(t, p)];
            if (!(o >= ONSET_THRESHOLD && o > onsets[at(t - 1, p)] && o > onsets[at(t + 1, p)])) continue;
            int i = t + 1, below = 0;
            for (; i < count - 1 && below < ENERGY_TOLERANCE; ++i) below = left[at(i, p)] < FRAME_THRESHOLD ? below + 1 : 0;
            i -= below;
            if (i - t <= MIN_LENGTH) continue;
            for (int k = t; k < i; ++k) clear(k, p);
            add(t, i, p);
        }
    }
    // the melodia trick; the largest value of each frame is kept, so finding the strongest one left need not read all
    std::vector<double> rowTop(static_cast<size_t>(count));
    const auto measure = [&](int from, int to) {
        for (int t = std::max(0, from); t <= std::min(count - 1, to); ++t)
            rowTop[static_cast<size_t>(t)] = *std::max_element(left.begin() + static_cast<ptrdiff_t>(at(t, 0)), left.begin() + static_cast<ptrdiff_t>(at(t, 0) + PITCHES));
    };
    measure(0, count - 1);
    for (;;) {
        // the first of equal ones in the order of the rows, as numpy's argmax over the whole matrix
        const int middle = static_cast<int>(std::max_element(rowTop.begin(), rowTop.end()) - rowTop.begin());
        if (rowTop[static_cast<size_t>(middle)] <= FRAME_THRESHOLD) break;
        const int p = static_cast<int>(std::find(left.begin() + static_cast<ptrdiff_t>(at(middle, 0)), left.end(), rowTop[static_cast<size_t>(middle)]) - (left.begin() + static_cast<ptrdiff_t>(at(middle, 0))));
        left[at(middle, p)] = 0;
        int i = middle + 1, below = 0;
        for (; i < count - 1 && below < ENERGY_TOLERANCE; ++i) {
            below = left[at(i, p)] < FRAME_THRESHOLD ? below + 1 : 0;
            clear(i, p);
        }
        const int end = i - 1 - below, last = i;
        i = middle - 1;
        below = 0;
        for (; i > 0 && below < ENERGY_TOLERANCE; --i) {
            below = left[at(i, p)] < FRAME_THRESHOLD ? below + 1 : 0;
            clear(i, p);
        }
        const int start = i + 1 + below;
        measure(i, last);
        if (end - start <= MIN_LENGTH) continue;
        add(start, end, p);
    }
    return notes;
}

} // namespace

std::vector<Note> findNotes(const float* mono, size_t frames, double sampleRate, const std::string& modelPath, const std::function<bool(double)>& progress, std::string* error) {
    try {
        const std::filesystem::path model(std::u8string(modelPath.begin(), modelPath.end()));
        if (!std::filesystem::exists(model)) {
            if (error) *error = "note model not found: " + modelPath;
            return {};
        }
        const std::vector<float> audio = detail::resample(mono, frames, sampleRate);
        if (audio.empty()) return {};
        std::vector<float> padded(OVERLAP / 2, 0.0f); // the reference's half overlap of silence in front
        padded.insert(padded.end(), audio.begin(), audio.end());

        Ort::Env env(ORT_LOGGING_LEVEL_ERROR, "btg");
        Ort::SessionOptions options;
        options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        Ort::Session session(env, model.c_str(), options);
        const Ort::MemoryInfo memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const char* const inputs[] = { "serving_default_input_2:0" };
        const char* const outputs[] = { "StatefulPartitionedCall:1", "StatefulPartitionedCall:2" }; // note, onset

        const size_t windows = (padded.size() + STEP - 1) / STEP;
        const int kept = WINDOW_FRAMES - OVERLAP_FRAMES; // half the overlap off each end of a window
        Matrix note, onset;
        note.reserve(windows * kept * PITCHES);
        onset.reserve(windows * kept * PITCHES);
        std::vector<float> piece(WINDOW);
        const std::array<int64_t, 3> shape { 1, WINDOW, 1 };
        for (size_t w = 0; w < windows; ++w) {
            const size_t from = w * STEP, length = std::min<size_t>(WINDOW, padded.size() - from);
            std::fill(std::copy(padded.begin() + static_cast<ptrdiff_t>(from), padded.begin() + static_cast<ptrdiff_t>(from + length), piece.begin()), piece.end(), 0.0f);
            Ort::Value input = Ort::Value::CreateTensor<float>(memory, piece.data(), piece.size(), shape.data(), shape.size());
            const std::vector<Ort::Value> found = session.Run(Ort::RunOptions { nullptr }, inputs, &input, 1, outputs, 2);
            const float* n = found[0].GetTensorData<float>();
            const float* o = found[1].GetTensorData<float>();
            note.insert(note.end(), n + OVERLAP_FRAMES / 2 * PITCHES, n + (WINDOW_FRAMES - OVERLAP_FRAMES / 2) * PITCHES);
            onset.insert(onset.end(), o + OVERLAP_FRAMES / 2 * PITCHES, o + (WINDOW_FRAMES - OVERLAP_FRAMES / 2) * PITCHES);
            if (progress && !progress(static_cast<double>(w + 1) / static_cast<double>(windows))) return {};
        }
        // trimmed to the track as the reference does it, with its whole 86 frames a second
        const int count = std::min(static_cast<int>(note.size() / PITCHES), static_cast<int>(static_cast<double>(audio.size()) * (detail::MODEL_RATE / HOP) / detail::MODEL_RATE));
        if (count < 3) return {};
        note.resize(static_cast<size_t>(count) * PITCHES);
        onset.resize(static_cast<size_t>(count) * PITCHES);
        return decode(note, std::move(onset), count);
    } catch (const std::exception& failure) {
        if (error) *error = failure.what();
        return {};
    }
}

} // namespace btg
