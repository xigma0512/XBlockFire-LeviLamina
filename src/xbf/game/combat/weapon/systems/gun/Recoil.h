#pragma once

#include "xbf/game/combat/weapon/GunActor.h"

#include <optional>
#include <string>

// Prototype: three kinds of recoil to compare, for the guns with a ClimbingRecoil and for the whole server.
//  climb  the bullets fly above the crosshair, higher with every shot
//  view   the view goes up instead (ViewKick.h), the bullets go where the crosshair is
//  step   no climb: a number of accurate shots, then wide ones (TriggerSpread)
namespace xbf::game::Recoil {

enum class Mode { Climb, View, Step };

void init(); // the mode of weapon.json

[[nodiscard]] Mode mode();
// `viewDelayMs`: the view goes up this much later, as for a player with a higher ping.
void              setMode(Mode mode, int viewDelayMs = 0);
[[nodiscard]] int viewDelayMs();

[[nodiscard]] char const*         toString(Mode mode);
[[nodiscard]] std::optional<Mode> parse(std::string const& name);

// Whether the shots of this gun climb now, or lift the view.
[[nodiscard]] bool climbs(GunActor const& gun);

} // namespace xbf::game::Recoil
