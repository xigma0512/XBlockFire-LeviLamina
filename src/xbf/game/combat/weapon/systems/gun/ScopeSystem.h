#pragma once

namespace xbf::game {

// The scope of guns with `customScope` (SSG 08): the vanilla spyglass, which the AWP is made of, exists only once.
//   zoom    : camera FOV instruction from here
//   overlay : "xbf_scope" in ui/hud_screen.json, shown from one scopeChanged event to the next
//   gun     : its attachable hides it while the trigger is held (tools/rp/gen_gun_anim.py)
// All three follow the same rule: the item is in use, items may be used and no reload runs. It is checked every tick, so
// death, a slot change, a reload, a phase change or the loss of the gun end the zoom without their own handling.
// Sneaking with a primary weapon zooms in a little as well (sneakFov in weapon.json), without overlay.
// Also hides the crosshair while a sniper rifle is in the hand and not aimed through its scope.
namespace ScopeSystem {

void init();
void shutdown();

} // namespace ScopeSystem

} // namespace xbf::game
