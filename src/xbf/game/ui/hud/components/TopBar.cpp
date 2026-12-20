#include "xbf/game/ui/hud/components/TopBar.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace xbf::game::TopBar {

namespace {
char digit(int v) { return static_cast<char>('0' + std::clamp(v, 0, 9)); }
} // namespace

std::string format(Data const& d) {
    std::string out = "xbfhud:";
    out += 'Q';
    out += std::format("{:>2}{:>2}", std::clamp(d.ownScore, 0, 99), std::clamp(d.enemyScore, 0, 99));
    out += 'R';
    out += std::format("{:>5}", d.time.substr(0, 5));
    out += d.timeRed ? 'r' : 'w';
    out += 'S';
    out += digit(d.ownAlive);
    out += digit(d.ownTotal);
    out += digit(d.enemyAlive);
    out += digit(d.enemyTotal);
    out += d.viewerAttacker ? 'A' : 'D';
    out += d.bombPlanted ? '1' : '0';
    out += d.showSurvival ? 'B' : 'D';

    bool first = true;
    for (auto const& line : d.extraLines) {
        if (line.empty()) continue;
        if (!first) out += '\n';
        out += line;
        first = false;
    }
    return out;
}

std::string formatTime(int ticks, bool precise) {
    ticks       = std::max(0, ticks);
    int seconds = ticks / 20;
    if (precise) return std::format("{:.2f}", seconds + (ticks % 20) * 0.05);
    return std::format("{}:{:02}", seconds / 60, seconds % 60);
}

} // namespace xbf::game::TopBar
