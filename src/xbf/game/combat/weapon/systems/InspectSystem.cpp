#include "xbf/game/combat/weapon/systems/InspectSystem.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/CombatRules.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"
#include "xbf/game/combat/weapon/systems/knife/KnifeSystem.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Entity.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_map>
#include <unordered_set>

namespace xbf::game::InspectSystem {

namespace {
// Clicks closer together than this are one press: it may arrive more than once, and a held button goes on.
constexpr int SAME_PRESS_MS = 500;

Subs                                       gSubs;
std::unordered_map<PlayerId, std::int64_t> gLastClick; // ms
std::unordered_set<PlayerId>               gPressed;   // in this tick

bool canInspect(Player& player) {
    if (!combatRules().inLobby(MemberManager::roomOf(player)) && !MemberManager::isFighting(player)) return false;
    auto const* item = getPlayerHandItem(player);
    if (!item || isUsingItem(player)) return false;
    if (KnifeSystem::isKnife(*item)) return ItemRaise::isRaised(player);
    return ActorManager::getActor(*item) && GunRaiseSystem::isRaised(player) && !gunRuntimeState().isReloading(idOf(player));
}
} // namespace

void init() {
    gSubs.add(events::leftClick(), [](Player& player) {
        auto id            = idOf(player);
        auto now           = preciseClock::nowMs();
        auto [last, first] = gLastClick.try_emplace(id, now);
        if (first || now - last->second >= SAME_PRESS_MS) gPressed.insert(id);
        last->second = now;
    });
    // At the end of the tick, when it is known what else the click did.
    gSubs.add(events::tick(), [] {
        for (PlayerId id : gPressed) {
            auto* player = findPlayer(id);
            if (!player || !canInspect(*player)) continue;
            prop::setNative(*player, prop::kInspectSeq, (prop::nativeInt(*player, prop::kInspectSeq).value_or(0) + 1) % 4);
        }
        gPressed.clear();
    });
    gSubs.add(events::playerLeave(), [](Player& player) {
        gLastClick.erase(idOf(player));
        gPressed.erase(idOf(player));
    });
}

void clickUsed(Player& player) {
    gLastClick[idOf(player)] = preciseClock::nowMs();
    gPressed.erase(idOf(player));
}

void shutdown() {
    gSubs.clear();
    gLastClick.clear();
    gPressed.clear();
}

} // namespace xbf::game::InspectSystem
