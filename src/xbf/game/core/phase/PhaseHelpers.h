#pragma once

#include "xbf/api/Math.h"
#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/Variable.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace xbf::game::PhaseHelpers {

inline void shufflePlayers(std::vector<Player*>& players) {
    for (size_t i = players.size(); i > 1; --i) {
        size_t j = (size_t)(xbf::math::random() * (double)i);
        if (j >= i) j = i - 1;
        std::swap(players[i - 1], players[j]);
    }
}

// A playing team kept in the variable store; nullopt for anything else / unset.
inline std::optional<TeamEnum> variableTeam(std::string const& key) {
    auto s = variableString(key);
    if (s == "Attacker") return TeamEnum::Attacker;
    if (s == "Defender") return TeamEnum::Defender;
    return std::nullopt;
}

// One tick of a mode's waiting phase: counts down while there are enough players, else starts over at `fullTime`.
void tickWaitingCountdown(int& currentTick, int fullTime);

// The match starts: name, author and description of the map in the chat.
void announceMap();

// Start of a round: the freeze time's opening sound, its last five seconds, and the moment everybody may move.
void playRoundStartSound();
void playFreezeCountdown(int currentTick);
void playActionStartSound();

// The result of a round or of the match: one sound for the losing team, one for everybody else. No winner is silent.
void playResultSound(TeamEnum winner, bool matchOver);

// Bomb plant: every defender carries a defuse kit in slot 3.
void giveDefusers();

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
void returnPlayersToLobby();
// Removes dropped guns, grenades in flight, fire and smoke.
void clearBattlefield();

} // namespace xbf::game::PhaseHelpers
