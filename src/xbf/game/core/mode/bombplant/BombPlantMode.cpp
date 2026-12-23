#include "xbf/game/core/mode/bombplant/BombPlantMode.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/bombplant/Idle.h"
#include "xbf/game/core/phase/bombplant/PreRoundStart.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/shop/BombPlantShop.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game {

namespace {
void initializePlayers() {
    for (auto* player : MemberManager::getPlayers()) {
        LoadoutManager::initialize(*player);
        HotbarManager::sendHotbar(*player, HotbarTemplate::initSpawn());
    }

    PhaseHelpers::giveDefusers();
}

void initializeVariable() {
    resetVariables();
    MatchStats::reset();
    setVariable("attacker_score", 0);
    setVariable("defender_score", 0);
    for (auto* player : MemberManager::getPlayers()) {
        auto name = xbf::nameOf(*player);
        setVariable(name + ".kills", 0);
        setVariable(name + ".deaths", 0);
    }
}
} // namespace

std::unique_ptr<IPhaseHandler> BombPlantMode::createIdlePhase() { return std::make_unique<IdlePhase>(); }

std::unique_ptr<IPhaseHandler> BombPlantMode::createForceStartPhase() { return std::make_unique<PreRoundStartPhase>(); }

void BombPlantMode::prepareMatch() {
    MemberManager::assignTeams();
    initializePlayers();
    initializeVariable();
}

void BombPlantMode::onPlayerDeath(Player& deadPlayer, Player* /*attacker*/) {
    C4Manager::dropFrom(deadPlayer); // before the inventory is cleared
    DroppedWeapons::dropOnDeath(deadPlayer);
    PlayerInventory::clear(deadPlayer);
    xbf::setGameMode(deadPlayer, xbf::GameMode::Spectator);
}

void BombPlantMode::openShop(Player& player) {
    PlayerId id = xbf::idOf(player);
    if (!Shop::canBuy(player)) {
        scheduler().run([id] {
            if (auto* p = xbf::findPlayer(id)) xbf::sendMessage(*p, cat(FC::Red, L::translate("shop.error.not_buying")));
        });
        return;
    }

    scheduler().run([id] {
        if (auto* p = xbf::findPlayer(id)) Shop::openShop(*p);
    });
}

void BombPlantMode::applyLoadout(Player& player) { LoadoutManager::applyCurrentHotbar(player); }

void registerBombPlantMode() { GameModeRegistry::registerMode(std::make_shared<BombPlantMode>()); }

} // namespace xbf::game
