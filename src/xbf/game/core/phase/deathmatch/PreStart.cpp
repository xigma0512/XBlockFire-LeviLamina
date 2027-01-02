#include "xbf/game/core/phase/deathmatch/PreStart.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

void DeathmatchPreStartPhase::on_entry() {
    PlayerDeathHandler::finishRound(room().id());
    PhaseHelpers::closeLobbyMenus(room());
    PhaseHelpers::clearBattlefield(room());
    for (auto* player : room().players()) {
        auto team = MemberManager::getPlayerTeam(*player);

        if (team == TeamEnum::Spectator) {
            PlayerInventory::clear(*player); // weapons tried in the lobby
            prop::setNative(*player, prop::kCanUseItem, false);
            PhaseHelpers::spectate(*player);
            continue;
        }

        BodyPlacement::put(*player, DeathmatchSpawn::randomSpawn(room().gameMapId(), team).toVec3());
        xbf::setGameMode(*player, xbf::GameMode::Adventure);
        xbf::setInputPermission(*player, "lateral_movement", false);
        prop::setAlive(*player, true);
        prop::setNative(*player, prop::kCanUseItem, false);
        room().activeMode().applyLoadout(*player);
    }

    PhaseHelpers::announceMap(room());
    room().mapLoading().start();
}

void DeathmatchPreStartPhase::begin() {
    mBegun = true;
    for (auto* player : room().players()) {
        if (MemberManager::isFighting(*player)) InvincibilitySystem::setInvincible(*player, 100);
    }
    PhaseHelpers::playRoundStartSound(room());
}

void DeathmatchPreStartPhase::on_running() {
    if (auto text = room().mapLoading().waitingText()) {
        gameEvents::matchNotice().emit({room().id(), MatchNoticeEvent::Kind::News, *text, 10});
        gameEvents::phaseTicked().emit(room().id());
        return;
    }
    if (!mBegun) begin();
    PhaseHelpers::playFreezeCountdown(room(), mCurrentTick);
    mCurrentTick--;
    gameEvents::phaseTicked().emit(room().id());

    if (mCurrentTick <= 0) {
        PhaseHelpers::playActionStartSound(room());
        room().phases().updatePhase(std::make_unique<DeathmatchActionPhase>());
    }
}

void DeathmatchPreStartPhase::on_exit() {}

} // namespace xbf::game
