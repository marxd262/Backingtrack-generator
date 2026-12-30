#include "AvExport.h"
#include "PluginProcessor.h"
#include "Tone3000.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h> // the app's audio device, for the measurements
#endif

namespace {

// The app's pages (native/app/ui, which the build copies beside the program as ui/), served from disk under /app/: at the root they would lie at
// the paths the web's files had (/assets/fonts/...).
const juce::File& appRoot() {
    static const juce::File root = appFolder ("BTG_UI_DIR", "ui", BTG_APP_UI);
    return root;
}
const juce::String generatorPage = "app/index.html";
const juce::String trackPage = "app/track.html";
const juce::String auditionPage = "app/audition.html";

// The pages that say which they are with their `sync`, in the order of the strip's buttons (the button of the page that shows is left out).
enum class Page { generator, track, audition };
const Page allPages[] { Page::generator, Page::track, Page::audition };
const juce::String pageFiles[] { generatorPage, trackPage, auditionPage };

// The name in a page's `sync` (native/PROTOKOLL.md section 7); a missing or unknown name is the generator's, as a `sync` without a name always was.
Page pageNamed (const juce::String& name) { return name == "track" ? Page::track : name == "audition" ? Page::audition : Page::generator; }

juce::String mimeType (const juce::File& file) {
    static const std::map<juce::String, juce::String> types {
        { ".html", "text/html" }, { ".js", "text/javascript" }, { ".css", "text/css" }, { ".woff2", "font/woff2" },
        { ".md", "text/plain; charset=utf-8" }, { ".txt", "text/plain; charset=utf-8" }, { ".svg", "image/svg+xml" }, // the TONE3000 logos
    };
    const auto found = types.find (file.getFileExtension().toLowerCase());
    return found != types.end() ? found->second : "application/octet-stream";
}

// /app/...: the pages' folder; /samples/LICENSE-...: a licence text of the packs' folder (credits.html links them). Nothing else (nothing: the
// resource provider answers zero bytes).
std::optional<juce::WebBrowserComponent::Resource> resource (const juce::String& url) {
    const auto path = url.upToFirstOccurrenceOf ("?", false, false);
    const bool page = path.startsWith ("/app/");
    if (! page && ! path.startsWith ("/samples/LICENSE-")) return std::nullopt;
    const auto root = page ? appRoot() : BackingtrackProcessor::packsFolder();
    const auto file = root.getChildFile (path.fromFirstOccurrenceOf (page ? "/app/" : "/samples/", false, false));
    // stay inside the roots (getChildFile takes ".." and an absolute path as they are); of the packs' folder only its own files
    if (path.contains ("..") || ! file.isAChildOf (root) || (! page && file.getParentDirectory() != root)) return std::nullopt;
    juce::MemoryBlock bytes;
    if (! file.existsAsFile() || ! file.loadFileAsData (bytes)) return std::nullopt;
    const auto* begin = static_cast<const std::byte*> (bytes.getData());
    return juce::WebBrowserComponent::Resource { { begin, begin + bytes.getSize() }, mimeType (file) };
}

const juce::StringArray layerNames { "drums", "bass", "chords", "pad", "lead", "percussion" }; // order of btg::Engine::Layer

juce::String utf8 (const std::string& text) { return juce::String::fromUTF8 (text.data(), static_cast<int> (text.size())); }

// Messages that build the song (and read its packs) or start, stop or move the transport: they run on the processor's loader
// thread in the order the page sent them, so a start waits for its song's packs and a stop sent meanwhile comes after it.
// `action`, `playSession`, `sync`, `export`, `saveFile` and `exportTunables` are the session's (native/PROTOKOLL.md section 7): `sync`, `export`,
// `saveFile` and `exportTunables` answer after the actions before them; `note` sounds with the voices and fine values the actions before it gave.
// `fix` and `chordDisplays` are the own songs' page's corrections and displays: a display asked after an input shows what the input changed.
// `chordGuide` and `preview` are the guided chord choice's: a list asked, a preview played after an action, are that action's.
const juce::StringArray queued { "stop", "seek", "cursor", "loop", "playFile", "fileRate", "action", "playSession", "sync", "export", "saveFile", "exportTunables", "note", "fix",
                                 "chordDisplays", "chordGuide", "preview", "namList", "namAdd", "namRename", "namMove", "namDelete", "namGroupAdd", "namFolderSet", "probe" };

// status: btg::Engine::voiceStatus after the engine got a track or voices (and for `sync`); lanes: the session's new lanes (for `sync` the last); text: an export's file,
// or the displays' answer; corrected: the corrections' view with the track it belongs to
struct Done { juce::String failed, status; std::optional<BackingtrackProcessor::Lanes> lanes; std::string text; BackingtrackProcessor::Corrected corrected; };
using Answered = std::function<void (const BackingtrackProcessor::Answer&)>; // the session's answer, to the page at once

// Loader thread: what a queued message does.
Done control (BackingtrackProcessor& p, const juce::var& message, const Answered& answered) {
    Done done;
    const auto type = message["type"].toString();
    // An exception must not leave this job (the thread pool would end the process): every message's call is inside the try, and
    // what it says goes back as the failure (makeVoice and a convolver's constructor can throw).
    try {
        // a preview whose clock reached its end: the engine's mutes are the state's again before anything sounds after it
        if (! p.transport.playing()) p.endPreview();
        if (type == "stop") {
            if (const auto remembered = p.stopTransport()) answered (*remembered);
        } else if (type == "preview") { // a song that plays stops as with `stop` (with its answer), a preview that plays is replaced
            if (const auto remembered = p.stopTransport()) answered (*remembered);
            p.preview (message["json"].toString().toStdString(), (int) message["seq"]);
        } else if (type == "probe") { // a NAM profile's sound sample (the manager): as a preview
            if (const auto remembered = p.stopTransport()) answered (*remembered);
            p.probe (message["json"].toString().toStdString(), (int) message["seq"]);
            done.text = p.previewing.load() == (int) message["seq"] ? "true" : "false"; // the page's card waits for it to play or not
        } else if (type == "chordGuide") done.text = p.guideNow (message["json"].toString().toStdString());
        else if (type == "action" || type == "playSession") {
            const auto f = type == "action" ? p.act (message["json"].toString().toStdString(), answered) : p.playSession ((bool) message["countIn"]);
            done.failed = f.failed;
            done.status = f.status;
            done.lanes = f.lanes;
        } else if (type == "sync") { // a page that loaded or reloaded: everything it draws from, as it stands after the actions sent before
            answered (p.answerNow());
            done.lanes = p.lanesNow();
            done.status = p.engine.voiceStatus();
            if (message["page"].toString() == "track") done.corrected = p.correctionsNow();
        } else if (type == "fix") { // an input of the own songs' page; `version` (none for the take-over): the track it was sent for
            done.corrected = p.correct (message["json"].toString().toStdString(), message.hasProperty ("version") ? std::optional<int> ((int) message["version"]) : std::nullopt);
        } else if (type == "chordDisplays") done.text = p.displaysNow (message["json"].toString().toStdString());
        else if (type.startsWith ("nam")) done.text = p.namCommand (message, answered); // the NAM collection: its answer is the event namLibrary
        else if (type == "export" || type == "saveFile") done.text = p.exportNow (message["key"].toString().toStdString(), message["name"].toString().toStdString());
        else if (type == "exportTunables") done.text = p.tunablesNow();
        else if (type == "note") { // the audition's note of a layer (bass, chords, pad, lead); another name: nothing
            if (const int layer = layerNames.indexOf (message["layer"].toString()); layer >= 0) p.engine.playNote (static_cast<btg::Engine::Layer> (layer));
        } else if (type == "seek") p.seek ((double) message["beats"]);
        else if (type == "cursor") p.setCursor ((double) message["beats"]); // the generator's page: where the play key starts, playing a jump
        else if (type == "loop") p.transport.setLoop ((double) message["start"], (double) message["end"]);
        else if (type == "playFile") {
            if (message.hasProperty ("rate")) p.fileRate = juce::jlimit (0.25, 2.0, (double) message["rate"]);
            p.playFile ((double) message["from"], (bool) message["countIn"]);
        } else if (type == "fileRate") { // speed of the loaded track, 1 = as recorded
            p.fileRate = juce::jlimit (0.25, 2.0, (double) message["rate"]);
            if (p.playsFile) p.transport.setTempo (60.0 * p.fileRate);
            if (p.playsFile && p.transport.playing() && p.transport.standing()) p.seek (p.transport.beats()); // still counted in: at the new speed
        }
    } catch (const std::exception& e) {
        done.failed = e.what();
    }
    return done;
}

// The file name a page sends with `saveFile`, as a name inside a folder: its last path part, legal for the system (JUCE's rule, no trailing dot
// or space, which Win32 drops), never empty, `.`, `..` nor a device name (con, con.json: Windows before 11 opens the device, Explorer cannot handle
// such a file), which get a "_" in front.
juce::String legalFileName (const juce::String& sent) {
    const auto name = juce::File::createLegalFileName (sent.fromLastOccurrenceOf ("/", false, false).fromLastOccurrenceOf ("\\", false, false)).trimCharactersAtEnd (". ");
    return name.isEmpty() || FileStorage::deviceName (name) ? "_" + name : name;
}

// The export's text into `file` as the page's download wrote it: its UTF-8 bytes as they are, no byte order mark. Written beside it first (on the
// disk), then it replaces `file` in one step: a write that fails, or leaves the file beside shorter or longer than the text, leaves an existing
// file whole, and nothing beside it. Gives the system's answer (its reason when it failed). Not juce::File::replaceWithData: it ignores a failed
// write and would put the partial file in place.
juce::Result writeFile (const juce::File& file, const std::string& text) {
    const juce::TemporaryFile beside (file); // <name>_temp<hex>.json in the same folder; its destructor removes what is left of it
    juce::Result written = juce::Result::ok();
    {
        juce::FileOutputStream out (beside.getFile());
        if (out.failedToOpen()) return out.getStatus();
        out.write (text.data(), text.size());
        out.flush(); // FlushFileBuffers
        written = out.getStatus();
    } // closed before it is moved
    if (written.wasOk() && beside.getFile().getSize() != static_cast<juce::int64> (text.size()))
        written = juce::Result::fail ("the file was not written whole");
    return written.failed() ? written : FileStorage::replaceFile (beside.getFile(), file);
}

juce::AudioDeviceManager* deviceManager() {
   #if JucePlugin_Build_Standalone
    if (auto* holder = juce::StandalonePluginHolder::getInstance()) return &holder->deviceManager;
   #endif
    return nullptr;
}

// The window shows the app's own pages only (Task 35b). JUCE adds its bridge's script to every document and takes the messages of the top
// document whatever its origin, so a foreign page loaded at the top could send the shell any message (native/PROTOKOLL.md section 7); a frame's
// messages do not reach the shell. A navigation of the top document that leaves the resource provider's root does not happen, nor does any new
// window: an http(s) address goes to `leaves` (the system's browser), any other scheme is refused.
class Browser final : public juce::WebBrowserComponent {
public:
    using WebBrowserComponent::WebBrowserComponent;
    std::function<void (const juce::String&)> leaves;
    std::function<void (const juce::File&)> dropped; // a file dropped on the page: the WebView would open it itself

