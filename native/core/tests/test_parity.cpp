// Checks the C++ generator event by event against the frozen file native/core/tests/golden/parity.json: per track its input, the count of its
// events and a checksum (FNV-1a, fnv.h) over every field of every event.
//   btg_parity_tests <frozen file> [--accept]
//   btg_parity_tests <frozen file> --show <track name>   prints that track's events as the core gives them now, one JSON event per line, and judges nothing
// A wanted change of the generator is accepted by running with --accept: it rewrites count and checksum of the tracks that changed (inputs never),
// prints which. How to take a wanted change: --show a track the change should move, into a file; make the change; --show it again and compare the two
// files (the events that moved are the change, nothing else may); run --accept; review the diff of the frozen file (hex only) and commit it with the change.
// To add a track: write its line into the frozen file by hand ({"name","track","count":0,"sum":"0000000000000000"}, the input as the other lines have it),
// raise "total" by one, run --accept (it rewrites that track's count and sum), then run without options: it must pass. The events of every other
// track must not change by that (--accept names what it rewrote). The tool that once wrote the inputs (export-events.mjs) is at the tag web-final.
#include "btg/generator.h"
#include "fnv.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

using json = nlohmann::json;
using namespace btg::test;

namespace {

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
    const char* const usage = "usage: btg_parity_tests <frozen file> [--accept | --show <track name>]\n";
    bool accept = false;
    const char* show = nullptr;
    if (argc < 2) { std::printf("%s", usage); return 2; }
    for (int i = 2; i < argc; ++i) {
        if (std::string(argv[i]) == "--accept" && !show) accept = true;
        else if (std::string(argv[i]) == "--show" && !accept && !show && i + 2 == argc) show = argv[++i];
        else { std::printf("%s", usage); return 2; }
    }
    std::ifstream file(argv[1], std::ios::binary);
    if (!file) { std::printf("cannot open %s\n", argv[1]); return 2; }
    const std::string original((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const json cases = json::parse(original, nullptr, false);
    if (cases.is_discarded()) { std::printf("%s is not valid JSON\n", argv[1]); return 2; }
    if (!cases.is_object() || !cases.contains("tracks")) { std::printf("%s is not a frozen file\n", argv[1]); return 2; }
    const json& list = cases.at("tracks");
    if (!list.is_array() || list.empty()) { std::printf("%s holds no track: nothing was checked\n", argv[1]); return 2; }
    // the file says how many tracks it holds: lines lost in a merge or by hand must not pass
    if (!cases.contains("total") || !cases.at("total").is_number_unsigned() || cases.at("total").get<size_t>() != list.size()) {
        std::printf("%s holds %zu tracks, its total says %s: nothing was checked\n", argv[1], list.size(), cases.contains("total") ? cases.at("total").dump().c_str() : "nothing");
        return 2;
    }
    for (const json& item : list)
        if (!item.is_object() || !item.contains("name") || !item.at("name").is_string() || !item.contains("track") || !item.at("track").is_object() || !item.contains("count")
            || !item.at("count").is_number_unsigned() || !item.contains("sum") || !item.at("sum").is_string() || item.at("sum").get<std::string>().size() != 16) {
            std::printf("%s: a track is not { name, track, count, sum }: nothing was checked\n", argv[1]);
            return 2;
        }

    if (show) {
        for (const json& item : list) {
            if (item.at("name") != show) continue;
            for (const json& event : json::parse(btg::eventsJson(btg::buildEvents(item.at("track").dump())))) std::printf("%s\n", event.dump().c_str());
            return 0;
        }
        std::printf("%s holds no track named %s\n", argv[1], show);
        return 2;
    }

    long long total = 0, identical = 0, different = 0;
    int tracksIdentical = 0, tracksFailed = 0, shown = 0, changed = 0;
    std::vector<Frozen> now; // what the core gives, per track
    for (const auto& item : list) {
        const std::string name = item.at("name");
        std::vector<btg::Event> actual;
        try {
            actual = btg::buildEvents(item.at("track").dump());
        } catch (const std::exception& error) {
            std::printf("FAIL %s: %s\n", name.c_str(), error.what());
            const long long n = static_cast<long long>(item.at("count").get<size_t>());
            different += n;
            total += n;
            ++tracksFailed;
            continue;
        }
        now.push_back({ name, item.at("track").dump(), actual.size(), checksum(actual) });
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
    std::printf("events: %lld, in tracks that match: %lld (against the frozen file: count and checksum per track)\n", total, identical);
    return different || tracksFailed ? 1 : 0;
}
