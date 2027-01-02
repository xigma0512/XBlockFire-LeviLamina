#include "xbf/game/ui/form/lobby/LobbyMenu.h"

#include "xbf/api/Output.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/form/rooms/RoomList.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/ui/form/lobby/MenuPages.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

namespace xbf::game::LobbyMenu {

namespace {
void leave(Player& player) {
    auto result = RoomCommand::leaveRoom(player);
    sendMessage(player, cat(result.success ? FC::Yellow : FC::Red, result.message));
}
} // namespace

void open(Player& player) {
    Room& room = Rooms::of(player);
    if (room.id() == kLobbyRoom) return RoomList::open(player);
    auto        counts = MenuPages::countTeams(room);
    std::string map;
    if (int id = room.gameMapId(); MapRegister::hasMap(id)) {
        auto const& type = MapRegister::getMap(id);
        map              = type.name;
        if (!type.author.empty()) map += cat("\n", FC::Gray, L::translate("menu.map.author", type.author));
    }
    auto mode = L::translate("menu.room", room.id() + 1, L::translate(cat("mode.", toString(room.gameMode()))));
    // three lines at most: there is no room for more below the cards (gen_shop_form.py team_panel)
    auto info  = L::translate("menu.info", mode, map);
    auto cards = MenuPages::teamCards(MenuPages::shownTeam(player), counts, [](Player& p, std::string const& team) {
        RoomCommand::selectTeam(&p, team);
        // To show the new choice; not over the picture of a match that runs or is about to begin.
        auto& phases = Rooms::of(p).phases();
        if (phases.inLobby() && !phases.isPhaseTransitioning()) open(p);
    });
    for (std::size_t i = 0; i < cards.size(); ++i) {
        std::optional<TeamEnum> team = parseTeam(i < 3 ? toString(MenuPages::kAllTeams[i]) : "");
        if (auto const* why = TeamSelection::refusal(player, team); why && !cards[i].current) {
            cards[i].locked = true;
            cards[i].detail = L::translate(cat(why, ".short"));
        }
    }
    if (MatchSettings::get().rooms.lobby)
        cards.push_back({L::translate("menu.leave"), L::translate("menu.leave.sub"), MenuPages::ICON_LEAVE, leave});
    else if (Rooms::all().size() > 1)
        cards.push_back({L::translate("rooms.title"), L::translate("menu.rooms.sub"), MenuPages::ICON_LEAVE, RoomList::open});
    MenuPages::show(player, L::translate("menu.title"), info, cards, TeamLists::buttons(TeamLists::collect(room), nameOf(player)));
}

} // namespace xbf::game::LobbyMenu
