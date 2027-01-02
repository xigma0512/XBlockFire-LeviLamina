#include "xbf/game/core/MapRotation.h"

#include "xbf/api/Server.h"
#include "xbf/game/core/MapVote.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/settings/MatchSettings.h"

#include "ll/api/io/Logger.h"

#include <algorithm>

namespace xbf::game::MapRotation {

namespace {
// The one after this in the list, from a map that is not in it the first one.
int following(int now) {
    auto const& maps = MatchSettings::get().mapRotation;
    if (maps.empty()) return now;
    auto it = std::ranges::find(maps, now);
    return it == maps.end() || it + 1 == maps.end() ? maps.front() : *(it + 1);
}
} // namespace

void advance(Room& room) {
    int now  = room.gameMapId();
    int next = MapVote::takeResult(room.id()).value_or(following(now));
    if (next == now) return;

    room.change(room.gameMode(), next);
    xbf::logger().info("Map rotation: {} -> {}", now, next);
    PhaseHelpers::announceNextMap(room);
}

} // namespace xbf::game::MapRotation
