#include "xbf/game/core/RoomKeeper.h"
#include "xbf/game/core/players/TeamSelection.h"

#include "xbf/api/Output.h"
#include "xbf/game/combat/TeamArmor.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/phase/PhaseHelpers.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/media/Chat.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"

#include <cstdlib>

namespace xbf::game::TeamSelection {

namespace {

std::string teamName(TeamEnum team) { return L::translate(cat("team.", toString(team))); }

// Not once the teams are drawn.
bool waiting(Room& room) { return room.phases().inLobby() && !room.phases().isPhaseTransitioning(); }

bool inOvertime(Room& room) {
    return room.gameMode() == GameModeEnum::BombPlant && room.phases().matchRunning()
        && MatchRules::isOvertime(room.rules().bombPlant, (int)room.variables().number("attacker_score", 0), (int)room.variables().number("defender_score", 0));
}

// On which a player of this team plays the next life: in the overtime the sides change before every round.
TeamEnum sideOfNextLife(Room& room, TeamEnum team) {
    if (!inOvertime(room) || team == TeamEnum::Spectator) return team;
    return team == TeamEnum::Attacker ? TeamEnum::Defender : TeamEnum::Attacker;
}
} // namespace

TeamEnum smallerTeam(Room& room, std::optional<PlayerId> except) {
    auto people = MemberManager::people(room.id(), except);
    return people.attackers <= people.defenders ? TeamEnum::Attacker : TeamEnum::Defender;
}

char const* refusal(Player& player, std::optional<TeamEnum> team) {
    Room& room = Rooms::of(player);
    if (room.id() == kLobbyRoom) return "command.in_lobby";
    if (!team || *team == TeamEnum::Spectator) return nullptr;

    // What counts for the player now: a team, no choice yet, or watching.
    auto side   = waiting(room) ? MemberManager::chosenTeam(player)
                                : std::optional{MemberManager::pendingTeam(player).value_or(MemberManager::getPlayerTeam(player))};
    auto others = MemberManager::people(room.id(), idOf(player));
    if (side == TeamEnum::Spectator && others.total() >= MatchSettings::get().rooms.maxPlayers) return "command.team_full";
    if (side == team) return nullptr;

    auto lead = [&](std::optional<TeamEnum> mine) {
        int attackers = others.attackers + (mine == TeamEnum::Attacker), defenders = others.defenders + (mine == TeamEnum::Defender);
        return std::abs(attackers - defenders);
    };
    int const limit = MatchSettings::get().rooms.teamBalance;
    return limit > 0 && lead(team) > limit && lead(team) >= lead(side) ? "command.team_unbalanced" : nullptr;
}

std::string changeKey(Room& room, TeamChange change) {
    switch (change) {
    case TeamChange::Now:
        return "now";
    case TeamChange::NextLife:
        if (inOvertime(room)) return "next_round_overtime";
        return room.gameMode() == GameModeEnum::BombPlant ? "next_round" : "next_respawn";
    case TeamChange::Stays:
        return "stays";
    case TeamChange::NextMatch:
        return "next_match";
    case TeamChange::Refused:
        return "refused";
    }
    return "now";
}

// During a match: who watches joins a team at once and plays from the next life on. Who is in a team, alive or not,
// changes sides with the next life. Anybody may go to watch at any time. Admins move everybody the same way; of the
// dead they move the team at once. The team is then the one of that life: when the sides are switched before it, the
// player does not switch along. All others belong to their new team at once, and switch with it. In the overtime, where
// that happens before every round, the team is the one of now for everybody.
TeamChange apply(Player& player, std::optional<TeamEnum> team, bool byAdmin) {
    Room& room = Rooms::of(player);
    if (auto const* why = byAdmin ? (room.id() == kLobbyRoom ? "command.in_lobby" : nullptr) : refusal(player, team)) {
        sendMessage(player, cat(FC::Red, L::translate(why, MatchSettings::get().rooms.teamBalance)));
        return TeamChange::Refused;
    }

    if (team) MemberManager::chooseTeam(player, *team);
    else MemberManager::clearChosenTeam(player);

    bool inLobby = waiting(room);
    bool over    = room.phases().getPhase().phaseId().ends_with(".gameover");
    bool watches = MemberManager::getPlayerTeam(player) == TeamEnum::Spectator && !MemberManager::pendingTeam(player);
    // Who watches may always join; whether a fighter may change sides is a setting. Admins are not bound by it.
    bool switches = watches || MatchSettings::get().rooms.midMatchSwitch;
    bool counts   = inLobby || team == TeamEnum::Spectator
                || (!over && (byAdmin ? team.has_value() : switches && (team || watches)));
    if (!counts) {
        sendMessage(player, cat(FC::Yellow, L::translate("command.team_next_match")));
        return TeamChange::NextMatch;
    }
    if (!inLobby && !team) team = smallerTeam(room, idOf(player)); // "auto" of somebody who watches

    bool moves = !inLobby && (byAdmin ? MemberManager::isFighting(player) : !watches);
    if (moves) {
        if (*team == TeamEnum::Spectator) {
            PhaseHelpers::withdraw(player);
        } else {
            bool stays  = *team == MemberManager::getPlayerTeam(player);
            auto change = stays ? TeamChange::Stays : TeamChange::NextLife;
            MemberManager::setPendingTeam(player, sideOfNextLife(room, *team));
            auto key = cat(byAdmin ? "command.moved." : "command.switch.", changeKey(room, change));
            sendMessage(player, cat(FC::Yellow, L::translate(key, teamName(*team))));
            RoomKeeper::fillWithBots(room);
            return change;
        }
    }
    MemberManager::setPlayerTeam(player, team.value_or(TeamEnum::Spectator));
    if (team == TeamEnum::Spectator) TeamArmor::remove(player); // still worn by the dead
    else if (!inLobby) TeammateView::start(player);             // plays from the next life on
    if (team) Chat::announce(cat(FC::Yellow, L::translate("command.join_team", nameOf(player), teamName(*team))), room.present());
    if (!inLobby && !over) RoomKeeper::fillWithBots(room); // a bot makes way at once, not with the next look
    return TeamChange::Now;
}

} // namespace xbf::game::TeamSelection
