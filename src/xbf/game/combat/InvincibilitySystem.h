#pragma once

#include "xbf/api/Server.h"

#include <optional>
#include <string>

namespace xbf::game {

// modules/combat/InvincibilitySystem.ts (keyed by player name like the original). Everything that hurts through
// this mod honours it: bullets, knife, explosions and fire. PORT-FIX: only bullets did in the original.
namespace InvincibilitySystem {

void init();
void shutdown();

void setInvincible(Player const& player, int ticks);
bool isInvincible(Player const& player);
// Progress text "無敵時間\n<bar>" or nullopt when not (or no longer) invincible.
std::optional<std::string> getInvincibilityText(Player const& player);

// Pushes the 'invincibility' actionbar for players not holding a gun. Registered as a 1-tick interval.
void update();

} // namespace InvincibilitySystem

} // namespace xbf::game
