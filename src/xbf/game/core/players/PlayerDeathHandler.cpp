#include "xbf/game/core/players/PlayerDeathHandler.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/media/Sound.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <map>
#include <set>

namespace xbf::game::PlayerDeathHandler {

namespace {

struct LastDamage {
    PlayerId      attacker;
    std::uint64_t expireTick;
};

std::set<PlayerId>              deathPlayers;
std::map<PlayerId, LastDamage>  lastDamageByPlayer;

constexpr std::uint64_t LAST_DAMAGE_TTL         = 10 * 20;
constexpr const char*   PLAYER_DEATH_SOUND_ID   = "random.hurt";
constexpr const char*   KILL_SOUND_ID           = "xblockfire.kill";
constexpr const char*   HEADSHOT_KILL_SOUND_ID  = "xblockfire.kill_headshot";

SubscriptionId hurtSub  = 0;
SubscriptionId dieSub   = 0;
SubscriptionId diedSub  = 0;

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
    Sound::playTo(headshot ? HEADSHOT_KILL_SOUND_ID : KILL_SOUND_ID, attacker);
    Sound::playTo(PLAYER_DEATH_SOUND_ID, deadPlayer, SoundOptions{.volume = 1, .pitch = 0.9f});
}

void onPlayerDied(PlayerDiedEvent const& ev) {
    auto* deadPlayer = findPlayer(ev.deadPlayer);
    // The dead player may have left during the 5 tick delay.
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
    MatchStats::onDeath(*deadPlayer, counts ? attacker : nullptr, ev.headshot);
    gameEvents::deathCounted().emit({*deadPlayer, attacker, ev.headshot, ev.weapon});
    if (counts || (enemyKill && !PhaseManager::matchRunning())) playKillSounds(*deadPlayer, *attacker, ev.headshot);

    // In the lobby, or on the way there after a match, nothing would bring a spectator without a menu back.
    if (PhaseManager::matchRunning()) gameroom().activeMode().onPlayerDeath(*deadPlayer, attacker);
}

} // namespace

void init() {
    hurtSub = events::actorHurt().subscribe([](Actor& hurt, Actor* damager, float) {
        auto* victim = asPlayer(&hurt);
        if (!victim || !MemberManager::includePlayer(*victim)) return;
        if (!damager) return;
        auto* attacker = asPlayer(damager);
        if (!attacker) return;
        if (attacker == victim) return;

        lastDamageByPlayer[idOf(*victim)] = LastDamage{idOf(*attacker), scheduler().currentTick() + LAST_DAMAGE_TTL};
    });

    dieSub = events::playerDie().subscribe([](Player& dead, Actor* killer) {
        if (!MemberManager::includePlayer(dead)) return;
        if (TeammateView::isActive(dead)) return; // nobody dies twice in one life
        PlayerId deadId = idOf(dead);

        std::optional<ActorId> attacker;
        if (killer) attacker = actorIdOf(*killer);
        else attacker = getRecentAttacker(deadId);

        scheduler().runTimeout([deadId, attacker] {
            gameEvents::playerDied().emit(PlayerDiedEvent{deadId, attacker});
        }, 5);
    });

    diedSub = gameEvents::playerDied().subscribe([](PlayerDiedEvent const& ev) { onPlayerDied(ev); });
}

void shutdown() {
    if (hurtSub) events::actorHurt().unsubscribe(hurtSub);
    if (dieSub) events::playerDie().unsubscribe(dieSub);
    if (diedSub) gameEvents::playerDied().unsubscribe(diedSub);
    hurtSub = dieSub = diedSub = 0;
    deathPlayers.clear();
    lastDamageByPlayer.clear();
}

} // namespace xbf::game::PlayerDeathHandler
