#include "xbf/game/core/mode/deathmatch/DeathmatchState.h"

#include "xbf/game/core/Room.h"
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

void reset(Room& room, std::vector<Player*> const& players) {
    auto& variables = room.variables();
    variables.reset();
    room.stats().reset();
    variables.set(ATTACKER_SCORE, 0);
    variables.set(DEFENDER_SCORE, 0);
    variables.set(WINNER, toString(TeamEnum::Spectator));
    variables.set(SUDDEN_DEATH, false);

    for (auto* player : players) {
        auto name = nameOf(*player);
        variables.set(killsKey(name), 0);
        variables.set(deathsKey(name), 0);
    }
}

Scores getScores(Variables const& variables) {
    return Scores{(int)variables.number(ATTACKER_SCORE, 0), (int)variables.number(DEFENDER_SCORE, 0)};
}

void addTeamScore(Variables& variables, TeamEnum team) {
    if (getWinner(variables) != TeamEnum::Spectator) return;
    if (team == TeamEnum::Attacker) {
        variables.set(ATTACKER_SCORE, getScores(variables).attacker + 1);
        return;
    }

    if (team == TeamEnum::Defender) {
        variables.set(DEFENDER_SCORE, getScores(variables).defender + 1);
    }
}

void setWinner(Variables& variables, TeamEnum team) { variables.set(WINNER, toString(team)); }

TeamEnum getWinner(Variables const& variables) {
    // Unset when the store was wiped: Spectator (no winner).
    return parseTeam(variables.text(WINNER)).value_or(TeamEnum::Spectator);
}

bool isSuddenDeath(Variables const& variables) { return variables.boolean(SUDDEN_DEATH, false); }

void startSuddenDeath(Variables& variables) { variables.set(SUDDEN_DEATH, true); }

} // namespace xbf::game::DeathmatchState
