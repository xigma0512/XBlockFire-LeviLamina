#pragma once

#include "xbf/game/util/RoomId.h"

// What runs the rooms without an admin (match.json rooms): bots that fill the teams of a running match, the end of a
// match that nobody is left in, and one open room of each mode that can be joined.
namespace xbf::game {
class Room;
}

namespace xbf::game::RoomKeeper {

void init();
void shutdown();

// rooms.autoBots: as many bots as both teams need to have rooms.teamSize, or as many as the bigger team of people. Bots
// that are too many leave when they are not in the fight, or in the buying time. Also right after the teams are drawn.
void fillWithBots(Room& room);
// Nobody is online in it, and nobody's place is kept.
[[nodiscard]] bool isEmpty(Room& room);

} // namespace xbf::game::RoomKeeper