    bool pageAboutToLoad (const juce::String& url) override {
        if (url.startsWith (getResourceProviderRoot())) return true;
        newWindowAttemptingToLoad (url);
        return false;
    }
    void newWindowAttemptingToLoad (const juce::String& url) override { // JUCE marks the request handled: no window opens
        if (url.startsWithIgnoreCase ("file:")) {
            dropped (juce::URL (url).getLocalFile());
            return;
        }
        const bool web = url.startsWithIgnoreCase ("https://") || url.startsWithIgnoreCase ("http://");
        if (web && ! url.startsWith (getResourceProviderRoot())) leaves (url);
    }
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit Editor (BackingtrackProcessor& p) : AudioProcessorEditor (p), processor (p) {
        // The strip: what holds for every page (which page, the language) and the measurements.
        for (int i = 0; i < 2; ++i) {
            addAndMakeVisible (leads[i]);
            leads[i].onClick = [this, i] {
                go (leadsTo[i]);
            };
        }
        shows (Page::generator);
        addAndMakeVisible (language);
        language.addItem ("Deutsch", 1);
        language.addItem ("English", 2);
        language.setSelectedId (1, juce::dontSendNotification);
        language.setTitle ("Sprache / Language");
        language.onChange = [this] { // the page that shows switches and remembers the choice for the other one
            english = language.getSelectedId() == 2;
            shows (shown);
            browser.emitEventIfBrowserIsVisible ("language", juce::var (english ? "en" : "de"));
        };
        addAndMakeVisible (status);
        status.setFont (juce::FontOptions (13.0f));

        // BTG_NO_BROWSER (every app of a test or check, app-window.mjs startApp): no browser on the user's screen, the page is told instead
        browser.leaves = [this, tell = juce::SystemStats::getEnvironmentVariable ("BTG_NO_BROWSER", {}).isNotEmpty()] (const juce::String& url) {
            if (tell) browser.emitEventIfBrowserIsVisible ("external", juce::var (url));
            else juce::URL (url).launchInDefaultBrowser();
        };
        browser.setWantsKeyboardFocus (true); // JUCE's own does not take it: the keys would stay in the window until a click into the page
        browser.dropped = [this] (const juce::File& file) {
            if (! file.hasFileExtension (BackingtrackProcessor::trackTypes) || ! file.existsAsFile()) return;
            juce::MessageManager::callAsync ([editor = juce::Component::SafePointer<Editor> (this), file] { // not inside the WebView's own navigation
                if (editor == nullptr) return;
                if (editor->shown != Page::track) editor->go (Page::track);
                editor->lastKey.clear(); // loadTrack queues a stop job
                editor->processor.loadTrack (file);
            });
        };
        addAndMakeVisible (browser);
        setResizable (true, true);
        setSize (1440, 930);
        browser.goToURL (juce::WebBrowserComponent::getResourceProviderRoot() + generatorPage);
        startTimerHz (30);
    }

