#include "AvExport.h"

#include "MediaWriter.h"
#include "SongSound.h"
#include "Storage.h"

#include <btg/generator.h>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {

struct NoStorage final : btg::Storage {
    std::optional<std::string> read (const std::string&) override { return std::nullopt; }
    bool write (const std::string&, const std::string&) override { return false; }
};

juce::var parsed (const std::string& json) { return juce::JSON::parse (juce::String::fromUTF8 (json.data(), static_cast<int> (json.size()))); }

// the video's fixed bit rate: what the dialog's estimate assumes (export-dialog.js), half again at 60 pictures a second
int videoBitrate (int height, int fps) {
    const int base = height >= 2160 ? 20'000'000 : height >= 1440 ? 10'000'000 : height >= 1080 ? 6'000'000 : 3'000'000;
    return fps > 30 ? base * 3 / 2 : base;
}

// Work on a thread of its own, beside the player, never before it
class Beside final : private juce::Thread {
public:
    explicit Beside (std::function<juce::String()> f) : juce::Thread ("export"), work (std::move (f)) { startThread (Priority::low); }
    ~Beside() override { result(); }
    juce::String result() { // when it is over; empty: done, else the failure
        waitForThreadToExit (-1);
        return failure;
    }

private:
    void run() override {
        try {
            failure = work();
        } catch (const std::exception& e) {
            failure = e.what();
        }
    }
    std::function<juce::String()> work;
    juce::String failure;
};

} // namespace

btg::Storage& AvExport::noStorage() {
    static NoStorage none;
    return none;
}

AvExport::AvExport (btg::Engine::PackSource source, Job j) : juce::Thread ("export"), packs (std::move (source)), job (std::move (j)) {
    startThread (juce::Thread::Priority::low); // beside the player, never before it
}

AvExport::~AvExport() {
    signalThreadShouldExit();
    stopThread (30000);
}

void AvExport::cancel() { signalThreadShouldExit(); }

AvExport::Status AvExport::status() const {
    const juce::ScopedLock l (lock);
    return state;
}

void AvExport::report (const juce::String& phase, float progress) {
    const juce::ScopedLock l (lock);
    if (phase == state.phase && std::abs (progress - state.progress) < 0.002f) return; // the page needs no more than a step of 0.2 %
    state.phase = phase;
    state.progress = progress;
    ++state.version;
}

void AvExport::run() {
    juce::String result;
    try {
        result = exportSong();
    } catch (const std::exception& e) { // a voice that cannot be built (out of memory) or a pack that throws
        result = e.what();
    }
    const juce::ScopedLock l (lock);
    state.phase = result.isEmpty() ? "saved" : result == "cancelled" ? "cancelled" : "failed";
    if (state.phase == "failed") state.error = result;
    state.progress = 1.0f;
    state.over = true;
    ++state.version;
}

