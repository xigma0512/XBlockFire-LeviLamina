#pragma once

#include <string>

namespace xbf::game::MatchScore {

// ui/hud/components/MatchScore.ts: "<Score> || <Time> || <Score>"
std::string format(int leftScore, std::string const& timeStr, int rightScore);

} // namespace xbf::game::MatchScore
