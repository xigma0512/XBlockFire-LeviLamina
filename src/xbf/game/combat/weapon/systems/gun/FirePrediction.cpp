#include "xbf/game/combat/weapon/systems/gun/FirePrediction.h"

#include "xbf/XBlockFire.h"
#include "xbf/api/Actors.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/gun/GunMagazineComponent.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Property.h"

#include "ll/api/Config.h"
#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"

namespace xbf::game::FirePrediction {

namespace {
constexpr const char* kPredictGun = "player:predict_gun"; // enum: "none" or the gun type id (ak47, awp, ...)
constexpr const char* kNone       = "none";

Config gConfig;
TaskId gTask = kNoTask;

// The gun a trigger press would fire right now, or "none".
std::string fireableGun(Player& player) {
    if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return kNone;
    if (prop::nativeString(player, prop::kStateReload) == GunReloadState::Reloading) return kNone;

    auto const* handItem = getPlayerHandItem(player);
    if (!handItem) return kNone;
    auto actor = ActorManager::getActor(*handItem);
    if (!actor || !actor->hasComponent(ComponentId::Gun)) return kNone;
    auto* magazine = actor->getComponent<GunMagazineComponent>();
    if (!magazine || magazine->ammo <= 0) return kNone;
    if (!GunRaiseSystem::isRaised(player)) return kNone;

    return actor->typeId;
}

void update() {
    for (auto* player : allPlayers()) {
        std::string gun = gConfig.clientPredictedFire && MemberManager::includePlayer(*player) ? fireableGun(*player) : kNone;
        if (prop::nativeString(*player, kPredictGun).value_or(kNone) != gun) prop::setNative(*player, kPredictGun, gun);
    }
}
} // namespace

void init() {
    auto path = XBlockFire::getInstance().getSelf().getConfigDir() / "weapon.json";
    if (!ll::config::loadConfig(gConfig, path)) ll::config::saveConfig(gConfig, path);
    logger().info("Weapon: client-predicted fire={}", gConfig.clientPredictedFire);
    gTask = scheduler().runInterval(update, 1);
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    for (auto* player : allPlayers()) prop::setNative(*player, kPredictGun, std::string(kNone));
}

Config const& config() { return gConfig; }

bool predictsFor(Player& player) {
    return gConfig.clientPredictedFire && prop::nativeString(player, kPredictGun).value_or(kNone) != kNone;
}

} // namespace xbf::game::FirePrediction
