#include "xbf/game/core/mode/deathmatch/DeathmatchMode.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchConfig.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/core/phase/deathmatch/PreStart.h"
#include "xbf/game/player/MarkerUtils.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/shop/DeathmatchShop.h"
#include "xbf/game/util/FormatCode.h"

#include <string_view>

namespace xbf::game {

namespace {
bool canOpenShop() {
    std::string_view phaseId = PhaseManager::getPhase().phaseId();
    return phaseId == DeathmatchPhaseEnum::PreStart || phaseId == DeathmatchPhaseEnum::Action;
}
} // namespace

std::unique_ptr<IPhaseHandler> DeathmatchMode::createIdlePhase() { return std::make_unique<DeathmatchIdlePhase>(); }

std::unique_ptr<IPhaseHandler> DeathmatchMode::createForceStartPhase() {
    return std::make_unique<DeathmatchPreStartPhase>();
}

std::vector<TaskId> DeathmatchMode::setupModeTasks() {
    // AlliesMarker.updateMark() every 3 ticks (teammate particles dropped; Deathmatch has no marker hook).
    return {scheduler().runInterval([] { MarkerUtils::updateMark(); }, 3)};
}

void DeathmatchMode::onPlayerDeath(Player& deadPlayer, Player* attacker) {
    xbf::clearInventory(deadPlayer);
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

std::optional<int> DeathmatchMode::getShopPointLimit(int /*attackerScore*/, int /*defenderScore*/) {
    return DeathmatchConfig::SHOP_POINT_LIMIT;
}

void DeathmatchMode::openShop(Player& player) {
    PlayerId id = xbf::idOf(player);
    if (!canOpenShop()) {
        scheduler().run([id] {
            if (auto* p = xbf::findPlayer(id))
                xbf::sendMessage(*p, cat(FC::Red, "Deathmatch shop is only available before and during action."));
        });
        return;
    }

    scheduler().run([id] {
        if (auto* p = xbf::findPlayer(id)) DeathmatchShop::open(*p, ShopCategoryId::Primary, true, canOpenShop);
    });
}

void DeathmatchMode::applyLoadout(Player& player) { DeathmatchLoadout::apply(player); }

void registerDeathmatchMode() { GameModeRegistry::registerMode(std::make_shared<DeathmatchMode>()); }

} // namespace xbf::game
