#include "btg/file_player.h"
#include "compressor.h"

#include <signalsmith-stretch/signalsmith-stretch.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

namespace btg {
namespace {

// The clip as the stretcher wants its input: buffer[channel][index], from a start frame, silence outside.
struct ClipInput {
    const AudioClip* clip;
    long long start;
    struct Channel {
        const AudioClip* clip;
        long long start;
        int channel;
        float operator[](int i) const {
            const long long frame = start + i, total = static_cast<long long>(clip->samples.size()) / clip->channels;
            return frame < 0 || frame >= total ? 0.0f : clip->samples[static_cast<size_t>(frame * clip->channels + channel)];
        }
    };
    Channel operator[](int channel) const { return { clip, start, std::min(channel, clip->channels - 1) }; }
};

constexpr float SILENT = 1e-4f;                              // a level nobody hears
constexpr float LIMITER_DB = -1.0f, LIMITER_RATIO = 20.0f;
const float LIMITER_OUT = std::pow(10.0f, 0.6f * LIMITER_DB * (1 - 1 / LIMITER_RATIO) / 20); // takes back the make-up the compressor gives itself (engine.cpp autoMakeupDb)

} // namespace

struct FilePlayer::Impl {
    std::mutex swap;
    std::shared_ptr<const AudioClip> pending, retired, clip;
    std::atomic<bool> hasPending { false };
    std::atomic<float> gain { 1.0f }, peak { 0.0f };
    double sampleRate = 48000.0;
    double position = 0.0, step = 0.0; // in frames of the clip; step per output frame
    float level = 0.0f;
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    detail::Compressor limiter;         // behind the stretcher, which gives a loud song's peaks other phases: up to twice as high as in the file
    bool stretching = false;
    double fed = 0.0;                   // clip frame up to which the stretcher has its input
    std::vector<float> tail[2], spare[2]; // what fades out beside the sound of now; room for frames nobody hears
    size_t tailAt = 0;                  // the tail's next frame

