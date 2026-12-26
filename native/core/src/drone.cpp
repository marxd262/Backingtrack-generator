#include "drone.h"

#include "band.h"
#include "profiles.h"

#include <algorithm>
#include <cmath>

namespace btg::detail {

namespace {

constexpr double ROOT = 0.75, SIDE = 0.35; // one tone about as loud as the pad's chord; the fifth, and a wide pad's octave
constexpr double ROUGH = 0.5;             // a root that rubs
constexpr int OVER_BASS = 45, AS_BASS = 28; // the root lies in the octave from here
constexpr double BESIDE_BASS = 0.65;        // over the bass a root below 120 Hz leaves it the room there

int placed(int pc, int low) { return low + ((pc - low) % 12 + 12) % 12; }

// a tone of the chord a semitone above, or a semitone below without the tone being the chord's own
bool rubs(const Chord& chord, int pc) {
    bool above = false, below = false, own = false;
    for (const int m : chordTones(chord, 3)) {
        const int over = ((m - pc) % 12 + 12) % 12;
        above |= over == 1;
        below |= over == 11;
        own |= over == 0;
    }
    return above || (below && !own);
}

std::string jobOf(const Track& track) {
    const auto found = track.jobs.find("pad");
    return found == track.jobs.end() ? "pad" : found->second;
}

} // namespace

double playsUntil(const Track& track, const std::vector<Section>& sections, size_t n, int i, const Bar& b, const BandPlan& band) {
    double until = b.steps;
    if (track.hasForm && n + 1 < sections.size() && sections[n + 1].resolved.transition == "stop" && i == sections[n].bars - 1) until -= b.sub * std::min(track.pauses >= 0.6 ? 2 : 1, b.beats - 1);
    const BandBar* plan = band.at(b.index);
    return plan && plan->end == "stop" ? std::min(until, 12.0) : until;
}

bool playsDrone(const Track& track) { const std::string job = jobOf(track); return job == "follow" || job == "stay"; }

std::string droneKey(const Json& track) {
    const Json* jobs = member(track, "jobs");
    const Json* job = jobs != nullptr ? member(*jobs, "pad") : nullptr;
    if (job == nullptr || (*job != "follow" && *job != "stay")) return "";
    const Json* layers = member(track, "layers");
    const Json* bass = layers != nullptr ? member(*layers, "bass") : nullptr;
    return track.contains("bassOff") || (bass != nullptr && !truthy(*bass)) ? "as bass" : "";
}

void playDrone(std::vector<Event>& events, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const BandPlan& band) {
    if (!track.layer("pad") || !playsDrone(track)) return;
    std::erase_if(events, [](const Event& e) { return e.layer == "pad"; });
    const bool stays = jobOf(track) == "stay", wide = params.padWidth > 0.6;
    const int low = track.layer("bass") && !track.bassOff ? OVER_BASS : AS_BASS, key = noteToPc(track.keyRoot);
    using Tones = std::vector<std::pair<int, double>>; // MIDI and velocity
    const auto over = [&](const Chord& chord) {
        const int root = placed(stays ? key : noteToPc(chord.root), low);
        Tones out { { root, (stays && rubs(chord, key) ? ROOT * ROUGH : ROOT) * (low == OVER_BASS && root < 47 ? BESIDE_BASS : 1) } };
        if (stays ? !rubs(chord, (key + 7) % 12) : wide) out.push_back({ root + (stays ? 7 : 12), SIDE });
        return out;
    };
    int before = 127; // the last strike's root
    for (size_t n = 0; n < sections.size(); ++n) {
        const Section& sec = sections[n];
        if (!track.hasForm && !sec.plays("pad")) continue; // a song without a form builds itself up layer by layer
        for (int i = 0; i < sec.bars; ++i) {
            const Bar& b = bars[static_cast<size_t>(sec.start + i)];
            const double until = playsUntil(track, sections, n, i, b, band);
            const double gain = track.hasForm ? std::pow(10.0, std::min(0.0, levelAt(sec.resolved, i)) / 20) : 1;
            const auto hold = [&](Tones tones, double from, double to) {
                // the synth slides to each tone from the nearest one that lies, in this order: over a rising root the upper tone goes first, else the root takes its place
                if (tones[0].first > before) std::reverse(tones.begin(), tones.end());
                before = std::min_element(tones.begin(), tones.end())->first;
                for (const auto& [midi, vel] : tones) {
                    Event e;
                    e.t = r6(b.start + from * b.stepSec);
                    e.bar = b.index;
                    e.beat = from / b.sub;
                    e.type = Event::Type::note;
                    e.layer = "pad";
                    e.midi = midi;
                    e.vel = roundVel(vel * gain);
                    e.dur = r6((to < b.steps ? b.start + to * b.stepSec : b.end) - e.t);
                    events.push_back(e);
                }
            };
            const Tones first = over(b.chord), second = b.changeStep >= 0 ? over(b.second) : first;
            if (first == second || b.changeStep >= until) hold(first, 0, until);
            else { hold(first, 0, b.changeStep); hold(second, b.changeStep, until); }
        }
    }
    sortByTime(events);
}

} // namespace btg::detail
