#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/FormatCode.h"

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// The page of the lobby menu: cards (CardText.h) next to the lists of TeamLists.h. The admin menu uses the teams of it.
namespace xbf::game {
class Room;
}

namespace xbf::game::MenuPages {

// ---- icons (vanilla textures + the pack's own item textures) ----
inline constexpr char const* ICON_ATTACKER = "textures/items/c4";
inline constexpr char const* ICON_AUTO     = "textures/items/compass_item";
inline constexpr char const* ICON_LEAVE    = "textures/items/door_wood";
// The order of the cards of teamCards(); "auto" follows.
inline constexpr std::array<TeamEnum, 3> kAllTeams = {TeamEnum::Attacker, TeamEnum::Defender, TeamEnum::Spectator};

struct Card {
    std::string                  name;
    std::string                  detail; // second line
    std::string                  icon;
    std::function<void(Player&)> onClick;
    bool                         current   = false;
    char const*                  nameColor = FC::White;
    bool                         locked    = false; // cannot be chosen now; `detail` says why
};

// `texts`: more buttons, which the resource pack draws as something that cannot be clicked.
void show(
    Player&                         player,
    std::string const&              title,
    std::string const&              body,
    std::vector<Card> const&        cards,
    std::vector<std::string> const& texts
);

// ---- teams ----
char const* teamIcon(TeamEnum team);
std::string teamName(TeamEnum team);

// The team that is marked as the current one: outside a match what the player chose, which may be nothing.
std::optional<TeamEnum> shownTeam(Player& player);

struct TeamCounts {
    std::size_t attackers, defenders, spectators, undecided;

    [[nodiscard]] std::size_t of(TeamEnum team) const {
        return team == TeamEnum::Attacker ? attackers : team == TeamEnum::Defender ? defenders : spectators;
    }
};
TeamCounts countTeams(Room& room);

// The three teams and "auto". `choose` gets the name that RoomCommand's team handlers take.
std::vector<Card> teamCards(
    std::optional<TeamEnum>                          current,
    std::optional<TeamCounts>                        counts,
    std::function<void(Player&, std::string const&)> choose
);

} // namespace xbf::game::MenuPages
