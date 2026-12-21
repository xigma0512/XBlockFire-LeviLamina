#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/CombatHooks.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/gun/GunDamageComponent.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/media/Sound.h"

#include <cmath>

namespace xbf::game::DamageSystem {

namespace {
constexpr double NEAR_DISTANCE         = 7;
constexpr double MEDIUM_DISTANCE       = 20;
constexpr const char* PLAYER_HURT_SOUND_ID = "game.player.hurt";
constexpr const char* PLAYER_HIT_SOUND_ID  = "damage.fallsmall";

bool isTeamDamage(Player& attacker, Player& target) {
    return MemberManager::getPlayerTeam(attacker) == MemberManager::getPlayerTeam(target);
}

DamageDistanceType getDistance(Player& attacker, Player& target) {
    double distance = math::distance(location(attacker), location(target));
    if (distance <= NEAR_DISTANCE) return DamageDistanceType::Near;
    if (distance <= MEDIUM_DISTANCE) return DamageDistanceType::Medium;
    return DamageDistanceType::Far;
}

BulletHitPartType getHitPart(Player& target, double hitHeight) {
    double targetFeetHeight = location(target).y;

    double height = std::abs(hitHeight - targetFeetHeight);

    if (height <= 0.85) return BulletHitPartType::Legs;
    if (height <= 1.45) return BulletHitPartType::Body;
    return BulletHitPartType::Head;
}
} // namespace

void applyBulletDamage(Player& attacker, Player& target, ItemActor const& gunActor, Vec3 const& hitLocation) {
    if (isTeamDamage(attacker, target)) return;

    auto* damageComp = gunActor.getComponent<GunDamageComponent>();
    if (!damageComp) return;

    DamageDistanceType distance  = getDistance(attacker, target);
    BulletHitPartType  hitPart   = getHitPart(target, hitLocation.y);
    bool               headshot  = hitPart == BulletHitPartType::Head;
    playHitEffect(target, hitLocation, headshot);
    applyPlayerDamage(attacker, target, damageComp->at(distance).at(hitPart), gunActor.typeId, headshot);
}

void playHitEffect(Player& target, Vec3 const& at, bool headshot) {
    spawnParticle(dimensionOf(target), "xblockfire:knife_hit", at);
    if (headshot) spawnParticle(dimensionOf(target), "minecraft:critical_hit_emitter", at);
}

void applyPlayerDamage(
    Player&            attacker,
    Player&            target,
    int                rawDamage,
    std::string const& weapon,
    bool               headshot
) {
    if (isTeamDamage(attacker, target)) return;

    int damage = applyArmorReduction(target, rawDamage);

    MatchStats::addDamage(attacker, target, damage);
    float current = currentHealth(target);
    if (current - damage > 0) {
        setHealth(target, current - (float)damage);
    } else {
        gameEvents::playerDied().emit(PlayerDiedEvent{idOf(target), actorIdOf(attacker), headshot, weapon});
    }

    addEffect(target, "slowness", 5, 0, false);
    Sound::playTo(PLAYER_HURT_SOUND_ID, target);
    xbf::applyDamage(target, 0.001f, DamageCause::Override);
    Sound::playTo(PLAYER_HIT_SOUND_ID, attacker, SoundOptions{.pitch = 2.5f});
}

} // namespace xbf::game::DamageSystem
