#pragma once

#include "xbf/game/event/GameEvents.h"

namespace xbf::game::MatchResults {

// Takes the statistics of everyone in the room now and shows the results page to them a moment later (after the
// "game over" title). A SimpleForm: the resource pack (tools/rp/gen_shop_form.py) lays its buttons out as the columns
// of one table per team. Text of a button: "xr" + team (A D) + kind (N name, V value) + ":" + one line per row.
void show(MatchFinishedEvent const& match);

} // namespace xbf::game::MatchResults
