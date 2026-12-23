#include "AvExport.h"

#include "MediaWriter.h"
#include "Storage.h"

#include <btg/transport.h>

#include <algorithm>
#include <cmath>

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
    btg::Engine engine;
    engine.setPackSource (packs);
    engine.prepare (rate);
    WaveRenderer::giveNams (engine, job.song.nams);
    engine.setTuning (job.song.tuning);
    engine.setTrack (job.song.track);
    engine.setSound (job.song.sound);
    WaveRenderer::mixInto (engine, job.song.state);
    const auto voices = parsed (engine.voiceStatus());
    if (const auto* layers = voices.getDynamicObject())
        for (const auto& [layer, status] : layers->getProperties())
            if (status.toString().startsWith ("error: ")) return layer.toString() + ": " + status.toString().fromFirstOccurrenceOf ("error: ", false, false);

    // the song once and its tail, as 16-bit stereo, with the loudest sample of each of the waveform's columns
    const double bpm = engine.bpm(), length = engine.lengthBeats();
    if (bpm <= 0.0 || length <= 0.0) return "the song has no length";
    // one frame short of the end: where a block reaches it, the engine starts the next lap's first beat
    const auto songFrames = static_cast<juce::int64> (std::floor (length * 60.0 / bpm * rate)) - 1;
    const auto total = songFrames + static_cast<juce::int64> (tailSeconds * rate);
    const auto fadeFrames = static_cast<juce::int64> (0.2 * rate); // the tail's last 0.2 s fade out, so the file never ends on a click
    std::vector<juce::int16> pcm (static_cast<size_t> (total) * 2);
    std::vector<float> peaks (ExportFrame::columns, 0.0f);
    btg::Transport transport;
    transport.play (0.0, bpm);
    constexpr int block = 512;
    std::vector<float> left (block), right (block);
    btg::Transport::Block position;
    for (juce::int64 at = 0; at < total;) {
        if (threadShouldExit()) return "cancelled";
        const int want = static_cast<int> (std::min<juce::int64> (block, (at < songFrames ? songFrames : total) - at));
        // after the last bar the clock stands where it ended, as in core/tools/render.cpp: the tones ring out and nothing of the next lap starts
        position = at < songFrames ? transport.advance (want, rate)
                                   : btg::Transport::Block { true, position.beats + position.frames * position.beatsPerFrame, 0.0, want, position.starts };
        engine.render (left.data(), right.data(), position.frames, position);
        for (int i = 0; i < position.frames; ++i, ++at) {
            const float gain = at >= total - fadeFrames ? static_cast<float> (total - at) / static_cast<float> (fadeFrames) : 1.0f;
            const float l = std::clamp (left[static_cast<size_t> (i)] * gain, -1.0f, 1.0f), r = std::clamp (right[static_cast<size_t> (i)] * gain, -1.0f, 1.0f);
            pcm[static_cast<size_t> (at) * 2] = static_cast<juce::int16> (std::lround (l * 32767.0f));
            pcm[static_cast<size_t> (at) * 2 + 1] = static_cast<juce::int16> (std::lround (r * 32767.0f));
            auto& peak = peaks[static_cast<size_t> (at * ExportFrame::columns / total)];
            peak = std::max ({ peak, std::fabs (l), std::fabs (r) });
        }
        report ("audio", static_cast<float> (at) / static_cast<float> (total));
    }

    const auto& s = job.settings;
    const int width = s.height * 16 / 9;
    std::optional<MediaWriter::Video> video;
    if (s.video) video = MediaWriter::Video { width, s.height, s.fps, videoBitrate (s.height, s.fps), s.byQuality ? quality : 0 };
    const juce::TemporaryFile beside (job.file); // <name>_temp<hex>.mp4 in the same folder; its destructor removes what is left of it
    juce::String error;
    auto writer = MediaWriter::open (beside.getFile(), rate, s.audioKbps, video, error);
    if (writer == nullptr) return error;
    juce::int64 written = 0; // audio frames handed to the writer
    const auto audioUpTo = [&] (juce::int64 frame) {
        frame = std::min (frame, total);
        const bool ok = frame <= written || writer->audio (pcm.data() + written * 2, static_cast<int> (frame - written));
        written = std::max (written, frame);
        return ok;
    };

    if (! s.video) {
        for (juce::int64 at = 0; at < total; at += rate) {
            if (threadShouldExit()) return "cancelled";
            if (! audioUpTo (at + rate)) return writer->error();
            report ("encode", static_cast<float> (at) / static_cast<float> (total));
        }
    } else {
        // the beat each bar starts on (the loop's bars as position() counts them), and the loop's end
        auto& song = job.frame;
        song.barStarts.clear();
        int lastBar = -1;
        for (double b = 0.0; b < length; b += 0.25)
            if (const int bar = parsed (job.session->position (b + 1e-6))["bar"]; bar != lastBar) {
                song.barStarts.push_back (b);
                lastBar = bar;
            }
        song.barStarts.push_back (length);
        song.bpm = bpm;
        song.seconds = static_cast<double> (total) / rate;
        song.peaks = peaks;
        const ExportFrame frame (width, s.height, song, ExportFrame::loadFonts (job.fonts), parsed (job.session->position (0.0)));
        juce::Image picture (juce::Image::ARGB, width, s.height, false);
        const auto pictures = static_cast<juce::int64> (std::ceil (song.seconds * s.fps));
        juce::var last, before;
        juce::String lastName;
        double changedAt = -1.0;
        for (juce::int64 i = 0; i < pictures; ++i) {
            if (threadShouldExit()) return "cancelled";
            const double seconds = static_cast<double> (i) / s.fps;
            const double beats = std::min (seconds * bpm / 60.0, length - 1e-6); // the tail stands at the song's end
            const auto now = parsed (job.session->position (beats));
            if (const auto name = now["name"].toString(); name != lastName) { // a change of chord: the one before fades out
                if (last.isObject()) changedAt = seconds;
                before = last;
                lastName = name;
            }
            last = now;
            frame.paint (picture, now, before, beats, seconds, changedAt < 0 ? 1.0 : seconds - changedAt);
            if (! writer->picture (picture)) return writer->error();
            if (! audioUpTo (static_cast<juce::int64> (std::llround (static_cast<double> (i + 1) / s.fps * rate)))) return writer->error();
            report ("video", static_cast<float> (i + 1) / static_cast<float> (pictures));
        }
    }
    if (! audioUpTo (total) || ! writer->finish()) return writer->error();
    writer.reset(); // the sink writer lets go of the file
    if (const auto moved = FileStorage::replaceFile (beside.getFile(), job.file); moved.failed()) return moved.getErrorMessage().trim();
    return {};
}
