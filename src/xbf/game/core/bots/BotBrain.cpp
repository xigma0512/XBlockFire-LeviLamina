#include "xbf/game/core/bots/BotBrain.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/core/GameRoom.h"
#include "xbf/game/core/bots/BotFight.h"
#include "xbf/game/core/bots/BotWalk.h"
#include "xbf/game/core/bots/NavGraph.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchShopRules.h"
#include "xbf/game/core/phase/PhaseManager.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/world/MapRegister.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <map>
#include <optional>
#include <vector>

namespace xbf::game::BotBrain {

namespace {
constexpr int    C4_SLOT        = 3; // the C4 or the defuser
constexpr double EXPLORE_MS     = 2; // of each tick, until the map is known
constexpr int    MAP_MARGIN     = 100; // blocks around the spawn points
constexpr double AT_C4          = 1.2; // near enough to defuse it
constexpr double PICK_UP        = 2.5; // also from a crate it cannot climb
constexpr double AROUND_SITE    = 10;
constexpr int    WAIT_MIN = 100, WAIT_MAX = 300; // ticks at one place

struct Bot {
    BotWalk            walk;
    BotFight           fight;
    bool               bought    = false; // in this round or life
    std::uint64_t      buysAt    = 0;
    std::uint64_t      waitsTo   = 0; // rests at the place it has gone round to
    std::uint64_t      retriesAt = 0; // after it has found no way
    std::uint64_t      looksAt   = 0; // when it turns to something else
    std::optional<int> plan; // the node it is going to, to notice another plan
};

bool                    gActive = false;
Subs                    gSubs;
std::map<PlayerId, Bot> gBots;
std::optional<NavGraph> gMap;
bool                    gExplored = false;
std::vector<int>        gBombSites; // nodes
std::optional<int>      gSite;      // where the attackers go in this round
std::string             gPhase;

std::uint64_t now() { return scheduler().currentTick(); }
int           between(int from, int to) { return from + (int)(math::random() * (to - from + 1)); }
template <class T>
T const& anyOf(std::vector<T> const& list) { return list[between(0, (int)list.size() - 1)]; }

void letGo(PlayerId id, Bot& bot) {
    if (auto* player = findPlayer(id)) {
        bot.walk.forget(*player);
        bot.fight.stop(*player);
    }
    bot = {};
}

void forgetRound() {
    for (auto& [id, bot] : gBots) letGo(id, bot);
    gSite.reset();
}

void forgetMap() {
    forgetRound();
    gBots.clear();
    gMap.reset();
    gBombSites.clear();
    gExplored = false;
    gPhase.clear();
}

// ---- the map ----

void learnMap() {
    auto const& positions = MapRegister::getMap(gameroom().gameMapId()).positions;
    if (!gMap) {
        std::vector<Position> starts;
        for (auto const* list : {&positions.spawns.Attacker, &positions.spawns.Defender, &positions.dm_spawns.Attacker, &positions.dm_spawns.Defender})
            starts.insert(starts.end(), list->begin(), list->end());
        auto [west, east]   = std::ranges::minmax(starts, {}, &Position::x);
        auto [north, south] = std::ranges::minmax(starts, {}, &Position::z);
        gMap.emplace(NavGraph::Area{
            0, (int)west.x - MAP_MARGIN, (int)north.z - MAP_MARGIN, (int)east.x + MAP_MARGIN, (int)south.z + MAP_MARGIN
        });
        for (auto const& start : starts) gMap->addStart(start.toVec3());
    }
    if (gExplored) return;
    int known = (int)gMap->nodes().size();
    gExplored = gMap->explore(EXPLORE_MS);
    // At once: some corner of a map may never be loaded.
    for (int i = known; i < (int)gMap->nodes().size(); ++i)
        if (gMap->nodes()[i].bombSite) gBombSites.push_back(i);
    if (!gExplored) return;
    logger().info("Bots: the map has {} places to walk, {} of them on a bomb site", gMap->nodes().size(), gBombSites.size());
}

// Some place within `radius` of this one, on about the same height.
int placeNear(Vec3 const& middle, double radius) {
    std::vector<int> places;
    for (int i = 0; i < (int)gMap->nodes().size(); ++i) {
        Vec3 const& pos = gMap->nodes()[i].pos;
        if (math::distance(pos, middle) <= radius && std::abs(pos.y - middle.y) < 4) places.push_back(i);
    }
    return places.empty() ? gMap->nearest(middle).value_or(0) : anyOf(places);
}

// ---- buying ----

void buy(Player& player, Bot& bot) {
    bool deathmatch = gameroom().gameMode() == GameModeEnum::Deathmatch;
    bool open       = deathmatch ? !DeathmatchShopRules::closedReason(player) : BombPlantShopRules::canBuy(player);
    if (bot.bought || !open) return;
    if (bot.buysAt == 0) bot.buysAt = now() + between(10, 60);
    if (now() < bot.buysAt) return;
    bot.bought = true;

    auto guns = ShopCatalogLookup::getProductsByCategory(ShopCategoryId::Primary);
    if (deathmatch) {
        DeathmatchShopRules::choose(player, *anyOf(guns));
        return;
    }
    // Some gun that fits, and the best armor for the rest.
    int limit = BombPlantShopRules::pointLimit();
    for (int tries = 0; tries < 20 && !LoadoutManager::getLoadout(player).primary; ++tries)
        BombPlantShopRules::toggle(player, *anyOf(guns), false, limit);
    for (auto tier : {ArmorTier::Heavy, ArmorTier::Light}) {
        auto const* armor = ShopCatalogLookup::getArmorProduct(tier);
        if (LoadoutManager::getLoadout(player).armorTier == ArmorTier::None && armor) BombPlantShopRules::toggle(player, *armor, false, limit);
    }
}

// ---- what to do next ----

bool carriesC4(Player& player) { return typeOf(getSlot(player, C4_SLOT)) == ItemIds::C4; }

// Holds the use button with the C4 or the defuser. The game keeps the time.
void holdC4Item(Player& player, Bot& bot) {
    bot.walk.forget(player);
    if (selectedSlot(player) != C4_SLOT) return simulated::selectSlot(player, C4_SLOT);
    if (!isUsingItem(player)) simulated::use(player);
}

// Goes to this node, unless it is already on the way there. True: it is there.
bool goTo(Player& player, Bot& bot, int node) {
    if (math::distance(location(player), gMap->nodes()[node].pos) < 0.45) return true;
    if (bot.plan != node || !bot.walk.isOnTheWay()) {
        if (now() < bot.retriesAt) return false;
        bot.plan = node;
        if (!bot.walk.start(player, *gMap, node)) bot.retriesAt = now() + 20;
    }
    bot.walk.update(player, *gMap);
    return false;
}

// Goes round to places that `next` chooses and stays a while at each of them.
void wander(Player& player, Bot& bot, auto&& next) {
    if (bot.walk.isOnTheWay()) return bot.walk.update(player, *gMap);
    if (bot.plan) {
        bot.plan.reset();
        bot.waitsTo = now() + between(WAIT_MIN, WAIT_MAX);
    }
    if (now() < bot.waitsTo) return;
    int node = next();
    if (bot.walk.start(player, *gMap, node)) bot.plan = node;
    else bot.waitsTo = now() + 20;
}

bool isClosest(Player& player, Vec3 const& place) {
    auto team = MemberManager::getPlayerTeam(player);
    return std::ranges::none_of(gBots, [&](auto const& entry) {
        auto* other = findPlayer(entry.first);
        return other && other != &player && MemberManager::isFighting(*other) && MemberManager::getPlayerTeam(*other) == team
            && math::distance(location(*other), place) < math::distance(location(player), place);
    });
}

void playDeathmatch(Player& player, Bot& bot) {
    if (!bot.walk.isOnTheWay()) bot.waitsTo = std::min(bot.waitsTo, now() + 20); // no rest
    wander(player, bot, [&] {
        std::vector<Player*> enemies;
        for (auto* other : MemberManager::getPlayers({.is_alive = true}))
            if (MemberManager::isFighting(*other) && MemberManager::getPlayerTeam(*other) != MemberManager::getPlayerTeam(player)) enemies.push_back(other);
        return enemies.empty() ? between(0, (int)gMap->nodes().size() - 1) : placeNear(location(*anyOf(enemies)), 6);
    });
}

void playBombPlant(Player& player, Bot& bot) {
    bool  attacker = MemberManager::getPlayerTeam(player) == TeamEnum::Attacker;
    bool  planted  = gPhase == BombPlantPhaseEnum::C4Planted;
    auto* c4       = C4Manager::entity();

    if (c4 && attacker != planted && isClosest(player, location(*c4))) { // to be picked up or defused
        Vec3 place = location(*c4);
        if (math::distance(location(player), place) > (planted ? AT_C4 : PICK_UP)) {
            if (isUsingItem(player)) simulated::release(player);
            if (auto node = gMap->nearest(place); node && goTo(player, bot, *node) && !isUsingItem(player)) simulated::walkTo(player, place);
            return;
        }
        if (planted) return holdC4Item(player, bot);
        bot.walk.pause(player);
        return simulated::attack(player, *c4);
    }
    if (gBombSites.empty()) return playDeathmatch(player, bot);
    if (!gSite) gSite = anyOf(gBombSites);
    if (attacker && !planted && carriesC4(player)) {
        if (goTo(player, bot, *gSite)) holdC4Item(player, bot);
        return;
    }
    Vec3 middle = planted && c4 ? location(*c4) : gMap->nodes()[attacker ? *gSite : anyOf(gBombSites)].pos;
    wander(player, bot, [&] { return placeNear(middle, AROUND_SITE); });
}

void lookAround(Player& player, Bot& bot) {
    Vec3 const eyes = math::v3(0, 1.5, 0);
    if (auto place = bot.fight.suspect()) return simulated::lookAt(player, math::add(*place, eyes));
    if (auto place = bot.walk.ahead(*gMap)) return simulated::lookAt(player, math::add(*place, eyes));
    if (now() < bot.looksAt) return;
    bot.looksAt = now() + between(30, 80);
    simulated::lookAt(player, math::add(gMap->nodes()[placeNear(location(player), 12)].pos, eyes));
}

void play(Player& player, Bot& bot) {
    // Not somebody who is about to finish planting or defusing.
    bool busy = isUsingItem(player) && selectedSlot(player) == C4_SLOT;
    if (!busy && bot.fight.update(player)) {
        auto place = bot.fight.tooFar(player);
        auto node  = place ? gMap->nearest(*place) : std::nullopt;
        if (node) goTo(player, bot, *node);
        else bot.walk.pause(player); // the spread is smaller for who stands
        return;
    }
    if (gameroom().gameMode() == GameModeEnum::Deathmatch) playDeathmatch(player, bot);
    else playBombPlant(player, bot);
    if (isUsingItem(player)) return;
    lookAround(player, bot);
    if (selectedSlot(player) != C4_SLOT || bot.walk.isOnTheWay()) bot.fight.prepare(player);
}

void update() {
    if (!gActive) return;
    if (!PhaseManager::matchRunning() || BotManager::list().empty()) {
        if (gMap) forgetMap();
        return;
    }
    std::string phase{PhaseManager::getPhase().phaseId()};
    if (phase != gPhase) {
        bool goesOn = phase == BombPlantPhaseEnum::C4Planted || phase == DeathmatchPhaseEnum::Action; // with what they have bought
        if (!goesOn) forgetRound();
        for (auto& [id, bot] : gBots) { // everybody goes to the C4 at once
            if (auto* player = findPlayer(id)) bot.walk.forget(*player);
            bot.waitsTo = 0;
            bot.plan.reset();
        }
        gPhase = phase;
    }
    learnMap();

    bool fighting = phase == BombPlantPhaseEnum::Action || phase == BombPlantPhaseEnum::C4Planted || phase == DeathmatchPhaseEnum::Action;
    for (auto* player : allPlayers()) {
        if (!BotManager::isBot(*player)) continue;
        PlayerId id  = idOf(*player);
        auto&    bot = gBots[id];
        if (!MemberManager::isFighting(*player)) {
            letGo(id, bot);
            continue;
        }
        buy(*player, bot);
        if (fighting && !PhaseManager::isPhaseTransitioning() && !gMap->nodes().empty()) play(*player, bot);
    }
}
} // namespace

void init() {
    gActive = false;
    gSubs.add(events::tick(), update);
    gSubs.add(events::actorHurt(), [](Actor& victim, Actor* attacker, float) {
        auto* player = asPlayer(&victim);
        if (!player || !attacker || attacker == &victim) return;
        if (auto it = gBots.find(idOf(*player)); it != gBots.end()) it->second.fight.hurtFrom(location(*attacker));
    });
    gSubs.add(events::playerLeave(), [](Player& player) { gBots.erase(idOf(player)); });
}

void shutdown() {
    setActive(false);
    gSubs.clear();
}

void setActive(bool active) {
    if (gActive && !active) forgetMap();
    gActive = active;
}

bool isActive() { return gActive; }

} // namespace xbf::game::BotBrain
