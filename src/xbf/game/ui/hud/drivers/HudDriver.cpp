#include "xbf/game/ui/hud/drivers/HudDriver.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Sidebar.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/ui/hud/components/PauseTable.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <unordered_set>

namespace xbf::game::HudDriver {

namespace {

struct HudMessage {
    std::string text;
    int64_t     expireTick;
    std::string category;
};

using Queue    = std::vector<HudMessage>;
using QueueMap = std::unordered_map<PlayerId, Queue>;

QueueMap titleQueue;
QueueMap subtitleQueue;
QueueMap actionbarQueue;
QueueMap actionbarLines;

// Must match SCOPE_MARKER in tools/rp/gen_rp.py. Format codes only: nothing of it is drawn.
constexpr char const* SCOPE_MARKER = "§s§c§o§p§e§r";
constexpr char const* CROSSHAIR_MARKER  = "§q§0§r"; // the same there
constexpr char const* VANILLA_CROSSHAIR = "crosshair"; // element of the hud command

std::unordered_set<PlayerId> scopedPlayers;
std::unordered_set<PlayerId> noCrosshair;
std::unordered_map<PlayerId, std::string> overlays;

std::unordered_map<PlayerId, std::string> lastTitleText;
std::unordered_map<PlayerId, std::string> lastSubtitleText;
std::unordered_map<PlayerId, std::string> lastActionbarText;

TaskId gTask = kNoTask;
Subs   gSubs;

int64_t now() { return (int64_t)scheduler().currentTick(); }

void pushMessage(Player& player, QueueMap& queueMap, std::string const& text, int duration, std::string const& category) {
    auto&   queue      = queueMap[idOf(player)];
    int64_t expireTick = now() + duration;

    if (category == "default") {
        auto it = std::find_if(queue.begin(), queue.end(), [&](HudMessage const& m) {
            return m.text == text && m.category == "default";
        });
        if (it != queue.end()) {
            it->expireTick = std::max(it->expireTick, expireTick);
            return;
        }
    } else {
        auto it = std::find_if(queue.begin(), queue.end(), [&](HudMessage const& m) { return m.category == category; });
        if (it != queue.end()) queue.erase(it);
    }

    queue.push_back(HudMessage{text, expireTick, category});
}

// Returns active message text joined with "\n§r", or "" when nothing is active.
std::string getActiveMessageText(PlayerId id, QueueMap& queueMap) {
    auto it = queueMap.find(id);
    if (it == queueMap.end()) return {};
    auto&   messages = it->second;
    int64_t t        = now();
    messages.erase(
        std::remove_if(messages.begin(), messages.end(), [&](HudMessage const& m) { return !(m.expireTick > t); }),
        messages.end()
    );
    std::string out;
    bool        first = true;
    for (auto const& m : messages) {
        if (!first) out += cat("\n", FC::Reset);
        out += m.text;
        first = false;
    }
    return out;
}

void updateTitleSubtitle(Player& player) {
    auto id           = idOf(player);
    auto titleText    = getActiveMessageText(id, titleQueue);
    auto subtitleText = getActiveMessageText(id, subtitleQueue);
    if (scopedPlayers.contains(id)) subtitleText += SCOPE_MARKER;
    if (!noCrosshair.contains(id)) subtitleText += CROSSHAIR_MARKER;
    if (auto it = overlays.find(id); it != overlays.end()) subtitleText += it->second;

    if (titleText != lastTitleText[id] || subtitleText != lastSubtitleText[id]) {
        setTitle(player, titleText.empty() ? " " : titleText, subtitleText.empty() ? " " : subtitleText, 0, 20000000, 0);
        lastTitleText[id]    = titleText;
        lastSubtitleText[id] = subtitleText;
    }
}

void updateActionbar(Player& player) {
    auto id   = idOf(player);
    auto text = getActiveMessageText(id, actionbarQueue);
    auto line = getActiveMessageText(id, actionbarLines);
    if (!line.empty()) text += (text.empty() ? "" : cat("\n", FC::Reset)) + line;
    if (text != lastActionbarText[id]) {
        setActionBar(player, text);
        lastActionbarText[id] = text;
    }
}

void update() {
    for (auto* player : allPlayers()) {
        updateTitleSubtitle(*player);
        updateActionbar(*player);
    }
}

void cleanupPlayer(PlayerId id) {
    titleQueue.erase(id);
    subtitleQueue.erase(id);
    actionbarQueue.erase(id);
    actionbarLines.erase(id);
    scopedPlayers.erase(id);
    noCrosshair.erase(id);
    overlays.erase(id);
    lastTitleText.erase(id);
    lastSubtitleText.erase(id);
    lastActionbarText.erase(id);
    Minimap::forget(id);
    PauseTable::forget(id);
    UiStateManager::forget(id);
}

} // namespace

void init() {
    gTask = scheduler().runInterval(update, 1);
    for (auto* player : allPlayers()) hideHudElements(*player, {VANILLA_CROSSHAIR});
    gSubs.add(events::playerJoin(), [](Player& player) {
        hideHudElements(player, {VANILLA_CROSSHAIR});
        // Once more: what was sent while the client was loading may be lost, and nothing else would bring the crosshair.
        lastTitleText.erase(idOf(player));
        lastSubtitleText.erase(idOf(player));
    });
    gSubs.add(events::playerLeave(), [](Player& player) {
        PlayerId id = idOf(player);
        scheduler().run([id] { cleanupPlayer(id); });
    });
}

void shutdown() {
    if (gTask != kNoTask) scheduler().clearRun(gTask);
    gTask = kNoTask;
    gSubs.clear();
    // The titles are sent to stay: nothing else would take them off the screens.
    for (auto* player : allPlayers()) {
        if (!lastTitleText[idOf(*player)].empty() || !lastSubtitleText[idOf(*player)].empty()) setTitle(*player, " ", " ", 0, 20, 0);
    }
    for (auto* player : allPlayers()) showHudElement(*player, VANILLA_CROSSHAIR);
    clearSidebar();
    titleQueue.clear();
    subtitleQueue.clear();
    actionbarQueue.clear();
    actionbarLines.clear();
    scopedPlayers.clear();
    noCrosshair.clear();
    overlays.clear();
    lastTitleText.clear();
    lastSubtitleText.clear();
    lastActionbarText.clear();
}

void pushTitle(Targets const& target, std::string const& text, int duration, std::string const& category) {
    for (auto* p : target.resolve()) pushMessage(*p, titleQueue, text, duration, category);
}

void pushSubtitle(Targets const& target, std::string const& text, int duration, std::string const& category) {
    for (auto* p : target.resolve()) pushMessage(*p, subtitleQueue, text, duration, category);
}

void clearTitle(std::string const& category) {
    for (auto& [id, queue] : titleQueue) std::erase_if(queue, [&](HudMessage const& m) { return m.category == category; });
}

void pushActionbar(Targets const& target, std::string const& text, int duration) {
    for (auto* p : target.resolve()) {
        actionbarQueue[idOf(*p)].clear(); // Last one wins logic
        pushMessage(*p, actionbarQueue, text, duration, "default");
    }
}

void pushActionbarLine(Player& player, std::string const& text, int duration) {
    pushMessage(player, actionbarLines, text, duration, "line");
}

void setScoped(Player& player, bool scoped) {
    if (scoped) scopedPlayers.insert(idOf(player));
    else scopedPlayers.erase(idOf(player));
}

void setCrosshair(Player& player, bool shown) {
    if (shown) noCrosshair.erase(idOf(player));
    else noCrosshair.insert(idOf(player));
}

void setOverlay(Player& player, std::string const& markers) {
    if (markers.empty()) overlays.erase(idOf(player));
    else overlays[idOf(player)] = markers;
}

void setSidebar(std::vector<std::string> const& lines) {
    std::vector<std::string> uniqueLines;
    int                      blankCount = 0;
    for (auto line : lines) {
        bool blank = std::all_of(line.begin(), line.end(), [](unsigned char c) { return std::isspace(c) != 0; });
        if (blank) {
            ++blankCount;
            line = std::string((size_t)blankCount, ' '); // each blank line unique: N spaces
        }
        uniqueLines.push_back(std::move(line));
    }
    xbf::setSidebar(cat(FC::Gold, FC::Bold, L::translate("system.name")), uniqueLines);
}

void clearSidebar() { setSidebar({}); }

} // namespace xbf::game::HudDriver
