#pragma once

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <vector>

class Actor;

// Things dropped by a dead player fly a little way apart instead of lying in one spot.
namespace xbf::game::DropScatter {

// `count` random places on the floor around `feet`, in different directions. Each can be walked to from there: no wall in
// between, no ledge or step up, no water. nullopt where there is no room: the thing stays at the player's position.
std::vector<std::optional<Vec3>> findSpots(Vec3 const& feet, int count);

// Throws an entity that has just been spawned to a place from findSpots(), and puts it there if it ends up elsewhere.
void toss(Actor& entity, Vec3 const& spot);

} // namespace xbf::game::DropScatter
