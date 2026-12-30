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
#include <map>
#include <string>
#include <vector>

using json = nlohmann::json;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static thread_local bool counting = false; // while render runs: the audio thread neither allocates nor frees (per thread: libc++ ends a std::async thread, with two frees, after its result is there)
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
    std::vector<float> l = std::vector<float>(BLOCK), r = l, right; // right: the other channel of what run returned last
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
        right.clear();
        for (int i = 0, n = static_cast<int>(std::lround(seconds * RATE / BLOCK)); i < n; ++i) {
            const auto block = transport.advance(BLOCK, RATE);
            counting = true;
            engine.render(l.data(), r.data(), block.frames, block);
            counting = false;
            out.insert(out.end(), l.begin(), l.begin() + block.frames);
            right.insert(right.end(), r.begin(), r.begin() + block.frames);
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

// The rhythm guitar played twice, one left and one right (the fine value amp/chords "double"; docs/superpowers/plans/2026-12-28-metal.md, task 1)
struct Sides { std::vector<float> l, r; bool operator==(const Sides&) const = default; };
// a pack of format 2 whose every tone has `takes` recordings, equally good: a click up, one down (`click`), or two sounds of the same level
std::shared_ptr<const btg::Pack> takesOf(int takes, bool click) {
    auto pack = std::make_shared<btg::Pack>();
    pack->version = 2;
    for (int t = 0; t < takes; ++t) {
        pack->samples.push_back({ t * 22050, 22050, 22050.0, 1000, 21000 });
        for (int i = 0; i < 22050; ++i) {
            const double at = 2 * 3.14159265358979 * i / 200;
            pack->audio.push_back(static_cast<float>(click ? (i < 22 ? (t ? -0.9 : 0.9) * std::sin(3.14159265358979 * i / 22) : 0.0) : t ? 0.24 * std::sin(at) + 0.18 * std::sin(2 * at) : 0.3 * std::sin(at)));
        }
        btg::Pack::Zone zone;
        zone.sample = t;
        zone.rootKey = 57;
        zone.loop = !click;
        zone.hold = 60;
        zone.release = 0.2;
        pack->zones.push_back(zone);
    }
    return pack;
}
void doubledChecks(const json& funk, const std::string& a2, uint64_t id) {
    using E = btg::Engine;
    const std::string nam = std::to_string(id);
    const auto song = [&](const char* voice, const char* variant) { json t = funk; t["voices"]["chords"] = { { "id", voice }, { "variant", variant } }; return t.dump(); };
    const auto only = [](Player& p, E::Layer layer) { for (int l = 0; l < E::layerCount; ++l) p.engine.setMuted(static_cast<E::Layer>(l), l != layer); };
    const auto amps = [&](int twice, const std::string& amp, const char* more = "") {
        return R"({"amp/chords":{)" + amp + (amp.empty() || twice < 0 ? "" : ",") + (twice < 0 ? "" : R"("double":)" + std::to_string(twice)) + "}" + more + "}";
    };
    const auto source = [](int takes, bool click) { return [=](const std::string& pack) { return pack.rfind("chords", 0) == 0 ? takesOf(takes, click) : packs(pack); }; };
    // the chords alone from bar 5 on
    const auto play = [&](const std::string& track, const std::string& tuning, double seconds, int takes = 2, bool click = false, const std::string& sound = DRY, float place = NAN, E::Layer layer = E::chords) {
        Player p;
        p.engine.setPackSource(source(takes, click));
        only(p, layer);
        p.engine.setPan(layer, place);
        p.set({ track, sound, tuning, { { id, a2 } } });
        p.run(0.1); // standing, so that the mixer is where it belongs from the first note on
        p.transport.play(16, 100);
        Sides out;
        out.l = p.run(seconds);
        out.r = std::move(p.right);
        return out;
    };
    const std::string guitar = song("sample", "guitar"), preset = R"("preset":4)", model = R"("nam":)" + nam;

    // off is the old sound, bit for bit; and nothing but a sampled guitar on the chords is doubled
    for (const std::string& amp : { std::string(), preset, model }) CHECK(play(guitar, amps(0, amp), 3) == play(guitar, amps(-1, amp), 3));
    for (const auto& [voice, variant] : { std::pair { "sample", "epiano" }, std::pair { "organ", "jazz" }, std::pair { "modeld", "poly" }, std::pair { "string", "electric" } })
        CHECK(play(song(voice, variant), amps(1, preset), 2) == play(song(voice, variant), amps(-1, preset), 2));
    CHECK(play(guitar, R"({"amp/bass":{"preset":4,"double":1}})", 2, 2, false, DRY, NAN, E::bass) == play(guitar, R"({"amp/bass":{"preset":4}})", 2, 2, false, DRY, NAN, E::bass));

    // Each strike: the left one is today's, the right one the other recording, and one of the two up to 12 ms late. Every tone is a click, a strike's at once.
    {
        const char* const together = R"(,"chords/sample/guitar":{"strum":0})";
        const double seconds = 60;
        const Sides one = play(guitar, amps(-1, "", together), seconds, 2, true, DRY, 0), two = play(guitar, amps(1, "", together), seconds, 2, true, DRY, 0);
        int strikes = 0, same = 0, other = 0, leftLate = 0, rightLate = 0, late = 0, both = 0;
        const int window = 96, most = static_cast<int>(0.012 * RATE);
        const auto onset = [&](const std::vector<float>& x, size_t from) { for (size_t i = from; i < from + static_cast<size_t>(most) + 8; ++i) if (std::fabs(x[i]) > 0.02) return static_cast<int>(i - from); return -1; };
        for (size_t i = 1; i + 4800 < one.l.size(); ++i) {
            if (std::fabs(one.l[i]) <= 0.02) continue;
            const int l = onset(two.l, i), r = onset(two.r, i);
            ++strikes;
            if (l < 0 || r < 0) { i += 4800; continue; }
            leftLate += l > 8; rightLate += r > 8; both += l > 8 && r > 8; // a softer click crosses the threshold a little later
            late = std::max({ late, l, r });
            double off = 0, dot = 0;
            for (int k = -4; k < window; ++k) {
                off = std::max(off, std::fabs(double(two.l[i + static_cast<size_t>(l + k)]) - one.l[i + static_cast<size_t>(k)]));
                dot += double(two.r[i + static_cast<size_t>(r + k)]) * one.l[i + static_cast<size_t>(k)];
            }
            same += off < 1e-3;
            other += dot < 0;
            i += 4800; // 0.1 s: the click has rung out, the next sixteenth is still ahead
        }
        std::printf("doubled: %d strikes, the left one today's in %d, the right one the other take in %d, the left late in %d, the right in %d, both in %d, at most %.1f ms\n", strikes, same, other, leftLate, rightLate, both, 1000.0 * late / RATE);
        CHECK(strikes >= 100 && same >= 0.95 * strikes && other >= 0.95 * strikes);
        CHECK(leftLate >= 0.3 * strikes && rightLate >= 0.3 * strikes && both == 0 && late > 0.008 * RATE);
    }

    // two guitars, about equally loud, whether the tone has two recordings or one; the place of the chords is the middle then
    for (const int takes : { 2, 1 })
        for (const std::string& amp : { std::string(), preset, model }) {
            const Sides x = play(guitar, amps(1, amp), 19.2, takes);
            double lr = 0, ll = 0, rr = 0;
            for (size_t i = 0; i < x.l.size(); ++i) { lr += double(x.l[i]) * x.r[i]; ll += double(x.l[i]) * x.l[i]; rr += double(x.r[i]) * x.r[i]; }
            std::printf("doubled, %d takes, amp {%s}: alike %.2f, right against left %+.2f dB\n", takes, amp.c_str(), lr / std::sqrt(ll * rr), 10 * std::log10(rr / ll));
            CHECK(ll > 0 && lr / std::sqrt(ll * rr) < 0.9 && std::fabs(10 * std::log10(rr / ll)) < 1);
        }

    // the panorama all the way in: both in the middle; the layer's place moves both; a single guitar's chorus is not folded
    {
        const std::string narrow = R"({"master":{"reverb":0,"echo":0,"roomWet":0,"width":0}})";
        for (const std::string& amp : { std::string(), preset, model }) {
            const Sides folded = play(guitar, amps(1, amp), 2, 2, false, narrow), middle = play(guitar, amps(1, amp), 2, 2, false, DRY);
            std::printf("doubled, amp {%s}: folded %.4f and %.4f\n", amp.c_str(), rms(folded.l, 0, 2), rms(folded.r, 0, 2));
            CHECK(rms(folded.l, 0, 2) > 0.005 && folded.l == folded.r);
            // each guitar goes along, up to its side: at -1 both on the left, at 0.5 the left one in the middle and the right one where it was
            const auto off = [&](float pan, double leftInL, double rightInL, double leftInR, double rightInR) {
                const Sides x = play(guitar, amps(1, amp), 2, 2, false, DRY, pan);
                double most = 0;
                for (size_t i = 0; i < x.l.size(); ++i) most = std::max({ most, std::fabs(x.l[i] - leftInL * middle.l[i] - rightInL * middle.r[i]), std::fabs(x.r[i] - leftInR * middle.l[i] - rightInR * middle.r[i]) });
                std::printf("doubled, pan %.1f: at most %.6f beside\n", pan, most);
                return most;
            };
            CHECK(rms(middle.l, 0, 2) > 0.005 && rms(middle.r, 0, 2) > 0.005);
            CHECK(off(-1, 1, 1, 0, 0) < 1e-5 && off(1, 0, 0, 1, 1) < 1e-5);
            CHECK(off(0.5f, 0.5, 0, 0.5, 1) < 1e-5 && off(-0.5f, 1, 0.5, 0, 0.5) < 1e-5);
        }
        const Sides chorus = play(guitar, amps(-1, preset), 2, 2, false, R"({"master":{"reverb":0,"echo":0,"roomWet":0,"width":0},"chords":{"chorus":0.8}})");
        CHECK(chorus.l != chorus.r);
    }

    // switched while a chord rings: no click, the other layers play on as if nothing had happened, and from the next start on it is the single guitar again
    for (const std::string& amp : { std::string(), preset, model }) {
        const auto run = [&](E::Layer layer, bool turned) {
            Player p;
            p.engine.setPackSource(source(1, false));
            only(p, layer);
            p.set({ guitar, DRY, amps(0, amp), { { id, a2 } } });
            p.run(0.1);
            p.transport.play(16, 100);
            Sides out;
            for (int i = 0; i < 6; ++i) {
                if (i > 0) p.engine.setTuning(amps(turned ? i % 2 : 0, amp)); // the same calls in both
                for (const float v : p.run(0.47)) out.l.push_back(v);
                out.r.insert(out.r.end(), p.right.begin(), p.right.end());
            }
            p.engine.setTuning(amps(0, amp));
            p.run(0.1);
            p.transport.stop();
            p.run(1);
            p.transport.play(16, 100);
            const auto again = p.run(1);
            out.l.insert(out.l.end(), again.begin(), again.end());
            out.r.insert(out.r.end(), p.right.begin(), p.right.end());
            return out;
        };
        const Sides turned = run(E::chords, true), still = run(E::chords, false);
        const size_t before = turned.l.size() - RATE;
        const auto step = [&](const std::vector<float>& x) { double most = 0; for (size_t i = 1; i < before; ++i) most = std::max(most, std::fabs(double(x[i]) - x[i - 1])); return most; };
        const double steps = std::max(step(turned.l), step(turned.r)), usual = std::max(step(still.l), step(still.r));
        std::printf("doubled and back while it plays, amp {%s}: largest step %.4f, without %.4f\n", amp.c_str(), steps, usual);
        CHECK(turned.l != still.l && steps < 1.5 * usual);
        CHECK(std::equal(turned.l.begin() + static_cast<long>(before), turned.l.end(), still.l.begin() + static_cast<long>(before))
              && std::equal(turned.r.begin() + static_cast<long>(before), turned.r.end(), still.r.begin() + static_cast<long>(before)));
        CHECK(run(E::bass, true) == run(E::bass, false));
    }
    CHECK(heap == 0);
}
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
    doubledChecks(funk, a2, id);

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

    // a song's work shared by several engines (setShare, the export): the very samples of one engine alone, with an amp, an organ, a Model D, effects, the rooms
    // and the compressors, from two bars before the song's end into its tail
    for (const bool twice : { false, true }) { // the network played apart: the bass's, a doubled guitar's
        using E = btg::Engine;
        const E::Layer wide = twice ? E::chords : E::bass;
        json band = funk;
        if (!twice) band["voices"]["chords"] = { { "id", "organ" }, { "variant", "jazz" } };
        else band["voices"]["chords"] = { { "id", "sample" }, { "variant", "guitar" } };
        band["voices"]["pad"] = { { "id", "modeld" }, { "variant", "poly" } };
        const Music music { band.dump(), R"({"chords":{"overdrive":0.4},"lead":{"chorus":0.5,"vibrato":0.3}})", twice ? R"({"amp/chords":{"double":1,"nam":)" + std::to_string(id) + "}}" : full.tuning, full.models };
        using Pipe = std::vector<float>[E::layerCount][2]; // what has gone in and not come out yet
        Pipe notes, finished;
        size_t moved = 0;
        const auto into = [&](Pipe& pipe) {
            return [&](E::Layer l, float* left, float* right, int frames) {
                pipe[l][0].insert(pipe[l][0].end(), left, left + frames);
                pipe[l][1].insert(pipe[l][1].end(), right, right + frames);
                moved += static_cast<size_t>(frames);
            };
        };
        const auto from = [&](Pipe& pipe, E::Layer l, float* left, float* right, int frames) {
            float* const to[2] = { left, right };
            for (int c = 0; c < 2; ++c) {
                CHECK(pipe[l][c].size() >= static_cast<size_t>(frames));
                std::copy(pipe[l][c].begin(), pipe[l][c].begin() + frames, to[c]);
                pipe[l][c].erase(pipe[l][c].begin(), pipe[l][c].begin() + frames);
            }
        };
        const auto fromNotes = [&](E::Layer l, float* left, float* right, int frames) { from(notes, l, left, right, frames); };
        const unsigned all = (1u << E::layerCount) - 1, apart = 1u << E::bass | 1u << E::chords | 1u << E::pad;
        Player alone, player, onBass, onChords, onPad, sum;
        player.engine.setShare(all & ~(1u << E::pad), 0, nullptr, into(notes));
        onBass.engine.setShare(0, 1u << E::bass, fromNotes, into(finished));
        onChords.engine.setShare(0, 1u << E::chords, fromNotes, into(finished));
        onPad.engine.setShare(1u << E::pad, 1u << E::pad, fromNotes, into(finished)); // the Model D
        // the network of the bass's amp, played by two more: one until the middle, the other from there on, which heard something else long before
        Player early, late;
        std::vector<float> networks[2];
        (twice ? onChords : onBass).engine.setNetwork([&](E::Layer l, float* left, float* right, int frames) {
            float* const to[2] = { left, right };
            for (int c = 0; c < 2; ++c) {
                CHECK(l == wide && networks[c].size() >= static_cast<size_t>(frames));
                std::copy(networks[c].begin(), networks[c].begin() + frames, to[c]);
                networks[c].erase(networks[c].begin(), networks[c].begin() + frames);
            }
        });
        // the sum in two halves, the reverb and the room between them, which play before the second half's first block
        Player sends;
        std::map<E::Bus, std::vector<float>> buses[2];
        sends.engine.setShare(0, all & ~apart, [&](E::Layer l, float* left, float* right, int frames) { from(apart >> l & 1u ? finished : notes, l, left, right, frames); }, nullptr);
        sends.engine.setBuses([&](E::Bus bus, float* left, float* right, int frames) {
            float wet[2][BLOCK];
            float* const both[2] = { left, right };
            if (bus != E::Bus::dry) sum.engine.resound(bus, left, right, wet[0], wet[1], frames);
            for (int c = 0; c < 2; ++c) buses[c][bus].insert(buses[c][bus].end(), bus == E::Bus::dry ? both[c] : wet[c], (bus == E::Bus::dry ? both[c] : wet[c]) + frames);
        }, nullptr);
        sum.engine.setShare(0, 0, nullptr, nullptr);
        sum.engine.setBuses(nullptr, [&](E::Bus bus, float* left, float* right, int frames) {
            float* const to[2] = { left, right };
            for (int c = 0; c < 2; ++c) {
                CHECK(buses[c][bus].size() >= static_cast<size_t>(frames));
                std::copy(buses[c][bus].begin(), buses[c][bus].begin() + frames, to[c]);
                buses[c][bus].erase(buses[c][bus].begin(), buses[c][bus].begin() + frames);
            }
        });
        Player* const players[] = { &player, &onBass, &onChords, &onPad, &sends, &sum, &alone };
        for (Player* p : { &early, &late }) p->set(music);
        for (Player* p : players) {
            p->engine.setLimiter(true);
            p->set(music);
            p->transport.play(p->engine.lengthBeats() - 8, 100);
        }
        std::vector<std::vector<float>> played(2);
        btg::Transport::Block block;
        const int blocks = static_cast<int>(2 * bar * RATE) / BLOCK, tail = RATE / BLOCK, middle = blocks / 2;
        const int memory = early.engine.networkMemory(wide), warm = (memory + BLOCK - 1) / BLOCK;
        CHECK(memory > 0 && warm < middle / 2);
        if (!twice) CHECK(early.engine.networkMemory(E::chords) == 0); // a preset
        for (int i = 0; i < blocks + tail; ++i) {
            block = i < blocks ? alone.transport.advance(BLOCK, RATE) : btg::Transport::Block { true, block.beats + block.frames * block.beatsPerFrame, 0.0, BLOCK, block.starts };
            for (Player* p : players) {
                p->engine.render(p->l.data(), p->r.data(), BLOCK, block);
                if (p != &player) continue;
                const float* const left = &notes[wide][0].back() + 1 - BLOCK;
                const float* const right = &notes[wide][1].back() + 1 - BLOCK;
                if (i < middle) early.engine.network(wide, left, right, early.l.data(), early.r.data(), BLOCK);
                if (i < 9 || i >= middle - warm) late.engine.network(wide, left, right, late.l.data(), late.r.data(), BLOCK);
                const Player& now = i < middle ? early : late;
                networks[0].insert(networks[0].end(), now.l.begin(), now.l.end());
                networks[1].insert(networks[1].end(), now.r.begin(), now.r.end());
            }
            for (const auto& [p, out] : { std::pair { &alone, &played[0] }, std::pair { &sum, &played[1] } })
                for (const auto* side : { &p->l, &p->r }) out->insert(out->end(), side->begin(), side->end());
        }
        CHECK(moved == static_cast<size_t>(blocks + tail) * BLOCK * (5 + 3)); // five layers' notes, three layers' sound
        CHECK(rms(played[0], 0, 2) > 0.01);
        CHECK(played[0] == played[1]);
    }

    std::printf("switch: %d failures\n", failures);
    return failures ? 1 : 0;
}
