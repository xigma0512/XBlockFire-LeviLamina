#pragma once

#include "xbf/api/Server.h"

#include <functional>

namespace xbf::game {

// Filled by LoadoutManager, so that combat does not depend on core.
struct CombatHooks {
    // LoadoutManager.applyArmorReduction(player, damage) = ceil(damage * (1 - reduction)).
    // Unset = no armor (reduction 0), i.e. ceil(damage).
    std::function<int(Player&, int)> applyArmorReduction;
};
CombatHooks& combatHooks();

// LoadoutManager.applyArmorReduction via the hook.
int applyArmorReduction(Player& player, int damage);

} // namespace xbf::game