juce::String AvExport::exportSong() {
    report ("audio", 0.0f);
    const auto& s = job.settings;
    const juce::TemporaryFile beside (job.file); // <name>_temp<hex>.mp4 in the same folder; its destructor removes what is left of it
    const juce::TemporaryFile soundAlone (job.file); // an MP4's
    juce::String error;
    // the sound goes to its encoder while it is made
    auto writer = MediaWriter::open (s.video ? soundAlone.getFile() : beside.getFile(), MediaWriter::Audio { rate, s.video ? 192 : s.audioKbps, s.video }, std::nullopt, error);
    if (writer == nullptr) return error;
    auto sound = std::make_unique<SongSound> (packs, job.song, rate, SongSound::tailSeconds (job.song.tuning));

    // the song once and its tail, as 16-bit stereo, with the loudest sample of each of the waveform's columns
    const double bpm = sound->bpm(), length = sound->lengthBeats();
    const auto total = sound->frames();
    const auto fadeFrames = static_cast<juce::int64> (0.2 * rate); // the tail's last 0.2 s fade out, so the file never ends on a click

    // An MP4's pictures show the waveform of the whole sound, so they wait for it; all else they need is made beside it.
    Scene scene;
    struct Part {
        Part (const juce::File& target, std::function<juce::String (const juce::File&)> write) : file (target), work ([this, w = std::move (write)] { return w (file.getFile()); }) {}
        juce::TemporaryFile file;
        Beside work;
    };
    std::vector<std::unique_ptr<Part>> parts;
    std::unique_ptr<Beside> preparing;
    const struct Release { // whoever waits for the scene when the export ends early
        juce::WaitableEvent& ready;
        ~Release() { ready.signal(); }
    } release { scene.ready };
    // Two encoders side by side do more than one, even on one graphics card: each writes half of the pictures, the second from a key picture on. Not at a
    // fixed rate, which one encoder spreads over the song.
    const double seconds = static_cast<double> (total) / rate;
    const size_t count = static_cast<size_t> (std::ceil (seconds * s.fps));
    const size_t keys = static_cast<size_t> (s.fps) * MediaWriter::keySeconds, half = s.byQuality ? count / 2 / keys * keys : 0;
    const auto start = [&] (const std::vector<size_t>& cuts) {
        parts.clear();
        painted = 0;
        for (size_t i = 0; i + 1 < cuts.size(); ++i)
            parts.push_back (std::make_unique<Part> (job.file, [&, first = cuts[i], last = cuts[i + 1]] (const juce::File& file) { return pictures (scene, first, last, file); }));
    };
    if (s.video) {
        preparing = std::make_unique<Beside> ([&, count, seconds] { // these two are gone before it
            prepare (scene, count, seconds, bpm, length);
            return juce::String();
        });
        start (half > 0 ? std::vector<size_t> { 0, half, count } : std::vector<size_t> { 0, count });
    }

    std::vector<juce::int16> pcm;
    std::vector<float> peaks (ExportFrame::columns, 0.0f);
    std::vector<float> left (SongSound::block), right (SongSound::block);
    for (juce::int64 at = 0; at < total;) {
        if (threadShouldExit()) return "cancelled";
        for (int i = 0, n = sound->read (left.data(), right.data()); i < n; ++i, ++at) {
            const float gain = at >= total - fadeFrames ? static_cast<float> (total - at) / static_cast<float> (fadeFrames) : 1.0f;
            const float l = std::clamp (left[static_cast<size_t> (i)] * gain, -1.0f, 1.0f), r = std::clamp (right[static_cast<size_t> (i)] * gain, -1.0f, 1.0f);
            pcm.push_back (static_cast<juce::int16> (std::lround (l * 32767.0f)));
            pcm.push_back (static_cast<juce::int16> (std::lround (r * 32767.0f)));
            auto& peak = peaks[static_cast<size_t> (at * ExportFrame::columns / total)];
            peak = std::max ({ peak, std::fabs (l), std::fabs (r) });
        }
        if (at == total || pcm.size() >= rate) {
            if (! writer->audio (pcm.data(), static_cast<int> (pcm.size() / 2))) return writer->error();
            pcm.clear();
        }
        report ("audio", static_cast<float> (at) / static_cast<float> (total));
    }
    sound.reset(); // its engines hold hundreds of megabytes
    if (! s.video) report ("encode", 0.0f);
    if (! writer->finish()) return writer->error();
    writer.reset(); // the sink writer lets go of the file

    if (s.video) {
        report ("video", 0.0f);
        if (const auto failure = preparing->result(); failure.isNotEmpty()) return failure;
        scene.frame->setPeaks (peaks);
        scene.whole = true;
        scene.ready.signal();
        const auto finish = [&] {
            std::vector<juce::File> files;
            juce::String failure;
            for (const auto& part : parts) {
                files.push_back (part->file.getFile());
                if (const auto why = part->work.result(); why.isNotEmpty()) failure = why;
            }
            if (failure.isEmpty() && ! MediaWriter::join (files, soundAlone.getFile(), beside.getFile(), error)) failure = error;
            return failure;
        };
        auto failure = finish();
        if (failure.isNotEmpty() && parts.size() > 1 && ! threadShouldExit()) { // where a second encoder does not work, one does it all
            start ({ 0, count });
            failure = finish();
        }
        if (failure.isNotEmpty()) return failure;
    }
    if (threadShouldExit()) return "cancelled";
    if (const auto moved = FileStorage::replaceFile (beside.getFile(), job.file); moved.failed()) return moved.getErrorMessage().trim();
    return {};
}

