#include "xbf/game/core/phase/bombplant/Buying.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Action.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/ItemStackFactory.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

namespace {
constexpr const char* START_ROUND_SOUND_ID           = "mob.villager.idle";
constexpr const char* ACTION_START_SOUND_ID          = "mob.blaze.shoot";
constexpr const char* BUYING_COUNTDOWN_TICK_SOUND_ID = "random.click";

void playBuyingCountdown(int currentTick) {
    if (currentTick <= 5 * 20 && currentTick > 0 && currentTick % 20 == 0) {
        Sound::playTo(
            BUYING_COUNTDOWN_TICK_SOUND_ID,
            MemberManager::getPlayers(),
            SoundOptions{.volume = 1.0f, .pitch = 1.5f}
        );
    }
}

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

        // clear feather(shop)
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[8] = ItemStack{};
        HotbarManager::sendHotbar(*player, hotbar);

        xbf::closeAllForms(*player);
    }
}
} // namespace

void BuyingPhase::on_entry() {
    if (mCurrentTick == BombPlantConfig::BUYING_TIME) {
        Sound::playTo(START_ROUND_SOUND_ID, MemberManager::getPlayers(), SoundOptions{.volume = 1.0f});
        sendShopItem();
    }
}

void BuyingPhase::on_running() {
    playBuyingCountdown(mCurrentTick);
    mCurrentTick--;
    mHud.update();
    transitions();
}

void BuyingPhase::on_exit() {
    Sound::playTo(
        ACTION_START_SOUND_ID,
        MemberManager::getPlayers(),
        SoundOptions{.volume = 1.0f, .pitch = 1.2f}
    );
    restorePlayerDefaults();
}

void BuyingPhase::transitions() {
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<ActionPhase>());
}

} // namespace xbf::game
