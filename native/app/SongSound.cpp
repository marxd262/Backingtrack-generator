#include "SongSound.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <condition_variable>
#include <future>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace {

void load (btg::Engine& engine, const btg::Engine::PackSource& packs, const WaveRenderer::Song& song, double rate) {
    engine.setPackSource (packs);
    engine.prepare (rate);
    engine.setSong (song.track, song.sound, song.tuning, song.nams);
    const auto status = engine.voiceStatus();
    const auto voices = juce::JSON::parse (juce::String::fromUTF8 (status.data(), static_cast<int> (status.size())));
    if (const auto* states = voices.getDynamicObject())
        for (const auto& [layer, state] : states->getProperties())
            if (state.toString().startsWith ("error: ")) throw std::runtime_error ((layer.toString() + ": " + state.toString().fromFirstOccurrenceOf ("error: ", false, false)).toStdString());
}

} // namespace

// Stereo from one thread to another, in order; a piece is handed over when it is full, and the writer waits when the reader is `pieces` behind
struct SongSound::Pipe {
    explicit Pipe (int blocks = 0) : pieces (static_cast<size_t> (8 + blocks * block / length)) {} // how far the writer may be ahead: these blocks and 0.7 s
    void put (const float* left, const float* right, int frames) {
        for (int done = 0; done < frames;) {
            if (writing == 0) wait ([this] { return filled < pieces.size(); });
            auto& piece = pieces[last];
            const int n = std::min (frames - done, length - writing);
            std::copy (left + done, left + done + n, piece.side[0] + writing);
            std::copy (right + done, right + done + n, piece.side[1] + writing);
            done += n;
            writing += n;
            if (writing == length) flush();
        }
    }
    void flush() { // also after the last frame
        if (writing == 0) return;
        pieces[last].frames = std::exchange (writing, 0);
        last = (last + 1) % pieces.size();
        step (1);
    }
    void take (float* left, float* right, int frames) {
        for (int done = 0; done < frames;) {
            if (reading == 0) wait ([this] { return filled > 0; });
            const auto& piece = pieces[first];
            const int n = std::min (frames - done, piece.frames - reading);
            std::copy (piece.side[0] + reading, piece.side[0] + reading + n, left + done);
            std::copy (piece.side[1] + reading, piece.side[1] + reading + n, right + done);
            done += n;
            reading += n;
            if (reading < piece.frames) continue;
            reading = 0;
            first = (first + 1) % pieces.size();
            step (-1);
        }
    }
    void close (const std::string& why) { // whoever waits here, now or later, throws it
        {
            const std::lock_guard hold (lock);
            if (closed.empty()) closed = why;
        }
        moved.notify_all();
    }

private:
    template <typename Ready> void wait (Ready ready) {
        std::unique_lock hold (lock);
        moved.wait (hold, [&] { return ready() || ! closed.empty(); });
        if (! closed.empty()) throw std::runtime_error (closed);
    }
    void step (int by) {
        {
            const std::lock_guard hold (lock);
            filled += static_cast<size_t> (by);
        }
        moved.notify_all();
    }
    static constexpr int length = 4096;
    struct Piece { int frames; float side[2][length]; };
    std::vector<Piece> pieces;
    size_t first = 0, last = 0;   // the reader's and the writer's piece, and how far each has come in it
    int reading = 0, writing = 0;
    std::mutex lock;              // of what follows
    std::condition_variable moved;
    size_t filled = 0;
    std::string closed;
};

// The network of a layer's amp played by several engines in turn, a stretch of the song each. It forgets what it heard long ago (btg::Engine::networkMemory),
// so each begins to listen a little ahead of its stretch.
struct SongSound::Networks {
    static constexpr int stretch = 4 * 48000 / block; // blocks, about 4 s: the listening ahead adds about 4 %
    Networks (int count, int memory) : ahead ((memory + block - 1) / block + 1) { // one more: the song's last block may be a short one
        for (int n = 0; n < count; ++n) {
            in.push_back (std::make_unique<Pipe> (stretch + ahead));
            out.push_back (std::make_unique<Pipe> (stretch));
        }
    }
    bool plays (int n, int index) const { return index / stretch % static_cast<int> (in.size()) == n; }
    bool hears (int n, int index) const { return plays (n, index) || plays (n, index + ahead); }
    // the layer's notes of a block, for whoever hears it
    void put (int index, const float* left, const float* right, int frames) {
        for (int n = 0; n < static_cast<int> (in.size()); ++n) if (hears (n, index)) in[static_cast<size_t> (n)]->put (left, right, frames);
    }
    void end (int index, bool last) { // of a block's notes: what a network needs for its stretch goes to it at once
        for (int n = 0; n < static_cast<int> (in.size()); ++n) if (hears (n, index) && (last || ! hears (n, index + 1))) in[static_cast<size_t> (n)]->flush();
    }
    Pipe& player (int index) const { return *out[static_cast<size_t> (index / stretch) % out.size()]; }
    int ahead;
    Pipes in, out; // by network
};

