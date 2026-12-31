#include "PluginProcessor.h"
#include "SongSound.h"

#include <btg/analysis.h>
#ifdef BTG_BEAT_MODEL
#include <btg/beat_model.h>
#endif
#include <btg/decode.h>
#include <btg/generator.h>
#include <btg/pack.h>
#include <btg_platform/system_audio.h>

#include <cmath>
#include <filesystem>

juce::AudioProcessorEditor* createBackingtrackEditor (BackingtrackProcessor&); // PluginEditor.cpp

// Part of the name under which an analysis is kept: raise it whenever the analysis reads tracks differently.
static const char* const analysisVersion = "2026-11-18a";

static juce::AudioProcessorValueTreeState::ParameterLayout createParameters() {
    using Float = juce::AudioParameterFloat;
    return {
        // Fader position as in the web mixer: gain is the square, 1 = unchanged.
        std::make_unique<Float>(juce::ParameterID { "master", 1 }, "Master", juce::NormalisableRange<float> (0.0f, 1.0f), 1.0f),
    };
}

BackingtrackProcessor::BackingtrackProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("track loader"),
      parameters (*this, nullptr, "state", createParameters()) {
    engine.setPackSource ([this] (const std::string& id) { return pack (id); });
    // PROTOKOLL.md section 2 and 7: after the session is built, always `start` with a variant the shell draws (rollVariant: 1 to 9999); the engine follows
    const auto start = "{\"action\":\"start\",\"variant\":" + std::to_string (juce::Random::getSystemRandom().nextInt ({ 1, 10000 })) + "}";
    loader.addJob ([this, start] { const auto library = namStart(); act (start, [] (const Answer&) {}); act (library, [] (const Answer&) {}); }); // the page is not there yet: it asks with `sync`
}

// ---------- the session (PROTOKOLL.md section 7) ----------

namespace {

juce::var parsed (const std::string& text) { return juce::JSON::parse (juce::String::fromUTF8 (text.data(), static_cast<int> (text.size()))); }
const char* const layerIds[] = { "drums", "bass", "chords", "pad", "lead", "percussion" }; // order of btg::Engine::Layer
constexpr int NEXT_BARS = 4; // "Weiterwürfeln": so many bars before its end the song that comes is announced
constexpr double leadSeconds = 0.15; // the lead of every start of the generator (playFrom's shortcut), of a preview too

// what stop() remembers in the web (app.js 154): the session at the bar that plays, at the time of the app's clock
std::string remembered (int bar, const char* action = "rememberSession") { // rememberChanges: only a song the user changed
    return "{\"action\":\"" + std::string (action) + "\",\"bar\":" + std::to_string (bar) + ",\"at\":" + std::to_string (juce::Time::currentTimeMillis()) + "}";
}

} // namespace

BackingtrackProcessor::~BackingtrackProcessor() {
    for (int waited = 0; loader.getNumJobs() > 0 && waited < 2000; waited += 10) juce::Thread::sleep (10); // the user's last changes, still in the queue
    loader.removeAllJobs (true, 10000);
    stopThread (10000);
    if (stopTransport()) return; // the app closes: the web's pagehide remembers the session that plays
    const juce::ScopedLock lock (sessionLock);
    try { session.apply (remembered (static_cast<int> (parsed (session.position (cursor))["bar"]), "rememberChanges")); } catch (const std::exception&) {}
}

// The session's texts the engine gets, read under the lock and used outside it.
struct BackingtrackProcessor::Texts { std::string track, sound, tuning, state; std::vector<std::pair<uint64_t, std::string>> nams = {}; };

// Under sessionLock: the NAM models the tuning names (amp/<layer> "nam") that the collection has (playable), with their texts; a text is read once (the id
// is its hash). One the collection no longer has is left out: the engine forgets it (WaveRenderer::giveNams) and plays the preset.
std::vector<std::pair<uint64_t, std::string>> BackingtrackProcessor::namsOf (const std::string& tuning) {
    std::vector<std::pair<uint64_t, std::string>> out;
    for (const uint64_t id : btg::Engine::namModelsOf (tuning)) {
        const auto& entries = namLibrary.entries();
        if (std::none_of (entries.begin(), entries.end(), [id] (const NamEntry& e) { return e.id == id && e.playable; })) continue;
        auto known = namTexts.find (id);
        if (known == namTexts.end()) {
            auto text = namLibrary.text (id);
            if (! text) continue; // gone since the reading: the preset plays
            known = namTexts.emplace (id, std::move (*text)).first;
        }
        out.emplace_back (id, known->second);
    }
    return out;
}

// ---------- the NAM collection (NamLibrary.h, PROTOKOLL.md section 7) ----------

namespace {
const char* const namFolderFile = "nam-folder.json"; // the folder the user chose, beside the session's files: { "folder": path }
const char* const namCacheFile = "nam-cache.json";   // what the readings learned of the files (NamLibrary::cacheText): a start reads only new ones
juce::File defaultNamFolder() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Backingtrack Generator").getChildFile ("NAM-Profile"); }
juce::String jsonOf (const juce::var& v) { return juce::JSON::toString (v, true); }
} // namespace

