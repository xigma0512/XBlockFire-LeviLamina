#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

// Shows the fire cooldown / raise progress on the experience bar.
namespace GunFireCooldownView {

// Subscribes gunFired (all but full auto) and playerLeave.
void init();
void shutdown();

void startRaise(Player& player, double duration);                  // ms
void startCooldown(Player& player, double left, double duration); // ms; one that is already running
void stop(Player& player);

} // namespace GunFireCooldownView

} // namespace xbf::game
