#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/GunActor.h"

#include "mc/deps/core/math/Vec3.h"
#include "mc/world/phys/AABB.h"

#include <string>

namespace xbf::game {

namespace DamageSystem {
// Teammates (and oneself): nothing hurts them, and bullets go past them.
bool isTeamDamage(Player& attacker, Player& target);
// from: where the attacker stood when the trigger was pulled. targetBox: the hitbox that was hit, which may be an older
// one (LagCompensation). The distance between the two counts.
void applyBulletDamage(
    Player&         attacker,
    Player&         target,
    GunActor const& gunActor,
    Vec3 const&     from,
    Vec3 const&     hitLocation,
    AABB const&     targetBox
);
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
