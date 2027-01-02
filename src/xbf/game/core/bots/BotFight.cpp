#include "xbf/game/core/Room.h"
#include "xbf/game/core/bots/BotFight.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace xbf::game {

namespace {
// How good it is. A match against bots shall be winnable for a new player.
constexpr int    LOOK_INTERVAL  = 3;    // ticks
constexpr double VIEW_COSINE    = 0.34; // 70 degrees to each side
constexpr double SEES_IN_SMOKE  = 3;    // blocks
constexpr double HEARS          = 4;    // blocks, also behind its back
constexpr int    REACTION       = 9;    // ticks, up to twice as long
constexpr double MISS_FIRST     = 0.07; // blocks per block of distance, right after it has seen the enemy
constexpr double MISS_LATER     = 0.022;
constexpr int    AIM_TIME       = 40;   // ticks between the two
constexpr int    AIM_INTERVAL   = 7;    // it aims anew
constexpr double TRACKS         = 2.0;  // ticks it is behind when the enemy moves across its view, or it moves itself
constexpr double AT_HEAD        = 0.2;  // how often, when it sees the chest too
constexpr double CHEST          = 0.7;  // between the feet and the head
constexpr int    SUSPECTS       = 60;   // ticks
constexpr int    LISTENS        = 40;
constexpr double HEARS_WRONG    = 0.15; // blocks per block of distance
constexpr double CROUCH_LOWERS  = 0.35; // its eyes
constexpr double BLIND_MISS     = 1.5;  // blocks to each side: from so far somebody can defuse
constexpr int    LOST_FROM = 6, LOST_TO = 60; // ticks after it has lost sight
constexpr int    ALARM          = 30;   // ticks
constexpr int    NEXT_ALARM     = 90;   // who stands in a fire is hurt all the time

// The spray, with the values of the gun: it shoots on as long as the shots still hit, and then waits.
constexpr double HALF_BODY = 0.35, HALF_HEAD = 0.25; // blocks, what it wants to hit
constexpr double ASIDE       = 0.45; // of the fan: what pulling down does not help against
constexpr double ASTRAY      = 0.6;  // of the random spread
constexpr double PATIENT     = 0.9, HASTY = 1.5; // times the heat that still hits
constexpr double COOLS       = 0.5;  // of that heat, at most: from there it shoots on
constexpr double CONTROL_MIN = 0.35, CONTROL_MAX = 0.95; // of the way up it pulls down: nobody does it perfectly
constexpr double PULLS       = 0.3;  // per tick, of what is missing
constexpr int    STANDS      = 7;    // ticks until the behavior pack counts it as standing (player:is_moving)
constexpr int    HURT        = 20;   // ticks

constexpr int PRIMARY = 0, SECONDARY = 1; // slots

std::uint64_t now() { return scheduler().currentTick(); }
int           between(int from, int to) { return from + (int)(math::random() * (to - from + 1)); }

double from(double least, double most) { return least + math::random() * (most - least); }
double degrees(double radians) { return radians * 180 / std::numbers::pi; }

// Degrees, how far the last shots of a long spray go past.
double missOf(GunConfigType const& gun, bool sneaking) {
    auto widest = ShotSpread::widest(gun, sneaking);
    return ASIDE * widest.fan + ASTRAY * degrees(widest.radians);
}

// The heat up to which a shot still hits something of this size. More than 1: always.
double steadyHeat(GunConfigType const& gun, double distance, double halfSize, bool sneaking) {
    double miss = missOf(gun, sneaking);
    return miss > 0 ? degrees(std::atan2(halfSize, distance)) / miss : std::numeric_limits<double>::max();
}

// A sniper rifle. A shotgun may shoot while it walks, but rather does not.
bool needsStand(GunConfigType const& gun) { return !gun.sprayFan && gun.offset.movement > gun.offset.hipfire; }
bool prefersStand(GunConfigType const& gun) { return !gun.sprayFan && gun.offset.movement > 0.4 * gun.offset.hipfire; }

std::shared_ptr<GunActor> gunIn(Player& bot, int slot) { return ActorManager::getActor(getSlot(bot, slot)); }

// How near it wants to be, blocks.
double reachOf(GunActor const& gun) {
    if (gun.config.fire.bulletSpread > 1) { // most pellets hit, and do the damage of a short distance (BulletDamage.cpp: 7)
        constexpr double MOST = 0.9;
        return std::min(6.0, HALF_BODY / std::tan(MOST * missOf(gun.config, false) * std::numbers::pi / 180));
    }
    if (gun.config.fire.releaseToFire) return 100;
    auto const* product = ShopCatalogLookup::getProduct(gun.config.id);
    return product && product->category == ShopCategoryId::Primary && product->role != GunRole::Near ? 40 : 20;
}

bool canReload(GunActor const& gun) { return combatRules().infiniteSpareAmmo(gun.room) || gun.storageAmmo > 0; }
bool isUseless(GunActor const& gun) { return gun.ammo == 0 && !canReload(gun); }

// Rather the pistol than reloading in front of the enemy, unless they are too far away for it.
int slotToShoot(Player& bot, double distance) {
    auto primary = gunIn(bot, PRIMARY), secondary = gunIn(bot, SECONDARY);
    if (primary && secondary && isUseless(*primary)) return SECONDARY;
    if (primary && secondary && canReload(*primary) && distance > reachOf(*secondary)) return PRIMARY;
    return primary && (primary->ammo > 0 || !secondary || secondary->ammo == 0) ? PRIMARY : SECONDARY;
}

bool isBlinded(Player& bot) { return prop::nativeInt(bot, prop::kFlashGlow).value_or(0) >= 2; }

bool canSee(Player& bot, Player& enemy) {
    Vec3   eye = headLocation(bot), head = headLocation(enemy);
    Vec3   way      = math::sub(head, eye);
    double distance = math::length(way);
    if (distance > HEARS && math::dot(math::normalize(way), viewDirection(bot)) < VIEW_COSINE) return false;
    Vec3 chest = math::add(location(enemy), math::v3(0, 1, 0));
    int  dim   = dimensionOf(bot);
    if (distance > SEES_IN_SMOKE && AreaEffectSystem::isSmokeBetween(dim, eye, head, MemberManager::roomOf(bot))) return false;
    return !isLineBlocked(dim, eye, head) || !isLineBlocked(dim, eye, chest);
}
} // namespace

