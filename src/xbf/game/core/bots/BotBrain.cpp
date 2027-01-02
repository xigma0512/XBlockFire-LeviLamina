#include "xbf/game/core/bots/BotBrain.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/bots/BotFight.h"
#include "xbf/game/core/bots/BotGrenades.h"
#include "xbf/game/core/bots/BotMoves.h"
#include "xbf/game/core/bots/BotShopping.h"
#include "xbf/game/core/bots/BotTeam.h"
#include "xbf/game/core/bots/BotThrow.h"
#include "xbf/game/core/bots/BotWalk.h"
#include "xbf/game/core/bots/NavGraph.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchShopRules.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/core/phase/deathmatch/DeathmatchPhaseEnum.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/world/MapRegister.h"

#include "ll/api/io/Logger.h"
#include "mc/world/actor/player/Player.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <ranges>
#include <set>
#include <vector>

namespace xbf::game::BotBrain {

namespace {
constexpr int    C4_SLOT        = 3; // the C4 or the defuser
constexpr double EXPLORE_MS     = 2; // of each tick, until the map is known
constexpr int    MAP_MARGIN     = 100; // blocks around the spawn points
constexpr int    MAP_WAIT       = 200; // ticks of the first fight: some corner of a map may never be loaded
constexpr double AT_C4          = 1.2; // near enough to defuse it
constexpr double STILL_AT_C4    = 2.5; // pushed away while it defuses: it need not begin again
constexpr double PICK_UP        = 2.5; // also from a crate it cannot climb
constexpr double AROUND_SITE    = 10; // attackers, before and after they have planted
constexpr double AROUND_POST    = 18; // defenders
constexpr double AROUND_DEFUSER = 8;
constexpr int    WAIT_MIN = 60, WAIT_MAX = 200; // ticks at one place
constexpr int    LEAVE_WITHIN   = 30;           // ticks: not all of them at once
constexpr double APART          = 3;            // blocks between the places of teammates
constexpr double TOO_CLOSE      = 0.9;          // to walk on
constexpr int    REPLAN         = 20;           // ticks, at least, from one way to another
constexpr int    FINISHES       = 30;           // ticks left to plant or defuse: too late to defend itself
constexpr int    LET_GO         = 30;           // ticks for a person to go on defusing
constexpr double CLEARLY_NEARER = 6;            // to take over the way to the C4
constexpr int    TRIES_C4       = 40;           // ticks beside it without getting near enough
constexpr int    SKIPS_C4       = 100;          // then it is the turn of somebody else
constexpr double STEPS_ASIDE    = 4;
constexpr double HEARS_SHOTS    = 30;
constexpr double CHECKS_NOISE   = 0.5;          // how often it goes there
constexpr int    NEXT_CHECK     = 400;
constexpr double SITE_REACH     = 35;           // blocks: a fight this near to a bomb site is about it
constexpr double SITE_SIZE      = 25;           // two nodes further apart belong to different sites
constexpr double FIGHT_SIZE     = 15;           // who is this near to a fight takes part in it
constexpr double ATTACKERS_HELP = 40;
constexpr double HELPS_AT       = 6;            // how near to the teammate it goes
constexpr int    REMEMBERS_HELP = 200;          // ticks: counted as somebody who comes
constexpr int    NEWS           = 40;           // ticks: the enemy a teammate has seen may still be there
constexpr double LEAVES_FIRE    = 11; // from one end of a fire past the other
constexpr double HEARS_DEFUSING = 50;
constexpr double RUSHES_FROM    = 12;           // blocks: nearer it goes into the smoke, further away it stands and shoots
constexpr int    STOPS_DEFUSING = 15;           // ticks after it has heard it, up to twice as long
constexpr int    DETOURS        = 100;          // ticks
constexpr int    HURRIES        = 300;          // ticks left: who plants or defuses does not stop to throw or hide
constexpr double ELBOW_ROOM     = 1.2;          // blocks to a teammate, in a fight
constexpr double RELOADS_FROM   = 8;            // blocks to the enemy: nearer it rather takes the pistol
constexpr int    HIDES          = 120;          // ticks at most
constexpr double WEAK           = 0.35;         // of its health
constexpr double FLEES          = 0.5;          // how often it hides then, once in a life

std::uint64_t now() { return scheduler().currentTick(); }
int           between(int from, int to) { return from + (int)(math::random() * (to - from + 1)); }

struct Bot {
    BotWalk            walk;
    BotFight           fight;
    BotMoves           moves; // in a fight
    bool               strays   = false; // they have led it off its way
    std::uint64_t      hidesTo = 0, nextHide = 0;
    bool               fled     = false;
    BotThrow           throwing;
    BotGrenades::Plan  thrown; // or about to be
    std::uint64_t      nextThrow = 0;
    bool               bought    = false; // in this round or life
    std::uint64_t      buysAt    = 0;
    std::uint64_t      waitsTo   = 0; // rests at the place it has gone round to
    std::uint64_t      retriesAt = 0; // after it has found no way
    std::uint64_t      replansAt = 0;
    std::uint64_t      detoursAt = 0; // looks for a way round a fire
    std::uint64_t      looksAt   = 0; // when it turns to something else
    std::uint64_t      yieldsTo = 0, nextYield = 0; // lets a teammate go ahead
    std::uint64_t      asideTo   = 0; // in a fight
    std::uint64_t      nextCheck = 0;
    std::uint64_t      skipsC4   = 0;
    int                triesC4   = 0;
    std::optional<int> plan; // the node it is going to, to notice another plan
    std::optional<int> post; // the bomb site it defends in this round
    std::optional<int> noise; // where it goes to have a look, or to help
    std::optional<Vec3> helpsAt; // a fight of teammates
    std::uint64_t      helpsTo = 0, nextHelp = 0;
    int                reaction = between(20, 60); // ticks, to what happens to teammates
};

bool gActive = false;
Subs gSubs;

template <class T>
T const& anyOf(std::vector<T> const& list) { return list[between(0, (int)list.size() - 1)]; }

bool isTooClose(Player& player, Player& other) {
    Vec3 way = math::sub(location(other), location(player));
    return std::hypot(way.x, way.z) < TOO_CLOSE && std::abs(way.y) < 1.5;
}

bool carriesC4(Player& player) { return typeOf(getSlot(player, C4_SLOT)) == ItemIds::C4; }

// The bots of one room: what they know and do there. Each room learns its own map.
struct Brain {
explicit Brain(RoomId id) : mRoom(id) {}

RoomId                  mRoom;
std::map<PlayerId, Bot> mBots;
std::optional<NavGraph> mMap;
bool                    mExplored = false;
std::vector<int>        mBombSites; // nodes
std::vector<int>        mFires;     // burning nodes and those next to them, sorted
std::optional<int>      mSite;      // where the attackers go in this round
std::string             mPhase;
bool                    mDecided = false; // the round: the C4 does not matter any more, they only fight
std::uint64_t           mMapWait = 0; // until this tick for the rest of the map; 0: nobody has fought yet
std::optional<PlayerId> mRunner;    // the one bot that goes to pick up or defuse the C4
std::uint64_t           mSearched = 0; // tick of the last search for a way: one per tick, they cost the most
std::uint64_t           mHid      = 0; // and of the last one for a place to hide

struct {
    std::optional<PlayerId> id;
    std::uint64_t           until = 0;
} mPerson; // who has just defused, and may go on

std::uint64_t mDefusedSince = 0, mDefusedLast = 0; // ticks, of the noise that somebody defuses

Room& room() const { return Rooms::get(mRoom); }

bool isPhase(char const* phase) { return !mDecided && mPhase == phase; }

void letGo(PlayerId id, Bot& bot) {
    if (auto* player = findPlayer(id)) {
        bot.walk.forget(*player);
        bot.throwing.stop(*player);
        bot.moves.stop(*player);
        bot.fight.stop(*player);
        if (isUsingItem(*player)) simulated::release(*player);
    }
    bot = {};
}

void forgetRound() {
    for (auto& [id, bot] : mBots) letGo(id, bot);
    mSite.reset();
    mRunner.reset();
    mPerson       = {};
    mDecided      = false;
    mDefusedSince = mDefusedLast = 0;
    BotTeam::clear(mRoom);
    BotGrenades::clear(mRoom);
}

void forgetMap() {
    forgetRound();
    mBots.clear();
    mMap.reset();
    mBombSites.clear();
    mFires.clear();
    mExplored = false;
    mMapWait  = 0;
    mPhase.clear();
}

// ---- the map ----

void learnMap() {
    auto const& positions = MapRegister::getMap(room().gameMapId()).positions;
    if (!mMap) {
        std::vector<Position> starts;
        for (auto const* list : {&positions.spawns.Attacker, &positions.spawns.Defender, &positions.dm_spawns.Attacker, &positions.dm_spawns.Defender})
            starts.insert(starts.end(), list->begin(), list->end());
        auto [west, east]   = std::ranges::minmax(starts, {}, &Position::x);
        auto [north, south] = std::ranges::minmax(starts, {}, &Position::z);
        mMap.emplace(NavGraph::Area{
            0, (int)west.x - MAP_MARGIN, (int)north.z - MAP_MARGIN, (int)east.x + MAP_MARGIN, (int)south.z + MAP_MARGIN
        });
        for (auto const& start : starts) mMap->addStart(start.toVec3());
    }
    if (mExplored) return;
    int known = (int)mMap->nodes().size();
    mExplored = mMap->explore(EXPLORE_MS);
    // At once: some corner of a map may never be loaded.
    for (int i = known; i < (int)mMap->nodes().size(); ++i)
        if (mMap->nodes()[i].bombSite) mBombSites.push_back(i);
    if (!mExplored) return;
    logger().info("Bots: the map has {} places to walk, {} of them on a bomb site", mMap->nodes().size(), mBombSites.size());
}

// Now and then.
void findFires() {
    constexpr int INTERVAL = 5;
    if (now() % INTERVAL != 0) return;
    mFires.clear();
    for (auto const& place : AreaEffectSystem::burningPlaces(0, room().id()))
        if (auto node = mMap->nearest(place)) {
            mFires.push_back(*node);
            for (auto const& edge : mMap->nodes()[*node].edges) mFires.push_back(edge.to); // it hurts a little beside it too
        }
    std::ranges::sort(mFires);
    auto twice = std::ranges::unique(mFires);
    mFires.erase(twice.begin(), twice.end());
}

bool isBurning(int node) { return std::ranges::binary_search(mFires, node); }
bool isInFire(Player& player) {
    auto node = mFires.empty() ? std::nullopt : mMap->nearest(location(player));
    return node && isBurning(*node);
}

// The bomb site that a fight at this place is about.
std::optional<int> siteOf(Vec3 const& place) {
    std::optional<int> best;
    double             bestDistance = SITE_REACH;
    for (int node : mBombSites) {
        double distance = math::distance(mMap->nodes()[node].pos, place);
        if (distance > bestDistance) continue;
        best         = node;
        bestDistance = distance;
    }
    return best;
}

bool isSameSite(int a, int b) { return math::distance(mMap->nodes()[a].pos, mMap->nodes()[b].pos) < SITE_SIZE; }

// The nodes of each bomb site.
std::vector<std::vector<int>> sites() {
    std::vector<std::vector<int>> sites;
    for (int node : mBombSites) {
        auto site = std::ranges::find_if(sites, [&](auto const& nodes) { return isSameSite(nodes[0], node); });
        if (site == sites.end()) site = sites.insert(site, std::vector<int>{});
        site->push_back(node);
    }
    return sites;
}

// Somewhere on a bomb site that the fewest of the other bots defend. People do not count.
int choosePost() {
    auto all       = sites();
    auto defenders = [this](std::vector<int> const& site) {
        return std::ranges::count_if(mBots, [&](auto const& entry) {
            auto const& post = entry.second.post;
            return post && std::ranges::contains(site, *post);
        });
    };
    auto fewest = std::ranges::min(all | std::views::transform(defenders));
    std::erase_if(all, [&](auto const& site) { return defenders(site) != fewest; });
    return anyOf(anyOf(all));
}

// Some place within `radius` of this one, on about the same height. One that `fits`, if that is easy to find.
int placeNear(Vec3 const& middle, double radius, auto&& fits) {
    constexpr int    TRIES = 8;
    std::vector<int> places;
    for (int i = 0; i < (int)mMap->nodes().size(); ++i) {
        Vec3 const& pos = mMap->nodes()[i].pos;
        if (math::distance(pos, middle) <= radius && std::abs(pos.y - middle.y) < 4) places.push_back(i);
    }
    if (places.empty()) return mMap->nearest(middle).value_or(0);
    int place = anyOf(places);
    for (int i = 1; i < TRIES && !fits(mMap->nodes()[place].pos); ++i) place = anyOf(places);
    return place;
}

// ---- teammates ----

std::vector<Player*> teammates(Player& player) {
    auto players = room().players({.team = MemberManager::getPlayerTeam(player), .is_alive = true});
    std::erase_if(players, [&](Player* other) { return other == &player || !MemberManager::isFighting(*other); });
    return players;
}

// A teammate stands there or is on the way there.
bool isTaken(std::vector<Player*> const& others, Vec3 const& place) {
    return std::ranges::any_of(others, [&](Player* other) {
        auto it   = mBots.find(idOf(*other));
        auto plan = it != mBots.end() ? it->second.plan : std::nullopt;
        return math::distance(plan ? mMap->nodes()[*plan].pos : location(*other), place) < APART;
    });
}

int freePlaceNear(Player& player, Vec3 const& middle, double radius) {
    auto others = teammates(player);
    return placeNear(middle, radius, [&](Vec3 const& place) { return !isTaken(others, place); });
}

// Two bots walk in the same place: one of them waits a moment.
bool yields(Player& player, Bot& bot) {
    if (now() < bot.yieldsTo) return true;
    PlayerId id = idOf(player);
    if (now() < bot.nextYield || id == mRunner) return false;
    for (auto* other : teammates(player)) {
        auto it = mBots.find(idOf(*other));
        if (it == mBots.end() || !it->second.walk.isOnTheWay() || now() < it->second.yieldsTo) continue;
        if ((it->first > id && it->first != mRunner) || !isTooClose(player, *other)) continue;
        bot.yieldsTo  = now() + between(8, 14);
        bot.nextYield = bot.yieldsTo + 30;
        return true;
    }
    return false;
}

// Two bots stand at the same place: one of them goes on.
bool isInTheWay(Player& player) {
    PlayerId id = idOf(player);
    return std::ranges::any_of(teammates(player), [&](Player* other) {
        auto it = mBots.find(idOf(*other));
        return it != mBots.end() && it->first < id && !it->second.walk.isWalking() && isTooClose(player, *other);
    });
}

// ---- buying ----

void buy(Player& player, Bot& bot) {
    bool deathmatch = room().gameMode() == GameModeEnum::Deathmatch;
    bool open       = deathmatch ? !DeathmatchShopRules::closedReason(player) : BombPlantShopRules::canBuy(player);
    if (bot.bought || !open) return;
    if (bot.buysAt == 0) bot.buysAt = now() + between(10, 60);
    if (now() < bot.buysAt) return;
    bot.bought = true;

    if (deathmatch) BotShopping::chooseGun(player);
    else BotShopping::buyForRound(player);
}

// ---- what to do next ----

// To plant, pick up or defuse the C4.
bool hasJob(Player& player) { return !mDecided && (idOf(player) == mRunner || carriesC4(player)); }

// Holds the use button with the C4 or the defuser. The game keeps the time. False: it has to look after itself first.
bool holdC4Item(Player& player, Bot& bot) {
    bot.walk.forget(player);
    if (bot.fight.isAlarmed()) return false;
    if (selectedSlot(player) != C4_SLOT) simulated::selectSlot(player, C4_SLOT);
    else if (!isUsingItem(player)) simulated::use(player);
    return true;
}

// Finds the way there, rather past places where no teammate goes. False: not yet, or there is none.
bool findWay(Player& player, Bot& bot, int node) {
    if (mSearched == now()) return false;
    mSearched = now();
    NavGraph::Crowd crowd;
    for (auto* other : teammates(player))
        if (auto it = mBots.find(idOf(*other)); it != mBots.end()) it->second.walk.addTo(crowd, *mMap);
    if (!mFires.empty()) crowd.resize(mMap->nodes().size());
    for (int node : mFires) crowd[node] = 200;
    bot.replansAt = now() + REPLAN;
    if (bot.walk.start(player, *mMap, node, crowd)) {
        bot.plan   = node;
        bot.strays = false;
        return true;
    }
    bot.plan.reset();
    bot.retriesAt = now() + 20;
    return false;
}

// One more step. Not into a fire: it looks for a way round, or waits.
void walkOn(Player& player, Bot& bot) {
    if (bot.strays && bot.walk.isOnTheWay()) {
        if (mSearched == now()) return;
        bot.strays = false;
        if (bot.plan) findWay(player, bot, *bot.plan);
        else bot.walk.forget(player);
    }
    if (!mFires.empty() && bot.walk.isAbout(mFires) && !isInFire(player)) {
        if (bot.plan && now() >= bot.detoursAt && mSearched != now()) {
            bot.detoursAt = now() + DETOURS; // without another way it searches the whole map
            findWay(player, bot, *bot.plan);
        }
        if (bot.walk.isAbout(mFires)) return bot.walk.pause(player);
    }
    bot.walk.update(player, *mMap);
}

// Goes to this node, unless it is already on the way there. True: it is there.
bool goTo(Player& player, Bot& bot, int node) {
    if (math::distance(location(player), mMap->nodes()[node].pos) < 0.45) return true;
    bool other = bot.plan != node && now() >= bot.replansAt;
    if ((other || !bot.walk.isOnTheWay()) && now() >= bot.retriesAt) findWay(player, bot, node);
    walkOn(player, bot);
    return false;
}

// Goes round to places that `next` chooses and stays a while at each of them.
void wander(Player& player, Bot& bot, auto&& next) {
    if (bot.walk.isOnTheWay()) return walkOn(player, bot);
    if (bot.plan) {
        bot.plan.reset();
        bot.waitsTo = now() + between(WAIT_MIN, WAIT_MAX);
    }
    if (now() < bot.retriesAt || (now() < bot.waitsTo && !bot.noise && !isInTheWay(player))) return;
    if (mSearched == now()) return;
    findWay(player, bot, bot.noise ? *bot.noise : next());
    bot.noise.reset();
}

// Out of the flames it stands in. False: it does not burn.
bool leavesFire(Player& player, Bot& bot) {
    if (!isInFire(player)) return false;
    if (bot.walk.isOnTheWay() && now() < bot.asideTo) {
        bot.walk.update(player, *mMap);
        return true;
    }
    if (now() < bot.retriesAt) return false;
    // The next place that does not burn, by the ways that lead there.
    Vec3             place = location(player);
    std::vector<int> found{*mMap->nearest(place)};
    std::size_t      next = 0;
    while (next < found.size() && isBurning(found[next])) {
        for (auto const& edge : mMap->nodes()[found[next]].edges)
            if (!std::ranges::contains(found, edge.to) && math::distance(mMap->nodes()[edge.to].pos, place) < LEAVES_FIRE) found.push_back(edge.to);
        ++next;
    }
    if (next == found.size() || !findWay(player, bot, found[next])) return false;
    bot.plan.reset(); // does not rest there
    bot.asideTo = now() + 40;
    bot.walk.update(player, *mMap);
    return true;
}

// ---- the fights of teammates ----

// Teammates who fight there or are on the way to help there.
int helpersAt(std::vector<Player*> const& others, Vec3 const& place) {
    return (int)std::ranges::count_if(others, [&](Player* other) {
        auto it    = mBots.find(idOf(*other));
        bool comes = it != mBots.end() && it->second.helpsAt && now() < it->second.helpsTo && math::distance(*it->second.helpsAt, place) < FIGHT_SIZE;
        return comes || math::distance(location(*other), place) < FIGHT_SIZE;
    });
}

// Somebody else stays at this bomb site.
bool isGuarded(std::vector<Player*> const& others, int site) {
    return std::ranges::any_of(others, [&](Player* other) {
        auto it = mBots.find(idOf(*other));
        if (it != mBots.end()) {
            Bot const& bot  = it->second;
            bool       away = bot.helpsAt && now() < bot.helpsTo && !siteOf(*bot.helpsAt); // between the sites
            return !away && bot.post && isSameSite(*bot.post, site);
        }
        return math::distance(location(*other), mMap->nodes()[site].pos) < AROUND_POST;
    });
}

// Until the C4 is planted; then everybody goes there anyway. Not more of them than are needed, and one defender stays at
// a bomb site unless the others are outnumbered.
void helpTeammates(Player& player, Bot& bot) {
    PlayerId id   = idOf(player);
    auto     team = MemberManager::getPlayerTeam(player);
    if (!isPhase(BombPlantPhaseEnum::Action) || now() < bot.nextHelp || BotTeam::contacts(mRoom, team).empty()) return;
    bot.nextHelp = now() + between(8, 12);
    if (id == mRunner || carriesC4(player)) return;

    bool                 attacker = team == TeamEnum::Attacker;
    auto                 others   = teammates(player);
    std::optional<Vec3>  best;
    std::optional<int>   bestSite;
    double               bestDistance = 0;
    for (auto const& contact : BotTeam::contacts(mRoom, team)) {
        double distance = math::distance(location(player), contact.at);
        if (contact.teammate == id || now() < contact.since + bot.reaction) continue;
        bool comes = bot.helpsAt && now() < bot.helpsTo && math::distance(*bot.helpsAt, contact.at) < FIGHT_SIZE;
        bool goes  = comes && (bot.noise || (bot.plan && math::distance(mMap->nodes()[*bot.plan].pos, *bot.helpsAt) < FIGHT_SIZE));
        if (goes && distance >= HELPS_AT + 2) return; // still on the way there
        if (distance < HELPS_AT + 2 || (best && distance >= bestDistance)) continue;
        auto site    = attacker ? std::nullopt : siteOf(contact.at);
        int  helpers = helpersAt(others, contact.at), enemies = BotTeam::enemiesNear(mRoom, team, contact.at, FIGHT_SIZE);
        bool isAtPost = site && bot.post && isSameSite(*site, *bot.post);
        if (!isAtPost) {
            if (helpers > enemies || (!site && distance > ATTACKERS_HELP)) continue;
            if (!attacker && bot.post && helpers == enemies && !isGuarded(others, *bot.post)) continue;
        }
        best         = contact.at;
        bestSite     = site;
        bestDistance = distance;
    }
    if (!best) return;
    if (bestSite) bot.post = bestSite; // it stays there after it
    bot.noise    = freePlaceNear(player, *best, HELPS_AT);
    bot.helpsAt  = best;
    bot.helpsTo  = now() + REMEMBERS_HELP;
    bot.nextHelp = now() + between(80, 160);
    bot.walk.forget(player);
    bot.plan.reset();
}

// ---- grenades ----

std::vector<BotGrenades::Place> placesToThrow(Player& player, Bot& bot) {
    using Why = BotGrenades::Place::Why;
    std::vector<BotGrenades::Place> places;
    auto                            team     = MemberManager::getPlayerTeam(player);
    bool                            attacker = team == TeamEnum::Attacker;
    auto*                           c4       = isPhase(BombPlantPhaseEnum::C4Planted) ? room().c4().entity() : nullptr;
    if (c4) {
        bool isDefused = room().c4().getHandler().work().has_value();
        if (attacker && isDefused) places.push_back({Why::Defuser, location(*c4)});
        if (!attacker && !isDefused && idOf(player) == mRunner) places.push_back({Why::Cover, location(*c4)});
    }
    if (auto lost = bot.fight.lost()) places.push_back({Why::Enemy, *lost});
    for (auto const& contact : BotTeam::contacts(mRoom, team))
        if (contact.teammate != idOf(player) && now() <= contact.last + NEWS) places.push_back({Why::Enemy, contact.enemyAt});
    bool enters = attacker && isPhase(BombPlantPhaseEnum::Action) && mSite && bot.walk.isOnTheWay();
    if (enters && math::distance(location(player), mMap->nodes()[*mSite].pos) > AROUND_SITE) places.push_back({Why::Entry, mMap->nodes()[*mSite].pos});
    return places;
}

// True: it stands there and throws. One bot at a time finds out how, that costs some rays.
bool throwsGrenade(Player& player, Bot& bot) {
    if (!bot.throwing.isBusy()) {
        auto work = room().c4().getHandler().work();
        if (now() < bot.nextThrow || (work && work->player == idOf(player))) return false;
        if (hasJob(player) && room().phases().getPhase().currentTick() < HURRIES) return false;
        if (std::ranges::any_of(mBots, [](auto const& entry) { return entry.second.throwing.isBusy(); })) return false;
        bot.nextThrow = now() + between(8, 16);
        auto plan     = BotGrenades::choose(player, placesToThrow(player, bot));
        if (!plan) return false;
        bot.fight.stop(player); // the trigger
        bot.thrown = *plan;
        bot.throwing.start(player, plan->productId, plan->target, plan->within);
    } else if (!bot.throwing.isLettingGo() && !BotGrenades::isSafe(player, bot.thrown)) {
        bot.throwing.stop(player);
    }
    bot.walk.pause(player);
    bool aimed = !bot.throwing.isLettingGo();
    bot.throwing.update(player);
    if (aimed && bot.throwing.isLettingGo()) BotGrenades::thrown(player, bot.thrown);
    if (bot.throwing.isBusy()) return true;
    bot.nextThrow = now() + between(60, 140);
    return true;
}

// ---- the C4 on the ground ----

// Goes on defusing or comes back to it; nobody takes it away.
bool isPersonAt(Actor& c4) {
    auto* person = mPerson.id && now() < mPerson.until ? findPlayer(*mPerson.id) : nullptr;
    return person && MemberManager::isFighting(*person) && math::distance(location(*person), location(c4)) < 3;
}

// The nearest bot that has nothing more urgent to do. The others cover it, and all of them cover a person.
void findRunner() {
    auto* c4 = room().c4().entity();
    if (!c4) return mRunner.reset();
    if (auto work = room().c4().getHandler().work()) {
        if (mBots.contains(work->player)) {
            mRunner = work->player;
        } else {
            mRunner.reset();
            mPerson = {work->player, now() + LET_GO};
        }
        return;
    }
    if (isPersonAt(*c4)) return mRunner.reset();

    auto                    team = isPhase(BombPlantPhaseEnum::C4Planted) ? TeamEnum::Defender : TeamEnum::Attacker;
    std::optional<PlayerId> best;
    double                  bestDistance = 0;
    for (auto const& [id, bot] : mBots) {
        auto* player = findPlayer(id);
        if (!player || !MemberManager::isFighting(*player) || MemberManager::getPlayerTeam(*player) != team) continue;
        if (bot.fight.hasEnemy() || now() < bot.retriesAt || now() < bot.skipsC4) continue;
        double distance = math::distance(location(*player), location(*c4));
        if (id == mRunner) distance -= CLEARLY_NEARER;
        if (best && distance >= bestDistance) continue;
        best         = id;
        bestDistance = distance;
    }
    mRunner = best;
}

void chooseRunner() {
    auto before = mRunner;
    findRunner();
    if (!before || before == mRunner) return;
    auto it = mBots.find(*before);
    if (it == mBots.end()) return;
    Bot& bot = it->second; // does not go on to the C4 to rest there
    if (auto* player = findPlayer(*before)) bot.walk.forget(*player);
    bot.plan.reset();
    bot.waitsTo = 0;
    bot.triesC4 = 0;
}

std::vector<Player*> enemiesOf(Player& player) {
    auto players = room().players({.is_alive = true});
    std::erase_if(players, [&](Player* other) {
        return !MemberManager::isFighting(*other) || MemberManager::getPlayerTeam(*other) == MemberManager::getPlayerTeam(player);
    });
    return players;
}

// Somebody defuses, perhaps behind smoke: everybody hears it, and the attackers know where the C4 lies.
void listenToC4() {
    if (!isPhase(BombPlantPhaseEnum::C4Planted) || !room().c4().getHandler().work()) return;
    if (now() > mDefusedLast + LET_GO) mDefusedSince = now(); // who lets go for a moment does not surprise them again
    mDefusedLast = now();
}

// True: it shoots at the C4 or goes there.
bool stopsDefuser(Player& player, Bot& bot) {
    constexpr int GOES_ON = 5; // ticks after the noise has ended
    auto* c4 = isPhase(BombPlantPhaseEnum::C4Planted) ? room().c4().entity() : nullptr;
    if (!c4 || mDefusedLast == 0 || now() > mDefusedLast + GOES_ON || MemberManager::getPlayerTeam(player) != TeamEnum::Attacker) return false;
    if (bot.fight.isAlarmed()) return false; // looks who has hit it first
    Vec3 place = location(*c4);
    if (math::distance(location(player), place) > HEARS_DEFUSING || now() < mDefusedSince + STOPS_DEFUSING + bot.reaction % STOPS_DEFUSING) return false;
    constexpr double BESIDE   = 1.5; // blocks: there it sees them also in smoke, on the other side of the C4 too
    double           distance = math::distance(location(player), place);
    bool             shoots   = bot.fight.shootBlindly(player, place);
    if (shoots && (distance > RUSHES_FROM || distance < BESIDE + 0.5)) {
        bot.walk.pause(player);
        return true;
    }
    if (!mMap->nearest(place)) return shoots; // nobody gets there
    bool goes = bot.walk.isOnTheWay() && bot.plan && math::distance(mMap->nodes()[*bot.plan].pos, place) <= BESIDE;
    if (!goes && now() >= bot.retriesAt && mSearched != now()) findWay(player, bot, freePlaceNear(player, place, BESIDE));
    walkOn(player, bot);
    if (shoots) return true;
    simulated::lookAt(player, math::add(place, math::v3(0, 1, 0)));
    bot.fight.prepare(player);
    return true;
}

void playDeathmatch(Player& player, Bot& bot) {
    if (!bot.walk.isOnTheWay()) bot.waitsTo = std::min(bot.waitsTo, now() + 20); // no rest
    wander(player, bot, [&] {
        auto enemies = enemiesOf(player);
        return enemies.empty() ? between(0, (int)mMap->nodes().size() - 1) : freePlaceNear(player, location(*anyOf(enemies)), 6);
    });
}

// The round is decided: to the nearest enemy, there are only a few seconds left.
void playDecided(Player& player, Bot& bot) {
    auto enemies = enemiesOf(player);
    if (enemies.empty()) return bot.walk.pause(player);
    if (!bot.walk.isOnTheWay()) bot.waitsTo = std::min(bot.waitsTo, now() + 20);
    wander(player, bot, [&] {
        auto* nearest = *std::ranges::min_element(enemies, {}, [&](Player* enemy) { return math::distance(location(*enemy), location(player)); });
        return freePlaceNear(player, location(*nearest), 3); // further away there may be a wall in between
    });
}

// True: it holds the C4 or the defuser, or is about to.
bool playBombPlant(Player& player, Bot& bot) {
    bool  attacker = MemberManager::getPlayerTeam(player) == TeamEnum::Attacker;
    bool  planted  = isPhase(BombPlantPhaseEnum::C4Planted);
    auto* c4       = room().c4().entity();

    if (c4 && attacker != planted && idOf(player) == mRunner) { // to be picked up or defused
        Vec3 place   = location(*c4);
        auto work    = room().c4().getHandler().work();
        bool defuses = work && work->player == idOf(player);
        if (math::distance(location(player), place) > (defuses ? STILL_AT_C4 : planted ? AT_C4 : PICK_UP)) {
            auto node = mMap->nearest(place);
            if (node && goTo(player, bot, *node)) simulated::walkTo(player, place);
            bool isThere = node && math::distance(location(player), mMap->nodes()[*node].pos) < 1.5;
            if (isThere) ++bot.triesC4;
            if ((!node && mExplored) || now() < bot.retriesAt || bot.triesC4 > TRIES_C4) {
                bot.skipsC4 = now() + SKIPS_C4;
                bot.triesC4 = 0;
            }
            return false;
        }
        if (planted) return holdC4Item(player, bot);
        bot.walk.pause(player);
        simulated::attack(player, *c4);
        return false;
    }
    if (planted && c4) {
        if (mExplored || mMap->nearest(location(*c4))) wander(player, bot, [&] { return freePlaceNear(player, location(*c4), attacker ? AROUND_SITE : AROUND_DEFUSER); });
        return false;
    }
    if (!mExplored) { // all of the bomb sites, to choose one
        if (mMapWait == 0) mMapWait = now() + MAP_WAIT;
        if (now() < mMapWait) return false;
    }
    if (mBombSites.empty()) {
        playDeathmatch(player, bot);
        return false;
    }
    if (!mSite) mSite = anyOf(anyOf(sites()));
    if (attacker && !planted && carriesC4(player)) return goTo(player, bot, *mSite) && holdC4Item(player, bot);

    if (!attacker && !bot.post) bot.post = choosePost();
    Vec3 site = mMap->nodes()[attacker ? *mSite : *bot.post].pos;
    wander(player, bot, [&] { return freePlaceNear(player, site, attacker ? AROUND_SITE : AROUND_POST); });
    return false;
}

void lookAround(Player& player, Bot& bot) {
    Vec3 const eyes = math::v3(0, 1.5, 0);
    if (auto flash = bot.throwing.flash()) {
        Vec3 away = math::sub(location(player), *flash);
        away.y    = 0;
        return simulated::lookAt(player, math::add(headLocation(player), math::scale(math::normalize(away), 10)));
    }
    if (auto place = bot.fight.suspect()) return simulated::lookAt(player, math::add(*place, eyes));
    if (auto place = bot.walk.ahead(*mMap)) return simulated::lookAt(player, math::add(*place, eyes));
    if (now() < bot.looksAt) return;
    bot.looksAt = now() + between(30, 80);
    // Around the planted C4 it looks away from it, to where somebody may come from.
    auto* c4   = isPhase(BombPlantPhaseEnum::C4Planted) ? room().c4().entity() : nullptr;
    int   node = placeNear(location(player), 12, [&](Vec3 const& place) {
        return !c4 || math::distance(place, location(*c4)) > math::distance(location(player), location(*c4)) + 3;
    });
    simulated::lookAt(player, math::add(mMap->nodes()[node].pos, eyes));
}

// ---- fights ----

// Behind something, to reload or because it is badly hurt. `seen`: an enemy is in sight. False: it does not hide.
bool hides(Player& player, Bot& bot, bool seen, BotMoves::MayGo const& mayGo) {
    bool urgent = room().c4().getHandler().work() || (hasJob(player) && room().phases().getPhase().currentTick() < HURRIES);
    if (bot.moves.isHiding()) {
        bool isThere = bot.moves.goOnHiding(player, *mMap);
        if (!urgent && (!isThere || (!seen && (bot.fight.isEmpty(player) || now() < bot.hidesTo)))) return true;
        bot.moves.stop(player);
        return false;
    }
    if (!seen || urgent || now() < bot.nextHide || mHid == now()) return false;
    auto footing = bot.fight.footing(player);
    if (!footing) return false;
    bool isWeak  = !bot.fled && currentHealth(player) < WEAK * maxHealth(player);
    bool reloads = bot.fight.isEmpty(player) && math::distance(headLocation(player), footing->enemyEyes) > RELOADS_FROM;
    if (!isWeak && !reloads) return false;
    bot.fled |= isWeak;
    if (!reloads && math::random() > FLEES) return false;
    mHid         = now();
    bot.nextHide = now() + between(20, 40);
    if (!bot.moves.hide(player, footing->enemyEyes, HIDES, *mMap, mayGo)) return false;
    bot.walk.pause(player);
    bot.hidesTo = now() + (isWeak ? between(30, 60) : 0);
    bot.strays  = true;
    return true;
}

// With an enemy in sight: what its feet do.
void moveInFight(Player& player, Bot& bot, BotMoves::MayGo const& mayGo) {
    if (hides(player, bot, true, mayGo)) return;
    auto work = room().c4().getHandler().work();
    auto place = bot.fight.tooFar(player);
    if (!place && work && work->player == bot.fight.enemy()) { // does not shoot back, and there is no time
        bot.moves.stop(player);
        return bot.walk.pause(player);
    }
    if (auto node = place ? mMap->nearest(*place) : std::nullopt) {
        bot.moves.moveOn(player);
        goTo(player, bot, *node);
    } else if (bot.walk.isWalking() && now() < bot.asideTo) {
        bot.walk.update(player, *mMap);
    } else if (!bot.moves.isWalking() && isInTheWay(player) && findWay(player, bot, freePlaceNear(player, location(player), STEPS_ASIDE))) {
        bot.moves.stop(player);
        bot.plan.reset(); // does not rest there after the fight
        bot.asideTo = now() + 20;
        bot.walk.update(player, *mMap);
    } else {
        bot.walk.pause(player);
        if (auto footing = bot.fight.footing(player)) bot.moves.update(player, *footing, *mMap, mayGo);
        bot.strays |= bot.moves.isWalking();
    }
}

void play(Player& player, Bot& bot) {
    auto work     = room().c4().getHandler().work();
    bool finishes = !mDecided && work && work->player == idOf(player) && work->ticksLeft <= FINISHES;
    if (bot.throwing.isLettingGo()) {
        throwsGrenade(player, bot);
        return;
    }
    std::optional<std::vector<Player*>> others; // only when it looks for a place
    BotMoves::MayGo const mayGo = [&](int node) {
        if (!others) others = teammates(player);
        Vec3 const& place = mMap->nodes()[node].pos;
        return !isBurning(node) && std::ranges::none_of(*others, [&](Player* other) {
            auto isNear = [&](Vec3 const& there) { return math::distance(there, place) < ELBOW_ROOM; };
            auto it     = mBots.find(idOf(*other));
            return isNear(location(*other)) || (it != mBots.end() && std::ranges::any_of(it->second.moves.steps(), [&](int step) { return isNear(mMap->nodes()[step].pos); }));
        });
    };
    if (!finishes && bot.fight.update(player, bot.moves.wantsToCrouch() && !isInFire(player))) {
        if (auto* enemy = findPlayer(*bot.fight.enemy())) BotTeam::report(player, *enemy, bot.fight.lastSeen());
        bot.throwing.stop(player);
        if (isInFire(player)) bot.moves.stop(player);
        if (!leavesFire(player, bot)) moveInFight(player, bot, mayGo);
        return;
    }
    if (finishes) return;
    if (!isInFire(player) && hides(player, bot, false, mayGo)) {
        lookAround(player, bot);
        return bot.fight.prepare(player);
    }
    bot.moves.stop(player);
    bool holdsC4Item = false;
    if (leavesFire(player, bot)) {
        bot.throwing.stop(player);
    } else {
        if (throwsGrenade(player, bot)) return;
        helpTeammates(player, bot);
        if (bot.throwing.awaitsBlast() || (bot.walk.isOnTheWay() && (BotGrenades::isBlastNear(player) || yields(player, bot)))) bot.walk.pause(player);
        else if (room().gameMode() == GameModeEnum::Deathmatch) playDeathmatch(player, bot);
        else if (mDecided) playDecided(player, bot);
        else if (stopsDefuser(player, bot)) return;
        else holdsC4Item = playBombPlant(player, bot);
    }
    if (holdsC4Item) return;
    if (isUsingItem(player)) simulated::release(player); // somebody else defuses, or it was hit
    lookAround(player, bot);
    bot.fight.prepare(player);
}

// They know a shot of a teammate from one of an enemy.
void hearShot(Player& shooter) {
    if (!gActive || !mMap || mMap->nodes().empty() || !MemberManager::isFighting(shooter)) return;
    Vec3 place = location(shooter);
    for (auto& [id, bot] : mBots) {
        auto* player = findPlayer(id);
        if (!player || !MemberManager::isFighting(*player) || dimensionOf(*player) != dimensionOf(shooter)) continue;
        if (MemberManager::getPlayerTeam(*player) == MemberManager::getPlayerTeam(shooter)) continue;
        if (math::distance(location(*player), place) > HEARS_SHOTS) continue;
        bot.fight.hears(*player, place);
        // Who only rests may go and look; not away from the planted C4.
        if (!isPhase(BombPlantPhaseEnum::Action) || bot.plan || now() < bot.nextCheck) continue;
        bot.nextCheck = now() + NEXT_CHECK;
        if (math::random() < CHECKS_NOISE) bot.noise = mMap->nearest(place);
    }
}

// They leave the C4 and go for the enemies who are left.
void decide() {
    if (!gActive || !mMap || mDecided) return;
    mDecided = true;
    mRunner.reset();
    for (auto& [id, bot] : mBots) {
        if (auto* player = findPlayer(id)) bot.walk.forget(*player);
        bot.waitsTo = now() + between(0, 10);
        bot.plan.reset();
        bot.noise.reset();
    }
}

void update() {
    bool hasBots = std::ranges::any_of(allPlayers(), [this](Player* player) {
        return BotManager::isBot(*player) && MemberManager::roomOf(*player) == mRoom;
    });
    if (!room().phases().matchRunning() || BotManager::list().empty() || !hasBots) {
        if (mMap) forgetMap();
        return;
    }
    std::string phase{room().phases().getPhase().phaseId()};
    if (phase == BombPlantPhaseEnum::RoundEnd && mDecided) mPhase = phase; // they are fighting already
    if (phase != mPhase) {
        bool goesOn = phase == BombPlantPhaseEnum::C4Planted || phase == DeathmatchPhaseEnum::Action; // with what they have bought
        std::set<PlayerId> equipped; // not once more after the buying phase
        for (auto const& [id, bot] : mBots)
            if (bot.bought && phase == BombPlantPhaseEnum::Action) equipped.insert(id);
        if (!goesOn) forgetRound();
        for (auto& [id, bot] : mBots) {
            bot.bought |= equipped.contains(id);
            // everybody goes to the C4 at once
            if (auto* player = findPlayer(id)) bot.walk.forget(*player);
            bot.waitsTo = goesOn ? 0 : now() + between(0, LEAVE_WITHIN);
            bot.plan.reset();
            bot.noise.reset();
        }
        mPhase   = phase;
        mDecided = phase == BombPlantPhaseEnum::RoundEnd; // they have been told to play just now
    }
    learnMap();
    findFires();
    listenToC4();

    bool fighting = mDecided || phase == BombPlantPhaseEnum::Action || phase == BombPlantPhaseEnum::C4Planted || phase == DeathmatchPhaseEnum::Action;
    if (fighting && !mDecided && room().gameMode() == GameModeEnum::BombPlant) chooseRunner();
    for (auto* player : allPlayers()) {
        if (!BotManager::isBot(*player) || MemberManager::roomOf(*player) != mRoom) continue;
        PlayerId id  = idOf(*player);
        auto&    bot = mBots[id];
        if (!MemberManager::isFighting(*player)) {
            letGo(id, bot);
            continue;
        }
        buy(*player, bot);
        if (fighting && (mDecided || !room().phases().isPhaseTransitioning()) && !mMap->nodes().empty()) play(*player, bot);
    }
}
};

std::map<RoomId, Brain> gBrains;

Brain& brainOf(RoomId room) { return gBrains.try_emplace(room, room).first->second; }
} // namespace

void init() {
    gActive = true;
    gSubs.add(events::tick(), [] {
        if (!gActive) return;
        BotTeam::update();
        for (auto* room : Rooms::all()) brainOf(room->id()).update();
    });
    gSubs.add(gameEvents::playerHurt(), [](PlayerHurtEvent const& ev) {
        if (!gActive || !ev.direct) return;
        auto &victim = ev.victim, &attacker = ev.attacker;
        auto& bots = brainOf(MemberManager::roomOf(victim)).mBots;
        if (auto it = bots.find(idOf(victim)); it != bots.end()) it->second.fight.hurtFrom(location(attacker));
        BotTeam::report(victim, attacker, location(attacker));
        BotTeam::report(attacker, victim, location(victim));
    });
    gSubs.add(gameEvents::loudShot(), [](Player& shooter) { brainOf(MemberManager::roomOf(shooter)).hearShot(shooter); });
    gSubs.add(gameEvents::roundDecided(), [](RoundDecidedEvent const& ev) { brainOf(ev.room).decide(); });
    gSubs.add(events::playerLeave(), [](Player& player) {
        for (auto& [room, brain] : gBrains) brain.mBots.erase(idOf(player));
    });
    gSubs.add(gameEvents::leavingRoom(), [](Player& player) {
        for (auto& [room, brain] : gBrains) {
            if (auto it = brain.mBots.find(idOf(player)); it != brain.mBots.end()) {
                brain.letGo(it->first, it->second);
                brain.mBots.erase(it);
            }
        }
    });
}

void shutdown() {
    setActive(false);
    gSubs.clear();
    gBrains.clear();
}

void setActive(bool active) {
    if (gActive && !active) {
        for (auto& [room, brain] : gBrains) brain.forgetMap();
    }
    gActive = active;
}

bool isActive() { return gActive; }

} // namespace xbf::game::BotBrain
