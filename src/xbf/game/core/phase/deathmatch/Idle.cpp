#include "xbf/game/core/phase/deathmatch/Idle.h"

#include "xbf/api/Output.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/Lang.h"

namespace xbf::game {

namespace {
constexpr const char* WAITING_COUNTDOWN_START_SOUND_ID  = "random.toast";
constexpr const char* WAITING_COUNTDOWN_CANCEL_SOUND_ID = "block.false_permissions";

void initializePlayers() {
    for (auto* player : MemberManager::getPlayers()) LoadoutManager::initializePlayer(*player);
}

void initializeVariables() { DeathmatchState::reset(MemberManager::getPlayers()); }
} // namespace

void DeathmatchIdlePhase::on_entry() {
    mCurrentTick = COUNTDOWN_TIME;
    MemberManager::restoreChosenTeams();
}

void DeathmatchIdlePhase::on_running() {
    auto members          = MemberManager::getPlayers();
    bool ready            = MemberManager::startState() == MemberManager::StartState::Ready;
    bool countdownWasIdle = mCurrentTick == COUNTDOWN_TIME;

    if (ready) {
        if (countdownWasIdle)
            Sound::playTo(WAITING_COUNTDOWN_START_SOUND_ID, members, SoundOptions{.volume = 1.0f, .pitch = 1.2f});
        mCurrentTick--;
    }

    if (mCurrentTick != COUNTDOWN_TIME && !ready) {
        mCurrentTick = COUNTDOWN_TIME;
        Sound::playTo(WAITING_COUNTDOWN_CANCEL_SOUND_ID, members, SoundOptions{.volume = 1.0f, .pitch = 0.8f});
    }

    mHud.update();
    // The room's mode may have been changed since this phase began.
    if (mCurrentTick <= 0) PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
}

void DeathmatchIdlePhase::on_exit() {
    MemberManager::assignTeams();
    initializePlayers();
    initializeVariables();
}

} // namespace xbf::game
