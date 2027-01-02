#pragma once

#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

// Where players wait. Every room has its own waiting place, and with the small lobby (match.json rooms.lobby) who is in
// no room has one, too: a platform in an empty part of the world.
namespace xbf::game {
class Room;
}

namespace xbf::game::SmallLobby {

// The place of the platform (data/lobby.json) is read, the platform built if there is none yet, and whoever falls off it
// is brought back.
void init();
void shutdown();

// Where who waits in this room stands. Of a room: the world's spawn in the copy of the maps that the room plays on.
[[nodiscard]] Vec3 spawnOf(Room const& room);

} // namespace xbf::game::SmallLobby
