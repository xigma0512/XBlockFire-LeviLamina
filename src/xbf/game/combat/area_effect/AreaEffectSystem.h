#pragma once

#include "xbf/api/Server.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

namespace xbf::game {

// area_effect/AreaEffectSystem.ts
struct FireAreaOptions {
    int                     dimension = 0; // dimension id
    Vec3                    origin;
    int                     duration       = 0; // ticks
    double                  radius         = 0;
    int                     damageInterval = 0; // ticks
    double                  damagePerTick  = 0;
    std::optional<PlayerId> sourcePlayer;
    std::string             weapon; // id for the kill feed (see PlayerDiedEvent)
};

namespace AreaEffectSystem {
void createFireArea(FireAreaOptions const& options);
} // namespace AreaEffectSystem

} // namespace xbf::game
