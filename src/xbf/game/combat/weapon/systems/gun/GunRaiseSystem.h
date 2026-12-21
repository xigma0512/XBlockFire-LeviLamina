#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

namespace xbf::game {

// systems/gun/GunRaiseSystem.ts
namespace GunRaiseSystem {
void init();
void shutdown();

void startRaise(Player& player, ItemActor const& gunActor);
bool isRaised(Player& player);
void cleanupPlayer(PlayerId playerId);
} // namespace GunRaiseSystem

} // namespace xbf::game
