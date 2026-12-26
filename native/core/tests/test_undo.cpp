// "Rückgängig" for the song (PROTOKOLL.md section 3, undo and redo): every change comes back as it was, forth as it went, a control's drag is one step.
#include <btg/session.h>

#include <nlohmann/json.hpp>

#include <cstdio>
#include <map>
#include <string>
#include <vector>

using Json = nlohmann::ordered_json;

namespace {

int wrong = 0, checks = 0;
void check(bool ok, const std::string& what) { ++checks; if (!ok) { std::printf("FAIL: %s\n", what.c_str()); ++wrong; } }

struct Files : btg::Storage {
    std::map<std::string, std::string> texts;
    std::optional<std::string> read(const std::string& name) override {
        const auto it = texts.find(name);
        return it == texts.end() ? std::nullopt : std::optional<std::string>(it->second);
    }
    bool write(const std::string& name, const std::string& text) override { texts[name] = text; return true; }
};

struct Run {
    Files files;
    btg::Session session { files };
    explicit Run(int variant = 5) { act({ { "action", "start" }, { "variant", variant } }); }
    btg::Session::Change act(const Json& a) { return session.apply(a.dump()); }
    btg::Session::Change undo() { return act({ { "action", "undo" } }); }
    btg::Session::Change redo() { return act({ { "action", "redo" } }); }
    std::string song() const { // all that is the song's: the state without the notices of the moment
        Json s = Json::parse(session.state());
        for (const char* f : { "errors", "resumed", "legacy", "notice", "refusals", "rollNote", "last", "storage", "canRollBack" }) s.erase(f);
        return s.dump() + session.track() + session.sound() + session.tuning();
    }
    size_t split() const { const Json t = Json::parse(session.track()); size_t n = 0; for (const Json& b : t.at("bars")) n += b.contains("change"); return n; }
};

const std::vector<Json> CHANGES { // one of each kind, each on the song the one before left
    { { "action", "setRoot" }, { "root", "D" }, { "from", "play" } },
    { { "action", "setStyle" }, { "style", "reggae" }, { "from", "play" } },
    { { "action", "newVariant" }, { "variant", 77 } },
    { { "action", "setTempo" }, { "bpm", 91 }, { "from", "play" } },
    { { "action", "addChord" }, { "root", "D" }, { "quality", "min" } },
    { { "action", "setMeter" }, { "meter", "3/4" } },
    { { "action", "setFormTemplate" }, { "template", "off" } },
    { { "action", "toggleMute" }, { "layer", "bass" } },
    { { "action", "setLevel" }, { "channel", "drums" }, { "value", 40 } },
    { { "action", "setPan" }, { "layer", "chords" }, { "value", -30 } },
    { { "action", "setVoice" }, { "layer", "bass" }, { "id", "modeld" }, { "variant", "mono" } },
    { { "action", "setTimbre" }, { "group", "drums" }, { "field", "room" }, { "value", 90 } },
    { { "action", "surprise" }, { "variant", 12 }, { "style", 0.5 }, { "tempo", 0.3 }, { "scale", 0.7 }, { "root", 0.5 } },
    { { "action", "setStyle" }, { "style", "synthwave" }, { "from", "play" } }, // a style with a tempo of its own for one of its ways
    { { "action", "setTempo" }, { "bpm", 101 }, { "from", "play" } },
    { { "action", "rollOn" }, { "variant", 40 }, { "style", 0.2 }, { "tempo", 0.3 }, { "scale", 0.7 }, { "root", 0.5 } },
};

} // namespace

