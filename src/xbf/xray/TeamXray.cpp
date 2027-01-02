#include "xbf/xray/TeamXray.h"

#include "xbf/api/Actors.h"
#include "xbf/api/ConfigFile.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"

#include "mc/network/MinecraftPacketIds.h"
#include "mc/network/MinecraftPackets.h"
#include "mc/network/packet/SetActorDataPacket.h"
#include "mc/world/actor/ActorDataIDs.h"
#include "mc/world/actor/DataItem.h"
#include "mc/world/actor/player/Player.h"

#include <map>
#include <utility>

namespace xbf::xray {

namespace {

Config                                      gConfig;
std::function<Team(Player&)>                gTeam;
std::function<bool(Player&)>                gAlive;
std::function<std::vector<Actor*>(Player&)> gExtra;
HiddenTest                                  gHidden;
GroupOf                                     gGroup;
TaskId                                      gTask        = kNoTask;
std::uint64_t                               gLastRefresh = 0;

constexpr int MARK_EXTRA = 1; // see TeamXray.h; players: markFor()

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

// True if every sample point of the target is hidden from the viewer's eye, by solid blocks or `hidden` of init().
bool fullyOccluded(Player& viewer, Player& target) {
    int  dim  = dimensionOf(viewer);
    Vec3 eye  = headLocation(viewer);
    Vec3 feet = location(target);
    Vec3 head = headLocation(target);
    Vec3 samples[] = {head, math::v3(feet.x, (feet.y + head.y) * 0.5, feet.z), math::v3(feet.x, feet.y + 0.2, feet.z)};
    for (auto const& p : samples) {
        if (!isLineBlocked(dim, eye, p) && !(gHidden && gHidden(viewer, eye, p))) return false;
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
    struct Member {
        Player* player;
        Team    team;
        bool    alive;
        int     group;
    };
    std::vector<Member> members;
    for (auto* p : players) {
        viewers[idOf(*p)] = p;
        if (Team team = gTeam(*p); team != Team::None) members.push_back({p, team, gAlive(*p), gGroup ? gGroup(*p) : 0});
    }

    for (auto const& [viewer, team, _, group] : members) {
        PlayerId viewerId = idOf(*viewer);

        for (auto const& [target, targetTeam, alive, targetGroup] : members) {
            if (target == viewer || !alive || targetGroup != group || !markFor(team, targetTeam, false)) continue;
            if (!inRange(*viewer, *target)) continue;

            bool visible = gMode == Mode::LineOfSight && !fullyOccluded(*viewer, *target);
            if (visible && !gConfig.outline) continue;
            ActorId targetId = actorIdOf(*target);
            desired[{viewerId, targetId}] = markFor(team, targetTeam, visible);
            targets[targetId]             = target;
        }

        if (gExtra) {
            for (auto* actor : gExtra(*viewer)) {
                if (!actor || !isValid(actor) || !inRange(*viewer, *actor)) continue;
                ActorId targetId = actorIdOf(*actor);
                desired[{viewerId, targetId}] = MARK_EXTRA;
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
    loadConfigFile(gConfig, "xray.json");
    bool always = gConfig.mode == "always";
    if (!always && gConfig.mode != "los")
        logger().warn("xray.json: unknown mode \"{}\" (use \"los\" or \"always\"): using los", gConfig.mode);
    gMode = always ? Mode::Always : Mode::LineOfSight;
    logger().info("Team x-ray: enabled={}, mode={}, outline={}", gConfig.enabled, always ? "always" : "los", gConfig.outline);
}

} // namespace

void init(
    std::function<Team(Player&)>                team,
    std::function<bool(Player&)>                alive,
    std::function<std::vector<Actor*>(Player&)> extra,
    HiddenTest                                  hidden,
    GroupOf                                     group
) {
    gTeam   = std::move(team);
    gAlive  = std::move(alive);
    gExtra  = std::move(extra);
    gHidden = std::move(hidden);
    gGroup  = std::move(group);
    loadConfig();
    gTask = scheduler().runInterval(update, std::max(1, gConfig.updateInterval));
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
    gShown.clear();
    gTeam   = {};
    gAlive  = {};
    gExtra  = {};
    gHidden = {};
    gGroup  = {};
}

} // namespace xbf::xray
