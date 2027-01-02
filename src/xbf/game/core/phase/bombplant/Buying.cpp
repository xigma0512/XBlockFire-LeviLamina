#include "xbf/game/core/phase/bombplant/Buying.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/mode/bombplant/LateShop.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/Action.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game {

namespace {
void sendShopItem(Room& room) {
    for (auto* player : room.players({.is_alive = true})) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[8] = makeItem(ItemSpec{.type = ItemIds::Shop, .lockMode = ItemLockMode::LockInSlot});
        HotbarManager::sendHotbar(*player, hotbar);
    }
}

void restorePlayerDefaults(Room& room) {
    for (auto* player : room.players()) {
        xbf::setInputPermission(*player, "lateral_movement", true);
        PhaseHelpers::letGoOfThrowable(*player);
        prop::setNative(*player, prop::kCanUseItem, true);

        if (prop::isAlive(*player).value_or(false) && MemberManager::getPlayerTeam(*player) != TeamEnum::Spectator) {
            LateShop::open(room.id(), *player);
            continue;
        }
        xbf::clearItemType(*player, ItemIds::Shop);
        xbf::closeAllForms(*player);
    }
}
} // namespace

void BuyingPhase::on_entry() {
    if (MatchRules::isFirstRound(room().rules().bombPlant, (int)room().variables().number("attacker_score", 0), (int)room().variables().number("defender_score", 0))) {
        mCurrentTick = BombPlantConfig::firstBuyingTime(room().rules().bombPlant);
    }
    sendShopItem(room());
}

void BuyingPhase::begin() {
    mBegun = true;
    PhaseHelpers::playRoundStartSound(room());
    auto text = cat(FC::Yellow, L::translate("round.buying"));
    if (MatchRules::isOvertime(room().rules().bombPlant, (int)room().variables().number("attacker_score", 0), (int)room().variables().number("defender_score", 0))) {
        text = cat(FC::LightPurple, L::translate("round.overtime"), FC::Gray, " · ", text);
    }
    gameEvents::matchNotice().emit({room().id(), MatchNoticeEvent::Kind::Phase, text, mCurrentTick});
}

void BuyingPhase::on_running() {
    if (auto text = room().mapLoading().waitingText()) {
        gameEvents::matchNotice().emit({room().id(), MatchNoticeEvent::Kind::Phase, *text, 10});
        gameEvents::phaseTicked().emit(room().id());
        return;
    }
    if (!mBegun) begin();
    PhaseHelpers::playFreezeCountdown(room(), mCurrentTick);
    mCurrentTick--;
    gameEvents::phaseTicked().emit(room().id());
    transitions();
}

void BuyingPhase::on_exit() {
    restorePlayerDefaults(room());
}

void BuyingPhase::transitions() {
    if (mCurrentTick > 0) return;
    PhaseHelpers::playActionStartSound(room());
    room().phases().updatePhase(std::make_unique<ActionPhase>());
}

} // namespace xbf::game