// A thread with a share of the song's work
struct SongSound::Worker final : juce::Thread {
    Worker (SongSound& o, std::function<void()> f) : juce::Thread ("export sound"), owner (o), work (std::move (f)) { startThread (Priority::low); } // beside the player, never before it
    ~Worker() override {
        owner.close ("cancelled"); // it may wait at a pipe
        stopThread (30000);
    }
    void run() override {
        try {
            work();
        } catch (const std::exception& e) {
            owner.close (e.what());
        }
    }
    SongSound& owner;
    std::function<void()> work;
};

void SongSound::close (const std::string& why) {
    const auto all = [&] (const Pipes& pipes) { for (const auto& pipe : pipes) if (pipe != nullptr) pipe->close (why); };
    all (notes);
    all (finished);
    all (sends);
    all (returns);
    for (const auto& layer : networks)
        if (layer != nullptr) {
            all (layer->in);
            all (layer->out);
        }
}

void SongSound::Clock::start (const btg::Engine& of, double sampleRate, double tailSeconds) {
    if (of.bpm() <= 0.0 || of.lengthBeats() <= 0.0) throw std::runtime_error ("the song has no length");
    rate = sampleRate;
    // one frame short of the end: where a block reaches it, the engine starts the next lap's first beat
    songFrames = static_cast<juce::int64> (std::floor (of.lengthBeats() * 60.0 / of.bpm() * rate)) - 1;
    total = songFrames + static_cast<juce::int64> (tailSeconds * rate);
    transport.play (0.0, of.bpm());
}

bool SongSound::Clock::next() {
    if (at >= total) return false;
    const int want = static_cast<int> (std::min<juce::int64> (block, (at < songFrames ? songFrames : total) - at));
    // after the last bar the clock stands where it ended, as in core/tools/render.cpp: the tones ring out and nothing of the next lap starts
    now = at < songFrames ? transport.advance (want, rate) : btg::Transport::Block { true, now.beats + now.frames * now.beatsPerFrame, 0.0, want, now.starts };
    at += now.frames;
    ++index;
    return true;
}

double SongSound::tailSeconds (const std::string& tuning) {
    return juce::jmax (2.0, static_cast<double> (juce::JSON::parse (juce::String::fromUTF8 (tuning.c_str()))["mix/hall"]["seconds"]));
}

