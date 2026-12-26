#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/player/TeamEnum.h"
#include "xbf/game/util/FormatCode.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// The pages of the lobby menu and of the admin menu: cards (CardText.h) in the two lobby layouts of the resource pack.
namespace xbf::game::MenuPages {

// ---- icons (vanilla textures + the pack's own item textures) ----
inline constexpr char const* ICON_ATTACKER   = "textures/items/c4";
inline constexpr char const* ICON_AUTO       = "textures/items/compass_item";
inline constexpr char const* ICON_MAP        = "textures/items/map_filled";
inline constexpr char const* ICON_BOMBPLANT  = "textures/items/c4";
inline constexpr char const* ICON_DEATHMATCH = "textures/items/gun/ak47";
inline constexpr char const* ICON_CLOCK      = "textures/items/clock_item";
inline constexpr char const* ICON_PLAYERS    = "textures/items/name_tag";
inline constexpr char const* ICON_BOT        = "textures/items/armor_stand";
inline constexpr char const* ICON_CLEAR      = "textures/blocks/barrier";
inline constexpr char const* ICON_BACK       = "textures/items/arrow";

// ---- must match tools/rp/gen_shop_form.py ----
// The columns of the wide layout, on a page with headings: 地圖, 模式, 地圖輪替, 其他. The narrow one has only the first.
inline constexpr char COLUMN_1 = 'E', COLUMN_2 = 'M', COLUMN_3 = 'G', COLUMN_4 = 'K';

enum class Layout {
    Teams,    // the first column next to the lists of TeamLists.h
    Columns,  // four columns with their headings; every card names its column
    Rows,     // four columns, filled row by row
};

struct Card {
    std::string                  name;
    std::string                  detail; // second line
    std::string                  icon;
    std::function<void(Player&)> onClick;
    bool                         current     = false;
    char const*                  nameColor   = FC::White;
    char const*                  detailColor = FC::Gray;
    char                         column      = COLUMN_1; // Layout::Rows sets it itself
    bool                         unavailable = false;    // looks like it; a click tells why
};

// `texts`: more buttons, which the resource pack draws as something that cannot be clicked.
void show(
    Player&                         player,
    Layout                          layout,
    std::string const&              title,
    std::string const&              body,
    std::vector<Card> const&        cards,
    std::vector<std::string> const& texts = {}
);

// Layout::Rows with as many pages as it takes: `fixed` cards on every page, then the items.
struct List {
    std::string       title;
    std::string       body;
    std::vector<Card> fixed;
    std::vector<Card> items;
};
void show(Player& player, List list);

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
TeamCounts countTeams();

// The three teams and "auto". `choose` gets the name that RoomCommand's team handlers take.
std::vector<Card> teamCards(
    std::optional<TeamEnum>                          current,
    std::optional<TeamCounts>                        counts,
    std::function<void(Player&, std::string const&)> choose
);

} // namespace xbf::game::MenuPages
