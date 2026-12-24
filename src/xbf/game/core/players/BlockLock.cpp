#include "xbf/game/core/players/BlockLock.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/util/Lifetime.h"

#include <unordered_map>

namespace xbf::game::BlockLock {

namespace {
Subs                               gSubs;
std::unordered_map<PlayerId, bool> gAllowed; // what the client was told last

// While a transition runs the old (idle) phase is still current, but the match is already handing out its equipment.
bool locked() { return !PhaseManager::inLobby() || PhaseManager::isPhaseTransitioning(); }

void tell(Player& player, bool allowed) {
    auto [it, isNew] = gAllowed.try_emplace(idOf(player), allowed);
    if (!isNew && it->second == allowed) return;
    it->second = allowed;
    allowBlockUse(player, allowed);
}
} // namespace

void init() {
    gSubs.add(events::blockUse(), [](events::BlockUse& ev) {
        if (locked()) ev.cancel = true;
    });
    gSubs.add(events::tick(), [] {
        bool lock = locked();
        for (auto* player : allPlayers()) {
            tell(*player, !lock);
            // What is still open from before the start, and what is not a block (a cart with a chest, ...).
            if (lock) closeContainer(*player);
        }
    });
    gSubs.add(events::playerLeave(), [](Player& player) { gAllowed.erase(idOf(player)); });
}

void shutdown() {
    gSubs.clear();
    // Saved with the player: must not stay behind without the plugin.
    for (auto* player : allPlayers()) tell(*player, true);
    gAllowed.clear();
}

} // namespace xbf::game::BlockLock
