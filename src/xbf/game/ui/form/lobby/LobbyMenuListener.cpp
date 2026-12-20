#include "xbf/game/ui/form/lobby/LobbyMenuListener.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/ui/form/lobby/LobbyMenu.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::LobbyMenuListener {

namespace {
Subs gSubs;
}

void init() {
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        if (typeOf(ev.item) != LOBBY_MENU_ITEM_ID) return;
        PlayerId id = idOf(ev.player);
        scheduler().run([id] {
            if (auto* player = findPlayer(id)) LobbyMenu::open(*player);
        });
    });
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::LobbyMenuListener
