#include "xbf/game/core/phase/deathmatch/Action.h"

#include "xbf/api/Actors.h"
#include "mc/world/actor/player/Player.h"
#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchLoadout.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchSpawn.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/deathmatch/Gameover.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/form/shop/ShopCatalog.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/hud/views/DeathmatchActionView.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <cmath>

namespace xbf::game {

namespace {
constexpr const char* SUDDEN_DEATH_START_SOUND_ID = "mob.wither.spawn";
} // namespace

DeathmatchActionPhase::~DeathmatchActionPhase() { cleanup(); }

void DeathmatchActionPhase::on_entry() {
    mPlayerLeaveSub = events::playerLeave().subscribe([this](Player& player) {
        cancelRespawn(xbf::idOf(player));
        mThrowableCooldowns.erase(xbf::idOf(player));
    });

    for (auto* player : MemberManager::getPlayers()) {
        if (prop::isAlive(*player).value_or(false)) {
            xbf::setInputPermission(*player, "lateral_movement", true);
            prop::setNative(*player, prop::kCanUseItem, true);

            scheduleClearShopItem(xbf::idOf(*player));
        }
    }
}

void DeathmatchActionPhase::on_running() {
    if (!DeathmatchState::isSuddenDeath()) mCurrentTick--;
    respawnNewMembers();
    restockThrowables();
    DeathmatchActionView::update();
    transitions();
}

void DeathmatchActionPhase::on_exit() { cleanup(); }

void DeathmatchActionPhase::cleanup() {
    if (mPlayerLeaveSub) {
        events::playerLeave().unsubscribe(mPlayerLeaveSub);
        mPlayerLeaveSub = 0;
    }

    for (auto const& [id, task] : mRespawnTasks) clearRespawnTask(task);
    mRespawnTasks.clear();

    for (auto const& [id, taskId] : mClearShopItemTasks) scheduler().clearRun(taskId);
    mClearShopItemTasks.clear();
    mThrowableCooldowns.clear();
}

void DeathmatchActionPhase::scheduleClearShopItem(PlayerId playerId) {
    auto& task = mClearShopItemTasks[playerId];
    if (task != kNoTask) scheduler().clearRun(task); // of the previous life
    task = scheduler().runTimeout(
        [playerId] {
            Player* p = xbf::findPlayer(playerId);
            if (!p || !xbf::isValid(p)) return;
            DeathmatchLoadout::clearShopItem(*p);
            xbf::closeAllForms(*p);
        },
        DeathmatchConfig::SHOP_TIME
    );
}

void DeathmatchActionPhase::restockThrowables() {
    auto now = scheduler().currentTick();
    for (auto* player : MemberManager::getPlayers()) {
        PlayerId id = xbf::idOf(*player);
        if (!prop::isAlive(*player).value_or(false)) {
            mThrowableCooldowns.erase(id); // the next life starts with one of each
            continue;
        }

        auto& cooldowns = mThrowableCooldowns[id];
        for (auto const* product : ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Throwable)) {
            if (DeathmatchLoadout::hasThrowable(*player, *product)) {
                cooldowns.erase(product->slot);
                continue;
            }
            auto [cooldown, thrown] = cooldowns.try_emplace(product->slot, now + DeathmatchConfig::THROWABLE_COOLDOWN);
            if (thrown || now < cooldown->second) continue;
            DeathmatchLoadout::giveThrowable(*player, *product);
            cooldowns.erase(cooldown);
        }
    }
}

