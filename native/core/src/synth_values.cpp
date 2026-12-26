// The front of the Model D synth (synth_values.h): sound.json synth.values names each value with its law, range and default, or its
// choices, or as a switch. The laws here turn the front's units into the synth block's.
#include "synth_values.h"

#include "sound_data.h"

#include <algorithm>
#include <cmath>

namespace btg::detail {

const Json& synthData() {
    static const Json data = [] {
        Json d = Json::parse(soundData().synth, nullptr, false);
        return d.is_object() && d.contains("values") ? d : Json::object({ { "values", Json::array() }, { "presets", Json::array() } });
    }();
    return data;
}

namespace {

// a spec's default as a number (its index for a choice, 0/1 for a switch)
double numberOf(const Json& spec, const Json& value) {
    if (const auto c = spec.find("choices"); c != spec.end()) {
        const auto pick = [&](const Json& v) { const auto at = std::find(c->begin(), c->end(), v); return at == c->end() ? -1.0 : static_cast<double>(at - c->begin()); };
        const double i = pick(value);
        return i >= 0 ? i : pick(spec.at("default"));
    }
    if (spec.contains("switch")) return (value.is_boolean() ? value.get<bool>() : spec.at("default").get<bool>()) ? 1.0 : 0.0;
    const double lo = spec.at("min").get<double>(), hi = spec.at("max").get<double>();
    const double v = value.is_number() && std::isfinite(value.get<double>()) ? value.get<double>() : spec.at("default").get<double>();
    return std::clamp(spec.value("law", "") == "int" ? std::round(v) : v, lo, hi);
}

} // namespace

Json synthTuningValues(const Json& values) {
    Json out = Json::object();
    for (const Json& spec : synthData().at("values")) {
        const std::string key = spec.at("key").get<std::string>();
        out[key] = numberOf(spec, values.is_object() && values.contains(key) ? values.at(key) : Json());
    }
    return out;
}

ModelDParams modelDParams(const std::map<std::string, double>& tuned) {
    // every key with its default, clamped like synthTuningValues; then the laws
    std::map<std::string, double> v;
    for (const Json& spec : synthData().at("values")) {
        const std::string key = spec.at("key").get<std::string>();
        const auto given = tuned.find(key);
        double x = numberOf(spec, Json());
        if (given != tuned.end() && std::isfinite(given->second)) {
            if (const auto c = spec.find("choices"); c != spec.end()) {
                const double i = std::round(given->second);
                if (i >= 0 && i < static_cast<double>(c->size())) x = i;
            } else if (spec.contains("switch")) x = given->second != 0.0 ? 1.0 : 0.0;
            else x = numberOf(spec, Json(given->second));
        }
        v[key] = x;
    }
    const auto on = [&](const char* k) { return v[k] != 0.0; };
    const auto level = [](double knob) { return (knob / 10.0) * (knob / 10.0); }; // the mixer's and the output's audio law
    static const int FOOT[] = { -1, 32, 16, 8, 4, 2 };
    static const ModelDWave W12[] = { ModelDWave::tri, ModelDWave::triSaw, ModelDWave::saw, ModelDWave::square, ModelDWave::wide, ModelDWave::narrow };
    static const ModelDWave W3[] = { ModelDWave::tri, ModelDWave::revSaw, ModelDWave::saw, ModelDWave::square, ModelDWave::wide, ModelDWave::narrow };
    const auto idx = [&](const char* k) { return static_cast<size_t>(v[k]); };
    ModelDParams p;
    p.tuneSemi = v["tune"];
    p.octave = static_cast<int>(v["octave"]);
    p.glideSec = 3.0 * (v["glide"] / 10.0) * (v["glide"] / 10.0);
    p.glideOn = on("glideOn");
    p.modMix = v["modMix"] / 10.0;
    p.modLeftFilterEg = idx("modLeft") == 1;
    p.modRightLfo = idx("modRight") == 1;
    p.lfoHz = 0.2 * std::pow(100.0, v["lfoRate"] / 10.0);
    p.lfoSquare = idx("lfoShape") == 1;
    p.modAmount = v["modAmount"] / 100.0;
    p.oscMod = on("oscMod");
    p.filterMod = on("filterMod");
    p.osc[0] = { FOOT[idx("osc1Range")], W12[idx("osc1Wave")], 0.0, level(v["mix1"]), on("mix1On") };
    p.osc[1] = { FOOT[idx("osc2Range")], W12[idx("osc2Wave")], v["osc2Freq"], level(v["mix2"]), on("mix2On") };
    p.osc[2] = { FOOT[idx("osc3Range")], W3[idx("osc3Wave")], v["osc3Freq"], level(v["mix3"]), on("mix3On") };
    p.osc3Kbd = on("osc3Kbd");
    p.noiseLevel = level(v["noise"]);
    p.noiseOn = on("noiseOn");
    p.noisePink = on("noisePink");
    p.drive = v["drive"] / 10.0;
    p.driveOn = on("driveOn");
    p.cutoffHz = 20.0 * std::pow(1000.0, (v["cutoff"] + 5.0) / 10.0); // -5: 20 Hz, 0: about 630 Hz, +5: 20 kHz
    p.emphasis = v["emphasis"] / 10.0;
    p.contourOct = 0.4 * v["contour"];
    p.kbd1 = on("kbd1");
    p.kbd2 = on("kbd2");
    p.fA = v["fAttack"] / 1000.0;
    p.fD = v["fDecay"] / 1000.0;
    p.fS = v["fSustain"] / 10.0;
    p.aA = v["aAttack"] / 1000.0;
    p.aD = v["aDecay"] / 1000.0;
    p.aS = v["aSustain"] / 10.0;
    p.releaseIsDecay = on("decayOn");
    // the output in the app's level: at volume 7 and trim 0 about the presets' median against the sampled voices they would replace; each preset's
    // trim (dB, not on the front: native/tools/synth-levels.mjs sets it) brings it onto them, so the user's volume keeps its range (10: +6 dB)
    constexpr double SYNTH_GAIN = 8.0;
    p.volume = level(v["volume"]) * SYNTH_GAIN * std::pow(10.0, v["trim"] / 20.0);
    return p;
}

namespace {
const Json* specOf(const std::string& key) {
    for (const Json& spec : synthData().at("values")) if (spec.at("key") == key) return &spec;
    return nullptr;
}
} // namespace

bool validSynthValue(const std::string& key, const Json& value) {
    const Json* spec = specOf(key);
    if (spec == nullptr) return false;
    if (const auto c = spec->find("choices"); c != spec->end()) return value.is_string() && std::find(c->begin(), c->end(), value) != c->end();
    if (spec->contains("switch")) return value.is_boolean();
    if (!value.is_number() || !std::isfinite(value.get<double>())) return false;
    const double v = value.get<double>();
    if (spec->value("law", "") == "int" && std::floor(v) != v) return false;
    return v >= spec->at("min").get<double>() && v <= spec->at("max").get<double>();
}

const Json* factorySynthPreset(const std::string& id) {
    for (const Json& p : synthData().at("presets")) if (p.at("id") == id) return &p;
    return nullptr;
}

const Json& firstSynthPreset(const std::string& kind) {
    const Json& all = synthData().at("presets");
    for (const Json& p : all) if (p.at("kind") == kind) return p;
    return all.at(0);
}

bool validSynthValues(const Json& values) {
    if (!values.is_object() || values.size() != synthData().at("values").size()) return false;
    for (auto it = values.begin(); it != values.end(); ++it) if (!validSynthValue(it.key(), it.value())) return false;
    return true;
}

Json normalizeSynthValues(const Json& values) {
    if (!values.is_object()) return Json();
    Json out = Json::object();
    for (const Json& spec : synthData().at("values")) {
        const std::string key = spec.at("key").get<std::string>();
        out[key] = values.contains(key) && validSynthValue(key, values.at(key)) ? values.at(key) : spec.at("default");
    }
    return out;
}

std::optional<Json> normalizedSynths(const Json& synths) {
    if (!synths.is_object()) return std::nullopt;
    Json out = synths;
    for (auto it = out.begin(); it != out.end(); ++it)
        if (it.value().is_object() && it.value().contains("values")) {
            const Json n = normalizeSynthValues(it.value().at("values"));
            if (n.is_null()) return std::nullopt;
            it.value()["values"] = n;
        }
    if (!validSynths(out)) return std::nullopt;
    return out;
}

bool validSynths(const Json& synths) {
    if (!synths.is_object()) return false;
    for (auto it = synths.begin(); it != synths.end(); ++it) {
        const Json& l = it.value();
        // values and preset come together; a layer chosen by hand without the synth carries only its flags (Task 6)
        if ((it.key() != "bass" && it.key() != "chords" && it.key() != "pad" && it.key() != "lead") || !l.is_object() || l.contains("values") != l.contains("preset")) return false;
        if (l.contains("values") && !validSynthValues(l.at("values"))) return false;
        const Json* preset = l.contains("preset") ? &l.at("preset") : nullptr;
        if (preset != nullptr && (!preset->is_object() || !preset->contains("id") || !preset->at("id").is_string() || preset->at("id").get<std::string>().size() > 100
            || !(preset->value("source", "") == "factory" || preset->value("source", "") == "user"))) return false;
        if (preset != nullptr && preset->contains("name") && !(preset->at("name").is_string() || preset->at("name").is_object())) return false;
        for (const char* flag : { "auto", "hand", "jobHand" }) if (l.contains(flag) && !l.at(flag).is_boolean()) return false;
        if (l.contains("jobBefore") && l.at("jobBefore") != "pad" && l.at("jobBefore") != "follow" && l.at("jobBefore") != "stay" && l.at("jobBefore") != "line") return false;
        if (l.contains("before")) {
            const Json& b = l.at("before");
            if (!b.is_object() || !b.contains("id") || !b.contains("variant") || !b.at("id").is_string() || !b.at("variant").is_string()) return false;
        }
    }
    return true;
}

} // namespace btg::detail
