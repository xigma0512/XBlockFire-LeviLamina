#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/WallSounds.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/combat/weapon/systems/knife/KnifeMark.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/player/RoomAudience.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"

#include <algorithm>
#include <numbers>
#include <optional>
#include <unordered_map>

namespace xbf::game::KnifeSystem {

namespace {
// The hitbox is widened a little: a pure ray through a 0.6 wide player at arm's length misses too easily.
constexpr double kHitboxSlack = 0.25;
constexpr const char* kHitSound  = "game.player.attack.strong";
constexpr const char* kMissSound = "game.player.attack.nodamage";
// Swings alternate between two slashes; after a pause this long it starts with the first one again. COMBO_SECONDS in
// tools/rp/gen_gun_anim.py.
constexpr int COMBO_MS = 1000;

struct State {
    TaskId holdTask = kNoTask;
    double nextAt   = 0; // first clock step (fractional) the next attack may happen
    double swungAt  = -1e9; // clock step of the last attack
    bool   back     = false; // it was the second slash
};

Subs                                 gSubs;
std::unordered_map<PlayerId, State>  gStates;

WeaponSettings::Knife const& settings() { return WeaponSettings::get().knife; }

// The closest living enemy whose (slightly widened) hitbox the view ray enters within range, not behind a wall.
Player* findTarget(Player& attacker) {
    int    dim   = dimensionOf(attacker);
    Vec3   eye   = headLocation(attacker);
    Vec3   dir   = math::normalize(viewDirection(attacker));
    double range = settings().range;
    auto   team  = MemberManager::getPlayerTeam(attacker);

    Player* best     = nullptr;
    double  bestDist = range;
    for (auto* other : allPlayers()) {
        if (other == &attacker || dimensionOf(*other) != dim || !MemberManager::sameRoom(attacker, *other)) continue;
        if (!MemberManager::isFighting(*other) || MemberManager::getPlayerTeam(*other) == team) continue;
        if (InvincibilitySystem::isInvincible(*other)) continue;

        Vec3 slack = math::v3(kHitboxSlack, kHitboxSlack, kHitboxSlack);
        AABB body  = hitbox(*other);
        auto t     = rayBox(eye, dir, AABB{math::sub(body.min, slack), math::add(body.max, slack)}, range);
        if (!t || *t > bestDist) continue;
        // Up to the body itself: the wider box sticks out of a door or a fence the player leans against. Where the ray
        // enters the body, or the nearest point of the body when the aim is on the edge of a block just beside it.
        auto isHidden = [&](double distance) {
            Vec3 at = math::add(eye, math::scale(dir, distance));
            return isLineBlocked(dim, eye, math::v3(std::clamp(at.x, body.min.x, body.max.x), std::clamp(at.y, body.min.y, body.max.y), std::clamp(at.z, body.min.z, body.max.z)));
        };
        if (isHidden(rayBox(eye, dir, body, range + 1).value_or(*t)) && isHidden(*t)) continue;
        best     = other;
        bestDist = *t;
    }
    return best;
}

// The swing in first and third person: player:shot_seq, like a shot, so that everything that shows or copies the shots of a
// player shows the swings too. Odd = first slash (upper right to lower left), even = the second one, back again.
void playSwing(Player& player, bool back) {
    int seq = prop::nativeInt(player, prop::kShotSeq).value_or(0) + 1;
    if ((seq % 2 == 0) != back) ++seq;
    prop::setNative(player, prop::kShotSeq, seq % 16);
}

// A white arc swept across the attacker's view (particles/knife_slash.json) the way the knife goes, seen by everyone. The
// particle itself goes from r = -1, u = 1 to r = 1, u = -1.
void playSlash(Player& player, bool back) {
    Vec3 f  = math::normalize(viewDirection(player));
    Vec3 r  = math::cross(f, math::v3(0, 1, 0));
    r       = math::length(r) < 1e-3 ? math::v3(1, 0, 0) : math::normalize(r);
    Vec3 u  = math::normalize(math::cross(r, f));
    Vec3 at = math::add(math::add(headLocation(player), math::scale(f, 0.75)), math::v3(0, -0.12, 0));
    if (back) u = math::scale(u, -1);
    else r = math::scale(r, -1);
    RoomAudience::particle(
        MemberManager::roomOf(player),
        dimensionOf(player),
        "xblockfire:knife_slash",
        at,
        MolangFloats{
            {"variable.rx", r.x}, {"variable.ry", r.y}, {"variable.rz", r.z},
            {"variable.ux", u.x}, {"variable.uy", u.y}, {"variable.uz", u.z},
            {"variable.fx", f.x}, {"variable.fy", f.y}, {"variable.fz", f.z},
        }
    );
}

// The block that a swing without a victim reaches: seen from the eye and within the range, like the victims. Nothing when
// somebody stands in front of it, a teammate for example.
std::optional<BlockHit> findWall(Player& attacker) {
    int  dim = dimensionOf(attacker);
    Vec3 eye = headLocation(attacker), dir = math::normalize(viewDirection(attacker));
    auto wall = getBlockFromRay(dim, eye, dir, (float)settings().range);
    if (!wall) return std::nullopt;
    double distance = math::distance(eye, wall->hitPos);
    for (auto* other : allPlayers()) {
        if (other == &attacker || dimensionOf(*other) != dim || !MemberManager::isFighting(*other) || !MemberManager::sameRoom(attacker, *other)) continue;
        if (rayBox(eye, dir, hitbox(*other), distance)) return std::nullopt;
    }
    return wall;
}

// The two slashes follow the same line there and back; the marks differ a little, as no two cuts are the same.
void markWall(Player& player, BlockHit const& wall, bool back) {
    double degrees = (back ? 24 : 42) + (math::random() * 2 - 1) * 6;
    KnifeMark::spawn(MemberManager::roomOf(player), dimensionOf(player), wall, math::normalize(viewDirection(player)), degrees * std::numbers::pi / 180);
    WallSounds::knife(MemberManager::roomOf(player), dimensionOf(player), wall.hitPos);
}

bool canAttack(Player& player) {
    return MemberManager::isFighting(player) && prop::nativeBool(player, prop::kCanUseItem).value_or(false)
        && ItemRaise::isRaised(player);
}

// One swing if the attack interval has passed. Holding keeps a fractional schedule, so e.g. 3/s does not round every
// interval up.
void trySwing(Player& player) {
    if (!canAttack(player)) return;
    auto&  state  = gStates[idOf(player)];
    double now    = (double)preciseClock::scheduler().currentTick();
    double period = 1000.0 / preciseClock::STEP_MS / settings().attacksPerSecond;
    if (now + 1e-6 < state.nextAt) return;
    double base  = now - state.nextAt < 1.0 ? state.nextAt : now;
    state.nextAt = base + period;

    state.back    = !state.back && now - state.swungAt < (double)preciseClock::steps(COMBO_MS);
    state.swungAt = now;

    Vec3 at = location(player);
    playSwing(player, state.back);
    playSlash(player, state.back);
    if (Player* target = findTarget(player)) {
        RoomAudience::sound(MemberManager::roomOf(player), dimensionOf(player), kHitSound, at);
        DamageSystem::playHitEffect(*target, math::add(location(*target), math::v3(0, 1.2, 0)));
        DamageSystem::applyPlayerDamage(player, *target, settings().damage, "knife");
    } else {
        RoomAudience::sound(MemberManager::roomOf(player), dimensionOf(player), kMissSound, at);
        if (auto wall = findWall(player)) markWall(player, *wall, state.back);
    }
}

void stopHold(PlayerId id) {
    auto it = gStates.find(id);
    if (it == gStates.end() || it->second.holdTask == kNoTask) return;
    preciseClock::scheduler().clearRun(it->second.holdTask);
    it->second.holdTask = kNoTask;
}

void startHold(Player& player) {
    PlayerId id    = idOf(player);
    auto&    state = gStates[id];
    if (state.holdTask != kNoTask) return;
    state.holdTask = preciseClock::scheduler().runInterval(
        [id] {
            Player* p = findPlayer(id);
            if (!p) {
                stopHold(id);
                return;
            }
            auto const* hand = getPlayerHandItem(*p);
            if (!hand || !isKnife(*hand) || !isUsingItem(*p)) {
                stopHold(id);
                return;
            }
            trySwing(*p);
        },
        1
    );
}
} // namespace

bool isKnife(ItemStack const& item) { return typeOf(item) == ItemIds::Knife; }

void init() {
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        if (!isKnife(ev.item)) return;
        trySwing(ev.player);
        startHold(ev.player);
    });
    gSubs.add(events::itemStopUse(), [](Player& player, ItemStack const&, int) { stopHold(idOf(player)); });
    gSubs.add(events::playerLeave(), [](Player& player) {
        PlayerId id = idOf(player);
        stopHold(id);
        gStates.erase(id);
    });
}

void shutdown() {
    gSubs.clear();
    for (auto& [id, state] : gStates)
        if (state.holdTask != kNoTask) preciseClock::scheduler().clearRun(state.holdTask);
    gStates.clear();
}

} // namespace xbf::game::KnifeSystem
