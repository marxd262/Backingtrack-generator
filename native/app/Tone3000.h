#pragma once

// Finding and adding NAM profiles on TONE3000 (docs/superpowers/specs/2026-12-18-pegel-und-nam-design.md, part 3): the shell opens TONE3000's own
// select page (OAuth 2.0 with PKCE, prompt=select_tone) in a window of its own, takes the callback to http://127.0.0.1/callback there, then
// exchanges the code for a token and fetches the tone, its models and one model's file. The page gets the result as the event "tone3000" and
// stores the model with addNam. No token is kept: the window's WebView keeps the TONE3000 sign-in in its own cookies (the app's WebView2 folder).
// BTG_T3K_BASE replaces https://www.tone3000.com (the tests' stand-in server).

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <deque>
#include <memory>

class Tone3000 {
public:
    // the result for the page: { layer, group, toneId?, ok, text?, name?, origin?, tags?, existing?, reason? } (reason: "canceled", "network", "noModel",
    // "state", "error"); existing: the id of a profile of the chosen tone the collection has already (nothing was downloaded)
    using Done = std::function<void (const juce::var& result)>;
    using Known = std::function<juce::String (const juce::String& toneId)>; // the id of the collection's profile of a tone, empty when there is none
    Tone3000 (Done done, Known known);
    ~Tone3000();
    // Message thread. Opens the select window for `layer` ("chords", "lead", "bass": the bass gets bass amps; empty: the manager's) and the collection's
    // `group` the profile goes into, in `language` ("de", "en").
    // keepOpen (the manager): after each choice the window shows the picker again, until the user closes it; the profiles load one after another.
    void select (const juce::String& layer, const juce::String& group, const juce::String& language, bool keepOpen = false);
    // Message thread. Loads the tone `toneId` (prompt=load_tone: a tone the app has stored, the recommended amps) into `group`, its model named `model`
    // where the tone has several (empty: as pickModel chooses); the window stays open as for the manager.
    void load (const juce::String& toneId, const juce::String& group, const juce::String& model, const juce::String& language);

    // pure helpers (tests and the flow)
    static juce::String base();                                     // https://www.tone3000.com or BTG_T3K_BASE
    static juce::String challengeOf (const juce::String& verifier); // base64url(SHA-256(verifier)), no padding
    // the model to load: the one named `name` (case and every dash ignored) if the list has it, else A2 first, then the standard size; void if none
    static juce::var pickModel (const juce::var& models, const juce::String& name = {});

private:
    struct Window;
    Done done;
    Known known;
    struct Job { juce::String code, toneId, verifier, layer, group, model; std::weak_ptr<int> life; }; // life: taken on the message thread
    struct Worker;
    std::unique_ptr<Window> window;
    juce::String layer, group, model, language, verifier, state, asked; // asked: the tone a load_tone navigation is out for
    juce::String pickGroup; // the group of the manager's picker (a load in between has its own)
    bool keep = false, loading = false; // loading: a load_tone navigation is out, its callback not yet here
    struct Load { juce::String toneId, group, model; };
    std::deque<Load> loads; // tones asked for while one was on its way
    std::unique_ptr<Worker> worker; // loads the chosen tones one after another
    std::shared_ptr<int> life = std::make_shared<int> (0); // posted calls hold it weakly: after the destructor they do nothing
    void open (const juce::String& prompt, const juce::String& toneId); // the window (made if needed) on TONE3000's authorize page
    void callback (const juce::URL& url);
    void refuse (const juce::String& forLayer, const juce::String& forGroup, const juce::String& toneId); // a request the open window cannot take: answered "busy"
    void fetch (const Job& job); // the worker's thread: token, tone, model, file; posts the result
    void finish (const juce::var& result);
};
