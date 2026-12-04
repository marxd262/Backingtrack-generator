// The notes of the Basic Pitch model against those of its Python original (native/tools/notes-reference.py) on a test
// clip: 0.1-1.9 s A2 C#3 E3, 2.1-3.9 s D3 F#3 A3, 4.1-5.9 s G2, each tone with four harmonics.
//   btg_notes_tests <tests folder> <model.onnx>
#include "btg/decode.h"
#include "btg/note_model.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static std::vector<btg::Note> sorted(std::vector<btg::Note> notes) {
    std::sort(notes.begin(), notes.end(), [](const btg::Note& a, const btg::Note& b) { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
    return notes;
}

static std::vector<btg::Note> notesOf(const std::string& file, const std::string& model, std::string* error = nullptr) {
    const auto clip = btg::decodeFile(file);
    if (!clip) { std::printf("FAIL cannot read %s\n", file.c_str()); ++failures; return {}; }
    const std::vector<float> mono = btg::monoOf(*clip);
    return sorted(btg::findNotes(mono.data(), mono.size(), clip->rate, model, {}, error));
}

static std::set<int> strongPitches(const std::vector<btg::Note>& notes, double before) { // the played tones: amplitude 0.5 or more
    std::set<int> pitches;
    for (const btg::Note& n : notes) if (n.amplitude >= 0.5 && n.start < before) pitches.insert(n.pitch);
    return pitches;
}

int main(int argc, char** argv) {
    if (argc < 3) { std::printf("usage: btg_notes_tests <tests folder> <model.onnx>\n"); return 2; }
    const std::string dir = argv[1], model = argv[2];

    // same_as_reference: every note of the Python original, in the same place
    const std::vector<btg::Note> found = notesOf(dir + "/notes-chords.wav", model);
    std::vector<btg::Note> reference;
    for (const auto& n : nlohmann::json::parse(std::ifstream(dir + "/notes-chords.ref.json")))
        reference.push_back({ n["start"].get<double>(), n["end"].get<double>(), n["pitch"].get<int>(), n["amplitude"].get<float>() });
    reference = sorted(reference);
    CHECK(found.size() == reference.size());
    for (size_t i = 0; i < std::min(found.size(), reference.size()); ++i) {
        const btg::Note &a = found[i], &b = reference[i];
        if (a.pitch != b.pitch || std::fabs(a.start - b.start) > 0.012 || std::fabs(a.end - b.end) > 0.012 || std::fabs(a.amplitude - b.amplitude) > 0.02)
            std::printf("  note %zu: %.3f-%.3f %d %.3f, reference %.3f-%.3f %d %.3f\n", i, a.start, a.end, a.pitch, a.amplitude, b.start, b.end, b.pitch, b.amplitude);
        CHECK(a.pitch == b.pitch);
        CHECK(std::fabs(a.start - b.start) <= 0.012);
        CHECK(std::fabs(a.end - b.end) <= 0.012);
        CHECK(std::fabs(a.amplitude - b.amplitude) <= 0.02);
    }

    // chord_pitches: the first chord is A2 C#3 E3
    CHECK((strongPitches(found, 2.0) == std::set<int> { 45, 49, 52 }));

    // other_rate: the same clip at 44.1 kHz gives the same played tones in the same places
    const std::vector<btg::Note> other = notesOf(dir + "/notes-chords-44k.wav", model);
    CHECK(strongPitches(other, 10.0) == strongPitches(reference, 10.0));
    for (const btg::Note& n : other) {
        if (n.amplitude < 0.5) continue;
        const bool near = std::any_of(reference.begin(), reference.end(), [&](const btg::Note& r) {
            return r.pitch == n.pitch && std::fabs(r.start - n.start) <= 0.012 && std::fabs(r.end - n.end) <= 0.012; });
        CHECK(near);
    }

    // short_or_silent: nothing to find, no error
    {
        std::string error;
        const std::vector<float> silence(22050, 0.0f);
        CHECK(btg::findNotes(silence.data(), silence.size(), 22050, model, {}, &error).empty());
        std::vector<float> blip(11025);
        for (size_t i = 0; i < blip.size(); ++i) blip[i] = 0.3f * static_cast<float>(std::sin(2 * 3.14159265 * 220 * static_cast<double>(i) / 22050));
        CHECK(btg::findNotes(blip.data(), blip.size(), 22050, model, {}, &error).size() <= 1);
        CHECK(error.empty());
    }

    // missing_model: empty, with a reason
    {
        std::string error;
        const auto clip = btg::decodeFile(dir + "/notes-chords.wav");
        const std::vector<float> mono = btg::monoOf(*clip);
        CHECK(btg::findNotes(mono.data(), mono.size(), clip->rate, dir + "/no-such-model.onnx", {}, &error).empty());
        CHECK(!error.empty());

        // cancelled: the progress callback says stop
        int calls = 0;
        CHECK(btg::findNotes(mono.data(), mono.size(), clip->rate, model, [&](double) { ++calls; return false; }).empty());
        CHECK(calls >= 1);
    }

    std::printf(failures ? "%d failures\n" : "notes: all checks passed\n", failures);
    return failures ? 1 : 0;
}
