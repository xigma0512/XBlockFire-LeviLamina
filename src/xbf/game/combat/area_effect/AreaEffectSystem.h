#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game {

struct FireAreaOptions {
    int                     dimension = 0; // dimension id
    Vec3                    origin; // where it landed, on the ground
    int                     duration       = 0; // ticks
    double                  radius         = 0; // blocks, how far it spreads at most
    int                     damageInterval = 0; // ticks
    double                  damagePerTick  = 0;
    std::optional<PlayerId> sourcePlayer;
    std::string             weapon; // id for the kill feed (see PlayerDiedEvent)
    RoomId                  room = kFirstRoom; // whose players it hurts
};

namespace AreaEffectSystem {
void createFireArea(FireAreaOptions const& options);
void createSmoke(int dimension, Vec3 const& origin, int duration, RoomId room); // ticks
// Nobody can see from a to b.
[[nodiscard]] bool isSmokeBetween(int dimension, Vec3 const& a, Vec3 const& b, RoomId room);
// The ground that is on fire: the middle of each burning block column.
[[nodiscard]] std::vector<Vec3> burningPlaces(int dimension, RoomId room);
void clearAll(RoomId room);
void clearAll(); // of all rooms
} // namespace AreaEffectSystem

} // namespace xbf::game
