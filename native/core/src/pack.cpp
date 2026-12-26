#include "btg/pack.h"

#include <dr_flac.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <climits>
#include <filesystem>
#include <fstream>
#include <future>
#include <stdexcept>
#include <thread>

namespace btg {

namespace {

// Many recordings begin 20 to 56 ms before the string is struck. The stroke is where the level of the signal's steps (2 ms) first passes a fifth of its
// maximum in the first 150 ms; the lead-in ends 4 ms before it, so that a tone's fade-in of 3 ms is over by then.
int leadInOf(const float* x, int channels, int frames, double rate) {
    const int window = std::max(1, static_cast<int>(0.002 * rate)), hop = std::max(1, static_cast<int>(0.0005 * rate)), end = std::min(frames, static_cast<int>(0.15 * rate));
    std::vector<double> level;
    double top = 0;
    for (int at = 1; at + window <= end; at += hop) {
        double sum = 0;
        for (int i = at * channels; i < (at + window) * channels; ++i) { const double d = static_cast<double>(x[i]) - x[i - channels]; sum += d * d; }
        level.push_back(sum);
        top = std::max(top, sum);
    }
    const auto stroke = std::find_if(level.begin(), level.end(), [&](double sum) { return sum > 0.04 * top; }); // squares: a fifth of the level
    return stroke == level.end() ? 0 : std::max(0, static_cast<int>(stroke - level.begin()) * hop + window - static_cast<int>(0.004 * rate));
}

struct Flac { // an open decoder on a file in memory
    drflac* const flac;
    Flac(const unsigned char* audio, size_t size) : flac(drflac_open_memory(audio, size, nullptr)) { if (!flac) throw std::runtime_error("pack: the FLAC file cannot be decoded"); }
    ~Flac() { drflac_close(flac); }
    Flac(const Flac&) = delete;
};

// The whole FLAC file as float, its parts side by side: decoding is most of what loading a pack takes.
void decode(const unsigned char* audio, size_t size, Pack& pack, int& rate, int& frames) {
    const Flac head(audio, size);
    pack.channels = head.flac->channels;
    rate = static_cast<int>(head.flac->sampleRate);
    const drflac_uint64 total = head.flac->totalPCMFrameCount;
    if (total == 0 || total > static_cast<drflac_uint64>(INT_MAX) / pack.channels) throw std::runtime_error("pack: the FLAC file cannot be decoded");
    frames = static_cast<int>(total);
    pack.audio.resize(static_cast<size_t>(total) * pack.channels);
    const auto part = [&](drflac_uint64 from, drflac_uint64 to) {
        const Flac f(audio, size);
        if (!drflac_seek_to_pcm_frame(f.flac, from) || drflac_read_pcm_frames_f32(f.flac, to - from, pack.audio.data() + from * pack.channels) != to - from)
            throw std::runtime_error("pack: the FLAC file cannot be decoded");
    };
    const drflac_uint64 parts = std::clamp<drflac_uint64>(total / 200000, 1, std::clamp(std::thread::hardware_concurrency(), 1u, 8u)); // a part of 4 s is worth a thread
    std::vector<std::future<void>> others;
    for (drflac_uint64 k = 1; k < parts; ++k) others.push_back(std::async(std::launch::async, part, total * k / parts, total * (k + 1) / parts));
    part(0, total / parts);
    for (auto& other : others) other.get();
}

} // namespace

Pack loadPack(const std::string& text, const unsigned char* audio, size_t size) {
    using json = nlohmann::json;
    const json j = json::parse(text);
    Pack pack;
    pack.version = j.value("version", 1);
    if (pack.version != 1 && pack.version != 2) throw std::runtime_error("pack: unknown version");
    if (j.contains("keys")) pack.keys = j["keys"].get<std::map<std::string, int>>();

    int decodedFrames = 0;
    if (pack.version == 2) {
        int rate = 0;
        decode(audio, size, pack, rate, decodedFrames);
        if (pack.channels != j.value("channels", 1) || rate != j.value("rate", 44100)) throw std::runtime_error("pack: channels or rate differ from the JSON");
    } else {
        pack.audio.resize(size / 2);
        for (size_t i = 0; i < pack.audio.size(); ++i) // 16 bit signed, little endian
            pack.audio[i] = static_cast<float>(static_cast<short>(audio[2 * i] | (audio[2 * i + 1] << 8))) / 32768.0f;
        decodedFrames = static_cast<int>(pack.audio.size());
    }

    for (const auto& s : j.at("samples")) {
        Pack::Sample sample;
        // long long: a value that does not fit an int must not wrap around before it is checked
        const long long offset = s.at("offset").get<long long>() / (pack.version == 1 ? 2 : 1); // format 1 counts bytes
        const long long frames = s.at("frames").get<long long>();
        if (offset < 0 || frames < 0 || offset > decodedFrames || frames > decodedFrames - offset) throw std::runtime_error("pack: a sample lies outside the audio file");
        sample.offset = static_cast<int>(offset);
        sample.frames = static_cast<int>(frames);
        sample.rate = s.value("rate", 44100.0);
        if (!(sample.rate >= 1000.0 && sample.rate <= 1e6)) throw std::runtime_error("pack: a sample rate is not between 1000 and 1000000 Hz");
        const long long loopStart = s.value("loopStart", 0LL), loopEnd = s.value("loopEnd", 0LL);
        if (loopStart < 0 || loopStart > frames || loopEnd < 0 || loopEnd > frames) throw std::runtime_error("pack: loop points lie outside their sample");
        sample.loopStart = static_cast<int>(loopStart);
        sample.loopEnd = static_cast<int>(loopEnd);
        sample.leadIn = leadInOf(pack.audio.data() + static_cast<size_t>(offset) * pack.channels, pack.channels, sample.frames, sample.rate);
        pack.samples.push_back(sample);
    }
    const int count = static_cast<int>(pack.samples.size());
    for (const auto& z : j.at("zones")) {
        Pack::Zone zone;
        zone.keyLo = z.value("keyLo", 0);
        zone.keyHi = z.value("keyHi", 127);
        zone.velLo = z.value("velLo", 0);
        zone.velHi = z.value("velHi", 127);
        zone.sample = z.at("sample");
        zone.rootKey = z.value("rootKey", 60);
        zone.tuneCents = z.value("tuneCents", 0.0);
        zone.attenuationDb = z.value("attenuationDb", 0.0);
        zone.attack = z.value("attack", 0.0);
        zone.hold = z.value("hold", 0.0);
        zone.decay = z.value("decay", 0.0);
        zone.release = z.value("release", 0.0);
        zone.sustainDb = z.value("sustainDb", 0.0);
        zone.releaseTrigger = z.value("trigger", "") == "release";
        zone.art = z.value("art", "");
        zone.room = z.value("room", -1);
        zone.offBy = z.value("offBy", 0);
        zone.offTime = z.value("offTime", 0.0);
        if (z.contains("chokes")) zone.chokes = z["chokes"].get<std::vector<int>>();
        if (z.contains("velGain")) {
            zone.hasVelGain = true;
            zone.velGain[0] = z["velGain"][0];
            zone.velGain[1] = z["velGain"][1];
        }
        if (zone.sample < 0 || zone.sample >= count || zone.room >= count) throw std::runtime_error("pack: a zone names a sample that does not exist");
        const Pack::Sample& sample = pack.samples[zone.sample];
        zone.loop = pack.version == 1 && z.value("loop", false) && sample.loopEnd > sample.loopStart && sample.loopEnd <= sample.frames;
        pack.zones.push_back(std::move(zone));
    }
    return pack;
}

std::shared_ptr<const Pack> loadPackFiles(const std::string& folder, const std::string& id) {
    const auto read = [](const std::string& path) { // UTF-8: a narrow path would be read in Windows' code page
        std::ifstream file(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary | std::ios::ate);
        std::string text(file ? static_cast<size_t>(file.tellg()) : 0, '\0');
        if (!file || !file.seekg(0) || !file.read(text.data(), static_cast<std::streamsize>(text.size()))) throw std::runtime_error("pack: cannot open " + path);
        return text;
    };
    // The id comes from a page: only a plain name may reach the file system.
    const bool plain = !id.empty() && id.find("..") == std::string::npos
        && std::all_of(id.begin(), id.end(), [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_' || c == '.'; });
    if (!plain) throw std::runtime_error("pack: the id is not a plain name");
    const std::string text = read(folder + "/" + id + ".json");
    const std::string name = nlohmann::json::parse(text).value("file", id + ".pcm");
    if (name.find_first_of("/\\") != std::string::npos) throw std::runtime_error("pack: the audio file must lie next to the JSON");
    const std::string audio = read(folder + "/" + name);
    return std::make_shared<const Pack>(loadPack(text, reinterpret_cast<const unsigned char*>(audio.data()), audio.size()));
}

} // namespace btg
