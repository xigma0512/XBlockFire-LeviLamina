#include "xbf/game/settings/MatchSettings.h"

#include "xbf/api/ConfigFile.h"
#include "xbf/api/Server.h"

#include <algorithm>

namespace xbf::game::MatchSettings {

namespace {
Config gConfig;
} // namespace

void load() {
    loadConfigFile(gConfig, "match.json");
    gConfig.autoStartPlayers = std::clamp(gConfig.autoStartPlayers, 2, 20);
    xbf::logger().info("Match: starts by itself with {} players", gConfig.autoStartPlayers);
}

Config const& get() { return gConfig; }

} // namespace xbf::game::MatchSettings
