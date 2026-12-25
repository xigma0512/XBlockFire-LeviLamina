#pragma once

class Player;

namespace xbf::game {

// The scope of guns with `customScope` (SSG 08): the vanilla spyglass, which the AWP is made of, exists only once.
//   zoom    : camera FOV instruction from here
//   overlay : "xbf_scope" in ui/hud_screen.json, shown from one scopeChanged event to the next
//   gun     : its attachable hides it while the trigger is held (tools/rp/gen_gun_anim.py)
// All three follow the same rule: the item is in use, items may be used and no reload runs. It is checked every tick, so
// death, a slot change, a reload, a phase change or the loss of the gun end the zoom without their own handling.
// Also hides the crosshair while a sniper rifle is in the hand and not aimed through its scope.
namespace ScopeSystem {

void init();
void shutdown();

// The viewer holds nothing of their own but sees what `mate` sees through the scope, the AWP's too; nullptr: the end.
void watch(Player& viewer, Player const* mate);

} // namespace ScopeSystem

} // namespace xbf::game
