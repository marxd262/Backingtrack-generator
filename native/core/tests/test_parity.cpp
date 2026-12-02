// Checks the C++ generator event by event, in one of two ways (the program tells them apart by the file's content):
//   btg_parity_tests <cases.json> [--freeze <file>]   against the web app's events (written by native/tools/export-events.mjs, while the web app exists)
//   btg_parity_tests <frozen file> [--accept]         against the frozen file native/core/tests/golden/parity.json: per track its input, the count of its
//                                                     events and a checksum (FNV-1a, fnv.h) over every field of every event
// A frozen file is written by --freeze, and only when every track is bit-identical. A wanted change of the generator is accepted from now on
// by running with --accept: it rewrites count and checksum of the tracks that changed (inputs never), prints which; review the diff of the
// frozen file and commit it together with the change.
// Against the web app: every event of the core is written the way the web app writes it (only the fields that are set) and compared
// key by key, both ways: a field that only one side has is a difference.
// "identical": every field equal, numbers bit for bit. "close": numbers within 1.5e-6 (one step of the
// rounding to six places). A close and anything else fail the test (a close is a difference in the last bits, possibly another
// platform's math library: an exception has to be ruled and named here).
#include "btg/generator.h"
#include "fnv.h"
#include "json_compare.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

using json = nlohmann::json;
using namespace btg::test;

namespace {

// The event as the web app writes it.
json written(const btg::Event& e) {
    static const char* const TYPES[] = { "chord", "marker", "note", "hit" };
    using Type = btg::Event::Type;
    json j = { { "t", e.t }, { "bar", e.bar }, { "type", TYPES[static_cast<int>(e.type)] } };
    if (e.beat) j["beat"] = *e.beat;
    if (e.type == Type::chord) j["chord"] = { { "root", e.chordRoot }, { "quality", e.chordQuality } };
    if (e.type == Type::marker) {
        j["name"] = e.name;
        if (e.name == "section") { j["kind"] = e.kind; j["index"] = e.index; }
    }
    if (e.type == Type::note) { j["layer"] = e.layer; j["midi"] = e.midi; j["vel"] = e.vel; j["dur"] = e.dur; }
    if (e.type == Type::hit) { j["layer"] = e.layer; j["name"] = e.name; j["vel"] = e.vel; }
    if (!e.art.empty()) j["art"] = e.art;
    if (e.artSemi) j["artSemi"] = *e.artSemi;
    if (e.artTime) j["artTime"] = *e.artTime;
    if (e.artRate) j["artRate"] = *e.artRate;
    if (e.strum) j["strum"] = json::array({ e.strum->first, e.strum->second });
    if (e.strumUp) j["strumUp"] = *e.strumUp;
    if (e.leslie) j["leslie"] = *e.leslie;
    if (e.swell) j["swell"] = *e.swell;
    if (e.ring) j["ring"] = true;
    return j;
}

// The checksum of a track's events: every member of every event, each under its name, a number by its bits, a string with its length, an
// optional with a byte that says whether it is set. The members of Event are all of them here: one added there must be added here.
std::string checksum(const std::vector<btg::Event>& events) {
    Fnv f;
    const auto number = [&](const char* name, double v) { f.str(name); f.f64(v); };
    const auto integer = [&](const char* name, long long v) { f.str(name); f.i64(v); };
    const auto text = [&](const char* name, const std::string& v) { f.str(name); f.str(v); };
    const auto maybe = [&](const char* name, const std::optional<double>& v) { f.str(name); f.byte(v.has_value()); if (v) f.f64(*v); };
    for (const btg::Event& e : events) {
        integer("type", static_cast<int>(e.type));
        number("t", e.t);
        integer("bar", e.bar);
        maybe("beat", e.beat);
        text("layer", e.layer);
        text("name", e.name);
        integer("midi", e.midi);
        number("vel", e.vel);
        number("dur", e.dur);
        text("chordRoot", e.chordRoot);
        text("chordQuality", e.chordQuality);
        text("kind", e.kind);
        integer("index", e.index);
        text("art", e.art);
        maybe("artSemi", e.artSemi);
        maybe("artTime", e.artTime);
        maybe("artRate", e.artRate);
        f.str("strum");
        f.byte(e.strum.has_value());
        if (e.strum) { f.i64(e.strum->first); f.i64(e.strum->second); }
        maybe("strumUp", e.strumUp);
        maybe("leslie", e.leslie);
        maybe("swell", e.swell);
        integer("ring", e.ring);
    }
    return f.hex();
}

// One track of the frozen file; `track` is the input's JSON text.
struct Frozen {
    std::string name, track;
    size_t count = 0;
    std::string sum;
};

// The file's text, the same for --freeze and --accept: one track per line.
std::string frozenText(const std::vector<Frozen>& tracks) {
    std::string out = "{\"total\":" + std::to_string(tracks.size()) + ",\"tracks\":[\n";
    for (size_t i = 0; i < tracks.size(); ++i)
        out += "{\"name\":" + json(tracks[i].name).dump() + ",\"track\":" + tracks[i].track + ",\"count\":" + std::to_string(tracks[i].count) + ",\"sum\":\"" + tracks[i].sum + "\"}"
               + (i + 1 < tracks.size() ? ",\n" : "\n");
    return out + "]}\n";
}

bool writeFile(const std::string& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
    out.close();
    return static_cast<bool>(out);
}

} // namespace

