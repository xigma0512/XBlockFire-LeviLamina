#include "xbf/game/core/phase/PhaseHelpers.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/PlayerInventory.h"
#include "xbf/game/core/SmallLobby.h"
#include "xbf/game/core/c4/C4Machine.h"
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

void playToAll(Room& room, const char* soundId, float pitch) {
    Sound::playTo(soundId, room.players(), SoundOptions{.volume = 1.0f, .pitch = pitch});
}

std::string mapTitle(char const* key, GameMapType const& map) {
    auto text = L::translate(key, map.name);
    if (!map.author.empty()) text += L::translate("match.map.author", map.author);
    return text;
}
} // namespace

void WaitingCountdown::tick(Room& room) {
    mLong.set(MatchSettings::get().rooms.waitSeconds);
    mShort.set(MatchSettings::get().autoStartSeconds);
    auto check = MemberManager::checkStart(room.id());
    if (check.state != MemberManager::StartCheck::State::Ready) {
        if (mCounting) playToAll(room, WAITING_COUNTDOWN_CANCEL_SOUND_ID, 0.8f);
        mLong.left = mLong.full;
        mShort.left = mShort.full;
        mCounting = mShortRuns = false;
        return;
    }
    if (!mCounting || (check.full && !mShortRuns)) playToAll(room, WAITING_COUNTDOWN_START_SOUND_ID, 1.2f);
    mCounting  = true;
    mShortRuns = check.full;
    if (mShortRuns) {
        mShort.left--;
    } else {
        mShort.left = mShort.full;
        mLong.left--;
    }
}

void announceMap(Room& room) {
    int mapId = room.gameMapId();
    if (!MapRegister::hasMap(mapId)) return;

    auto const& map  = MapRegister::getMap(mapId);
    auto        text = mapTitle("match.map", map);
    if (!map.description.empty()) text += "\n" + cat(FC::Gray, map.description);
    Chat::announce(text, room.present());
}

void announceNextMap(Room& room) {
    Chat::announce(mapTitle("match.next_map", MapRegister::getMap(room.gameMapId())), room.present());
}

void playRoundStartSound(Room& room) { playToAll(room, START_ROUND_SOUND_ID, 1.0f); }

void playFreezeCountdown(Room& room, int currentTick) {
    if (currentTick <= 5 * 20 && currentTick > 0 && currentTick % 20 == 0) playToAll(room, FREEZE_COUNTDOWN_SOUND_ID, 1.5f);
}

void playActionStartSound(Room& room) { playToAll(room, ACTION_START_SOUND_ID, 1.2f); }

void playResultSound(Room& room, TeamEnum winner, bool matchOver) {
    if (winner == TeamEnum::Spectator) return;
    TeamEnum loser = winner == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
    for (auto* player : room.players()) {
        bool lost = MemberManager::getPlayerTeam(*player) == loser; // spectators hear the winner's
        if (matchOver) Sound::playTo(lost ? "xblockfire.match_lose" : "xblockfire.match_win", *player);
        else Sound::playTo(lost ? "xblockfire.round_lose" : "xblockfire.round_win", *player);
    }
}

void closeLobbyMenus(Room& room) {
    for (auto* player : room.players()) xbf::closeAllForms(*player);
}

void letGoOfThrowable(Player& player) {
    auto const* held = itemInUse(player);
    if (held && ShopCatalogLookup::getThrowable(typeOf(*held))) stopUsingItem(player);
}

void giveDefusers(Room& room) {
    for (auto* player : room.players({.team = TeamEnum::Defender})) {
        auto hotbar     = HotbarManager::getPlayerHotbar(*player);
        hotbar.items[3] = makeItem(
            ItemSpec{.type = ItemIds::Defuser, .lockMode = ItemLockMode::LockInSlot}
        );
        HotbarManager::sendHotbar(*player, hotbar);
    }
}

void clearBattlefield(Room& room) {
    DroppedWeapons::clearAll(room.id());
    HealthPacks::clearAll(room.id()); // of a death that was counted after the fight phase
    GrenadeSystem::clearAll(room.id());
    AreaEffectSystem::clearAll(room.id());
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
    auto const& spawns = Rooms::of(player).map().positions.spawns.Spectator;
    if (!spawns.empty()) BodyPlacement::put(player, spawns.front().toVec3());
    xbf::setGameMode(player, xbf::GameMode::Spectator);
    prop::setAlive(player, false);
}

void withdraw(Player& player) {
    Rooms::of(player).c4().dropFrom(player);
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
    BodyPlacement::put(player, SmallLobby::spawnOf(Rooms::of(player)));
}

void returnPlayersToLobby(Room& room) {
    clearBattlefield(room);
    for (auto* player : room.players()) returnToLobby(*player);
    ActorManager::clear(room.id()); // nobody holds a gun of the match any more
}

} // namespace xbf::game::PhaseHelpers