Player* BotFight::findEnemy(Player& bot) const {
    Player* best         = nullptr;
    double  bestDistance = 0;
    auto    team         = MemberManager::getPlayerTeam(bot);
    if (isBlinded(bot)) return nullptr;
    for (auto* other : MemberManager::getPlayers(MemberManager::roomOf(bot), {.is_alive = true})) {
        if (!MemberManager::isFighting(*other) || MemberManager::getPlayerTeam(*other) == team) continue;
        if (dimensionOf(*other) != dimensionOf(bot) || InvincibilitySystem::isInvincible(*other)) continue;
        double distance = math::distance(location(bot), location(*other));
        if ((best && distance >= bestDistance) || !canSee(bot, *other)) continue;
        best         = other;
        bestDistance = distance;
    }
    return best;
}

bool BotFight::update(Player& bot, bool crouches) {
    Vec3 place = location(bot);
    mStill     = math::distance(place, mPlace) > 0.02 ? 0 : mStill + 1;
    if (auto* enemy = mEnemy ? findPlayer(*mEnemy) : nullptr) {
        // Both of them in the same direction: nothing to follow.
        Vec3 way    = math::sub(location(*enemy), place), step = math::sub(math::sub(location(*enemy), mEnemyPlace), math::sub(place, mPlace));
        Vec3 ahead  = math::normalize(way);
        double most = 0.5; // a teleport, or somebody else
        double side = std::min(most, math::length(math::sub(step, math::scale(ahead, math::dot(step, ahead)))));
        mCrosses   += (side - mCrosses) * 0.2;
        mEnemyPlace = location(*enemy);
    }
    mPlace = place;
    if (now() % LOOK_INTERVAL == std::hash<PlayerId>{}(idOf(bot)) % LOOK_INTERVAL) {
        auto* enemy = findEnemy(bot);
        if (enemy) mLastSeen = location(*enemy);
        if (enemy && mEnemy != idOf(*enemy)) {
            mEnemy      = idOf(*enemy);
            mSince      = now();
            mEnemyPlace = location(*enemy);
            mCrosses    = 0;
            mNextPress  = now() + between(REACTION, 2 * REACTION);
        } else if (!enemy && mEnemy) {
            auto* gone = findPlayer(*mEnemy);
            mLostAt    = gone && MemberManager::isFighting(*gone) ? now() : 0; // or dead
            mLost      = mEnemy;
            mEnemy.reset();
        }
    }
    auto* enemy = mEnemy ? findPlayer(*mEnemy) : nullptr;
    if (!enemy || !MemberManager::isFighting(*enemy)) {
        if (mEnemy) mLostAt = 0; // dead
        mEnemy.reset();
        if (!mBlindly) releaseTrigger(bot);
        mBlindly = false;
        if (now() >= mStandsUp && isSneaking(bot)) simulated::sneak(bot, false);
        return false;
    }
    mBlindly    = false;
    mSuspect    = mLastSeen;
    mSuspectEnd = now() + SUSPECTS;
    aim(bot, *enemy);
    crouch(bot, *enemy, crouches);
    shoot(bot, math::distance(location(bot), location(*enemy)), mAtHead ? HALF_HEAD : HALF_BODY);
    return true;
}

