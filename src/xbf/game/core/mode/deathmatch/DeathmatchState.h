#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"

#include <string>
#include <vector>

namespace xbf::game {

// modules/core/gamemodes/Deathmatch/DeathmatchState.ts (global variable store)
namespace DeathmatchState {

struct Scores {
    int attacker;
    int defender;
};

// Wipes the whole variable store (reset_variables), then scores/winner/sudden death and the given players' stats.
void reset(std::vector<Player*> const& players);

Scores getScores();
void   addTeamScore(TeamEnum team);
void   setWinner(TeamEnum team); // Attacker | Defender
TeamEnum getWinner();

bool isSuddenDeath();
void startSuddenDeath();

int getKills(std::string const& playerName);
int getDeaths(std::string const& playerName);

} // namespace DeathmatchState

} // namespace xbf::game
