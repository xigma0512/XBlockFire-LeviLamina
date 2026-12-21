#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"

#include "xbf/XBlockFire.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Server.h"

#include "ll/api/Config.h"
#include "ll/api/io/Logger.h"

#include <algorithm>

namespace xbf::game::WeaponSettings {

namespace {
Config gConfig;
} // namespace

void load() {
    auto path = XBlockFire::getInstance().getSelf().getConfigDir() / "weapon.json";
    if (!ll::config::loadConfig(gConfig, path)) ll::config::saveConfig(gConfig, path);
    auto& k = gConfig.knife;
    k.damage           = std::max(0, k.damage);
    k.range            = std::clamp(k.range, 0.5, 4.0);
    k.attacksPerSecond = std::clamp(k.attacksPerSecond, 0.5, 20.0);
    k.moveSpeed        = std::clamp(k.moveSpeed, 0.01, 1.0);
    gConfig.moveSpeedScale = std::clamp(gConfig.moveSpeedScale, 0.1, 2.0);
    preciseClock::setFine(gConfig.preciseTiming);
    xbf::logger().info(
        "Weapon: client-predicted fire={}, precise timing={}, move speed x{}, knife damage={} range={} rate={}/s speed={}", gConfig.clientPredictedFire,
        gConfig.preciseTiming, gConfig.moveSpeedScale, k.damage, k.range, k.attacksPerSecond, k.moveSpeed
    );
}

Config const& get() { return gConfig; }

} // namespace xbf::game::WeaponSettings
