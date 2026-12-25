#include "xbf/game/settings/MatchSettings.h"

#include "xbf/api/ConfigFile.h"
#include "xbf/api/Server.h"
#include "xbf/game/settings/GameMaps.h"

#include <algorithm>
#include <utility>

namespace xbf::game::MatchSettings {

namespace {
Config gConfig;

// Every map once: from one that comes twice, the way would always go on from the first place.
void checkRotation() {
    for (int id : std::exchange(gConfig.mapRotation, {})) {
        if (!gameMaps().contains(id)) xbf::logger().warn("match.json: mapRotation: there is no map {}", id);
        else if (std::ranges::contains(gConfig.mapRotation, id)) xbf::logger().warn("match.json: mapRotation: map {} is in the list twice", id);
        else gConfig.mapRotation.push_back(id);
    }
}
} // namespace

void load() {
    loadConfigFile(gConfig, "match.json");
    gConfig.autoStartPlayers = std::clamp(gConfig.autoStartPlayers, 2, 20);
    gConfig.playerPush       = std::clamp(gConfig.playerPush, 0.0f, 0.2f);
    checkRotation();
    xbf::logger().info("Match: starts by itself with {} players, map rotation [{}], player push {}", gConfig.autoStartPlayers, fmt::join(gConfig.mapRotation, ", "), gConfig.playerPush);
}

Config const& get() { return gConfig; }

} // namespace xbf::game::MatchSettings
