#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

namespace xbf::game {

struct ExplosionSystemOptions {
    int                     dimension = 0; // dimension id
    Vec3                    location;
    double                  radius    = 0;
    double                  minDamage = 0;
    double                  maxDamage = 0;
    std::optional<PlayerId> sourcePlayer; // attacker credited on lethal hits
    std::string             weapon;       // id for the kill feed (see PlayerDiedEvent)
    int                     particleCount   = 1;
    bool                    obstacleBlocked = false;
    RoomId                  room = kFirstRoom; // whose players it hurts
};

namespace ExplosionSystem {
void explode(ExplosionSystemOptions const& options);
// Something solid is between `eye` and a grenade at `at`. Not the edge of the stair it lies on: a little above it counts too.
bool isShielded(int dimension, Vec3 const& eye, Vec3 const& at);
} // namespace ExplosionSystem

} // namespace xbf::game
