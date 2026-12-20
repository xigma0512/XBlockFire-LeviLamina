#include "xbf/game/core/phase/deathmatch/PreStart.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Action.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

namespace {
constexpr const char* START_ROUND_SOUND_ID           = "mob.villager.idle";
constexpr const char* ACTION_START_SOUND_ID          = "mob.blaze.shoot";
constexpr const char* BUYING_COUNTDOWN_TICK_SOUND_ID = "random.click";

void playCountdown(int currentTick) {
    if (currentTick <= 5 * 20 && currentTick > 0 && currentTick % 20 == 0) {
        Sound::playTo(
            BUYING_COUNTDOWN_TICK_SOUND_ID,
            MemberManager::getPlayers(),
            SoundOptions{.volume = 1.0f, .pitch = 1.5f}
        );
    }
}
} // namespace

void DeathmatchPreStartPhase::on_entry() {
    DroppedWeapons::clearAll();
    for (auto* player : MemberManager::getPlayers()) {
        auto team = MemberManager::getPlayerTeam(*player);

        if (team == TeamEnum::Spectator) {
            xbf::setGameMode(*player, xbf::GameMode::Spectator);
            continue;
        }

        xbf::teleport(*player, DeathmatchSpawn::randomSpawn(team).toVec3());
        xbf::setGameMode(*player, xbf::GameMode::Adventure);
        xbf::setInputPermission(*player, "lateral_movement", false);
        prop::setAlive(*player, true);
        prop::setNative(*player, prop::kCanUseItem, false);
        gameroom().activeMode().applyLoadout(*player);
        xbf::resetHealthToMax(*player);
        xbf::addEffect(*player, "regeneration", 100, 255, false);
        InvincibilitySystem::setInvincible(*player, 100);
    }

    if (mCurrentTick == 10 * 20) {
        Sound::playTo(START_ROUND_SOUND_ID, MemberManager::getPlayers(), SoundOptions{.volume = 1.0f});
    }
}

void DeathmatchPreStartPhase::on_running() {
    playCountdown(mCurrentTick);
    mCurrentTick--;
    mHud.update();

    if (mCurrentTick <= 0) {
        PhaseManager::updatePhase(std::make_unique<DeathmatchActionPhase>());
    }
}

void DeathmatchPreStartPhase::on_exit() {
    Sound::playTo(
        ACTION_START_SOUND_ID,
        MemberManager::getPlayers(),
        SoundOptions{.volume = 1.0f, .pitch = 1.2f}
    );
}

} // namespace xbf::game
