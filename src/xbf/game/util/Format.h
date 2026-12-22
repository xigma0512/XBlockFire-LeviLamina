#pragma once

#include <string>

namespace xbf::game {

// Returns "Invalid progress bar parameters." for out-of-range input.
std::string progressBar(
    double             duration,
    double             currentTime,
    int                barLength = 20,
    std::string const& filledTag = "|",
    std::string const& emptyTag  = "|"
);

} // namespace xbf::game
