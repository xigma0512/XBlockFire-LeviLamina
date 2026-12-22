#include "xbf/game/ui/hud/views/WeaponView.h"

#include "xbf/api/Actors.h"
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

namespace xbf::game {

namespace {
TaskId gTask = kNoTask;
}

void WeaponView::update() { updateActionbar(); }

void WeaponView::updateActionbar() {
    // world.getPlayers({propertyOptions: [is_holding_gun == true, state.reload != 'reloading']})
    for (auto* player : allPlayers()) {
        if (!prop::nativeBool(*player, prop::kIsHoldingGun).value_or(false)) continue;
        if (prop::nativeString(*player, prop::kStateReload) == GunReloadState::Reloading) continue;

        auto const* item = getPlayerHandItem(*player);
        if (!item) continue;

        auto gun = ActorManager::getActor(*item);
        if (!gun) continue;

        std::string storageAmmoText = GunReloadSystem::hasInfiniteSpareAmmo() ? "∞" : std::to_string(gun->storageAmmo);
        std::string ammoText        = std::to_string(gun->ammo) + "/" + storageAmmoText;
        auto        invText  = InvincibilitySystem::getInvincibilityText(*player);

        std::string finalText;
        if (invText && !invText->empty()) finalText += *invText + "\n";

        finalText += ammoText;

        std::string forceUpdateChar = scheduler().currentTick() % 40 == 0 ? FC::Reset : "";
        HudDriver::pushActionbar(*player, finalText + forceUpdateChar, 2, "weapon_info");
    }
}

void WeaponView::init() {
    gTask = scheduler().runInterval([] { WeaponView().update(); }, 1);
}

void WeaponView::shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
}

} // namespace xbf::game