int main(int argc, char** argv) {
    const char* const usage = "usage: btg_parity_tests <cases.json> [--freeze <file>]\n       btg_parity_tests <frozen file> [--accept]\n";
    std::string freezeTo;
    bool accept = false;
    if (argc < 2) { std::printf("%s", usage); return 2; }
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--freeze" && i + 1 < argc && freezeTo.empty()) freezeTo = argv[++i];
        else if (std::string(argv[i]) == "--accept") accept = true;
        else { std::printf("%s", usage); return 2; }
    }
    if (accept && !freezeTo.empty()) { std::printf("%s", usage); return 2; }
    if (!freezeTo.empty() && std::filesystem::exists(freezeTo)) { std::printf("%s exists: --freeze does not overwrite (remove it first)\n", freezeTo.c_str()); return 2; }
    std::ifstream file(argv[1], std::ios::binary);
    if (!file) { std::printf("cannot open %s\n", argv[1]); return 2; }
    const std::string original((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const json cases = json::parse(original, nullptr, false);
    if (cases.is_discarded()) { std::printf("%s is not valid JSON\n", argv[1]); return 2; }
    const bool frozen = cases.is_object() && cases.contains("tracks");
    if ((accept && !frozen) || (!freezeTo.empty() && frozen)) { std::printf("%s is %s: %s\n", argv[1], frozen ? "a frozen file" : "the web's cases", frozen ? "--freeze needs the web's cases" : "--accept needs a frozen file"); return 2; }
    const json& list = frozen ? cases.at("tracks") : cases;
    if (!list.is_array() || list.empty()) { std::printf("%s holds no track: nothing was checked\n", argv[1]); return 2; }
    // the file says how many tracks it holds: lines lost in a merge or by hand must not pass
    if (frozen && (!cases.contains("total") || !cases.at("total").is_number_unsigned() || cases.at("total").get<size_t>() != list.size())) {
        std::printf("%s holds %zu tracks, its total says %s: nothing was checked\n", argv[1], list.size(), cases.contains("total") ? cases.at("total").dump().c_str() : "nothing");
        return 2;
    }
    if (frozen)
        for (const json& item : list)
            if (!item.is_object() || !item.contains("name") || !item.at("name").is_string() || !item.contains("track") || !item.at("track").is_object() || !item.contains("count")
                || !item.at("count").is_number_unsigned() || !item.contains("sum") || !item.at("sum").is_string() || item.at("sum").get<std::string>().size() != 16) {
                std::printf("%s: a track is not { name, track, count, sum }: nothing was checked\n", argv[1]);
                return 2;
            }

    long long total = 0, identical = 0, close = 0, different = 0;
    int tracksIdentical = 0, tracksFailed = 0, shown = 0, changed = 0;
    double worst = 0.0;
    std::map<std::string, long long> closeFields, differentFields;
    std::vector<Frozen> now; // what the core gives, per track
    for (const auto& item : list) {
        const std::string name = item.at("name");
        std::vector<btg::Event> actual;
        try {
            actual = btg::buildEvents(item.at("track").dump());
        } catch (const std::exception& error) {
            std::printf("FAIL %s: %s\n", name.c_str(), error.what());
            const long long n = frozen ? static_cast<long long>(item.at("count").get<size_t>()) : static_cast<long long>(item.at("events").size());
            different += n;
            total += n;
            ++tracksFailed;
            continue;
        }
        now.push_back({ name, item.at("track").dump(), actual.size(), checksum(actual) });
        if (frozen) {
            const Frozen& f = now.back();
            const size_t count = item.at("count").get<size_t>();
            const std::string sum = item.at("sum");
            total += static_cast<long long>(actual.size());
            if (count == f.count && sum == f.sum) { identical += static_cast<long long>(count); ++tracksIdentical; continue; }
            different += static_cast<long long>(std::max(count, f.count));
            ++tracksFailed;
            if (accept) {
                ++changed;
                if (changed <= 5) std::printf("accept: %s: %zu events %s -> %zu events %s\n", name.c_str(), count, sum.c_str(), f.count, f.sum.c_str());
            } else if (shown < 12) {
                ++shown;
                std::printf("DIFF %s: expected %zu events, checksum %s; found %zu events, checksum %s\n", name.c_str(), count, sum.c_str(), f.count, f.sum.c_str());
            }
            continue;
        }
        const auto& expected = item.at("events");
        long long trackIdentical = 0, trackDifferent = 0;
        const size_t count = std::min(expected.size(), actual.size());
        for (size_t i = 0; i < count; ++i) {
            const json got = written(actual[i]);
            Compare c;
            c.value("event", expected[i], got);
            if (c.result == Match::identical) { ++trackIdentical; continue; }
            if (c.result == Match::close) { ++close; ++closeFields[c.field]; worst = std::max(worst, c.delta); continue; }
            ++trackDifferent;
            ++differentFields[c.field];
            if (shown < 12) {
                ++shown;
                std::printf("DIFF %s #%zu field %s: expected %s\n", name.c_str(), i, c.field.c_str(), expected[i].dump().c_str());
                std::printf("     got %s\n", got.dump().c_str());
            }
        }
        const long long extra = static_cast<long long>(std::max(expected.size(), actual.size()) - count);
        if (extra && shown < 12) { ++shown; std::printf("DIFF %s: %zu events expected, %zu built\n", name.c_str(), expected.size(), actual.size()); }
        trackDifferent += extra;
        total += static_cast<long long>(std::max(expected.size(), actual.size()));
        identical += trackIdentical;
        different += trackDifferent;
        if (trackDifferent) ++tracksFailed;
        else if (trackIdentical == static_cast<long long>(expected.size())) ++tracksIdentical;
    }

    if (accept) {
        if (now.size() != list.size()) { std::printf("accept: a track cannot be built: nothing written\n"); return 1; }
        const std::string text = frozenText(now);
        if (text == original) { std::printf("accept: nothing changed: %s keeps its bytes (%zu tracks)\n", argv[1], now.size()); return 0; }
        if (!writeFile(argv[1], text)) { std::printf("accept: cannot write %s\n", argv[1]); return 1; }
        std::printf("accept: %d of %zu tracks changed, %s rewritten\n", changed, now.size(), argv[1]);
        return 0;
    }
    std::printf("tracks: %zu, bit-identical: %d, with differences: %d\n", list.size(), tracksIdentical, tracksFailed);
    if (frozen) std::printf("events: %lld, in tracks that match: %lld (against the frozen file: count and checksum per track)\n", total, identical);
    else std::printf("events: %lld, identical: %lld (%.4f %%), close: %lld, different: %lld\n", total, identical, total ? 100.0 * static_cast<double>(identical) / static_cast<double>(total) : 0.0, close, different);
    if (close) {
        std::printf("close (largest deviation %.3g):", worst);
        for (const auto& [field, n] : closeFields) std::printf(" %s %lld", field.c_str(), n);
        std::printf("\n");
    }
    if (different && !frozen) {
        std::printf("different by first field:");
        for (const auto& [field, n] : differentFields) std::printf(" %s %lld", field.c_str(), n);
        std::printf("\n");
    }
    // A close is a difference in the last bits (possibly another platform's math library): it fails too. An exception has to be ruled by
    // the owner and named here (the fields are listed above), not passed.
    if (close) std::printf("FAIL: %lld event field(s) are only close, not bit for bit: a difference in the last bits, possibly another platform's math library; ruled exceptions are named in this test\n", close);
    const bool failed = different || close || tracksFailed;
    if (!freezeTo.empty()) {
        if (failed) std::printf("not frozen: a track differs\n");
        else if (!writeFile(freezeTo, frozenText(now))) { std::printf("cannot write %s\n", freezeTo.c_str()); return 1; }
        else std::printf("frozen: %zu tracks into %s\n", now.size(), freezeTo.c_str());
    }
    return failed ? 1 : 0;
}
