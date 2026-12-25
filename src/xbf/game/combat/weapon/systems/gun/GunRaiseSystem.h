#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/GunActor.h"

namespace xbf::game {

// A gun can be fired and reloaded only its raise time after it was taken in hand.
namespace GunRaiseSystem {
void init();
void shutdown();

void startRaise(Player& player, GunActor const& gunActor);
// The item in hand is another one now, by a slot change or in the same slot: ends what the old gun was doing, and raises
// the new one if it is a gun.
void itemChanged(Player& player, ItemStack const& item);
bool isRaised(Player& player);
} // namespace GunRaiseSystem

} // namespace xbf::game
