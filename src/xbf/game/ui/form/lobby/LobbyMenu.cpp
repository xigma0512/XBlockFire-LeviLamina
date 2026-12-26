#include "xbf/game/ui/form/lobby/LobbyMenu.h"

#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/ui/form/lobby/MenuPages.h"
#include "xbf/game/ui/form/lobby/TeamLists.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

namespace xbf::game::LobbyMenu {

void open(Player& player) {
    auto        counts = MenuPages::countTeams();
    std::string map;
    if (int id = gameroom().gameMapId(); MapRegister::hasMap(id)) {
        auto const& type = MapRegister::getMap(id);
        map              = type.name;
        if (!type.author.empty()) map += cat("\n", FC::Gray, L::translate("menu.map.author", type.author));
    }
    auto mode = L::translate(cat("mode.", toString(gameroom().gameMode())));
    // three lines at most: there is no room for more below the cards (gen_shop_form.py team_panel)
    auto info  = L::translate("menu.info", map, mode);
    auto cards = MenuPages::teamCards(MenuPages::shownTeam(player), counts, [](Player& p, std::string const& team) {
        RoomCommand::selectTeam(&p, team);
        // To show the new choice; not over the picture of a match that runs or is about to begin.
        if (PhaseManager::inLobby() && !PhaseManager::isPhaseTransitioning()) open(p);
    });
    MenuPages::show(player, MenuPages::Layout::Teams, L::translate("menu.title"), info, cards, TeamLists::buttons(TeamLists::collect(), nameOf(player)));
}

} // namespace xbf::game::LobbyMenu
