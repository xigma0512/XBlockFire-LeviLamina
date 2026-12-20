#pragma once

#include <string>

namespace xbf::game::SurvivalIcons {

// ui/hud/components/SurvivalIcons.ts: "O O X" / "X O O" icon row.
// alignRight pads from the left (to right-align), maxCount = max players for the padding.
std::string format(int total, int alive, bool alignRight, int maxCount);

} // namespace xbf::game::SurvivalIcons
