#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

// Shows the fire cooldown / raise progress on the experience bar.
namespace GunFireCooldownView {

// Subscribes gunFired (all but full auto) and playerLeave.
void init();
void shutdown();

void startRaise(Player& player, double duration);

} // namespace GunFireCooldownView

} // namespace xbf::game
