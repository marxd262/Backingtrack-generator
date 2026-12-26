// The pad's drones (docs/superpowers/specs/2026-12-25-poly-synth-drohne-design.md, round 2): track.jobs.pad `follow` holds the root of each chord,
// `stay` the key's root and its fifth. They lie over the bass, without its track lower, in its place.
#pragma once
#include "generator_internal.h"
#include "track_internal.h"

namespace btg::detail {

struct BandPlan; // band.h

// Up to which step of the i-th bar of section n the band plays: the bar's end, or its stop, as postProcess has it (for parts put on the finished events).
double playsUntil(const Track& track, const std::vector<Section>& sections, size_t n, int i, const Bar& b, const BandPlan& band);

bool playsDrone(const Track& track);
// What the drone reads of a track beside what every song's events come from: the bass switched off, in the state (layers) or by the session (bassOff). Empty without a drone.
std::string droneKey(const Json& track);
// Puts the drone in the place of the pad's notes, on the finished events: every other layer plays what it plays over the pad.
void playDrone(std::vector<Event>& events, const Track& track, const std::vector<Bar>& bars, const std::vector<Section>& sections, const Params& params, const BandPlan& band);

} // namespace btg::detail
