#pragma once

// What the band's plans share: band.cpp makes the one for funk and blues, band_rock.cpp the one for rock, hard rock and pop-punk.
#include "band.h"

namespace btg::detail {

using Steps = std::vector<int>;
using Weights = std::vector<std::pair<int, double>>; // step, weight

extern const Weights GHOSTS; // where a ghost note may stand

bool has(const Steps& list, int step);
void insert(Steps& list, int step); // keeps the list ascending and without doubles
Steps ranked(const Weights& weights, const Steps& without, Rng& rng); // a weighted order: every step's place is drawn once
Steps firstOf(const Steps& ranks, size_t n);
// A part that returns: of the first `used` ranks each moves with the chance `share` to one that is free and not in `blocked`, if there is one.
void moveOwn(Steps& ranks, size_t used, const Steps& blocked, double share, Rng& rng);
int figureId(const std::string& kind); // see BandBar::figure
std::vector<BassStep> patternOf(const std::vector<std::pair<int, std::string>>& tones, int longest); // each tone lasts to the next, at most `longest` steps
// Who ends the phrases of part `n`: sets `end`, `fillBeats` and `pause` of its bars and leaves the strikes to the caller.
void phraseEnds(BandPlan& plan, const Track& track, const std::vector<Section>& sections, size_t n, bool twelve, bool bassFirst, bool strums, const std::string& occurrence, const Rng& rng);

void planRock(BandPlan& plan, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const Rng& rng);

} // namespace btg::detail
