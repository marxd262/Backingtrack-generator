#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "Storage.h"
#include "WaveRenderer.h"

#include <btg/count_in.h>
#include <btg/engine.h>
#include <btg/file_player.h>
#include <btg/session.h>

#include "NamLibrary.h"
#include <btg/transport.h>

#include <map>
#include <optional>

// A folder of the files the app reads: the one the variable `variable` names (tests and checks; relative to the working folder), else `name` beside
// the program (where the build puts them), else `repository` (the build machine's: while developing).
juce::File appFolder (const char* variable, const char* name, const char* repository);

class BackingtrackProcessor final : public juce::AudioProcessor, private juce::Thread {
public:
    BackingtrackProcessor();
    ~BackingtrackProcessor() override;

    void prepareToPlay (double sampleRate, int frames) override { engine.prepare (sampleRate); filePlayer.prepare (sampleRate); fading.setSize (2, juce::jmax (1, frames)); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // For the editor (message thread).
    btg::Transport transport;
    btg::Engine engine;
    juce::AudioProcessorValueTreeState parameters;
    // Sample packs by id, read once and kept for the app's life (the engine's tones point into them). Loader thread only;
    // throws like btg::loadPackFiles.
    std::shared_ptr<const btg::Pack> pack (const std::string& id);
    static juce::File packsFolder(); // where pack() reads them, with the packs' licence texts (LICENSE-*.md); appFolder of BTG_PACKS_DIR, samples/
    // Speed of the loaded track (1 = as recorded). Here, not in the editor: the queued messages playFile and fileRate set and
    // read it, so it is touched on the loader thread only.
    double fileRate = 1.0;

    // A track of the user's: decoded and analysed on a background thread, then played by filePlayer.
    // While playsFile is set, one beat of the transport is one second of the track.
    void loadTrack (const juce::File& file);
    struct TrackState {
        juce::String name, error, analysis; // analysis: JSON of btg::toJson, empty until done; error: why the last load failed (the rest is then still the track before)
        juce::String video;                 // path of the file when it has a picture (a video file), else empty
        juce::String peaks;                 // overview for the waveform: loudest sample of every 10 ms as a byte, base64
        double seconds = 0.0, loadMs = 0.0, analysisMs = 0.0;
        int version = 0;                    // counts the tracks loaded
    };
    TrackState trackState() const { const juce::ScopedLock lock (trackLock); return track; }
    void forgetTrackError() { const juce::ScopedLock lock (trackLock); track.error.clear(); }
    juce::String loadingName() const { return trackFile.getFileName(); } // message thread: the file loaded last, also while it loads
    // The files loadTrack takes from the user: the dialog's filter and what dropping a file accepts
    static constexpr const char* trackTypes = "wav;flac;mp3;m4a;aac;ogg;aiff;aif;wma;mp4;m4v;mov;mkv;webm;avi;wmv";
    juce::StringArray recentPaths(); // any thread: the songs opened last, the newest first, whether their files are there or not
    // Loader thread: the page that showed is left. Its sound stops and the engine gets the output back; the track's place is kept while another page shows.
    void leavePage (bool fromTrack, bool toTrack);
    std::atomic<float> trackProgress { 0.0f }; // 0..1 while loading, 1 when done
    std::atomic<bool> trackLoading { false }, playsFile { false };
    std::atomic<float> fileVolume { 1.0f }; // 0..1, the own songs' slider; the mixer's "Gesamt" is the generator's song's
    btg::FilePlayer filePlayer;

    // Measurement: call when a control arrives; reactionMs is the time until the audio thread next ran, i.e. used it.
    void controlArrived() { controlAt = juce::Time::getHighResolutionTicks(); }
    std::atomic<float> reactionMs { 0.0f }, load { 0.0f };

    // The core's session on the user's storage (private below), built once; what the shell does with it is native/PROTOKOLL.md, section 7.
    // for the page; profiles empty: unchanged; derived: the session's text (the editor sends it when it changed); tables: only for `sync`
    struct Answer { std::string state, profiles; std::optional<btg::Session::Change> change; int events = 0; std::string derived, tables; bool undo = false, redo = false; }; // undo, redo: the song has such a step
    struct Lanes { std::string json; double bpm = 0.0; int number = 0; double beats = 0.0, tail = 0.0; }; // the events of the lanes, built at the tempo bpm; beats: the loop's length; tail: what an export adds to it (s)
    struct Followed { juce::String failed, status; std::optional<Lanes> lanes; }; // after the engine followed: a failed call, voiceStatus (empty: no track or voices set), new lanes
    // "Weiterwürfeln" (PROTOKOLL.md section 7): while it is on, the song that plays ends with its run (songEnd, in the transport's beats) instead of repeating, and the
    // editor lets the next one follow. The song still counts as playing between the two.
    std::atomic<bool> rollsOn { false }, mayRoll { true }; // mayRoll: the generator's page shows; in the audition the song repeats, its sound is being set there
    bool rolls() const { return rollsOn && mayRoll; }
    std::atomic<double> songEnd { 0.0 }, nextFrom { 0.0 }; // nextFrom: where the page says what comes, NEXT_BARS bars before the end
    bool songPlays() const { return sessionPlays && (transport.playing() || rolls()); }
    bool songEnded() const { return sessionPlays && rolls() && ! transport.playing(); }
    Followed rollNext (const std::string& actionJson, const std::function<void (const Answer&)>& answered); // loader thread: the action rollOn, and its song plays; nothing unless songEnded
    // Loader thread: what `actionJson` (rollOn) would bring now, for the page: { style, root, scale, bpm }; its sounds are read in advance, so that it starts at once
    std::string nextSong (const std::string& actionJson);
    // Loader thread. An action (its JSON text) and what follows it; `answered` gets the session's answer at once, before the engine and the lanes.
    Followed act (std::string actionJson, const std::function<void (const Answer&)>& answered);
    Followed playSession (bool counted);   // loader thread: the play key, the session's song from bar 1 with everything; counted: after a count-in
    void playFile (double from, bool counted); // loader thread: the user's own song from second `from`
    void seek (double beats);              // loader thread
    std::optional<Answer> stopTransport(); // the thread that runs the transport's messages: stops; the answer when it remembered the session first
    Answer answerNow() const;              // any thread: the state and the profile view as they stand
    std::optional<Lanes> lanesNow() const; // any thread: the last lanes built
    std::optional<std::string> positionNow (double beats); // any thread: position(beats), nothing when the session's lock is held (the caller never waits)
    std::string exportNow (const std::string& key, const std::string& name) const; // any thread: Session::exportFile
    std::string tunablesNow() const; // any thread: Session::tunablesFile
    // any thread: a copy of the session as it stands, on the storage `on`, and the texts the engine gets from it (the export, AvExport.h)
    std::unique_ptr<btg::Session> copySession (btg::Storage& on, WaveRenderer::Song& texts) const;
    std::atomic<bool> sessionPlays { false }; // the transport's last start was the session's song
    bool exportRuns = false, english = false; // message thread, from the editor: what the window needs to ask before it closes (StandaloneApp.cpp)
    // The generator page's cursor (PROTOKOLL.md section 7, message `cursor`), in beats of the song: the play key starts there, standing the displays
    // show its place; playing, a new cursor jumps there. 0 until the page sets one.
    std::atomic<double> cursor { 0.0 };
    void setCursor (double beats);         // the thread that runs the transport's messages

    // The guided chord choice (PROTOKOLL.md section 7, messages `chordGuide` and `preview`).
    std::string guideNow (const std::string& requestJson) const; // any thread: Session::chordGuide, empty for a request that is not valid
    // Loader thread, after stopTransport: the engine gets the preview track (Session::previewTrack) with everything, muted by the preview track's
    // layers instead of the state's, and the transport plays it once from 0 to its end. A request that is not valid, or a seq below 1: nothing.
    void preview (const std::string& requestJson, int seq);
    // Loader thread: a preview that was started stops (if it still plays), and the engine's mutes are the state's again. Nothing without one.
    void endPreview();
    void probe (const std::string& requestJson, int seq); // loader thread: a NAM profile's sound sample, as a preview (Session::probe)
    // The seq of the preview the transport plays, 0 for none; written on the loader thread. The transport's playing() tells whether it still
    // plays: its clock stops by itself at the preview's end.
    std::atomic<int> previewing { 0 };

    // The corrections of the user's own songs (btg::Corrections, PROTOKOLL.md sections 4d and 7), under sessionLock. version: the track the view belongs to
    // (TrackState.version, given to the corrections before the page can see its analysis; 0: none yet). chords: what the page's chord window needs (Corrections::chords).
    struct Corrected { std::string view, chords; int version = 0; };
    // Loader thread, in order with the queued messages: an input of the page. view and chords empty: nothing changed, the action was not valid, or it was sent for
    // another track (`version`) than the one given.
    Corrected correct (const std::string& actionJson, std::optional<int> version);
    Corrected correctionsNow() const;                                  // any thread: the view as it stands
    std::string displaysNow (const std::string& requestJson) const;    // any thread: chordDisplays with the scale in force

    // The NAM collection (NamLibrary.h, PROTOKOLL.md section 7, messages nam*). Loader thread: a message of the page on the collection (namList,
    // namAdd, namRename, namMove, namDelete, namGroupAdd, namFolderSet); after it the session gets the entries (setNamLibrary) and, for an added
    // profile with a layer or an origin, addNam; `answered` gets those answers. Gives the text of the event namLibrary.
    std::string namCommand (const juce::var& message, const std::function<void (const Answer&)>& answered);
    juce::String namKnownTone (const juce::String& toneId); // any thread: the id of a profile of that TONE3000 tone, empty when there is none
    juce::File namFolder() const;                            // any thread: the collection's folder

private:
    // The session is not thread-safe: every call of it holds sessionLock. Actions and the playback of its song run on the loader thread, in order with
    // the transport's messages; apply is short, the lanes and the engine calls after it run outside the lock.
    FileStorage storage { FileStorage::defaultFolder() };
    juce::StringArray readRecent(); // under sessionLock: recent.json, empty when there is none or it is damaged; throws when it cannot be read
    juce::CriticalSection sessionLock;
    btg::Session session { storage };
    btg::Corrections corrections { storage }; // under sessionLock too: FileStorage is not thread-safe
    int givenTrack = 0;                       // under sessionLock: the TrackState.version the corrections were given
    struct Texts;
    std::vector<std::pair<uint64_t, std::string>> namsOf (const std::string& tuning); // under sessionLock
    std::map<uint64_t, std::string> namTexts; // under sessionLock: the NAM texts read so far, by id (an id is its text's hash)
    NamLibrary namLibrary { {}, juce::SystemStats::getEnvironmentVariable ("BTG_NO_TRASH", {}) != "1" }; // under sessionLock: the collection (its folder: namStart); BTG_NO_TRASH=1 (tests): delete, not into the trash
    std::string namStart();                   // loader thread, the first job: the folder, the move-in of the old profiles, the first reading; gives setNamLibrary
    std::string namEntries();                 // under sessionLock: the action setNamLibrary with the entries of the last reading
    void keepNamCache();                      // under sessionLock: stores what the last reading learned (nam-cache.json), when it learned something
    int barPlaying();                      // under sessionLock: the bar the session's song plays, -1 when it plays none
    Followed follow (const btg::Session::Change& c, const Texts& t, const juce::var& given, int bar, bool hadLast); // loader thread: the engine and the transport after an action
    void everything (const Texts& t);      // loader thread: the engine with the whole state
    void startPreview (const Texts& t, int seq); // loader thread: plays t as a preview (its layers, once, from its start)
    void mix (const juce::var& state);
    void playFrom (double beats, double bpm, bool inPlace, const btg::CountIn& count = {}); // from `beats` of the session's song
    void armEnd (double beats);            // loader thread: songEnd and the transport's end by rollsOn, the place and the song's length; nothing while no song plays
    int loopBars = 1;                      // loader thread: the bars of the song the engine has
    btg::CountIn countOf (double bpm) const;    // of the session's song, a bar in its metre
    void giveCount (const btg::CountIn& count); // before each play(): the clicks in its lead
    std::atomic<int> countClicks { 0 };         // read by the audio thread while the transport stands
    std::atomic<double> countEvery { 0.0 }, countLast { 0.0 };
    int lanesNumber = 0;                   // under sessionLock: the number of the newest lanes, as the state's answer carries it
    std::string lanesKey;                  // loader thread: laneKey of the track the newest lanes are built from
    std::optional<Lanes> lastLanes;        // under sessionLock
    juce::uint32 lastAction = 0;           // under sessionLock: when the last action came (Session::endStep)
    bool barInLead = false;                // under sessionLock: the lead of a restart in place, where the web knows the bar at once (app.js 180)
    juce::var previewLayers;               // loader thread: the layers of the preview started last, until endPreview (mix mutes by them); void: none

    void run() override;
    void loadWanted (const juce::File& file, const std::function<bool()>& givenUp); // givenUp: another file was asked for, or the app closes
    void giveClip (std::shared_ptr<btg::AudioClip> clip); // the loading thread: the new track to the file player, in order with the transport's messages
    double trackPlace = 0.0;               // loader thread: where the user's track stands while another page shows
    juce::AudioBuffer<float> fading;       // audio thread: what the file player lets fade out while the engine has the output again

    std::atomic<float>* master = parameters.getRawParameterValue ("master");
    std::atomic<juce::int64> controlAt { 0 };
    // BTG_MUTE=1 in the environment: everything runs and is measured, nothing reaches the output (automatic checks)
    const bool muted = juce::SystemStats::getEnvironmentVariable ("BTG_MUTE", {}) == "1";
    juce::CriticalSection trackLock;
    TrackState track;
    juce::File trackFile;          // message thread
    juce::File wanted;             // under trackLock: the file the thread loads next, none: an empty one
    bool loads = false;            // under trackLock: the thread has work, or has not yet seen that it has none
    std::atomic<int> asked { 0 };  // counts loadTrack
    std::map<std::string, std::shared_ptr<const btg::Pack>> packs; // under packLock: the loader thread and the waveform's thread read packs
    juce::CriticalSection packLock;

public:
    // The waveform of the session's song (WaveRenderer.h); after the packs it reads, so it stops before they go.
    WaveRenderer wave { [this] (const std::string& id) { return pack (id); } };

public:
    // Work that reads packs or builds the song, and the transport with it, in the order the page sent it (PluginEditor.cpp, `queued`).
    // The last member: destroyed first, so a job still running never touches a member that is gone.
    juce::ThreadPool loader { juce::ThreadPoolOptions{}.withThreadName ("loader").withNumberOfThreads (1) };
};
