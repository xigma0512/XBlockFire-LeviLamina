#include "xbf/game/ui/hud/components/MatchScore.h"

#include "xbf/game/util/FormatCode.h"

namespace xbf::game::MatchScore {

std::string format(int leftScore, std::string const& timeStr, int rightScore) {
    return cat(
        FC::MaterialEmerald, std::to_string(leftScore), " ", FC::Gray, "|| ", timeStr, " ", FC::Gray, "|| ",
        FC::MaterialRedstone, std::to_string(rightScore)
    );
}

} // namespace xbf::game::MatchScore
