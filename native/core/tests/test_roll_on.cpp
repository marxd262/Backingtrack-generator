// "Weiterwürfeln" in the session (docs/superpowers/plans/2026-12-26-weiterwuerfeln.md): what the next song takes over and what it rolls, the way back, the stored choice.
#include <btg/session.h>
#include "../src/band.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using Json = nlohmann::ordered_json;

namespace {

int wrong = 0, checks = 0;
void check(bool ok, const std::string& what) { ++checks; if (!ok) { std::printf("FAIL: %s\n", what.c_str()); ++wrong; } }

struct Files : btg::Storage {
    std::map<std::string, std::string> texts;
    std::string locked;
    bool failWrites = false;
    int writes = 0;
    std::optional<std::string> read(const std::string& name) override {
        if (name == locked) throw std::runtime_error("locked");
        const auto it = texts.find(name);
        return it == texts.end() ? std::nullopt : std::optional<std::string>(it->second);
    }
    bool write(const std::string& name, const std::string& text) override { if (failWrites) return false; ++writes; texts[name] = text; return true; }
};

struct Run {
    Files files;
    btg::Session session { files };
    explicit Run(int variant = 5) { act({ { "action", "start" }, { "variant", variant } }); }
    btg::Session::Change act(const Json& a) { return session.apply(a.dump()); }
    Json state() const { return Json::parse(session.state()); }
    Json track() const { return state().at("track"); }
    btg::Session::Change next(int i) { // the i-th song, always with the same draws
        std::mt19937 random(static_cast<unsigned>(i));
        const auto draw = [&] { return random() / 4294967296.0; };
        return act({ { "action", "rollOn" }, { "variant", 100 + 37 * i }, { "style", draw() }, { "tempo", draw() }, { "scale", draw() }, { "root", draw() } });
    }
};

const std::vector<std::string> PARTS { "style", "progression", "key", "tempo", "instruments" };
Json only(const std::string& part) { Json keep = Json::array(); for (const std::string& p : PARTS) if (p != part) keep.push_back(p); return keep; }
Json chordsOf(const Json& s) { return Json::array({ s.at("track").at("bars"), s.at("track").value("progressions", Json()), s.at("chordColor") }); }
Json bandOf(const Json& s) { // the instruments
    const Json& t = s.at("track");
    return Json::array({ t.at("voices"), t.at("layers"), s.at("amps"), s.value("synths", Json()) });
}
bool soundsAs(const Json& a, const Json& b) { // the variant moves some knobs a little (timbre.cpp, DRIFT_SPAN 0.08 either way), and more than that only another sound does
    for (const auto& [group, fields] : a.items()) for (const auto& [field, value] : fields.items()) if (std::abs(value.get<double>() - b.at(group).at(field).get<double>()) > 0.161) return false;
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::ifstream file(argc == 2 ? argv[1] : "");
    if (!file) { std::printf("btg_roll_on_tests <music.json>\n"); return 2; }
    const Json styles = Json::parse(file).at("styles");
    const auto preset = [&](const std::string& id) { for (const Json& p : styles) if (p.at("id") == id) return p; return Json(); };
    const size_t many = styles.size();

    const auto ofWay = [](const Json& s, const Json& p, const char* field) { // the style's, or that of the way its variant plays (synthwave, LoFi)
        const Json way = p.value("ways", Json::object()).value(btg::detail::wayName(p.value("band", 0), s.at("track").at("seed").get<uint32_t>()), Json::object());
        Json out = p.value(field, Json());
        if (!way.contains(field)) return out;
        if (out.is_object()) out.update(way.at(field)); else out = way.at(field); // a way names only the instruments that are not the style's
        return out;
    };
    const auto spanOf = [&](const Json& s, const Json& p) { return ofWay(s, p, "tempo"); };

    { // nothing set: the state says nothing of it; no song before: no way back
        Run r;
        check(!r.state().contains("rollOn") && !r.state().contains("canRollBack"), "an untouched state names the mode");
        const std::string before = r.session.state();
        const auto c = r.act({ { "action", "rollBack" } });
        check(!c.restart && r.session.state() == before, "rollBack without a song before changes something");
    }
    { // everything new: each style comes, never twice in a row; tempo in the style's span, its band, a new key and variant
        Run r;
        std::set<std::string> seen;
        std::set<std::string> modes;
        for (int i = 0; i < 60; ++i) {
            const Json was = r.state();
            const auto c = r.next(i);
            const Json now = r.state(), & t = now.at("track");
            const std::string id = now.at("style");
            seen.insert(id);
            modes.insert(t.at("key").at("mode"));
            check(c.restart && !c.inPlace, "the next song does not start from its first bar");
            check(Json(id) != was.at("style"), "the same style twice in a row");
            const Json p = preset(id);
            if (const Json span = spanOf(now, p); !span.is_null()) check(t.at("bpm") >= span.at(0) && t.at("bpm") <= span.at(1), id + " at " + t.at("bpm").dump() + " bpm");
            check(t.value("band", 0) == p.value("band", 0) && t.at("tags") == p.at("tags"), id + " without its band or its words");
            check(t.at("voices").at("drums") == ofWay(now, p, "voices").at("drums") && t.at("timbre").empty(), id + " with the drums or the sound of the song before");
            check(t.at("key").at("root") != was.at("track").at("key").at("root"), "the root stays");
            check(t.at("seed") == 100 + 37 * i, "the variant is not the one drawn");
            check(now.at("errors").empty(), "the next song is not valid: " + now.at("errors").dump());
            check(now.at("canRollBack") == true, "no way back after a roll");
            check(now.at("notice").is_null(), "the next song says " + now.at("notice").dump());
        }
        check(seen.size() == many, std::to_string(seen.size()) + " of " + std::to_string(many) + " styles came");
        check(modes.size() > 3, "the modes do not change");
    }
    for (const auto& [id, ways] : { std::pair<std::string, size_t>("lofi", 3), std::pair<std::string, size_t>("jazz", 4) }) { // the instruments of the way too, in every way
        Run r;
        Json without = Json::array();
        for (const Json& p : styles) if (p.at("id") != id && p.at("id") != "funk") without.push_back(p.at("id"));
        r.act({ { "action", "setRollOn" }, { "without", without } });
        std::set<std::string> kits;
        for (int i = 0; i < 40; ++i) {
            r.next(i);
            const Json now = r.state();
            if (now.at("style") != id) continue;
            const Json p = preset(id), &voices = now.at("track").at("voices"), wish = ofWay(now, p, "voices"), span = spanOf(now, p), bpm = now.at("track").at("bpm");
            for (const char* layer : { "drums", "bass", "chords" }) check(voices.at(layer) == wish.at(layer), id + " rolled with another " + layer + " than its way's: " + voices.at(layer).dump());
            check(bpm >= span.at(0) && bpm <= span.at(1), id + " at " + bpm.dump() + " bpm");
            kits.insert(span.dump());
        }
        check(kits.size() == ways, "not every way of " + id + " came");
    }
    { // synthwave: the tempo of the way the variant plays; a new variant leaves the rolled one
        Run r;
        Json without = Json::array();
        for (const Json& p : styles) if (p.at("id") != "synthwave" && p.at("id") != "funk") without.push_back(p.at("id"));
        r.act({ { "action", "setRollOn" }, { "without", without } });
        int rough = 0, calm = 0;
        for (int i = 0; i < 60; ++i) {
            r.next(i);
            const Json now = r.state(), span = spanOf(now, preset(now.at("style"))), bpm = now.at("track").at("bpm");
            if (now.at("style") != "synthwave") continue;
            ++(span.at(0) == 124 ? rough : calm);
            check(bpm >= span.at(0) && bpm <= span.at(1), "synthwave at " + bpm.dump() + " bpm");
            r.act({ { "action", "stepVariant" }, { "dir", 1 } });
            check(r.track().at("bpm") == bpm, "a new variant takes the rolled tempo");
        }
        check(rough > 2 && calm > 10, "synthwave came rough " + std::to_string(rough) + " and calm " + std::to_string(calm) + " times");
    }
    { // where the instruments stay, a drone goes on as one
        Run r;
        r.act({ { "action", "setStyle" }, { "style", "psych" }, { "from", "play" } });
        for (int v = 1; v < 200 && r.track().at("jobs").value("pad", "") != "follow"; ++v) r.act({ { "action", "newVariant" }, { "variant", v } });
        r.act({ { "action", "setRollOn" }, { "keep", Json::array({ "instruments" }) } });
        r.next(1);
        const Json now = r.state();
        check(now.at("style") != "psych" && now.at("synths").at("pad").at("preset").at("id").get<std::string>().find("drone") != std::string::npos && now.at("track").at("jobs").at("pad") == "follow", "the drone's sound plays chords in the next song");
    }
    for (const std::string& part : PARTS) { // one switch alone: only that is new, in every meter the song may have
        for (const char* meter : { "4/4", "6/8" }) {
            Run r;
            r.act({ { "action", "setMeter" }, { "meter", meter } });
            r.act({ { "action", "setRollOn" }, { "keep", only(part) } });
            int changed = 0;
            for (int i = 0; i < 20; ++i) {
                const Json was = r.state(), sounded = Json::parse(r.session.sound());
                r.next(i);
                const Json now = r.state();
                const std::string at = "only " + part + ", " + meter + ", song " + std::to_string(i) + ": ";
                const bool style = now.at("style") != was.at("style"), key = now.at("track").at("key") != was.at("track").at("key") || now.at("scale") != was.at("scale");
                const bool chords = chordsOf(now) != chordsOf(was), tempo = now.at("track").at("bpm") != was.at("track").at("bpm"), band = bandOf(now) != bandOf(was);
                check(style == (part == "style"), at + "the style " + (style ? "changed" : "stays"));
                check(key == (part == "key"), at + "the key " + (key ? "changed" : "stays"));
                if (part != "progression" && part != "key") check(!chords, at + "the chords changed");
                if (part != "tempo") check(!tempo, at + "the tempo changed");
                if (part != "instruments") check(!band && soundsAs(Json::parse(r.session.sound()), sounded), at + "the instruments or their sound changed");
                if (part == "key") { // the chords move with the root: as many, and major stays major
                    check(now.at("track").at("key").at("mode") == was.at("track").at("key").at("mode"), at + "another mode without another progression");
                    Json a = Json::array(), b = Json::array();
                    for (const Json& bar : now.at("track").at("bars")) a.push_back(bar.at("chord").at("quality"));
                    for (const Json& bar : was.at("track").at("bars")) b.push_back(bar.at("chord").at("quality"));
                    check(a == b, at + "the chords did not just move");
                }
                check(now.at("track").at("seed") != was.at("track").at("seed"), at + "the same variant");
                check(now.at("errors").empty(), at + now.at("errors").dump());
                changed += part == "progression" ? chords : part == "tempo" ? tempo : part == "instruments" ? band : style || key;
            }
            check(changed >= (part == "instruments" ? 3 : 15), "only " + part + ": new in " + std::to_string(changed) + " of 20 songs"); // a style's automatic instruments may be the same ones
        }
    }
    { // the pot
        Run r;
        Json without = Json::array();
        for (const Json& p : styles) if (p.at("id") != "blues" && p.at("id") != "reggae") without.push_back(p.at("id"));
        r.act({ { "action", "setRollOn" }, { "without", without } });
        for (int i = 0; i < 6; ++i) {
            const std::string was = r.state().at("style");
            r.next(i);
            const std::string now = r.state().at("style");
            check((now == "blues" || now == "reggae") && now != was, "the pot of two gives " + now + " after " + was);
        }
        for (const char* last : { "blues", "reggae" }) without.push_back(last);
        r.act({ { "action", "setRollOn" }, { "without", without } });
        const std::string was = r.state().at("style");
        r.next(7);
        check(r.state().at("style") == was, "an empty pot changes the style");
    }
    for (const char* hold : { "pattern", "chords" }) { // what is held stays, moved into the new key, and its mode with it; the count too
        Run r;
        r.act({ { "action", "toggleHold" }, { "field", hold } });
        r.act({ { "action", "toggleHold" }, { "field", "count" } });
        const Json was = r.state();
        const auto qualities = [](const Json& s) { Json q = Json::array(); for (int i = 0; i < 8; ++i) q.push_back(s.at("track").at("bars").at(i).at("chord").at("quality")); return q; }; // the first progression
        int roots = 0;
        for (int i = 0; i < 20; ++i) {
            r.next(i);
            const Json now = r.state();
            check(now.at("progressions").at(0).at("held") == was.at("progressions").at(0).at("held") && now.at("held") == was.at("held"), std::string("the hold of ") + hold + " is gone");
            check(now.at("progressions").size() == was.at("progressions").size(), "the held count changes");
            check(now.at("track").at("key").at("mode") == was.at("track").at("key").at("mode"), std::string("held ") + hold + ", and the mode changed");
            if (std::string(hold) == "chords") check(qualities(now) == qualities(was), "held chords change");
            else check(now.at("progressions").at(0).at("code").at(0) == was.at("progressions").at(0).at("code").at(0), "the held pattern changes");
            roots += now.at("track").at("key").at("root") != was.at("track").at("key").at("root");
        }
        check(roots > 10, "held chords, and the root stays");
    }
    for (const bool on : { false, true }) { // a layer switched by hand stays so in every style, also in one after a style that sets it the same way
        Run r;
        for (const Json& p : styles) if (p.value("layers", Json::object()).value("pad", on) != on) { r.act({ { "action", "setStyle" }, { "style", p.at("id") }, { "from", "play" } }); break; }
        check(r.track().at("layers").at("pad") != on, "no style sets the pad the other way");
        r.act({ { "action", "toggleMute" }, { "layer", "pad" } });
        r.act({ { "action", "toggleMute" }, { "layer", "chords" } });
        for (int i = 0; i < 40; ++i) {
            r.next(i);
            check(r.track().at("layers").at("pad") == on, std::string("the pad switched ") + (on ? "on" : "off") + " by hand is not so in song " + std::to_string(i) + ", " + r.state().at("style").get<std::string>());
            check(!r.track().at("layers").at("chords").get<bool>(), "the chords switched off are on again");
        }
        r.act({ { "action", "toggleMute" }, { "layer", "chords" } });
    }
    { // switched and switched back: the style's own again; and what an earlier style left while the instruments stayed is no choice by hand
        Run r;
        for (int i = 0; i < 2; ++i) r.act({ { "action", "toggleMute" }, { "layer", "pad" } });
        r.act({ { "action", "setRollOn" }, { "keep", Json::array({ "instruments" }) } });
        for (int i = 0; i < 5; ++i) r.next(i);
        r.act({ { "action", "setRollOn" }, { "keep", Json::array() } });
        for (int i = 0; i < 40; ++i) {
            r.next(i);
            const Json p = preset(r.state().at("style"));
            if (p.value("layers", Json::object()).contains("pad")) check(r.track().at("layers").at("pad") == p.at("layers").at("pad"), "the pad is not the style's in " + p.at("id").get<std::string>());
        }
    }
    { // the same draws give the same song (the shell shows it before it plays); the mixer stays
        Run a, b;
        for (Run* r : { &a, &b }) r->act({ { "action", "setLevel" }, { "channel", "bass" }, { "value", 40 } });
        for (int i = 0; i < 5; ++i) { a.next(i); b.next(i); }
        check(a.session.state() == b.session.state(), "the same draws give two songs");
        check(a.state().at("mix") == b.state().at("mix") && a.state().at("mix").at("bass") == 0.4, "the mixer does not stay");
    }
    { // back and forth
        Run r;
        r.next(1);
        r.act({ { "action", "editPart" }, { "index", 0 }, { "field", "density" }, { "value", 50 } });
        const Json first = r.state();
        r.next(2);
        r.act({ { "action", "setRollOn" }, { "on", true }, { "keep", Json::array({ "key" }) } });
        r.act({ { "action", "setLevel" }, { "channel", "bass" }, { "value", 40 } });
        const Json second = r.state();
        const auto c = r.act({ { "action", "rollBack" } });
        const Json back = r.state();
        check(c.restart && back.at("track") == first.at("track") && back.at("style") == first.at("style") && back.at("amps") == first.at("amps"), "rollBack does not bring the song before");
        check(back.at("mix") == second.at("mix") && back.at("rollOn") == second.at("rollOn"), "rollBack takes the mixer or the mode's settings back");
        r.act({ { "action", "rollBack" } });
        check(r.state().at("track") == second.at("track") && r.state().at("style") == second.at("style"), "a second rollBack does not go forward");
    }
    { // the settings: on is not stored, the lists are; what does not exist is refused or dropped
        Run r;
        const auto refused = [&](const Json& a) { const std::string was = r.session.state(); r.act(a); return r.session.state() == was; };
        check(refused({ { "action", "setRollOn" } }) && refused({ { "action", "setRollOn" }, { "on", 1 } }) && refused({ { "action", "setRollOn" }, { "keep", Json::array({ "tempo", "tempo" }) } })
              && refused({ { "action", "setRollOn" }, { "keep", Json::array({ "drums" }) } }) && refused({ { "action", "setRollOn" }, { "without", Json::array({ "polka" }) } })
              && refused({ { "action", "setRollOn" }, { "without", "funk" } }), "a setting that does not exist is taken");
        check(refused({ { "action", "rollOn" }, { "variant", 7 } }) && refused({ { "action", "rollOn" }, { "variant", 0 }, { "style", 0 }, { "tempo", 0 }, { "scale", 0 }, { "root", 0 } })
              && refused({ { "action", "rollOn" }, { "variant", 7 }, { "style", 1 }, { "tempo", 0 }, { "scale", 0 }, { "root", 0 } }), "a roll without its draws is taken");
        r.act({ { "action", "setRollOn" }, { "on", true } });
        check(r.files.texts.count("rollon.json") == 0 && r.state().at("rollOn").at("on") == true, "the switch alone is stored, or not taken");
        check(refused({ { "action", "toggleRollOn" } }) && refused({ { "action", "toggleRollOn" }, { "part", "drums" } }) && refused({ { "action", "toggleRollOn" }, { "style", "polka" } })
              && refused({ { "action", "toggleRollOn" }, { "part", "tempo" }, { "style", "funk" } }), "a toggle of nothing, or of two, is taken");
        for (const char* part : { "tempo", "style", "key", "tempo" }) r.act({ { "action", "toggleRollOn" }, { "part", part } });
        r.act({ { "action", "toggleRollOn" }, { "style", "blues" } });
        check(r.state().at("rollOn") == Json({ { "on", true }, { "keep", Json::array({ "style", "key" }) }, { "without", Json::array({ "blues" }) } }) && r.files.texts["rollon.json"].find("blues") != std::string::npos,
              "toggled: " + r.state().at("rollOn").dump());
        const auto c = r.act({ { "action", "setRollOn" }, { "keep", Json::array({ "tempo", "style" }) }, { "without", Json::array({ "country" }) } });
        check(!c.restart && !c.events, "a setting touches the song");
        const Json want = { { "on", true }, { "keep", Json::array({ "style", "tempo" }) }, { "without", Json::array({ "country" }) } };
        check(r.state().at("rollOn") == want, "the settings are " + r.state().at("rollOn").dump());
        btg::Session again(r.files);
        const auto keeps = [&](const btg::Session& session) { const Json stored = Json::parse(session.state()).value("rollOn", Json::object()); return stored.value("on", true) == false && stored.at("keep") == want.at("keep") && stored.at("without") == want.at("without"); };
        check(keeps(again), "a new start forgets the choice");
        for (btg::Session* session : { &again, &r.session }) { // the page's first action, and a page that loads anew while it is on
            session->apply(R"({"action":"start","variant":9})");
            check(keeps(*session), "the page's start forgets the choice, or leaves it on");
        }
        r.files.texts["rollon.json"] = R"({"keep":["tempo","polka",7],"without":"funk"})";
        btg::Session other(r.files);
        check(Json::parse(other.state()).at("rollOn").at("keep") == Json::array({ "tempo" }) && Json::parse(other.state()).at("rollOn").at("without").empty(), "unknown names in the file are taken");
        r.files.texts["rollon.json"] = "no json";
        btg::Session damaged(r.files);
        check(!Json::parse(damaged.state()).contains("rollOn"), "a damaged file is taken for settings");
    }
    { // a file that cannot be read is not written over, one that cannot be written loses nothing of the session
        Files files;
        files.locked = "rollon.json";
        btg::Session session(files);
        session.apply(R"({"action":"setRollOn","keep":["key"]})");
        check(Json::parse(session.state()).at("rollOn").at("keep") == Json::array({ "key" }) && files.texts.count("rollon.json") == 0, "an unreadable file is written over, or the choice is lost");
        Files full;
        btg::Session kept(full);
        full.failWrites = true;
        kept.apply(R"({"action":"setRollOn","keep":["key"]})");
        check(Json::parse(kept.state()).at("rollOn").at("keep") == Json::array({ "key" }) && Json::parse(kept.state()).at("storage").at("mix").is_null(), "a choice that is not stored is lost, or the mixer is blamed");
    }
    std::printf("roll on: %d of %d checks wrong\n", wrong, checks);
    return wrong ? 1 : 0;
}
