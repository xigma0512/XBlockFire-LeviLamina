#pragma once

#include "xbf/api/Server.h"

#include <optional>

#include "xbf/game/combat/weapon/actors/entity/grenade/GrenadeActors.h"

#include <memory>

namespace xbf::game {

// systems/grenade/handlers/GrenadeHandler.ts
class GrenadeHandler {
public:
    explicit GrenadeHandler(std::shared_ptr<GrenadeEntityActor> actor);
    virtual ~GrenadeHandler() = default;

    const std::shared_ptr<GrenadeEntityActor> entityActor;

    // Player who threw the grenade (credited with kills). Set by GrenadeSystem when the grenade spawns.
    std::optional<PlayerId> ownerId;

    // Throw sound at the entity location.
    void spawn();
    // Explode sound, then handler + entity removal 3 ticks later. Subclasses call this at the END of their execute().
    virtual void execute();

    // Called once, one tick after spawn (the throwing type is read lazily, see GrenadeSystem): schedules execute()
    // `executeDelay` ticks after the spawn tick. Incendiary grenades have no fuse.
    virtual void startFuse();

protected:
    [[nodiscard]] ActorId entityId() const { return entityActor->entityId; }
};

} // namespace xbf::game
