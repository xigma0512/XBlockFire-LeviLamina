#include "xbf/game/ui/hud/drivers/HudDriver.h"

#include "xbf/api/Events.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/ui/hud/components/PauseTable.h"
#include "xbf/game/ui/hud/components/Sidebar.h"
#include "xbf/game/ui/hud/state/UiState.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Lifetime.h"

#include <algorithm>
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

// Must match SCOPE_MARKER in tools/rp/gen_rp.py. Format codes only: nothing of it is drawn.
constexpr char const* SCOPE_MARKER = "§s§c§o§p§e§r";
constexpr char const* CROSSHAIR_MARKER  = "§q§0§r"; // the same there
constexpr char const* VANILLA_CROSSHAIR = "crosshair"; // element of the hud command

std::unordered_set<PlayerId> scopedPlayers;
std::unordered_set<PlayerId> noCrosshair;
std::unordered_map<PlayerId, std::string> overlays;
std::unordered_map<PlayerId, std::string> leads;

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
    bool seesDeath = TeammateView::deathAge(player).has_value();
    if (!noCrosshair.contains(id) && !seesDeath) subtitleText += CROSSHAIR_MARKER; // nothing to aim at
    if (auto it = leads.find(id); it != leads.end() && !seesDeath) subtitleText.insert(0, it->second);
    if (auto it = overlays.find(id); it != overlays.end()) subtitleText += it->second;

    // A title makes the client work out the whole bar and the map again, so what is only in the subtitle goes without one.
    // But a subtitle alone needs a title that is there: the first one is complete, and so is everything outside a match, where
    // no bar would bring a lost title back.
    auto last        = lastTitleText.find(id);
    bool newTitle    = last == lastTitleText.end() || last->second != titleText;
    bool newSubtitle = subtitleText != lastSubtitleText[id];
    if (!newTitle && !newSubtitle) return;

    auto const subtitle = subtitleText.empty() ? " " : subtitleText;
    if (newTitle || titleText.empty()) setTitle(player, titleText.empty() ? " " : titleText, subtitle, 0, 20000000, 0);
    else setSubtitle(player, subtitle);
    lastTitleText[id]    = titleText;
    lastSubtitleText[id] = subtitleText;
}

void updateActionbar(Player& player) {
    auto id   = idOf(player);
    auto text = getActiveMessageText(id, actionbarQueue);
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
    scopedPlayers.erase(id);
    noCrosshair.erase(id);
    overlays.erase(id);
    leads.erase(id);
    lastTitleText.erase(id);
    lastSubtitleText.erase(id);
    lastActionbarText.erase(id);
    Minimap::forget(id);
    PauseTable::forget(id);
    Sidebar::forget(id);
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
    titleQueue.clear();
    subtitleQueue.clear();
    actionbarQueue.clear();
    scopedPlayers.clear();
    noCrosshair.clear();
    overlays.clear();
    leads.clear();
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

void sendTitles(Player& player) { updateTitleSubtitle(player); }

void clearTitle(Targets const& target, std::string const& category) {
    for (auto* player : target.resolve()) {
        auto it = titleQueue.find(idOf(*player));
        if (it != titleQueue.end()) std::erase_if(it->second, [&](HudMessage const& m) { return m.category == category; });
    }
}

void clearMessages(Player& player) {
    auto id = idOf(player);
    titleQueue.erase(id);
    subtitleQueue.erase(id);
    actionbarQueue.erase(id);
    scopedPlayers.erase(id);
    overlays.erase(id);
    leads.erase(id);
    Minimap::forget(id);
    PauseTable::forget(id);
    UiStateManager::forget(id);
}

void pushActionbar(Targets const& target, std::string const& text, int duration) {
    for (auto* p : target.resolve()) {
        actionbarQueue[idOf(*p)].clear(); // Last one wins logic
        pushMessage(*p, actionbarQueue, text, duration, "default");
    }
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

void setLead(Player& player, std::string const& text) {
    if (text.empty()) leads.erase(idOf(player));
    else leads[idOf(player)] = text;
}

} // namespace xbf::game::HudDriver
