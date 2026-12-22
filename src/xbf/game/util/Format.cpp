#include "xbf/game/util/Format.h"

#include "xbf/api/Math.h"
#include "xbf/game/util/FormatCode.h"

namespace xbf::game {

std::string progressBar(double duration, double currentTime, int barLength) {
    if (duration <= 0 || currentTime < 0 || currentTime > duration) return "Invalid progress bar parameters.";

    double progress = currentTime / duration;
    int    filled   = (int)math::jsRound(progress * barLength);

    return cat(FC::Green, std::string(filled, '|'), FC::Gray, std::string(barLength - filled, '|'));
}

} // namespace xbf::game
