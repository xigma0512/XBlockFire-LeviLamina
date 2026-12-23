#include "xbf/game/core/mode/deathmatch/DeathmatchMode.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/core/phase/deathmatch/PreStart.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/shop/DeathmatchShop.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include <string_view>

namespace xbf::game {

namespace {
// As long as the player has the shop item: it is taken away after the shop time and on death.
bool canOpenShop(Player& player) {
    std::string_view phaseId = PhaseManager::getPhase().phaseId();
    return (phaseId == DeathmatchPhaseEnum::PreStart || phaseId == DeathmatchPhaseEnum::Action)
        && prop::isAlive(player).value_or(false) && xbf::findItem(player, SHOP_ITEM_ID);
}
} // namespace

std::unique_ptr<IPhaseHandler> DeathmatchMode::createIdlePhase() { return std::make_unique<DeathmatchIdlePhase>(); }

std::unique_ptr<IPhaseHandler> DeathmatchMode::createForceStartPhase() {
    return std::make_unique<DeathmatchPreStartPhase>();
}

void DeathmatchMode::prepareMatch() {
    MemberManager::assignTeams();
    auto players = MemberManager::getPlayers();
    for (auto* player : players) LoadoutManager::initialize(*player);
    DeathmatchState::reset(players);
}

void DeathmatchMode::onPlayerDeath(Player& deadPlayer, Player* attacker) {
    PlayerInventory::clear(deadPlayer);
    xbf::closeAllForms(deadPlayer);
    xbf::setGameMode(deadPlayer, xbf::GameMode::Spectator);

    if (attacker) {
        auto attackerTeam   = MemberManager::getPlayerTeam(*attacker);
        auto deadPlayerTeam = MemberManager::getPlayerTeam(deadPlayer);

        if (attackerTeam != deadPlayerTeam && (attackerTeam == TeamEnum::Attacker || attackerTeam == TeamEnum::Defender)
            && (deadPlayerTeam == TeamEnum::Attacker || deadPlayerTeam == TeamEnum::Defender)) {
            DeathmatchState::addTeamScore(attackerTeam);
        }
    }

    auto& phase = PhaseManager::getPhase();
    if (phase.phaseId() == DeathmatchPhaseEnum::Action) {
        static_cast<DeathmatchActionPhase&>(phase).queueRespawn(deadPlayer);
    }
}

void DeathmatchMode::openShop(Player& player) {
    PlayerId id = xbf::idOf(player);
    if (!canOpenShop(player)) {
        scheduler().run([id] {
            if (auto* p = xbf::findPlayer(id))
                xbf::sendMessage(*p, cat(FC::Red, L::translate("shop.error.not_buying")));
        });
        return;
    }

    scheduler().run([id] {
        if (auto* p = xbf::findPlayer(id)) DeathmatchShop::open(*p, true, canOpenShop);
    });
}

void DeathmatchMode::applyLoadout(Player& player) { DeathmatchLoadout::apply(player); }

void registerDeathmatchMode() { GameModeRegistry::registerMode(std::make_shared<DeathmatchMode>()); }

} // namespace xbf::game