std::string BackingtrackProcessor::namStart() {
    {
        const juce::ScopedLock lock (sessionLock);
        juce::File folder (juce::SystemStats::getEnvironmentVariable ("BTG_NAM_DIR", {})); // the tests' folder
        if (folder == juce::File()) {
            try {
                if (const auto chosen = storage.read (namFolderFile)) folder = juce::File (juce::JSON::parse (juce::String::fromUTF8 (chosen->data(), static_cast<int> (chosen->size())))["folder"].toString());
            } catch (const std::exception&) {}
        }
        if (folder == juce::File()) {
            folder = defaultNamFolder();
            folder.createDirectory(); // only the default one is made: a chosen folder that is missing stays missing (a drive that is not there)
        }
        namLibrary.setFolder (folder);
        try {
            if (const auto cache = storage.read (namCacheFile)) namLibrary.loadCache (*cache);
        } catch (const std::exception&) {}
        try {
            if (const auto index = storage.read ("nam.json")) {
                const auto left = namLibrary.migrate (FileStorage::defaultFolder(), *index);
                if (! left.empty()) namLibrary.alsoRead (FileStorage::defaultFolder(), *index); // they still play; the next start tries again
            }
        } catch (const std::exception&) {}
        namLibrary.scan();
        keepNamCache();
        return namEntries();
    }
}

std::string BackingtrackProcessor::namEntries() {
    juce::Array<juce::var> entries;
    for (const auto& e : namLibrary.entries()) {
        auto* o = new juce::DynamicObject();
        o->setProperty ("path", e.path);
        o->setProperty ("id", juce::String (static_cast<juce::int64> (e.id)));
        o->setProperty ("name", e.name);
        o->setProperty ("group", e.group);
        o->setProperty ("arch", e.arch);
        o->setProperty ("playable", e.playable);
        if (e.playable) o->setProperty ("sound", juce::Array<juce::var> { e.sound[0], e.sound[1], e.sound[2] });
        entries.add (juce::var (o));
    }
    auto* a = new juce::DynamicObject();
    a->setProperty ("action", "setNamLibrary");
    a->setProperty ("entries", entries);
    return jsonOf (juce::var (a)).toStdString();
}

std::string BackingtrackProcessor::namCommand (const juce::var& message, const std::function<void (const Answer&)>& answered) {
    const auto type = message["type"].toString();
    juce::Result result = juce::Result::ok();
    uint64_t id = 0;
    bool existed = false;
    std::string entries, chosen, tags = "[]";
    auto* event = new juce::DynamicObject();
    const juce::var out (event);
    {
        const juce::ScopedLock lock (sessionLock);
        if (type == "namAdd") {
            const auto text = message["text"].toString().toStdString();
            result = namLibrary.add (text, message["name"].toString(), message["group"].toString(), id, existed);
            // the first tags: from TONE3000's (tagNames) and the name (the session takes them only for a profile without tags)
            tags = message["tags"].isArray() ? juce::JSON::toString (message["tags"], true).toStdString() // the recommended amps: the list's tags
                                             : session.namTagsOf (juce::JSON::toString (message["tagNames"].isArray() ? message["tagNames"] : juce::var (juce::Array<juce::var>()), true).toStdString(),
                                                                  message["name"].toString().toStdString());
        } else if (type == "namRename") result = namLibrary.rename (message["path"].toString(), message["name"].toString());
        else if (type == "namMove") result = namLibrary.move (message["path"].toString(), message["group"].toString());
        else if (type == "namDelete") result = namLibrary.remove (message["path"].toString());
        else if (type == "namGroupAdd") result = namLibrary.addGroup (message["name"].toString());
        else if (type == "namFolderSet") {
            const juce::File folder (message["path"].toString());
            namLibrary.setFolder (folder);
            auto* f = new juce::DynamicObject();
            f->setProperty ("folder", folder.getFullPathName());
            storage.write (namFolderFile, jsonOf (juce::var (f)).toStdString());
        }
        const auto read = namLibrary.scan(); // namList, and after any change: what the folder holds now
        keepNamCache();
        if (result.wasOk() && type != "namAdd" && type != "namRename" && type != "namMove" && type != "namDelete" && type != "namGroupAdd") result = read;
        event->setProperty ("folder", namLibrary.folder().getFullPathName());
        event->setProperty ("groups", namLibrary.groups());
        event->setProperty ("missing", ! namLibrary.folder().isDirectory());
        if (result.failed()) event->setProperty ("error", result.getErrorMessage());
        if (type == "namAdd" && result.wasOk()) {
            const auto& all = namLibrary.entries();
            const auto e = std::find_if (all.begin(), all.end(), [id] (const NamEntry& n) { return n.id == id; });
            auto* added = new juce::DynamicObject();
            added->setProperty ("id", juce::String (static_cast<juce::int64> (id)));
            added->setProperty ("existed", existed);
            added->setProperty ("name", e != all.end() ? e->name : juce::String());
            event->setProperty ("added", juce::var (added));
            const auto proposed = juce::JSON::parse (juce::String (tags));
            if (message["layer"].isString() || message["origin"].isObject() || proposed.size() > 0) {
                auto* a = new juce::DynamicObject();
                a->setProperty ("action", "addNam");
                a->setProperty ("id", juce::String (static_cast<juce::int64> (id)));
                if (message["layer"].isString() && message["layer"].toString().isNotEmpty()) a->setProperty ("layer", message["layer"]);
                if (message["origin"].isObject()) a->setProperty ("origin", message["origin"]);
                if (proposed.size() > 0) a->setProperty ("tags", proposed);
                chosen = jsonOf (juce::var (a)).toStdString();
            }
        }
        entries = namEntries();
    }
    act (entries, answered);
    if (! chosen.empty()) act (chosen, answered);
    return jsonOf (out).toStdString();
}

