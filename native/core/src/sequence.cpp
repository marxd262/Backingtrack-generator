#include "sequence.h"

#include "band.h"
#include "drone.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace btg::detail {

namespace {

// The patterns with their weights: the numbers of synth-pop artists that play them (C:\dev\song-study, seq-bass.txt, seq-arp.txt), the last of each list my own.
// The lead: places among the chord's tones upwards. The bass: r root, o octave, 5 fifth, s seventh; - the tone goes on, . rest.
struct Pattern { std::string steps; int weight; };
const std::vector<Pattern> LEAD { { "01234321", 6 }, { "0123", 4 }, { "3210", 4 }, { "012", 2 } };
const std::vector<Pattern> BASS_8 { { "rorororo", 7 }, { "rrrrrrrr", 6 }, { "rr5rorso", 3 } };
const std::vector<Pattern> BASS_16 { { "r-oor-oor-oor-oo", 5 }, { "r-rrr-rrr-rrr-rr", 3 }, { "rrrrrrrrrrrrrrrr", 4 }, { "r.ror.srr.ro5.so", 3 } };
const std::vector<Pattern> GALLOPS { BASS_16[0], BASS_16[1] }, MACHINE { BASS_16[2], BASS_16[3] }; // of synthwave's ways
constexpr int BASS_LOW = 28, LEAD_LOW = 64; // the bass' root lies in the octave from E1, so that its octave always fits; the lead's lowest tone from E4 (the counted ones: about MIDI 70 in the middle)

const std::string& roll(const std::vector<Pattern>& list, Rng rng) {
    int sum = 0;
    for (const Pattern& p : list) sum += p.weight;
    double draw = rng.next() * sum;
    for (const Pattern& p : list) if ((draw -= p.weight) < 0) return p.steps;
    return list.back().steps;
}

int bassTone(char what, const Chord& chord, const std::vector<int>& scale) {
    const int pc = noteToPc(chord.root), root = BASS_LOW + ((pc - BASS_LOW) % 12 + 12) % 12;
    const std::vector<int> tones = chordTones(chord, 3);
    const auto among = [&](int from, int to) { for (const int m : tones) if (m - tones[0] >= from && m - tones[0] <= to) return m - tones[0]; return 0; };
    if (what == '5') { const int fifth = among(6, 8); return root + (fifth ? fifth : 7); }
    if (what == 's') { // the chord's seventh (or sixth), else the minor one if the key has it, else the octave
        const int seventh = among(9, 11);
        return root + (seventh ? seventh : std::find(scale.begin(), scale.end(), (pc + 10) % 12) != scale.end() ? 10 : 12);
    }
    return root + (what == 'o' ? 12 : 0);
}

int leadTone(int place, const Chord& chord) { // the chord's tones upwards from LEAD_LOW: a change of chord moves each place to a near tone
    std::set<int> pcs;
    for (const int m : chordTones(chord, 3)) pcs.insert(m % 12);
    if (pcs.size() < 3) place %= 3; // a power chord: root, fifth and octave, else it climbs two octaves
    int m = LEAD_LOW;
    for (;; ++m) if (pcs.count(m % 12) && place-- == 0) return m;
}

} // namespace

void playSequences(std::vector<Event>& events, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const BandPlan& band) {
    const std::vector<int> scale = modePcs(track.keyRoot, track.keyMode);
    bool any = false;
    for (const char* name : { "bass", "lead" }) {
        const std::string layer = name;
        const auto found = track.jobs.find(layer);
        if (!track.layer(layer) || found == track.jobs.end() || (found->second != "seq8" && found->second != "seq16")) continue;
        any = true;
        const bool bass = layer == "bass", eighths = found->second == "seq8";
        std::vector<bool> plays(bars.size(), !bass); // the bass rests in the bars it rests in without the sequence
        for (const Event& e : events) if (e.layer == layer && e.type == Event::Type::note) plays[static_cast<size_t>(e.bar)] = true;
        std::erase_if(events, [&](const Event& e) { return e.layer == layer; });
        const Rng rng = Rng(track.seed).fork("sequence:" + layer);
        const BandWay way = band ? band.bars.front().way : BandWay::none;
        const std::string& steps = roll(!bass ? LEAD : eighths && bars[0].sub == 4 ? BASS_8 : way == BandWay::galloping ? GALLOPS : way == BandWay::machine ? MACHINE : BASS_16, rng);
        const auto at = [&](const Bar& b, int s) { // what the pattern has at a step of the bar, begun anew with every bar
            const int unit = b.sub == 4 && eighths ? 2 : 1;
            if (s % unit) return '-';
            if (bass && b.sub == 3) return steps[static_cast<size_t>(s / 3 % 4 * 4 + (s % 3 ? s % 3 + 1 : 0))]; // in triplets the first, third and fourth of the beat
            return steps[static_cast<size_t>(s / unit) % steps.size()];
        };
        const double loud = bass ? (eighths ? 0.87 : 0.83) : 0.9 * (0.55 + 0.25 * params.drive); // the bass a little under its line's 0.95: it plays without a gap (+1 to +3 LU at the same stroke)
        for (size_t n = 0; n < sections.size(); ++n) {
            const Section& sec = sections[n];
            if (!sec.plays(layer)) continue;
            for (int i = 0; i < sec.bars; ++i) {
                const Bar& b = bars[static_cast<size_t>(sec.start + i)];
                if (!plays[static_cast<size_t>(b.index)]) continue;
                const int until = static_cast<int>(playsUntil(track, sections, n, i, b, band));
                const double gain = track.hasForm ? std::pow(10.0, std::min(0.0, levelAt(sec.resolved, i)) / 20) : 1;
                const auto time = [&](int s) { return s < b.steps ? b.start + s * b.stepSec + stepShift(b, s, params.swing) : b.end; };
                for (int s = 0; s < until; ++s) {
                    const char what = at(b, s);
                    if (what == '-' || what == '.') continue;
                    int next = s + 1;
                    while (next < until && at(b, next) == '-') ++next;
                    Event e;
                    e.t = r6(time(s));
                    e.bar = b.index;
                    e.beat = static_cast<double>(s) / b.sub;
                    e.type = Event::Type::note;
                    e.layer = layer;
                    e.midi = bass ? bassTone(what, chordAt(b, s), scale) : leadTone(what - '0', chordAt(b, s));
                    e.art = "step"; // the Model D's glide keeps out of its way
                    e.vel = roundVel(loud * gain * (s % b.sub == 0 ? 1 : b.sub == 4 && s % 2 ? 0.78 : 0.88));
                    e.dur = r6((time(next) - time(s)) * (bass ? 0.9 : 0.8));
                    events.push_back(e);
                }
            }
        }
    }
    if (any) sortByTime(events);
}

} // namespace btg::detail
