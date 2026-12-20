#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeBounce.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeRegistry.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include <string>
#include <unordered_map>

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
        setHandler(id, handler);

        // The thrower's spawn_entity fires set_overhand / set_underhand right after the spawn: read
        // grenade:throwing_type lazily one tick later (see docs/port-spec/grenades-effects.md section 3), then arm the fuse.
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

    // PORT-FIX: the original leaks handlers of grenades that never execute (BP timer despawn).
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

} // namespace xbf::game::GrenadeSystem
