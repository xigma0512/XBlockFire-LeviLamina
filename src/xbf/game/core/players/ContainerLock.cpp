#include "xbf/game/core/players/ContainerLock.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::ContainerLock {

namespace {
Subs gSubs;

// While a transition runs the old (idle) phase is still current, but the match is already handing out its equipment.
bool locked() { return !PhaseManager::inLobby() || PhaseManager::isPhaseTransitioning(); }
} // namespace

void init() {
    gSubs.add(events::containerUse(), [](events::ContainerUse& ev) {
        if (locked()) ev.cancel = true;
    });
    // What is still open from before the start, and what is not a block (a cart with a chest, ...).
    gSubs.add(events::tick(), [] {
        if (!locked()) return;
        for (auto* player : allPlayers()) closeContainer(*player);
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::ContainerLock
