#include "xbf/game/combat/CombatRules.h"

namespace xbf::game {

namespace {
CombatRules gRules{};
} // namespace

CombatRules const& combatRules() { return gRules; }

void setCombatRules(CombatRules const& rules) { gRules = rules; }

} // namespace xbf::game
