#pragma once

#include "xbf/game/util/FormatCode.h"

#include <algorithm>

// How a ping is shown, in the sidebar and on the pause screen.
namespace xbf::game::PingText {

// In steps of 5 ms: every other value is a new row for the clients.
inline int rounded(int ping) { return std::min(9999, (ping + 2) / 5 * 5); }

inline char const* color(int ping) { return ping < 80 ? FC::Green : ping < 150 ? FC::Yellow : FC::Red; }

} // namespace xbf::game::PingText