    void resized() override {
        auto area = getLocalBounds();
        auto strip = area.removeFromTop (30).reduced (4, 3);
        leads[0].setBounds (strip.removeFromLeft (110));
        leads[1].setBounds (strip.removeFromLeft (114).withTrimmedLeft (4));
        language.setBounds (strip.removeFromLeft (104).withTrimmedLeft (4));
        status.setBounds (strip.withTrimmedLeft (10));
        browser.setBounds (area);
    }

private:
    // The strip's own texts in the language chosen.
    juce::String text (const char* german, const char* inEnglish) const { return juce::String::fromUTF8 (english ? inEnglish : german); }

    // The page that shows is left for another: its sound stops, in order with the queued transport messages, and a file it played gives the engine
    // back the output (the track page's next playFile takes it again).
    void leave (Page to) {
        processor.loader.addJob ([&p = processor, from = shown, to] { p.leavePage (from == Page::track, to == Page::track); });
        lastKey.clear(); // a job between two steps of one knob: neither is dropped
    }

    void go (Page to) {
        leave (to);
        shows (to);
        browser.goToURL (juce::WebBrowserComponent::getResourceProviderRoot() + pageFiles[static_cast<int> (to)]);
    }

    // Which page shows: the two buttons lead to the two others, in the order generator, own track, audition.
    void shows (Page page) {
        shown = page;
        processor.mayRoll = page == Page::generator;
        int n = 0;
        for (const auto to : allPages) {
            if (to == page) continue;
            leadsTo[n] = to;
            leads[n++].setButtonText (to == Page::generator ? "Generator" : to == Page::track ? text ("Eigener Track", "Own track") : text ("Hörprobe", "Audition"));
        }
    }

