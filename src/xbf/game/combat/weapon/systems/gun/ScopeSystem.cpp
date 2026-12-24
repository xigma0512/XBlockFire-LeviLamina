#include "xbf/game/combat/weapon/systems/gun/ScopeSystem.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_map>
#include <unordered_set>

namespace xbf::game::ScopeSystem {

namespace {
constexpr float kFov      = 30.0f; // degrees, the lowest the client accepts: about 2.6x at the default setting
// Seconds; the client moves the view by itself. Closing the scope is a cut, like the end of its overlay.
constexpr float kScopeEase    = 0.1f;
constexpr float kSneakEase    = 0.2f;
constexpr float kSneakEaseOut = 0.15f;

constexpr const char* CROSSHAIR = "crosshair"; // element of the hud command

TaskId                       gTask = kNoTask;
Subs                         gSubs;
std::unordered_set<PlayerId> gScoped;
std::unordered_map<PlayerId, float> gFov; // set by us, others have their own
std::unordered_set<PlayerId> gNoCrosshair;

bool isScoping(Player& player, GunActor const* gun) {
    if (!gun || !gun->config.fire.customScope || !isUsingItem(player)) return false;
    if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return false;
    return !gunRuntimeState().isReloading(idOf(player));
}

// Sniper rifles (the guns that fire on release) are aimed through the scope only. The overlay of a custom scope has its
// own reticle, the vanilla spyglass needs the crosshair.
bool hidesCrosshair(Player& player, GunActor const* gun) {
    return gun && gun->config.fire.releaseToFire && (gun->config.fire.customScope || !isUsingItem(player));
}

// 0 = the player's own. The camera only takes degrees, so the zoom depends on the player's setting.
float fovFor(Player& player, GunActor const* gun, bool scoping) {
    if (scoping) return kFov;
    if (!gun || gun->config.sidearm || !isSneaking(player)) return 0;
    if (gun->config.fire.releaseToFire && !gun->config.fire.customScope && isUsingItem(player)) return 0; // the AWP: the spyglass zooms by itself
    return (float)WeaponSettings::get().sneakFov;
}

void setFov(Player& player, float fov) {
    if (!hasLivingBody(player)) return; // out of reach of commands until the respawn
    auto it = gFov.find(idOf(player));
    float old = it != gFov.end() ? it->second : 0;
    if (fov == old) return;
    if (fov > 0) {
        cameraFov(player, fov, fov == kFov || old == kFov ? kScopeEase : kSneakEase);
        gFov[idOf(player)] = fov;
    } else {
        clearCameraFov(player, old == kFov ? 0 : kSneakEaseOut);
        gFov.erase(it);
    }
}

// Makes `players` contain `id` or not; true when that was different before.
bool changed(std::unordered_set<PlayerId>& players, PlayerId id, bool contain) {
    return contain ? players.insert(id).second : players.erase(id) > 0;
}

void update() {
    for (auto* player : allPlayers()) {
        PlayerId    id       = idOf(*player);
        auto const* handItem = hasLivingBody(*player) ? getPlayerHandItem(*player) : nullptr;
        auto        gun      = handItem ? ActorManager::getActor(*handItem) : nullptr;

        bool scoping = isScoping(*player, gun.get());
        setFov(*player, fovFor(*player, gun.get(), scoping));
        if (changed(gScoped, id, scoping)) gameEvents::scopeChanged().emit(*player, scoping);
        if (bool hide = hidesCrosshair(*player, gun.get()); changed(gNoCrosshair, id, hide)) {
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
        gFov.erase(idOf(player));
        gNoCrosshair.erase(idOf(player));
    });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSubs.clear();
    for (auto const& [id, _] : gFov)
        if (auto* player = findPlayer(id)) clearCameraFov(*player);
    for (PlayerId id : gScoped)
        if (auto* player = findPlayer(id)) gameEvents::scopeChanged().emit(*player, false);
    gFov.clear();
    for (PlayerId id : gNoCrosshair)
        if (auto* player = findPlayer(id)) showHudElement(*player, CROSSHAIR);
    gScoped.clear();
    gNoCrosshair.clear();
}

} // namespace xbf::game::ScopeSystem
