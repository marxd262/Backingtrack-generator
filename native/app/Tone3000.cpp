#include "Tone3000.h"

#include "Storage.h"

#include <juce_cryptography/juce_cryptography.h>

#include <deque>
#include <optional>
#include <random>

namespace {
// The app's publishable key (TONE3000, Settings > API Keys): its OAuth client_id, meant to be shipped in clients. The secret key is never used.
constexpr const char* CLIENT_ID = "t3k_pub_LY-ok5HrQsduYYD_Mt9jE0Syfv2pwkBM";
constexpr const char* REDIRECT = "http://127.0.0.1/callback"; // a loopback address TONE3000 always accepts; the window takes it before it loads

juce::String randomText (int length) { // PKCE's verifier and the state: the unreserved characters of RFC 7636, from the system's random source
    static const char* const chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~";
    std::random_device device;
    std::uniform_int_distribution<int> pick (0, 65);
    juce::String out;
    for (int i = 0; i < length; ++i) out << juce::String::charToString (chars[pick (device)]);
    return out;
}

juce::String form (std::initializer_list<std::pair<const char*, juce::String>> fields) {
    juce::StringArray parts;
    for (const auto& [name, value] : fields) parts.add (juce::String (name) + "=" + juce::URL::addEscapeChars (value, true));
    return parts.joinIntoString ("&");
}

// one request; the body, or void with `status` set (0: no answer at all)
juce::String request (const juce::URL& url, const juce::String& token, int& status, bool post = false) {
    auto options = juce::URL::InputStreamOptions (post ? juce::URL::ParameterHandling::inPostData : juce::URL::ParameterHandling::inAddress)
                       .withConnectionTimeoutMs (20000)
                       .withStatusCode (&status)
                       .withExtraHeaders (token.isNotEmpty() ? "Authorization: Bearer " + token + "\r\n" : juce::String ("Content-Type: application/x-www-form-urlencoded\r\n"));
    status = 0;
    const auto stream = url.createInputStream (options);
    return stream != nullptr ? stream->readEntireStreamAsString() : juce::String();
}

juce::var text (const juce::var& v) { return v.isVoid() ? juce::var() : juce::var (v.toString()); }
} // namespace

// The select window: TONE3000's own pages; the callback ends it. A new window TONE3000 asks for (a sign-in with another provider) opens in the
// same window when it stays on TONE3000, else in the system's browser.
struct Tone3000::Window final : public juce::DocumentWindow {
    struct View final : public juce::WebBrowserComponent {
        using WebBrowserComponent::WebBrowserComponent;
        std::function<void (const juce::URL&)> called;
        bool pageAboutToLoad (const juce::String& url) override {
            if (url.startsWith (REDIRECT)) {
                juce::MessageManager::callAsync ([cb = called, url] { cb (juce::URL (url)); });
                return false;
            }
            return true;
        }
        // A page left while it loads (the picker, for a tone asked for) counts as an error: JUCE would open a page of its own for it, which cancels the
        // tone's. For a real error WebView2 shows its own.
        bool pageLoadHadNetworkError (const juce::String&) override { return false; }
        void newWindowAttemptingToLoad (const juce::String& url) override {
            if (url.startsWith (base())) goToURL (url);
            else if (url.startsWithIgnoreCase ("https://")) juce::URL (url).launchInDefaultBrowser();
        }
    };
    View view { juce::WebBrowserComponent::Options()
                    .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
                    .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2().withUserDataFolder (FileStorage::defaultFolder().getChildFile ("WebView2"))) };
    std::function<void()> closed;
    Window() : DocumentWindow ("TONE3000", juce::Colours::black, DocumentWindow::closeButton) {
        setUsingNativeTitleBar (true);
        setContentNonOwned (&view, false);
        setResizable (true, false);
        centreWithSize (980, 760);
    }
    void closeButtonPressed() override { if (closed) juce::MessageManager::callAsync (closed); } // not deleted inside its own call
};