void DeathmatchActionPhase::respawnNewMembers() {
    for (auto* player : MemberManager::getPlayers()) {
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

    std::uint64_t startTick = scheduler().currentTick();
    showRespawnCountdown(player, DeathmatchConfig::RESPAWN_DELAY);

    TaskId countdownTaskId = scheduler().runInterval(
        [this, playerId, startTick] {
            Player* p = xbf::findPlayer(playerId);
            if (!p || !xbf::isValid(p)) return;

            int remainingTicks = DeathmatchConfig::RESPAWN_DELAY - (int)(scheduler().currentTick() - startTick);
            if (remainingTicks <= 0) return;

            showRespawnCountdown(*p, remainingTicks);
        },
        20
    );

    TaskId respawnTaskId = scheduler().runTimeout(
        [this, playerId] {
            auto it = mRespawnTasks.find(playerId);
            if (it != mRespawnTasks.end()) {
                scheduler().clearRun(it->second.countdownTaskId);
                mRespawnTasks.erase(it);
            }
            respawn(playerId);
        },
        DeathmatchConfig::RESPAWN_DELAY
    );

    mRespawnTasks[playerId] = RespawnTask{countdownTaskId, respawnTaskId};
}

void DeathmatchActionPhase::cancelRespawn(PlayerId playerId) {
    auto it = mRespawnTasks.find(playerId);
    if (it == mRespawnTasks.end()) return;

    clearRespawnTask(it->second);
    mRespawnTasks.erase(it);
}

void DeathmatchActionPhase::clearRespawnTask(RespawnTask const& task) {
    scheduler().clearRun(task.countdownTaskId);
    scheduler().clearRun(task.respawnTaskId);
}

void DeathmatchActionPhase::showRespawnCountdown(Player& player, int remainingTicks) {
    int remainingSeconds = std::max(1, (int)std::ceil(remainingTicks / 20.0));
    // longer than the 20 ticks until the next one: the HUD is sent before that is pushed
    HudDriver::pushActionbar(player, L::translate("deathmatch.respawn_in", remainingSeconds), 22, "deathmatch_respawn");
}

void DeathmatchActionPhase::respawn(PlayerId playerId) {
    Player* player = xbf::findPlayer(playerId);
    if (!player) return;
    if (!xbf::isValid(player)) return;
    if (gameroom().gameMode() != GameModeEnum::Deathmatch) return;
    if (&PhaseManager::getPhase() != this) return;
    if (!MemberManager::includePlayer(*player)) return;
    if (prop::isAlive(*player).value_or(false)) return;

    MemberManager::applyPendingTeam(*player);
    auto team = MemberManager::getPlayerTeam(*player);
    if (team != TeamEnum::Attacker && team != TeamEnum::Defender) return;

    xbf::teleport(*player, DeathmatchSpawn::randomSpawn(team).toVec3());
    xbf::setGameMode(*player, xbf::GameMode::Adventure);
    xbf::setInputPermission(*player, "lateral_movement", true);
    prop::setAlive(*player, true);
    prop::setNative(*player, prop::kCanUseItem, true);
    InvincibilitySystem::setInvincible(*player, 100);

    xbf::resetHealthToMax(*player);

    gameroom().activeMode().applyLoadout(*player);

    scheduleClearShopItem(playerId);
}

void DeathmatchActionPhase::transitions() {
    auto scores = DeathmatchState::getScores();

    int attackerCount = (int)MemberManager::getPlayers({.team = TeamEnum::Attacker}).size();
    int defenderCount = (int)MemberManager::getPlayers({.team = TeamEnum::Defender}).size();

    if (attackerCount == 0) return finish(TeamEnum::Defender);
    if (defenderCount == 0) return finish(TeamEnum::Attacker);

    if (scores.attacker >= DeathmatchConfig::WINNING_SCORE) return finish(TeamEnum::Attacker);
    if (scores.defender >= DeathmatchConfig::WINNING_SCORE) return finish(TeamEnum::Defender);

    if (mCurrentTick > 0) return;
    if (scores.attacker > scores.defender) return finish(TeamEnum::Attacker);
    if (scores.defender > scores.attacker) return finish(TeamEnum::Defender);

    if (!DeathmatchState::isSuddenDeath()) {
        DeathmatchState::startSuddenDeath();
        Sound::playTo(SUDDEN_DEATH_START_SOUND_ID);
        HudDriver::chat(cat(FC::Red, L::translate("deathmatch.sudden_death")));
    }
}

void DeathmatchActionPhase::finish(TeamEnum winner) {
    // Everybody can go on shooting, but the result stands from now on.
    DeathmatchState::setWinner(winner);
    MatchStats::freeze();
    PhaseManager::updatePhase(std::make_unique<DeathmatchGameOverPhase>());
}

} // namespace xbf::game
