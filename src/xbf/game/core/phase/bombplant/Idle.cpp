#include "xbf/game/core/phase/bombplant/Idle.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Output.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/ItemStackFactory.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game {

namespace {
constexpr const char* WAITING_COUNTDOWN_START_SOUND_ID  = "random.toast";
constexpr const char* WAITING_COUNTDOWN_CANCEL_SOUND_ID = "block.false_permissions";

void initializePlayers() {
    for (auto* player : MemberManager::getPlayers()) {
        LoadoutManager::initializePlayer(*player);
        HotbarManager::sendHotbar(*player, HotbarTemplate::initSpawn());
    }

    for (auto* player : MemberManager::getPlayers({.team = TeamEnum::Defender})) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[3] = ItemStackFactory::create(
            ItemStackInfo{.type = "xblockfire:defuser", .lockMode = ItemLockMode::LockInSlot}
        );
        HotbarManager::sendHotbar(*player, hotbar);
    }
}

void initializeVariable() {
    resetVariables();
    MatchStats::reset();
    setVariable("attacker_score", 0);
    setVariable("defender_score", 0);
    for (auto* player : MemberManager::getPlayers()) {
        auto name = xbf::nameOf(*player);
        setVariable(name + ".kills", 0);
        setVariable(name + ".deaths", 0);
    }
}
} // namespace

void IdlePhase::on_entry() {
    mCurrentTick = BombPlantConfig::IDLE_TIME;
    MemberManager::restoreChosenTeams();
}

void IdlePhase::on_running() {
    auto members          = MemberManager::getPlayers();
    bool ready            = MemberManager::startState() == MemberManager::StartState::Ready;
    bool countdownWasIdle = mCurrentTick == BombPlantConfig::IDLE_TIME;

    if (ready) {
        if (countdownWasIdle)
            Sound::playTo(WAITING_COUNTDOWN_START_SOUND_ID, members, SoundOptions{.volume = 1.0f, .pitch = 1.2f});
        mCurrentTick--;
    }
    if (mCurrentTick != BombPlantConfig::IDLE_TIME && !ready) {
        mCurrentTick = BombPlantConfig::IDLE_TIME;
        Sound::playTo(WAITING_COUNTDOWN_CANCEL_SOUND_ID, members, SoundOptions{.volume = 1.0f, .pitch = 0.8f});
    }

    mHud.update();
    transitions();
}

void IdlePhase::on_exit() {
    MemberManager::assignTeams();
    initializePlayers();
    initializeVariable();
}

void IdlePhase::transitions() {
    // PORT-FIX: the original went Idle -> Buying, skipping PreRoundStart (teleport to spawns, is_alive,
    // team tags, freeze) for round 1. Script dynamic properties persisted in the world and hid this;
    // here round 1 would end instantly with "Defender-Eliminated". Go through PreRoundStart like
    // forcestart (createForceStartPhase) and every later round do; it switches to Buying next tick.
    // The room's mode may have been changed since this phase began.
    if (mCurrentTick <= 0) PhaseManager::updatePhase(gameroom().activeMode().createForceStartPhase());
}

} // namespace xbf::game
