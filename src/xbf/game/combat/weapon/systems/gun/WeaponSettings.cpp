#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"

#include "xbf/api/ConfigFile.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Server.h"

#include <algorithm>

namespace xbf::game::WeaponSettings {

namespace {
Config gConfig;
} // namespace

void load() {
    loadConfigFile(gConfig, "weapon.json");
    auto& lag = gConfig.lagCompensation;
    lag.maxRewindMs     = std::clamp(lag.maxRewindMs, 0, 500);
    lag.interpolationMs = std::clamp(lag.interpolationMs, 0, 300);
    auto& k = gConfig.knife;
    k.damage           = std::max(0, k.damage);
    k.range            = std::clamp(k.range, 0.5, 4.0);
    k.attacksPerSecond = std::clamp(k.attacksPerSecond, 0.5, 20.0);
    k.moveSpeed        = std::clamp(k.moveSpeed, 0.01, 1.0);
    gConfig.moveSpeedScale = std::clamp(gConfig.moveSpeedScale, 0.1, 2.0);
    gConfig.swiftSneakLevel = std::clamp(gConfig.swiftSneakLevel, 0, 3);
    if (gConfig.sneakFov != 0) gConfig.sneakFov = std::clamp(gConfig.sneakFov, 30.0, 110.0);
    preciseClock::setFine(gConfig.preciseTiming);
    xbf::logger().info(
        "Weapon: client-predicted fire={}, precise timing={}, move speed x{}, swift sneak level={}, sneak fov={}, knife damage={} range={} rate={}/s speed={}", gConfig.clientPredictedFire,
        gConfig.preciseTiming, gConfig.moveSpeedScale, gConfig.swiftSneakLevel, gConfig.sneakFov, k.damage, k.range, k.attacksPerSecond, k.moveSpeed
    );
    xbf::logger().info("Lag compensation: enabled={}, max={} ms, interpolation={} ms", lag.enabled, lag.maxRewindMs, lag.interpolationMs);
}

Config const& get() { return gConfig; }

} // namespace xbf::game::WeaponSettings
