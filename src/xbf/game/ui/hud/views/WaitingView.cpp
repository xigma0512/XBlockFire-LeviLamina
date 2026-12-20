#include "xbf/game/ui/hud/views/WaitingView.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Config.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/components/PlayerList.h"
#include "xbf/game/ui/hud/components/RoomInfo.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/world/MapRegister.h"

#include <cmath>

namespace xbf::game {

namespace {
constexpr int COUNTDOWN_TIME = 20 * 20;
}

void WaitingView::update() {
    updateSubtitle();
    updateSidebar();
}

void WaitingView::updateSubtitle() {
    auto players      = MemberManager::getPlayers();
    int  playerAmount = (int)players.size();
    auto& phase       = PhaseManager::getPhase();
    int   currentTick = phase.currentTick();

    std::string text = cat(FC::Yellow, L::translate("hud.waiting"));

    if (playerAmount >= Config::game::AUTO_START_MIN_PLAYER) {
        // (currentTick / 20).toFixed(0)
        text = cat(FC::Green, L::translate("hud.start_in", std::to_string((long long)std::floor(currentTick / 20.0 + 0.5))));
    }

    if (currentTick != COUNTDOWN_TIME && playerAmount < Config::game::AUTO_START_MIN_PLAYER) {
        HudDriver::chat(cat(FC::Red, L::translate("game.wait_players")), players);
    }

    HudDriver::pushSubtitle(players, cat(FC::Bold, text), 2);
}

void WaitingView::updateSidebar() {
    auto& room = gameroom();
    auto const& map = MapRegister::getMap(room.gameMapId());

    std::vector<std::string> lines = RoomInfo::format(map.name, toString(room.gameMode()));
    for (auto& l : PlayerList::format(false)) lines.push_back(std::move(l)); // showKD: false
    for (auto& l : DebugInfo::format()) lines.push_back(std::move(l));

    HudDriver::setSidebar(lines);
}

} // namespace xbf::game
