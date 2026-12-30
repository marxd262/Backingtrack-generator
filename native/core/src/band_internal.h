#pragma once

// What the band's plans share: band.cpp makes the one for funk and blues, band_rock.cpp the one for rock, hard rock and pop-punk, band_reggae_country.cpp and band_soft.cpp (psychedelic, dreamy) those two,
// band_funk_blues.cpp the one for funk and blues by the rules 5, band_synth.cpp the one for synthwave, band_ballad.cpp the one for the ballad, band_lofi.cpp the one for LoFi, band_metal.cpp the one for Metal, band_jazz.cpp the one for Jazz.
#include "band.h"

namespace btg::detail {

using Steps = std::vector<int>;
using Weights = std::vector<std::pair<int, double>>; // step, weight
using Tones = std::vector<std::pair<int, std::string>>; // the bass by step and degree

extern const Weights GHOSTS; // where a ghost note may stand
extern const Weights FUNK_BASS, FUNK_GUITAR, OFF_EIGHTHS; // where a player may put strikes of its own
extern const std::array<std::array<const char*, 8>, 4> BLUES_LINES; // the blues bass's lines over two bars, a tone a beat
extern const std::vector<std::pair<std::array<int, 4>, double>> ORDERS; // of the four tones of a broken chord

bool has(const Steps& list, int step);
void insert(Steps& list, int step); // keeps the list ascending and without doubles
Weights evenly(const Steps& steps);
void put(Tones& tones, int step, const std::string& degree); // keeps the list ascending; on a step that has a tone it changes its degree
Steps ranked(const Weights& weights, const Steps& without, Rng& rng); // a weighted order: every step's place is drawn once
Steps firstOf(const Steps& ranks, size_t n);
Steps without(const Steps& list, const Steps& others);
template <typename T> const T& weighted(Rng& rng, const std::vector<std::pair<T, double>>& items) {
    double sum = 0;
    for (const auto& [value, weight] : items) sum += weight;
    double x = rng.next() * sum;
    for (const auto& [value, weight] : items) if ((x -= weight) < 0) return value;
    return items.back().first;
}
// A part that returns: of the first `used` ranks each moves with the chance `share` to one that is free and not in `blocked`, if there is one.
void moveOwn(Steps& ranks, size_t used, const Steps& blocked, double share, Rng& rng);
int figureId(const std::string& kind); // see BandBar::figure
inline size_t more(int low, int high, double complexity, Rng& rng) { int n = low; for (int k = low; k < high; ++k) n += rng.next() < complexity; return static_cast<size_t>(n); }
// a thinner part plays one of its own strikes less, a denser one one more
inline size_t byDensity(size_t own, double density) { return density > 0.5 ? own + 1 : density < -0.4 && own > 0 ? own - 1 : own; }
inline double densityOf(const Track& track, const Section& sec, int bar) { return track.hasForm ? densityAt(sec.resolved, bar) : 0; }
std::vector<BassStep> patternOf(const Tones& tones, int longest); // each tone lasts to the next, at most `longest` steps
// Who ends the phrases of part `n`: sets `end`, `fillBeats` and `pause` of its bars and leaves the strikes to the caller. `drumsInside`: the drums may fill inside the part too.
void phraseEnds(BandPlan& plan, const Track& track, const std::vector<Section>& sections, size_t n, bool twelve, bool bassFirst, bool strums, const std::string& occurrence, const Rng& rng,
                bool drumsInside = true);
void onlyWhoPlays(BandBar& bar, const Track& track); // a layer that is switched off ends nothing

void planRock(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planReggae(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planCountry(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planSoft(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planSynth(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planBallad(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planLofi(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planMetal(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planJazz(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);
void planFunkBlues(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);

} // namespace btg::detail
