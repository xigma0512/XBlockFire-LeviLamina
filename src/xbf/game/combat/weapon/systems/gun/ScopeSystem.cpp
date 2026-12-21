#include "xbf/game/combat/weapon/systems/gun/ScopeSystem.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/WeaponTypes.h"
#include "xbf/game/combat/weapon/components/gun/GunFireComponent.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_set>

namespace xbf::game::ScopeSystem {

namespace {
constexpr float kFov      = 30.0f; // degrees, the lowest the client accepts: about 2.6x at the default setting
constexpr float kEaseTime = 0.1f;  // seconds

constexpr const char* CROSSHAIR = "crosshair"; // element of the hud command

TaskId                       gTask = kNoTask;
Subs                         gSubs;
std::unordered_set<PlayerId> gScoped;
std::unordered_set<PlayerId> gNoCrosshair;

bool isScoping(Player& player, GunFireComponent const* fire) {
    if (!fire || !fire->custom_scope || player.getItemUseDuration() <= 0) return false;
    if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return false;
    return prop::nativeString(player, prop::kStateReload) != GunReloadState::Reloading;
}

// Sniper rifles (the guns that fire on release) are aimed through the scope only. The overlay of a custom scope has its
// own reticle, the vanilla spyglass needs the crosshair.
bool hidesCrosshair(Player& player, GunFireComponent const* fire) {
    return fire && fire->release_to_fire && (fire->custom_scope || player.getItemUseDuration() <= 0);
}

void setScoped(Player& player, bool scoped) {
    if (scoped) cameraFov(player, kFov, kEaseTime);
    else clearCameraFov(player);
    HudDriver::setScoped(player, scoped);
}

// Makes `players` contain `id` or not; true when that was different before.
bool changed(std::unordered_set<PlayerId>& players, PlayerId id, bool contain) {
    return contain ? players.insert(id).second : players.erase(id) > 0;
}

void update() {
    for (auto* player : allPlayers()) {
        PlayerId    id       = idOf(*player);
        auto const* handItem = player->isAlive() ? getPlayerHandItem(*player) : nullptr;
        auto        actor    = handItem ? ActorManager::getActor(*handItem) : nullptr;
        auto const* fire     = actor ? actor->getComponent<GunFireComponent>() : nullptr;

        if (bool scoping = isScoping(*player, fire); changed(gScoped, id, scoping)) setScoped(*player, scoping);
        if (bool hide = hidesCrosshair(*player, fire); changed(gNoCrosshair, id, hide)) {
            if (hide) hideHudElements(*player, {CROSSHAIR});
            else showHudElement(*player, CROSSHAIR);
        }
    }
}
} // namespace

void init() {
    gTask = scheduler().runInterval(update, 1);
    gSubs.add(events::playerLeave(), [](Player& player) {
        gScoped.erase(idOf(player));
        gNoCrosshair.erase(idOf(player));
    });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSubs.clear();
    for (PlayerId id : gScoped)
        if (auto* player = findPlayer(id)) setScoped(*player, false);
    for (PlayerId id : gNoCrosshair)
        if (auto* player = findPlayer(id)) showHudElement(*player, CROSSHAIR);
    gScoped.clear();
    gNoCrosshair.clear();
}

} // namespace xbf::game::ScopeSystem
