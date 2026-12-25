#include "xbf/game/combat/weapon/systems/gun/ScopeSystem.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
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
constexpr float kEaseTime = 0.1f;  // seconds

constexpr const char* CROSSHAIR = "crosshair"; // element of the hud command

TaskId                       gTask = kNoTask;
Subs                         gSubs;
std::unordered_set<PlayerId> gScoped;
std::unordered_set<PlayerId> gZoomed; // longer than scoped after a death: commands do not reach the dead
std::unordered_set<PlayerId> gNoCrosshair;
std::unordered_map<PlayerId, PlayerId> gWatched; // viewer -> mate

bool isAimingWith(Player& player, GunActor const* gun) {
    if (!gun || !gun->config.fire.releaseToFire || !isUsingItem(player)) return false;
    if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return false;
    return !gunRuntimeState().isReloading(idOf(player));
}

bool isScoping(Player& player, GunActor const* gun) {
    return gun && gun->config.fire.customScope && isAimingWith(player, gun);
}

// Sniper rifles (the guns that fire on release) are aimed through the scope only. The overlay of a custom scope has its
// own reticle, the vanilla spyglass needs the crosshair.
bool hidesCrosshair(Player& player, GunActor const* gun) {
    return gun && gun->config.fire.releaseToFire && (gun->config.fire.customScope || !isUsingItem(player));
}

// Makes `players` contain `id` or not; true when that was different before.
bool changed(std::unordered_set<PlayerId>& players, PlayerId id, bool contain) {
    return contain ? players.insert(id).second : players.erase(id) > 0;
}

void update() {
    for (auto* player : allPlayers()) {
        PlayerId    id       = idOf(*player);
        bool        living   = hasLivingBody(*player);
        auto        watched  = gWatched.find(id);
        auto*       holder   = watched == gWatched.end() ? player : findPlayer(watched->second);
        auto const* handItem = living && holder && hasLivingBody(*holder) ? getPlayerHandItem(*holder) : nullptr;
        auto        gun      = handItem ? ActorManager::getActor(*handItem) : nullptr;

        // Who only watches has no spyglass either: the overlay for both, with its own reticle.
        bool own     = holder == player;
        bool scoping = own ? isScoping(*player, gun.get()) : holder && isAimingWith(*holder, gun.get());
        if (changed(gScoped, id, scoping)) gameEvents::scopeChanged().emit(*player, scoping);

        if (!living) continue; // the rest are commands: after the respawn
        if (changed(gZoomed, id, scoping)) {
            if (scoping) cameraFov(*player, kFov, kEaseTime);
            else clearCameraFov(*player);
        }
        if (bool hide = own ? hidesCrosshair(*player, gun.get()) : gun && gun->config.fire.releaseToFire; changed(gNoCrosshair, id, hide)) {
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
        gZoomed.erase(idOf(player));
        gNoCrosshair.erase(idOf(player));
        gWatched.erase(idOf(player));
    });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSubs.clear();
    for (PlayerId id : gScoped)
        if (auto* player = findPlayer(id)) gameEvents::scopeChanged().emit(*player, false);
    for (PlayerId id : gZoomed)
        if (auto* player = findPlayer(id)) clearCameraFov(*player);
    for (PlayerId id : gNoCrosshair)
        if (auto* player = findPlayer(id)) showHudElement(*player, CROSSHAIR);
    gScoped.clear();
    gZoomed.clear();
    gNoCrosshair.clear();
    gWatched.clear();
}

void watch(Player& viewer, Player const* mate) {
    if (mate) gWatched[idOf(viewer)] = idOf(*mate);
    else gWatched.erase(idOf(viewer));
}

} // namespace xbf::game::ScopeSystem
