#include "xbf/game/core/players/TeamSelection.h"

#include "xbf/api/Output.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

namespace xbf::game::TeamSelection {

namespace {
std::string teamName(TeamEnum team) { return L::translate(cat("team.", toString(team))); }
} // namespace

std::string changeKey(TeamChange change) {
    switch (change) {
    case TeamChange::Now:
        return "now";
    case TeamChange::NextLife:
        return gameroom().gameMode() == GameModeEnum::BombPlant ? "next_round" : "next_respawn";
    case TeamChange::Stays:
        return "stays";
    case TeamChange::NextMatch:
        return "next_match";
    }
    return "now";
}

// Changing sides during a match would show a player both teams' positions: the choice then counts from the next match.
// Players who have not been in a team yet (watched from the start, joined late) can still get into one, and admins can
// move everybody: whoever is fighting changes sides with the next life, and stops at once to watch. The team is the one of
// the next life: when the sides are switched before it, the player does not switch along.
TeamChange apply(Player& player, std::optional<TeamEnum> team, bool byAdmin) {
    if (team) MemberManager::chooseTeam(player, *team);
    else MemberManager::clearChosenTeam(player);

    bool inLobby = PhaseManager::inLobby() && !PhaseManager::isPhaseTransitioning(); // not once the teams are drawn
    bool over    = PhaseManager::getPhase().phaseId().ends_with(".gameover");
    bool canJoin = team && (byAdmin ? !over || *team == TeamEnum::Spectator : !over && !MemberManager::hasPlayed(player));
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
            MemberManager::setPendingTeam(player, *team);
            sendMessage(player, cat(FC::Yellow, L::translate("command.moved." + changeKey(change), teamName(*team))));
            return change;
        }
    }
    MemberManager::setPlayerTeam(player, team.value_or(TeamEnum::Spectator));
    if (!inLobby) MemberManager::setPendingTeam(player, *team);
    if (team == TeamEnum::Spectator) TeamArmor::remove(player); // still worn by the dead
    if (team) Chat::announce(cat(FC::Yellow, L::translate("command.join_team", nameOf(player), teamName(*team))));
    return TeamChange::Now;
}

} // namespace xbf::game::TeamSelection