// Loads the chosen tones one after another (a choice while one loads waits its turn): its own thread, the jobs in a queue under a lock.
struct Tone3000::Worker final : public juce::Thread {
    Tone3000& owner;
    juce::CriticalSection lock;
    std::deque<Job> jobs;
    explicit Worker (Tone3000& o) : Thread ("tone3000"), owner (o) {}
    void add (Job job) {
        { const juce::ScopedLock l (lock); jobs.push_back (std::move (job)); }
        notify();
    }
    void run() override {
        while (! threadShouldExit()) {
            std::optional<Job> job;
            { const juce::ScopedLock l (lock); if (! jobs.empty()) { job = jobs.front(); jobs.pop_front(); } }
            if (job) owner.fetch (*job);
            else wait (500);
        }
    }
};

Tone3000::Tone3000 (Done d, Known k) : done (std::move (d)), known (std::move (k)) {}
Tone3000::~Tone3000() {
    life.reset(); // a call already posted finds nothing
    if (worker != nullptr) worker->stopThread (25000);
}

juce::String Tone3000::base() {
    const auto given = juce::SystemStats::getEnvironmentVariable ("BTG_T3K_BASE", {});
    return given.isNotEmpty() ? given.trimCharactersAtEnd ("/") : juce::String ("https://www.tone3000.com");
}

juce::String Tone3000::challengeOf (const juce::String& v) {
    const juce::MemoryBlock digest = juce::SHA256 (v.toRawUTF8(), v.getNumBytesAsUTF8()).getRawData();
    return juce::Base64::toBase64 (digest.getData(), digest.getSize()).replaceCharacter ('+', '-').replaceCharacter ('/', '_').trimCharactersAtEnd ("=");
}

juce::var Tone3000::pickModel (const juce::var& models, const juce::String& name) {
    const juce::var list = models.isArray() ? models : models["data"];
    if (! list.isArray() || list.size() == 0) return {};
    // a name to compare: lower case, every dash a hyphen, single spaces
    const auto plain = [] (juce::String t) {
        for (const auto dash : { 0x2010, 0x2011, 0x2012, 0x2013, 0x2014, 0x2212 }) t = t.replaceCharacter (static_cast<juce::juce_wchar> (dash), '-');
        return t.toLowerCase().trim().replace ("  ", " ");
    };
    if (name.isNotEmpty())
        for (const auto& m : *list.getArray())
            if (m["model_url"].toString().isNotEmpty() && plain (m["name"].toString()) == plain (name)) return m;
    juce::var best;
    int bestScore = -1;
    for (const auto& m : *list.getArray()) {
        if (m["model_url"].toString().isEmpty()) continue;
        const int score = (m["architecture_version"].toString() == "2" ? 2 : 0) + (m["size"].toString() == "standard" ? 1 : 0);
        if (score > bestScore) { best = m; bestScore = score; }
    }
    return best;
}

void Tone3000::select (const juce::String& forLayer, const juce::String& forGroup, const juce::String& lang, bool keepOpen) {
    if (window != nullptr && ! (keep && keepOpen)) { // one at a time: the open window comes to the front, the asker hears it is busy
        window->toFront (true);
        refuse (forLayer, forGroup, {});
        return;
    }
    if (keepOpen) pickGroup = forGroup;
    if (window != nullptr && loading) { // a tone is on its way: the picker comes after it (a navigation now would cancel it)
        window->toFront (true);
        return;
    }
    layer = forLayer;
    group = forGroup;
    model = {};
    language = lang;
    keep = keepOpen;
    open ("select_tone", {});
}

void Tone3000::load (const juce::String& toneId, const juce::String& forGroup, const juce::String& forModel, const juce::String& lang) {
    if (window != nullptr && ! keep) { // the amp window's choice is open: it first; the card hears it is busy
        window->toFront (true);
        refuse ({}, forGroup, toneId);
        return;
    }
    language = lang;
    keep = true;
    if (window != nullptr && loading) { // one tone is on its way: this one after it (a second navigation would cancel the first)
        loads.push_back ({ toneId, forGroup, forModel });
        return;
    }
    layer = {};
    group = forGroup;
    model = forModel;
    asked = toneId;
    loading = true;
    open ("load_tone", toneId);
}

