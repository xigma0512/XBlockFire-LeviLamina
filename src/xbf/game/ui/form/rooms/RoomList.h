#pragma once

#include "xbf/api/Server.h"

// The list of rooms, for everybody: quick join, and into a room to play or to watch.
namespace xbf::game::RoomList {

void open(Player& player);
// Into the room that suits best. Who comes into a waiting room gets its menu, to choose a team.
void quickJoin(Player& player);

} // namespace xbf::game::RoomList
