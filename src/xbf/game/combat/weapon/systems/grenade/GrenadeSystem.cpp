#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Flashbang.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/Fragmentation.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h"
#include "xbf/game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <cmath>
#include <numbers>
#include <string>
#include <unordered_map>
#include <vector>

namespace xbf::game::GrenadeSystem {

namespace {
std::unordered_map<ActorId, std::shared_ptr<GrenadeHandler>> gGrenades;
std::unordered_map<PlayerId, std::uint64_t>                  gLastJump; // tick
Subs                                                          gSubs;

constexpr GrenadeConfig kFlashbang{"xblockfire.throwing_flash", "xblockfire.flash_explode", "xblockfire.flash_bounce", 40, 20};
constexpr GrenadeConfig kSmoke{"xblockfire.throwing_smoke", "xblockfire.smoke_explode", "xblockfire.smoke_bounce", 70, 40};
constexpr GrenadeConfig kFragmentation{"xblockfire.throwing_frag", "xblockfire.frag_explode", "xblockfire.frag_bounce", 40, 20};
constexpr GrenadeConfig kIncendiary{"xblockfire.throwing_inc", "xblockfire.inc_explode", "xblockfire.inc_bounce", 0, 0};

// nullptr when the entity is not a grenade
std::shared_ptr<GrenadeHandler> createHandler(std::string const& typeId, ActorId id) {
    if (typeId == "xblockfire:flashbang") return std::make_shared<FlashbangHandler>(id, kFlashbang);
    if (typeId == "xblockfire:smoke_grenade") return std::make_shared<SmokeGrenadeHandler>(id, kSmoke);
    if (typeId == "xblockfire:fragmentation") return std::make_shared<FragmentationHandler>(id, kFragmentation);
    if (typeId == "xblockfire:incendiary_grenade") return std::make_shared<IncendiaryGrenadeHandler>(id, kIncendiary);
    return nullptr;
}

bool isOverhand(Actor const& grenade) { return prop::nativeInt(grenade, prop::kGrenadeThrowingType).value_or(0) == 0; }

// The grenade is spawned by the thrower's minecraft:spawn_entity component at the thrower's position, which sets
// no projectile owner: fall back to the closest living room member within a few blocks of the spawn point.
std::optional<PlayerId> findThrower(Actor& grenade) {
    if (auto* owner = grenade.getPlayerOwner()) return idOf(*owner);
    constexpr double MAX_DISTANCE = 3.0;
    Vec3    at      = location(grenade);
    Player* best    = nullptr;
    double  bestDst = MAX_DISTANCE;
    for (auto* p : MemberManager::getPlayers({.is_alive = true})) {
        if (dimensionOf(*p) != dimensionOf(grenade)) continue;
        double d = math::distance(location(*p), at);
        if (d <= bestDst) {
            bestDst = d;
            best    = p;
        }
    }
    if (!best) return std::nullopt;
    return idOf(*best);
}

bool jumpedJustNow(PlayerId const& player) {
    constexpr int WINDOW = 16; // ticks: a jump takes 12, and the grenade appears 3 to 4 after the button is released
    auto          jump   = gLastJump.find(player);
    return jump != gLastJump.end() && scheduler().currentTick() - jump->second <= WINDOW;
}

// A grenade flies a little above the crosshair, clearly more in a jump, at the same speed. Less and less towards straight
// up, so that a high throw stays one.
void tiltUp(Actor& grenade, std::optional<PlayerId> const& thrower) {
    constexpr double TILT = 5.0, JUMP_TILT = 15.0; // degrees, for a level throw
    double           tilt = thrower && jumpedJustNow(*thrower) ? JUMP_TILT : TILT;

    Vec3   v     = velocity(grenade);
    double level = std::hypot(v.x, v.z), speed = math::length(v);
    if (level < 1e-3) return;
    constexpr double RIGHT_ANGLE = std::numbers::pi / 2;
    double           pitch       = std::atan2(v.y, level);
    pitch += tilt / 90.0 * (RIGHT_ANGLE - std::abs(pitch));
    double flat = speed * std::cos(pitch) / level;
    setVelocity(grenade, math::v3(v.x * flat, speed * std::sin(pitch), v.z * flat));
}

} // namespace

void init() {
    gSubs.add(events::playerJump(), [](Player& player) { gLastJump[idOf(player)] = scheduler().currentTick(); });
    gSubs.add(events::playerLeave(), [](Player& player) { gLastJump.erase(idOf(player)); });
    gSubs.add(events::actorSpawn(), [](Actor& grenade) {
        if (!isValid(&grenade)) return;
        ActorId id      = actorIdOf(grenade);
        auto    handler = createHandler(typeIdOf(grenade), id);
        if (!handler) return;
        handler->ownerId  = findThrower(grenade);
        handler->overhand = isOverhand(grenade);
        gGrenades[id]     = handler;
        tiltUp(grenade, handler->ownerId);

        // The thrower's spawn_entity fires set_overhand / set_underhand right after the spawn: read
        // grenade:throwing_type lazily one tick later, then arm the fuse.
        scheduler().run([id] {
            auto h = getHandler(id);
            if (!h) return;
            auto* entity = findActor(id);
            if (!entity || !isValid(entity)) return;
            h->overhand = isOverhand(*entity);
            h->startFuse();
        });
    });

    // Handlers of grenades that never execute (despawned by the timer of the behavior pack).
    gSubs.add(events::actorRemoved(), [](ActorId id, std::string const&) { removeHandler(id); });
}

void shutdown() {
    gSubs.clear();
    gGrenades.clear();
    gLastJump.clear();
}

std::shared_ptr<GrenadeHandler> getHandler(ActorId entityId) {
    auto it = gGrenades.find(entityId);
    return it == gGrenades.end() ? nullptr : it->second;
}

void removeHandler(ActorId entityId) { gGrenades.erase(entityId); }

void clearAll() {
    std::vector<ActorId> ids;
    for (auto const& [id, _] : gGrenades) ids.push_back(id);
    for (auto id : ids) {
        if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
        removeHandler(id);
    }
}

} // namespace xbf::game::GrenadeSystem
