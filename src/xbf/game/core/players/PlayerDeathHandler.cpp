#include "xbf/game/core/players/PlayerDeathHandler.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <map>
#include <set>
#include <vector>

namespace xbf::game::PlayerDeathHandler {

namespace {

struct LastDamage {
    PlayerId      attacker;
    std::uint64_t expireTick;
};

// The engine says that the player died.
struct PendingDeath {
    std::optional<ActorId> attacker;
    Vec3                   place;
    std::uint64_t          dueTick;
};

std::set<PlayerId>               deathPlayers;
std::map<PlayerId, PendingDeath> pendingDeaths;
std::map<PlayerId, LastDamage>   lastDamageByPlayer;

constexpr std::uint64_t LAST_DAMAGE_TTL         = 10 * 20;
constexpr std::uint64_t DEATH_DELAY             = 5;
constexpr const char*   PLAYER_DEATH_SOUND_ID   = "random.hurt";
constexpr const char*   KILL_SOUND_ID           = "xblockfire.kill";
constexpr const char*   HEADSHOT_KILL_SOUND_ID  = "xblockfire.kill_headshot";

Subs gSubs;

// Returns the attacker's actor id (a Player's id equals its actor id) when still valid.
std::optional<ActorId> getRecentAttacker(PlayerId deadPlayer) {
    auto it = lastDamageByPlayer.find(deadPlayer);
    if (it == lastDamageByPlayer.end()) return std::nullopt;

    auto lastDamage = it->second;
    lastDamageByPlayer.erase(it);

    if (scheduler().currentTick() > lastDamage.expireTick) return std::nullopt;
    auto* attacker = findPlayer(lastDamage.attacker);
    if (!attacker || !isValid(attacker)) return std::nullopt;

    return actorIdOf(*attacker);
}

void playKillSounds(Player& deadPlayer, Player& attacker, bool headshot) {
    Sound::playOwn(headshot ? HEADSHOT_KILL_SOUND_ID : KILL_SOUND_ID, attacker);
    Sound::playOwn(PLAYER_DEATH_SOUND_ID, deadPlayer, SoundOptions{.volume = 1, .pitch = 0.9f});
}

void onPlayerDied(PlayerDiedEvent const& ev) {
    auto* deadPlayer = findPlayer(ev.deadPlayer);
    // The dead player may have left meanwhile.
    if (!deadPlayer) return;
    if (!MemberManager::includePlayer(*deadPlayer)) return;
    if (deathPlayers.contains(ev.deadPlayer)) return;

    deathPlayers.insert(ev.deadPlayer);
    PlayerId deadId = ev.deadPlayer;
    scheduler().runTimeout([deadId] { deathPlayers.erase(deadId); }, 20);

    Player* attacker = nullptr;
    if (ev.attacker) {
        if (auto* actor = findActor(*ev.attacker)) attacker = asPlayer(actor);
    }
    lastDamageByPlayer.erase(ev.deadPlayer);

    prop::setAlive(*deadPlayer, false);

    // Grenade fire / explosions hit everyone (bullets skip the shooter and teammates), so the credited thrower can
    // be the dead player or a teammate: in the event (kill feed) like any other, but without the kill and death sounds,
    // and it does not count as a kill.
    bool friendly = attacker && MemberManager::includePlayer(*attacker)
                 && (attacker == deadPlayer
                     || MemberManager::getPlayerTeam(*attacker) == MemberManager::getPlayerTeam(*deadPlayer));
    bool enemyKill = attacker && !friendly && attacker != deadPlayer;
    // Somebody who threw a grenade and then went to watch has no team that could get the point.
    bool counts = enemyKill && MemberManager::getPlayerTeam(*attacker) != TeamEnum::Spectator;
    auto& room = Rooms::of(*deadPlayer);
    room.stats().onDeath(*deadPlayer, counts ? attacker : nullptr, ev.headshot);
    Vec3 place = ev.place.value_or(location(*deadPlayer));
    gameEvents::deathCounted().emit({*deadPlayer, attacker, ev.headshot, ev.weapon, place});
    if (counts || (enemyKill && !room.phases().matchRunning())) {
        playKillSounds(*deadPlayer, *attacker, ev.headshot);
        gameEvents::killConfirmed().emit({*attacker, *deadPlayer, place});
    }

    // In the lobby, or on the way there after a match, nothing would bring a spectator without a menu back.
    if (room.phases().matchRunning()) room.activeMode().onPlayerDeath(room, *deadPlayer, attacker, place);
}

// `all`: those of this room now, whether they are due or not.
void countPending(std::optional<RoomId> all) {
    std::vector<PlayerDiedEvent> due;
    std::erase_if(pendingDeaths, [&](auto const& entry) {
        auto const& [id, death] = entry;
        auto* player            = findPlayer(id);
        if (all && MemberManager::roomOf(id) != *all) return false;
        if (player && !all && scheduler().currentTick() < death.dueTick && !hasLivingBody(*player)) return false;
        due.push_back({.deadPlayer = id, .attacker = death.attacker, .place = death.place});
        return true;
    });
    for (auto const& death : due) gameEvents::playerDied().emit(death);
}

} // namespace

void init() {
    gSubs.add(gameEvents::playerHurt(), [](PlayerHurtEvent const& ev) {
        lastDamageByPlayer[idOf(ev.victim)] = LastDamage{idOf(ev.attacker), scheduler().currentTick() + LAST_DAMAGE_TTL};
    });

    gSubs.add(events::playerDie(), [](Player& dead, Actor* killer) {
        if (!MemberManager::includePlayer(dead)) return;
        if (TeammateView::isActive(dead)) return; // nobody dies twice in one life
        PlayerId id = idOf(dead);
        pendingDeaths.try_emplace(
            id, killer ? actorIdOf(*killer) : getRecentAttacker(id), location(dead), scheduler().currentTick() + DEATH_DELAY
        );
    });

    gSubs.add(events::tick(), [] { countPending(std::nullopt); });
    gSubs.add(gameEvents::playerDied(), onPlayerDied);
}

void shutdown() {
    gSubs.clear();
    deathPlayers.clear();
    pendingDeaths.clear();
    lastDamageByPlayer.clear();
}

void countNow(Player& player) {
    PlayerId id = idOf(player);
    if (auto it = pendingDeaths.find(id); it != pendingDeaths.end()) {
        PlayerDiedEvent due{.deadPlayer = id, .attacker = it->second.attacker, .place = it->second.place};
        pendingDeaths.erase(it);
        gameEvents::playerDied().emit(due);
    }
    deathPlayers.erase(id);
    lastDamageByPlayer.erase(id);
}

void finishRound(RoomId room) {
    countPending(room);
    std::erase_if(deathPlayers, [room](PlayerId id) { return MemberManager::roomOf(id) == room; });
    std::erase_if(lastDamageByPlayer, [room](auto const& entry) { return MemberManager::roomOf(entry.first) == room; });
}

} // namespace xbf::game::PlayerDeathHandler
