#pragma once

#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/command/CommandResult.h"

#include <optional>

namespace xbf::game::DebugRecoilCommand {

// Prototype: which recoil the server uses (Recoil.h), until it restarts. nullopt: only tells.
CommandResult use(std::optional<Recoil::Mode> mode);

void registerCommands();

} // namespace xbf::game::DebugRecoilCommand
