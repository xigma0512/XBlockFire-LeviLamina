#include "xbf/game/core/phase/PhaseHelpers.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hotbar/Hotbar.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/ItemStackFactory.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::PhaseHelpers {

namespace {
constexpr const char* WAITING_COUNTDOWN_START_SOUND_ID  = "random.toast";
constexpr const char* WAITING_COUNTDOWN_CANCEL_SOUND_ID = "block.false_permissions";
constexpr const char* START_ROUND_SOUND_ID              = "mob.villager.idle";
constexpr const char* FREEZE_COUNTDOWN_SOUND_ID         = "random.click";
constexpr const char* ACTION_START_SOUND_ID             = "mob.blaze.shoot";
constexpr const char* ROUND_WIN_SOUND_ID                = "random.levelup";
constexpr const char* ROUND_LOSE_SOUND_ID               = "respawn_anchor.deplete";

void playToAll(const char* soundId, float pitch) {
    Sound::playTo(soundId, MemberManager::getPlayers(), SoundOptions{.volume = 1.0f, .pitch = pitch});
}
} // namespace

void tickWaitingCountdown(int& currentTick, int fullTime) {
    if (MemberManager::startState() == MemberManager::StartState::Ready) {
        if (currentTick == fullTime) playToAll(WAITING_COUNTDOWN_START_SOUND_ID, 1.2f);
        currentTick--;
    } else if (currentTick != fullTime) {
        currentTick = fullTime;
        playToAll(WAITING_COUNTDOWN_CANCEL_SOUND_ID, 0.8f);
    }
}

void playRoundStartSound() { playToAll(START_ROUND_SOUND_ID, 1.0f); }

void playFreezeCountdown(int currentTick) {
    if (currentTick <= 5 * 20 && currentTick > 0 && currentTick % 20 == 0) playToAll(FREEZE_COUNTDOWN_SOUND_ID, 1.5f);
}

void playActionStartSound() { playToAll(ACTION_START_SOUND_ID, 1.2f); }

void playRoundResultSounds(TeamEnum winner) {
    if (winner != TeamEnum::Attacker && winner != TeamEnum::Defender) return;
    TeamEnum loser = winner == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
    Sound::playTo(
        ROUND_WIN_SOUND_ID,
        MemberManager::getPlayers({.team = winner}),
        SoundOptions{.volume = 1.0f, .pitch = 1.2f}
    );
    Sound::playTo(
        ROUND_LOSE_SOUND_ID,
        MemberManager::getPlayers({.team = loser}),
        SoundOptions{.volume = 1.0f, .pitch = 0.8f}
    );
}

void giveDefusers() {
    for (auto* player : MemberManager::getPlayers({.team = TeamEnum::Defender})) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[3] = ItemStackFactory::create(
            ItemStackInfo{.type = "xblockfire:defuser", .lockMode = ItemLockMode::LockInSlot}
        );
        HotbarManager::sendHotbar(*player, hotbar);
    }
}

void clearBattlefield() {
    DroppedWeapons::clearAll();
    GrenadeSystem::clearAll();
    AreaEffectSystem::clearAll();
}

void returnPlayersToLobby() {
    clearBattlefield();
    for (auto* player : MemberManager::getPlayers()) {
        xbf::setGameMode(*player, xbf::GameMode::Adventure);
        xbf::teleport(*player, xbf::defaultSpawnLocation());
        setupLobbyPlayer(*player);
        prop::setAlive(*player, false);
        prop::setNative(*player, prop::kCanUseItem, false);
    }
    ActorManager::clearItemActors(); // nobody holds a gun of the match any more
}

} // namespace xbf::game::PhaseHelpers
