#include "xbf/game/ui/hud/views/ActionView.h"

#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/components/Sidebar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game::ActionView {

namespace {
void updateTitle() {
    auto& phase      = PhaseManager::getPhase();
    int   totalTicks = phase.currentTick();
    bool  action     = phase.phaseId() == BombPlantPhaseEnum::Action;
    bool  lastSecs   = action && totalTicks < 15 * 20;

    std::string time = TopBar::clock(totalTicks, lastSecs);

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

        HudDriver::pushTitle(*player, TopBar::format(bar), TopBar::STAY, TopBar::CATEGORY);
    }
}

void updateSubtitle() {
    if (PhaseManager::getPhase().phaseId() != BombPlantPhaseEnum::Buying) return;
    auto players = MemberManager::getPlayers({.is_alive = true});
    std::erase_if(players, [](Player* player) { return TeammateView::isActive(*player); }); // their box is the watching bar
    HudDriver::pushSubtitle(players, cat(HudDriver::NOTICE_WAIT, FC::White, L::translate("hud.buying.subtitle")), 2);
}
} // namespace

void update() {
    updateTitle();
    updateSubtitle();
    Sidebar::update();
}

} // namespace xbf::game::ActionView
