#include "xbf/game/ui/hud/components/SpectatorTags.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/ui/hud/components/Glyphs.h"
#include "xbf/game/util/FormatCode.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>

namespace xbf::game::SpectatorTags {

namespace {
constexpr int UPDATE_TICKS  = 2;
constexpr int REFRESH_TICKS = 20; // sends everything again, for targets that have come into view
constexpr int BAR_LENGTH    = 20; // one stroke = 2 health

using Tags = std::map<std::pair<PlayerId, PlayerId>, std::string>; // (viewer, target) -> text

Tags          shown;
TaskId        task        = kNoTask;
std::uint64_t lastRefresh = 0;

std::string healthBar(Player const& player) {
    float share  = std::clamp(currentHealth(player) / std::max(1.0f, maxHealth(player)), 0.0f, 1.0f);
    int   filled = (int)std::ceil(share * BAR_LENGTH);
    auto  color  = share > 0.5f ? FC::Green : share > 0.25f ? FC::Yellow : FC::Red;
    return cat(color, std::string(filled, '|'), FC::DarkGray, std::string(BAR_LENGTH - filled, '|'));
}

std::string tagOf(Player& player) {
    auto icon = findItem(player, ItemIds::C4) ? cat(FC::White, Glyphs::C4, " ") : std::string();
    return icon + healthBar(player);
}

Tags wanted() {
    Tags                 tags;
    std::vector<Player*> viewers = allPlayers();
    std::erase_if(viewers, [](Player* player) { return !MemberManager::isWatching(*player); });
    if (viewers.empty()) return tags;
    for (auto* target : allPlayers()) {
        if (!MemberManager::isFighting(*target)) continue;
        auto text = tagOf(*target);
        for (auto* viewer : viewers) tags[{idOf(*viewer), idOf(*target)}] = text;
    }
    return tags;
}

void send(std::pair<PlayerId, PlayerId> const& key, std::string const& text) {
    auto* viewer = findPlayer(key.first);
    auto* target = findPlayer(key.second);
    if (viewer && target) setOverheadText(*viewer, *target, text);
}

void show(Tags tags, bool refresh) {
    for (auto const& [key, text] : shown) {
        if (!tags.contains(key)) send(key, "");
    }
    for (auto const& [key, text] : tags) {
        auto old = shown.find(key);
        if (refresh || old == shown.end() || old->second != text) send(key, text);
    }
    shown = std::move(tags);
}

void update() {
    auto now     = scheduler().currentTick();
    bool refresh = now - lastRefresh >= REFRESH_TICKS;
    if (refresh) lastRefresh = now;
    show(wanted(), refresh);
}
} // namespace

void init() { task = scheduler().runInterval(update, UPDATE_TICKS); }

void shutdown() {
    scheduler().clearRun(task);
    task = kNoTask;
    show({}, false);
}

} // namespace xbf::game::SpectatorTags
