#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

#include "mc/deps/core/math/Vec3.h"

#include <string>

namespace xbf::game {

// systems/bullet/BulletDamage.ts (class DamageSystem)
namespace DamageSystem {
void applyBulletDamage(Player& attacker, Player& target, ItemActor const& gunActor, Vec3 const& hitLocation, double targetFeetHeight);
// Armor, health / death event, hit feedback. No damage between teammates.
// weapon: id for the kill feed (see PlayerDiedEvent).
void applyPlayerDamage(
    Player&            attacker,
    Player&            target,
    int                rawDamage,
    std::string const& weapon,
    bool               headshot = false
);
// Red burst where a bullet or the knife hit the target; head hits also show the vanilla critical hit effect.
void playHitEffect(Player& target, Vec3 const& at, bool headshot = false);
} // namespace DamageSystem

} // namespace xbf::game
