#include "xbf/game/core/bots/BotGrenades.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Raycast.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"

#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace xbf::game::BotGrenades {

namespace {
using Why = Place::Why;

struct Kind {
    double nearest;   // blocks: it does not throw it closer to itself
    double teammates; // nobody of the team within this distance
    double within;
    int    lasts;     // ticks: no other one there
};
std::map<std::string, Kind> const KINDS{
    {"fragmentation", {9.5, 8.5, 3, 100}}, // it hurts within 5.5 blocks of where it ends up
    {"incendiary_grenade", {7.5, 7.5, 2.5, 140}}, // it burns within 4
    {"flashbang", {7, 0, 4, 80}},
    {"smoke_grenade", {7, 0, 3, 410}}, // with the flight
};
constexpr double FARTHEST     = 30; // one with a fuse does not get much further
constexpr double HIGHEST      = 8;
constexpr double SAME_PLACE   = 7;
constexpr double FLASH_BLINDS = 20; // blocks: a teammate who looks there
constexpr double FLASH_COSINE = -0.2;

struct Throw {
    RoomId        room;
    TeamEnum      team;
    std::string   productId;
    Vec3          at;
    std::uint64_t until;
    std::uint64_t blast; // 0: it hurts nobody
};
std::vector<Throw> gThrows;

std::uint64_t now() { return scheduler().currentTick(); }

std::vector<std::string> kindsFor(Why why) {
    switch (why) {
    case Why::Enemy: return {"fragmentation", "flashbang", "incendiary_grenade"};
    case Why::Entry: return {"smoke_grenade", "flashbang"};
    case Why::Cover: return {"smoke_grenade"};
    default: return {"incendiary_grenade", "fragmentation"};
    }
}

bool carries(Player& bot, std::string const& productId) {
    auto const* product = ShopCatalogLookup::getProduct(productId);
    return product && typeOf(getSlot(bot, product->slot)) == product->itemStackTypeId;
}

bool isSafe(Player& bot, std::string const& productId, Kind const& kind, Vec3 const& target) {
    for (auto* other : MemberManager::getPlayers(MemberManager::roomOf(bot), {.team = MemberManager::getPlayerTeam(bot), .is_alive = true})) {
        if (other == &bot || !MemberManager::isFighting(*other)) continue;
        double distance = math::distance(location(*other), target);
        if (distance < kind.teammates) return false;
        if (productId != "flashbang" || distance > FLASH_BLINDS) continue;
        Vec3 eyes = headLocation(*other), blast = math::add(target, math::v3(0, 0.5, 0));
        bool looks = math::dot(math::normalize(math::sub(blast, eyes)), viewDirection(*other)) > FLASH_COSINE;
        if (looks && !isLineBlocked(dimensionOf(bot), eyes, blast)) return false;
    }
    return true;
}

bool isTaken(RoomId room, TeamEnum team, std::string const& productId, Vec3 const& target) {
    return std::ranges::any_of(gThrows, [&](Throw const& other) {
        bool smoke = productId == "smoke_grenade", otherSmoke = other.productId == "smoke_grenade";
        return other.room == room && other.team == team && smoke == otherSmoke && math::distance(other.at, target) < SAME_PLACE;
    });
}
} // namespace

std::optional<Plan> choose(Player& bot, std::vector<Place> const& places) {
    std::erase_if(gThrows, [](Throw const& old) { return now() >= old.until; });
    auto team = MemberManager::getPlayerTeam(bot);
    for (auto const& place : places) {
        Vec3   way      = math::sub(place.at, location(bot));
        double distance = std::hypot(way.x, way.z);
        if (distance > FARTHEST || std::abs(way.y) > HIGHEST) continue;
        auto   kinds = kindsFor(place.why);
        std::ranges::rotate(kinds, kinds.begin() + (std::ptrdiff_t)(math::random() * (double)kinds.size()));
        for (auto const& productId : kinds) {
            auto const& kind = KINDS.at(productId);
            if (!carries(bot, productId) || distance < kind.nearest) continue;
            if (isTaken(MemberManager::roomOf(bot), team, productId, place.at) || !isSafe(bot, productId, kind, place.at)) continue;
            return Plan{productId, place.at, kind.within};
        }
    }
    return std::nullopt;
}

bool isSafe(Player& bot, Plan const& plan) { return isSafe(bot, plan.productId, KINDS.at(plan.productId), plan.target); }

void thrown(Player& bot, Plan const& plan) {
    constexpr int APPEARS = 4; // ticks until it is in the air
    auto const&   kind    = KINDS.at(plan.productId);
    std::uint64_t blast   = plan.productId == "fragmentation" ? now() + APPEARS + GrenadeSystem::triggerOf(plan.productId).fuse : 0;
    gThrows.push_back({MemberManager::roomOf(bot), MemberManager::getPlayerTeam(bot), plan.productId, plan.target, now() + kind.lasts, blast});
}

bool isBlastNear(Player& bot) {
    return std::ranges::any_of(gThrows, [&](Throw const& one) {
        return now() < one.blast && one.room == MemberManager::roomOf(bot) && one.team == MemberManager::getPlayerTeam(bot)
            && math::distance(location(bot), one.at) < KINDS.at(one.productId).teammates;
    });
}

void clear(RoomId room) {
    std::erase_if(gThrows, [room](Throw const& one) { return one.room == room; });
}

} // namespace xbf::game::BotGrenades
