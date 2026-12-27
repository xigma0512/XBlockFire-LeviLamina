#include "xbf/game/core/phase/PhaseHelpers.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/game/core/drops/HealthPacks.h"
#include "xbf/game/core/players/BodyPlacement.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

namespace xbf::game::PhaseHelpers {

namespace {
constexpr const char* WAITING_COUNTDOWN_START_SOUND_ID  = "random.toast";
constexpr const char* WAITING_COUNTDOWN_CANCEL_SOUND_ID = "block.false_permissions";
constexpr const char* START_ROUND_SOUND_ID              = "mob.villager.idle";
constexpr const char* FREEZE_COUNTDOWN_SOUND_ID         = "random.click";
constexpr const char* ACTION_START_SOUND_ID             = "mob.blaze.shoot";

void playToAll(const char* soundId, float pitch) {
    Sound::playTo(soundId, MemberManager::getPlayers(), SoundOptions{.volume = 1.0f, .pitch = pitch});
}

std::string mapTitle(char const* key, GameMapType const& map) {
    auto text = L::translate(key, map.name);
    if (!map.author.empty()) text += L::translate("match.map.author", map.author);
    return text;
}
} // namespace

void WaitingCountdown::tick() {
    if (int time = MatchSettings::get().autoStartSeconds * 20; time != mFullTime) mLeft = mFullTime = time;
    if (MemberManager::checkStart().state == MemberManager::StartCheck::State::Ready) {
        if (mLeft == mFullTime) playToAll(WAITING_COUNTDOWN_START_SOUND_ID, 1.2f);
        mLeft--;
    } else if (mLeft != mFullTime) {
        mLeft = mFullTime;
        playToAll(WAITING_COUNTDOWN_CANCEL_SOUND_ID, 0.8f);
    }
}

void announceMap() {
    int mapId = gameroom().gameMapId();
    if (!MapRegister::hasMap(mapId)) return;

    auto const& map  = MapRegister::getMap(mapId);
    auto        text = mapTitle("match.map", map);
    if (!map.description.empty()) text += "\n" + cat(FC::Gray, map.description);
    Chat::announce(text);
}

void announceNextMap() { Chat::announce(mapTitle("match.next_map", MapRegister::getMap(gameroom().gameMapId()))); }

void playRoundStartSound() { playToAll(START_ROUND_SOUND_ID, 1.0f); }

void playFreezeCountdown(int currentTick) {
    if (currentTick <= 5 * 20 && currentTick > 0 && currentTick % 20 == 0) playToAll(FREEZE_COUNTDOWN_SOUND_ID, 1.5f);
}

void playActionStartSound() { playToAll(ACTION_START_SOUND_ID, 1.2f); }

void playResultSound(TeamEnum winner, bool matchOver) {
    if (winner == TeamEnum::Spectator) return;
    TeamEnum loser = winner == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
    for (auto* player : MemberManager::getPlayers()) {
        bool lost = MemberManager::getPlayerTeam(*player) == loser; // spectators hear the winner's
        if (matchOver) Sound::playTo(lost ? "xblockfire.match_lose" : "xblockfire.match_win", *player);
        else Sound::playTo(lost ? "xblockfire.round_lose" : "xblockfire.round_win", *player);
    }
}

void closeLobbyMenus() {
    for (auto* player : MemberManager::getPlayers()) xbf::closeAllForms(*player);
}

void letGoOfThrowable(Player& player) {
    auto const* held = itemInUse(player);
    if (held && ShopCatalogLookup::getThrowable(typeOf(*held))) stopUsingItem(player);
}

void giveDefusers() {
    for (auto* player : MemberManager::getPlayers({.team = TeamEnum::Defender})) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[3] = makeItem(
            ItemSpec{.type = ItemIds::Defuser, .lockMode = ItemLockMode::LockInSlot}
        );
        HotbarManager::sendHotbar(*player, hotbar);
    }
}

void clearBattlefield() {
    DroppedWeapons::clearAll();
    HealthPacks::clearAll(); // of a death that was counted after the fight phase
    GrenadeSystem::clearAll();
    AreaEffectSystem::clearAll();
}

void disarm(Player& player) {
    TeammateView::stop(player);
    PlayerInventory::clear(player);
    TeamArmor::remove(player);
    xbf::setInputPermission(player, "lateral_movement", true); // off in the freeze time
    prop::setAlive(player, false);
    prop::setNative(player, prop::kCanUseItem, false);
}

void spectate(Player& player) {
    auto const& spawns = MapRegister::getMap(gameroom().gameMapId()).positions.spawns.Spectator;
    if (!spawns.empty()) BodyPlacement::put(player, spawns.front().toVec3());
    xbf::setGameMode(player, xbf::GameMode::Spectator);
    prop::setAlive(player, false);
}

void withdraw(Player& player) {
    C4Manager::dropFrom(player);
    disarm(player);
    LoadoutManager::initialize(player);
    xbf::closeAllForms(player);
    spectate(player);
}

void resetForLobby(Player& player) {
    xbf::setGameMode(player, xbf::GameMode::Adventure);
    disarm(player);
    setupLobbyPlayer(player);
}

void returnToLobby(Player& player) {
    resetForLobby(player);
    BodyPlacement::put(player, xbf::defaultSpawnLocation());
}

void returnPlayersToLobby() {
    clearBattlefield();
    for (auto* player : MemberManager::getPlayers()) returnToLobby(*player);
    ActorManager::clear(); // nobody holds a gun of the match any more
}

} // namespace xbf::game::PhaseHelpers
