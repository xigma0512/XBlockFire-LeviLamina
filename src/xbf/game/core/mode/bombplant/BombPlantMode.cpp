#include "xbf/game/core/mode/bombplant/BombPlantMode.h"

#include "xbf/api/Actors.h"
#include "xbf/game/core/drops/DropScatter.h"
#include "xbf/game/core/drops/DroppedWeapons.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/RoomKeeper.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/bombplant/Idle.h"
#include "xbf/game/core/phase/bombplant/PreRoundStart.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"

namespace xbf::game {

namespace {
void initializePlayers(Room& room) {
    for (auto* player : room.players()) {
        LoadoutManager::initialize(*player);
        if (MemberManager::getPlayerTeam(*player) == TeamEnum::Spectator) PlayerInventory::clear(*player);
        else HotbarManager::sendHotbar(*player, HotbarTemplate::initSpawn(room.id()));
    }

    PhaseHelpers::giveDefusers(room);
}

void initializeVariable(Room& room) {
    auto& variables = room.variables();
    variables.reset();
    room.stats().reset();
    variables.set("attacker_score", 0);
    variables.set("defender_score", 0);
    for (auto* player : room.players()) {
        auto name = xbf::nameOf(*player);
        variables.set(name + ".kills", 0);
        variables.set(name + ".deaths", 0);
    }
}
} // namespace

std::unique_ptr<IPhaseHandler> BombPlantMode::createIdlePhase() { return std::make_unique<IdlePhase>(); }

std::unique_ptr<IPhaseHandler> BombPlantMode::createForceStartPhase() { return std::make_unique<PreRoundStartPhase>(); }

void BombPlantMode::prepareMatch(Room& room) {
    room.beginMatch();
    MemberManager::assignTeams(room.id());
    RoomKeeper::fillWithBots(room);
    initializePlayers(room);
    initializeVariable(room);
}

void BombPlantMode::onPlayerDeath(Room& room, Player& deadPlayer, Player* /*attacker*/, Vec3 const& place) {
    auto spots = DropScatter::findSpots(place, 2);
    room.c4().dropFrom(deadPlayer, place, spots[0]); // before the inventory is cleared
    DroppedWeapons::dropOnDeath(room.id(), deadPlayer, place, spots[1], spots[0]);
    PlayerInventory::clear(deadPlayer);
    TeammateView::die(deadPlayer, place);
}

char const* BombPlantMode::shopClosedReason(Player& player) {
    return BombPlantShopRules::canBuy(player) ? nullptr : "shop.error.not_buying";
}

void BombPlantMode::applyLoadout(Player& player) { LoadoutManager::applyCurrentHotbar(player); }

void registerBombPlantMode() { GameModeRegistry::registerMode(std::make_shared<BombPlantMode>()); }

} // namespace xbf::game
