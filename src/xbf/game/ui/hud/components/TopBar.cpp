#include "xbf/game/ui/hud/components/TopBar.h"

#include "xbf/api/Scheduler.h"

#include <algorithm>
#include <format>
#include <map>

namespace xbf::game::TopBar {

namespace {
// '0'..'9' -> G..P, ' ' -> Q, ':' -> R, '.' -> S (see TopBar.h)
char enc(char c) {
    if (c >= '0' && c <= '9') return static_cast<char>('G' + (c - '0'));
    if (c == ':') return 'R';
    if (c == '.') return 'S';
    return 'Q';
}
char flag(bool b) { return b ? 'H' : 'G'; }

constexpr int PIPS = 10; // slots per team, gen_rp.py PIPS

// Survival pip slots: H alive, I dead, G empty. More players than slots: the ones over it are not shown.
std::string encPips(int alive, int total) {
    std::string s;
    for (int i = 0; i < PIPS; ++i) s += i < alive ? 'H' : (i < total ? 'I' : 'G');
    return s;
}

std::string encScore(int v) {
    v = std::clamp(v, 0, 99);
    std::string s;
    s += v >= 10 ? enc(static_cast<char>('0' + v / 10)) : 'Q';
    s += enc(static_cast<char>('0' + v % 10));
    return s;
}

struct Shown {
    std::uint64_t refresh = ~0ull; // never yet
    int           ticks   = 0;     // left at that time
};
std::map<RoomId, Shown> gShown;
} // namespace

std::string format(Data const& d) {
    std::string out = "xbfhud:";
    out += encScore(d.ownScore);
    out += encScore(d.enemyScore);
    std::string time = std::format("{:>5}", d.time.substr(0, 5));
    for (char c : time) out += enc(c);
    out += flag(d.timeRed);
    out += encPips(d.ownAlive, d.ownTotal);
    out += encPips(d.enemyAlive, d.enemyTotal);
    out += flag(!d.viewerAttacker);
    out += flag(d.bombPlanted);
    out += flag(!d.showSurvival);
    out += d.minimap;

    bool first = true;
    for (auto const& line : d.extraLines) {
        if (line.empty()) continue;
        if (!first) out += '\n';
        out += line;
        first = false;
    }
    return out;
}

std::string clock(int ticks, bool precise, RoomId room) {
    if (precise) {
        auto& shown  = gShown[room];
        auto refresh = scheduler().currentTick() / REFRESH;
        if (refresh != shown.refresh || ticks <= 0) shown = {refresh, ticks}; // the end stays on the screen for a moment
        ticks = shown.ticks;
    }
    return formatTime(ticks, precise);
}

std::string formatTime(int ticks, bool precise) {
    ticks       = std::max(0, ticks);
    int seconds = ticks / 20;
    if (precise) return std::format("{:05.2f}", std::min(99.99, seconds + (ticks % 20) * 0.05));
    return std::format("{:02}:{:02}", std::min(99, seconds / 60), seconds % 60);
}

} // namespace xbf::game::TopBar