bool BotFight::shootBlindly(Player& bot, Vec3 const& feet) {
    Vec3   chest    = math::add(feet, math::v3(0, 1, 0));
    double distance = math::distance(location(bot), feet);
    auto   gun      = gunIn(bot, slotToShoot(bot, distance));
    if (!gun || isBlinded(bot) || isLineBlocked(dimensionOf(bot), headLocation(bot), chest) || distance > reachOf(*gun)) return false;
    if (now() % AIM_INTERVAL == 0) mMiss = math::v3((math::random() * 2 - 1) * BLIND_MISS, (math::random() - 0.5) * 0.8, (math::random() * 2 - 1) * BLIND_MISS);
    lookAt(bot, math::add(chest, mMiss));
    mBlindly = true;
    shoot(bot, distance, BLIND_MISS);
    return true;
}

void BotFight::aim(Player& bot, Player& enemy) {
    auto seen  = (int)(now() - mSince);
    Vec3 feet  = location(enemy);
    Vec3 head  = headLocation(enemy);
    Vec3 chest = math::lerp(feet, head, CHEST);
    if (seen % AIM_INTERVAL == 0) {
        mMiss   = math::normalize(math::v3(math::random() - 0.5, (math::random() - 0.5) * 0.6, math::random() - 0.5));
        mMiss   = math::scale(mMiss, math::random());
        mAtHead = math::random() < AT_HEAD || isLineBlocked(dimensionOf(bot), headLocation(bot), chest);
    }
    double distance = math::distance(location(bot), feet);
    double miss     = MISS_FIRST + (MISS_LATER - MISS_FIRST) * std::min(1.0, (double)seen / AIM_TIME);
    lookAt(bot, math::add(mAtHead ? head : chest, math::scale(mMiss, miss * distance + TRACKS * mCrosses)));
}