int main() {
    try {
        { // back through every change, and forth again
            Run r;
            check(!r.session.canUndo() && !r.session.canRedo(), "a new song has nothing to take back");
            std::vector<std::string> songs { r.song() };
            for (const Json& a : CHANGES) {
                r.act(a);
                check(r.song() != songs.back(), "the test's action changes nothing: " + a.dump());
                songs.push_back(r.song());
            }
            for (size_t i = CHANGES.size(); i-- > 0;) { r.undo(); check(r.song() == songs[i], "not as before " + CHANGES[i].dump()); }
            check(!r.session.canUndo() && r.session.canRedo(), "the song's first state still has a step before it");
            r.undo();
            check(r.song() == songs.front(), "undo without a step changes the song");
            for (size_t i = 0; i < CHANGES.size(); ++i) { r.redo(); check(r.song() == songs[i + 1], "not again as after " + CHANGES[i].dump()); }
            check(r.session.canUndo() && !r.session.canRedo(), "the last state still has a step after it");
        }
        { // the audit's case: 4/4 to 3/4 and back loses the split bars; what the player hears
            Run r;
            r.act({ { "action", "setProgressionCount" }, { "count", 1 } });
            r.act({ { "action", "addChord" }, { "root", "A" }, { "quality", "min" } }); // a whole bar at the end, whatever was rolled
            r.act({ { "action", "addChord" }, { "root", "C" }, { "quality", "maj" }, { "half", true } });
            const size_t split = r.split();
            r.act({ { "action", "setMeter" }, { "meter", "3/4" } });
            r.act({ { "action", "setMeter" }, { "meter", "4/4" } });
            check(split > 0 && r.split() == 0, "the metre no longer takes the split bars away: the check is void");
            const auto other = r.undo();
            check(other.restart && other.inPlace, "another metre does not start anew at the bar that plays");
            r.undo();
            check(r.split() == split, "the split bars do not come back");
            r.act({ { "action", "setRhythmKnob" }, { "knob", "complexity" }, { "value", 90 } });
            const auto same = r.undo();
            check(same.events && same.sound && !same.restart && !same.style, "a knob's step starts the song anew");
            r.act({ { "action", "setTempo" }, { "bpm", 133 }, { "from", "play" } });
            check(r.undo().tempo, "the tempo's step does not reach the transport");
            r.act({ { "action", "toggleMute" }, { "layer", "bass" } });
            check(r.undo().mix, "a mute's step does not reach the mixer");
        }
        { // the band begins anew with another style, and only then: a knob of the rhythm or the form sends song and sound too, and their notes play on
            Run r;
            const auto change = [&](const Json& a) { return r.session.apply(a.dump()); };
            const auto style = change({ { "action", "setStyle" }, { "style", "reggae" }, { "from", "play" } });
            check(style.style && style.events && style.sound, "another style is not one");
            for (const Json& a : std::vector<Json> { { { "action", "setRhythmKnob" }, { "knob", "complexity" }, { "value", 12 } }, { { "action", "setFormFeel" }, { "knob", "dynamics" }, { "value", 33 } } }) {
                const auto c = change(a);
                check(c.sound && c.events && !c.style, "no style of its own: " + a.dump());
            }
            r.undo(); r.undo();
            check(r.undo().style && r.redo().style, "a style taken back and made again is not one");
        }
        { // the mixer is stored as it is shown
            Run r;
            r.act({ { "action", "setLevel" }, { "channel", "drums" }, { "value", 80 } });
            const std::string stored = r.files.texts["mix.json"];
            r.act({ { "action", "setLevel" }, { "channel", "bass" }, { "value", 20 } });
            check(r.undo().mix && r.files.texts["mix.json"] == stored, "the mixer's step is not stored");
        }
        { // a drag is one step, until the hand rests
            Run r;
            const std::string before = r.song();
            for (int v : { 10, 30, 60 }) r.act({ { "action", "setTimbre" }, { "group", "drums" }, { "field", "room" }, { "value", v } });
            const std::string dragged = r.song();
            r.session.endStep();
            for (int v : { 70, 95 }) r.act({ { "action", "setTimbre" }, { "group", "drums" }, { "field", "room" }, { "value", v } });
            r.undo();
            check(r.song() == dragged, "a second drag of the same knob is not a step of its own");
            r.undo();
            check(r.song() == before && !r.session.canUndo(), "a drag is more than one step");
            r.act({ { "action", "setTimbre" }, { "group", "drums" }, { "field", "room" }, { "value", 10 } });
            r.act({ { "action", "setRhythmKnob" }, { "knob", "loose" }, { "value", 77 } });
            r.undo(); r.undo();
            check(r.song() == before && !r.session.canUndo(), "two knobs are not two steps");
            for (int v : { 20, 90 }) r.act({ { "action", "setFormFeel" }, { "knob", "structure" }, { "value", v } });
            r.act({ { "action", "releaseStructure" } });
            r.undo();
            check(r.song() == before && !r.session.canUndo(), "letting go of the structure's knob is a step beside its drag");
            for (int v : { 20, 90 }) r.act({ { "action", "setFormFeel" }, { "knob", "structure" }, { "value", v } });
            r.session.endStep(); // the hand holds still before it lets go
            r.act({ { "action", "releaseStructure" } });
            r.undo();
            check(r.song() == before && !r.session.canUndo(), "letting go of the structure's knob after a rest is a step of its own");
            const std::string level = r.song();
            r.act({ { "action", "editPart" }, { "field", "level" }, { "value", -9 } });
            const std::string first = r.song();
            r.act({ { "action", "selectPart" }, { "index", 1 } });
            r.act({ { "action", "editPart" }, { "field", "level" }, { "value", -9 } });
            r.undo();
            check(r.song() != level, "the levels of two parts are one step");
            r.undo();
            check(first != level && r.song() == level, "the first part's level does not come back");
            r.act({ { "action", "setVoice" }, { "layer", "bass" }, { "id", "modeld" }, { "variant", "mono" } });
            const std::string synth = r.song();
            const Json values = Json::parse(r.session.state()).at("synths").at("bass").at("values");
            for (const char* key : { "kbd1", "kbd2" }) r.act({ { "action", "setSynthValue" }, { "layer", "bass" }, { "key", key }, { "value", !values.at(key).get<bool>() } });
            check(r.song() != synth, "the keyboard tracking stays as it was: the check is void");
            r.undo();
            check(r.song() == synth, "the keyboard tracking's one choice is two steps");
            r.undo();
            for (int v : { 200, 100 }) r.act({ { "action", "newVariant" }, { "variant", v } });
            r.undo();
            check(Json::parse(r.session.track()).at("seed") == 200, "two rolled variants are one step");
        }
        { // what is no step, and what ends the way
            Run r;
            r.act({ { "action", "selectPart" }, { "index", 1 } });
            r.act({ { "action", "rememberSession" }, { "bar", 0 }, { "at", 7 } });
            r.act({ { "action", "profileSelect" }, { "key", "factory" } });
            r.act({ { "action", "setNamLibrary" }, { "entries", Json::array() } });
            r.act({ { "action", "setRichness" }, { "value", 100 }, { "remembered", true } }); // the page's own, after it loaded
            check(!r.session.canUndo(), "what leaves the song alone is a step");
            r.act(CHANGES[0]); r.act(CHANGES[1]);
            r.undo();
            r.act({ { "action", "selectPart" }, { "index", 0 } });
            check(r.session.canRedo(), "choosing a part ends the way forth");
            r.act(CHANGES[3]);
            check(!r.session.canRedo(), "a new change leaves the way forth");
            r.act({ { "action", "start" }, { "variant", 6 } });
            check(!r.session.canUndo() && !r.session.canRedo(), "the start of a session keeps steps of the one before");
            for (int v = 1; v <= 70; ++v) r.act({ { "action", "newVariant" }, { "variant", v } });
            int steps = 0;
            while (r.session.canUndo() && steps < 100) { r.undo(); ++steps; }
            check(steps == 50, "not 50 steps kept, but " + std::to_string(steps));
        }
        { // "Weiterwürfeln": its settings are none of the song's, a song that followed is a step like any other
            Run r;
            const std::string first = r.song();
            r.act({ { "action", "setRollOn" }, { "on", true }, { "without", { "funk" } } });
            check(!r.session.canUndo(), "the settings of the rolling on are a step");
            const Json roll { { "action", "rollOn" }, { "variant", 40 }, { "style", 0.2 }, { "tempo", 0.3 }, { "scale", 0.7 }, { "root", 0.5 } };
            const auto style = [&] { return Json::parse(r.session.state()).at("style").get<std::string>(); };
            const auto settings = [&] { return Json::parse(r.session.state()).at("rollOn"); };
            const std::string one = style();
            r.act(roll);
            const std::string two = style();
            r.act({ { "action", "setRollOn" }, { "keep", { "tempo" } } });
            const Json now = settings();
            r.undo();
            check(one != two && style() == one && settings() == now, "undo of a song that followed: " + style() + ", " + settings().dump());
            r.act({ { "action", "rollBack" } });
            check(style() == two, "after undo the arrow of the rolling on does not lead forward to the song taken back");
        }
        { // closing the app: songs that only the dice made are nothing the user did, whichever of them undo and redo lead to
            const Json one { { "action", "newVariant" }, { "variant", 40 } }, two { { "action", "newVariant" }, { "variant", 41 } }, tempo { { "action", "setTempo" }, { "bpm", 77 }, { "from", "play" } };
            const Json undo { { "action", "undo" } }, redo { { "action", "redo" } }, back { { "action", "rollBack" } };
            const Json next { { "action", "rollOn" }, { "variant", 42 }, { "style", 0.2 }, { "tempo", 0.3 }, { "scale", 0.7 }, { "root", 0.5 } };
            const std::vector<std::pair<std::vector<Json>, bool>> ways {
                { { one, undo }, false }, { { one, undo, redo }, false }, { { one, two, undo, undo, redo }, false }, { { one, undo, two }, false }, { { next, back }, false },
                { { tempo }, true }, { { tempo, undo }, false }, { { tempo, undo, redo }, true }, { { tempo, one, undo }, true }, { { one, tempo, undo, undo }, false }, { { tempo, one }, true },
            };
            for (const auto& [way, kept] : ways) {
                Run r;
                for (const Json& a : way) r.act(a);
                r.act({ { "action", "rememberChanges" }, { "bar", 0 }, { "at", 9 } });
                check(r.files.texts.count("session.json") == (kept ? 1u : 0u), std::string(kept ? "lost: " : "remembered though nobody changed it: ") + Json(way).dump());
            }
        }
        for (const bool again : { false, true }) { // a layer switched by hand stays so in the songs that follow, one whose switching was taken back does not
            Run r, twin;
            const Json mute { { "action", "toggleMute" }, { "layer", "pad" } };
            r.act(mute);
            r.undo();
            if (again) { r.redo(); twin.act(mute); }
            for (int i = 0; i < 12; ++i) {
                const Json roll { { "action", "rollOn" }, { "variant", 50 + i }, { "style", (i * 5 % 11) / 11.0 }, { "tempo", 0.3 }, { "scale", 0.7 }, { "root", 0.5 } };
                r.act(roll); twin.act(roll);
                check(r.song() == twin.song(), std::string("song ") + std::to_string(i) + " after a mute taken back" + (again ? " and brought again" : "") + " is another one");
            }
        }
        { // what lies beside the song: a synth preset's name is the list's, the amps of a library that comes late stay
            Run r;
            r.act({ { "action", "setVoice" }, { "layer", "bass" }, { "id", "modeld" }, { "variant", "mono" } });
            r.act({ { "action", "saveSynthPreset" }, { "layer", "bass" }, { "name", "Old" } });
            const Json saved = Json::parse(r.session.state()).at("synths").at("bass").at("preset");
            r.act(CHANGES[0]);
            r.act({ { "action", "renameSynthPreset" }, { "id", saved.at("id") }, { "name", "New" } });
            r.undo();
            check(saved.at("name") == "Old" && Json::parse(r.session.state()).at("synths").at("bass").at("preset").at("name") == "New", "undo brings a renamed preset's old name back");
        }
        { // the profile window stays as it is, its own step too
            Run r;
            r.act(CHANGES[0]);
            r.act({ { "action", "saveProfile" }, { "name", "Mine" }, { "folder", nullptr }, { "parts", { "harmony", "style" } }, { "id", "p1" } });
            const std::string window = r.session.profiles();
            r.undo();
            check(r.session.profiles() == window && window.find("Mine") != std::string::npos, "the song's step touches the profiles");
        }
    } catch (const std::exception& error) { std::printf("FAIL: threw: %s\n", error.what()); ++wrong; }
    std::printf("undo: %d of %d checks wrong\n", wrong, checks);
    return wrong || checks == 0 ? 1 : 0;
}
