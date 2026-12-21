#include "xbf/game/ui/hud/views/DeathmatchActionView.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/ui/hud/components/PlayerList.h"
#include "xbf/game/ui/hud/components/RoomInfo.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/world/MapRegister.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace xbf::game {

void DeathmatchActionView::update() {
    updateTitle();
    updateSidebar();
}

void DeathmatchActionView::updateTitle() {
    auto& phase      = PhaseManager::getPhase();
    int   totalTicks = phase.currentTick();
    bool  lastSecs   = totalTicks < 15 * 20;

    std::string time   = TopBar::formatTime(totalTicks, lastSecs);
    auto        scores = DeathmatchState::getScores();

    for (auto* player : MemberManager::getPlayers()) {
        bool attacker = MemberManager::getPlayerTeam(*player) == TeamEnum::Attacker;

        TopBar::Data bar;
        bar.ownScore       = attacker ? scores.attacker : scores.defender;
        bar.enemyScore     = attacker ? scores.defender : scores.attacker;
        bar.time           = time;
        bar.timeRed        = lastSecs;
        bar.viewerAttacker = attacker;
        bar.showSurvival   = false; // respawning mode: no survival pips

        bar.minimap        = Minimap::format(*player);

        if (auto notify = UiStateManager::getNotifyMessage(*player)) bar.extraLines.push_back(*notify);
        if (auto extra = UiStateManager::getRoundEndMessage(*player)) bar.extraLines.push_back(*extra);

        HudDriver::pushTitle(*player, TopBar::format(bar), 2, "game_status");
    }
}

void DeathmatchActionView::updateSidebar() {
    auto& room = gameroom();
    auto const& map = MapRegister::getMap(room.gameMapId());

    std::vector<std::string> lines = RoomInfo::format(map.name, toString(room.gameMode()));
    for (auto& l : PlayerList::format(true)) lines.push_back(std::move(l));
    for (auto& l : DebugInfo::format()) lines.push_back(std::move(l));
    HudDriver::setSidebar(lines);
}

} // namespace xbf::game
