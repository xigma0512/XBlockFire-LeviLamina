#pragma once

#include "xbf/game/player/MatchStats.h"

#include <cstddef>
#include <string>
#include <vector>

// The button texts of the results page: "xr" + team (A D) + kind + ":" + text. Kinds:
//   H  the heading of the team          T  the heading of a value column
//   N  the names, one line per player   V  the values of a column, one line per player
// The resource pack (tools/rp/gen_shop_form.py) keeps H and T in place and scrolls N and V together.
namespace xbf::game::ResultsTable {

// What a team's box shows without scrolling (gen_shop_form.py TABLE_H).
constexpr std::size_t VISIBLE_ROWS = 5;

struct Row {
    std::string        name;
    MatchStats::Record stats;
};

void sortRows(std::vector<Row>& rows); // the best player first

// All buttons of one team, in the order of the columns. The viewer's own row is yellow.
std::vector<std::string> buttons(
    char                    team,
    std::string const&      heading,
    std::vector<Row> const& rows,
    bool                    bombPlant,
    std::string const&      viewer
);

// The viewer's place, kills, deaths and assists when their row is below the visible part, otherwise empty.
std::string ownResult(std::vector<Row> const& rows, std::string const& viewer);

} // namespace xbf::game::ResultsTable
