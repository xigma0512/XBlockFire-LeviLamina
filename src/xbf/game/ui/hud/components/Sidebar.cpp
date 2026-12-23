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

    std::vector<std::string> lines{
        cat(FC::White, L::translate("hud.sidebar.map", cat(FC::Green, map.name))),
        cat(FC::White, L::translate("hud.sidebar.mode", cat(FC::Yellow, L::translate(cat("mode.", toString(room.gameMode())))))),
    };
    for (auto& l : PlayerList::format(showKDA)) lines.push_back(std::move(l));
    for (auto& l : DebugInfo::format()) lines.push_back(std::move(l));

    HudDriver::setSidebar(lines);
}

} // namespace xbf::game::Sidebar
