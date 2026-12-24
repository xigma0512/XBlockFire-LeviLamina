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
    // Not by taking the abilities away: without "open containers" the client does not send the drop key either, which
    // reloads and throws the C4.
    gSubs.add(events::blockUse(), [](events::BlockUse& ev) {
        if (locked()) ev.cancel = true;
    });
    gSubs.add(events::tick(), [] {
        if (!locked()) return;
        // What is still open from before the start, and what is not a block (a cart with a chest, ...).
        for (auto* player : allPlayers()) closeContainer(*player);
    });
    gSubs.add(events::playerJoin(), restoreBlockUse);
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::BlockLock
