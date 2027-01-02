#include "xbf/game/ui/hud/views/DeathmatchActionView.h"

#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/ui/hud/components/Sidebar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"

namespace xbf::game::DeathmatchActionView {

namespace {
void updateTitle(Room& room) {
    auto& phase      = room.phases().getPhase();
    int   totalTicks = phase.currentTick();
    bool  lastSecs   = totalTicks < 15 * 20;

    std::string time   = TopBar::clock(totalTicks, lastSecs, room.id());
    auto        scores = DeathmatchState::getScores(room.variables());

    for (auto* player : room.players()) {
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

        HudDriver::pushTitle(*player, TopBar::format(bar), TopBar::STAY, TopBar::CATEGORY);
    }
}
} // namespace

void update(Room& room) {
    updateTitle(room);
    Sidebar::update(room);
}

} // namespace xbf::game::DeathmatchActionView
