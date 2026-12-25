#pragma once

#include "xbf/api/Server.h"

#include <string>

class Player;

namespace xbf::game::HoldToUse {

// Planting and defusing: the use button is held while the server counts the time and keeps the player in place.
// The items neither slow the player down nor end by themselves, and their use is never cancelled: the client stops for a
// use before the server can refuse it and begins the next one at once, which made players walk in jerks.

// The button is held with this item in the hand, by a living player.
bool isHolding(Player& player, std::string const& itemType);

// Keeps the player in place (looking, jumping and sneaking stay possible) from start() to stop(). Both do nothing when it
// is so already. Reaches the client with a delay of its ping: it still moves for that long.
void start(Player& player);
void stop(PlayerId id);
bool isKeptInPlace(PlayerId id);

} // namespace xbf::game::HoldToUse
