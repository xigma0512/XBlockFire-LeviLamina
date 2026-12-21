#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

#include "mc/deps/core/math/Vec3.h"

namespace xbf::game {

// systems/bullet/BulletDamage.ts (class DamageSystem)
namespace DamageSystem {
void applyBulletDamage(Player& attacker, Player& target, ItemActor const& gunActor, Vec3 const& hitLocation);
// Armor, health / death event, hit feedback. No damage between teammates.
void applyPlayerDamage(Player& attacker, Player& target, int rawDamage, bool headshot = false);
// Red burst where a bullet or the knife hit the target.
void playHitEffect(Player& target, Vec3 const& at);
} // namespace DamageSystem

} // namespace xbf::game
