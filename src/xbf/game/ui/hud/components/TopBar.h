#pragma once

#include <string>
#include <vector>

namespace xbf::game::TopBar {

// Top-of-screen match bar. The text is sent as the title and parsed by the resource pack (ui/hud_screen.json,
// control "xbf_top_bar"), which draws the score boxes, timer, survival pips and C4 icon. ASCII payload:
//
//   "xbfhud:" 'Q' OWN(2) ENEMY(2) 'R' TIME(5) TIME_COLOR 'S' OWN_ALIVE OWN_TOTAL ENEMY_ALIVE ENEMY_TOTAL SIDE BOMB MODE
//   [extra lines]
//
// Q / R / S start the three fixed-width segments; the UI drops each segment by its length, and the delimiter keeps
// those removals unique (see gen_rp / hud_screen.json). TIME_COLOR 'w' / 'r'; SIDE 'A' = viewer is attacker, 'D'
// otherwise; BOMB '1' = C4 planted; MODE 'B' shows the survival pips, 'D' (deathmatch) hides them. Anything after
// the fixed part (notifications) is shown under the bar. Keep the layout in sync with the resource pack.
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
    std::vector<std::string> extraLines;
};

std::string format(Data const& data);

// "m:ss", or "ss.ss" when `precise` (last seconds), from a tick count.
std::string formatTime(int ticks, bool precise);

} // namespace xbf::game::TopBar
