#include "xbf/game/core/phase/deathmatch/Idle.h"

#include "xbf/api/Output.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/PreStart.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Config.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Lang.h"

namespace xbf::game {

namespace {
constexpr const char* WAITING_COUNTDOWN_START_SOUND_ID  = "random.toast";
constexpr const char* WAITING_COUNTDOWN_CANCEL_SOUND_ID = "block.false_permissions";

void randomTeam() {
    auto players = MemberManager::getPlayers();
    PhaseHelpers::shufflePlayers(players);

    int attackTeamCount   = 0;
    int defenderTeamCount = 0;
    for (auto* player : players) {
        if (attackTeamCount <= defenderTeamCount) {
            MemberManager::setPlayerTeam(*player, TeamEnum::Attacker);
            attackTeamCount++;
            xbf::sendMessage(*player, L::translate("game.assigned.attacker"));
        } else {
            MemberManager::setPlayerTeam(*player, TeamEnum::Defender);
            defenderTeamCount++;
            xbf::sendMessage(*player, L::translate("game.assigned.defender"));
        }
    }
}

void initializePlayers() {
    for (auto* player : MemberManager::getPlayers()) LoadoutManager::initializePlayer(*player);
}

void initializeVariables() { DeathmatchState::reset(MemberManager::getPlayers()); }
} // namespace

void DeathmatchIdlePhase::on_entry() { mCurrentTick = COUNTDOWN_TIME; }

void DeathmatchIdlePhase::on_running() {
    auto members          = MemberManager::getPlayers();
    bool countdownWasIdle = mCurrentTick == COUNTDOWN_TIME;

    if ((int)members.size() >= Config::game::AUTO_START_MIN_PLAYER) {
        if (countdownWasIdle)
            Sound::playTo(WAITING_COUNTDOWN_START_SOUND_ID, members, SoundOptions{.volume = 1.0f, .pitch = 1.2f});
        mCurrentTick--;
    }

    if (mCurrentTick != COUNTDOWN_TIME && (int)members.size() < Config::game::AUTO_START_MIN_PLAYER) {
        mCurrentTick = COUNTDOWN_TIME;
        Sound::playTo(WAITING_COUNTDOWN_CANCEL_SOUND_ID, members, SoundOptions{.volume = 1.0f, .pitch = 0.8f});
    }

    mHud.update();
    if (mCurrentTick <= 0) PhaseManager::updatePhase(std::make_unique<DeathmatchPreStartPhase>());
}

void DeathmatchIdlePhase::on_exit() {
    randomTeam();
    initializePlayers();
    initializeVariables();
}

} // namespace xbf::game
