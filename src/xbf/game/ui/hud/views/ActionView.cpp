#include "xbf/game/ui/hud/views/ActionView.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/ui/hud/components/PlayerList.h"
#include "xbf/game/ui/hud/components/RoomInfo.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"
#include "xbf/game/world/MapRegister.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace xbf::game {

void ActionView::update() {
    updateTitle();
    updateSubtitle();
    updateSidebar();
}

void ActionView::updateTitle() {
    auto& phase      = PhaseManager::getPhase();
    int   totalTicks = phase.currentTick();
    bool  action     = phase.phaseId() == BombPlantPhaseEnum::Action;
    bool  lastSecs   = action && totalTicks < 15 * 20;

    std::string time = TopBar::formatTime(totalTicks, lastSecs);

    int attackerTotal = (int)MemberManager::getPlayers({.team = TeamEnum::Attacker}).size();
    int attackerAlive = (int)MemberManager::getPlayers({.team = TeamEnum::Attacker, .is_alive = true}).size();
    int defenderTotal = (int)MemberManager::getPlayers({.team = TeamEnum::Defender}).size();
    int defenderAlive = (int)MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true}).size();
    int aScore        = (int)variableNumber("attacker_score", 0);
    int dScore        = (int)variableNumber("defender_score", 0);
    bool bomb         = phase.phaseId() == BombPlantPhaseEnum::C4Planted;

    for (auto* player : MemberManager::getPlayers()) {
        // Perspective: the viewer's own team is always on the left (green), the enemy on the right (red).
        bool attacker = MemberManager::getPlayerTeam(*player) == TeamEnum::Attacker;

        TopBar::Data bar;
        bar.ownScore       = attacker ? aScore : dScore;
        bar.enemyScore     = attacker ? dScore : aScore;
        bar.time           = time;
        bar.timeRed        = lastSecs || bomb;
        bar.ownAlive       = attacker ? attackerAlive : defenderAlive;
        bar.ownTotal       = attacker ? attackerTotal : defenderTotal;
        bar.enemyAlive     = attacker ? defenderAlive : attackerAlive;
        bar.enemyTotal     = attacker ? defenderTotal : attackerTotal;
        bar.viewerAttacker = attacker;
        bar.bombPlanted    = bomb;
        bar.showSurvival   = true;

        bar.minimap        = Minimap::format(*player);

        if (auto phaseText = UiStateManager::getPhaseMessage()) bar.extraLines.push_back(*phaseText);
        if (auto notify = UiStateManager::getNotifyMessage(*player)) bar.extraLines.push_back(*notify);
        if (auto extra = UiStateManager::getRoundEndMessage(*player)) bar.extraLines.push_back(*extra);

        HudDriver::pushTitle(*player, TopBar::format(bar), 2, "game_status");
    }
}

void ActionView::updateSubtitle() {
    auto& phase = PhaseManager::getPhase();

    std::string text;
    if (phase.phaseId() == BombPlantPhaseEnum::Buying) {
        text = cat(FC::Bold, FC::Yellow, L::translate("hud.buying.subtitle"));
    }

    if (text.empty()) return;
    for (auto* player : MemberManager::getPlayers()) {
        HudDriver::pushSubtitle(*player, text, 2);
    }
}

void ActionView::updateSidebar() {
    auto& room = gameroom();
    auto const& map = MapRegister::getMap(room.gameMapId());

    std::vector<std::string> lines = RoomInfo::format(map.name, toString(room.gameMode()));
    for (auto& l : PlayerList::format(true)) lines.push_back(std::move(l)); // showKDA: true
    for (auto& l : DebugInfo::format()) lines.push_back(std::move(l));

    HudDriver::setSidebar(lines);
}

} // namespace xbf::game
