#include "xbf/game/ui/form/lobby/LobbyMenuListener.h"

#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/ui/form/admin/AdminMenu.h"
#include "xbf/game/ui/form/lobby/LobbyMenu.h"
#include "xbf/game/ui/form/rooms/RoomList.h"
#include "xbf/game/ui/form/rooms/VoteForm.h"
#include "xbf/game/util/Lifetime.h"

namespace xbf::game::LobbyMenuListener {

namespace {
Subs gSubs;

void openLater(Player& player, void (*open)(Player&)) {
    scheduler().run([id = idOf(player), open] {
        if (auto* p = findPlayer(id)) open(*p);
    });
}
} // namespace

void init() {
    gSubs.add(events::itemUse(), [](events::ItemUse& ev) {
        auto type = typeOf(ev.item);
        if (type == ItemIds::LobbyMenu) openLater(ev.player, LobbyMenu::open);
        else if (type == ItemIds::AdminMenu) openLater(ev.player, AdminMenu::open);
        else if (type == ItemIds::QuickJoin) openLater(ev.player, RoomList::quickJoin);
        else if (type == ItemIds::RoomList) openLater(ev.player, RoomList::open);
        else if (type == ItemIds::MapVote) openLater(ev.player, VoteForm::open);
    });
    gSubs.add(gameEvents::adminMenuRequested(), [](Player& player) { openLater(player, AdminMenu::open); });
    gSubs.add(gameEvents::roomListRequested(), [](Player& player) { openLater(player, RoomList::open); });
    gSubs.add(gameEvents::mapVoteOpened(), VoteForm::start);
    gSubs.add(gameEvents::mapVoteClosed(), VoteForm::end);
}

void shutdown() { gSubs.clear(); }

} // namespace xbf::game::LobbyMenuListener
