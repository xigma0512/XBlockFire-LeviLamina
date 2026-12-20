#include "xbf/game/ui/hud/components/RoomInfo.h"

#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

namespace xbf::game::RoomInfo {

std::vector<std::string> format(std::string const& mapName, std::string const& gameMode) {
    return {
        cat(FC::White, L::translate("hud.sidebar.map", cat(FC::Green, mapName))),
        cat(FC::White, L::translate("hud.sidebar.mode", cat(FC::Yellow, gameMode))),
    };
}

} // namespace xbf::game::RoomInfo
