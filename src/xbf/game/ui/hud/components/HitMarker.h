#pragma once

#include "xbf/game/event/GameEvents.h"

namespace xbf::game::HitMarker {

// Tells whoever hits or kills an enemy so, at the crosshair: a short white mark for a hit, a bigger red one for a
// kill, and a burst of particles where the enemy fell. Those who watch the player get the same (Sound::playOwn
// has the same rule), nobody else gets anything.
//
// Drawn by the resource pack (ui/hud_screen.json, xbf_hit_marker) from a hidden marker in the subtitle, format codes only:
// §m§<kind>§<step>§r, kind 0 hit, 1 kill; step 0 solid, 1-2 fading.
void init();
void shutdown();

} // namespace xbf::game::HitMarker
