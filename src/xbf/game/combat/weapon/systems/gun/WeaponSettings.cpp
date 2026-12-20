#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"

#include "xbf/XBlockFire.h"
#include "xbf/api/Server.h"

#include "ll/api/Config.h"
#include "ll/api/io/Logger.h"

namespace xbf::game::WeaponSettings {

namespace {
Config gConfig;
} // namespace

void load() {
    auto path = XBlockFire::getInstance().getSelf().getConfigDir() / "weapon.json";
    if (!ll::config::loadConfig(gConfig, path)) ll::config::saveConfig(gConfig, path);
    xbf::logger().info(
        "Weapon: client-predicted fire={}, drop key reload={}",
        gConfig.clientPredictedFire,
        gConfig.dropKeyReload
    );
}

Config const& get() { return gConfig; }

} // namespace xbf::game::WeaponSettings
