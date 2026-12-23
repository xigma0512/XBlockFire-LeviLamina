#pragma once

#include "xbf/game/util/Targets.h"

#include <string>

namespace xbf::game::Chat {

// Sends "§l§7> " + text to each target (default: all players).
void announce(std::string const& message, Targets const& target = {});

} // namespace xbf::game::Chat
