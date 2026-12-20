#include "xbf/game/ui/hud/views/DeathmatchActionView.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/components/MatchScore.h"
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
    int   seconds    = std::max(0, (int)std::floor(totalTicks / 20.0));

    std::string timeStr;
    if (seconds < 15) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.2f", seconds + (totalTicks % 20) * 0.05);
        timeStr = cat(FC::Red, buf);
    } else {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d:%02d", seconds / 60, seconds % 60);
        timeStr = cat(FC::White, buf);
    }

    auto scores = DeathmatchState::getScores();
    auto title  = MatchScore::format(scores.attacker, timeStr, scores.defender);

    for (auto* player : MemberManager::getPlayers()) {
        auto finalTitle = title;

        auto notify = UiStateManager::getNotifyMessage(*player);
        if (notify && !notify->empty()) finalTitle += "\n" + *notify;

        auto extra = UiStateManager::getRoundEndMessage(*player);
        if (extra && !extra->empty()) finalTitle += "\n" + *extra;

        HudDriver::pushTitle(*player, finalTitle, 2, "game_status");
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
