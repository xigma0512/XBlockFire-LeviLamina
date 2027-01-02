#include "xbf/game/ui/form/rooms/RoomList.h"

#include "xbf/api/Output.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/ui/form/admin/AdminPage.h"
#include "xbf/game/ui/form/lobby/LobbyMenu.h"
#include "xbf/game/ui/form/rooms/RoomText.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::RoomList {

using AdminPage::Card;
using AdminPage::Place;

namespace {
// Tells what became of it; who now waits in a room chooses the team there.
void after(Player& player, CommandResult const& result) {
    sendMessage(player, cat(result.success ? FC::Yellow : FC::Red, result.message));
    if (!result.success) return;
    auto& room = Rooms::of(player);
    if (room.id() != kLobbyRoom && !room.phases().matchRunning()) LobbyMenu::open(player);
}
} // namespace

void quickJoin(Player& player) { after(player, RoomCommand::quickJoin(player)); }

void open(Player& player) {
    AdminPage::Page page{.title = L::translate("rooms.title")};
    if (int unopened = kMaxRooms - (int)Rooms::all().size(); unopened > 0) page.result = L::translate("rooms.unopened", unopened);
    page.cards.push_back(
        {.place   = Place::Wide,
         .name    = L::translate("rooms.quick_join"),
         .onClick = quickJoin,
         .detail  = L::translate("rooms.quick_join.sub"),
         .state   = CardState::Start}
    );
    page.cards.push_back({.place = Place::Wide, .name = L::translate("rooms.refresh"), .onClick = open});
    auto const here = Rooms::of(player).id();
    for (auto* room : Rooms::all()) {
        int  number = room->id() + 1;
        auto state  = room->id() == here ? CardState::Owned : CardState::Available;
        page.cards.push_back(
            {.place   = Place::Left,
             .name    = RoomText::name(*room),
             .onClick = [number](Player& p) { after(p, RoomCommand::enterRoom(p, number, false)); },
             .detail  = RoomText::people(*room),
             .state   = state}
        );
        page.cards.push_back(
            {.place   = Place::Right,
             .name    = L::translate("rooms.watch"),
             .onClick = [number](Player& p) { after(p, RoomCommand::enterRoom(p, number, true)); },
             .detail  = L::translate("rooms.bots", RoomText::bots(*room))}
        );
    }
    AdminPage::show(player, page);
}

} // namespace xbf::game::RoomList
