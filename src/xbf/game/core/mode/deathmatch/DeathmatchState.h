#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include <vector>

namespace xbf::game {

// Kept in the global variable store (Variable.h).
namespace DeathmatchState {

struct Scores {
    int attacker;
    int defender;
};

// Wipes the whole variable store (reset_variables), then scores/winner/sudden death and the given players' stats.
void reset(std::vector<Player*> const& players);

Scores getScores();
void   addTeamScore(TeamEnum team); // nothing once the winner is set
void   setWinner(TeamEnum team); // Attacker | Defender
TeamEnum getWinner();

bool isSuddenDeath();
void startSuddenDeath();

} // namespace DeathmatchState

} // namespace xbf::game
