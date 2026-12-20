#include "xbf/game/ui/hud/views/ActionView.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/components/MatchScore.h"
#include "xbf/game/ui/hud/components/PlayerList.h"
#include "xbf/game/ui/hud/components/RoomInfo.h"
#include "xbf/game/ui/hud/components/SurvivalIcons.h"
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
    int   seconds    = std::max(0, (int)std::floor(totalTicks / 20.0));

    std::string timeStr;

    if (seconds < 15 && phase.phaseId() == BombPlantPhaseEnum::Action) {
        double subSeconds     = (totalTicks % 20) * 0.05;
        double displaySeconds = seconds + subSeconds;

        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.2f", displaySeconds);
        timeStr = cat(FC::Red, buf);
    } else {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d:%02d", seconds / 60, seconds % 60);
        timeStr = cat(FC::White, buf);
    }

    // Get data for both teams
    int attackerTotal = (int)MemberManager::getPlayers({.team = TeamEnum::Attacker}).size();
    int attackerAlive = (int)MemberManager::getPlayers({.team = TeamEnum::Attacker, .is_alive = true}).size();
    int defenderTotal = (int)MemberManager::getPlayers({.team = TeamEnum::Defender}).size();
    int defenderAlive = (int)MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true}).size();

    int maxPlayers = std::max({attackerTotal, defenderTotal, 1});

    for (auto* player : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*player);

        std::string leftIcons, rightIcons;
        int         leftScore, rightScore;
        int         aScore = (int)variableNumber("attacker_score", 0);
        int         dScore = (int)variableNumber("defender_score", 0);

        if (team == TeamEnum::Attacker) {
            leftScore  = aScore;
            rightScore = dScore;

            leftIcons  = "[T] " + SurvivalIcons::format(attackerTotal, attackerAlive, true, maxPlayers);
            rightIcons = SurvivalIcons::format(defenderTotal, defenderAlive, false, maxPlayers) + "[CT] ";
        } else {
            leftScore  = dScore;
            rightScore = aScore;

            leftIcons  = "[T] " + SurvivalIcons::format(defenderTotal, defenderAlive, true, maxPlayers);
            rightIcons = SurvivalIcons::format(attackerTotal, attackerAlive, false, maxPlayers) + "[CT] ";
        }

        auto matchLine  = MatchScore::format(leftScore, timeStr, rightScore);
        auto finalTitle = cat(FC::MaterialEmerald, leftIcons, matchLine, FC::MaterialRedstone, rightIcons);

        auto notify = UiStateManager::getNotifyMessage(*player);
        if (notify && !notify->empty()) finalTitle += "\n" + *notify;

        auto extra = UiStateManager::getRoundEndMessage(*player);
        if (extra && !extra->empty()) finalTitle += "\n" + *extra;

        HudDriver::pushTitle(*player, finalTitle, 2, "game_status");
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
    for (auto& l : PlayerList::format(true)) lines.push_back(std::move(l)); // showKD: true
    for (auto& l : DebugInfo::format()) lines.push_back(std::move(l));

    HudDriver::setSidebar(lines);
}

} // namespace xbf::game
