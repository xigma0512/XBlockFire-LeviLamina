#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/RoomAudience.h"

#include <cmath>

namespace xbf::game::DamageSystem {

namespace {
constexpr double NEAR_DISTANCE         = 7;
constexpr double MEDIUM_DISTANCE       = 20;
constexpr const char* PLAYER_HURT_SOUND_ID = "game.player.hurt";
constexpr const char* PLAYER_HIT_SOUND_ID  = "damage.fallsmall";

DamageDistanceType getDistance(Vec3 const& from, AABB const& box) {
    double distance = math::distance(from, math::v3((box.min.x + box.max.x) / 2, box.min.y, (box.min.z + box.max.z) / 2));
    if (distance <= NEAR_DISTANCE) return DamageDistanceType::Near;
    if (distance <= MEDIUM_DISTANCE) return DamageDistanceType::Medium;
    return DamageDistanceType::Far;
}

// The parts shrink with the hitbox, which is lower while sneaking.
BulletHitPartType getHitPart(double hitHeight, AABB const& box) {
    constexpr double STANDING = 1.8, LEGS_END = 0.85 / STANDING, BODY_END = 1.45 / STANDING;

    double height = std::abs(hitHeight - box.min.y), full = box.max.y - box.min.y;
    if (height <= full * LEGS_END) return BulletHitPartType::Legs;
    if (height <= full * BODY_END) return BulletHitPartType::Body;
    return BulletHitPartType::Head;
}
} // namespace

bool isTeamDamage(Player& attacker, Player& target) {
    return MemberManager::getPlayerTeam(attacker) == MemberManager::getPlayerTeam(target);
}

void applyBulletDamage(
    Player&         attacker,
    Player&         target,
    GunActor const& gunActor,
    Vec3 const&     from,
    Vec3 const&     hitLocation,
    AABB const&     targetBox
) {
    if (isTeamDamage(attacker, target)) return;

    DamageDistanceType distance  = getDistance(from, targetBox);
    BulletHitPartType  hitPart   = getHitPart(hitLocation.y, targetBox);
    bool               headshot  = hitPart == BulletHitPartType::Head;
    playHitEffect(target, hitLocation, headshot);
    applyPlayerDamage(attacker, target, gunActor.config.damage.at(distance).at(hitPart), gunActor.config.id, headshot);
}

void playHitEffect(Player& target, Vec3 const& at, bool headshot) {
    RoomId room = MemberManager::roomOf(target);
    RoomAudience::particle(room, dimensionOf(target), "xblockfire:knife_hit", at);
    if (headshot) RoomAudience::particle(room, dimensionOf(target), "minecraft:critical_hit_emitter", at);
}

void applyPlayerDamage(
    Player&            attacker,
    Player&            target,
    int                rawDamage,
    std::string const& weapon,
    bool               headshot
) {
    if (isTeamDamage(attacker, target)) return;

    int damage = combatRules().applyArmor(target, rawDamage);

    combatRules().countDamage(attacker, target, damage);
    gameEvents::playerHurt().emit({target, attacker, true});
    float current = currentHealth(target);
    if (current - damage > 0) {
        setHealth(target, current - (float)damage);
    } else {
        gameEvents::playerDied().emit(PlayerDiedEvent{idOf(target), actorIdOf(attacker), headshot, weapon});
    }

    addSlowness(target, 5);
    Sound::playOwn(PLAYER_HURT_SOUND_ID, target);
    xbf::applyDamage(target, 0.001f);
    Sound::playOwn(PLAYER_HIT_SOUND_ID, attacker, SoundOptions{.pitch = 2.5f});
}

} // namespace xbf::game::DamageSystem
