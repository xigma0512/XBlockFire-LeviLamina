#include "xbf/game/ui/hud/components/KillFeed.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/FormatCode.h"

#include <deque>

namespace xbf::game::KillFeed {

namespace {
constexpr int    LINE_TICKS = 12 * 20;
constexpr size_t MAX_LINES  = 4; // more would run into the sidebar of a full room

struct Line {
    std::string             text;
    PlayerId                victim;
    std::optional<PlayerId> killer;
    std::uint64_t           expireTick;
};
std::deque<Line> lines;

// Tells the resource pack to highlight line `index` of all lines. Format codes only: nothing of it is drawn. Must match
// feed_marker in tools/rp/gen_rp.py.
std::string marker(bool death, size_t index) {
    return cat(death ? "§2" : "§1", "§", std::to_string(lines.size()), "§", std::to_string(index), FC::Reset);
}

void send() {
    std::string text;
    for (auto const& line : lines) {
        if (!text.empty()) text += cat("\n", FC::Reset);
        text += line.text;
    }
    for (auto* player : allPlayers()) {
        auto        id = idOf(*player);
        std::string markers;
        for (size_t i = 0; i < lines.size(); ++i) {
            if (lines[i].victim == id) markers += marker(true, i); // also when killed by the own grenade
            else if (lines[i].killer == id) markers += marker(false, i);
        }
        setBossBarText(*player, markers + text);
    }
}

void expire() {
    size_t before = lines.size();
    while (!lines.empty() && lines.front().expireTick <= scheduler().currentTick()) lines.pop_front();
    if (lines.size() != before) send();
}
} // namespace

void push(std::string const& line, PlayerId victim, std::optional<PlayerId> killer) {
    if (lines.size() >= MAX_LINES) lines.pop_front();
    lines.push_back(Line{line, victim, killer, scheduler().currentTick() + LINE_TICKS});
    send();
    scheduler().runTimeout(expire, LINE_TICKS);
}

void shutdown() {
    if (lines.empty()) return;
    lines.clear();
    send();
}

} // namespace xbf::game::KillFeed
