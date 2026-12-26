// Another song with its own sound while one plays (Engine::setSong): sound, amps and notes change in the same block, no layer waits for its next note, and
// what sounded rings out. Songs of the generator on test packs (sines), without the sum's effects.
#include "btg/engine.h"
#include "btg/generator.h"
#include "btg/pack.h"
#include "btg/transport.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

using json = nlohmann::json;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static bool counting = false; // while render runs: the audio thread neither allocates nor frees
static long heap = 0;
void* operator new(std::size_t size) { if (counting) ++heap; if (void* p = std::malloc(size)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { if (counting) ++heap; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }

namespace {
constexpr int RATE = 48000, BLOCK = 480;
const char* const DRY = R"({"master":{"reverb":0,"echo":0,"roomWet":0}})";

std::string text(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(file), {} };
}
std::shared_ptr<const btg::Pack> tone(int rootKey, double release) { // a held sine
    auto pack = std::make_shared<btg::Pack>();
    pack->samples.push_back({ 0, 22050, 22050.0, 1000, 21000 });
    for (int i = 0; i < 22050; ++i) pack->audio.push_back(0.3f * static_cast<float>(std::sin(2 * 3.14159265358979 * i / 200)));
    btg::Pack::Zone zone;
    zone.rootKey = rootKey;
    zone.loop = true;
    zone.hold = 60;
    zone.release = release;
    pack->zones.push_back(zone);
    return pack;
}
std::shared_ptr<const btg::Pack> packs(const std::string& id) {
    if (id.rfind("bass", 0) == 0) return tone(45, 0.2);
    if (id.rfind("chords", 0) == 0 || id.rfind("pad", 0) == 0) return tone(57, 0.3);
    if (id.rfind("lead", 0) == 0) return tone(69, 0.2);
    throw std::runtime_error("not in the test: " + id);
}
struct Music { std::string track, sound = DRY, tuning = "{}"; std::vector<std::pair<uint64_t, std::string>> models = {}; };
struct Player {
    btg::Engine engine;
    btg::Transport transport;
    std::vector<float> l = std::vector<float>(BLOCK), r = l;
    Player() {
        engine.setPackSource(packs);
        engine.setLimiter(false);
        engine.setMuted(btg::Engine::drums, true);
        engine.setMuted(btg::Engine::percussion, true);
        engine.prepare(RATE);
    }
    void set(const Music& m) { engine.setSong(m.track, m.sound, m.tuning, m.models); }
    std::vector<float> run(double seconds) {
        std::vector<float> out;
        for (int i = 0, n = static_cast<int>(std::lround(seconds * RATE / BLOCK)); i < n; ++i) {
            const auto block = transport.advance(BLOCK, RATE);
            counting = true;
            engine.render(l.data(), r.data(), block.frames, block);
            counting = false;
            out.insert(out.end(), l.begin(), l.begin() + block.frames);
        }
        return out;
    }
};
double rms(const std::vector<float>& x, double from, double to) {
    double sum = 0;
    const size_t a = static_cast<size_t>(from * RATE), b = std::min(x.size(), static_cast<size_t>(to * RATE));
    for (size_t i = a; i < b; ++i) sum += double(x[i]) * x[i];
    return std::sqrt(sum / static_cast<double>(b - a));
}
double db(double x) { return 20 * std::log10(x + 1e-12); }
} // namespace

int main(int, char** argv) {
    json funk = json::parse(text(argv[1]));
    for (auto& [layer, on] : funk["layers"].items()) on = true;
    funk["jobs"]["lead"] = "melody";
    json silent = funk, other = funk;
    for (auto& [layer, voice] : silent["voices"].items()) voice = { { "id", "none" }, { "variant", "none" } };
    other["bars"][0]["chord"]["root"] = "G";
    const std::string a2 = text(std::filesystem::path(BTG_NAM_EXAMPLES) / "A2.nam");
    const uint64_t id = btg::Engine::namModelId(a2);
    const Music nothing { silent.dump() };
    const Music full { funk.dump(), R"({"master":{"reverb":0,"echo":0,"roomWet":0},"chords":{"overdrive":0.4}})",
                       R"({"amp/bass":{"nam":)" + std::to_string(id) + R"(},"amp/chords":{"preset":4,"gain":3}})", { { id, a2 } } };
    const double beat = 60.0 / 100, bar = 4 * beat; // 100 bpm

    // from the first block on the new song sounds as one that began there: voices, NAM amp, preset and effects at once (the switch falls on a bar of the
    // song where nothing is held over; 128 frames are a render quantum)
    {
        double place = 0; // a bar line no note lies across
        for (int b = 5; b < 16 && place == 0; ++b) {
            const auto song = btg::buildSong(full.track);
            if (std::none_of(song.events.begin(), song.events.end(), [&](const btg::Event& e) { return e.type == btg::Event::Type::note && e.t < b * bar - 0.05 && e.t + e.dur > b * bar + 1e-9; })) place = b * 4.0;
        }
        CHECK(place > 0);
        Player from, to;
        from.set(full);
        from.transport.play(place, 100);
        const auto want = from.run(3);
        to.set(nothing);
        to.transport.play(place - 4, 100);
        to.run(bar);
        to.set(full);
        const auto got = to.run(3);
        double worst = 0, loud = 0;
        for (size_t i = 0; i < want.size(); ++i) { worst = std::max(worst, std::fabs(double(want[i]) - got[i])); loud = std::max(loud, std::fabs(double(want[i]))); }
        std::printf("switch: bar %.0f, largest difference to the song played from there %.6f (its peak %.3f)\n", place / 4, worst, loud);
        CHECK(loud > 0.05 && worst < loud * 0.01); // the mixer's values glide over the first 0.1 s
    }

    // inside a held note: the pad sounds at once, not only from its next note on; the old pad is gone before its own note would have ended
    {
        const auto song = btg::buildSong(funk.dump());
        const auto held = std::find_if(song.events.begin(), song.events.end(), [&](const btg::Event& e) { return e.layer == "pad" && e.t > 4 && e.dur > 2; });
        CHECK(held != song.events.end());
        if (held != song.events.end()) {
            const double at = std::round((held->t + 0.7) * RATE / BLOCK) * BLOCK / RATE;
            const auto pad = [&](const Music& before, const Music& after) {
                Player p;
                for (const auto l : { btg::Engine::bass, btg::Engine::chords, btg::Engine::lead }) p.engine.setMuted(l, true);
                p.set(before);
                p.transport.play((at - 1) / beat, 100);
                p.run(1);
                p.set(after);
                return p.run(1.2);
            };
            const auto joined = pad(nothing, full), left = pad(full, nothing), over = pad(full, { other.dump() });
            std::printf("switch inside a held pad: the new one %.1f dB after 0.1 s, %.1f dB later; the old one %.1f dB after 1 s\n", db(rms(joined, 0.1, 0.2)), db(rms(joined, 0.6, 1.0)), db(rms(left, 1.0, 1.2)));
            CHECK(rms(joined, 0.1, 0.2) > 0.3 * rms(joined, 0.6, 1.0) && rms(joined, 0.6, 1.0) > 0.01);
            CHECK(rms(left, 0, 0.05) > 0.01 && db(rms(left, 1.0, 1.2)) < -50);
            // from pad to pad: no hole and no jump at the switch
            double jump = 0, quietest = 1;
            for (size_t i = 1; i < over.size(); ++i) jump = std::max(jump, std::fabs(double(over[i]) - over[i - 1]));
            for (double t = 0; t < 1.0; t += 0.05) quietest = std::min(quietest, rms(over, t, t + 0.05));
            std::printf("from pad to pad: quietest 50 ms %.1f dB, largest step %.4f\n", db(quietest), jump);
            CHECK(quietest > 0.2 * rms(over, 0.6, 1.0) && jump < 0.1);
        }
    }

    // quick switches in a row, and one while stopped: finite, bounded, the last one plays; the audio thread touches no heap
    {
        Player p;
        p.set(nothing);
        p.transport.play(16, 100);
        p.run(0.1);
        double peak = 0;
        for (int i = 0; i < 12; ++i) {
            p.set(i % 2 ? full : Music { other.dump() });
            for (const float v : p.run(0.03 + 0.02 * (i % 3))) peak = std::max(peak, std::fabs(double(v)));
        }
        p.transport.stop();
        p.run(0.5);
        p.set(full);
        for (const float v : p.run(0.5)) CHECK(v == 0.0f);
        CHECK(std::isfinite(peak) && peak < 2);
        std::printf("quick switches: peak %.3f, %ld heap calls in render\n", peak, heap);
        CHECK(heap == 0);
    }

    // a track that is none: it throws, and what played plays on with its sound and its models
    {
        Player p, q;
        for (Player* x : { &p, &q }) { x->set(full); x->transport.play(16, 100); x->run(0.5); }
        bool threw = false;
        try { p.engine.setSong("{", DRY, "{}"); } catch (const std::exception&) { threw = true; }
        CHECK(threw && p.run(1) == q.run(1));
        p.engine.setTuning(full.tuning); // the model is still there
        q.engine.setTuning(full.tuning);
        CHECK(p.run(1) == q.run(1));
    }

    // a knob turned while the song plays: song, sound and fine values in one piece, but the notes that are held go on, as with a call for each of them
    {
        Music busier = full;
        json turned = funk;
        turned["complexity"] = 0.9;
        busier.track = turned.dump();
        busier.sound = R"({"master":{"reverb":0,"echo":0,"roomWet":0},"chords":{"overdrive":0.5},"bass":{"cutoff":0.6}})";
        std::vector<std::vector<float>> played;
        for (const int way : { 0, 1, 2 }) {
            Player x;
            x.set(full);
            x.transport.play(16, 100);
            x.run(0.7);
            if (way == 0) { x.engine.setSound(busier.sound); x.engine.setTuning(busier.tuning); x.engine.setTrack(busier.track); }
            else x.engine.setSong(busier.track, busier.sound, busier.tuning, busier.models, way == 2);
            played.push_back(x.run(2));
        }
        CHECK(played[0] == played[1]);
        CHECK(played[0] != played[2]);
    }

    // a draft (the waveform) plays a NAM amp at its small size, whatever the tuning asks for
    {
        Music lite = full, whole = full;
        json tuning = json::parse(full.tuning);
        tuning["amp/bass"]["full"] = 1;
        whole.tuning = tuning.dump();
        std::vector<std::vector<float>> played;
        for (const auto& [music, draft] : { std::pair { lite, false }, std::pair { whole, false }, std::pair { whole, true } }) {
            Player x;
            x.engine.setDraft(draft);
            x.set(music);
            x.transport.play(0, 100);
            played.push_back(x.run(2));
        }
        CHECK(played[0] != played[1]);
        CHECK(played[0] == played[2]);
    }

    std::printf("switch: %d failures\n", failures);
    return failures ? 1 : 0;
}
