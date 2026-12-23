#include "xbf/game/core/phase/deathmatch/PreStart.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"
#include "xbf/game/core/phase/MapLoading.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/state/UiState.h"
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
    }

    PhaseHelpers::announceMap();
    MapLoading::start();
}

void DeathmatchPreStartPhase::begin() {
    mBegun = true;
    for (auto* player : MemberManager::getPlayers()) {
        if (MemberManager::isFighting(*player)) InvincibilitySystem::setInvincible(*player, 100);
    }
    PhaseHelpers::playRoundStartSound();
}

void DeathmatchPreStartPhase::on_running() {
    if (auto text = MapLoading::waitingText()) {
        UiStateManager::setNotifyMessage(*text, 10);
        DeathmatchActionView::update();
        return;
    }
    if (!mBegun) begin();
    PhaseHelpers::playFreezeCountdown(mCurrentTick);
    mCurrentTick--;
    DeathmatchActionView::update();

    if (mCurrentTick <= 0) {
        PhaseManager::updatePhase(std::make_unique<DeathmatchActionPhase>());
    }
}

void DeathmatchPreStartPhase::on_exit() { PhaseHelpers::playActionStartSound(); }

} // namespace xbf::game