// Pulls down against the spray, a little late and never quite as far as it goes up. Not with a pistol that has settled before
// the next click (shoot()): that shot goes where it looks.
void BotFight::lookAt(Player& bot, Vec3 const& point) {
    auto   gun      = ActorManager::getActor(mainhandItem(bot));
    double distance = math::distance(headLocation(bot), point);
    bool   settles  = gun && gun->config.fire.mode == FireModeEnum::SemiAuto && steadyHeat(gun->config, distance, HALF_BODY, false) < 1;
    double up       = gun && !settles ? BulletSystem::middleOfFan(ShotSpread::of(bot, *gun, gun->heat()).fan) : 0;
    mPull          += (mControl * up - mPull) * PULLS;
    double down     = distance * std::tan(mPull * std::numbers::pi / 180);
    simulated::lookAt(bot, math::sub(point, math::v3(0, down, 0)));
}

void BotFight::shoot(Player& bot, double distance, double halfSize) {
    if (isUsingItem(bot)) {
        auto held = ActorManager::getActor(mainhandItem(bot));
        bool hot  = held && held->config.fire.mode == FireModeEnum::FullyAuto && mHottest < 1 && held->heat() >= mHottest;
        bool dry  = held && held->ammo == 0;
        if (mPressed && now() < mRelease && !hot && !dry) return;
        if (mPressed && held && needsStand(held->config) && mStill < STANDS && !isSneaking(bot)) return; // pushed
        // The trigger, or what it had in the hand: the C4, the defuser or a grenade, which it does not throw then.
        if (!mPressed) simulated::selectSlot(bot, PRIMARY);
        simulated::release(bot);
        if (mPressed) mNextPress = std::max(mNextPress, now() + mPause);
        mPressed = false;
        return;
    }
    if (gunRuntimeState().isReloading(idOf(bot))) return;

    int  slot = slotToShoot(bot, distance);
    auto gun  = gunIn(bot, slot);
    if (!gun) return;
    if (selectedSlot(bot) != slot) return simulated::selectSlot(bot, slot);
    if (gun->ammo == 0) return simulated::drop(bot); // reloads
    if (now() < mNextPress || !GunRaiseSystem::isRaised(bot) || gun->fireCooldownLeft() > 0) return;

    if (distance > 1.5 * reachOf(*gun)) return;
    if (needsStand(gun->config) && mStill < STANDS && !isSneaking(bot)) return;
    bool   clicks = gun->config.fire.mode == FireModeEnum::SemiAuto; // never faster than it settles, but for somebody near
    double steady = steadyHeat(gun->config, distance, halfSize, isSneaking(bot) && !clicks);
    if (steady < 1 && gun->heat() > steady * mCoolest) return; // the next shot would miss
    int hold  = 1;
    int pause = steady < 1 ? between(3, 8) : between(2, 6); // of the finger
    if (gun->config.fire.releaseToFire) hold = between(10, 18); // looks through the scope
    else if (gun->config.fire.mode == FireModeEnum::FullyAuto) hold = between(18, 34);
    mHottest = steady * from(PATIENT, HASTY);
    mCoolest = from(0, COOLS);
    mControl = from(CONTROL_MIN, CONTROL_MAX);
    simulated::use(bot);
    mPressed = true;
    mRelease = now() + hold;
    mPause   = pause;
}

// Not where it could not see over something then.
void BotFight::crouch(Player& bot, Player& enemy, bool crouches) {
    mStandsUp = now() + between(8, 20); // after the fight
    if (isSneaking(bot)) {
        if (!crouches) simulated::sneak(bot, false);
        return;
    }
    if (!crouches || now() < mNextCrouch) return;
    Vec3 eyes = math::sub(headLocation(bot), math::v3(0, CROUCH_LOWERS, 0));
    if (isLineBlocked(dimensionOf(bot), eyes, headLocation(enemy))) mNextCrouch = now() + 20;
    else simulated::sneak(bot, true);
}

