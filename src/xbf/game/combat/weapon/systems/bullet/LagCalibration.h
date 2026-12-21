#pragma once

#include "xbf/api/Server.h"

#include <string>

// Measures how long the client takes to show a movement on top of the ping (WeaponSettings: interpolationMs), which cannot
// be read from anywhere. A bot walks to and fro in front of the tester, who hits it with the left button. The client sends
// along which point of the bot it hit, so the position it was showing is known exactly, no matter when the button was
// pressed; the time the bot was there is the delay.
namespace xbf::game::LagCalibration {

void init();
void shutdown();

// Starts a measurement for `tester`, or ends the running one. Returns the text to show and whether it worked.
struct Result {
    std::string text;
    bool        ok;
};
Result toggle(Player& tester);

} // namespace xbf::game::LagCalibration
