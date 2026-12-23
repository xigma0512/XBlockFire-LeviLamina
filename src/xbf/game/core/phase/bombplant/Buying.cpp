#include "xbf/game/core/phase/bombplant/Buying.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/phase/MapLoading.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Action.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/core/shop/ShopTypes.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/hud/views/ActionView.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

namespace {
void sendShopItem() {
    for (auto* player : MemberManager::getPlayers()) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[8] = makeItem(ItemSpec{.type = ItemIds::Shop, .lockMode = ItemLockMode::LockInSlot});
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
        xbf::clearItemType(*player, ItemIds::Shop);
        xbf::closeAllForms(*player);
    }
}
} // namespace

void BuyingPhase::on_entry() { sendShopItem(); }

void BuyingPhase::begin() {
    mBegun = true;
    PhaseHelpers::playRoundStartSound();
    UiStateManager::setPhaseMessage(cat(FC::Yellow, L::translate("round.buying")), mCurrentTick);
}

void BuyingPhase::on_running() {
    if (auto text = MapLoading::waitingText()) {
        UiStateManager::setPhaseMessage(*text, 10);
        ActionView::update();
        return;
    }
    if (!mBegun) begin();
    PhaseHelpers::playFreezeCountdown(mCurrentTick);
    mCurrentTick--;
    ActionView::update();
    transitions();
}

void BuyingPhase::on_exit() {
    restorePlayerDefaults();
}

void BuyingPhase::transitions() {
    if (mCurrentTick > 0) return;
    PhaseHelpers::playActionStartSound();
    PhaseManager::updatePhase(std::make_unique<ActionPhase>());
}

} // namespace xbf::game
