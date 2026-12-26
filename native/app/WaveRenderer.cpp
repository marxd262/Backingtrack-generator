#include "WaveRenderer.h"

#include <btg/generator.h>
#include <btg/transport.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
const char* const layerIds[] = { "drums", "bass", "chords", "pad", "lead", "percussion" }; // order of btg::Engine::Layer
} // namespace

void WaveRenderer::mixInto (btg::Engine& engine, const std::string& stateJson) {
    const juce::var state = juce::JSON::parse (juce::String::fromUTF8 (stateJson.data(), static_cast<int> (stateJson.size())));
    const auto& levels = state["mix"];
    engine.setMaster (juce::jlimit (0.0f, 1.0f, static_cast<float> (levels["master"])));
    for (int l = 0; l < btg::Engine::layerCount; ++l) {
        const auto layer = static_cast<btg::Engine::Layer> (l);
        const juce::Identifier id (layerIds[l]);
        engine.setLevel (layer, static_cast<float> (levels[id]));
        engine.setPan (layer, static_cast<float> (state["pan"][id]));
        engine.setMuted (layer, ! static_cast<bool> (state["track"]["layers"][id]));
    }
}

struct WaveRenderer::Worker final : juce::Thread {
    explicit Worker (WaveRenderer& o) : juce::Thread ("waveform"), owner (o) {}
    void run() override { const juce::ScopedNoDenormals fast; owner.work (*this); }
    WaveRenderer& owner;
};

WaveRenderer::WaveRenderer (btg::Engine::PackSource packs) : source (std::move (packs)) {
    const int threads = juce::jlimit (1, 12, juce::SystemStats::getNumCpus() * 3 / 4);
    for (int i = 0; i < threads; ++i) workers.push_back (std::make_unique<Worker> (*this));
    for (auto& w : workers) w->startThread (juce::Thread::Priority::low); // beside the player, never before it
}

WaveRenderer::~WaveRenderer() {
    for (auto& w : workers) w->signalThreadShouldExit();
    for (auto& w : workers) w->notify();
    for (auto& w : workers) w->stopThread (10000);
}

void WaveRenderer::giveNams (btg::Engine& engine, const std::vector<std::pair<uint64_t, std::string>>& nams) {
    // the new models first (the setup they publish still has the old tuning, whose model is still there), then the old ones are forgotten: the
    // setTuning after this plays the new one, without the preset between them; one the collection no longer has: the preset plays from that setTuning
    std::vector<uint64_t> ids;
    for (const auto& [id, text] : nams) {
        engine.setNamModel (id, text); // one it has already costs nothing; one it cannot play leaves the preset
        ids.push_back (id);
    }
    engine.keepNamModels (ids);
}

void WaveRenderer::render (Song song) {
    auto job = std::make_shared<Job>();
    job->song = std::move (song);
    try {
        const auto built = btg::songOf (job->song.track);
        double beats = 0.0;
        for (const int n : built->barBeats) beats += n;
        job->bpm = built->bpm;
        job->count = static_cast<int> (std::ceil (beats * 60.0 / built->bpm * perSecond));
    } catch (const std::exception&) {} // a song the engine cannot build (it says so to the player): no waveform
    {
        const juce::ScopedLock l (lock);
        pending = std::move (job);
        pendingAt = juce::Time::getMillisecondCounter();
    }
    for (auto& w : workers) w->notify();
}

void WaveRenderer::halt() {
    const juce::ScopedLock l (lock);
    current = nullptr;
    pending = nullptr;
    open.clear();
}

void WaveRenderer::focus (double beats) { focused = std::max (0.0, beats); }

int WaveRenderer::version() const {
    const juce::ScopedLock l (lock);
    return changes;
}

WaveRenderer::View WaveRenderer::view() const {
    const juce::ScopedLock l (lock);
    return { number, changes, static_cast<double> (peaks.size()) / perSecond, juce::Base64::toBase64 (peaks.data(), peaks.size()).toStdString(), remaining == 0 };
}

