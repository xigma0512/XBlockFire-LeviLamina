#pragma once

#include "xbf/game/combat/CombatRules.h"

namespace xbf::game::Combat {

// All weapon systems and ActorManager. InvincibilitySystem::init() is called separately by Game.cpp.
void init(CombatRules const& rules);
void shutdown();

} // namespace xbf::game::Combat
