#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"

#include "xbf/game/core/stats/MatchStats.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game::DeathmatchState {

namespace {
constexpr const char* ATTACKER_SCORE = "attacker_score";
constexpr const char* DEFENDER_SCORE = "defender_score";
constexpr const char* WINNER         = "winner";
constexpr const char* SUDDEN_DEATH   = "deathmatch_sudden_death";

std::string killsKey(std::string const& playerName) { return playerName + ".kills"; }
std::string deathsKey(std::string const& playerName) { return playerName + ".deaths"; }
} // namespace

void reset(std::vector<Player*> const& players) {
    resetVariables();
    MatchStats::reset();
    setVariable(ATTACKER_SCORE, 0);
    setVariable(DEFENDER_SCORE, 0);
    setVariable(WINNER, toString(TeamEnum::Spectator));
    setVariable(SUDDEN_DEATH, false);

    for (auto* player : players) {
        auto name = nameOf(*player);
        setVariable(killsKey(name), 0);
        setVariable(deathsKey(name), 0);
    }
}

Scores getScores() {
    return Scores{(int)variableNumber(ATTACKER_SCORE, 0), (int)variableNumber(DEFENDER_SCORE, 0)};
}

void addTeamScore(TeamEnum team) {
    if (team == TeamEnum::Attacker) {
        setVariable(ATTACKER_SCORE, getScores().attacker + 1);
        return;
    }

    if (team == TeamEnum::Defender) {
        setVariable(DEFENDER_SCORE, getScores().defender + 1);
    }
}

void setWinner(TeamEnum team) { setVariable(WINNER, toString(team)); }

TeamEnum getWinner() {
    // `variable(WINNER) as TeamEnum` (undefined when the store was wiped): treat as Spectator (no winner).
    return parseTeam(variableString(WINNER)).value_or(TeamEnum::Spectator);
}

bool isSuddenDeath() { return variableBool(SUDDEN_DEATH, false); }

void startSuddenDeath() { setVariable(SUDDEN_DEATH, true); }

int getKills(std::string const& playerName) { return (int)variableNumber(killsKey(playerName), 0); }

int getDeaths(std::string const& playerName) { return (int)variableNumber(deathsKey(playerName), 0); }

} // namespace xbf::game::DeathmatchState
