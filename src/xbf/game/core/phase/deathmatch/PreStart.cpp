#include "xbf/game/core/phase/deathmatch/PreStart.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/views/DeathmatchActionView.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

void DeathmatchPreStartPhase::on_entry() {
    PhaseHelpers::clearBattlefield();
    for (auto* player : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*player);

        if (team == TeamEnum::Spectator) {
            xbf::setGameMode(*player, xbf::GameMode::Spectator);
            prop::setAlive(*player, false); // moved here by an admin during the match
            continue;
        }

        xbf::teleport(*player, DeathmatchSpawn::randomSpawn(team).toVec3());
        xbf::setGameMode(*player, xbf::GameMode::Adventure);
        xbf::setInputPermission(*player, "lateral_movement", false);
        prop::setAlive(*player, true);
        prop::setNative(*player, prop::kCanUseItem, false);
        gameroom().activeMode().applyLoadout(*player);
        xbf::resetHealthToMax(*player);
        InvincibilitySystem::setInvincible(*player, 100);
    }

    PhaseHelpers::announceMap();
    PhaseHelpers::playRoundStartSound();
}

void DeathmatchPreStartPhase::on_running() {
    PhaseHelpers::playFreezeCountdown(mCurrentTick);
    mCurrentTick--;
    DeathmatchActionView::update();

    if (mCurrentTick <= 0) {
        PhaseManager::updatePhase(std::make_unique<DeathmatchActionPhase>());
    }
}

void DeathmatchPreStartPhase::on_exit() { PhaseHelpers::playActionStartSound(); }

} // namespace xbf::game
