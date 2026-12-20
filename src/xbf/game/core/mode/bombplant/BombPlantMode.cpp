#include "xbf/game/core/mode/bombplant/BombPlantMode.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/c4/C4PhaseHooks.h"
#include "xbf/game/core/c4/C4StateEnum.h"
#include "xbf/game/core/c4/states/Dropped.h"
#include "xbf/game/core/mode/bombplant/EquipmentPointManager.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/phase/bombplant/C4Planted.h"
#include "xbf/game/core/phase/bombplant/Idle.h"
#include "xbf/game/core/phase/bombplant/PreRoundStart.h"
#include "xbf/game/core/phase/bombplant/RoundEnd.h"
#include "xbf/game/player/MarkerUtils.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/shop/BombPlantShop.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

namespace xbf::game {

std::unique_ptr<IPhaseHandler> BombPlantMode::createIdlePhase() { return std::make_unique<IdlePhase>(); }

std::unique_ptr<IPhaseHandler> BombPlantMode::createForceStartPhase() { return std::make_unique<PreRoundStartPhase>(); }

std::vector<TaskId> BombPlantMode::setupModeTasks() {
    // AlliesMarker.updateMark() every 3 ticks (teammate particles dropped; mode hook only).
    return {scheduler().runInterval([] { MarkerUtils::updateMark(); }, 3)};
}

void BombPlantMode::onPlayerDeath(Player& deadPlayer, Player* /*attacker*/) {
    // dropC4 (before the inventory is cleared)
    if (xbf::findItem(deadPlayer, "xblockfire:c4")) {
        C4Manager::updateState(std::make_unique<C4DroppedState>(xbf::location(deadPlayer)));
    }
    xbf::clearInventory(deadPlayer);
    xbf::setGameMode(deadPlayer, xbf::GameMode::Spectator);
}

std::optional<int> BombPlantMode::getShopPointLimit(int attackerScore, int defenderScore) {
    return EquipmentPointManager::getPointLimit(attackerScore, defenderScore);
}

void BombPlantMode::onAlliesMarkerUpdate(Player& viewer, std::vector<Player*> const& /*groupPlayers*/) {
    auto team = MemberManager::getPlayerTeam(viewer);
    if (team != TeamEnum::Attacker) return;

    auto& c4state = C4Manager::getHandler();
    if (c4state.stateTag() != C4StateEnum::Dropped || !c4state.entityId()) return;

    Actor* entity = xbf::findActor(*c4state.entityId());
    if (!entity || !xbf::isValid(entity)) return;

    Vec3 targetLoc  = math::add(xbf::location(*entity), math::v3(0, 2.3, 0));
    auto transform  = MarkerUtils::getMarkerTransform(viewer, targetLoc);
    if (!transform) return;

    auto varMap = MarkerUtils::getVarMap(transform->size, MarkerUtils::kBlue);
    xbf::spawnParticleFor(viewer, "xblockfire:allies_mark", transform->location, varMap);
}

void BombPlantMode::openShop(Player& player) {
    PlayerId id    = xbf::idOf(player);
    auto&    phase = PhaseManager::getPhase();
    if (phase.phaseId() != BombPlantPhaseEnum::Buying) {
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

void registerBombPlantMode() {
    GameModeRegistry::registerMode(std::make_shared<BombPlantMode>());

    // C4 state machine -> bomb-plant phases (Planted.ts imports C4PlantedPhase / RoundEndPhase directly).
    c4PhaseHooks().createC4PlantedPhase = [] { return std::unique_ptr<IPhaseHandler>(std::make_unique<C4PlantedPhase>()); };
    c4PhaseHooks().createRoundEndPhase  = [] { return std::unique_ptr<IPhaseHandler>(std::make_unique<RoundEndPhase>()); };
}

} // namespace xbf::game
