#include "xbf/game/ui/hud/components/KillFeed.h"

#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/util/FormatCode.h"

#include <algorithm>
#include <deque>

namespace xbf::game::KillFeed {

namespace {
constexpr int    LINE_TICKS = 10 * 20;
constexpr size_t MAX_LINES  = 6; // FEED_LINES in tools/rp/gen_rp.py, which puts the sidebar right below
// The last 2.5 seconds of a line: it fades out in steps.
constexpr int FADE_STEPS = 10;
constexpr int STEP_TICKS = 5;

struct Line {
    std::string             text;
    PlayerId                victim;
    std::optional<PlayerId> killer;
    std::uint64_t           expireTick;
};
std::deque<Line> lines;
std::string      shownLevels; // of all lines, as the players have them
std::uint64_t    sendTick = 0; // the last tick that asked for a send()

// 0 = solid ... FADE_STEPS - 1 = nearly gone, one digit per line.
std::string fadeLevels() {
    std::string levels;
    for (auto const& line : lines) {
        int steps  = ((int)(line.expireTick - scheduler().currentTick()) + STEP_TICKS - 1) / STEP_TICKS; // left to go
        levels    += std::to_string(FADE_STEPS - std::clamp(steps, 1, FADE_STEPS));
    }
    return levels;
}

// Tells the resource pack how to draw line `index`. Format codes only: nothing of it is drawn. Must match feed_level_marker
// and feed_own_marker in tools/rp/gen_rp.py.
std::string markers(size_t index, char level, bool own) {
    auto line = cat("§", std::to_string(index));
    return cat("§1", line, "§", std::string(1, level), FC::Reset, own ? cat("§a", line, FC::Reset) : std::string());
}

// `fadeOnly`: the lines are the same as before.
void send(bool fadeOnly) {
    shownLevels = fadeLevels();
    std::string text;
    for (auto const& line : lines) {
        if (!text.empty()) text += cat("\n\n", FC::Reset); // the resource pack counts on the empty line
        text += line.text;
    }
    for (auto* player : allPlayers()) {
        auto        id = idOf(*player);
        std::string hidden;
        for (size_t i = 0; i < lines.size(); ++i) hidden += markers(i, shownLevels[i], lines[i].victim == id || lines[i].killer == id);
        if (fadeOnly) changeBossBarText(*player, hidden + text);
        else setBossBarText(*player, hidden + text);
    }
}

void update() {
    size_t before = lines.size();
    while (!lines.empty() && lines.front().expireTick <= scheduler().currentTick()) lines.pop_front();
    bool fadeOnly = lines.size() == before;
    if (!fadeOnly || fadeLevels() != shownLevels) send(fadeOnly);
}
} // namespace

void push(std::string const& line, PlayerId victim, std::optional<PlayerId> killer) {
    if (lines.size() >= MAX_LINES) lines.pop_front();
    lines.push_back(Line{line, victim, killer, scheduler().currentTick() + LINE_TICKS});
    // A grenade kills several players in one tick: once for all of them, the clients build the bar anew each time.
    if (auto now = scheduler().currentTick(); sendTick != now) {
        sendTick = now;
        scheduler().run([] { send(false); });
    }
    for (int step = 0; step < FADE_STEPS; ++step) scheduler().runTimeout(update, LINE_TICKS - step * STEP_TICKS);
}

void shutdown() {
    if (lines.empty()) return;
    lines.clear();
    send(false);
}

} // namespace xbf::game::KillFeed
