#pragma once

#include "xbf/game/player/TeamEnum.h"

#include <optional>

namespace xbf::game::MatchResults {

struct Match {
    std::optional<TeamEnum> winner; // nullopt = draw
    int                     attackerScore = 0;
    int                     defenderScore = 0;
    bool                    bombPlant     = false; // adds the plant / defuse columns
};

// Takes the statistics of everyone in the room now and shows the results page to them a moment later (after the
// "game over" title). A SimpleForm: the resource pack (tools/rp/gen_shop_form.py) lays its buttons out as the columns
// of one table per team. Text of a button: "xr" + team (A D) + kind (N name, V value) + ":" + one line per row.
void show(Match const& match);

} // namespace xbf::game::MatchResults