void BackingtrackProcessor::keepNamCache() {
    if (namLibrary.takeCacheChanged()) storage.write (namCacheFile, namLibrary.cacheText());
}

juce::String BackingtrackProcessor::namKnownTone (const juce::String& toneId) {
    const juce::ScopedLock lock (sessionLock);
    return juce::String (session.namWithTone (toneId.toStdString()));
}

juce::File BackingtrackProcessor::namFolder() const {
    const juce::ScopedLock lock (sessionLock);
    return namLibrary.folder();
}

int BackingtrackProcessor::barPlaying() {
    // the web's state.current: null until the first bar of a start (the lead), but at once after a restart in place
    if (! sessionPlays || ! transport.playing() || (transport.standing() && ! barInLead)) return -1;
    return static_cast<int> (parsed (session.position (transport.beats()))["bar"]);
}

BackingtrackProcessor::Followed BackingtrackProcessor::act (std::string action, const std::function<void (const Answer&)>& answered) {
    const juce::var given = parsed (action);
    const bool resume = given["action"].toString() == "resume";
    btg::Session::Change c;
    Texts t;
    Answer answer;
    bool newLanes = false, hadLast = false;
    int bar = -1, number = 0;
    {
        const juce::ScopedLock lock (sessionLock);
        bar = barPlaying();
        if (resume && given.isObject()) { // "Weitermachen": the shell says whether a bar plays (PROTOKOLL.md section 7)
            hadLast = ! parsed (session.state())["last"].isVoid();
            juce::var playing;
            if (bar >= 0) {
                playing = new juce::DynamicObject();
                playing.getDynamicObject()->setProperty ("bar", bar);
                playing.getDynamicObject()->setProperty ("at", juce::Time::currentTimeMillis());
            }
            given.getDynamicObject()->setProperty ("playing", playing);
            action = juce::JSON::toString (given, true).toStdString();
        }
        // a control that rested for a second: its next move is a step of its own for "Rückgängig"
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastAction > 1000) session.endStep();
        lastAction = now;
        c = session.apply (action);
        if (c.restart && ! resume && bar >= 0) session.apply (remembered (bar)); // restartIfPlaying stops first, and stop() remembers
        t = { session.track(), session.sound(), session.tuning(), session.state() };
        t.nams = namsOf (t.tuning);
        if (const auto key = btg::laneKey (t.track); key != lanesKey) {
            lanesKey = key;
            newLanes = true;
            ++lanesNumber;
        }
        number = lanesNumber;
        answer = { t.state, c.profiles ? session.profiles() : std::string(), c, number, session.derived(), {}, session.canUndo(), session.canRedo() };
    }
    answered (answer);

    const bool sounds = c.events || c.sound || c.voices || c.tempo || c.mix || c.restart; // what sounds changed: the waveform anew
    if (sounds) wave.halt();
    Followed f = follow (c, t, given, bar, hadLast); // the engine first: what is heard waits for nothing else
    if (newLanes) { // the number the answer named always comes with its lanes: an empty list when the song cannot be built (the web draws an empty lane, tuning.js 93)
        Lanes lanes { "[]", static_cast<double> (parsed (t.track)["bpm"]), number };
        try {
            const auto song = btg::songOf (t.track);
            lanes.json = btg::eventsJson (song->events);
            for (const int beats : song->barBeats) lanes.beats += beats;
            lanes.tail = SongSound::tailSeconds (t.tuning);
        } catch (const std::exception& e) { if (f.failed.isEmpty()) f.failed = e.what(); }
        f.lanes = lanes;
        const juce::ScopedLock lock (sessionLock);
        lastLanes = std::move (lanes);
    }
    if (sounds) wave.render ({ t.track, t.sound, t.tuning, t.state, t.nams });
    return f;
}

// Loader thread: the engine and the transport after an action (`given`) that changed c. bar: the one that played, hadLast: "Weitermachen" had a song to restore
BackingtrackProcessor::Followed BackingtrackProcessor::follow (const btg::Session::Change& c, const Texts& t, const juce::var& given, int bar, bool hadLast) {
    Followed f;
    const bool resume = given["action"].toString() == "resume";
    const juce::var state = parsed (t.state), sessionTrack = parsed (t.track);
    const auto bpm = static_cast<double> (sessionTrack["bpm"]);
    try {
        const bool playing = songPlays();
        const bool counting = playing && countClicks > 0 && transport.playing() && transport.standing(); // asked before the engine is given the song, which can take longer than the count
        const double place = transport.beats();
        rollsOn = static_cast<bool> (state["rollOn"]["on"]);
        if (! songPlays()) sessionPlays = false; // switched off between two songs: that was the last one, switching on again does not go on with it
        loopBars = juce::jmax (1, static_cast<int> (state["loopBars"]));
        if (c.events || c.restart) endPreview(); // an action that asks for new events or a restart ends a preview (another one plays on, with its mutes)
        if (c.restart) {
            everything (t);
            f.status = engine.voiceStatus();
            if (resume) playFrom (btg::barStart (t.track, static_cast<int> (state["resumed"]["bar"])), bpm, false, // in any case, at the bar it restored
                                   (bool) given["countIn"] ? countOf (bpm) : btg::CountIn());
            else if (counting) playFrom (place < engine.lengthBeats() ? place : 0.0, bpm, false, countOf (bpm)); // counted anew, for the song as it is now
            else if (playing) {
                const bool inPlace = c.inPlace && bar >= 0; // with no bar yet the web's state.current is null: from bar 1
                playFrom (btg::barStart (t.track, inPlace ? bar % loopBars : 0), bpm, inPlace);
            }
            return f;
        }
        if (resume && hadLast && playing) { // it did not restore: the web stopped before applyParts (app.js 229)
            transport.stop();
            sessionPlays = false;
        }
        if (c.sound && c.events) engine.setSong (t.track, t.sound, t.tuning, t.nams, c.style); // all of it at the same moment; only another style begins anew
        else if (c.sound) {
            engine.setSound (t.sound);
            WaveRenderer::giveNams (engine, t.nams);
            engine.setTuning (t.tuning);
        }
        if (c.events && ! c.sound) engine.setTrack (t.track); // with the track's voices
        else if (c.voices && ! c.events) engine.setVoices (juce::JSON::toString (sessionTrack["voices"], true).toStdString());
        if (c.events || c.voices) f.status = engine.voiceStatus();
        if (c.tempo) {
            transport.setTempo (bpm);
            if (counting) playFrom (place, bpm, false, countOf (bpm)); // the clicks in the new tempo, from the first one
        }
        if (c.mix) mix (state);
        armEnd (transport.beats()); // the mode may have been switched
    } catch (const std::exception& e) {
        f.failed = e.what();
        f.status = engine.voiceStatus();
    }
    return f;
}

