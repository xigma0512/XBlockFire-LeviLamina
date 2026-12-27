#pragma once

#include "xbf/game/util/Targets.h"

#include <string>
#include <vector>

namespace xbf::game {

// Central output multiplexer (title / subtitle / actionbar queues).
namespace HudDriver {

void init();
void shutdown();

// duration in ticks; category "default" de-duplicates identical text, other categories replace each other.
void pushTitle(Targets const& target, std::string const& text, int duration, std::string const& category = "default");
void pushSubtitle(Targets const& target, std::string const& text, int duration, std::string const& category = "default");
// Not only with the next tick: for what has to change together with the picture behind it.
void sendTitles(Player& player);
// Takes the title messages of this category away from everybody, before their time is over.
void clearTitle(std::string const& category);
// Last one wins: empties the player's actionbar queue first.
void pushActionbar(Targets const& target, std::string const& text, int duration);

// Scope overlay of the resource pack (ui/hud_screen.json "xbf_scope"): a marker in the subtitle that shows no text.
void setScoped(Player& player, bool scoped);
// Our crosshair ("xbf_crosshair"), another marker. Everybody has it in place of the vanilla one, unless it is taken away.
void setCrosshair(Player& player, bool shown);
// Hidden markers for the resource pack in the subtitle, besides that of the scope (HitMarker.h). Stays until changed.
void setOverlay(Player& player, std::string const& markers);
// The first part of the subtitle, which the resource pack takes out of it (C4Progress.h). Not over the place of the player's
// own death. Stays until changed.
void setLead(Player& player, std::string const& text);

} // namespace HudDriver

} // namespace xbf::game
