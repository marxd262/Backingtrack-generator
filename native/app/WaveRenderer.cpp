#include "WaveRenderer.h"

#include <btg/transport.h>

#include <algorithm>
#include <cmath>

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

WaveRenderer::WaveRenderer (btg::Engine::PackSource packs) : juce::Thread ("waveform"), source (std::move (packs)) {
    startThread (juce::Thread::Priority::low); // beside the player, never before it
}

WaveRenderer::~WaveRenderer() {
    signalThreadShouldExit();
    notify();
    stopThread (10000);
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
    {
        const juce::ScopedLock l (lock);
        pending = std::move (song);
        pendingAt = juce::Time::getMillisecondCounter();
    }
    ++asked;
    notify();
}

void WaveRenderer::focus (double beats) { focused = std::max (0.0, beats); }

int WaveRenderer::version() const {
    const juce::ScopedLock l (lock);
    return changes;
}

WaveRenderer::View WaveRenderer::view() const {
    const juce::ScopedLock l (lock);
    return { number, changes, seconds, juce::Base64::toBase64 (peaks.data(), peaks.size()).toStdString(), done };
}

void WaveRenderer::run() {
    btg::Engine engine;
    engine.setPackSource (source);
    engine.prepare (rate);
    constexpr int block = static_cast<int> (rate) / perSecond; // one peak per block
    std::vector<float> left (block), right (block);
    while (! threadShouldExit()) {
        // the newest song, once it has been quiet for quietMs
        Song song;
        int ask = 0;
        {
            const juce::ScopedLock l (lock);
            if (! pending) {
                const juce::ScopedUnlock u (lock);
                wait (-1);
                continue;
            }
            const auto quiet = static_cast<int> (juce::Time::getMillisecondCounter() - pendingAt);
            if (quiet < quietMs) {
                const juce::ScopedUnlock u (lock);
                wait (quietMs - quiet);
                continue;
            }
            song = std::move (*pending);
            pending.reset();
            ask = asked;
        }
        double bpm = 0.0;
        int count = 0;
        try {
            giveNams (engine, song.nams);
            engine.setTuning (song.tuning);
            engine.setTrack (song.track);
            engine.setSound (song.sound);
            mixInto (engine, song.state);
            bpm = engine.bpm();
            count = static_cast<int> (std::ceil (engine.lengthBeats() * 60.0 / bpm * perSecond));
        } catch (const std::exception&) { // a song the engine cannot build (it says so to the player): no waveform
            count = 0;
        }
        {
            const juce::ScopedLock l (lock);
            ++number;
            ++changes;
            seconds = static_cast<double> (count) / perSecond;
            peaks.assign (static_cast<size_t> (count), 255);
            done = count == 0;
        }
        btg::Transport transport;
        int at = -1, remaining = count;        // the peak the next block makes (-1: pick one); how many are still to render
        double lastFocus = focused;
        auto published = juce::Time::getMillisecondCounter();
        while (remaining > 0 && asked == ask && ! threadShouldExit()) {
            const double focus = focused;
            const auto indexOf = [&] (double beats) { return std::clamp (static_cast<int> (beats * 60.0 / bpm * perSecond), 0, count - 1); };
            // a new focus on a part not rendered yet: go there; at a rendered part or the song's end: the next part not rendered from the focus on
            const bool moved = std::abs (focus - lastFocus) > 1e-6 && peaks[static_cast<size_t> (indexOf (focus))] == 255;
            lastFocus = focus;
            if (moved || at < 0 || at >= count || peaks[static_cast<size_t> (at)] != 255) {
                const int from = indexOf (focus);
                at = -1;
                for (int k = 0; k < count && at < 0; ++k)
                    if (peaks[static_cast<size_t> ((from + k) % count)] == 255) at = (from + k) % count;
                transport.play (static_cast<double> (at) / perSecond * bpm / 60.0, bpm);
            }
            const auto position = transport.advance (block, rate);
            engine.render (left.data(), right.data(), position.frames, position);
            float loudest = 0.0f;
            for (int i = 0; i < position.frames; ++i) loudest = std::max ({ loudest, std::fabs (left[static_cast<size_t> (i)]), std::fabs (right[static_cast<size_t> (i)]) });
            const auto now = juce::Time::getMillisecondCounter();
            const juce::ScopedLock l (lock);
            peaks[static_cast<size_t> (at++)] = static_cast<juce::uint8> (std::lround (std::min (1.0f, loudest) * 254.0f));
            --remaining;
            if (now - published > 150 || remaining == 0) { // the page sees the progress four to six times a second
                published = now;
                ++changes;
                done = remaining == 0;
            }
        }
    }
}
