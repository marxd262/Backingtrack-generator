// What the shell needs of the song's timeline (native/PROTOKOLL.md section 7): the events of the lanes as text, laneKey, which says when they change,
// and the beat at which a bar begins.
#include "btg/generator.h"
#include "band.h"
#include "drone.h"
#include "harmony.h"
#include "profiles.h"
#include "track_internal.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace btg {

double barStart(const std::string& trackJson, int bar) {
    const detail::Json track = detail::normalizedTrack(detail::parsedText(trackJson));
    if (!track.is_object() || detail::member(track, "bars") == nullptr || !track.at("bars").is_array()) throw std::invalid_argument("barStart: no track");
    const detail::Json& bars = track.at("bars");
    static const detail::Json none;
    const detail::ChordIndex chordIndex(bars, track.contains("form") ? track.at("form") : none, track.contains("progressions") ? track.at("progressions") : none);
    if (bar < 0 || bar >= detail::numberOf(track.at("length"))) throw std::invalid_argument("barStart: the bar lies outside the loop"); // play.js 39-41
    double beats = 0;
    for (int i = 0; i < bar; ++i) beats += detail::numberOf(bars.at(static_cast<size_t>(chordIndex(i))).at("beats"));
    return beats;
}

// Written straight as text, field by field in the order of their names (as nlohmann::json holds an object): a song has thousands of events.
std::string eventsJson(const std::vector<Event>& events) {
    static const char* const TYPES[] = { "chord", "marker", "note", "hit" };
    using Type = Event::Type;
    std::string out = "[";
    out.reserve(events.size() * 120);
    char sep = '{';
    const auto name = [&](const char* field) { out += sep; out += '"'; out += field; out += "\":"; sep = ','; };
    const auto put = [&](double v) {
        char digits[64];
        if (std::isfinite(v)) out.append(digits, nlohmann::detail::to_chars(digits, digits + sizeof digits, v));
        else out += "null";
    };
    const auto text = [&](const std::string& v) {
        const bool plain = std::all_of(v.begin(), v.end(), [](char c) { return c >= ' ' && c < 127 && c != '"' && c != '\\'; });
        if (plain) { out += '"'; out += v; out += '"'; }
        else out += nlohmann::json(v).dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    };
    const auto number = [&](const char* field, const std::optional<double>& v) { if (v) { name(field); put(*v); } };
    const auto whole = [&](const char* field, int v) { name(field); out += std::to_string(v); };
    const auto word = [&](const char* field, const std::string& v) { name(field); text(v); };
    for (const Event& e : events) {
        const bool section = e.type == Type::marker && e.name == "section", sounds = e.type == Type::note || e.type == Type::hit;
        if (out.size() > 1) out += ',';
        sep = '{';
        if (!e.art.empty()) word("art", e.art);
        number("artRate", e.artRate);
        number("artSemi", e.artSemi);
        number("artTime", e.artTime);
        whole("bar", e.bar);
        number("beat", e.beat);
        if (e.type == Type::chord) { name("chord"); out += "{\"quality\":"; text(e.chordQuality); out += ",\"root\":"; text(e.chordRoot); out += '}'; }
        if (e.type == Type::note) number("dur", e.dur);
        if (section) { whole("index", e.index); word("kind", e.kind); }
        if (sounds) word("layer", e.layer);
        number("leslie", e.leslie);
        if (e.type == Type::note) whole("midi", e.midi);
        if (e.type == Type::marker || e.type == Type::hit) word("name", e.name);
        if (e.ring) { name("ring"); out += "true"; }
        if (e.strum) { name("strum"); out += '[' + std::to_string(e.strum->first) + ',' + std::to_string(e.strum->second) + ']'; }
        number("strumUp", e.strumUp);
        number("swell", e.swell);
        number("t", e.t);
        word("type", TYPES[static_cast<int>(e.type)]);
        if (sounds) number("vel", e.vel);
        out += '}';
    }
    return out + ']';
}

std::string laneKey(const std::string& trackJson) {
    const detail::Json track = detail::parsedText(trackJson);
    detail::Json key = detail::Json::array();
    for (const char* field : { "key", "bars", "tags", "seed", "length", "meter", "groove", "complexity", "loose", "ornaments", "fullness", "form", "jobs", "voices", "variety" }) {
        const detail::Json* v = detail::member(track, field);
        key.push_back(v != nullptr ? *v : detail::Json()); // JSON.stringify writes undefined in a list as null
    }
    if (const detail::Json* band = detail::member(track, "band")) key.push_back(*band); // only where it is, so the other songs keep their key
    if (const detail::Json* keys = detail::member(track, "keys")) key.push_back(detail::Json::object({ { "keys", *keys } }));
    if (const std::string rock = detail::planKey(track); !rock.empty()) key.push_back(rock);
    if (const std::string drone = detail::droneKey(track); !drone.empty()) key.push_back(drone);
    return detail::stringify(key);
}

} // namespace btg
