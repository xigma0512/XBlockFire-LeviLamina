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

Config                        gConfig;
std::function<Team(Player&)>  gTeam;
std::function<bool(Player&)>  gAlive;
TaskId                        gTask = kNoTask;
std::uint64_t                 gLastRefresh = 0;
SubscriptionId                gLeaveSub    = 0;

enum class Mode { LineOfSight, Greater, Always };
Mode gMode = Mode::LineOfSight;

// (viewer, target) -> mark currently shown on that viewer's client (absent = 0)
std::map<std::pair<PlayerId, PlayerId>, int> gShown;

int markFor(Team team, Mode mode) {
    int base = team == Team::Defender ? 1 : 2; // 1/2 = Always material, 3/4 = Greater material
    return mode == Mode::Greater ? base + 2 : base;
}

void sendMark(Player& viewer, Player& target, int mark) {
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

void update() {
    if (!gConfig.enabled || !gTeam || !gAlive) return;
    auto players = allPlayers();
    std::uint64_t now     = scheduler().currentTick();
    bool          refresh = now - gLastRefresh >= (std::uint64_t)std::max(1, gConfig.refreshInterval);
    if (refresh) gLastRefresh = now;

    std::map<std::pair<PlayerId, PlayerId>, int> desired;
    std::map<PlayerId, Player*>                  byId;
    for (auto* p : players) byId[idOf(*p)] = p;

    for (auto* viewer : players) {
        Team team = gTeam(*viewer);
        if (team == Team::None) continue;
        for (auto* target : players) {
            if (target == viewer) continue;
            if (gTeam(*target) != team || !gAlive(*target)) continue;
            if (dimensionOf(*target) != dimensionOf(*viewer)) continue;
            if (math::distance(location(*viewer), location(*target)) > gConfig.maxDistance) continue;
            bool show = gMode != Mode::LineOfSight || fullyOccluded(*viewer, *target);
            if (show) desired[{idOf(*viewer), idOf(*target)}] = markFor(team, gMode);
        }
    }

    // Turn off markers that should no longer be shown (viewer/target still online).
    for (auto it = gShown.begin(); it != gShown.end();) {
        auto vIt = byId.find(it->first.first);
        auto tIt = byId.find(it->first.second);
        if (vIt == byId.end() || tIt == byId.end()) {
            it = gShown.erase(it);
            continue;
        }
        if (!desired.contains(it->first)) {
            sendMark(*vIt->second, *tIt->second, 0);
            it = gShown.erase(it);
            continue;
        }
        ++it;
    }
    // Turn on / update markers.
    for (auto const& [key, mark] : desired) {
        auto shown = gShown.find(key);
        if (shown != gShown.end() && shown->second == mark && !refresh) continue;
        sendMark(*byId[key.first], *byId[key.second], mark);
        gShown[key] = mark;
    }
}

void loadConfig() {
    auto path = XBlockFire::getInstance().getSelf().getConfigDir() / "xray.json";
    if (!ll::config::loadConfig(gConfig, path)) {
        ll::config::saveConfig(gConfig, path);
    }
    if (gConfig.mode == "greater") gMode = Mode::Greater;
    else if (gConfig.mode == "always") gMode = Mode::Always;
    else gMode = Mode::LineOfSight;
    logger().info("Team x-ray: enabled={}, mode={}", gConfig.enabled, gConfig.mode);
}

} // namespace

void init(std::function<Team(Player&)> team, std::function<bool(Player&)> alive) {
    gTeam  = std::move(team);
    gAlive = std::move(alive);
    loadConfig();
    gTask     = scheduler().runInterval(update, std::max(1, gConfig.updateInterval));
    gLeaveSub = events::playerLeave().subscribe([](Player& p) { resetViewer(p); });
}

void shutdown() {
    // Clear every marker still shown on clients so nothing lingers after a disable/reload.
    if (level()) {
        for (auto const& [key, mark] : gShown) {
            auto* viewer = findPlayer(key.first);
            auto* target = findPlayer(key.second);
            if (viewer && target) sendMark(*viewer, *target, 0);
        }
    }
    scheduler().clearRun(gTask);
    gTask = kNoTask;
    events::playerLeave().unsubscribe(gLeaveSub);
    gShown.clear();
}

Config const& config() { return gConfig; }

void resetViewer(Player& viewer) {
    PlayerId id = idOf(viewer);
    for (auto it = gShown.begin(); it != gShown.end();) {
        if (it->first.first == id || it->first.second == id) {
            if (it->first.first == id) {
                if (auto* t = findPlayer(it->first.second)) sendMark(viewer, *t, 0);
            }
            it = gShown.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace xbf::xray
