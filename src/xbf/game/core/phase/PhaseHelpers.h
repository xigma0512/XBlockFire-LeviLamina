#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/Variable.h"

#include <optional>
#include <string>

namespace xbf::game {
class Room;
}

namespace xbf::game::PhaseHelpers {

// A playing team kept in the variables of a room; nullopt for anything else / unset.
inline std::optional<TeamEnum> variableTeam(Variables const& variables, std::string const& key) {
    auto s = variables.text(key);
    if (s == "Attacker") return TeamEnum::Attacker;
    if (s == "Defender") return TeamEnum::Defender;
    return std::nullopt;
}

// Of a mode's waiting phase: runs while the match may start by itself, else starts over. There are two: the long one
// (rooms.waitSeconds) from rooms.minPlayers on, the short one (autoStartSeconds) once autoStartPlayers are there, with the
// long one halted meanwhile. Whichever ends starts the match. Where autoStartPlayers is not above minPlayers there is only
// the short one. A length that an admin changes starts that one over.
class WaitingCountdown {
public:
    void               tick(Room& room);
    [[nodiscard]] int  left() const { return mShortRuns ? mShort.left : mLong.left; } // from the first tick() on
    [[nodiscard]] bool isShort() const { return mShortRuns; }

private:
    struct Countdown {
        int full = 0, left = 0;
        void set(int seconds) {
            if (seconds * 20 != full) left = full = seconds * 20;
        }
    };
    Countdown mLong, mShort;
    bool      mCounting  = false;
    bool      mShortRuns = false;
};

// The match starts: name, author and description of the map in the chat.
void announceMap(Room& room);
// The match is over: name and author of the map that follows.
void announceNextMap(Room& room);

// Start of a round: the freeze time's opening sound, its last five seconds, and the moment everybody may move.
void playRoundStartSound(Room& room);
void playFreezeCountdown(Room& room, int currentTick);
void playActionStartSound(Room& room);

// The result of a round or of the match: one sound for the losing team, one for everybody else. No winner is silent.
void playResultSound(Room& room, TeamEnum winner, bool matchOver);

// The first round begins: whoever still has the lobby menu open could change the team or the map with it.
void closeLobbyMenus(Room& room);

// The fight begins: a grenade that has been held since the freeze time is let go of, without throwing it. The pin is only
// pulled when the button is pressed again.
void letGoOfThrowable(Player& player);

// Bomb plant: every defender carries a defuse kit in slot 3.
void giveDefusers(Room& room);

// Takes everything a player had in the fight: items, team armor, the rights and limits of the phase. No longer "alive".
void disarm(Player& player);
// Watches the match from the current map.
void spectate(Player& player);
// An admin takes a fighting player out of the match, which is not a death. The C4 stays where the player stood.
void withdraw(Player& player);

// Adventure mode with the lobby items; not "alive", so nobody can be hit there.
void resetForLobby(Player& player);
// The same, back at the lobby spawn.
void returnToLobby(Player& player);
// After a match.
void returnPlayersToLobby(Room& room);
// Removes dropped guns, grenades in flight, fire and smoke.
void clearBattlefield(Room& room);

} // namespace xbf::game::PhaseHelpers
