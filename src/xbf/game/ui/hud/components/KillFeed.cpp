#include "xbf/game/ui/hud/components/KillFeed.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/FormatCode.h"

#include <deque>

namespace xbf::game::KillFeed {

namespace {
constexpr int    LINE_TICKS = 6 * 20;
constexpr size_t MAX_LINES  = 4; // more would run into the sidebar of a full room

struct Line {
    std::string   text;
    std::uint64_t expireTick;
};
std::deque<Line> lines;

void send() {
    std::string text;
    for (auto const& line : lines) {
        if (!text.empty()) text += cat("\n", FC::Reset);
        text += line.text;
    }
    for (auto* player : allPlayers()) setBossBarText(*player, text);
}

void expire() {
    size_t before = lines.size();
    while (!lines.empty() && lines.front().expireTick <= scheduler().currentTick()) lines.pop_front();
    if (lines.size() != before) send();
}
} // namespace

void push(std::string const& line) {
    if (lines.size() >= MAX_LINES) lines.pop_front();
    lines.push_back(Line{line, scheduler().currentTick() + LINE_TICKS});
    send();
    scheduler().runTimeout(expire, LINE_TICKS);
}

void shutdown() {
    if (lines.empty()) return;
    lines.clear();
    send();
}

} // namespace xbf::game::KillFeed
