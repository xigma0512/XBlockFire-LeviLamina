#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/phys/AABB.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <unordered_map>

namespace xbf::game::KnifeSystem {

namespace {
// The hitbox is widened a little: a pure ray through a 0.6 wide player at arm's length misses too easily.
constexpr double kHitboxSlack = 0.25;
constexpr const char* kHitSound  = "game.player.attack.strong";
constexpr const char* kMissSound = "game.player.attack.nodamage";

struct State {
    TaskId holdTask = kNoTask;
    double nextAt   = 0; // first tick (fractional) the next attack may happen
};

Subs                                 gSubs;
std::unordered_map<PlayerId, State>  gStates;

WeaponSettings::Knife const& settings() { return WeaponSettings::get().knife; }

bool isFighter(Player& player) {
    if (!MemberManager::includePlayer(player) || !prop::isAlive(player).value_or(false)) return false;
    auto team = MemberManager::getPlayerTeam(player);
    return team == TeamEnum::Attacker || team == TeamEnum::Defender;
}

// Entry distance of a ray into a box, or nullopt (slab test; 0 when the origin is inside).
std::optional<double> rayBox(Vec3 const& o, Vec3 const& d, Vec3 const& mn, Vec3 const& mx, double maxDist) {
    double tmin = 0.0, tmax = maxDist;
    double oo[3] = {o.x, o.y, o.z}, dd[3] = {d.x, d.y, d.z}, lo[3] = {mn.x, mn.y, mn.z}, hi[3] = {mx.x, mx.y, mx.z};
    for (int i = 0; i < 3; ++i) {
        if (std::abs(dd[i]) < 1e-9) {
            if (oo[i] < lo[i] || oo[i] > hi[i]) return std::nullopt;
            continue;
        }
        double t1 = (lo[i] - oo[i]) / dd[i], t2 = (hi[i] - oo[i]) / dd[i];
        if (t1 > t2) std::swap(t1, t2);
        tmin = std::max(tmin, t1);
        tmax = std::min(tmax, t2);
        if (tmin > tmax) return std::nullopt;
    }
    return tmin;
}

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
        if (!other || other == &attacker || dimensionOf(*other) != dim) continue;
        if (!isFighter(*other) || MemberManager::getPlayerTeam(*other) == team) continue;
        if (InvincibilitySystem::isInvincible(*other)) continue;

        AABB const& box = other->getAABB();
        Vec3        mn  = math::sub(box.min, math::v3(kHitboxSlack, kHitboxSlack, kHitboxSlack));
        Vec3        mx  = math::add(box.max, math::v3(kHitboxSlack, kHitboxSlack, kHitboxSlack));
        auto        t   = rayBox(eye, dir, mn, mx, range);
        if (!t || *t > bestDist) continue;
        if (*t > 0 && isLineBlocked(dim, eye, math::add(eye, math::scale(dir, *t)))) continue;
        best     = other;
        bestDist = *t;
    }
    return best;
}

// A white arc swept across the attacker's view (particles/knife_slash.json), seen by everyone.
void playSlash(Player& player) {
    Vec3 f  = math::normalize(viewDirection(player));
    Vec3 r  = math::cross(f, math::v3(0, 1, 0));
    r       = math::length(r) < 1e-3 ? math::v3(1, 0, 0) : math::normalize(r);
    Vec3 u  = math::normalize(math::cross(r, f));
    Vec3 at = math::add(math::add(headLocation(player), math::scale(f, 0.75)), math::v3(0, -0.12, 0));
    spawnParticle(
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

void playHit(Player& target) {
    Vec3 chest = math::add(location(target), math::v3(0, 1.2, 0));
    spawnParticle(dimensionOf(target), "xblockfire:knife_hit", chest);
    spawnParticle(dimensionOf(target), "minecraft:critical_hit_emitter", chest);
}

bool canAttack(Player& player) {
    return isFighter(player) && prop::nativeBool(player, prop::kCanUseItem).value_or(false);
}

// One swing if the attack interval has passed. Holding keeps a fractional schedule so 3/s really is 3 per 20 ticks
// (7, 7, 6 ticks) instead of rounding every interval up.
void trySwing(Player& player) {
    if (!canAttack(player)) return;
    auto&  state  = gStates[idOf(player)];
    double now    = (double)scheduler().currentTick();
    double period = 20.0 / settings().attacksPerSecond;
    if (now + 1e-6 < state.nextAt) return;
    double base  = now - state.nextAt < 1.0 ? state.nextAt : now;
    state.nextAt = base + period;

    Vec3 at = location(player);
    playSlash(player);
    if (Player* target = findTarget(player)) {
        Sound::playAt(kHitSound, dimensionOf(player), at);
        playHit(*target);
        DamageSystem::applyPlayerDamage(player, *target, settings().damage);
    } else {
        Sound::playAt(kMissSound, dimensionOf(player), at);
    }
}

void stopHold(PlayerId id) {
    auto it = gStates.find(id);
    if (it == gStates.end() || it->second.holdTask == kNoTask) return;
    scheduler().clearRun(it->second.holdTask);
    it->second.holdTask = kNoTask;
}

void startHold(Player& player) {
    PlayerId id    = idOf(player);
    auto&    state = gStates[id];
    if (state.holdTask != kNoTask) return;
    state.holdTask = scheduler().runInterval(
        [id] {
            Player* p = findPlayer(id);
            if (!p) {
                stopHold(id);
                return;
            }
            auto const* hand = getPlayerHandItem(*p);
            if (!hand || !isKnife(*hand) || p->getItemUseDuration() <= 0) {
                stopHold(id);
                return;
            }
            trySwing(*p);
        },
        1
    );
}
} // namespace

bool isKnife(ItemStack const& item) { return typeOf(item) == KNIFE_ITEM_ID; }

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
        if (state.holdTask != kNoTask) scheduler().clearRun(state.holdTask);
    gStates.clear();
}

} // namespace xbf::game::KnifeSystem
