// Offline render of a track with the engine of the core, no JUCE:
//   btg_render <track.json> <folder with the sample packs> <out.wav> [sample rate, default 48000] [--dry] [--sound <timbre.json>] [--tuning <file.json>] [--tail <seconds>] [--nam <folder>]
// The track is JSON as btg::normalizeTrack() writes it (native/core/include/btg/track.h; native/core/tests/track-funk.json is one). Plays the song once,
// then `tail` seconds (default 0.2) in which the tones and the sends ring out; the file holds exactly the song's frames plus the tail's.
// --sound: the timbre as resolveTrackTimbre(track) gives it (without the option: DEFAULT_TIMBRE), set before the track is built.
// --sound-of-track: the same, resolved by the core itself from the track's tags, variety, seed and timbre (what native/tools/sound-compare.mjs uses).
// --tuning: fine values as Engine::setTuning takes them ({"bass/sample/finger":{"level":2}}), set before the track is built (before the timbre).
// --nam: a folder of .nam files, each given to the engine under its id (namModelId of its text), so that the tuning's amp/<layer> {"nam": id} plays it.
// --amp-input: prints what reached each layer's amp over the render (Engine::takeAmpInput, asked every 0.1 s) as a line "amp input: {...}": peak and
// rms over all, and `playing`, the rms of the stretches no more than 10 dB below that (the voice while it plays, its rests left out).
// --dry: no limiter (no glue compressor either). The file is always a 32-bit float WAV, so that nothing clips; for native/tools/sound-compare.mjs.
#include "btg/engine.h"
#include "btg/pack.h"
#include "../src/nam_amp.h"
#include "../src/timbre.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <map>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    bool dry = false, soundOfTrack = false, honorLayers = false;
    double tail = 0.2;
    std::string tuningFile, soundFile, namFolder;
    bool ampInput = false;
    std::vector<char*> args;
    for (int i = 0; i < argc; ++i) {
        if (std::string(argv[i]) == "--dry") dry = true;
        else if (std::string(argv[i]) == "--sound-of-track") soundOfTrack = true;
        else if (std::string(argv[i]) == "--layers") honorLayers = true;
        else if (std::string(argv[i]) == "--tuning" && i + 1 < argc) tuningFile = argv[++i];
        else if (std::string(argv[i]) == "--sound" && i + 1 < argc) soundFile = argv[++i];
        else if (std::string(argv[i]) == "--tail" && i + 1 < argc) tail = std::atof(argv[++i]);
        else if (std::string(argv[i]) == "--nam" && i + 1 < argc) namFolder = argv[++i];
        else if (std::string(argv[i]) == "--amp-input") ampInput = true;
        else if (std::string(argv[i]).rfind("--", 0) == 0) { std::printf("unknown option %s\n", argv[i]); return 2; }
        else args.push_back(argv[i]);
    }
    argc = static_cast<int>(args.size());
    argv = args.data();
    if (argc < 4) { std::printf("usage: btg_render <track.json> <packs folder> <out.wav> [sample rate] [--dry] [--sound <timbre.json> | --sound-of-track] [--tuning <file.json>] [--tail <seconds>] [--layers]\n"); return 2; }
    const double rate = argc > 4 ? std::atof(argv[4]) : 48000.0;
    try {
        std::ifstream file(argv[1], std::ios::binary);
        if (!file) throw std::runtime_error(std::string("cannot open ") + argv[1]);
        const std::string track((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

        btg::Engine engine;
        // loadPackFiles reads its folder as UTF-8, where Windows passes argv in its code page: the path converts it
        const std::u8string given = std::filesystem::path(argv[2]).u8string();
        const std::string folder(given.begin(), given.end());
        engine.setPackSource([folder](const std::string& id) { return btg::loadPackFiles(folder, id); });
        if (!tuningFile.empty()) {
            std::ifstream tuning(tuningFile, std::ios::binary);
            if (!tuning) throw std::runtime_error("cannot open " + tuningFile);
            engine.setTuning(std::string((std::istreambuf_iterator<char>(tuning)), std::istreambuf_iterator<char>()));
        }
        if (soundOfTrack) engine.setSound(btg::detail::resolveTrackTimbre(btg::detail::Json::parse(track)).dump());
        else if (!soundFile.empty()) {
            std::ifstream sound(soundFile, std::ios::binary);
            if (!sound) throw std::runtime_error("cannot open " + soundFile);
            engine.setSound(std::string((std::istreambuf_iterator<char>(sound)), std::istreambuf_iterator<char>()));
        }
        engine.setTrack(track);
        if (honorLayers) { // the layers the track switches off stay silent, as the app mutes them (the session's state().track.layers)
            const btg::detail::Json given = btg::detail::Json::parse(track);
            const char* const ids[] = { "drums", "bass", "chords", "pad", "lead", "percussion" }; // order of btg::Engine::Layer
            for (int l = 0; l < btg::Engine::layerCount; ++l)
                if (given.contains("layers") && given.at("layers").value(ids[l], true) == false) engine.setMuted(static_cast<btg::Engine::Layer>(l), true);
        }
        std::printf("voices: %s\n", engine.voiceStatus().c_str());
        engine.setLimiter(!dry);
        engine.prepare(rate);
        if (!namFolder.empty())
            for (const auto& entry : std::filesystem::directory_iterator(namFolder)) {
                if (entry.path().extension() != ".nam") continue;
                std::ifstream nam(entry.path(), std::ios::binary);
                const std::string text((std::istreambuf_iterator<char>(nam)), std::istreambuf_iterator<char>());
                const bool taken = engine.setNamModel(btg::detail::namModelId(text), text);
                std::printf("nam %s: %llu%s\n", entry.path().filename().string().c_str(), static_cast<unsigned long long>(btg::detail::namModelId(text)), taken ? "" : " (not a model)");
            }
        btg::Transport transport;
        transport.play(0.0, engine.bpm());

        const int block = 480;
        const long long songFrames = static_cast<long long>(engine.lengthBeats() * 60 / engine.bpm() * rate);
        std::vector<float> left(block), right(block);
        std::vector<float> samples;
        double peak = 0.0, squares = 0.0;
        struct Heard { double peak = 0.0; std::vector<double> squares; };
        std::map<std::string, Heard> amps; // layer -> what reached its amp, per 0.1 s
        int blocks = 0;
        // As the web renderer did (native/tools/web-render.mjs, at the tag web-final): the song once (the last block ends on its end, so nothing of the next lap starts),
        // then that render's tail with the clock standing at the end (playing, no advance, so no event), in which the tones ring out.
        btg::Transport::Block position;
        const long long total = songFrames + static_cast<long long>(tail * rate);
        for (long long done = 0; done < total; done += position.frames) {
            if (done < songFrames) position = transport.advance(static_cast<int>(std::min<long long>(block, songFrames - done)), rate);
            else // exactly where the last block ended (lengthBeats may lie up to a frame on: a jump); the same start, another count would be a new one
                position = { true, position.beats + position.frames * position.beatsPerFrame, 0.0, static_cast<int>(std::min<long long>(block, total - done)), position.starts };
            engine.render(left.data(), right.data(), position.frames, position);
            for (int i = 0; i < position.frames; ++i) {
                for (const float x : { left[i], right[i] }) {
                    peak = std::max(peak, static_cast<double>(std::fabs(x)));
                    squares += static_cast<double>(x) * x;
                    samples.push_back(x);
                }
            }
            if (ampInput && ++blocks % 10 == 0) {
                const nlohmann::json reached = nlohmann::json::parse(engine.takeAmpInput());
                for (const auto& [layer, heard] : reached.items()) {
                    amps[layer].peak = std::max(amps[layer].peak, heard.at("peak").get<double>());
                    amps[layer].squares.push_back(heard.at("rms").get<double>() * heard.at("rms").get<double>());
                }
            }
        }

        // 32-bit float always: the core does not clamp, and what the chain makes is what gets measured
        const uint32_t bytes = static_cast<uint32_t>(samples.size() * 4), hz = static_cast<uint32_t>(rate);
        std::ofstream out(argv[3], std::ios::binary);
        const auto u32 = [&](uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); }; // little endian hosts only
        const auto u16 = [&](uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };
        out.write("RIFF", 4); u32(36 + bytes); out.write("WAVEfmt ", 8); u32(16); u16(3); u16(2); u32(hz); u32(hz * 8); u16(8); u16(32);
        out.write("data", 4); u32(bytes);
        out.write(reinterpret_cast<const char*>(samples.data()), bytes);
        if (!out) throw std::runtime_error(std::string("cannot write ") + argv[3]);

        const double rms = std::sqrt(squares / static_cast<double>(samples.size()));
        const size_t frames = samples.size() / 2;
        std::printf("%zu frames, %.4f s, peak %.3f, rms %.4f (%.1f dBFS)\n", frames, static_cast<double>(frames) / rate, peak, rms, 20 * std::log10(std::max(rms, 1e-9)));
        if (ampInput) {
            nlohmann::ordered_json out = nlohmann::ordered_json::object();
            for (const auto& [layer, heard] : amps) {
                const auto meanAbove = [&](double floor) {
                    double sum = 0;
                    int n = 0;
                    for (const double s : heard.squares) if (s > floor) { sum += s; ++n; }
                    return n > 0 ? sum / n : 0.0;
                };
                double all = 0;
                for (const double s : heard.squares) all += s;
                all /= static_cast<double>(heard.squares.size());
                out[layer] = { { "peak", heard.peak }, { "rms", std::sqrt(all) }, { "playing", std::sqrt(meanAbove(all / 10)) } };
            }
            std::printf("amp input: %s\n", out.dump().c_str());
        }
        return rms > 0.001 ? 0 : 1; // a silent render is a failure
    } catch (const std::exception& error) {
        std::printf("error: %s\n", error.what());
        return 1;
    }
}
