#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

namespace xbf::game {

// systems/bullet/BulletDamage.ts (class DamageSystem)
namespace DamageSystem {
void applyBulletDamage(Player& attacker, Player& target, ItemActor const& gunActor, double hitHeight);
// Armor, health / death event, hit feedback. No damage between teammates.
void applyPlayerDamage(Player& attacker, Player& target, int rawDamage);
} // namespace DamageSystem

} // namespace xbf::game
