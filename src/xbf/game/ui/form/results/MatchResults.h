#pragma once

#include "xbf/game/event/GameEvents.h"

namespace xbf::game::MatchResults {

// Takes the statistics of everyone in the room now and shows the results page to them a moment later (after the
// "game over" title). A SimpleForm: the resource pack (tools/rp/gen_shop_form.py) lays its buttons (ResultsTable.h) out
// as one table per team, whose rows can be scrolled.
void show(MatchFinishedEvent const& match);

} // namespace xbf::game::MatchResults
