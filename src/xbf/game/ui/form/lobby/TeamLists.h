#pragma once

#include <string>
#include <vector>

// Who is in which team, for the lobby menu.
namespace xbf::game {
class Room;
}

namespace xbf::game::TeamLists {

// Outside a match, what the players chose. Each list is sorted by name.
struct Names {
    std::vector<std::string> attackers, defenders, spectators, undecided;
};
Names collect(Room& room);

// The texts of the lists as buttons, drawn by tools/rp/gen_shop_form.py as plain labels: "xt" + list (A D, U = the
// undecided, S = the spectators) + H (the heading with the number) or N (the names) + ":" + text.
std::vector<std::string> buttons(Names const& names, std::string const& viewer);

} // namespace xbf::game::TeamLists
