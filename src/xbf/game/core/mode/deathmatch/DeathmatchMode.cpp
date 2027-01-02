#include "xbf/game/core/mode/deathmatch/DeathmatchMode.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/drops/HealthPacks.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchShopRules.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/RoomKeeper.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/core/phase/deathmatch/PreStart.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"

namespace xbf::game {

std::unique_ptr<IPhaseHandler> DeathmatchMode::createIdlePhase() { return std::make_unique<DeathmatchIdlePhase>(); }

std::unique_ptr<IPhaseHandler> DeathmatchMode::createForceStartPhase() {
    return std::make_unique<DeathmatchPreStartPhase>();
}

void DeathmatchMode::prepareMatch(Room& room) {
    room.beginMatch();
    MemberManager::assignTeams(room.id());
    RoomKeeper::fillWithBots(room);
    auto players = room.players();
    for (auto* player : players) LoadoutManager::initialize(*player);
    DeathmatchState::reset(room, players);
}

void DeathmatchMode::onPlayerDeath(Room& room, Player& deadPlayer, Player* attacker, Vec3 const& place) {
    PlayerInventory::clear(deadPlayer);
    xbf::closeAllForms(deadPlayer);
    TeammateView::die(deadPlayer, place);

    if (attacker) {
        auto attackerTeam   = MemberManager::getPlayerTeam(*attacker);
        auto deadPlayerTeam = MemberManager::getPlayerTeam(deadPlayer);

        if (attackerTeam != deadPlayerTeam && (attackerTeam == TeamEnum::Attacker || attackerTeam == TeamEnum::Defender)
            && (deadPlayerTeam == TeamEnum::Attacker || deadPlayerTeam == TeamEnum::Defender)) {
            DeathmatchState::addTeamScore(room.variables(), attackerTeam);
            if (DeathmatchState::getWinner(room.variables()) == TeamEnum::Spectator) HealthPacks::drop(room, place);
        }
    }

    auto& phase = room.phases().getPhase();
    if (phase.phaseId() == DeathmatchPhaseEnum::Action) {
        static_cast<DeathmatchActionPhase&>(phase).queueRespawn(deadPlayer);
    }
}

char const* DeathmatchMode::shopClosedReason(Player& player) { return DeathmatchShopRules::closedReason(player); }

void DeathmatchMode::applyLoadout(Player& player) { DeathmatchLoadout::apply(player); }

void registerDeathmatchMode() { GameModeRegistry::registerMode(std::make_shared<DeathmatchMode>()); }

} // namespace xbf::game
