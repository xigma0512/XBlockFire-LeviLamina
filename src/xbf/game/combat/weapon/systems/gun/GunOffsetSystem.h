#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

namespace xbf::game {

// systems/gun/GunOffsetSystem.ts
double getPlayerGunOffset(Player& player, ItemActor const& gunActor);

} // namespace xbf::game
