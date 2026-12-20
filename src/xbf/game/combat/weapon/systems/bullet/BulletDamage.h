#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

namespace xbf::game {

// systems/bullet/BulletDamage.ts (class DamageSystem)
namespace DamageSystem {
void applyBulletDamage(Player& attacker, Player& target, ItemActor const& gunActor, double hitHeight);
} // namespace DamageSystem

} // namespace xbf::game