void WaveRenderer::begin() {
    current = std::exchange (pending, nullptr);
    ++number;
    ++changes;
    published = juce::Time::getMillisecondCounter();
    const int count = remaining = current->count;
    peaks.assign (static_cast<size_t> (count), 255);
    open.clear();
    if (count == 0) return;
    // a stretch per thread, but none so short that its lead weighs, nor so long that few threads leave the focus waiting
    const int threads = static_cast<int> (workers.size()), length = juce::jlimit (5 * perSecond, 40 * perSecond, (count + threads - 1) / threads);
    const int from = std::clamp (static_cast<int> (focused * 60.0 / current->bpm * perSecond), 0, count - 1);
    for (int at = from; at < count; at += length) open.push_back ({ at, std::min (count, at + length) });
    for (int at = 0; at < from; at += length) open.push_back ({ at, std::min (from, at + length) });
}

void WaveRenderer::work (Worker& me) {
    std::unique_ptr<btg::Engine> engine; // built with the first song: the app's start does not wait for it
    std::shared_ptr<const Job> mine;     // the song it has
    constexpr int block = static_cast<int> (rate) / perSecond; // one peak per block
    const int quiet = &me == workers.front().get() ? quietMs : quietMs + handMs;
    std::vector<float> left (block), right (block);
    while (! me.threadShouldExit()) {
        std::shared_ptr<const Job> job;
        Stretch stretch {};
        int sleep = 0; // ms, -1: until there is something new
        {
            const juce::ScopedLock l (lock);
            sleep = pending == nullptr && open.empty() ? -1 : std::max (0, quiet - static_cast<int> (juce::Time::getMillisecondCounter() - pendingAt));
            if (sleep == 0 && pending != nullptr) {
                begin();
                for (auto& w : workers) if (w.get() != &me) w->notify();
            }
            if (sleep == 0 && ! open.empty()) {
                // the first one that is not over at the focus, else the first there is
                const int focus = static_cast<int> (focused * 60.0 / current->bpm * perSecond);
                auto next = std::find_if (open.begin(), open.end(), [focus] (const Stretch& s) { return s.to > focus; });
                if (next == open.end()) next = open.begin();
                stretch = *next;
                open.erase (next);
                job = current;
            }
        }
        if (job == nullptr) {
            if (sleep > 0) me.wait (sleep);
            else if (sleep < 0 && ! me.wait (engine != nullptr ? keepMs : -1)) { // nothing new for a while: a dozen engines hold hundreds of megabytes
                engine.reset();
                mine.reset();
            }
            continue;
        }
        try {
            if (engine == nullptr) {
                engine = std::make_unique<btg::Engine>();
                engine->setPackSource (source);
                engine->setDraft (true);
                engine->prepare (rate);
            }
            if (mine != job) {
                engine->setSong (job->song.track, job->song.sound, job->song.tuning, job->song.nams);
                mixInto (*engine, job->song.state);
                mine = job;
            }
        } catch (const std::exception&) { // out of memory: this stretch stays empty
            mine = nullptr;
        }
        btg::Transport transport;
        const int start = std::max (0, stretch.from - static_cast<int> (leadSeconds * perSecond));
        transport.play (static_cast<double> (start) / perSecond * job->bpm / 60.0, job->bpm);
        std::vector<juce::uint8> made;
        for (int at = start, given = stretch.from; at < stretch.to && ! me.threadShouldExit(); ++at) {
            float loudest = 0.0f;
            if (mine != nullptr) {
                const auto position = transport.advance (block, rate);
                engine->render (left.data(), right.data(), position.frames, position);
                for (int i = 0; i < position.frames; ++i) loudest = std::max ({ loudest, std::fabs (left[static_cast<size_t> (i)]), std::fabs (right[static_cast<size_t> (i)]) });
            }
            if (at >= stretch.from) made.push_back (static_cast<juce::uint8> (std::lround (std::min (1.0f, loudest) * 254.0f)));
            if (at % 20 != 19 && at + 1 < stretch.to) continue; // five times per second of the song: hand over, and look for a newer one
            const juce::ScopedLock l (lock);
            if (job != current || pending != nullptr) break;
            std::copy (made.begin(), made.end(), peaks.begin() + given);
            given += static_cast<int> (made.size());
            remaining -= static_cast<int> (made.size());
            made.clear();
            const auto now = juce::Time::getMillisecondCounter();
            if (now - published > 150 || remaining == 0) { // the page sees the progress about six times a second
                published = now;
                ++changes;
            }
        }
    }
}
