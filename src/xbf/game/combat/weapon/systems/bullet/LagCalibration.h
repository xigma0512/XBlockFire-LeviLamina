#pragma once

#include "xbf/api/Server.h"

#include <string>

// Measures how long the client takes to show a movement on top of the ping (WeaponSettings: interpolationMs), which cannot
// be read from anywhere. A bot walks from side to side in front of the tester, who keeps the crosshair still and fires when
// the bot is in the middle of it. The age of the bot's position that lies on the line of fire is the delay.
namespace xbf::game::LagCalibration {

void init();
void shutdown();

// Starts a measurement for `tester`, or ends the running one. Returns the text to show and whether it worked.
struct Result {
    std::string text;
    bool        ok;
};
Result toggle(Player& tester);

// A shot of any player, before its bullets.
void onShot(Player& shooter);

} // namespace xbf::game::LagCalibration