// start() of the web (app.js 121-151): the track with its fine values and its sound, the mixer
void BackingtrackProcessor::everything (const Texts& t) {
    engine.setSong (t.track, t.sound, t.tuning, t.nams);
    mix (parsed (t.state));
}

void BackingtrackProcessor::mix (const juce::var& state) {
    const auto& levels = state["mix"];
    if (auto* parameter = parameters.getParameter ("master")) parameter->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, static_cast<float> (levels["master"])));
    for (int l = 0; l < btg::Engine::layerCount; ++l) {
        const auto layer = static_cast<btg::Engine::Layer> (l);
        const juce::Identifier id (layerIds[l]);
        engine.setLevel (layer, static_cast<float> (levels[id]));
        engine.setPan (layer, static_cast<float> (state["pan"][id]));
        // while a preview was started, its track's layers mute: the chord instrument sounds although its layer is off in the song
        engine.setMuted (layer, ! static_cast<bool> ((previewLayers.isObject() ? previewLayers : state["track"]["layers"])[id]));
    }
}

void BackingtrackProcessor::giveCount (const btg::CountIn& count) {
    countEvery = count.every;
    countLast = count.last;
    countClicks = count.clicks;
}

void BackingtrackProcessor::playFile (double from, bool counted) {
    endPreview();
    playsFile = true; // the page sets and clears the loop itself
    sessionPlays = false;
    const auto song = trackState();
    btg::CountIn count;
    if (counted) { // by the beats as the user counts them (his corrections)
        std::vector<std::vector<double>> bars;
        if (const auto shown = parsed (correctionsNow().view)["view"]["bars"]; const auto* list = shown.getArray())
            for (const auto& bar : *list) {
                auto& beats = bars.emplace_back();
                if (const auto* times = bar["beats"].getArray()) for (const auto& beat : *times) beats.push_back (static_cast<double> (beat));
            }
        const auto found = parsed (song.analysis.toStdString());
        count = btg::atSpeed (btg::countIn (bars, found["meter"].toString().toStdString(), static_cast<int> (found["beatsPerBar"]), from), fileRate);
    }
    giveCount (count);
    transport.play (from, 60.0 * fileRate, count.lead(), song.seconds); // one beat = one second of the track; it stops at the end
}

void BackingtrackProcessor::seek (double beats) {
    if (playsFile && transport.playing() && transport.standing()) playFile (beats, true); // still counted in: counted anew, for the beats there
    else transport.seek (beats);
}

// the transport plays the session's song from `beats` (a bar's start: the core's barStart, which throws for a bar it does not know), after the web's lead of 0.15 s
// shortcut: every start of the generator is delayed by the web version's 0.15 s (play.js LEAD at the tag web-final), during which the clock stands and the sum's
// compressors settle on silence, upgrade: when a start must sound at once, age the chain's state by that time instead (a loaded file has none).
void BackingtrackProcessor::playFrom (double beats, double bpm, bool inPlace, const btg::CountIn& count) {
    playsFile = false;
    transport.setLoop (0.0, 0.0);
    {
        const juce::ScopedLock lock (sessionLock);
        barInLead = inPlace;
    }
    sessionPlays = true;
    giveCount (count);
    transport.play (beats, bpm, leadSeconds + count.lead());
    armEnd (beats);
}

void BackingtrackProcessor::armEnd (double beats) {
    if (! sessionPlays || ! transport.playing()) return;
    const double length = engine.lengthBeats();
    const double end = (std::floor (beats / length) + 1.0) * length; // the clock runs on through the repeats
    songEnd = end;
    nextFrom = end - NEXT_BARS * length / loopBars;
    transport.setEnd (rolls() ? end : 0.0);
}

BackingtrackProcessor::Followed BackingtrackProcessor::rollNext (const std::string& action, const std::function<void (const Answer&)>& answered) {
    if (! songEnded()) return {}; // stopped, switched off or started anew since the clock stood
    cursor = 0.0; // the place chosen in the song before is none of the next one's
    Followed f = act (action, answered);
    if (! transport.playing()) sessionPlays = false; // it could not be built: stopped, with the failure in the strip
    return f;
}

