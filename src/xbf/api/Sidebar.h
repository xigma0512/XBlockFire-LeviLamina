#pragma once

#include "xbf/api/Output.h"

#include <string>
#include <vector>

namespace xbf {

// The sidebar on this player's client alone, the first row on top. `before` are the rows that the client has: only the
// difference is sent, for a sidebar that is built up again flickers. None before = it is new (also for another title),
// none now = it goes away.
// The client keeps the first text it gets for an id: another text needs another id.
void setSidebar(Player& player, std::string const& title, std::vector<ListRow> const& before, std::vector<ListRow> const& rows);

// Older versions gave all players the same sidebar. It is saved in the world and would come back with every join.
void removeSavedSidebar();

} // namespace xbf
