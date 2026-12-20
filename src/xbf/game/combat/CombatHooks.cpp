#include "xbf/game/combat/CombatHooks.h"

namespace xbf::game {

CombatHooks& combatHooks() {
    static CombatHooks hooks;
    return hooks;
}

int applyArmorReduction(Player& player, int damage) {
    if (auto const& fn = combatHooks().applyArmorReduction) return fn(player, damage);
    return damage;
}

} // namespace xbf::game