    // The stretcher hears the clip ahead of the transport by its own delay and the limiter's, so what leaves now is the place the transport shows.
    double ahead() const { return stretch.inputLatency() + step * (stretch.outputLatency() + limiter.preDelay()); }
    void stretched(float* left, float* right, int frames, double end) { // the next frames at another speed, the clip fed up to `end`
        const int input = std::max(0, static_cast<int>(std::floor(end) - std::floor(fed)));
        float* outputs[2] = { left, right };
        stretch.process(ClipInput { clip.get(), static_cast<long long>(std::floor(fed)) }, input, outputs, frames);
        fed = std::floor(fed) + input;
        limiter.process(left, right, frames);
        for (int i = 0; i < frames; ++i) { left[i] *= LIMITER_OUT; right[i] *= LIMITER_OUT; }
    }
    void startStretching() {
        stretch.reset();
        stretch.setTransposeFactor(static_cast<float>(clip->rate / sampleRate)); // the clip's rate against the device's
        // Pre-roll through the stretcher and the limiter's delay, so the sound is there from the first frame: no hole at a start, a jump or a loop's wrap.
        const int lead = stretch.outputSeekLength(static_cast<float>(step));
        const long long from = static_cast<long long>(std::floor(position));
        stretch.outputSeek(ClipInput { clip.get(), from }, lead);
        fed = static_cast<double>(from + lead);
        stretched(spare[0].data(), spare[1].data(), limiter.preDelay(), position + ahead());
        stretching = true;
    }
    void next(float* left, float* right, int frames) { // the next frames of the clip at level 1
        if (stretching) {
            stretched(left, right, frames, position + ahead() + frames * step);
            position += frames * step;
            return;
        }
        const long long total = static_cast<long long>(clip->samples.size()) / clip->channels;
        const int right1 = clip->channels > 1 ? 1 : 0;
        for (int i = 0; i < frames; ++i, position += step) {
            const long long index = static_cast<long long>(position);
            const bool inside = index >= 0 && index + 1 < total;
            const float frac = static_cast<float>(position - static_cast<double>(index));
            const float* s = clip->samples.data() + index * clip->channels;
            left[i] = inside ? s[0] + (s[clip->channels] - s[0]) * frac : 0.0f;
            right[i] = inside ? s[right1] + (s[clip->channels + right1] - s[right1]) * frac : 0.0f;
        }
    }
    void release() { // what sounds now goes on for 5 ms, fading out, beside what comes: at a stop, a jump, a loop's wrap, another speed or another clip
        const size_t count = tail[0].size();
        if (clip && level > SILENT) {
            next(spare[0].data(), spare[1].data(), static_cast<int>(count));
            for (int c = 0; c < 2; ++c)
                for (size_t i = 0; i < count; ++i)
                    tail[c][i] = (tailAt + i < count ? tail[c][tailAt + i] : 0.0f) + spare[c][i] * level * (1.0f - static_cast<float>(i + 1) / static_cast<float>(count));
            tailAt = 0;
        }
        level = 0.0f;
        stretching = false;
    }
};

FilePlayer::FilePlayer() : impl_(std::make_unique<Impl>()) {}
FilePlayer::~FilePlayer() = default;

void FilePlayer::setClip(std::shared_ptr<const AudioClip> clip) {
    std::shared_ptr<const AudioClip> old; // freed here, not on the audio thread
    const std::lock_guard<std::mutex> lock(impl_->swap);
    old = std::move(impl_->retired);
    impl_->pending = std::move(clip);
    impl_->hasPending = true;
}
void FilePlayer::setGain(float gain) { impl_->gain = gain; }
float FilePlayer::takePeak() { return impl_->peak.exchange(0.0f); }
bool FilePlayer::sounds() const { return impl_->level > SILENT || impl_->tailAt < impl_->tail[0].size(); }

void FilePlayer::prepare(double sampleRate) {
    Impl& m = *impl_;
    m.sampleRate = sampleRate;
    m.stretch.presetDefault(2, static_cast<float>(sampleRate));
    m.stretching = false;
    m.limiter.prepare(static_cast<float>(sampleRate));
    m.limiter.set(LIMITER_DB, 0.0f, LIMITER_RATIO, 0.001f, 0.1f); // the generator's own limiter
    const size_t fade = static_cast<size_t>(0.005 * sampleRate);
    for (int c = 0; c < 2; ++c) {
        m.tail[c].assign(fade, 0.0f);
        m.spare[c].assign(std::max(fade, static_cast<size_t>(m.limiter.preDelay())), 0.0f);
    }
    m.tailAt = fade;
    // a fresh compressor opens within 0.1 s, whatever it hears: here, not at every jump
    for (double done = 0; done < 0.2 * sampleRate; done += static_cast<double>(fade)) m.limiter.process(m.spare[0].data(), m.spare[1].data(), static_cast<int>(fade));
}

void FilePlayer::render(float* left, float* right, int frames, const Transport::Block& block) {
    Impl& m = *impl_;
    if (m.hasPending) {
        const std::unique_lock<std::mutex> lock(m.swap, std::try_to_lock);
        if (lock.owns_lock()) {
            m.release();
            m.retired = std::move(m.clip);
            m.clip = std::move(m.pending);
            m.hasPending = false;
        }
    }
    const bool plays = block.playing && m.clip;
    const bool stretching = plays && std::fabs(block.beatsPerFrame * m.sampleRate - 1.0) > 0.005; // seconds of the track per second: 1 = as recorded
    const double at = plays ? block.beats * m.clip->rate : m.position;
    if (!plays || stretching != m.stretching || std::fabs(at - m.position) > 2.0) m.release();
    if (plays) {
        m.position = at;
        m.step = block.beatsPerFrame * m.clip->rate;
        if (stretching && (!m.stretching || std::fabs(m.fed - (m.position + m.ahead())) > 0.1 * m.clip->rate)) m.startStretching();
        m.next(left, right, frames);
    } else {
        std::fill(left, left + frames, 0.0f);
        std::fill(right, right + frames, 0.0f);
    }
    const float fade = static_cast<float>(1 - std::exp(-1 / (0.005 * m.sampleRate))); // 5 ms in: no click at a start or behind a jump
    const float target = plays ? m.gain.load() : 0.0f;
    float peak = 0.0f;
    for (int i = 0; i < frames; ++i) {
        m.level += fade * (target - m.level);
        left[i] *= m.level;
        right[i] *= m.level;
        if (m.tailAt < m.tail[0].size()) {
            left[i] += m.tail[0][m.tailAt];
            right[i] += m.tail[1][m.tailAt++];
        }
        peak = std::max(peak, std::max(std::fabs(left[i]), std::fabs(right[i])));
    }
    if (peak > m.peak.load()) m.peak.store(peak);
}

} // namespace btg
