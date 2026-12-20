#include "xbf/game/core/phase/deathmatch/Gameover.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "mc/deps/core/math/Vec3.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Idle.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

namespace {
constexpr const char* ROUND_END_SOUND_ID  = "mob.wolf.whine";
constexpr const char* ROUND_WIN_SOUND_ID  = "random.levelup";
constexpr const char* ROUND_LOSE_SOUND_ID = "respawn_anchor.deplete";

void showScoreboard() {
    std::string stat;
    for (auto* player : MemberManager::getPlayers()) {
        auto name = xbf::nameOf(*player);
        stat += name + " | K:" + std::to_string(DeathmatchState::getKills(name))
              + " D:" + std::to_string(DeathmatchState::getDeaths(name)) + "\n";
    }
    HudDriver::chat(stat);
}
} // namespace

void DeathmatchGameOverPhase::on_entry() {
    mCurrentTick = DeathmatchConfig::GAMEOVER_TIME;
    auto winner  = DeathmatchState::getWinner();

    Sound::playTo(ROUND_END_SOUND_ID, MemberManager::getPlayers(), SoundOptions{.volume = 1.0f, .pitch = 0.8f});
    // getWinner() yields Spectator when never set (the original's `undefined` only before the first reset).
    if (winner != TeamEnum::Spectator) UiStateManager::setRoundEndMessage(winner, true);

    if (winner == TeamEnum::Attacker) {
        Sound::playTo(
            ROUND_WIN_SOUND_ID,
            MemberManager::getPlayers({.team = TeamEnum::Attacker}),
            SoundOptions{.volume = 1.0f, .pitch = 1.2f}
        );
        Sound::playTo(
            ROUND_LOSE_SOUND_ID,
            MemberManager::getPlayers({.team = TeamEnum::Defender}),
            SoundOptions{.volume = 1.0f, .pitch = 0.8f}
        );
    } else if (winner == TeamEnum::Defender) {
        Sound::playTo(
            ROUND_WIN_SOUND_ID,
            MemberManager::getPlayers({.team = TeamEnum::Defender}),
            SoundOptions{.volume = 1.0f, .pitch = 1.2f}
        );
        Sound::playTo(
            ROUND_LOSE_SOUND_ID,
            MemberManager::getPlayers({.team = TeamEnum::Attacker}),
            SoundOptions{.volume = 1.0f, .pitch = 0.8f}
        );
    }

    showScoreboard();
}

void DeathmatchGameOverPhase::on_running() {
    mCurrentTick--;
    mHud.update();
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<DeathmatchIdlePhase>());
}

void DeathmatchGameOverPhase::on_exit() {
    DroppedWeapons::clearAll();
    for (auto* player : MemberManager::getPlayers()) {
        xbf::setGameMode(*player, xbf::GameMode::Adventure);
        xbf::teleport(*player, xbf::defaultSpawnLocation());
        setupLobbyPlayer(*player);
        prop::setAlive(*player, false);
        prop::setNative(*player, prop::kCanUseItem, false);
    }
}

} // namespace xbf::game
