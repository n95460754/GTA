// Shared AI driving helpers (used by traffic, police and emergency services).
#pragma once
#include "../Game/World.h"

namespace tw {

// Follow the road graph in the right-hand lane. If goal != nullptr, turns are chosen to approach
// the goal (pursuit / dispatch); otherwise turns are random (ambient traffic).
void aiDriveRoad(World& w, Vehicle& v, float dt, float cruise, bool obeySignals, const Vec3* goal);
// Steer straight at a point with obstacle braking (used for the last meters of a pursuit).
void aiSteerTo(World& w, Vehicle& v, const Vec3& target, float desiredSpeed, float dt);
VehicleClass pickTrafficClass(District d, Rng& rng, float hour);
void placeOnSegment(World& w, Vehicle& v, int from, int to, float along);

}  // namespace tw
