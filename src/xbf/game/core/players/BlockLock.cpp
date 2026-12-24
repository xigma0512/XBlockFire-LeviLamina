#include "xbf/game/core/players/BlockLock.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::BlockLock {

namespace {
Subs gSubs;

// While a transition runs the old (idle) phase is still current, but the match is already handing out its equipment.
bool locked() { return !PhaseManager::inLobby() || PhaseManager::isPhaseTransitioning(); }
} // namespace

void init() {
    gSubs.add(events::blockUse(), [](events::BlockUse& ev) {
        if (locked()) ev.cancel = true;
    });
    gSubs.add(events::tick(), [] {
        bool lock = locked();
        for (auto* player : allPlayers()) {
            if (!lock) {
                restoreBlockUse(*player);
                continue;
            }
            lockBlockUse(*player);
            // What is still open from before the start, and what is not a block (a cart with a chest, ...).
            closeContainer(*player);
        }
    });
    gSubs.add(events::playerLeave(), restoreBlockUse);
}

void shutdown() {
    gSubs.clear();
    // Saved with the player: must not stay behind without the plugin.
    for (auto* player : allPlayers()) restoreBlockUse(*player);
}

} // namespace xbf::game::BlockLock
