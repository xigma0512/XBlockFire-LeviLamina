#pragma once

#include "xbf/api/Server.h"

#include <optional>
#include <string>

namespace xbf::game {

// Damage of an explosion or a burning area: health loss, or the death event when lethal, plus the hurt flash and sound.
// `attacker` is credited in the statistics and with the kill; `weapon` is the id for the kill feed.
void applyAreaDamage(
    Player&                 player,
    double                  damage,
    std::optional<PlayerId> attacker,
    std::string const&      weapon
);

} // namespace xbf::game
