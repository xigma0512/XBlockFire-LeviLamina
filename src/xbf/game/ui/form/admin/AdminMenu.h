#pragma once

#include "xbf/api/Server.h"

namespace xbf::game::AdminMenu {

// The first page has one card for each kind of task; the pages behind it do the work and lead back. Every page and every
// action checks the permission again.
void open(Player& player);

} // namespace xbf::game::AdminMenu
