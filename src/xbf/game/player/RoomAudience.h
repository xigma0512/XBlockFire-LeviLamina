#pragma once

#include "xbf/api/Output.h"
#include "xbf/game/util/RoomId.h"

#include <string>
#include <vector>

// All rooms share the world: what can be seen or heard is sent to the players of the one room it belongs to.
namespace xbf::game::RoomAudience {

// The online players of the room who are in this dimension. Pointers are valid for the current tick only.
std::vector<Player*> of(RoomId room, int dimension);

void particle(RoomId room, int dimension, std::string const& id, Vec3 const& at, MolangFloats const& vars = {});
void sound(RoomId room, int dimension, std::string const& id, Vec3 const& at, float volume = 1.0f, float pitch = 1.0f);

} // namespace xbf::game::RoomAudience