SongSound::SongSound (const btg::Engine::PackSource& packs, const WaveRenderer::Song& song, double rate, double tailSeconds) {
    using E = btg::Engine;
    const auto track = juce::JSON::parse (juce::String::fromUTF8 (song.state.data(), static_cast<int> (song.state.size())))["track"];
    constexpr unsigned all = (1u << E::layerCount) - 1;
    unsigned apart = 0, synths = 0; // the layers with a thread of their own, those of them a Model D plays
    for (const auto& [layer, name] : { std::pair { E::bass, "bass" }, std::pair { E::chords, "chords" }, std::pair { E::pad, "pad" }, std::pair { E::lead, "lead" } })
        if (static_cast<bool> (track["layers"][name])) {
            apart |= 1u << layer;
            if (track["voices"][name]["id"] == "modeld") synths |= 1u << layer;
        }
    // An engine for the song, with where it is in it
    struct Share {
        E engine;
        Clock blocks;
    };
    const auto sharing = [=, this] (unsigned tones, unsigned effects, std::function<void (int, E::Layer, float*, float*, int)> out) {
        auto own = std::make_shared<Share>();
        own->engine.setShare (tones, effects, [this] (E::Layer l, float* left, float* right, int n) { notes[l]->take (left, right, n); },
                              [at = &own->blocks, out = std::move (out)] (E::Layer l, float* left, float* right, int n) { out (at->index, l, left, right, n); });
        load (own->engine, packs, song, rate);
        own->blocks.start (own->engine, rate, tailSeconds);
        return own;
    };
    // the layers' engines first: they know the networks of their amps
    std::array<std::future<std::shared_ptr<Share>>, E::layerCount> building;
    for (unsigned l = 0; l < E::layerCount; ++l)
        if ((apart >> l & 1u) != 0)
            building[l] = std::async (std::launch::async, sharing, synths & 1u << l, 1u << l, [this] (int, E::Layer layer, float* left, float* right, int n) { finished[layer]->put (left, right, n); });
    engine.setShare (0, 0, nullptr, nullptr);
    engine.setBuses (nullptr, [this] (E::Bus bus, float* left, float* right, int n) { (bus == E::Bus::dry ? sends : returns)[static_cast<size_t> (bus)]->take (left, right, n); });
    load (engine, packs, song, rate);
    WaveRenderer::mixInto (engine, song.state);
    clock.start (engine, rate, tailSeconds);

    const int players = std::min (4, juce::SystemStats::getNumPhysicalCpus() / 2); // for each network; one would gain nothing
    std::array<std::shared_ptr<Share>, E::layerCount> layers;
    for (unsigned l = 0; l < E::layerCount; ++l) {
        const bool synth = (synths >> l & 1u) != 0; // its notes stay on its thread
        if (building[l].valid()) layers[l] = building[l].get();
        const int memory = layers[l] != nullptr && ! synth && players > 1 ? layers[l]->engine.networkMemory (static_cast<E::Layer> (l)) : 0;
        networks.push_back (memory > 0 && memory < Networks::stretch * block / 2 ? std::make_unique<Networks> (players, memory) : nullptr);
        finished.push_back (layers[l] != nullptr ? std::make_unique<Pipe>() : nullptr);
    }
    // the notes of every layer as far ahead as the networks need theirs to play side by side: one thread plays them all
    const bool wide = std::any_of (networks.begin(), networks.end(), [] (const auto& of) { return of != nullptr; });
    for (unsigned l = 0; l < E::layerCount; ++l) notes.push_back ((synths >> l & 1u) != 0 ? nullptr : std::make_unique<Pipe> (wide ? players * Networks::stretch : 0));

    for (int bus = 0; bus < 3; ++bus) {
        sends.push_back (std::make_unique<Pipe>());
        returns.push_back (std::make_unique<Pipe>());
    }

    const auto start = [&] (std::function<void()> work) { workers.push_back (std::make_unique<Worker> (*this, std::move (work))); };
    start ([=, this] {
        const auto own = sharing (all & ~synths, 0, [this] (int index, E::Layer l, float* left, float* right, int n) {
            notes[l]->put (left, right, n);
            if (networks[l] != nullptr) networks[l]->put (index, left, right, n);
        });
        float none[2][block];
        while (own->blocks.next()) {
            own->engine.render (none[0], none[1], own->blocks.now.frames, own->blocks.now);
            for (const auto& layer : networks) if (layer != nullptr) layer->end (own->blocks.index, own->blocks.at == own->blocks.total);
        }
        for (const auto& pipe : notes) if (pipe != nullptr) pipe->flush();
    });
    start ([=, this] {
        Share own;
        own.engine.setShare (0, all & ~apart, [this] (E::Layer l, float* left, float* right, int n) { (finished[l] != nullptr ? finished : notes)[l]->take (left, right, n); }, nullptr);
        own.engine.setBuses ([this] (E::Bus bus, float* left, float* right, int n) { sends[static_cast<size_t> (bus)]->put (left, right, n); }, nullptr);
        load (own.engine, packs, song, rate);
        WaveRenderer::mixInto (own.engine, song.state);
        own.blocks.start (own.engine, rate, tailSeconds);
        float none[2][block];
        while (own.blocks.next()) own.engine.render (none[0], none[1], own.blocks.now.frames, own.blocks.now);
        for (const auto& pipe : sends) pipe->flush();
    });
    for (const auto bus : { E::Bus::reverb, E::Bus::room })
        start ([this, bus] {
            auto &in = *sends[static_cast<size_t> (bus)], &out = *returns[static_cast<size_t> (bus)];
            float dry[2][block], wet[2][block];
            for (auto left = clock.total; left > 0;) {
                const int n = static_cast<int> (std::min<juce::int64> (block, left));
                in.take (dry[0], dry[1], n);
                engine.resound (bus, dry[0], dry[1], wet[0], wet[1], n);
                out.put (wet[0], wet[1], n);
                left -= n;
            }
            out.flush();
        });
    for (unsigned l = 0; l < E::layerCount; ++l) {
        if (layers[l] == nullptr) continue;
        if (auto* const apartFrom = networks[l].get()) {
            layers[l]->engine.setNetwork ([apartFrom, at = &layers[l]->blocks] (E::Layer, float* left, float* right, int n) { apartFrom->player (at->index).take (left, right, n); });
            for (int n = 0; n < players; ++n)
                start ([=, this] {
                    const auto own = sharing (0, 1u << l, nullptr);
                    auto &in = *apartFrom->in[static_cast<size_t> (n)], &out = *apartFrom->out[static_cast<size_t> (n)];
                    float heard[2][block], played[2][block];
                    while (own->blocks.next()) {
                        const int index = own->blocks.index, frames = own->blocks.now.frames;
                        if (! apartFrom->hears (n, index)) continue;
                        in.take (heard[0], heard[1], frames);
                        own->engine.network (static_cast<E::Layer> (l), heard[0], heard[1], played[0], played[1], frames);
                        if (! apartFrom->plays (n, index)) continue;
                        out.put (played[0], played[1], frames);
                        if (! apartFrom->plays (n, index + 1)) out.flush();
                    }
                    out.flush();
                });
        }
        start ([this, l, own = layers[l]] {
            float none[2][block];
            while (own->blocks.next()) own->engine.render (none[0], none[1], own->blocks.now.frames, own->blocks.now);
            finished[l]->flush();
        });
    }
}

SongSound::~SongSound() = default;

int SongSound::read (float* left, float* right) {
    if (! clock.next()) return 0;
    engine.render (left, right, clock.now.frames, clock.now);
    return clock.now.frames;
}