void AvExport::prepare (Scene& scene, size_t count, double seconds, double bpm, double length) {
    auto& song = job.frame;
    // the beat each bar of the loop starts on, and the loop's end
    song.barStarts = { 0.0 };
    for (const int beatsOfBar : btg::songOf (job.song.track)->barBeats) song.barStarts.push_back (song.barStarts.back() + beatsOfBar);
    song.bpm = bpm;
    song.seconds = seconds;
    auto& moments = scene.moments;
    moments.resize (count);
    double changedAt = -1.0;
    for (size_t i = 0; i < moments.size(); ++i) {
        auto& moment = moments[i];
        moment.seconds = static_cast<double> (i) / job.settings.fps;
        moment.beats = std::min (moment.seconds * bpm / 60.0, length - 1e-6); // the tail stands at the song's end
        const auto* shown = i > 0 ? &moments[i - 1] : nullptr;
        // position() changes on whole beats only (it rounds them by 1e-6), so most pictures show what the one before did
        const bool same = shown != nullptr && (moment.beats == shown->beats || moment.beats < std::floor (shown->beats) + 1 - 1e-5);
        moment.now = same ? shown->now : parsed (job.session->position (moment.beats));
        if (shown != nullptr) moment.before = shown->before;
        if (shown != nullptr && moment.now["name"] != shown->now["name"]) { // a change of chord: the one before fades out
            changedAt = moment.seconds;
            moment.before = shown->now;
        }
        moment.sinceChange = changedAt >= 0 ? moment.seconds - changedAt : 1.0;
    }
    scene.frame = std::make_unique<ExportFrame> (job.settings.height * 16 / 9, job.settings.height, song, ExportFrame::loadFonts (job.fonts), moments.front().now);
}

juce::String AvExport::pictures (Scene& scene, size_t first, size_t last, const juce::File& file) {
    const auto& s = job.settings;
    const int width = s.height * 16 / 9;
    juce::String error;
    const auto writer = MediaWriter::open (file, std::nullopt, MediaWriter::Video { width, s.height, s.fps, videoBitrate (s.height, s.fps), s.byQuality ? quality : 0 }, error);
    if (writer == nullptr) return error;
    auto canvas = ExportFrame::canvasOf (width, s.height);
    PictureStrip strip (width, s.height);
    scene.ready.wait (-1);
    if (! scene.whole) return "cancelled";
    const auto& moments = scene.moments;
    bool ok = true;
    const auto handOut = [&] {
        strip.handOut ([&] (const juce::uint8* pixels, int lineStride, juce::Rectangle<int> place) { writer->change (pixels, lineStride, place); },
                       [&] {
                           ok = writer->picture();
                           report ("video", static_cast<float> (++painted) / static_cast<float> (moments.size()));
                           return ok && ! threadShouldExit();
                       });
        return ok && ! threadShouldExit();
    };
    for (size_t i = first; i < last; ++i) {
        const auto changed = scene.frame->paint (canvas, moments[i], i > first ? &moments[i - 1] : nullptr);
        if (! strip.add (canvas, changed) && ! (handOut() && strip.add (canvas, changed))) return threadShouldExit() ? "cancelled" : writer->error();
    }
    if (! handOut() || ! writer->finish()) return threadShouldExit() ? "cancelled" : writer->error();
    return {};
}
