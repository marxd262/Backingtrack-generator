#pragma once

#include <memory>
#include <optional>
#include <string>

namespace btg {

// The web app's state (src/ui/state.js) and the rules of the handlers that change it, as one session, with the profile window and the last session the
// web keeps in the browser's storage. The page sends actions as JSON text and shows state(); the actions, their fields, the fields of state() and what is
// stored when are listed in native/PROTOKOLL.md. Control thread only.

// What the shell provides: lasting storage by name (profiles.json, session.json, mix.json, profiles.damaged.json, profiles.newer.json; for Corrections below tracks.json,
// tracks.damaged.json, tracks.newer.json). The app writes files, a browser shell later its own store.
struct Storage {
    virtual ~Storage() = default;
    // nothing (nullopt) only when nothing is stored under the name; a storage that cannot read what is stored (locked, no permission, an error of the medium) throws.
    // The session tells the two apart: a name it could not read is never written over in silence (PROTOKOLL.md section 3a).
    virtual std::optional<std::string> read(const std::string& name) = 0;
    virtual bool write(const std::string& name, const std::string& text) = 0; // all or nothing; false or a throw: nothing was written
};

class Session {
public:
    // the web app's page load: reads the storage once (the profiles, the mixer, the last session as the offer of "Weitermachen"), the start state of variant 1;
    // restores nothing, writes nothing, never throws (a name it could not read is named in state().storage). The shell sends `start` next (PROTOKOLL.md section 2).
    explicit Session(Storage& storage);
    // a copy of `other` as it stands, on another storage (btg_logic_tests forks a session at a state to compare two ways on from it)
    Session(const Session& other, Storage& storage);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    // inPlace: with restart, the web restarts at the bar that is playing (restartIfPlaying({ inPlace: true })), else from bar 1; never true without restart.
    // profiles: the action changed what profiles() gives (the page reads it again). style: the song has another style, so the band begins anew (the engine's setSong)
    // instead of playing on as after a knob; the page does not get it. The other seven are the web's calls of its player.
    struct Change { bool events = false, sound = false, voices = false, tempo = false, mix = false, restart = false, inPlace = false, profiles = false, style = false; };
    Change apply(const std::string& actionJson);   // never throws; an action that is not valid changes nothing
    // The key of an action whose effect a newer action with the same key replaces whole, empty for every other action (native/PROTOKOLL.md section 7,
    // "Was ein Schritt kostet": one knob's value; setTimbre of a group's field, setRhythmKnob of a knob, editPart of the selected part's level, density
    // or transition, setTunable of a fine value, setAmpKnob of an amp's knob). On any state: an action with a key and directly after it a newer one with the same key give what the newer alone gives: state(),
    // track(), sound(), tuning(), profiles(), the newer's flags, every stored text (btg_logic_tests holds it on the states of its sequences). Not with
    // another action between (leaving out the first would change the order of the timbre's fields). The shell drops a queued action whose next one has
    // its key. Never throws.
    static std::string replaceKey(const std::string& actionJson);
    // the song's steps (the actions undo and redo, PROTOKOLL.md section 3): whether there is one back and one forth, and the hand's rest: the next move of a
    // control is a step of its own, also when the control is the one moved last (the core has no clock, the shell has)
    bool canUndo() const;
    bool canRedo() const;
    void endStep();
    // The accessors never throw; each gives an empty text if something unexpected throws (none is known: an allocation that fails), and the caller keeps what it had.
    std::string track() const;                     // for Engine::setTrack: every layer on, as the web hands its player; the mutes are state().track.layers, for Engine::setMuted
    std::string sound() const;                     // for Engine::setSound
    std::string tuning() const;                    // for Engine::setTuning: the organ's, the amps' and the synths' values, the style's level and its fine values, with the audition's fine values over them (PROTOKOLL.md section 3)
    std::string state() const;                     // everything the page shows but the profile window and what depends on the playback's position
    std::string profiles() const;                  // the profile window (PROTOKOLL.md section 4); built when an action changes it, not per call
    // what the building blocks show that follows from the state alone (the chord options, the wheel, the words' effects, the voices, the knobs, the strip ...: PROTOKOLL.md
    // section 4); built per call: about 1 ms, 1.6 ms on the longest state of the logic test (a form of 64 parts)
    std::string derived() const;
    // the guided chord choice for a place of a progression (PROTOKOLL.md section 4). requestJson: { "progression"?: int, "at"?: int | null,
    // "half"?: 0 | 1, "addHalf"?: bool }. Empty for a request that is not valid. Never throws.
    std::string chordGuide(const std::string& requestJson) const;
    // the track of a preview (for Engine::setTrack), built from the session's song (PROTOKOLL.md section 4). requestJson: { "kind": "chord" | "progression",
    // "progression"?: int, "at"?: int | null, "half"?: 0 | 1, "addHalf"?: bool, "chord"?: { "root", "quality" }, "band"?: bool }.
    // Empty for a request that is not valid. Changes nothing. Never throws.
    std::string previewTrack(const std::string& requestJson) const;
    static std::string tables();                   // the constants the page lists and labels (PROTOKOLL.md section 4); the same text for every session
    // what the displays show at the playback's position `beats` (the transport's beats, counted from the start of the song; beyond the loop's end and below 0 they wrap
    // around the loop), as the shell's position message brings it 30 times a second (PROTOKOLL.md section 4)
    std::string position(double beats) const;
    // the text of the file that "Als Datei" gives for the row `key` of the profile window (PROTOKOLL.md section 3); `name` is the file's name for the session, a factory
    // profile and "mine"; empty for a key without a row and for an empty folder
    std::string exportFile(const std::string& key, const std::string& name) const;
    // the id (decimal) of a playable profile of the collection whose origin is the TONE3000 tone `toneId`, empty when there is none (the shell then downloads it)
    std::string namWithTone(const std::string& toneId) const;
    // the sound tags (a JSON list) for a new profile: from TONE3000's tag names (`namesJson`, a list of texts) and its title or file name
    static std::string namTagsOf(const std::string& namesJson, const std::string& title);
    // The sound sample of a NAM profile (the manager's "Anhören"): `requestJson` { id, probe? } (probe: an id of sound.json amps.probes; missing or of the other
    // kind: the settings' one, else "mix"). The kind: bass when the profile's tags are all bass tags, else guitar. `track`: a fixed song (the sample's style,
    // key, chords, parts, voices) on its layers only; `tuning`: the session's with the profile on those layers (no preset, neutral knobs, mix 1, the settings'
    // quality). Both empty for an id that is no playable profile of the collection.
    struct Probe { std::string track, tuning, sound, state; }; // sound: the timbre for Engine::setSound; state: the levels and places for the mixer
    Probe probe(const std::string& requestJson) const;
    // the audition's export (PROTOKOLL.md section 3): exactly the fine values set and other than their table's, in the form and order of sound.json's
    // tunables ({ key: { name: { min, max, step, value } } }, the value the new one), JSON.stringify(…, null, 2); "{}" when there is none
    std::string tunablesFile() const;

private:
    struct Memory; // the state, the tree of profiles, what "undo" keeps, the last session (session.cpp)
    Storage& storage_;
    std::unique_ptr<Memory> memory_;
};

// What the displays of the page for the user's own songs show for a chord in a key, for any song (PROTOKOLL.md section 4b): `requestJson` is { key, scale, chords, current,
// next } with the chords as the analysis names them; the answer the wheel (each node's allowed chord with the name the page enters), the nodes of the chord that sounds and
// of the next one, the fretboard's tones, the names and tones of both chords. It reads the core's tables only, no session: any thread may call it. A name it cannot read
// counts as no chord; empty for a request without a valid key and if something unexpected throws. Never throws.
std::string chordDisplays(const std::string& requestJson);

// What the page for the user's own songs shows of a song's analysis and the user's corrections (PROTOKOLL.md section 4c): `requestJson` is { analysis, seconds, shift, tempo,
// edits, earlier }, the analysis as the app gives it to the page (btg::toJson); the answer the beats as counted, the tempo's text by the number of beats up to the playhead, the bars,
// the chord changes, the repeating parts and the legend, as that page computed them up to Task 32f (native/tools/session-reference.mjs, trackView, at the tag web-final). Bound to no session: any
// thread may call it. Empty for a request that is not valid and where that page threw (an analysis without chords); never throws.
std::string trackView(const std::string& requestJson);

// The user's corrections of his own songs (PROTOKOLL.md section 4d), as the page for them held them up to Task TC-1: per song, tied to its file's name and its length in whole
// seconds, the "one" moved, the tempo counted at half or double, the chords entered in bars, the scale and the key chosen; kept in the storage as tracks.json. The shell gives the song it
// loaded (load), sends the page's inputs as actions (apply) and hands the page view(). Bound to no Session, on the same Storage. Not thread-safe, nor is the Storage: the shell
// makes every call under the lock that covers the session's calls on that Storage (native/PROTOKOLL.md section 7). Never throws.
class Corrections {
public:
    explicit Corrections(Storage& storage);  // reads and writes nothing; no song until load
    ~Corrections();
    Corrections(const Corrections&) = delete;
    Corrections& operator=(const Corrections&) = delete;
    // the song loaded: its file's name, its length in seconds and its analysis as btg::toJson gives it; reads tracks.json for its corrections (none stored: none made)
    void load(const std::string& name, double seconds, const std::string& analysisJson);
    bool apply(const std::string& actionJson);  // true: the corrections changed (or the take-over ran), view() is new; an action that is not valid changes nothing
    std::string view() const;                   // what the page draws from: the corrections, the scale in force, the storage, the take-over, trackView's answer
    // what the page's window for a bar's chord needs, per bar of view(): the chords that stand there, those read, what is entered by hand, how many other rounds hold the same
    std::string chords() const;
    // chordDisplays with the request's scale the one in force (the corrected one, else the analysis's) and its key the corrected one, if any; without a song the request as it is
    std::string displays(const std::string& requestJson) const;

private:
    struct Memory; // the song, its corrections, tracks.json as last read or written (session.cpp)
    Storage& storage_;
    std::unique_ptr<Memory> memory_;
};

} // namespace btg
