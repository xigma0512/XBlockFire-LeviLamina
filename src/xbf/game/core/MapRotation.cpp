#include "xbf/game/core/MapRotation.h"

#include "xbf/api/Server.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/settings/MatchSettings.h"

#include "ll/api/io/Logger.h"

#include <algorithm>

namespace xbf::game::MapRotation {

void advance() {
    auto const& maps = MatchSettings::get().mapRotation;
    if (maps.empty()) return;

    int  now  = gameroom().gameMapId();
    auto it   = std::ranges::find(maps, now);
    int  next = it == maps.end() || it + 1 == maps.end() ? maps.front() : *(it + 1);
    if (next == now) return;

    GameRoomFactory::createRoom(gameroom().gameMode(), next);
    xbf::logger().info("Map rotation: {} -> {}", now, next);
    PhaseHelpers::announceNextMap();
}

} // namespace xbf::game::MapRotation
