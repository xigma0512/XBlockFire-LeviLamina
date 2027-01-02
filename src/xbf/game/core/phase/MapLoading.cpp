#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/MapLoading.h"

#include "xbf/api/ChunkLoading.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lang.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"

#include <cstdint>
#include <unordered_map>

namespace xbf::game::MapLoading {

namespace {
constexpr int RADIUS  = 8;       // chunks; the rest arrives during the freeze time
constexpr int TIMEOUT = 60 * 20; // a slow connection may take long; only a client that never answers gets here

std::unordered_map<PlayerId, ChunkLoading> gPlayers;
int                                        gTicks  = 0;
bool                                       gActive = false;
} // namespace

void start() {
    gPlayers.clear();
    for (auto* player : gameroom().players()) gPlayers.emplace(idOf(*player), ChunkLoading{RADIUS});
    gTicks  = 0;
    gActive = true;
}

std::optional<std::string> waitingText() {
    if (!gActive) return std::nullopt;
    // Whoever left does not hold up the others, also not after joining again: the new connection knows nothing of this.
    std::erase_if(gPlayers, [](auto const& entry) { return !findPlayer(entry.first); });

    std::size_t total = 0, loaded = 0;
    std::string missing;
    for (auto* player : gameroom().players()) {
        auto it = gPlayers.find(idOf(*player)); // whoever joins now does not hold up the others
        if (it == gPlayers.end()) continue;
        ++total;
        if (it->second.finished(*player)) ++loaded;
        else missing += " " + nameOf(*player);
    }

    if (loaded < total && ++gTicks < TIMEOUT) return L::translate("match.loading", loaded, total);

    gActive = false;
    logger().info("Map loaded by {} of {} players after {:.1f} s{}", loaded, total, gTicks / 20.0, missing.empty() ? "" : "; missing:" + missing);
    for (auto* player : gameroom().players()) {
        if (!player->isSimulatedPlayer()) logger().info("  {}: {}", nameOf(*player), connectionInfo(*player));
    }
    return std::nullopt;
}

} // namespace xbf::game::MapLoading
