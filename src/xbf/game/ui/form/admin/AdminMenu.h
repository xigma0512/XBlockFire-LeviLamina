#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::AdminMenu {

// Two tabs: the match with its rules, and who is in which team. Every page and every action checks the permission
// again.
void open(Player& player);

} // namespace xbf::game::AdminMenu
