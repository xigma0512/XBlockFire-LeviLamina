#include "xbf/game/core/phase/deathmatch/PreStart.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"
#include "xbf/game/core/phase/MapLoading.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

void DeathmatchPreStartPhase::on_entry() {
    PlayerDeathHandler::finishRound();
    PhaseHelpers::closeLobbyMenus();
    PhaseHelpers::clearBattlefield();
    for (auto* player : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*player);

        if (team == TeamEnum::Spectator) {
            PlayerInventory::clear(*player); // weapons tried in the lobby
            prop::setNative(*player, prop::kCanUseItem, false);
            PhaseHelpers::spectate(*player);
            continue;
        }

        BodyPlacement::put(*player, DeathmatchSpawn::randomSpawn(team).toVec3());
        xbf::setGameMode(*player, xbf::GameMode::Adventure);
        xbf::setInputPermission(*player, "lateral_movement", false);
        prop::setAlive(*player, true);
        prop::setNative(*player, prop::kCanUseItem, false);
        gameroom().activeMode().applyLoadout(*player);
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
        gameEvents::matchNotice().emit({MatchNoticeEvent::Kind::News, *text, 10});
        gameEvents::phaseTicked().emit();
        return;
    }
    if (!mBegun) begin();
    PhaseHelpers::playFreezeCountdown(mCurrentTick);
    mCurrentTick--;
    gameEvents::phaseTicked().emit();

    if (mCurrentTick <= 0) {
        PhaseHelpers::playActionStartSound();
        PhaseManager::updatePhase(std::make_unique<DeathmatchActionPhase>());
    }
}

void DeathmatchPreStartPhase::on_exit() {}

} // namespace xbf::game
