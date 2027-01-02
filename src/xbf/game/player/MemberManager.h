#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/RoomId.h"

#include <optional>
#include <string>
#include <vector>

namespace xbf::game {

struct PlayerOptions {
    std::optional<TeamEnum> team;
    // Matches only players whose `player:is_alive` dynamic property is explicitly set to this value
    // (an unset property matches neither true nor false).
    std::optional<bool> is_alive;
};

namespace MemberManager {

// Who is in which room and team. Only that: core/players/PlayerEntry adds and removes them and does the rest.
// Also who is in a room already: keeps the team of the running match. Whoever comes back after a disconnect comes back
// into the room and team they had, as long as the place is kept (match.json rooms.rejoinSeconds).
void add(Player const& player, RoomId room);
// A disconnect: keeps the place.
void remove(PlayerId id);
// Into another room, with the choice of team. Back in a running match they played in: the team of that match.
void move(Player const& player, RoomId room);
// A room is closed: no place in it is kept any more.
void forgetRoom(RoomId room);
void clear();

// Where whoever comes onto the server goes: the small lobby, or the first room without one.
RoomId defaultRoom();

// defaultRoom() for who is in none yet.
RoomId roomOf(PlayerId player);
RoomId roomOf(Player const& player);

bool includePlayer(Player const& player);

// What one does reaches the other only then.
bool sameRoom(Player const& a, Player const& b);

// A living member of one of the two teams.
bool isFighting(Player const& player);

// In the room without a team. Not the dead, and not who is still connecting: a reconnect may bring the team back.
bool isWatching(Player const& player);

// The online players of a room, filtered by team / alive state. Pointers are valid for the current tick only.
std::vector<Player*> getPlayers(RoomId room, PlayerOptions const& options = {});

// ---- the teams of the running match of a room, from assignTeams() to restoreChosenTeams(). Whoever has been in one of the two
// teams keeps the record also while away: a reconnect brings the player back into the same team. ----

// At once; drops a pending move. In the lobby it is the chosen team.
void     setPlayerTeam(Player const& player, TeamEnum team);
// Lazily registers unknown players as Spectator.
TeamEnum getPlayerTeam(Player const& player);

// `team` is the one of the next life, also when the sides are switched until then. A fighting player goes on for now.
void setPendingTeam(Player const& player, TeamEnum team);
std::optional<TeamEnum> pendingTeam(Player const& player);
// The next life begins: carries out the pending move, if any. True = it is another team.
bool applyPendingTeam(Player const& player);
// The same for everybody, also those who are away. Returns the online players who were moved.
std::vector<Player*> applyPendingTeams(RoomId room);

// Attackers become defenders and the other way round, also those who are away. Pending moves name the team after it.
void switchSides(RoomId room);

// ---- the team a player (or an admin, for them) chose. It outlives the match, where the sides are switched. ----
// Does not touch the current team.
void                    chooseTeam(Player const& player, TeamEnum team);
void                    clearChosenTeam(Player const& player);
std::optional<TeamEnum> chosenTeam(Player const& player);

// Match start: everybody keeps the chosen team, the others are spread at random so that both teams end up as even as
// possible.
void assignTeams(RoomId room);
// Back in the lobby: everybody has the chosen team again, the others none (Spectator).
void restoreChosenTeams(RoomId room);

// The people of a room who play or will play: not those who spectate, and not test bots. With them those who have
// disconnected and whose place is still kept. By the team of the next life in a running match, by the chosen one else.
struct Headcount {
    int attackers = 0, defenders = 0, undecided = 0;

    [[nodiscard]] int total() const { return attackers + defenders + undecided; }
    [[nodiscard]] int of(TeamEnum team) const {
        return team == TeamEnum::Attacker ? attackers : team == TeamEnum::Defender ? defenders : 0;
    }
};
Headcount people(RoomId room, std::optional<PlayerId> except = std::nullopt);

struct StartCheck {
    // what is missing, the first of these. Off: only an admin starts a match (match.json)
    enum class State { Off, NeedPlayers, NeedHuman, NeedBothTeams, Ready };
    State state;
    int   players; // who would play, without those who chose to spectate. Test bots count only without autoBots
    int   needed;  // for the long countdown
    bool  full = false; // autoStartPlayers are there: the short countdown
};
// Whether the match may start by itself.
StartCheck checkStart(RoomId room);

} // namespace MemberManager

} // namespace xbf::game
