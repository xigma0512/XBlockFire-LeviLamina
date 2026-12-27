#include "xbf/game/core/players/TeamSelection.h"

#include "xbf/api/Output.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Variable.h"

namespace xbf::game::TeamSelection {

namespace {
std::string teamName(TeamEnum team) { return L::translate(cat("team.", toString(team))); }

bool inOvertime() {
    return gameroom().gameMode() == GameModeEnum::BombPlant && PhaseManager::matchRunning()
        && MatchRules::isOvertime((int)variableNumber("attacker_score", 0), (int)variableNumber("defender_score", 0));
}

// On which a player of this team plays the next life: in the overtime the sides change before every round.
TeamEnum sideOfNextLife(TeamEnum team) {
    if (!inOvertime() || team == TeamEnum::Spectator) return team;
    return team == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
}
} // namespace

std::string changeKey(TeamChange change) {
    switch (change) {
    case TeamChange::Now:
        return "now";
    case TeamChange::NextLife:
        if (inOvertime()) return "next_round_overtime";
        return gameroom().gameMode() == GameModeEnum::BombPlant ? "next_round" : "next_respawn";
    case TeamChange::Stays:
        return "stays";
    case TeamChange::NextMatch:
        return "next_match";
    }
    return "now";
}

// Changing sides during a match would show a player both teams' positions: the choice then counts from the next match.
// Spectators (by choice, joined late, moved there by an admin) can still get into a team, and admins can move everybody:
// whoever is fighting changes sides with the next life, and stops at once to watch. The team is then the one of that life:
// when the sides are switched before it, the player does not switch along. All others belong to their new team at once, and
// switch with it. In the overtime, where that happens before every round, the team is the one of now for everybody.
TeamChange apply(Player& player, std::optional<TeamEnum> team, bool byAdmin) {
    if (team) MemberManager::chooseTeam(player, *team);
    else MemberManager::clearChosenTeam(player);

    bool inLobby = PhaseManager::inLobby() && !PhaseManager::isPhaseTransitioning(); // not once the teams are drawn
    bool over    = PhaseManager::getPhase().phaseId().ends_with(".gameover");
    bool watches = MemberManager::getPlayerTeam(player) == TeamEnum::Spectator;
    bool canJoin = team && (byAdmin ? !over || *team == TeamEnum::Spectator : !over && watches);
    if (!inLobby && !canJoin) {
        sendMessage(player, cat(FC::Yellow, L::translate("command.team_next_match")));
        return TeamChange::NextMatch;
    }

    if (!inLobby && MemberManager::isFighting(player)) {
        if (*team == TeamEnum::Spectator) {
            PhaseHelpers::withdraw(player);
        } else {
            bool stays  = *team == MemberManager::getPlayerTeam(player);
            auto change = stays ? TeamChange::Stays : TeamChange::NextLife;
            MemberManager::setPendingTeam(player, sideOfNextLife(*team));
            sendMessage(player, cat(FC::Yellow, L::translate("command.moved." + changeKey(change), teamName(*team))));
            return change;
        }
    }
    MemberManager::setPlayerTeam(player, team.value_or(TeamEnum::Spectator));
    if (team == TeamEnum::Spectator) TeamArmor::remove(player); // still worn by the dead
    else if (!inLobby) TeammateView::start(player);             // plays from the next life on
    if (team) Chat::announce(cat(FC::Yellow, L::translate("command.join_team", nameOf(player), teamName(*team))));
    return TeamChange::Now;
}

} // namespace xbf::game::TeamSelection
