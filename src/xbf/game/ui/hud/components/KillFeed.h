#pragma once

#include "xbf/game/event/GameEvents.h"

#include <string>

namespace xbf::game::KillFeed {

// Kill messages at the top right of every player's screen: the newest at the bottom, each shown for a few seconds.
// Drawn by the resource pack from the boss bar text (ui/hud_screen.json, boss_health_grid), which gives a line a
// brighter background for the players it is about (the victim, the killer) and fades it out at the end.
// Nothing for a death nobody and nothing is to blame for.
void pushDeath(DeathCountedEvent const& ev);
void leave(Player& player); // the messages of the room that is left
void shutdown();

// The name of a weapon of the DeathCountedEvent, for the message to the victim (WatchHud.cpp). The feed shows icons.
[[nodiscard]] std::string weaponName(std::string const& weapon);
inline constexpr char const* HEADSHOT_ICON = "\xEE\x88\x82"; // \uE202

} // namespace xbf::game::KillFeed
