#include "xbf/game/util/Format.h"

#include "xbf/api/Math.h"
#include "xbf/game/util/FormatCode.h"

namespace xbf::game {

namespace {
std::string repeat(std::string const& s, int n) {
    std::string out;
    for (int i = 0; i < n; ++i) out += s;
    return out;
}
} // namespace

std::string
progressBar(double duration, double currentTime, int barLength, std::string const& filledTag, std::string const& emptyTag) {
    if (duration <= 0 || currentTime < 0 || currentTime > duration) return "Invalid progress bar parameters.";

    double progress = currentTime / duration;
    int    filled   = (int)math::jsRound(progress * barLength);
    int    empty    = barLength - filled;

    return cat(FC::Green, repeat(filledTag, filled), FC::Gray, repeat(emptyTag, empty));
}

} // namespace xbf::game
