#include "xbf/game/ui/hud/views/WeaponView.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Property.h"

namespace xbf::game::WeaponView {

namespace {
TaskId gTask = kNoTask;

void update() {
    for (auto* player : allPlayers()) {
        if (!prop::nativeBool(*player, prop::kIsHoldingGun).value_or(false)) continue;
        if (prop::nativeString(*player, prop::kStateReload) == GunReloadState::Reloading) continue;

        auto const* item = getPlayerHandItem(*player);
        if (!item) continue;

        auto gun = ActorManager::getActor(*item);
        if (!gun) continue;

        std::string spare = GunReloadSystem::hasInfiniteSpareAmmo() ? "∞" : std::to_string(gun->storageAmmo);
        std::string text  = std::to_string(gun->ammo) + "/" + spare;
        if (auto invincibility = InvincibilitySystem::getInvincibilityText(*player)) text = *invincibility + "\n" + text;

        std::string forceUpdateChar = scheduler().currentTick() % 40 == 0 ? FC::Reset : "";
        HudDriver::pushActionbar(*player, text + forceUpdateChar, 2, "weapon_info");
    }
}
} // namespace

void init() { gTask = scheduler().runInterval(update, 1); }

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
}

} // namespace xbf::game::WeaponView
