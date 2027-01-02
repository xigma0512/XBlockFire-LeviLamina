#pragma once

#include "xbf/game/core/GameModeEnum.h"

namespace xbf::game {

class Room;

// Opens and closes the rooms beyond the first one.
namespace RoomControl {

// The lowest free room, ready for players. Null: all are open.
Room* open(GameModeEnum gameMode, int gameMapId);
// Ends what runs in it and moves its players into the small lobby, without one into the first room. The first room cannot
// be closed.
void close(Room& room);

} // namespace RoomControl

} // namespace xbf::game
