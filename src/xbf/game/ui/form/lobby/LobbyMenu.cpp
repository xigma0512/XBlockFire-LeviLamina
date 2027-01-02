#include "xbf/game/ui/form/lobby/LobbyMenu.h"

#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/ui/form/lobby/MenuPages.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

namespace xbf::game::LobbyMenu {

void open(Player& player) {
    Room&       room   = Rooms::of(player);
    auto        counts = MenuPages::countTeams(room);
    std::string map;
    if (int id = room.gameMapId(); MapRegister::hasMap(id)) {
        auto const& type = MapRegister::getMap(id);
        map              = type.name;
        if (!type.author.empty()) map += cat("\n", FC::Gray, L::translate("menu.map.author", type.author));
    }
    auto mode = L::translate(cat("mode.", toString(room.gameMode())));
    // three lines at most: there is no room for more below the cards (gen_shop_form.py team_panel)
    auto info  = L::translate("menu.info", map, mode);
    auto cards = MenuPages::teamCards(MenuPages::shownTeam(player), counts, [](Player& p, std::string const& team) {
        RoomCommand::selectTeam(&p, team);
        // To show the new choice; not over the picture of a match that runs or is about to begin.
        auto& phases = Rooms::of(p).phases();
        if (phases.inLobby() && !phases.isPhaseTransitioning()) open(p);
    });
    MenuPages::show(player, L::translate("menu.title"), info, cards, TeamLists::buttons(TeamLists::collect(room), nameOf(player)));
}

} // namespace xbf::game::LobbyMenu