std::string BackingtrackProcessor::nextSong (const std::string& action) {
    struct Nowhere : btg::Storage {
        std::optional<std::string> read (const std::string&) override { return std::nullopt; }
        bool write (const std::string&, const std::string&) override { return true; }
    } nowhere;
    WaveRenderer::Song texts;
    const auto copy = copySession (nowhere, texts);
    copy->apply (action);
    const juce::var state = parsed (copy->state());
    btg::Engine reader; // pack() keeps what it reads
    reader.setPackSource ([this] (const std::string& id) { return pack (id); });
    reader.setVoices (juce::JSON::toString (state["track"]["voices"], true).toStdString());
    auto* next = new juce::DynamicObject();
    next->setProperty ("style", state["style"]);
    next->setProperty ("root", state["track"]["key"]["root"]);
    next->setProperty ("scale", state["scale"]);
    next->setProperty ("bpm", state["track"]["bpm"]);
    return juce::JSON::toString (juce::var (next), true).toStdString();
}

btg::CountIn BackingtrackProcessor::countOf (double bpm) const { return btg::countIn (60.0 / bpm, engine.beatsPerBar()); } // of the song the engine has

BackingtrackProcessor::Followed BackingtrackProcessor::playSession (bool counted) {
    Texts t;
    {
        const juce::ScopedLock lock (sessionLock);
        t = { session.track(), session.sound(), session.tuning(), session.state() };
        t.nams = namsOf (t.tuning);
    }
    Followed f;
    try {
        endPreview();
        everything (t);
        const auto bpm = static_cast<double> (parsed (t.track)["bpm"]);
        if (cursor >= engine.lengthBeats()) cursor = 0.0; // a cursor behind the end of a shorter song: from the start
        playFrom (cursor, bpm, false, counted ? countOf (bpm) : btg::CountIn());
    } catch (const std::exception& e) {
        f.failed = e.what();
    }
    f.status = engine.voiceStatus();
    return f;
}

std::optional<BackingtrackProcessor::Answer> BackingtrackProcessor::stopTransport() {
    std::optional<Answer> answer;
    {
        const juce::ScopedLock lock (sessionLock);
        if (const int bar = barPlaying(); bar >= 0) {
            session.apply (remembered (bar));
            answer = Answer { session.state(), {}, std::nullopt, lanesNumber, session.derived(), {}, session.canUndo(), session.canRedo() };
        }
    }
    transport.stop();
    sessionPlays = false;
    endPreview();
    return answer;
}

void BackingtrackProcessor::preview (const std::string& request, int seq) {
    if (seq < 1) return; // the engine's reports could not name it
    Texts t;
    {
        const juce::ScopedLock lock (sessionLock);
        t = { session.previewTrack (request), session.sound(), session.tuning(), session.state() };
        t.nams = namsOf (t.tuning);
    }
    startPreview (t, seq);
}

// the sound sample of a NAM profile (the manager's "Anhören"): played as a preview, with its own fine values (Session::probe)
void BackingtrackProcessor::probe (const std::string& request, int seq) {
    if (seq < 1) return;
    Texts t;
    {
        const juce::ScopedLock lock (sessionLock);
        const auto sample = session.probe (request);
        t = { sample.track, sample.sound, sample.tuning, sample.state }; // its own timbre and levels: none of the song's
        t.nams = namsOf (t.tuning);
    }
    startPreview (t, seq);
}

void BackingtrackProcessor::startPreview (const Texts& t, int seq) {
    if (t.track.empty()) return;
    const juce::var track = parsed (t.track);
    playsFile = false;
    previewLayers = track["layers"]; // before everything: mix mutes by them
    everything (t);
    previewing = seq;
    transport.setLoop (0.0, 0.0); // a loop would win over the end
    giveCount ({});
    transport.play (0.0, static_cast<double> (track["bpm"]), leadSeconds, engine.lengthBeats());
}

void BackingtrackProcessor::endPreview() {
    if (! previewLayers.isObject()) return;
    transport.stop(); // what it plays is the preview, or nothing: every other start ends the preview first
    previewing = 0;
    previewLayers = juce::var();
    std::string state;
    {
        const juce::ScopedLock lock (sessionLock);
        state = session.state();
    }
    mix (parsed (state));
}

std::string BackingtrackProcessor::guideNow (const std::string& request) const {
    const juce::ScopedLock lock (sessionLock);
    return session.chordGuide (request);
}

void BackingtrackProcessor::setCursor (double beats) {
    cursor = std::max (0.0, beats);
    if (! sessionPlays || ! transport.playing()) return;
    const bool back = cursor < transport.beats(); // between the two calls the clock must not stand behind its end
    if (! back) armEnd (cursor);
    transport.seek (cursor);
    if (back) armEnd (cursor);
}

BackingtrackProcessor::Answer BackingtrackProcessor::answerNow() const {
    const juce::ScopedLock lock (sessionLock);
    return { session.state(), session.profiles(), std::nullopt, lanesNumber, session.derived(), btg::Session::tables(), session.canUndo(), session.canRedo() };
}

std::optional<BackingtrackProcessor::Lanes> BackingtrackProcessor::lanesNow() const {
    const juce::ScopedLock lock (sessionLock);
    return lastLanes;
}

std::optional<std::string> BackingtrackProcessor::positionNow (double beats) {
    const juce::ScopedTryLock lock (sessionLock);
    if (! lock.isLocked()) return std::nullopt;
    return session.position (beats);
}

