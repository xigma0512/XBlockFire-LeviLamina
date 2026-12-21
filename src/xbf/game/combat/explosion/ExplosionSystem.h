#pragma once

#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

namespace xbf::game {

// explosion/ExplosionSystem.ts
struct ExplosionSystemOptions {
    int                        dimension = 0; // dimension id
    Vec3                       location;
    double                     radius    = 0;
    double                     minDamage = 0;
    double                     maxDamage = 0;
    std::optional<ActorId>     source;       // unused by the original as well
    std::optional<PlayerId>    sourcePlayer; // attacker credited on lethal hits
    std::string                weapon;       // id for the kill feed (see PlayerDiedEvent)
    std::optional<std::string> particleType; // default minecraft:huge_explosion_emitter
    std::optional<int>         particleCount; // default 1
    std::optional<std::string> soundId;
    bool                       obstacleBlocked      = false;
    bool                       applyArmorReduction  = false; // declared, never used
};

namespace ExplosionSystem {
void explode(ExplosionSystemOptions const& options);
} // namespace ExplosionSystem

} // namespace xbf::game
