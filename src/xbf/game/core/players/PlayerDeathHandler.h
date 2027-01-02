#pragma once

#include "xbf/game/util/RoomId.h"

class Player;

namespace xbf::game {

// Carries out the deaths: those by our weapons at once, those that the engine reports (a fall, /kill) a few ticks later
// or as soon as the player has respawned. Those are the kill of the enemy who hurt the player last, for ten seconds.
namespace PlayerDeathHandler {

void init();
void shutdown();

// Before a new round or match of the room is set up: whoever has died until now has died in the old one, and what they
// were hurt by before does not earn a kill any more.
void finishRound(RoomId room);
// Counts a death of this player that is still waiting, and forgets who hit them: they are about to leave the room.
void countNow(Player& player);

} // namespace PlayerDeathHandler

} // namespace xbf::game
