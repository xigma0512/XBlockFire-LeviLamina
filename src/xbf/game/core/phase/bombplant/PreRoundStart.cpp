#include "xbf/game/core/phase/bombplant/PreRoundStart.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/phase/MapLoading.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Buying.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/core/players/PlayerDeathHandler.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"
#include "xbf/game/world/MapRegister.h"

#include <array>

namespace xbf::game {

namespace {

void initializePlayers() {
    int pointLimit = BombPlantShopRules::pointLimit();
    for (auto* player : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*player);
        if (team == TeamEnum::Spectator) {
            xbf::setGameMode(*player, xbf::GameMode::Spectator);
            prop::setAlive(*player, false); // moved here by an admin during the match
            continue;
        }

        xbf::setInputPermission(*player, "lateral_movement", false);

        prop::setAlive(*player, true);
        prop::setNative(*player, prop::kCanUseItem, false);

        xbf::setGameMode(*player, xbf::GameMode::Adventure);

        xbf::removeTag(*player, "attacker");
        xbf::removeTag(*player, "defender");
        xbf::addTag(*player, team == TeamEnum::Attacker ? "attacker" : "defender");

        bool reset = EconomyManager::sanitizeForCurrentRound(*player, pointLimit);
        if (reset) xbf::sendMessage(*player, L::translate("shop.loadout.reset"));
    }
}

void teleportPlayers() {
    auto const& gameMap = MapRegister::getMap(gameroom().gameMapId());

    std::array<int, 3> nextSpawnIndex = {0, 0, 0}; // Attacker, Defender, Spectator

    for (auto* player : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*player);

        std::vector<Position> const* spawns = nullptr;
        switch (team) {
        case TeamEnum::Attacker: spawns = &gameMap.positions.spawns.Attacker; break;
        case TeamEnum::Defender: spawns = &gameMap.positions.spawns.Defender; break;
        case TeamEnum::Spectator: spawns = &gameMap.positions.spawns.Spectator; break;
        }
        if (!spawns || spawns->empty()) continue;

        int  idx        = nextSpawnIndex[(int)team]++ % (int)spawns->size();
        auto const& pos = (*spawns)[(size_t)idx];
        BodyPlacement::put(*player, pos.toVec3());
    }
}

void resetPlayerInventory() {
    for (auto* player : MemberManager::getPlayers()) {
        xbf::clearItemType(*player, ItemIds::C4);

        if (!prop::isAlive(*player).value_or(false)) {
            PlayerInventory::clear(*player);
            if (MemberManager::getPlayerTeam(*player) == TeamEnum::Spectator) continue;
            HotbarManager::sendHotbar(*player, HotbarTemplate::initSpawn());
        } else {
            PlayerInventory::clearOutsideHotbar(*player);
            auto hotbar = HotbarManager::getPlayerHotbar(*player);
            HotbarManager::resetItems(hotbar);
            HotbarManager::sendHotbar(*player, hotbar);
        }
    }

    PhaseHelpers::giveDefusers();

    auto attackers = MemberManager::getPlayers({.team = TeamEnum::Attacker});
    if (!attackers.empty()) {
        // Rather a person than a test bot.
        auto humans = attackers;
        std::erase_if(humans, [](Player* player) { return isSimulated(*player); });
        if (!humans.empty()) attackers = std::move(humans);

        size_t idx = (size_t)(xbf::math::random() * (double)attackers.size());
        if (idx >= attackers.size()) idx = attackers.size() - 1;
        Player* c4Player = attackers[idx];

        auto hotbar           = HotbarManager::getPlayerHotbar(*c4Player);
        hotbar.items[C4_SLOT] = xbf::makeItem(ItemIds::C4); // not slot-locked
        HotbarManager::sendHotbar(*c4Player, hotbar);
    }

    for (auto* player : MemberManager::getPlayers()) TeamArmor::equip(*player);
}

} // namespace

void PreRoundStartPhase::on_entry() {
    PlayerDeathHandler::finishRound();
    MatchStats::startRound();
    for (auto* player : MemberManager::getPlayers()) TeammateView::stop(*player); // before they get their equipment
    PhaseHelpers::clearBattlefield();
    resetC4ToIdle();
    // After the sides were switched: an admin names the team of the new round. Not "alive" = starts with a new inventory.
    for (auto* player : MemberManager::applyPendingTeams()) prop::setAlive(*player, false);
    teleportPlayers();
    resetPlayerInventory();
    initializePlayers();

    bool firstRound = variableNumber("attacker_score", 0) + variableNumber("defender_score", 0) == 0;
    if (firstRound) {
        PhaseHelpers::closeLobbyMenus();
        PhaseHelpers::announceMap();
        MapLoading::start();
    }
}

void PreRoundStartPhase::on_running() { transitions(); }

void PreRoundStartPhase::transitions() { PhaseManager::updatePhase(std::make_unique<BuyingPhase>()); }

} // namespace xbf::game
