#include "xbf/game/ui/hud/components/Sidebar.h"

#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/components/DebugInfo.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"
#include "xbf/game/world/MapRegister.h"

namespace xbf::game::Sidebar {

namespace {
// The scores already count the round that has just ended, unless a team has left: that ends the match without a point.
int roundNumber() {
    auto phase    = PhaseManager::getPhase().phaseId();
    int  attacker = (int)variableNumber("attacker_score", 0), defender = (int)variableNumber("defender_score", 0);
    bool counted  = phase == BombPlantPhaseEnum::RoundEnd
                || (phase == BombPlantPhaseEnum::Gameover && MatchRules::winner(attacker, defender));
    return attacker + defender + (counted ? 0 : 1);
}

std::string lastLine() {
    auto yellow = [](auto number) { return cat(FC::Yellow, std::to_string(number), FC::White); };
    if (!PhaseManager::inLobby() && gameroom().gameMode() == GameModeEnum::BombPlant) {
        return cat(FC::White, L::translate("hud.sidebar.round", yellow(roundNumber())));
    }
    return cat(FC::White, L::translate("hud.sidebar.players", yellow(MemberManager::getPlayers().size())));
}
} // namespace

void update() {
    auto& room = gameroom();

    // No clock and no score: both are in the match bar. The players are on the pause screen (PauseTable.h).
    std::vector<std::string> lines{
        cat(FC::Green, MapRegister::getMap(room.gameMapId()).name),
        cat(FC::Yellow, L::translate(cat("mode.", toString(room.gameMode())))),
        lastLine(),
    };
    for (auto& l : DebugInfo::format()) lines.push_back(std::move(l));

    HudDriver::setSidebar(lines);
}

} // namespace xbf::game::Sidebar
