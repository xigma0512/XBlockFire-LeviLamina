#pragma once

#include "xbf/api/Server.h"
#include "xbf/api/Signal.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/RoomId.h"

#include "mc/deps/core/math/Vec3.h"

#include <optional>
#include <string>

namespace xbf::game {

// What the game tells whoever wants to know, above all the UI: core, combat and player do not include anything of ui/.
// Everything is delivered at once, in the order of subscription. The references are only good until the listener returns.

// A weapon has hurt an enemy, also when it kills: this comes before the death.
struct PlayerHurtEvent {
    Player& victim;
    Player& attacker;
    bool    direct; // a bullet or the knife. Not fire or an explosion: they do not tell where the attacker is
};

// Lethal damage; PlayerDeathHandler carries out the death. Players/entities are referenced by id (resolve with
// xbf::findPlayer / xbf::findActor at handling time; either may no longer exist).
struct PlayerDiedEvent {
    PlayerId                deadPlayer;
    std::optional<ActorId>  attacker; // any entity (player, projectile owner, grenade...). Consumers keep Players only.
    bool                    headshot = false; // the last hit was a bullet to the head
    std::string             weapon;           // shop product id, "knife" or "c4" (no attacker); empty when unknown
    std::optional<Vec3>     place;            // when the body may be somewhere else by now
};

// The death has been counted.
struct DeathCountedEvent {
    Player&            dead;
    Player*            attacker; // also a teammate or the dead player; nullptr: nobody
    bool               headshot;
    std::string const& weapon; // as above
    Vec3 const&        place;
};

// An enemy has died by this player: comes right after DeathCountedEvent. Never for a teammate or the player's own death.
struct KillConfirmedEvent {
    Player&     killer;
    Player&     dead;
    Vec3 const& place;
};

enum class RoundEndReason {
    Unknown, // forgotten by whoever sent the event
    Eliminated,
    TimeUp,
    Exploded,
    Defused,
    TeamLeft,
};
char const* toString(RoundEndReason reason);

struct RoundDecidedEvent {
    RoomId         room;
    TeamEnum       winner; // Attacker | Defender
    RoundEndReason reason    = RoundEndReason::Unknown;
    bool           matchOver = false;
};

struct MatchFinishedEvent {
    RoomId                  room;
    std::optional<TeamEnum> winner; // nullopt = draw
    int                     attackerScore = 0;
    int                     defenderScore = 0;
    bool                    bombPlant     = false; // plants and defuses count
};

// Something everybody in the room should read.
struct MatchNoticeEvent {
    enum class Kind {
        Phase, // what is going on now: one at a time, gone when the round is decided
        News,  // something has happened
    };
    RoomId             room;
    Kind               kind;
    std::string const& text;
    int                ticks;
};

// Something about what this player is doing right now. The last one counts.
struct PlayerHintEvent {
    Player&            player;
    std::string const& text;
    int                ticks;
};

// How long the item in the player's hand cannot be used yet.
struct ItemWaitEvent {
    enum class Kind {
        Raise,    // just taken in hand
        Cooldown, // until the next shot
        None,     // another item was selected, it does not matter any more
    };
    Player& player;
    Kind    kind;
    double  left     = 0; // ms
    double  duration = 0; // ms, all of it
};

namespace gameEvents {
Signal<PlayerHurtEvent const&>&   playerHurt();
Signal<PlayerDiedEvent const&>&   playerDied();
Signal<DeathCountedEvent const&>& deathCounted();
Signal<KillConfirmedEvent const&>& killConfirmed();

// Every tick of a phase, after its countdown and before it decides whether it is over: time to refresh the screen.
Signal<RoomId>& phaseTicked();
// The fight begins: every round of bomb plant, and once in a deathmatch.
Signal<RoomId>& roundStarted();
// Before the round is decided.
Signal<Player&>& c4Planted();
Signal<Player&>& c4Defused();
// Comes twice for a round that the explosion of the C4 decides: at the explosion, and when the phase ends.
Signal<RoundDecidedEvent const&>& roundDecided();
// The game over phase begins.
Signal<MatchFinishedEvent const&>& matchFinished();
// An admin ended the match early.
Signal<RoomId>& matchStopped();
// The last phase of a match is over, the lobby follows.
Signal<RoomId>& returningToLobby();

Signal<MatchNoticeEvent const&>& matchNotice();

Signal<PlayerHintEvent const&>& playerHint();
Signal<ItemWaitEvent const&>&   itemWait();
// The player is about to go to another room: what is kept about the player for this one ends.
Signal<Player&>& leavingRoom();
// A shot that is heard far away: not one of a silenced gun.
Signal<Player&>& loudShot();
// The player looks through the custom scope of a gun, or no longer.
Signal<Player&, bool>& scopeChanged();
// Whether the player has a crosshair now.
Signal<Player&, bool>& crosshairChanged();
// An admin wants to open the admin menu.
Signal<Player&>& adminMenuRequested();
// A player wants to see the list of rooms.
Signal<Player&>& roomListRequested();
// The vote for the next map of a room takes votes from now on, and no longer (core/MapVote.h).
Signal<RoomId>& mapVoteOpened();
Signal<RoomId>& mapVoteClosed();
} // namespace gameEvents

} // namespace xbf::game
