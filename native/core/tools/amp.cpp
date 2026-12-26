// An amp preset (src/amp_model.h) on a raw file, for native/tools/amp-fit.mjs:
//   btg_amp <params.json> <in.f32> <out.f32> <rate>
//   btg_amp --makeup      prints what sound.json must hold for each of its guitar presets (amp_probe.h): {"clean":{"level":..,"gainLevels":[[dB,dB],..]},..}
// in and out: mono, 32-bit float, little endian. params.json: one preset { pre, post, drive, bias, knee, out, sag…, and the knobs gain and tone in
// dB (0: as fitted) } or a list of them; for a list
// the outputs follow one another in out.f32 (each as long as the input). The model's latency is taken out: output frame i belongs to input frame i.
#include "../src/amp_model.h"
#include "../src/amp_probe.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
btg::detail::AmpParams paramsOf(const nlohmann::json& j) {
    btg::detail::AmpParams p;
    const auto filters = [](const nlohmann::json& list) {
        std::vector<btg::detail::AmpFilter> out;
        for (const auto& f : list) out.push_back({ f.at("type").get<std::string>(), f.at("hz").get<double>(), f.value("gain", 0.0), f.value("q", 0.707) });
        return out;
    };
    p.pre = filters(j.value("pre", nlohmann::json::array()));
    p.post = filters(j.value("post", nlohmann::json::array()));
    p.drive = j.value("drive", 0.0);
    p.bias = j.value("bias", 0.0);
    p.knee = j.value("knee", 2.0);
    p.out = j.value("out", 0.0);
    p.sagThreshold = j.value("sagThreshold", 0.0);
    p.sagRatio = j.value("sagRatio", 1.0);
    p.sagAttack = j.value("sagAttack", 0.01);
    p.sagRelease = j.value("sagRelease", 0.1);
    return p;
}
} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--makeup") {
        nlohmann::ordered_json all;
        const auto rounded = [](double dB) { return std::round(dB * 100) / 100; };
        for (const btg::detail::AmpEntry& amp : btg::detail::soundData().amps) {
            if (amp.kind == "bass") continue;
            const auto [level, more] = btg::detail::ampPresetMakeup(amp);
            nlohmann::ordered_json table = nlohmann::ordered_json::array();
            for (const auto& [gain, dB] : more) table.push_back({ gain, rounded(dB) });
            all[amp.id] = { { "level", rounded(level) }, { "gainLevels", table } };
        }
        std::printf("%s\n", all.dump().c_str());
        return 0;
    }
    if (argc != 5) { std::printf("usage: btg_amp <params.json> <in.f32> <out.f32> <rate>\n"); return 2; }
    try {
        std::ifstream pf(argv[1]);
        if (!pf) throw std::runtime_error(std::string("cannot read ") + argv[1]);
        const nlohmann::json j = nlohmann::json::parse(pf);
        std::ifstream in(argv[2], std::ios::binary);
        if (!in) throw std::runtime_error(std::string("cannot read ") + argv[2]);
        const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const size_t n = bytes.size() / 4;
        std::vector<float> x(n);
        std::copy(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(n * 4), reinterpret_cast<char*>(x.data())); // little endian hosts only
        const double rate = std::atof(argv[4]);
        std::ofstream out(argv[3], std::ios::binary);
        const auto run = [&](const nlohmann::json& one) {
            const btg::detail::AmpPreset preset = btg::detail::makeAmpPreset(paramsOf(one), rate);
            btg::detail::AmpRun amp;
            amp.set(&preset, one.value("gain", 0.0), btg::detail::AmpEq { 0.0, 0.0, one.value("tone", 0.0) }, rate);
            const int lat = btg::detail::AmpRun::latency();
            std::vector<float> y(n);
            for (size_t i = 0; i < n + static_cast<size_t>(lat); ++i) {
                const float v = amp.process(i < n ? x[i] : 0.0f);
                if (i >= static_cast<size_t>(lat)) y[i - static_cast<size_t>(lat)] = v;
            }
            out.write(reinterpret_cast<const char*>(y.data()), static_cast<std::streamsize>(n * 4));
        };
        if (j.is_array()) for (const auto& one : j) run(one);
        else run(j);
        if (!out) throw std::runtime_error(std::string("cannot write ") + argv[3]);
    } catch (const std::exception& e) {
        std::printf("btg_amp: %s\n", e.what());
        return 1;
    }
    return 0;
}
