#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::AdminMenu {

// Three tabs: the match with its rules, who is in which team, and outside a match weapons to try. Every page and every
// action checks the permission again.
void open(Player& player);

} // namespace xbf::game::AdminMenu
