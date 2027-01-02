#include "xbf/game/core/phase/deathmatch/Action.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/drops/HealthPacks.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/deathmatch/Gameover.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

namespace xbf::game {

namespace {
constexpr const char* SUDDEN_DEATH_START_SOUND_ID = "mob.wither.spawn";
} // namespace

DeathmatchActionPhase::~DeathmatchActionPhase() { cleanup(); }

void DeathmatchActionPhase::on_entry() {
    mPlayerLeaveSub = events::playerLeave().subscribe([this](Player& player) {
        cancelRespawn(xbf::idOf(player));
        closeShop(xbf::idOf(player));
    });

    mRoomLeaveSub = gameEvents::leavingRoom().subscribe([this](Player& player) {
        cancelRespawn(xbf::idOf(player));
        closeShop(xbf::idOf(player));
    });

    for (auto* player : room().players()) {
        if (prop::isAlive(*player).value_or(false)) {
            xbf::setInputPermission(*player, "lateral_movement", true);
            PhaseHelpers::letGoOfThrowable(*player);
            prop::setNative(*player, prop::kCanUseItem, true);

            openShop(xbf::idOf(*player));
        }
    }
    gameEvents::roundStarted().emit(room().id());
}

void DeathmatchActionPhase::on_running() {
    if (!DeathmatchState::isSuddenDeath(room().variables())) mCurrentTick--;
    respawnNewMembers();
    gameEvents::phaseTicked().emit(room().id());
    transitions();
}

void DeathmatchActionPhase::on_exit() { cleanup(); }

void DeathmatchActionPhase::cleanup() {
    HealthPacks::clearAll(room().id());
    if (mPlayerLeaveSub) {
        events::playerLeave().unsubscribe(mPlayerLeaveSub);
        mPlayerLeaveSub = 0;
    }
    if (mRoomLeaveSub) {
        gameEvents::leavingRoom().unsubscribe(mRoomLeaveSub);
        mRoomLeaveSub = 0;
    }

    for (auto const& [id, task] : mRespawnTasks) scheduler().clearRun(task.id);
    mRespawnTasks.clear();

    for (auto const& [id, taskId] : mShopTasks) scheduler().clearRun(taskId);
    mShopTasks.clear();
}

void DeathmatchActionPhase::openShop(PlayerId playerId) {
    closeShop(playerId); // of the previous life
    mShopTasks[playerId] = scheduler().runTimeout(
        [this, playerId] {
            mShopTasks.erase(playerId);
            if (auto* p = xbf::findPlayer(playerId); p && xbf::isValid(p)) xbf::closeAllForms(*p);
        },
        DeathmatchConfig::SHOP_TIME
    );
}

void DeathmatchActionPhase::closeShop(PlayerId playerId) {
    auto it = mShopTasks.find(playerId);
    if (it == mShopTasks.end()) return;

    scheduler().clearRun(it->second);
    mShopTasks.erase(it);
}

void DeathmatchActionPhase::respawnNewMembers() {
    for (auto* player : room().players()) {
        if (MemberManager::getPlayerTeam(*player) == TeamEnum::Spectator) {
            cancelRespawn(xbf::idOf(*player)); // moved here by an admin while waiting
            continue;
        }
        if (!prop::isAlive(*player).value_or(false)) queueRespawn(*player); // does nothing when already queued
    }
}

void DeathmatchActionPhase::queueRespawn(Player& player) {
    PlayerId playerId = xbf::idOf(player);
    if (mRespawnTasks.contains(playerId)) return;

    int    delay = DeathmatchConfig::respawnDelay(room().rules().deathmatch);
    TaskId task  = scheduler().runTimeout(
        [this, playerId] {
            mRespawnTasks.erase(playerId);
            respawn(playerId);
        },
        delay
    );
    mRespawnTasks[playerId] = RespawnTask{task, scheduler().currentTick() + delay};
}

void DeathmatchActionPhase::cancelRespawn(PlayerId playerId) {
    auto it = mRespawnTasks.find(playerId);
    if (it == mRespawnTasks.end()) return;

    scheduler().clearRun(it->second.id);
    mRespawnTasks.erase(it);
}

std::optional<int> DeathmatchActionPhase::ticksUntilRespawn(PlayerId playerId) const {
    auto it = mRespawnTasks.find(playerId);
    if (it == mRespawnTasks.end()) return std::nullopt;
    return (int)(it->second.tick - scheduler().currentTick());
}

void DeathmatchActionPhase::respawn(PlayerId playerId) {
    Player* player = xbf::findPlayer(playerId);
    if (!player) return;
    if (!xbf::isValid(player)) return;
    if (room().gameMode() != GameModeEnum::Deathmatch) return;
    if (&room().phases().getPhase() != this) return;
    if (!MemberManager::includePlayer(*player)) return;
    if (prop::isAlive(*player).value_or(false)) return;

    MemberManager::applyPendingTeam(*player);
    auto team = MemberManager::getPlayerTeam(*player);
    if (team != TeamEnum::Attacker && team != TeamEnum::Defender) return;

    TeammateView::stop(*player);
    BodyPlacement::put(*player, DeathmatchSpawn::randomSpawn(room().map(), team).toVec3());
    xbf::setGameMode(*player, xbf::GameMode::Adventure);
    xbf::setInputPermission(*player, "lateral_movement", true);
    prop::setAlive(*player, true);
    prop::setNative(*player, prop::kCanUseItem, true);
    InvincibilitySystem::setInvincible(*player, 100);

    room().stats().startLife(*player);

    room().activeMode().applyLoadout(*player);

    openShop(playerId);
}

void DeathmatchActionPhase::transitions() {
    auto scores = DeathmatchState::getScores(room().variables());

    int attackerCount = (int)room().players({.team = TeamEnum::Attacker}).size();
    int defenderCount = (int)room().players({.team = TeamEnum::Defender}).size();

    if (attackerCount == 0) return finish(TeamEnum::Defender);
    if (defenderCount == 0) return finish(TeamEnum::Attacker);

    if (scores.attacker >= room().rules().deathmatch.winningScore) return finish(TeamEnum::Attacker);
    if (scores.defender >= room().rules().deathmatch.winningScore) return finish(TeamEnum::Defender);

    if (mCurrentTick > 0) return;
    if (scores.attacker > scores.defender) return finish(TeamEnum::Attacker);
    if (scores.defender > scores.attacker) return finish(TeamEnum::Defender);

    if (!DeathmatchState::isSuddenDeath(room().variables())) {
        DeathmatchState::startSuddenDeath(room().variables());
        Sound::playTo(SUDDEN_DEATH_START_SOUND_ID, room().present());
        Chat::announce(cat(FC::Red, L::translate("deathmatch.sudden_death")), room().present());
    }
}

void DeathmatchActionPhase::finish(TeamEnum winner) {
    // Everybody can go on shooting, but the result stands from now on.
    DeathmatchState::setWinner(room().variables(), winner);
    room().stats().freeze();
    room().phases().updatePhase(std::make_unique<DeathmatchGameOverPhase>());
}

} // namespace xbf::game
