#pragma once

#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

// A green cross where an enemy was killed in a deathmatch. Whoever is wounded and walks into it has full health again, no
// matter which team; for the others it stays. It is gone after a while (match.json).
//
// The entity xblockfire:health_pack is only what the clients see. It has no hitbox, so that nothing can hit it or bump into
// it; who touches it is worked out here.
namespace xbf::game {
class Room;
}

namespace xbf::game::HealthPacks {

void init();
void shutdown();

// `place`: of the death, maybe in the air. Nothing happens when the admin has turned them off, or without a floor below.
// The pack is that of the room: only its players can use it.
void drop(Room& room, Vec3 const& place);

void clearAll(RoomId room);
// Those of all rooms (shutdown).
void clearAll();

} // namespace xbf::game::HealthPacks
