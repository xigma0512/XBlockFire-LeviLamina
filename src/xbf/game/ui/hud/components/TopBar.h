#pragma once

#include "xbf/game/util/RoomId.h"

#include <string>
#include <vector>

namespace xbf::game::TopBar {

// Top-of-screen match bar. The text is sent as the title and parsed by the resource pack (ui/hud_screen.json,
// control "xbf_top_bar", generated): "xbfhud:" + 33 encoded chars + the minimap (Minimap.h) + notification lines.
//
//   OWN(2) ENEMY(2) TIME(5) TC OWN_PIPS(10) ENEMY_PIPS(10) SIDE BOMB MODE
//
// Every char of the fixed part is encoded as a letter G..S ('0'..'9' -> G..P, ' ' -> Q, ':' -> R, '.' -> S; flags
// G / H): JSON UI cannot cut a string at a computed position, so the pack tests single chars against these letters
// and recovers the notification text by removing the marker and the letters G..S. Notifications must therefore not
// contain the capital letters G..S. Scores are "tens units" with a space for no tens; TIME is always 5 chars
// ("01:45" / "09.85"). TC G = white, H = red; each survival pip slot G = empty, H = alive, I = dead (one letter per
// slot: chained digit comparisons were evaluated unreliably by JSON UI); SIDE G = viewer is attacker; BOMB H =
// planted; MODE G = bombplant (survival pips shown), H = deathmatch.
struct Data {
    int                      ownScore   = 0;
    int                      enemyScore = 0;
    std::string              time;            // ASCII, at most 5 characters ("1:45", "14.35")
    bool                     timeRed    = false;
    int                      ownAlive   = 0;
    int                      ownTotal   = 0;
    int                      enemyAlive = 0;
    int                      enemyTotal = 0;
    bool                     viewerAttacker = false;
    bool                     bombPlanted    = false;
    bool                     showSurvival   = true;
    std::string              minimap; // Minimap::format, always present: the notification text follows it
    std::vector<std::string> extraLines;
};

// How long (ticks) the views keep the bar up after a push. They push it every tick, except while the phase changes:
// RoundEnd -> PreRoundStart -> Buying is the longest gap, 14 ticks. Hud removes it on the way to the lobby.
constexpr int         STAY     = 30;
constexpr char const* CATEGORY = "game_status";

std::string format(Data const& data);

// Ticks between two changes of what moves all the time, the hundredths and the minimap. All of them change in the same tick:
// every change is a new title.
constexpr int REFRESH = 3;

// The time for the bar: formatTime, but `precise` only as of the last REFRESH.
std::string clock(int ticks, bool precise, RoomId room);

// "mm:ss", or "ss.ss" when `precise` (last seconds), from a tick count (always 5 chars).
std::string formatTime(int ticks, bool precise);

} // namespace xbf::game::TopBar