std::string BackingtrackProcessor::exportNow (const std::string& key, const std::string& name) const {
    const juce::ScopedLock lock (sessionLock);
    return session.exportFile (key, name);
}

std::unique_ptr<btg::Session> BackingtrackProcessor::copySession (btg::Storage& on, WaveRenderer::Song& texts) const {
    const juce::ScopedLock lock (sessionLock);
    texts = { session.track(), session.sound(), session.tuning(), session.state() };
    texts.nams = const_cast<BackingtrackProcessor*> (this)->namsOf (texts.tuning); // the cache only: what the session gives does not change
    return std::make_unique<btg::Session> (session, on);
}

std::string BackingtrackProcessor::tunablesNow() const {
    const juce::ScopedLock lock (sessionLock);
    return session.tunablesFile();
}

BackingtrackProcessor::Corrected BackingtrackProcessor::correct (const std::string& action, std::optional<int> version) {
    const juce::ScopedLock lock (sessionLock);
    if (version && *version != givenTrack) return { {}, {}, givenTrack }; // sent for the track before: not this one's
    if (! corrections.apply (action)) return { {}, {}, givenTrack };
    return { corrections.view(), corrections.chords(), givenTrack };
}

BackingtrackProcessor::Corrected BackingtrackProcessor::correctionsNow() const {
    const juce::ScopedLock lock (sessionLock);
    return { corrections.view(), corrections.chords(), givenTrack };
}

std::string BackingtrackProcessor::displaysNow (const std::string& request) const {
    const juce::ScopedLock lock (sessionLock);
    return corrections.displays (request);
}

juce::File appFolder (const char* variable, const char* name, const char* repository) {
    const auto given = juce::SystemStats::getEnvironmentVariable (variable, {});
    if (given.isNotEmpty()) return juce::File::getCurrentWorkingDirectory().getChildFile (given);
    // shortcut: beside the program is the executable's folder, in a macOS bundle Contents/MacOS, not Contents/Resources where a bundle keeps its
    // files, upgrade: when the app is built for macOS
    const auto beside = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile (name);
    // shortcut: without the folder beside it the program reads the build machine's repository (its path built in), upgrade: when the program is
    // never run without its folder
    return beside.isDirectory() ? beside : juce::File (repository);
}

juce::File BackingtrackProcessor::packsFolder() {
    static const juce::File folder = appFolder ("BTG_PACKS_DIR", "samples", BTG_REPO_PACKS_DIR);
    return folder;
}

std::shared_ptr<const btg::Pack> BackingtrackProcessor::pack (const std::string& id) {
    const juce::ScopedLock lock (packLock);
    auto& held = packs[id];
    if (held == nullptr) held = btg::loadPackFiles (packsFolder().getFullPathName().toStdString(), id);
    return held;
}

bool BackingtrackProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BackingtrackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const auto started = juce::Time::getHighResolutionTicks();
    if (const auto arrived = controlAt.exchange (0))
        reactionMs = static_cast<float> (juce::Time::highResolutionTicksToSeconds (started - arrived) * 1000.0);
    const int frames = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) {
        buffer.clear();
        return;
    }
    const bool file = playsFile;
    engine.setMaster (master->load());
    const float ofFile = fileVolume.load(), volume = file ? ofFile : master->load(); // the count-in is as loud as what it counts in
    filePlayer.setGain (ofFile * ofFile);
    // a loop end inside the block cuts it: the transport hands out the block in pieces
    for (int done = 0; done < frames;) {
        auto block = transport.advance (frames - done, getSampleRate());
        auto* left = buffer.getWritePointer (0) + done;
        auto* right = buffer.getWritePointer (1) + done;
        if (file) {
            block.playing = block.playing && ! block.lead; // the lead of an own song is silence, not its first sample held
            filePlayer.render (left, right, block.frames, block);
        } else engine.render (left, right, block.frames, block);
        if (block.lead) btg::addClicks (left, right, block, { countClicks, countEvery, countLast }, getSampleRate(), 0.6f * volume * volume);
        done += block.frames;
    }
    // the output is the engine's again: what the file player played fades out (5 ms), not cut
    for (int done = 0; ! file && done < frames && filePlayer.sounds();) {
        btg::Transport::Block still;
        still.frames = juce::jmin (frames - done, fading.getNumSamples());
        filePlayer.render (fading.getWritePointer (0), fading.getWritePointer (1), still.frames, still);
        for (int c = 0; c < 2; ++c) buffer.addFrom (c, done, fading, c, 0, still.frames);
        done += still.frames;
    }
    // the device clips there anyway; this keeps a fault in the chain from the speakers: a finite sample is limited to +-1, a non-finite one becomes 0
    for (int c = 0; c < 2; ++c) {
        auto* x = buffer.getWritePointer (c);
        for (int i = 0; i < frames; ++i) x[i] = std::isfinite (x[i]) ? juce::jlimit (-1.0f, 1.0f, x[i]) : 0.0f;
    }
    if (muted) buffer.clear();
    const double used = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - started);
    load = std::max (load.load() * 0.999f, static_cast<float> (used * getSampleRate() / frames)); // share of the block's time, slowly falling peak
}

