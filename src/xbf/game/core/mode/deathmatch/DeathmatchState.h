#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include <vector>

namespace xbf::game {

class Room;
class Variables;

// Kept in the variables of the room.
namespace DeathmatchState {

struct Scores {
    int attacker;
    int defender;
};

// Wipes the variables and statistics of the room, then scores/winner/sudden death and the given players' stats.
void reset(Room& room, std::vector<Player*> const& players);

Scores getScores(Variables const& variables);
void   addTeamScore(Variables& variables, TeamEnum team); // nothing once the winner is set
void   setWinner(Variables& variables, TeamEnum team); // Attacker | Defender
TeamEnum getWinner(Variables const& variables);

bool isSuddenDeath(Variables const& variables);
void startSuddenDeath(Variables& variables);

} // namespace DeathmatchState

} // namespace xbf::game
