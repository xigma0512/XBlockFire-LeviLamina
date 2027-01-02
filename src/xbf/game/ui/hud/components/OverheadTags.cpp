#include "xbf/game/ui/hud/components/OverheadTags.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Output.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace xbf::game::OverheadTags {

namespace {
constexpr int UPDATE_TICKS  = 2;
constexpr int REFRESH_TICKS = 20; // sends everything again, for targets that have come into view
constexpr int WITH_C4       = 1000; // TAG_C4 in gen_rp.py; below it: the health in percent, 1-100

using Tags = std::map<std::pair<PlayerId, PlayerId>, int>; // (viewer, target) -> variant

Tags          shown;
TaskId        task        = kNoTask;
std::uint64_t lastRefresh = 0;

int tagOf(Player& player) {
    float share = currentHealth(player) / std::max(1.0f, maxHealth(player));
    int   tag   = std::clamp((int)std::ceil(share * 100), 1, 100);
    return findItem(player, ItemIds::C4) ? tag + WITH_C4 : tag;
}

// `target` is in the fight.
bool maySee(Player const& viewer, Player const& target) {
    if (!MemberManager::sameRoom(viewer, target)) return false;
    if (MemberManager::isWatching(viewer)) return true;
    if (idOf(viewer) == idOf(target) || TeammateView::watchedBy(viewer) == &target) return false; // the camera is in the head
    return MemberManager::includePlayer(viewer)
        && MemberManager::getPlayerTeam(viewer) == MemberManager::getPlayerTeam(target);
}

Tags wanted() {
    Tags tags;
    auto players = allPlayers();
    for (auto* target : players) {
        if (!MemberManager::isFighting(*target)) continue;
        int tag = tagOf(*target);
        for (auto* viewer : players) {
            if (maySee(*viewer, *target)) tags[{idOf(*viewer), idOf(*target)}] = tag;
        }
    }
    return tags;
}

void send(std::pair<PlayerId, PlayerId> const& key, int tag) {
    auto* viewer = findPlayer(key.first);
    auto* target = findPlayer(key.second);
    if (viewer && target) setVariantFor(*viewer, *target, tag);
}

void show(Tags tags, bool refresh) {
    for (auto const& [key, tag] : shown) {
        if (!tags.contains(key)) send(key, 0);
    }
    for (auto const& [key, tag] : tags) {
        auto old = shown.find(key);
        if (refresh || old == shown.end() || old->second != tag) send(key, tag);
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

} // namespace xbf::game::OverheadTags
