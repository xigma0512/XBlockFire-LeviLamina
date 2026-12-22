#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/GunActor.h"

namespace xbf::game {

// A gun can be fired and reloaded only its raise time after it was taken in hand.
namespace GunRaiseSystem {
void init();
void shutdown();

void startRaise(Player& player, GunActor const& gunActor);
bool isRaised(Player& player);
} // namespace GunRaiseSystem

} // namespace xbf::game
