#pragma once

#include "xbf/api/Server.h"

#include <functional>

namespace xbf::game {

// Seam to modules that are ported in later stages (LoadoutManager). Filled by the stage that ports them.
struct CombatHooks {
    // LoadoutManager.applyArmorReduction(player, damage) = ceil(damage * (1 - reduction)).
    // Unset = no armor (reduction 0), i.e. ceil(damage).
    std::function<int(Player&, int)> applyArmorReduction;
};
CombatHooks& combatHooks();

// LoadoutManager.applyArmorReduction via the hook.
int applyArmorReduction(Player& player, int damage);

} // namespace xbf::game
