// Arpeggio and sequence (docs/superpowers/plans/2026-12-26-sequence.md): track.jobs.bass and .lead `seq8` and `seq16` play one bar's fixed pattern over every
// chord, in eighths or sixteenths, as a sequencer does.
#pragma once
#include "generator_internal.h"
#include "track_internal.h"

namespace btg::detail {

struct BandPlan; // band.h

// Puts the sequences in the place of the bass' and the lead's notes, on the finished events: every other layer plays what it plays without them.
void playSequences(std::vector<Event>& events, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const BandPlan& band);

} // namespace btg::detail