    // UI -> engine. Messages come from the pages' door native/app/ui/session.js (native/PROTOKOLL.md section 7).
    void handle (const juce::var& message) {
        const auto type = message["type"].toString();
        if (type == "sync") {
            if (const auto loaded = pageNamed (message["page"].toString()); loaded != shown) { // another page than the one that showed loaded: the browser went there itself (back, forward)
                leave (loaded);
                shows (loaded);
            }
            browser.grabKeyboardFocus(); // after a start and after a click on the strip: the space key plays without a click into the page first
        }
        if (queued.contains (type)) {
            auto& p = processor;
            // An action whose next queued message is a newer action of the same Session::replaceKey (one knob's steps) is dropped when its job starts:
            // the newer one replaces its effect whole (PROTOKOLL.md section 7), it gets no answer of its own. Any other message between keeps it.
            // Only the actions named here can have a key: any other text (an import of megabytes) is not parsed on the message thread.
            const auto json = type == "action" ? message["json"].toString() : juce::String();
            const bool keyed = json.contains ("\"setTimbre\"") || json.contains ("\"setRhythmKnob\"") || json.contains ("\"editPart\"") || json.contains ("\"setTunable\"") || json.contains ("\"setAmpKnob\"");
            const auto key = keyed ? btg::Session::replaceKey (json.toStdString()) : std::string();
            if (! key.empty() && key == lastKey) lastDropped->store (true);
            const auto dropped = key.empty() ? nullptr : std::make_shared<std::atomic<bool>> (false);
            lastKey = key;
            lastDropped = dropped;
            p.loader.addJob ([&p, message, dropped, editor = juce::Component::SafePointer<Editor> (this)] {
                const Answered answered = [editor, seq = message["seq"]] (const BackingtrackProcessor::Answer& a) {
                    juce::MessageManager::callAsync ([editor, a, seq] { if (editor != nullptr) editor->answer (a, seq); });
                };
                const Done result = dropped != nullptr && dropped->load() ? Done {} : control (p, message, answered);
                p.controlArrived();
                juce::MessageManager::callAsync ([editor, message, result] { if (editor != nullptr) editor->done (message, result); });
            });
            return;
        }
        if (type == "tone3000") { // amp-panel.js and the manager: find a NAM profile on TONE3000 for a layer or a group (Tone3000.h); the result comes as the event "tone3000"
            // a toneId: load that tone (the recommended amps); no layer: the manager's search, whose window stays open until the user closes it
            if (message["toneId"].toString().isNotEmpty())
                tone3000.load (message["toneId"].toString(), message["group"].toString(), message["model"].toString(), english ? "en" : "de");
            else tone3000.select (message["layer"].toString(), message["group"].toString(), english ? "en" : "de", message["layer"].toString().isEmpty());
            return;
        }
        if (type == "namFolderChoose") { // the manager's "Ändern …": the system's folder dialog, then as namFolderSet in the queue
            namChooser = std::make_unique<juce::FileChooser> (text ("Ordner für NAM-Profile", "Folder for NAM profiles"), processor.namFolder());
            namChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& c) {
                const auto folder = c.getResult();
                auto* m = new juce::DynamicObject();
                m->setProperty ("type", folder == juce::File() ? "namList" : "namFolderSet"); // cancelled: the page still gets its namLibrary
                m->setProperty ("path", folder.getFullPathName());
                namChooser.reset(); // FileChooser::finished touches nothing of the chooser after this callback
                handle (juce::var (m));
            });
            return;
        }
        if (type == "namFolderReveal") { // the manager's "Im Explorer öffnen"; BTG_NO_BROWSER (tests): no Explorer on the user's screen, the page is told
            const auto folder = processor.namFolder();
            if (juce::SystemStats::getEnvironmentVariable ("BTG_NO_BROWSER", {}).isNotEmpty()) browser.emitEventIfBrowserIsVisible ("external", juce::var (folder.getFullPathName()));
            else folder.startAsProcess();
            return;
        }
        if (type == "ping") { // measures the way UI -> app and back
            if (positionLog.isNotEmpty()) { // diagnosis: the reply carries the engine's position
                auto* reply = new juce::DynamicObject();
                reply->setProperty ("id", message["id"]);
                reply->setProperty ("beats", processor.transport.beats());
                browser.emitEventIfBrowserIsVisible ("pong", juce::var (reply));
                return;
            }
            browser.emitEventIfBrowserIsVisible ("pong", message);
            return;
        }
        if (type == "positionLog") {
            if (positionLog.isNotEmpty()) juce::File (positionLog).appendText (message["line"].toString() + "\n");
            return;
        }
        if (type == "openFile") {
            chooser = std::make_unique<juce::FileChooser> (text ("Track laden", "Load track"), juce::File(), "*." + juce::String (BackingtrackProcessor::trackTypes).replace (";", ";*."));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c) {
                if (! c.getResult().existsAsFile()) return;
                lastKey.clear(); // loadTrack queues a stop job
                processor.loadTrack (c.getResult());
            });
        } else if (type == "loadFile") { // the same without the dialog: the songs opened last, and the automatic check
            lastKey.clear();
            processor.loadTrack (juce::File (message["path"].toString()));
        } else if (type == "recent") sendRecent(); // the page is about to show the list
        else if (type == "language") { // a page says which language it shows (it remembers the choice)
            english = message["lang"].toString() == "en";
            language.setSelectedId (english ? 2 : 1, juce::dontSendNotification);
            shows (shown);
        } else if (type == "fileVolume") { // at once: the hand on the slider hears it
            if (const auto& v = message["volume"]; v.isDouble() || v.isInt() || v.isInt64()) processor.fileVolume = juce::jlimit (0.0f, 1.0f, (float) v);
        } else if (type == "exportAv") exportAv (message);
        else if (type == "exportAvCancel") {
            if (exporter != nullptr) exporter->cancel();
            else exportCancelled = true; // while its file is chosen or its session copied: it does not start (runExport)
        } else if (type == "exportAvSeen") {
            if (! exportRuns()) exportSaid = juce::var();
        } else if (type == "trackErrorSeen") processor.forgetTrackError();
        else if (type == "hello") {
            sentTrack = -1; // a page that just opened gets the analysis of the loaded track again
        } else if (type == "buffer") { // measurement only: another buffer size of the audio device
            if (auto* devices = deviceManager()) {
                auto setup = devices->getAudioDeviceSetup();
                setup.bufferSize = (int) message["frames"];
                devices->setAudioDeviceSetup (setup, true);
            }
        }
        processor.controlArrived();
    }

    // An event as emitEventIfBrowserIsVisible sends it (emitByBackend with the payload's JSON in a quoted literal), escaped in one pass: JUCE's
    // escapes with String::replace, which copies the whole text once per backslash, and the session's texts travel as strings, a quote escaped in
    // each key and value (the lanes' 1 MB has about 200 000: minutes on the message thread; a profile view of 1,000 nodes, 170 KB: seconds).
    // text: the object's `json`, a JSON text of its own (a song's events: nearly a megabyte). It goes to the listeners as a literal, where a quote needs no
    // escape: as part of the payload's JSON each one had three characters, was written by JUCE (16 ms) and read twice by the page.
    void emit (const char* event, const juce::var& object, const std::string* text = nullptr) {
        if (! browser.isVisible()) return;
        const std::string json = juce::JSON::toString (object, true).toStdString();
        std::string script = "window.__JUCE__.backend.";
        const auto quoted = [&script] (const std::string& t) {
            script.reserve (script.size() + t.size() + t.size() / 4 + 8);
            script += '\'';
            for (const char ch : t) {
                if (ch == '\\') script += "\\\\";
                else if (ch == '\'') script += "\\'";
                else if (ch == '\n') script += "\\n";
                else if (ch == '\r') script += "\\r";
                else script += ch;
            }
            script += '\'';
        };
        if (text == nullptr) {
            script += std::string ("emitByBackend(\"") + event + "\", ";
            quoted (json);
        } else { // what emitByBackend does with a payload it has parsed
            script += std::string ("listeners.emitEvent(\"") + event + "\", Object.assign(" + json + ", {json: ";
            quoted (*text);
            script += "})";
        }
        script += ");";
        browser.evaluateJavascript (utf8 (script));
    }

    void emitText (const char* event, const std::string& text) { emit (event, juce::var (new juce::DynamicObject()), &text); }

    // Message thread: the session's answer (PROTOKOLL.md section 7): `tables` with the answer to `sync`, `derived` when its text changed, `state`
    // (with the `seq` of the action it answers), then `profiles` when its text came with it.
    void answer (const BackingtrackProcessor::Answer& a, const juce::var& seq) {
        if (! a.tables.empty()) {
            emitText ("tables", a.tables);
            sentDerived.clear(); // a page that synced has no derived yet
        }
        if (! a.derived.empty() && a.derived != sentDerived) {
            sentDerived = a.derived;
            emitText ("derived", a.derived);
        }
        auto* state = new juce::DynamicObject();
        if (a.change) {
            auto* change = new juce::DynamicObject();
            const auto& c = *a.change;
            for (const auto& [name, on] : { std::pair { "events", c.events }, { "sound", c.sound }, { "voices", c.voices }, { "tempo", c.tempo }, { "mix", c.mix },
                                            { "restart", c.restart }, { "inPlace", c.inPlace }, { "profiles", c.profiles } })
                change->setProperty (name, on);
            state->setProperty ("change", juce::var (change));
        }
        state->setProperty ("events", a.events);
        state->setProperty ("undo", a.undo);
        state->setProperty ("redo", a.redo);
        if (! seq.isVoid()) state->setProperty ("seq", seq);
        emit ("state", juce::var (state), &a.state);
        if (! a.profiles.empty()) emitText ("profiles", a.profiles);
        if (nextRoll.isNotEmpty() && ! following) askNext(); // the song or the mode's settings may be others now
    }
    // the corrections' view of the track `version` (PROTOKOLL.md section 7); `seq`: of the input it answers, `json` and `chords` empty when that changed nothing
    void emitCorrections (const BackingtrackProcessor::Corrected& c, const juce::var& seq) {
        auto* corrected = new juce::DynamicObject();
        if (! seq.isVoid()) corrected->setProperty ("seq", seq);
        corrected->setProperty ("version", c.version);
        corrected->setProperty ("json", utf8 (c.view));
        corrected->setProperty ("chords", utf8 (c.chords));
        emit ("corrections", juce::var (corrected));
    }
    void emitLanes (const BackingtrackProcessor::Lanes& lanes) {
        auto* events = new juce::DynamicObject();
        events->setProperty ("number", lanes.number);
        events->setProperty ("bpm", lanes.bpm);
        events->setProperty ("beats", lanes.beats);
        emit ("events", juce::var (events), &lanes.json);
    }

    // Message thread: a queued message has run on the loader thread.
    void done (const juce::var& message, const Done& r) {
        const auto type = message["type"].toString();
        if (type == "sync") { // after its `state` and `profiles` (answered): the last lanes, the voices' state, and the position at the next tick
            if (r.lanes) emitLanes (*r.lanes);
            browser.emitEventIfBrowserIsVisible ("voices", juce::JSON::parse (r.status));
            sentPosition.clear();
            sentWave = -1; // the waveform as it stands, at the next tick
            if (! r.corrected.view.empty()) emitCorrections (r.corrected, {}); // the own songs' page: its view as it stands
            // the generator's page loaded anew: the export that runs, or an end the user has not seen
            if (shown == Page::generator && ! exportSaid.isVoid()) emit ("exportAv", exportSaid);
            return;
        }
        if (type == "fix") {
            emitCorrections (r.corrected, message["seq"]);
            return;
        }
        if (type == "chordDisplays" || type == "chordGuide") {
            auto* reply = new juce::DynamicObject();
            reply->setProperty ("seq", message["seq"]);
            reply->setProperty ("json", utf8 (r.text));
            emit (type.toRawUTF8(), juce::var (reply));
            return;
        }
        if (type == "export") {
            auto* file = new juce::DynamicObject();
            file->setProperty ("key", message["key"]);
            file->setProperty ("name", message["name"]);
            file->setProperty ("json", utf8 (r.text));
            emit ("export", juce::var (file));
            return;
        }
        if (type == "exportTunables") {
            emitText ("exportTunables", r.text);
            return;
        }
        if (type == "probe") {
            auto* reply = new juce::DynamicObject();
            reply->setProperty ("seq", message["seq"]);
            reply->setProperty ("started", r.text == "true");
            emit ("probe", juce::var (reply));
            return;
        }
        if (type.startsWith ("nam")) { // every message on the collection gets one namLibrary, in order (nam-library.js waits for it)
            emitText ("namLibrary", r.text.empty() ? std::string ("{\"error\":\"failed\"}") : r.text);
            return;
        }
        if (type == "saveFile") {
            if (r.failed.isNotEmpty()) saved (message, "failed", r.failed); // taking the text threw: not "nothing to back up"
            else save (message, r.text);
            return;
        }
        if (r.failed.isNotEmpty()) error = r.failed; // a failed message of any type shows in the strip (the engine's next track or voices sets it anew)
        if (type == "playSession" && message.hasProperty ("seq")) run = (int) message["seq"]; // the first report of this run tells the page whether its start plays
        if (r.status.isNotEmpty()) {
            const auto voices = juce::JSON::parse (r.status);
            browser.emitEventIfBrowserIsVisible ("voices", voices);
            error = r.failed;
            for (const auto& layer : layerNames) {
                const auto state = voices[juce::Identifier (layer)].toString();
                if (error.isEmpty() && state.startsWith ("error: ")) error = layer + ": " + state.fromFirstOccurrenceOf ("error: ", false, false);
            }
        }
        if (r.lanes) emitLanes (*r.lanes); // last: it is large, and the page may draw a frame after it
    }

    // Message thread: `saveFile` (PROTOKOLL.md section 7) with the export's text, taken in order with the queued messages. No text: nothing is
    // written. With BTG_SAVE_DIR (tests and checks) the file goes into that folder under the page's name, without a dialog; else into the file the
    // user picks in the save dialog. Every way ends in one answer: saved, cancelled, failed (with the system's reason) or nothing.
    void save (const juce::var& message, const std::string& json) {
        const auto name = legalFileName (message["file"].toString());
        if (json.empty()) saved (message, "nothing");
        else if (saveDir.isNotEmpty()) saveTo (juce::File (saveDir).getChildFile (name), message, json);
        // one dialog at a time: a second save that comes while it is open (sent just before it opened, or while it is open: whether the window
        // takes clicks then is not measured; JUCE gives the dialog the active window of the dialog's own thread as its owner) is answered
        // cancelled, without a word on the page. shortcut: untested (no test opens the dialog), upgrade:
        // when a second save is seen to come through, queue it behind the open dialog
        else if (saveDialog != nullptr) saved (message, "cancelled");
        else {
            saveDialog = std::make_unique<juce::FileChooser> (text ("Datei speichern", "Save file"), saveFolder.getChildFile (name), "*.json");
            saveDialog->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                     [this, message, json] (const juce::FileChooser& c) {
                const auto file = c.getResult();
                saveDialog.reset(); // FileChooser::finished touches nothing of the chooser after this callback
                if (file == juce::File()) { saved (message, "cancelled"); return; }
                saveFolder = file.getParentDirectory();
                saveTo (file, message, json);
            });
        }
    }

    // Both ways of a save end here: the file written, and the answer.
    void saveTo (const juce::File& file, const juce::var& message, const std::string& json) {
        const auto written = writeFile (file, json);
        saved (message, written.wasOk() ? "saved" : "failed", written.getErrorMessage().trim()); // the system's text ends with a line break
    }

    void saved (const juce::var& message, const char* result, const juce::String& reason = {}) {
        auto* answer = new juce::DynamicObject();
        answer->setProperty ("seq", message["seq"]);
        answer->setProperty ("result", result);
        if (reason.isNotEmpty()) answer->setProperty ("error", reason);
        emit ("saveFile", juce::var (answer));
    }

    // `exportAv` (PROTOKOLL.md section 7): the song as MP3 or MP4 into the file the user picks in the save dialog (BTG_SAVE_DIR: into that folder
    // under the page's name, without a dialog). One at a time: another while one runs or its dialog is open is answered `failed` with `busy`.
    // The session is copied first, on the loader thread after the actions sent before: what the page showed when the user exported, also when the song changes
    // while the dialog is open.
    void exportAv (const juce::var& message) {
        if (exportRuns() || exportDialog != nullptr) {
            exportAnswer (message["seq"], "failed", 0.0f, "busy");
            return;
        }
        exportCancelled = false;
        exportStarting = true;
        lastKey.clear(); // a job between two steps of one knob: neither is dropped
        processor.loader.addJob ([&p = processor, message, editor = juce::Component::SafePointer<Editor> (this)] {
            auto job = std::make_shared<AvExport::Job>();
            job->session = p.copySession (AvExport::noStorage(), job->song);
            juce::MessageManager::callAsync ([editor, job, message] { if (editor != nullptr) editor->chooseExport (job, message); });
        });
    }

    void chooseExport (const std::shared_ptr<AvExport::Job>& job, const juce::var& message) {
        const juce::String extension = message["format"].toString() == "mp4" ? ".mp4" : ".mp3";
        auto name = legalFileName (message["file"].toString());
        if (! name.endsWithIgnoreCase (extension)) name += extension;
        if (saveDir.isNotEmpty()) {
            runExport (std::move (*job), message, juce::File (saveDir).getChildFile (name));
            return;
        }
        exportDialog = std::make_unique<juce::FileChooser> (text ("Song exportieren", "Export song"), saveFolder.getChildFile (name), "*" + extension);
        exportDialog->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                   [this, job, message, extension] (const juce::FileChooser& c) {
            auto file = c.getResult();
            exportDialog.reset(); // FileChooser::finished touches nothing of the chooser after this callback
            if (file == juce::File()) {
                exportStarting = false;
                exportAnswer (message["seq"], "cancelled");
                return;
            }
            saveFolder = file.getParentDirectory();
            if (! file.hasFileExtension (extension)) file = file.withFileExtension (extension);
            runExport (std::move (*job), message, file);
        });
    }

    void runExport (AvExport::Job job, const juce::var& message, const juce::File& file) {
        exportStarting = false;
        if (exportCancelled) {
            exportAnswer (message["seq"], "cancelled");
            return;
        }
        exportAnswer (message["seq"], "audio");
        auto& s = job.settings;
        s.video = message["format"].toString() == "mp4";
        s.audioKbps = juce::jlimit (128, 320, static_cast<int> (message["kbps"]));
        s.height = juce::jlimit (720, 2160, static_cast<int> (message["height"]));
        s.fps = static_cast<int> (message["fps"]) >= 60 ? 60 : 30;
        s.byQuality = message["compression"].toString() != "rate";
        auto& f = job.frame;
        f.title = message["title"].toString();
        f.scale = message["scale"].toString();
        f.barWord = message["bar"].toString();
        f.inWord = message["in"].toString();
        f.degrees = message["labels"].toString() == "degrees";
        f.frets = juce::jlimit (5, 22, static_cast<int> (message["frets"]));
        if (const auto* parts = message["parts"].getArray())
            for (const auto& part : *parts) f.parts.push_back ({ part["from"], part["to"], part["label"].toString() });
        job.file = file;
        job.fonts = appRoot().getChildFile ("assets/fonts");
        exportSeq = message["seq"];
        sentExport = -1;
        exporter = std::make_unique<AvExport> ([&p = processor] (const std::string& id) { return p.pack (id); }, std::move (job));
    }

    // the page hears how far the export is: phase audio, video, encode, then saved, cancelled or failed (with the reason)
    void exportAnswer (const juce::var& seq, const juce::String& phase, float progress = 0.0f, const juce::String& reason = {}) {
        auto* answer = new juce::DynamicObject();
        answer->setProperty ("seq", seq);
        answer->setProperty ("phase", phase);
        answer->setProperty ("progress", progress);
        if (reason.isNotEmpty()) answer->setProperty ("error", reason);
        exportSaid = juce::var (answer);
        emit ("exportAv", exportSaid);
    }

    // "Weiterwürfeln" (PROTOKOLL.md section 7), at every tick: near the song's end the draws of the next one are made and the page hears what they bring (`next`), at
    // the end the song follows with these draws. What changes the song in between (answer) asks again with the same draws.
    void followSong (bool ended) {
        auto& p = processor;
        const bool near = ended || (p.sessionPlays && p.rolls() && p.transport.playing() && p.transport.beats() >= p.nextFrom);
        if (! near) {
            if (nextRoll.isNotEmpty()) sayNext ({});
            nextRoll.clear();
            return;
        }
        if (following) return;
        if (nextRoll.isEmpty()) {
            auto& r = juce::Random::getSystemRandom();
            auto* roll = new juce::DynamicObject();
            roll->setProperty ("action", "rollOn");
            roll->setProperty ("variant", 1 + r.nextInt (9999));
            for (const char* draw : { "style", "tempo", "scale", "root" }) roll->setProperty (draw, r.nextDouble());
            nextRoll = juce::JSON::toString (juce::var (roll), true);
            if (! ended) askNext();
        }
        if (! ended) return;
        following = true;
        p.loader.addJob ([&p, roll = nextRoll.toStdString(), editor = juce::Component::SafePointer<Editor> (this)] {
            Done done;
            try {
                const auto f = p.rollNext (roll, [editor] (const BackingtrackProcessor::Answer& a) {
                    juce::MessageManager::callAsync ([editor, a] { if (editor != nullptr) editor->answer (a, {}); });
                });
                done = { f.failed, f.status, f.lanes };
            } catch (const std::exception& e) { done.failed = e.what(); }
            juce::MessageManager::callAsync ([editor, done] {
                if (editor == nullptr) return;
                editor->done (juce::var(), done);
                editor->following = false;
            });
        });
    }
    void askNext() {
        processor.loader.addJob ([&p = processor, roll = nextRoll, editor = juce::Component::SafePointer<Editor> (this)] {
            std::string text;
            try { text = p.nextSong (roll.toStdString()); } catch (const std::exception&) { return; } // the page says nothing then; the start says what fails
            juce::MessageManager::callAsync ([editor, roll, text] { if (editor != nullptr && editor->nextRoll == roll) editor->sayNext (text); });
        });
    }
    void sayNext (const std::string& text) { emitText ("next", text.empty() ? "null" : text); }
    bool exportRuns() const { return exporter != nullptr || exportStarting; }
    // The songs opened last whose file is there. Looked up on a thread of its own: a drive that does not answer holds up neither the page nor the
    // queue of the transport's messages.
    void sendRecent() {
        processor.loader.addJob ([&p = processor, n = ++recentAsked, editor = juce::Component::SafePointer<Editor> (this)] {
            juce::Thread::launch ([paths = p.recentPaths(), n, editor] {
                juce::Array<juce::var> files;
                for (const auto& path : paths) {
                    const juce::File file (path);
                    if (! file.existsAsFile()) continue;
                    auto* entry = new juce::DynamicObject();
                    entry->setProperty ("name", file.getFileName());
                    entry->setProperty ("folder", file.getParentDirectory().getFullPathName());
                    entry->setProperty ("path", path);
                    files.add (juce::var (entry));
                }
                auto* recent = new juce::DynamicObject();
                recent->setProperty ("files", files);
                juce::MessageManager::callAsync ([editor, n, message = juce::var (recent)] { if (editor != nullptr && n == editor->recentAsked) editor->emit ("recent", message); });
            });
        });
    }

    // Engine -> UI: position, levels and measurements, 30 times a second; the UI interpolates the position in between.
    void timerCallback() override {
        // The window of JUCE's standalone shell comes without a maximise button; ask for all three. Only once the
        // window is up: asked for earlier (when the editor is put in), the window takes its size before the editor
        // has one and opens tiny.
        if (! hasWindowButtons) {
            if (auto* window = dynamic_cast<juce::DocumentWindow*> (getTopLevelComponent()); window != nullptr && window->isShowing()) {
                window->setTitleBarButtonsRequired (juce::DocumentWindow::allButtons, false);
                hasWindowButtons = true;
            }
        }
        auto* state = new juce::DynamicObject();
        state->setProperty ("run", run);
        const bool ended = processor.songEnded(); // between two songs of "Weiterwürfeln": still playing for the page, the clock stands
        const bool playing = processor.transport.playing() || ended; // read once: a preview ending between two reads would give `playing` without `preview`
        followSong (ended);
        state->setProperty ("playing", playing);
        state->setProperty ("standing", processor.transport.standing() || ended); // the lead: playing, but the clock stands (the page must not run on)
        state->setProperty ("beats", processor.transport.beats());
        state->setProperty ("cursor", processor.cursor.load());
        // while a preview plays: its seq (beats are then the place in the preview); the transport stops at its end by itself
        if (const int preview = processor.previewing; preview != 0 && playing) state->setProperty ("preview", preview);
        state->setProperty ("bpm", processor.transport.bpm());
        auto* peaks = new juce::DynamicObject();
        for (int l = 0; l < layerNames.size(); ++l) peaks->setProperty (juce::Identifier (layerNames[l]), processor.engine.takePeak (l));
        peaks->setProperty ("master", processor.engine.takePeak (btg::Engine::layerCount));
        peaks->setProperty ("file", processor.filePlayer.takePeak());
        state->setProperty ("peaks", juce::var (peaks));
        state->setProperty ("error", error);
        state->setProperty ("reactionMs", processor.reactionMs.load());
        state->setProperty ("load", processor.load.load());
        if (positionLog.isNotEmpty()) state->setProperty ("positionLog", true);
        juce::String device = text ("kein Audiogerät", "no audio device");
        if (auto* devices = deviceManager()) {
            if (auto* d = devices->getCurrentAudioDevice()) {
                const double rate = d->getCurrentSampleRate(), latency = 1000.0 * d->getOutputLatencyInSamples() / rate;
                state->setProperty ("device", d->getName());
                state->setProperty ("deviceType", d->getTypeName());
                state->setProperty ("bufferFrames", d->getCurrentBufferSizeSamples());
                state->setProperty ("sampleRate", rate);
                state->setProperty ("outputLatencyMs", latency);
                state->setProperty ("xruns", devices->getXRunCount());
                juce::Array<juce::var> sizes;
                for (const int size : d->getAvailableBufferSizes()) sizes.add (size);
                state->setProperty ("bufferSizes", sizes);
                device = juce::String (d->getCurrentBufferSizeSamples()) + text (" Frames bei ", " frames at ") + juce::String (rate / 1000.0, 1) + " kHz  |  "
                       + text ("Ausgabelatenz ", "Output latency ") + juce::String (latency, 1) + " ms  |  " + text ("Aussetzer ", "Dropouts ") + juce::String (devices->getXRunCount());
            }
        }
        const auto track = processor.trackState();
        auto* file = new juce::DynamicObject();
        const bool loading = processor.trackLoading;
        file->setProperty ("loading", loading);
        file->setProperty ("progress", processor.trackProgress.load());
        file->setProperty ("name", loading ? processor.loadingName() : track.name);
        file->setProperty ("error", track.error);
        state->setProperty ("file", juce::var (file));
        browser.emitEventIfBrowserIsVisible ("engine", juce::var (state));
        processor.exportRuns = exportRuns();
        processor.english = english;
        if (exporter != nullptr) {
            if (const auto s = exporter->status(); s.version != sentExport) {
                sentExport = s.version;
                exportAnswer (exportSeq, s.phase, s.progress, s.error);
                if (s.over) exporter.reset(); // its thread has ended
            }
        }
        // what the displays show at the session song's place (PROTOKOLL.md section 7), when its text changed; never waiting for the session's lock
        const bool sessionPlays = processor.sessionPlays && processor.transport.playing();
        const double at = sessionPlays ? processor.transport.beats() : processor.cursor.load(); // standing: the cursor's place
        processor.wave.focus (at); // the waveform renders from the place the page shows first
        if (const int version = processor.wave.version(); version != sentWave) {
            sentWave = version;
            const auto w = processor.wave.view();
            auto* wave = new juce::DynamicObject();
            wave->setProperty ("number", w.number);
            wave->setProperty ("seconds", w.seconds);
            wave->setProperty ("rate", WaveRenderer::perSecond);
            wave->setProperty ("peaks", juce::String (w.peaks));
            wave->setProperty ("done", w.done);
            emit ("wave", juce::var (wave));
        }
        if (const auto place = ended ? std::nullopt : processor.positionNow (at); place && ! place->empty() && *place != sentPosition) {
            sentPosition = *place;
            auto* position = new juce::DynamicObject();
            position->setProperty ("json", utf8 (sentPosition));
            emit ("position", juce::var (position));
        }
        if (track.version != sentTrack && track.analysis.isNotEmpty()) {
            auto* result = new juce::DynamicObject();
            result->setProperty ("name", track.name);
            result->setProperty ("seconds", track.seconds);
            result->setProperty ("json", track.analysis);
            result->setProperty ("peaks", track.peaks);
            result->setProperty ("peakRate", 100);
            result->setProperty ("loadMs", track.loadMs);
            result->setProperty ("analysisMs", track.analysisMs);
            result->setProperty ("video", track.video.isNotEmpty());
            result->setProperty ("version", track.version);
            browser.emitEventIfBrowserIsVisible ("analysis", juce::var (result));
            emitCorrections (processor.correctionsNow(), {}); // given before the track was published: this song's view (or a newer song's, whose analysis the next tick sends)
        }
        if (track.version != sentTrack || (wasLoading && ! loading)) sendRecent(); // a page that opened, a song loaded, a file that could not be
        wasLoading = loading;
        sentTrack = track.version;

        if (++ticks % 8 == 0) {
            const double beats = processor.transport.beats();
            const auto place = processor.playsFile ? text ("Sekunde ", "Second ") + juce::String (beats, 1)
                                                   : text ("Takt ", "Bar ") + juce::String (1 + (int) std::floor (beats / processor.engine.beatsPerBar()));
            status.setText (error.isNotEmpty() ? text ("Fehler: ", "Error: ") + error
                                               : place + "  |  " + device + "  |  " + text ("Reaktion ", "Response ") + juce::String (processor.reactionMs.load(), 1)
                                                     + " ms  |  " + text ("Last ", "Load ") + juce::String (100.0f * processor.load.load(), 1) + " %",
                            juce::dontSendNotification);
        }
    }

    // The loaded video file itself, for the page's <video>: it shows the picture, muted; the sound stays with the engine.
    // shortcut: the whole file goes through memory in one answer; serve ranges when files over 1 GB matter.
    std::optional<juce::WebBrowserComponent::Resource> video() const {
        static const std::map<juce::String, juce::String> types {
            { ".mp4", "video/mp4" }, { ".m4v", "video/mp4" }, { ".mov", "video/quicktime" }, { ".webm", "video/webm" },
            { ".mkv", "video/x-matroska" }, { ".avi", "video/x-msvideo" }, { ".wmv", "video/x-ms-wmv" },
        };
        const juce::File file (processor.trackState().video);
        const auto type = types.find (file.getFileExtension().toLowerCase());
        juce::MemoryBlock bytes;
        if (type == types.end() || ! file.existsAsFile() || file.getSize() > (juce::int64) 1 << 30 || ! file.loadFileAsData (bytes)) return std::nullopt;
        const auto* begin = static_cast<const std::byte*> (bytes.getData());
        return juce::WebBrowserComponent::Resource { { begin, begin + bytes.getSize() }, type->second };
    }

    BackingtrackProcessor& processor;
    juce::String nextRoll;  // the action of the song that comes, from its last bars on; empty: not made yet
    bool following = false; // the next song is on its way
    int run = 0; // the seq of the page's last playSession: which start the engine's reports belong to
    int ticks = 0;
    juce::String error;
    bool hasWindowButtons = false;
    // Diagnosis: BTG_POSITION_LOG=<file> in the environment makes the track page compare the position it shows
    // with the engine's twice a second and write the result there.
    const juce::String positionLog = juce::SystemStats::getEnvironmentVariable ("BTG_POSITION_LOG", {});
    int sentTrack = 0;     // version of the track analysis the page has
    bool wasLoading = false; // at the last tick
    int recentAsked = 0;     // counts sendRecent: a late answer to an older one is dropped
    std::string sentPosition; // the session's position text the page has
    int sentWave = -1;        // the waveform's version the page has
    std::string sentDerived;  // the session's derived text the page has
    // the replaceKey of the last queued message (empty: no action of a key) and the flag that drops its job
    std::string lastKey;
    std::shared_ptr<std::atomic<bool>> lastDropped;
    Page shown = Page::generator; // which page shows
    Page leadsTo[2] { Page::track, Page::audition }; // the pages the strip's two buttons lead to
    bool english = false;  // the language of the app, as the page that shows last said or the strip chose
    std::unique_ptr<juce::FileChooser> chooser;
    // saveFile: the folder of the tests and checks (no dialog); the dialog while it is open; the folder it opens in (the last save's of this run)
    const juce::String saveDir = juce::SystemStats::getEnvironmentVariable ("BTG_SAVE_DIR", {});
    std::unique_ptr<juce::FileChooser> saveDialog;
    juce::File saveFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    // exportAv: its save dialog while it is open; from the message until the export runs, the dialog included; the export that runs, the seq it answers, its
    // status the page has
    std::unique_ptr<juce::FileChooser> exportDialog;
    bool exportStarting = false;
    bool exportCancelled = false; // exportAvCancel came before the exporter was there
    std::unique_ptr<AvExport> exporter;
    juce::var exportSeq;
    int sentExport = -1;
    juce::var exportSaid; // the last `exportAv` answer, until the user has seen the export's end (`exportAvSeen`)
    juce::TextButton leads[2];
    juce::ComboBox language;
    juce::Label status;
    Tone3000 tone3000 { [this] (const juce::var& result) { browser.emitEventIfBrowserIsVisible ("tone3000", result); },
                        [this] (const juce::String& toneId) { return processor.namKnownTone (toneId); } };
    std::unique_ptr<juce::FileChooser> namChooser; // the manager's folder dialog while it is open
    Browser browser { juce::WebBrowserComponent::Options()
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        // the browser's profile (the pages' localStorage) beside the session's files: a check's BTG_STORAGE_DIR moves it too
        .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2().withUserDataFolder (FileStorage::defaultFolder().getChildFile ("WebView2")))
        .withNativeIntegrationEnabled()
        // a minimised window keeps its page: JUCE's default blanks it (about:blank) and goes back on restore, a new load that lost what the page
        // showed (its page, an open window) while the engine played on
        .withKeepPageLoadedWhenBrowserIsHidden()
        // every path under the root is answered here: one that is not served gets zero bytes (JUCE answers 200 always), never nothing, for which
        // WebView2 would go on to the network and look for juce.backend there
        .withResourceProvider ([this] (const juce::String& url) {
            const auto served = url.startsWith ("/media/video") ? video() : resource (url);
            return std::optional (served.value_or (juce::WebBrowserComponent::Resource { {}, "text/plain" }));
        })
        .withEventListener ("btg", [this] (const juce::var& message) { handle (message); }) };
};

} // namespace

juce::AudioProcessorEditor* createBackingtrackEditor (BackingtrackProcessor& p) { return new Editor (p); }
