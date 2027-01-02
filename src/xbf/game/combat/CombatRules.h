#pragma once

#include "xbf/game/util/RoomId.h"

#include <optional>
#include <string>

class Player;

namespace xbf::game {

// What the weapons have to know about the match. combat does not depend on core: core/MatchCombatRules.cpp fills this
// in, Combat::init() takes it.
struct CombatRules {
    // No match running: everybody may shoot the guns they were given to test.
    bool (*inLobby)(RoomId room);
    // Reloading does not use up spare ammo.
    bool (*infiniteSpareAmmo)(RoomId room);
    // The damage that is left after the player's armor.
    int (*applyArmor)(Player& player, int damage);
    // For the statistics of the match: before the victim's health changes.
    void (*countDamage)(Player& attacker, Player& victim, double damage);
    // The hotbar slot a gun belongs in; nullopt when it has none.
    std::optional<int> (*homeSlot)(std::string const& gunId);
    bool (*isThrowable)(std::string const& itemTypeId);
};

CombatRules const& combatRules();
void               setCombatRules(CombatRules const& rules);

} // namespace xbf::game