void Tone3000::open (const juce::String& prompt, const juce::String& toneId) {
    verifier = randomText (64);
    state = randomText (24);
    std::initializer_list<std::pair<const char*, juce::String>> common {
        { "client_id", CLIENT_ID }, { "redirect_uri", REDIRECT }, { "response_type", "code" }, { "code_challenge", challengeOf (verifier) },
        { "code_challenge_method", "S256" }, { "state", state }, { "prompt", prompt }, { "format", "nam" }, { "gears", "amp-cab" },
        { "locale", language == "en" ? "en" : "de" } };
    juce::String query = form (common);
    if (prompt == "load_tone") query << "&" << form ({ { "tone_id", toneId }, { "architecture", "2" } }); // without it only A1 (TONE3000's README)
    else query << "&" << form ({ { "preview", "true" } });
    if (window == nullptr) {
        window = std::make_unique<Window>();
        window->view.called = [this, w = std::weak_ptr<int> (life)] (const juce::URL& at) { if (w.lock()) callback (at); };
        window->closed = [this, w = std::weak_ptr<int> (life)] {
            if (! w.lock() || window == nullptr) return;
            window.reset();
            loads.clear(); // closed: the tones still waiting are not loaded
            loading = false;
            auto* o = new juce::DynamicObject();
            o->setProperty ("layer", layer);
            o->setProperty ("group", group);
            o->setProperty ("ok", false);
            o->setProperty ("reason", "canceled");
            finish (juce::var (o));
        };
        window->setVisible (true);
    } else window->toFront (true);
    // not inside the call that asked for it (a message of the page's own WebView): the window's WebView navigates on the next turn of the message loop
    juce::MessageManager::callAsync ([this, w = std::weak_ptr<int> (life), url = base() + "/api/v1/oauth/authorize?" + query] {
        if (w.lock() && window != nullptr) window->view.goToURL (url);
    });
}

void Tone3000::callback (const juce::URL& at) {
    if (window == nullptr) return;
    juce::StringPairArray params;
    for (int i = 0; i < at.getParameterNames().size(); ++i) params.set (at.getParameterNames()[i], at.getParameterValues()[i]);
    // a cancelled load names no tone: the one asked for (the page's card waits for it)
    const juce::String code = params["code"], toneId = params["tone_id"].isNotEmpty() ? params["tone_id"] : (loading ? asked : juce::String()),
                       verifierNow = verifier, forLayer = layer, forGroup = group, forModel = model;
    const bool fromState = params["state"] == state;
    // the manager's window stays: the next tone asked for, else the picker again (a new state and verifier); the amp window's ends here
    loading = false;
    if (keep && ! loads.empty()) {
        const auto next = loads.front();
        loads.pop_front();
        group = next.group;
        model = next.model;
        asked = next.toneId;
        loading = true;
        open ("load_tone", next.toneId);
    } else if (keep) {
        layer = {};
        group = pickGroup;
        model = {};
        open ("select_tone", {});
    } else window.reset();
    auto* out = new juce::DynamicObject();
    const juce::var result (out);
    out->setProperty ("layer", forLayer);
    out->setProperty ("group", forGroup);
    out->setProperty ("toneId", toneId);
    out->setProperty ("ok", false);
    if (! fromState) { out->setProperty ("reason", "state"); finish (result); return; }
    if (params["error"].isNotEmpty() || code.isEmpty()) { out->setProperty ("reason", "error"); finish (result); return; }
    if (params["canceled"] == "true" || params["tone_id"].isEmpty()) { out->setProperty ("reason", "canceled"); finish (result); return; }
    if (const auto id = known ? known (toneId) : juce::String(); id.isNotEmpty()) { // in the collection already: download nothing, choose it
        out->setProperty ("ok", true);
        out->setProperty ("existing", id);
        finish (result);
        return;
    }
    if (worker == nullptr) {
        worker = std::make_unique<Worker> (*this);
        worker->startThread();
    }
    worker->add ({ code, toneId, verifierNow, forLayer, forGroup, forModel, life });
}

