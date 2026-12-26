#include "xbf/game/ui/hud/components/Sidebar.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/components/PlayerList.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

namespace xbf::game::Sidebar {

void update(bool showKDA) {
    auto&       room = gameroom();
    auto const& map  = MapRegister::getMap(room.gameMapId());

    // One line for both, and no empty line below: ten players must fit on a small screen (see the sidebar in gen_rp.py).
    auto                     mode = L::translate(cat("mode.", toString(room.gameMode())));
    std::vector<std::string> lines{
        L::translate("hud.sidebar.map_mode", cat(FC::Green, map.name, FC::White), cat(FC::Yellow, mode)),
    };
    for (auto& l : PlayerList::format(showKDA)) lines.push_back(std::move(l));
    for (auto& l : DebugInfo::format()) lines.push_back(std::move(l));

    HudDriver::setSidebar(lines);
}

} // namespace xbf::game::Sidebar
