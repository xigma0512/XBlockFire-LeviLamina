#pragma once

#include "xbf/game/util/FormatCode.h"

#include <algorithm>

// How a ping is shown, in the sidebar and on the pause screen.
namespace xbf::game::PingText {

// In steps of 5 ms: every other value is a new row for the clients.
inline int rounded(int ping) { return std::min(9999, (ping + 2) / 5 * 5); }

inline char const* color(int ping) { return ping < 80 ? FC::Green : ping < 150 ? FC::Yellow : FC::Red; }

// Signal bars in front of the number in the sidebar, 4, 2 or 1 of four lit: U+E207, E206, E205 of font/glyph_E2.png
// (tools/rp/gen_glyphs.py). White there, so the color code of the text tints them.
inline char const* bars(int ping) { return ping < 80 ? "\xEE\x88\x87" : ping < 150 ? "\xEE\x88\x86" : "\xEE\x88\x85"; }

} // namespace xbf::game::PingText
