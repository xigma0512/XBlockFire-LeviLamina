#include "xbf/game/core/phase/bombplant/Buying.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Action.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/ItemStackFactory.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

namespace {
void sendShopItem() {
    for (auto* player : MemberManager::getPlayers()) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[8] = ItemStackFactory::create(
            ItemStackInfo{.type = "minecraft:feather", .lockMode = ItemLockMode::LockInSlot}
        );
        HotbarManager::sendHotbar(*player, hotbar);
    }
}

void restorePlayerDefaults() {
    for (auto* player : MemberManager::getPlayers()) {
        xbf::setInputPermission(*player, "lateral_movement", true);
        prop::setNative(*player, prop::kCanUseItem, true);

        if (prop::isAlive(*player).value_or(false) && MemberManager::getPlayerTeam(*player) != TeamEnum::Spectator) {
            LateShop::open(*player);
            continue;
        }
        xbf::clearItemType(*player, "minecraft:feather");
        xbf::closeAllForms(*player);
    }
}
} // namespace

void BuyingPhase::on_entry() {
    if (mCurrentTick == BombPlantConfig::BUYING_TIME) {
        PhaseHelpers::playRoundStartSound();
        UiStateManager::setPhaseMessage(cat(FC::Yellow, L::translate("round.buying")), mCurrentTick);
        sendShopItem();
    }
}

void BuyingPhase::on_running() {
    PhaseHelpers::playFreezeCountdown(mCurrentTick);
    mCurrentTick--;
    mHud.update();
    transitions();
}

void BuyingPhase::on_exit() {
    PhaseHelpers::playActionStartSound();
    restorePlayerDefaults();
}

void BuyingPhase::transitions() {
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<ActionPhase>());
}

} // namespace xbf::game
