#include "xbf/game/core/phase/bombplant/PreRoundStart.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/ItemManager.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Buying.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/util/ItemStackFactory.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"
#include "xbf/game/world/MapRegister.h"

#include <array>

namespace xbf::game {

namespace {

void resetC4State() { resetC4ToIdle(); }

void initializePlayers() {
    for (auto* player : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*player);
        if (team == TeamEnum::Spectator) {
            xbf::setGameMode(*player, xbf::GameMode::Spectator);
            continue;
        }

        xbf::setInputPermission(*player, "lateral_movement", false);

        prop::setAlive(*player, true);
        prop::setNative(*player, prop::kCanUseItem, false);

        xbf::setGameMode(*player, xbf::GameMode::Adventure);

        xbf::addEffect(*player, "regeneration", 400, 255);
        xbf::addEffect(*player, "hunger", 100, 255, false);

        // PORT-FIX: the player may have left within the 120 ticks; re-resolve by id.
        PlayerId id = xbf::idOf(*player);
        scheduler().runTimeout(
            [id] {
                if (auto* p = xbf::findPlayer(id)) xbf::addEffect(*p, "saturation", 1, 5, false);
            },
            120
        );

        xbf::removeTag(*player, "attacker");
        xbf::removeTag(*player, "defender");
        xbf::addTag(*player, team == TeamEnum::Attacker ? "attacker" : "defender");

        int pointLimit = EquipmentPointManager::getPointLimit(
            (int)variableNumber("attacker_score", 0),
            (int)variableNumber("defender_score", 0)
        );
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
        // PORT-FIX: the original crashes on an empty spawn list (modulo by zero / undefined position).
        if (!spawns || spawns->empty()) continue;

        int  idx        = nextSpawnIndex[(int)team]++ % (int)spawns->size();
        auto const& pos = (*spawns)[(size_t)idx];
        xbf::teleport(*player, pos.toVec3());
    }
}

void equipTeamArmor(Player& player, bool attacker) {
    using Item = Config::uncommon_items::Item;
    struct Piece {
        ArmorSlot slot;
        Item      attackerItem;
        Item      defenderItem;
    };
    static constexpr std::array<Piece, 4> pieces = {{
        {ArmorSlot::Head, Item::attacker_helmet, Item::defender_helmet},
        {ArmorSlot::Chest, Item::attacker_chestplate, Item::defender_chestplate},
        {ArmorSlot::Legs, Item::attacker_leggings, Item::defender_leggings},
        {ArmorSlot::Feet, Item::attacker_boots, Item::defender_boots},
    }};
    for (auto const& piece : pieces) {
        auto item = UnCommonItems::getItem(attacker ? piece.attackerItem : piece.defenderItem);
        if (item) xbf::setArmor(player, piece.slot, *item);
    }
}

void resetPlayerInventory() {
    for (auto* player : MemberManager::getPlayers()) {
        xbf::clearItemType(*player, "xblockfire:c4");

        if (!prop::isAlive(*player).value_or(false)) {
            HotbarManager::sendHotbar(*player, HotbarTemplate::initSpawn());
        } else {
            auto hotbar = HotbarManager::getPlayerHotbar(*player);
            HotbarManager::resetItems(hotbar);
            HotbarManager::sendHotbar(*player, hotbar);
        }
    }

    for (auto* player : MemberManager::getPlayers({.team = TeamEnum::Defender})) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[3] = ItemStackFactory::create(
            ItemStackInfo{.type = "xblockfire:defuser", .lockMode = ItemLockMode::LockInSlot}
        );
        HotbarManager::sendHotbar(*player, hotbar);
    }

    auto attackers = MemberManager::getPlayers({.team = TeamEnum::Attacker});
    if (!attackers.empty()) {
        size_t idx = (size_t)(xbf::math::random() * (double)attackers.size());
        if (idx >= attackers.size()) idx = attackers.size() - 1;
        Player* c4Player = attackers[idx];

        auto hotbar     = HotbarManager::getPlayerHotbar(*c4Player);
        hotbar.items[3] = xbf::makeItem("xblockfire:c4"); // not slot-locked
        HotbarManager::sendHotbar(*c4Player, hotbar);
    }

    auto defenders = MemberManager::getPlayers({.team = TeamEnum::Defender});
    for (auto* player : attackers) equipTeamArmor(*player, true);
    for (auto* player : defenders) equipTeamArmor(*player, false);
}

} // namespace

void PreRoundStartPhase::on_entry() {
    DroppedWeapons::clearAll();
    resetC4State();
    teleportPlayers();
    resetPlayerInventory();
    initializePlayers();
}

void PreRoundStartPhase::on_running() { transitions(); }

void PreRoundStartPhase::transitions() { PhaseManager::updatePhase(std::make_unique<BuyingPhase>()); }

} // namespace xbf::game
