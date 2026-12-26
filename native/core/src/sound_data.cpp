#include "sound_data.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

extern const unsigned char btg_sound_json[]; // native/core/data/sound.json, embedded by CMake
extern const unsigned int btg_sound_json_size;

namespace btg::detail {

using json = nlohmann::json;

const SoundData& soundData() {
    static const SoundData data = [] {
        // a bad embedded file throws: that is a build error, not a user error
        const json j = json::parse(btg_sound_json, btg_sound_json + btg_sound_json_size);
        SoundData out;
        for (const auto& [key, specs] : j.at("tunables").items())
            for (const auto& [name, s] : specs.items()) out.tunables[key][name] = { s.at("min").get<double>(), s.at("max").get<double>(), s.at("value").get<double>() };
        out.packs = j.at("packs").get<std::map<std::string, std::string>>();
        out.hitKeys = j.at("hitKeys").get<std::map<std::string, std::map<std::string, int>>>();
        for (const auto& [layer, audio] : j.at("layerAudio").items()) {
            out.trim[layer] = audio.at("trim").get<double>();
            if (audio.value("room", false)) out.roomLayers.insert(layer);
            if (audio.value("echo", false)) out.echoLayers.insert(layer);
        }
        out.kitPan = j.at("kitPan").get<std::map<std::string, double>>();
        out.uses = j.at("uses").get<std::map<std::string, std::map<std::string, std::set<std::string>>>>();
        out.synth = j.value("synth", json::object()).dump();
        if (const auto amps = j.find("amps"); amps != j.end()) {
            const auto filters = [](const json& list) {
                std::vector<AmpFilter> f;
                for (const json& x : list) f.push_back({ x.at("type").get<std::string>(), x.at("hz").get<double>(), x.value("gain", 0.0), x.value("q", 0.707) });
                return f;
            };
            for (const json& a : amps->at("presets")) {
                AmpEntry e;
                e.id = a.at("id").get<std::string>();
                e.kind = a.at("kind").get<std::string>();
                e.gain = a.value("gain", 0.0);
                e.level = a.value("level", 0.0);
                for (const json& p : a.value("gainLevels", json::array())) e.gainLevels.emplace_back(p.at(0).get<double>(), p.at(1).get<double>());
                const json& p = a.at("params");
                e.params.pre = filters(p.value("pre", json::array()));
                e.params.post = filters(p.value("post", json::array()));
                e.params.drive = p.value("drive", 0.0);
                e.params.bias = p.value("bias", 0.0);
                e.params.knee = p.value("knee", 2.0);
                e.params.out = p.value("out", 0.0);
                e.params.sagThreshold = p.value("sagThreshold", 0.0);
                e.params.sagRatio = p.value("sagRatio", 1.0);
                e.params.sagAttack = p.value("sagAttack", 0.01);
                e.params.sagRelease = p.value("sagRelease", 0.1);
                out.amps.push_back(std::move(e));
            }
            out.ampVoices = amps->at("voices").get<std::map<std::string, std::set<std::string>>>();
            if (amps->contains("input")) out.ampInput = amps->at("input").get<std::map<std::string, double>>();
            out.ampLevel = amps->value("level", std::map<std::string, double>());
            out.namTags = amps->value("tags", std::vector<std::string>());
            out.namBassTags = amps->value("bassTags", std::set<std::string>());
            out.presetTags = amps->value("presetTags", std::map<std::string, std::string>());
            out.namProbes = amps->value("probes", json::object()).dump();
            out.namRecommended = amps->value("recommended", json::array()).dump();
        }
        return out;
    }();
    return data;
}

double ampGainLevel(const AmpEntry& amp, double offsetDb) {
    const auto& t = amp.gainLevels;
    if (t.empty()) return 0.0;
    if (offsetDb <= t.front().first) return t.front().second;
    if (offsetDb >= t.back().first) return t.back().second;
    for (size_t i = 1; i < t.size(); ++i)
        if (offsetDb <= t[i].first) return t[i - 1].second + (t[i].second - t[i - 1].second) * (offsetDb - t[i - 1].first) / (t[i].first - t[i - 1].first);
    return t.back().second;
}

bool ownsChorus(const std::string& layer, const std::string& key) {
    if (key.rfind(layer + "/", 0) != 0) return false;
    const std::string id = key.substr(layer.size() + 1, key.find('/', layer.size() + 1) - layer.size() - 1);
    const auto ids = soundData().uses.find(layer);
    if (ids == soundData().uses.end()) return false;
    const auto uses = ids->second.find(id);
    return uses != ids->second.end() && uses->second.count(layer + ".chorus") > 0;
}

Tuning parseTuning(const std::string& text) {
    const json j = json::parse(text, nullptr, false);
    Tuning out;
    if (!j.is_object()) return out;
    for (const auto& [key, values] : j.items()) {
        if (!values.is_object()) continue;
        for (const auto& [name, value] : values.items())
            if (value.is_number() && std::isfinite(value.get<double>())) out[key][name] = value.get<double>();
    }
    return out;
}

double tunedValue(const std::string& key, const std::string& name, const Tuning& tuning) {
    const auto& tunables = soundData().tunables;
    const auto voice = tunables.find(key);
    if (voice == tunables.end()) return std::numeric_limits<double>::quiet_NaN();
    const auto spec = voice->second.find(name);
    if (spec == voice->second.end()) return std::numeric_limits<double>::quiet_NaN();
    const Spec& s = spec->second;
    const auto over = tuning.find(key);
    if (over != tuning.end()) {
        const auto value = over->second.find(name);
        if (value != over->second.end()) return std::clamp(value->second, s.min, s.max);
    }
    return std::clamp(s.value, s.min, s.max);
}

} // namespace btg::detail
