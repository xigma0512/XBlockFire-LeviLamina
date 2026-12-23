#pragma once

#include "xbf/game/util/Targets.h"

#include <string>
#include <vector>

namespace xbf::game {

// Central output multiplexer (chat / title / subtitle / actionbar queues + sidebar).
namespace HudDriver {

void init();
void shutdown();

// Sends "§l§7> " + text to each target (default: all players).
void chat(std::string const& message, Targets const& target = {});

// duration in ticks; category "default" de-duplicates identical text, other categories replace each other.
void pushTitle(Targets const& target, std::string const& text, int duration, std::string const& category = "default");
void pushSubtitle(Targets const& target, std::string const& text, int duration, std::string const& category = "default");
// Takes the title messages of this category away from everybody, before their time is over.
void clearTitle(std::string const& category);
// Last one wins: empties the player's actionbar queue first.
void pushActionbar(Targets const& target, std::string const& text, int duration, std::string const& category = "default");

// Scope overlay of the resource pack (ui/hud_screen.json "xbf_scope"): a marker in the subtitle that shows no text.
void setScoped(Player& player, bool scoped);

void setSidebar(std::vector<std::string> const& lines);
void clearSidebar();

} // namespace HudDriver

} // namespace xbf::game
