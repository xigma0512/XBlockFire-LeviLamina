#include "xbf/game/player/PlayerDeathHandler.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"
#include "xbf/game/ui/media/Sound.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"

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
constexpr const char*   PLAYER_KILL_SOUND_ID    = "random.levelup";
constexpr const char*   PLAYER_DEATH_SOUND_ID   = "random.hurt";
constexpr const char*   KILL_ICON               = "\xEE\x84\x89"; // \uE109 (custom font glyph)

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

std::string teamPrefix(TeamEnum team) { return team == TeamEnum::Attacker ? cat(FC::Red, "[A]") : cat(FC::Aqua, "[D]"); }

// Grenade fire / explosions hit everyone, so a thrower can kill themselves or a teammate. These are announced to
// everyone in chat, without the kill feed (kill icon subtitle, kill sound) and without counting a kill.
void showFriendlyDeathMessage(Player& deadPlayer, Player& attacker) {
    auto deadTeam = MemberManager::getPlayerTeam(deadPlayer);
    if (&attacker == &deadPlayer) {
        HudDriver::chat(cat(FC::Bold, L::translate("game.player_suicide", teamPrefix(deadTeam), nameOf(deadPlayer))));
        return;
    }
    HudDriver::chat(cat(
        FC::Bold,
        L::translate(
            "game.player_team_killed",
            teamPrefix(MemberManager::getPlayerTeam(attacker)),
            nameOf(attacker),
            teamPrefix(deadTeam),
            nameOf(deadPlayer)
        )
    ));
}

void showDeathMessage(Player& deadPlayer, Player& attacker) {
    auto deadPlayerTeam = MemberManager::getPlayerTeam(deadPlayer);
    auto attackerTeam   = MemberManager::getPlayerTeam(attacker);

    auto deadName     = nameOf(deadPlayer);
    auto attackerName = nameOf(attacker);

    HudDriver::chat(
        cat(FC::Bold,
            L::translate(
                "game.player_eliminated",
                teamPrefix(attackerTeam),
                attackerName,
                teamPrefix(deadPlayerTeam),
                deadName
            ))
    );

    // Fire-and-forget with 4 seconds duration
    HudDriver::pushSubtitle(attacker, cat(FC::Bold, KILL_ICON, FC::DarkRed, deadName), 4 * 20);
    HudDriver::pushSubtitle(deadPlayer, cat(FC::Bold, FC::Red, L::translate("game.killed_you", attackerName)), 4 * 20);
    Sound::playTo(PLAYER_KILL_SOUND_ID, attacker, SoundOptions{.volume = 1, .pitch = 1.4f});
    Sound::playTo(PLAYER_DEATH_SOUND_ID, deadPlayer, SoundOptions{.volume = 1, .pitch = 0.9f});
}

void onPlayerDied(PlayerDiedEvent const& ev) {
    auto* deadPlayer = findPlayer(ev.deadPlayer);
    // PORT-FIX: the dead player may have left during the 5 tick delay (the original then touched an invalid Player).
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
    auto deadName = nameOf(*deadPlayer);
    setVariable(deadName + ".deaths", variableNumber(deadName + ".deaths", 0) + 1);

    // Grenade fire / explosions hit everyone (bullets skip the shooter and teammates), so the credited thrower can
    // be the dead player or a teammate: announce it, but no kill feed and no kill.
    bool friendly = attacker && MemberManager::includePlayer(*attacker)
                 && (attacker == deadPlayer
                     || MemberManager::getPlayerTeam(*attacker) == MemberManager::getPlayerTeam(*deadPlayer));
    bool enemyKill = attacker && !friendly && attacker != deadPlayer;
    MatchStats::onDeath(*deadPlayer, enemyKill ? attacker : nullptr, ev.headshot);
    if (friendly) {
        showFriendlyDeathMessage(*deadPlayer, *attacker);
    } else if (enemyKill) {
        showDeathMessage(*deadPlayer, *attacker);
        auto attackerName = nameOf(*attacker);
        setVariable(attackerName + ".kills", variableNumber(attackerName + ".kills", 0) + 1);
    }

    gameroom().activeMode().onPlayerDeath(*deadPlayer, attacker);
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