void Tone3000::fetch (const Job& job) {
    auto* r = new juce::DynamicObject();
    const juce::var res (r);
    r->setProperty ("layer", job.layer);
    r->setProperty ("group", job.group);
    r->setProperty ("toneId", job.toneId);
    r->setProperty ("ok", false);
    const auto post = [this, w = job.life, res] { juce::MessageManager::callAsync ([this, w, res] { if (w.lock()) finish (res); }); }; // not `life`: it is the message thread's
    const auto fail = [&] (const char* reason) { r->setProperty ("reason", reason); post(); };
    int status = 0;
    const auto tokenText = request (juce::URL (base() + "/api/v1/oauth/token").withPOSTData (form ({
        { "grant_type", "authorization_code" }, { "code", job.code }, { "code_verifier", job.verifier }, { "redirect_uri", REDIRECT }, { "client_id", CLIENT_ID } })), {}, status, true);
    const auto token = juce::JSON::parse (tokenText)["access_token"].toString();
    if (status / 100 != 2 || token.isEmpty()) return fail ("network");
    const auto tone = juce::JSON::parse (request (juce::URL (base() + "/api/v1/tones/" + job.toneId), token, status));
    if (status / 100 != 2 || ! tone.isObject()) return fail ("network");
    auto chosen = pickModel (juce::JSON::parse (request (juce::URL (base() + "/api/v1/models?tone_id=" + job.toneId + "&architecture=2"), token, status)), job.model);
    if (chosen.isVoid()) chosen = pickModel (juce::JSON::parse (request (juce::URL (base() + "/api/v1/models?tone_id=" + job.toneId), token, status)), job.model);
    if (chosen.isVoid()) return fail ("noModel");
    const auto file = request (juce::URL (chosen["model_url"].toString()), token, status);
    if (status / 100 != 2 || file.isEmpty()) return fail ("network");
    // what the page shows of it and what nam.json keeps (addNam's origin: texts and numbers only)
    auto* origin = new juce::DynamicObject();
    origin->setProperty ("source", "tone3000");
    origin->setProperty ("toneId", job.toneId);
    origin->setProperty ("title", text (tone["title"]));
    origin->setProperty ("gear", text (tone["gear"]));
    const auto user = tone["user"];
    origin->setProperty ("creator", text (user["display_name"].isVoid() || user["display_name"].toString().isEmpty() ? user["username"] : user["display_name"]));
    origin->setProperty ("avatar", text (user["avatar_url"]));
    const auto images = tone["images"];
    origin->setProperty ("image", text (images.isArray() && images.size() > 0 ? images[0] : tone["image_url"]));
    origin->setProperty ("license", text (tone["license"]));
    // the page puts it into a link: only an https address of the answer, else TONE3000's own (a javascript: address would run in the page)
    origin->setProperty ("url", tone["url"].toString().startsWith ("https://") ? tone["url"].toString() : base() + "/tones/" + job.toneId);
    r->setProperty ("ok", true);
    r->setProperty ("text", file);
    r->setProperty ("name", tone["title"].toString().isNotEmpty() ? tone["title"].toString().substring (0, 200) : juce::String ("TONE3000 ") + job.toneId);
    r->setProperty ("origin", juce::var (origin));
    juce::Array<juce::var> tagNames; // the tone's tags ({ id, name }), for the first sound tags (Session::namTagsOf)
    if (const auto* tags = tone["tags"].getArray()) for (const auto& tag : *tags) if (tag["name"].isString()) tagNames.add (tag["name"]);
    r->setProperty ("tags", tagNames);
    post();
}

void Tone3000::refuse (const juce::String& forLayer, const juce::String& forGroup, const juce::String& toneId) {
    auto* o = new juce::DynamicObject();
    o->setProperty ("layer", forLayer);
    o->setProperty ("group", forGroup);
    o->setProperty ("toneId", toneId);
    o->setProperty ("ok", false);
    o->setProperty ("reason", "busy");
    finish (juce::var (o));
}

void Tone3000::finish (const juce::var& result) { done (result); }
