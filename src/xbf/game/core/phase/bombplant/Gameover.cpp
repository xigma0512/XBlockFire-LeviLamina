#include "xbf/game/core/phase/bombplant/Gameover.h"

#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "mc/deps/core/math/Vec3.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/Idle.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"

#include "ll/api/io/Logger.h"

namespace xbf::game {

namespace {
constexpr const char* ROUND_END_SOUND_ID = "mob.wolf.whine";

void respawnPlayers() {
    for (auto* player : xbf::allPlayers()) {
        xbf::setGameMode(*player, xbf::GameMode::Adventure);
        xbf::teleport(*player, xbf::defaultSpawnLocation());
        setupLobbyPlayer(*player);
        // as in deathmatch: nobody can be hit (and "killed" into spectator mode) in the lobby
        prop::setAlive(*player, false);
        prop::setNative(*player, prop::kCanUseItem, false);
    }
}

void showScoreboard() {
    std::string stat;
    for (auto* player : MemberManager::getPlayers()) {
        auto name = xbf::nameOf(*player);
        stat += name + " | K:" + PhaseHelpers::jsVariableText(name + ".kills")
              + " D:" + PhaseHelpers::jsVariableText(name + ".deaths") + "\n";
    }
    HudDriver::chat(stat);
}
} // namespace

void GameOverPhase::on_entry() {
    mCurrentTick = BombPlantConfig::GAMEOVER_TIME;
    auto winner  = PhaseHelpers::variableTeam("winner");
    if (winner) UiStateManager::setRoundEndMessage(*winner, true);
    xbf::logger().info(
        "BombPlant: game over, winner {} (attacker {} : {} defender)", winner ? toString(*winner) : "none",
        variableNumber("attacker_score", 0), variableNumber("defender_score", 0)
    );

    Sound::playTo(ROUND_END_SOUND_ID, xbf::allPlayers(), SoundOptions{.volume = 1.0f, .pitch = 0.8f});
}

void GameOverPhase::on_running() {
    mCurrentTick--;
    mHud.update();
    transitions();
}

void GameOverPhase::on_exit() {
    DroppedWeapons::clearAll();
    resetC4ToIdle();
    respawnPlayers();
    showScoreboard();
}

void GameOverPhase::transitions() {
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<IdlePhase>());
}

} // namespace xbf::game
