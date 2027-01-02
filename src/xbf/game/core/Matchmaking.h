#pragma once

#include "xbf/api/Server.h"

// How players get from the small lobby into a room and back: the quick join, the list of rooms and "leave".
namespace xbf::game {
class Room;
}

namespace xbf::game::Matchmaking {

// Waiting for its match to start.
[[nodiscard]] bool isWaiting(Room& room);
// Fewer people play in it than rooms.maxPlayers.
[[nodiscard]] bool hasPlace(Room& room);

enum class Result { Joined, Full, AlreadyThere };

// To play: in a running match in the team with fewer people, from the next life on; whoever was in a team of it gets that
// one back. `spectate`: to watch.
Result enter(Player& player, Room& room, bool spectate);

// The waiting room with the most people that has a place; else the running match with the most people that misses some;
// else an empty waiting room, bomb plant first. Never the one the player is in. Null: there is none.
Room* bestFor(Player const& player);

// Back into the small lobby, without a place being kept. False: there is none, or the player is there already.
bool leave(Player& player);

} // namespace xbf::game::Matchmaking
