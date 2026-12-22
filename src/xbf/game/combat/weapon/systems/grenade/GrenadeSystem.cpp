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

#include <string>
#include <unordered_map>
#include <vector>

namespace xbf::game::GrenadeSystem {

namespace {
std::unordered_map<ActorId, std::shared_ptr<GrenadeHandler>> gGrenades;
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

} // namespace

void init() {
    gSubs.add(events::actorSpawn(), [](Actor& grenade) {
        if (!isValid(&grenade)) return;
        ActorId id      = actorIdOf(grenade);
        auto    handler = createHandler(typeIdOf(grenade), id);
        if (!handler) return;
        handler->ownerId  = findThrower(grenade);
        handler->overhand = isOverhand(grenade);
        gGrenades[id]     = handler;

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
