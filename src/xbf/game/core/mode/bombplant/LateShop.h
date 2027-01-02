#pragma once

#include "xbf/game/util/RoomId.h"

class Player;

namespace xbf::game::LateShop {

// After the buying phase the shop stays open for LATE_SHOP_TIME, for everyone who has not begun to play yet: it closes
// for good as soon as the player walks away, uses any item but the shop itself (shots, grenades, knife, C4) or dies.
// Buying hands out new guns with full magazines and refills the throwables, so it must never be possible after a shot or
// a throw.
void init();
void shutdown();

// The buying phase is over: starts the time for this player.
void open(RoomId room, Player& player);
// The round of the room is over, or its bomb is planted.
void closeAll(RoomId room);

bool isOpen(Player& player);

} // namespace xbf::game::LateShop