std::optional<BotFight::Footing> BotFight::footing(Player& bot) const {
    constexpr int SETTLES = 45;  // steps of 10 ms: as long as it takes to stand still
    constexpr double LESS = 0.75; // of the spray
    auto* enemy = mEnemy ? findPlayer(*mEnemy) : nullptr;
    auto  gun   = ActorManager::getActor(mainhandItem(bot));
    if (!enemy || !gun) return std::nullopt;
    double distance = math::distance(location(bot), location(*enemy));
    double standing = steadyHeat(gun->config, distance, HALF_BODY, false), crouched = steadyHeat(gun->config, distance, HALF_BODY, true);
    return Footing{
        .enemyEyes   = headLocation(*enemy),
        .steady      = standing,
        .stands      = prefersStand(gun->config) && gun->ammo > 0 && gun->fireCooldownLeft() < SETTLES,
        .crouchHelps = gun->config.sprayFan && standing < LESS * crouched,
        .isHurt      = mHurtAt > 0 && now() < mHurtAt + HURT,
    };
}

bool BotFight::isEmpty(Player& bot) const {
    auto primary = gunIn(bot, PRIMARY), secondary = gunIn(bot, SECONDARY);
    if (gunRuntimeState().isReloading(idOf(bot))) return true;
    auto const& gun = primary && !isUseless(*primary) ? primary : secondary;
    return gun && gun->ammo == 0 && canReload(*gun);
}

std::optional<Vec3> BotFight::tooFar(Player& bot) const {
    auto const* enemy = mEnemy ? findPlayer(*mEnemy) : nullptr;
    auto        gun   = ActorManager::getActor(mainhandItem(bot));
    if (!enemy || !gun || math::distance(location(bot), location(*enemy)) <= reachOf(*gun)) return std::nullopt;
    return location(*enemy);
}

void BotFight::releaseTrigger(Player& bot) {
    if (mPressed && isUsingItem(bot)) simulated::release(bot);
    if (mPressed) mNextPress = std::max(mNextPress, now() + mPause);
    mPressed = false;
}

void BotFight::stop(Player& bot) {
    releaseTrigger(bot);
    if (isSneaking(bot)) simulated::sneak(bot, false);
}

std::optional<Vec3> BotFight::lost() const {
    if (mEnemy || mLostAt == 0 || now() < mLostAt + LOST_FROM || now() > mLostAt + LOST_TO) return std::nullopt;
    auto* gone = mLost ? findPlayer(*mLost) : nullptr;
    if (!gone || !MemberManager::isFighting(*gone)) return std::nullopt; // somebody else has killed them
    return mLastSeen;
}

void BotFight::hurtFrom(Vec3 const& place) {
    mHurtAt     = now();
    mSuspect    = place;
    mSuspectEnd = now() + SUSPECTS;
    if (mEnemy || now() < mNextAlarm) return;
    mAlarmEnd  = now() + ALARM;
    mNextAlarm = now() + NEXT_ALARM;
}

bool BotFight::isAlarmed() const { return !mEnemy && now() < mAlarmEnd; }

void BotFight::hears(Player& bot, Vec3 const& place) {
    if (mEnemy || now() < mSuspectEnd) return;
    double wrong = HEARS_WRONG * math::distance(location(bot), place);
    mSuspect     = math::add(place, math::scale(math::v3(math::random() * 2 - 1, 0, math::random() * 2 - 1), wrong));
    mSuspectEnd  = now() + LISTENS;
}

std::optional<Vec3> BotFight::suspect() const {
    if (now() >= mSuspectEnd) return std::nullopt;
    return mSuspect;
}

void BotFight::prepare(Player& bot) {
    if (gunRuntimeState().isReloading(idOf(bot))) return;
    for (int slot : {PRIMARY, SECONDARY}) {
        auto gun = gunIn(bot, slot);
        if (!gun || isUseless(*gun)) continue;
        if (selectedSlot(bot) != slot) return simulated::selectSlot(bot, slot);
        if (gun->ammo * 2 <= gun->config.magazine.ammo && GunRaiseSystem::isRaised(bot)) simulated::drop(bot);
        return;
    }
}

} // namespace xbf::game
