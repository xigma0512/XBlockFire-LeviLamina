#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeRegistry.h"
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

// BP type_family ["projectile", "grenade"] entities.
bool isGrenadeType(std::string const& typeId) {
    return typeId == "xblockfire:flashbang" || typeId == "xblockfire:smoke_grenade" || typeId == "xblockfire:fragmentation"
        || typeId == "xblockfire:incendiary_grenade";
}

std::optional<GrenadeTypeEnum> grenadeTypeFromId(std::string const& typeId) {
    if (typeId == "xblockfire:flashbang") return GrenadeTypeEnum::Flashbang;
    if (typeId == "xblockfire:smoke_grenade") return GrenadeTypeEnum::SmokeGrenade;
    if (typeId == "xblockfire:fragmentation") return GrenadeTypeEnum::Fragmentation;
    if (typeId == "xblockfire:incendiary_grenade") return GrenadeTypeEnum::IncendiaryGrenade;
    return std::nullopt;
}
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
        std::string typeId = typeIdOf(grenade);
        if (!isGrenadeType(typeId)) return;

        ActorId id = actorIdOf(grenade);

        auto typeProp = prop::nativeInt(grenade, prop::kGrenadeType);
        auto type     = typeProp ? std::optional<GrenadeTypeEnum>((GrenadeTypeEnum)*typeProp) : grenadeTypeFromId(typeId);
        if (!type) return;

        int throwingType = prop::nativeInt(grenade, prop::kGrenadeThrowingType).value_or(0);
        auto handler     = createGrenadeHandler(*type, id, throwingType);
        if (!handler) return;
        handler->ownerId = findThrower(grenade);
        setHandler(id, handler);

        // The thrower's spawn_entity fires set_overhand / set_underhand right after the spawn: read
        // grenade:throwing_type lazily one tick later, then arm the fuse.
        scheduler().run([id] {
            auto h = getHandler(id);
            if (!h) return;
            auto* entity = findActor(id);
            if (!entity || !isValid(entity)) return;
            int tt = prop::nativeInt(*entity, prop::kGrenadeThrowingType).value_or(0);
            h->entityActor->setThrowingType(tt);
            h->startFuse();
        });
    });

    // Handlers of grenades that never execute (despawned by the timer of the behavior pack).
    gSubs.add(events::actorRemoved(), [](ActorId id, std::string const& typeId) {
        if (!isGrenadeType(typeId)) return;
        removeHandler(id);
    });
}

void shutdown() {
    gSubs.clear();
    gGrenades.clear();
}

std::shared_ptr<GrenadeHandler> getHandler(ActorId entityId) {
    auto it = gGrenades.find(entityId);
    return it == gGrenades.end() ? nullptr : it->second;
}

void setHandler(ActorId entityId, std::shared_ptr<GrenadeHandler> handler) { gGrenades[entityId] = std::move(handler); }

void removeHandler(ActorId entityId) {
    gGrenades.erase(entityId);
    GrenadeBounce::forget(entityId);
}

void clearAll() {
    std::vector<ActorId> ids;
    for (auto const& [id, _] : gGrenades) ids.push_back(id);
    for (auto id : ids) {
        if (auto* entity = findActor(id); entity && isValid(entity)) removeEntity(*entity);
        removeHandler(id);
    }
}

} // namespace xbf::game::GrenadeSystem
