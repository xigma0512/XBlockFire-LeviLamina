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

TaskId                       gTask = kNoTask;
Subs                         gSubs;
std::unordered_set<PlayerId> gScoped;

bool isScoping(Player& player) {
    if (player.getItemUseDuration() <= 0 || !player.isAlive()) return false;
    if (!prop::nativeBool(player, prop::kCanUseItem).value_or(false)) return false;
    if (prop::nativeString(player, prop::kStateReload) == GunReloadState::Reloading) return false;

    auto const* handItem = getPlayerHandItem(player);
    auto        actor    = handItem ? ActorManager::getActor(*handItem) : nullptr;
    auto*       fire     = actor ? actor->getComponent<GunFireComponent>() : nullptr;
    return fire && fire->custom_scope;
}

void setScoped(Player& player, bool scoped) {
    if (scoped) cameraFov(player, kFov, kEaseTime);
    else clearCameraFov(player);
    HudDriver::setScoped(player, scoped);
}

void update() {
    for (auto* player : allPlayers()) {
        PlayerId id      = idOf(*player);
        bool     scoping = isScoping(*player);
        if (scoping == gScoped.contains(id)) continue;
        if (scoping) gScoped.insert(id);
        else gScoped.erase(id);
        setScoped(*player, scoping);
    }
}
} // namespace

void init() {
    gTask = scheduler().runInterval(update, 1);
    gSubs.add(events::playerLeave(), [](Player& player) { gScoped.erase(idOf(player)); });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSubs.clear();
    for (PlayerId id : gScoped)
        if (auto* player = findPlayer(id)) setScoped(*player, false);
    gScoped.clear();
}

} // namespace xbf::game::ScopeSystem
