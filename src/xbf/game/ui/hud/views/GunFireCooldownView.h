#pragma once

#include "xbf/api/Server.h"

namespace xbf::game {

// ui/hud/views/GunFireCooldownView.ts: shows the fire cooldown / raise progress on the experience bar.
namespace GunFireCooldownView {

// Subscribes gunFired (all but full auto) and playerLeave.
void init();
void shutdown();

void start(Player& player, double duration);
void startRaise(Player& player, double duration);
void cleanupPlayer(PlayerId playerId);

} // namespace GunFireCooldownView

} // namespace xbf::game
