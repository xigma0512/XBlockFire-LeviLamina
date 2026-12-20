#include "xbf/game/ui/hud/components/SurvivalIcons.h"

#include "xbf/game/util/FormatCode.h"

namespace xbf::game::SurvivalIcons {

std::string format(int total, int alive, bool alignRight, int maxCount) {
    std::string icons;
    int         dead = total - alive;

    if (alignRight) {
        // Padding from left
        for (int i = 0; i < maxCount - total; i++) icons += "  ";
        for (int i = 0; i < dead; i++) icons += cat(FC::Gray, "X ");
        for (int i = 0; i < alive; i++) icons += cat(FC::MaterialEmerald, "O ");
    } else {
        // Align Left (default)
        for (int i = 0; i < alive; i++) icons += cat(" ", FC::MaterialRedstone, "O");
        for (int i = 0; i < dead; i++) icons += cat(" ", FC::Gray, "X");
        for (int i = 0; i < maxCount - total; i++) icons += "  ";
    }

    return icons;
}

} // namespace xbf::game::SurvivalIcons
