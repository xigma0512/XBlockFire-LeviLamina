#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/phase/bombplant/C4Planted.h"

#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/hud/views/ActionView.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

namespace xbf::game {

void C4PlantedPhase::on_entry() {
    std::string text = cat(FC::Red, L::translate("c4.planted.title"));
    UiStateManager::setNotifyMessage(text, 6 * 20);
}

void C4PlantedPhase::on_running() {
    mCurrentTick--;
    ActionView::update();

    checkGameover();
}

void C4PlantedPhase::checkGameover() {
    // The attackers win in any case; only defenders who have all left end the whole match.
    bool noDefenders     = MemberManager::getPlayers({.team = TeamEnum::Defender}).empty();
    bool defendersKilled = MemberManager::getPlayers({.team = TeamEnum::Defender, .is_alive = true}).empty();
    bool timeUp          = mCurrentTick <= 0;

    if (timeUp || defendersKilled || noDefenders) endRound(TeamEnum::Attacker, noDefenders && !timeUp);
}

} // namespace xbf::game
