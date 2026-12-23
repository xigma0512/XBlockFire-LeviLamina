#pragma once

#include "xbf/game/event/GameEvents.h"

namespace xbf::game::KillFeed {

// Kill messages at the top right of every player's screen: the newest at the bottom, each shown for a few seconds.
// Drawn by the resource pack from the boss bar text (ui/hud_screen.json, boss_health_grid), which gives a line a
// brighter background for the players it is about (the victim, the killer) and fades it out at the end.
// Nothing for a death nobody and nothing is to blame for.
void pushDeath(DeathCountedEvent const& ev);
void shutdown();

} // namespace xbf::game::KillFeed
