#pragma once

#include "xbf/game/combat/weapon/GunActor.h"

#include <optional>
#include <string>

// Prototype: two kinds of recoil to compare, for the guns with a SprayFan and for the whole server.
//  fan   the longer the spray, the wider the bullets scatter and the harder the camera shakes, up to a limit
//  step  a number of accurate shots, then wide ones (TriggerSpread)
// Turning the player's view up is not possible: the client ignores a MovePlayerPacket with OnlyHeadRot.
namespace xbf::game::Recoil {

enum class Mode { Fan, Step };

void init(); // the mode of weapon.json

[[nodiscard]] Mode mode();
void               setMode(Mode mode);

[[nodiscard]] char const*         toString(Mode mode);
[[nodiscard]] std::optional<Mode> parse(std::string const& name);

// Whether the shots of this gun scatter by the fan now.
[[nodiscard]] bool fans(GunActor const& gun);

} // namespace xbf::game::Recoil