// Overview for the waveform: the loudest sample of every 10 ms as one byte, base64.
static juce::String peaksOf (const std::vector<float>& mono, double rate) {
    const size_t bucket = static_cast<size_t> (rate / 100.0);
    juce::MemoryBlock bytes;
    for (size_t at = 0; at < mono.size(); at += bucket) {
        float peak = 0.0f;
        for (size_t i = at; i < juce::jmin (mono.size(), at + bucket); ++i) peak = juce::jmax (peak, std::abs (mono[i]));
        const auto value = static_cast<juce::uint8> (juce::jlimit (0.0f, 255.0f, peak * 255.0f));
        bytes.append (&value, 1);
    }
    return juce::Base64::toBase64 (bytes.getData(), bytes.getSize());
}

void BackingtrackProcessor::leavePage (bool fromTrack, bool toTrack) {
    stopTransport();
    if (fromTrack) trackPlace = transport.beats();
    if (toTrack) transport.seek (trackPlace);
    playsFile = false;
}

// The new track stands at its beginning. The track before, started again while this one loaded, stops; the generator's song plays on.
void BackingtrackProcessor::giveClip (std::shared_ptr<btg::AudioClip> clip) {
    loader.addJob ([this, clip = std::move (clip)] {
        if (playsFile || ! transport.playing()) {
            stopTransport();
            transport.seek (0.0);
        }
        trackPlace = 0.0;
        filePlayer.setClip (clip);
    });
}

void BackingtrackProcessor::loadTrack (const juce::File& file) {
    loader.addJob ([this] { stopTransport(); }); // in order with the queued transport messages (PluginEditor.cpp, `queued`)
    trackFile = file;
    trackProgress = 0.0f;
    {
        const juce::ScopedLock lock (trackLock);
        trackLoading = true;
        wanted = file;
        ++asked;
        if (std::exchange (loads, true)) return; // the thread gives up the running load and takes this one (run), without anybody waiting for it
    }
    stopThread (10000); // a thread that has just loaded its last file: at its very end
    startThread();
}

static const char* const recentFile = "recent.json"; // the paths of the user's own songs opened last, the newest first

juce::StringArray BackingtrackProcessor::readRecent() {
    juce::StringArray paths;
    if (const auto text = storage.read (recentFile))
        if (const auto list = parsed (*text); const auto* entries = list.getArray())
            for (const auto& path : *entries) if (juce::File::isAbsolutePath (path.toString())) paths.add (path.toString());
    return paths;
}

juce::StringArray BackingtrackProcessor::recentPaths() {
    const juce::ScopedLock lock (sessionLock);
    try { return readRecent(); } catch (const std::exception&) { return {}; } // unreadable: no list this time
}

// Background thread: the file asked for last, until none is waiting.
void BackingtrackProcessor::run() {
    for (;;) {
        juce::File file;
        int mine = 0;
        {
            const juce::ScopedLock lock (trackLock);
            if (threadShouldExit() || wanted == juce::File()) {
                trackLoading = loads = false;
                return;
            }
            file = std::exchange (wanted, juce::File());
            mine = asked;
        }
        loadWanted (file, [this, mine] { return threadShouldExit() || asked != mine; });
    }
}

