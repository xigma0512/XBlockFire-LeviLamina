#include "xbf/game/ui/hud/views/WeaponView.h"

#include "mc/world/actor/player/Player.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunReloadSystem.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Property.h"

namespace xbf::game::WeaponView {

namespace {
TaskId gTask = kNoTask;

// Ammo in the magazine and spare; empty without a gun in the hand.
std::string ammoOf(Player& player) {
    auto const* item = getPlayerHandItem(player);
    auto        gun  = item ? ActorManager::getActor(*item) : nullptr;
    if (!gun) return {};
    std::string text = std::to_string(gun->ammo) + "/" + (combatRules().infiniteSpareAmmo() ? "∞" : std::to_string(gun->storageAmmo));
    if (auto invincibility = InvincibilitySystem::getInvincibilityText(player)) text = *invincibility + "\n" + text;
    return text;
}

void update() {
    std::string forceUpdateChar = scheduler().currentTick() % 40 == 0 ? FC::Reset : "";
    for (auto* player : allPlayers()) {
        // The dead see their teammate's, below the countdown to the respawn.
        if (auto* mate = TeammateView::watchedBy(*player)) {
            auto text = GunReloadSystem::progress(*mate);
            if (text.empty()) text = ammoOf(*mate);
            if (!text.empty()) HudDriver::pushActionbarLine(*player, text + forceUpdateChar, 2);
            continue;
        }
        if (!prop::nativeBool(*player, prop::kIsHoldingGun).value_or(false)) continue;
        if (prop::nativeString(*player, prop::kStateReload) == GunReloadState::Reloading) continue;
        auto text = ammoOf(*player);
        if (!text.empty()) HudDriver::pushActionbar(*player, text + forceUpdateChar, 2);
    }
}
} // namespace

void init() { gTask = scheduler().runInterval(update, 1); }

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
}

} // namespace xbf::game::WeaponView
