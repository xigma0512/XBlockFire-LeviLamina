#include "xbf/xray/TeamXray.h"

#include "xbf/XBlockFire.h"
#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"

#include "ll/api/Config.h"
#include "ll/api/io/Logger.h"

#include "mc/network/MinecraftPacketIds.h"
#include "mc/network/MinecraftPackets.h"
#include "mc/network/packet/SetActorDataPacket.h"
#include "mc/world/actor/ActorDataIDs.h"
#include "mc/world/actor/DataItem.h"
#include "mc/world/actor/player/Player.h"

#include <map>
#include <memory>
#include <utility>

namespace xbf::xray {

namespace {

Config                                      gConfig;
std::function<Team(Player&)>                gTeam;
std::function<bool(Player&)>                gAlive;
std::function<std::vector<Actor*>(Player&)> gExtra;
TaskId                                      gTask        = kNoTask;
std::uint64_t                               gLastRefresh = 0;
SubscriptionId                              gLeaveSub    = 0;

constexpr int MARK_SILHOUETTE = 1; // drawn through walls
constexpr int MARK_OUTLINE    = 2; // outline, normal depth test

enum class Mode { LineOfSight, Always };
Mode gMode = Mode::LineOfSight;

// (viewer, target actor) -> mark currently shown on that viewer's client (absent = 0)
std::map<std::pair<PlayerId, ActorId>, int> gShown;

void sendMark(Player& viewer, Actor& target, int mark) {
    auto pkt = std::static_pointer_cast<SetActorDataPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetActorData));
    pkt->mId = target.getRuntimeID();
    pkt->mPackedItems->emplace_back(DataItem::create(ActorDataIDs::MarkVariant, mark));
    pkt->sendTo(viewer);
}

// True if every sample point of the target is hidden from the viewer's eye by solid blocks.
bool fullyOccluded(Player& viewer, Player& target) {
    int  dim  = dimensionOf(viewer);
    Vec3 eye  = headLocation(viewer);
    Vec3 feet = location(target);
    Vec3 head = headLocation(target);
    Vec3 samples[] = {head, math::v3(feet.x, (feet.y + head.y) * 0.5, feet.z), math::v3(feet.x, feet.y + 0.2, feet.z)};
    for (auto const& p : samples) {
        if (!isLineBlocked(dim, eye, p)) return false;
    }
    return true;
}

bool inRange(Player& viewer, Actor& target) {
    return dimensionOf(target) == dimensionOf(viewer)
        && math::distance(location(viewer), location(target)) <= gConfig.maxDistance;
}

void update() {
    if (!gConfig.enabled || !gTeam || !gAlive) return;
    auto players = allPlayers();
    std::uint64_t now     = scheduler().currentTick();
    bool          refresh = now - gLastRefresh >= (std::uint64_t)std::max(1, gConfig.refreshInterval);
    if (refresh) gLastRefresh = now;

    std::map<std::pair<PlayerId, ActorId>, int> desired;
    std::map<PlayerId, Player*>                 viewers;
    std::map<ActorId, Actor*>                   targets;
    for (auto* p : players) viewers[idOf(*p)] = p;

    for (auto* viewer : players) {
        Team team = gTeam(*viewer);
        if (team == Team::None) continue;
        PlayerId viewerId = idOf(*viewer);

        for (auto* target : players) {
            if (target == viewer) continue;
            if (gTeam(*target) != team || !gAlive(*target)) continue;
            if (!inRange(*viewer, *target)) continue;

            int mark = MARK_SILHOUETTE;
            if (gMode == Mode::LineOfSight && !fullyOccluded(*viewer, *target)) {
                if (!gConfig.outline) continue;
                mark = MARK_OUTLINE;
            }
            ActorId targetId = actorIdOf(*target);
            desired[{viewerId, targetId}] = mark;
            targets[targetId]             = target;
        }

        if (gExtra) {
            for (auto* actor : gExtra(*viewer)) {
                if (!actor || !isValid(actor) || !inRange(*viewer, *actor)) continue;
                ActorId targetId = actorIdOf(*actor);
                desired[{viewerId, targetId}] = MARK_SILHOUETTE;
                targets[targetId]             = actor;
            }
        }
    }

    // Turn off markers that should no longer be shown (viewer/target still around).
    for (auto it = gShown.begin(); it != gShown.end();) {
        auto vIt = viewers.find(it->first.first);
        if (vIt == viewers.end()) {
            it = gShown.erase(it);
            continue;
        }
        if (!desired.contains(it->first)) {
            Actor* target = findActor(it->first.second);
            if (target && isValid(target)) sendMark(*vIt->second, *target, 0);
            it = gShown.erase(it);
            continue;
        }
        ++it;
    }
    // Turn on / update markers.
    for (auto const& [key, mark] : desired) {
        auto shown = gShown.find(key);
        if (shown != gShown.end() && shown->second == mark && !refresh) continue;
        sendMark(*viewers[key.first], *targets[key.second], mark);
        gShown[key] = mark;
    }
}

void loadConfig() {
    auto path = XBlockFire::getInstance().getSelf().getConfigDir() / "xray.json";
    if (!ll::config::loadConfig(gConfig, path)) {
        ll::config::saveConfig(gConfig, path);
    }
    gMode = gConfig.mode == "always" ? Mode::Always : Mode::LineOfSight;
    logger().info("Team x-ray: enabled={}, mode={}, outline={}", gConfig.enabled, gConfig.mode, gConfig.outline);
}

} // namespace

void init(
    std::function<Team(Player&)>                team,
    std::function<bool(Player&)>                alive,
    std::function<std::vector<Actor*>(Player&)> extra
) {
    gTeam  = std::move(team);
    gAlive = std::move(alive);
    gExtra = std::move(extra);
    loadConfig();
    gTask     = scheduler().runInterval(update, std::max(1, gConfig.updateInterval));
    gLeaveSub = events::playerLeave().subscribe([](Player& p) { resetViewer(p); });
}

void shutdown() {
    // Clear every marker still shown on clients so nothing lingers after a disable/reload.
    if (level()) {
        for (auto const& [key, mark] : gShown) {
            auto* viewer = findPlayer(key.first);
            auto* target = findActor(key.second);
            if (viewer && target && isValid(target)) sendMark(*viewer, *target, 0);
        }
    }
    scheduler().clearRun(gTask);
    gTask = kNoTask;
    events::playerLeave().unsubscribe(gLeaveSub);
    gShown.clear();
    gExtra = {};
}

Config const& config() { return gConfig; }

void resetViewer(Player& viewer) {
    PlayerId viewerId = idOf(viewer);
    ActorId  actorId  = actorIdOf(viewer);
    for (auto it = gShown.begin(); it != gShown.end();) {
        if (it->first.first == viewerId) {
            if (auto* t = findActor(it->first.second); t && isValid(t)) sendMark(viewer, *t, 0);
            it = gShown.erase(it);
        } else if (it->first.second == actorId) {
            it = gShown.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace xbf::xray
