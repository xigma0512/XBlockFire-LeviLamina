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

namespace xbf::game {

namespace {
constexpr int RADIUS  = 8;       // chunks; the rest arrives during the freeze time
constexpr int TIMEOUT = 60 * 20; // a slow connection may take long; only a client that never answers gets here
} // namespace

void MapLoading::start() {
    mPlayers.clear();
    for (auto* player : MemberManager::getPlayers(mRoom)) mPlayers.emplace(idOf(*player), ChunkLoading{RADIUS});
    mTicks  = 0;
    mActive = true;
}

std::optional<std::string> MapLoading::waitingText() {
    if (!mActive) return std::nullopt;
    // Whoever left does not hold up the others, also not after joining again: the new connection knows nothing of this.
    std::erase_if(mPlayers, [](auto const& entry) { return !findPlayer(entry.first); });

    std::size_t total = 0, loaded = 0;
    std::string missing;
    for (auto* player : MemberManager::getPlayers(mRoom)) {
        auto it = mPlayers.find(idOf(*player)); // whoever joins now does not hold up the others
        if (it == mPlayers.end()) continue;
        ++total;
        if (it->second.finished(*player)) ++loaded;
        else missing += " " + nameOf(*player);
    }

    if (loaded < total && ++mTicks < TIMEOUT) return L::translate("match.loading", loaded, total);

    mActive = false;
    logger().info("Map loaded by {} of {} players after {:.1f} s{}", loaded, total, mTicks / 20.0, missing.empty() ? "" : "; missing:" + missing);
    for (auto* player : MemberManager::getPlayers(mRoom)) {
        if (!player->isSimulatedPlayer()) logger().info("  {}: {}", nameOf(*player), connectionInfo(*player));
    }
    return std::nullopt;
}

} // namespace xbf::game