// Background thread: decode the whole file (JUCE's readers: WAV, AIFF, FLAC, Ogg, MP3, and what the system
// decodes, on Windows M4A/AAC and WMA through Media Foundation), then analyse it in the core.
void BackingtrackProcessor::loadWanted (const juce::File& file, const std::function<bool()>& givenUp) {
    TrackState next;
    next.name = file.getFileName();
    if (file.hasFileExtension ("mp4;m4v;mov;mkv;webm;avi;wmv")) next.video = file.getFullPathName();
    const auto started = juce::Time::getMillisecondCounterHiRes();
    // Beats and bars from the beat model when it is there (next to the program, or in the repository while
    // developing), then tempo, chords and key in the core. Without the model the core tracks the beats itself.
    // The result is kept per file (path, size, date), version of the analysis and whether the model made it, so a track opened again is there
    // at once, in the storage's folder (a check's BTG_STORAGE_DIR moves them). BTG_NO_CACHE=1 analyses every time.
#ifdef BTG_BEAT_MODEL
    // shortcut: a program without its ui/ beside it (a build tree without the folder's copy) reads the build machine's model, upgrade: when the
    // program is never run without its folder
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto model = exe.getSiblingFile ("ui").isDirectory() ? exe.getSiblingFile ("models/beat_this.onnx") : juce::File (BTG_MODELS_DIR).getChildFile ("beat_this.onnx");
    const bool withModel = model.existsAsFile();
#else
    const bool withModel = false;
#endif
    // the key of an analysis made with the model is the one it always was (the analyses kept before stay valid); one made without it has its own,
    // so that it is not served once the model is there
    const auto keptAs = [&file] (bool madeWithModel) {
        return FileStorage::defaultFolder().getChildFile ("analysis")
            .getChildFile (juce::String::toHexString ((file.getFullPathName() + "|" + juce::String (file.getSize()) + "|"
                                                       + juce::String (file.getLastModificationTime().toMilliseconds()) + "|" + analysisVersion
                                                       + (madeWithModel ? "" : "|without the beat model")).hashCode64()) + ".json");
    };
    const auto kept = keptAs (withModel);
    const bool useKept = juce::SystemStats::getEnvironmentVariable ("BTG_NO_CACHE", {}).isEmpty();
    const auto analyse = [&] (const std::vector<float>& mono, double rate) -> juce::String { // JSON; empty: too short or cancelled
        if (useKept && kept.existsAsFile()) return kept.loadFileAsString();
        btg::Grid grid;
        std::string failed; // the model did not run: the analysis is one without it
#ifdef BTG_BEAT_MODEL
        grid = btg::findBeats (mono.data(), mono.size(), rate, model.getFullPathName().toStdString(), [this, &givenUp] (double done) {
            trackProgress = 0.3f + 0.5f * static_cast<float> (done);
            return ! givenUp();
        }, &failed);
#endif
        const float from = grid.beats.empty() ? 0.3f : 0.8f;
        const auto analysis = btg::analyze (mono.data(), mono.size(), rate, [this, from, &givenUp] (double done) {
            trackProgress = from + (1.0f - from) * static_cast<float> (done);
            return ! givenUp();
        }, {}, grid);
        if (analysis.beats.empty() || givenUp()) return {};
        const juce::String json = btg::toJson (analysis);
        const auto keep = failed.empty() ? kept : keptAs (false);
        if (useKept && keep.getParentDirectory().createDirectory().wasOk()) {
            keep.replaceWithText (json);
            for (const auto& old : kept.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.json")) // results nobody asked for in half a year
                if (old.getLastAccessTime() < juce::Time::getCurrentTime() - juce::RelativeTime::days (180)) old.deleteFile();
        }
        return json;
    };
    // WAV, FLAC and MP3 go through the core's decoder, the one btg_analyze measures with. Other formats: JUCE, and
    // what JUCE cannot read, the system may (M4A/AAC on Windows).
    std::shared_ptr<btg::AudioClip> clip = btg::decodeFile (std::filesystem::path (file.getFullPathName().toWideCharPointer()));
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (clip ? nullptr : formats.createReaderFor (file));
    if (clip == nullptr && (reader == nullptr || reader->lengthInSamples <= 0)) {
        auto decoded = btg::platform::decodeWithSystem (file.getFullPathName().toStdString());
        if (decoded.error.empty()) {
            clip = std::make_shared<btg::AudioClip>();
            clip->channels = decoded.channels;
            clip->rate = decoded.rate;
            clip->samples = std::move (decoded.samples);
        }
    }
    if (clip == nullptr && reader != nullptr && reader->lengthInSamples > 0) { // JUCE reads it: Ogg, AIFF
        const auto frames = static_cast<size_t> (reader->lengthInSamples), channels = static_cast<size_t> (reader->numChannels);
        clip = std::make_shared<btg::AudioClip>();
        clip->channels = static_cast<int> (channels);
        clip->rate = reader->sampleRate;
        clip->samples.resize (frames * channels);
        juce::AudioBuffer<float> chunk (static_cast<int> (channels), 1 << 16);
        for (size_t at = 0; at < frames && ! givenUp(); at += static_cast<size_t> (chunk.getNumSamples())) {
            const int count = static_cast<int> (juce::jmin (frames - at, static_cast<size_t> (chunk.getNumSamples())));
            reader->read (chunk.getArrayOfWritePointers(), static_cast<int> (channels), static_cast<juce::int64> (at), count);
            for (size_t c = 0; c < channels; ++c)
                for (int i = 0; i < count; ++i) clip->samples[channels * (at + static_cast<size_t> (i)) + c] = chunk.getSample (static_cast<int> (c), i);
            trackProgress = 0.3f * static_cast<float> (at) / static_cast<float> (frames);
        }
    }
    if (givenUp()) return;
    if (clip == nullptr) next.error = "Diese Datei kann nicht gelesen werden.";
    else {
        const std::vector<float> mono = btg::monoOf (*clip);
        trackProgress = 0.3f;
        next.loadMs = juce::Time::getMillisecondCounterHiRes() - started;
        const auto analysis = analyse (mono, clip->rate);
        next.analysisMs = juce::Time::getMillisecondCounterHiRes() - started - next.loadMs;
        if (givenUp()) return;
        if (analysis.isEmpty()) next.error = "Der Track ist zu kurz fuer die Analyse.";
        else {
            next.analysis = analysis;
            next.peaks = peaksOf (mono, clip->rate);
            next.seconds = clip->seconds();
            clip = std::make_shared<btg::AudioClip> (btg::stereoOf (std::move (*clip)));
        }
    }
    // the song's corrections first (PROTOKOLL.md section 7): when the page sees the analysis, the view is this song's, and an input it sent for the
    // song before is not applied to this one. Only this thread writes `track`.
    next.version = trackState().version + 1;
    if (next.analysis.isNotEmpty()) {
        const juce::ScopedLock lock (sessionLock);
        corrections.load (next.name.toStdString(), next.seconds, next.analysis.toStdString());
        givenTrack = next.version;
        try {
            auto paths = readRecent();
            paths.removeString (file.getFullPathName(), true);
            paths.insert (0, file.getFullPathName());
            paths.removeRange (10, paths.size());
            storage.write (recentFile, jsonOf (juce::var (paths)).toStdString());
        } catch (const std::exception&) {} // unreadable for the moment: not written over
    }
    {
        const juce::ScopedLock lock (trackLock);
        if (next.error.isEmpty()) track = next;
        else track.error = next.error; // the track before stays: it still plays, and a page that loads gets it again
    }
    if (next.error.isEmpty()) giveClip (clip); // after `track`: a play that comes in between ends at the old track's length, and this stops it
}

juce::AudioProcessorEditor* BackingtrackProcessor::createEditor() { return createBackingtrackEditor (*this); }

void BackingtrackProcessor::getStateInformation (juce::MemoryBlock& destData) {
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BackingtrackProcessor::setStateInformation (const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BackingtrackProcessor(); }
