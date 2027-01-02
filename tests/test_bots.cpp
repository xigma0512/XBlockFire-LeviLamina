// Test bots that play: the way they find, whom they see, and what they do with the C4.

#include "Flight.h"
#include "GameTest.h"

#include "xbf/api/Raycast.h"
#include "xbf/game/combat/AreaDamage.h"
#include "xbf/game/combat/InvincibilitySystem.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletDamage.h"
#include "xbf/game/combat/weapon/systems/bullet/BulletSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/bots/BotGrenades.h"
#include "xbf/game/core/bots/BotWalk.h"
#include "xbf/game/core/bots/NavGraph.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/BombPlantConfig.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/util/Variable.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <tuple>
#include <utility>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

AABB box(double x0, double y0, double z0, double x1, double y1, double z1) { return AABB{math::v3(x0, y0, z0), math::v3(x1, y1, z1)}; }

// A room of 10 x 10 blocks on the ground (y = 86), and the way from its west to its east side.
struct Arena {
    std::vector<AABB> walls;
    NavGraph          graph{{0, 0, 0, 10, 10}};

    Vec3 west = math::v3(0.5, 86, 5.5), east = math::v3(9.5, 86, 5.5);

    std::vector<int> way(Vec3 const& from, Vec3 const& to) {
        fake::reset();
        fake::world().walls = walls;
        graph               = NavGraph({0, 0, 0, 10, 10});
        graph.addStart(from);
        CHECK(graph.explore(1000));
        auto end = graph.nearest(to);
        if (!end || math::distance(graph.nodes()[*end].pos, to) > 0.1) return {};
        return graph.findPath(*graph.nearest(from), *end, 1);
    }
    double highest(std::vector<int> const& path) {
        double y = 0;
        for (int node : path) y = std::max(y, (double)graph.nodes()[node].pos.y);
        return y;
    }
};

// Walls around the spawn points of map 0, so that the ground does not go on for ever.
void closeMap() {
    auto& walls = fake::world().walls;
    walls.push_back(box(119, 80, -26, 120, 95, 41));
    walls.push_back(box(190, 80, -26, 191, 95, 41));
    walls.push_back(box(119, 80, -26, 191, 95, -25));
    walls.push_back(box(119, 80, 40, 191, 95, 41));
}

void makeBombSite(int x, int z) {
    for (int dx = 0; dx < 3; ++dx)
        for (int dz = 0; dz < 3; ++dz) fake::world().blocks[{x + dx, 80, z + dz}] = "minecraft:redstone_block";
}

Vec3 const UNDERGROUND = math::v3(180.5, 60, -15.5); // where no bot finds anybody

struct Match : Game {
    Match() { closeMap(); }
    fake::Actor& bot(TeamEnum team) { return fake::of(*findPlayerByName(*BotManager::add(team))); }
    void         begin(GameModeEnum mode, char const* phase) {
        setMode(mode);
        start();
        CHECK(runUntil(phase, 30 * SECOND));
    }
    // Until it is so.
    bool within(int ticks, auto condition) {
        for (; ticks > 0 && !condition(); --ticks) fake::ticks();
        return condition();
    }
    // For some milliseconds of each tick, so it takes longer on a busy computer.
    void learnMap() { CHECK(within(60 * SECOND, [] { return fake::logged("Bots: the map has") > 0; })); }
    // By a person who is under the ground; the C4 lies on it.
    fake::Actor& plant(fake::Actor& ann, int x, int z, std::function<void()> eachTick = [] {}) {
        fake::world().blocks[{x, 40, z}] = "minecraft:redstone_block";
        ann.pos = math::v3(x + 0.5, 60, z + 0.5);
        fake::select(ann, 3);
        fake::ticks(1 * SECOND);
        fake::use(ann);
        CHECK(within(6 * SECOND, [&] {
            eachTick();
            return phase() == "bombplant.c4planted" && !PhaseManager::isPhaseTransitioning();
        }));
        fake::release(ann);
        auto& c4 = *fake::ofType(EntityIds::PlantedC4)[0];
        c4.pos.y = 86;
        return c4;
    }
};

// It neither stops to throw one nor hides behind smoke.
void takeGrenades(Player& player) {
    LoadoutManager::getLoadout(player).throwables.clear();
    LoadoutManager::applyCurrentHotbar(player);
}

// What the behavior pack and the engine do with grenades: throws the one that is let go of, and moves those in the air.
struct Grenades {
    struct Hand {
        std::string type;
        int         slot = 0, left = 0; // ticks until it is thrown
    };
    struct Throw {
        std::string type, player;
        Vec3        from, last; // eyes; where it was seen last
        ActorId     id;
        bool        lies = false;
    };
    std::map<std::string, Hand> hands;
    std::vector<Throw>          thrown;

    void ticks(int count = 1) {
        for (; count > 0; --count) {
            fake::ticks();
            fly();
            for (auto* player : allPlayers()) letGo(fake::of(*player));
        }
    }
    int count(std::string const& type) const {
        return (int)std::ranges::count(thrown, "xblockfire:" + type, &Throw::type);
    }

private:
    void letGo(fake::Actor& player) {
        auto& hand = hands[player.name];
        if (isUsingItem(player)) {
            auto type = typeOf(player.inventory[player.slot]);
            hand      = {type.ends_with("_item") && ShopCatalogLookup::getThrowable(type) ? type : "", player.slot, 3};
            return;
        }
        if (hand.type.empty() || --hand.left > 0) return;
        if (player.slot == hand.slot && typeOf(player.inventory[hand.slot]) == hand.type) {
            player.inventory[hand.slot] = {};
            auto& grenade    = fake::of(*spawnEntity(0, hand.type.substr(0, hand.type.size() - 5), headLocation(player)));
            grenade.velocity = math::scale(viewDirection(player), GrenadeFlight::SPEED);
            grenade.owner    = idOf(player);
            thrown.push_back({grenade.type, player.name, grenade.pos, grenade.pos, grenade.id});
        }
        hand.type.clear();
    }
    void fly() {
        for (auto& one : thrown) {
            auto* actor = one.lies ? nullptr : findActor(one.id);
            if (!actor || !isValid(actor)) continue;
            one.lies = !moveGrenade(fake::of(*actor));
            one.last = fake::of(*actor).pos;
        }
    }
};

// A bullet or the knife, from wherever the attacker is.
void hit(fake::Actor& attacker, fake::Actor& victim) { DamageSystem::applyPlayerDamage(attacker, victim, 1, "knife"); }

// The only grenade it carries.
void giveGrenade(Player& player, char const* productId) {
    takeGrenades(player);
    LoadoutManager::addThrowable(player, productId);
}

bool holdsC4Item(fake::Actor& player) { return isUsingItem(player) && player.slot == 3; }
double angleTo(fake::Actor& player, Vec3 const& place) {
    Vec3 way = math::sub(place, player.pos);
    way.y    = 0;
    Vec3 view = viewDirection(player);
    view.y    = 0;
    return std::acos(std::clamp((double)math::dot(math::normalize(way), math::normalize(view)), -1.0, 1.0)) * 57.3;
}

} // namespace

TEST("bots find a way: around walls, over a step, not over a fence or through a low gap") {
    Arena room;
    CHECK_EQ(room.way(room.west, room.east).size(), 9u);

    room.walls = {box(5, 86, 0, 6, 90, 8)}; // open in the south
    auto path  = room.way(room.west, room.east);
    CHECK(std::ranges::any_of(path, [&](int node) { return room.graph.nodes()[node].pos.z > 8; }));

    room.walls = {box(5, 86, 0, 6, 90, 10)};
    CHECK(room.way(room.west, room.east).empty());
    room.walls = {box(5.4, 86, 0, 5.6, 87.5, 10)}; // fence
    CHECK(room.way(room.west, room.east).empty());
    room.walls = {box(5, 86, 0, 5.2, 88, 10)}; // closed door, at the edge of its block
    CHECK(room.way(room.west, room.east).empty());
    room.walls = {box(5, 87.5, 0, 6, 90, 10)}; // too low
    CHECK(room.way(room.west, room.east).empty());
    room.walls = {box(5, 88, 0, 6, 90, 10)}; // a doorway
    CHECK_EQ(room.way(room.west, room.east).size(), 9u);

    room.walls = {box(5, 86, 0, 6, 87, 10)};
    path       = room.way(room.west, room.east);
    CHECK_EQ(path.size(), 9u);
    CHECK_EQ(room.highest(path), 87.0);
    room.walls = {box(5, 86, 0, 6, 88, 10)}; // two blocks
    CHECK(room.way(room.west, room.east).empty());
    room.walls = {box(5, 86, 0, 6, 87, 9), box(0, 90, 0, 10, 91, 10)}; // rather round it than a jump
    CHECK_EQ(room.highest(room.way(room.west, room.east)), 86.0);
}

TEST("bots find a way: they drop three blocks, but do not get up there again") {
    Arena room;
    Vec3 const above = math::v3(0.5, 89, 5.5);
    room.walls       = {box(0, 86, 0, 5, 89, 10)};
    CHECK(!room.way(above, room.east).empty());
    CHECK(room.way(room.east, above).empty());
    room.walls = {box(0, 86, 0, 5, 91, 10)};
    CHECK(room.way(math::v3(0.5, 91, 5.5), room.east).empty());
}

TEST("bots find a way: not through the floor into the hollow below it") {
    Arena room;
    room.walls = {box(0, 88, 0, 10, 89, 10)}; // two blocks above the ground
    Vec3 west = math::v3(0.5, 89, 5.5), east = math::v3(9.5, 89, 5.5);
    CHECK(!room.way(west, east).empty());
    CHECK(std::ranges::none_of(room.graph.nodes(), [](auto const& node) { return node.pos.y < 89; }));

    room.walls = {box(0, 88, 0, 10, 89, 5), box(0, 88, 6, 10, 89, 10), box(0, 88, 5, 5, 89, 6)}; // open in the east
    CHECK(!room.way(west, room.east).empty());
}

TEST("bots find a way: rather where no teammate goes, but also past them when there is no other") {
    Arena room;
    room.walls = {box(5, 86, 0, 6, 90, 1), box(5, 86, 2, 6, 90, 8), box(5, 86, 9, 6, 90, 10)}; // two doors, at z = 1 and 8
    auto doorOf = [&](std::vector<int> const& path) {
        for (int node : path)
            if (Vec3 pos = room.graph.nodes()[node].pos; pos.x > 5 && pos.x < 6) return (int)pos.z;
        return -1;
    };
    int door = doorOf(room.way(room.west, room.east));
    CHECK(door == 1 || door == 8);
    NavGraph::Crowd crowd(room.graph.nodes().size());
    for (std::size_t i = 0; i < crowd.size(); ++i)
        if (std::abs(room.graph.nodes()[i].pos.z - (door + 0.5)) < 1.1) crowd[i] = 4;
    int from = *room.graph.nearest(room.west), to = *room.graph.nearest(room.east);
    CHECK_EQ(doorOf(room.graph.findPath(from, to, 1, crowd)), door == 1 ? 8 : 1);

    room.walls.push_back(box(5, 86, door == 1 ? 8 : 1, 6, 90, door == 1 ? 9 : 2));
    CHECK_EQ(doorOf(room.way(room.west, room.east)), door);
    crowd.assign(room.graph.nodes().size(), 4);
    CHECK_EQ(doorOf(room.graph.findPath(*room.graph.nearest(room.west), *room.graph.nearest(room.east), 1, crowd)), door);
}

TEST("bots walk at an even speed until the end of the way") {
    Arena  room;
    auto  way = room.way(room.west, math::v3(9.5, 86, 1.5)); // straight on and diagonal
    auto& bot = fake::of(*spawnSimulatedPlayer("Bot", room.west));
    BotWalk walk;
    walk.start(bot, way);
    int ticks = 0;
    for (; ticks < 5 * SECOND && walk.steps().size() > 1; ++ticks) {
        Vec3 last = bot.pos;
        walk.update(bot, room.graph);
        fake::ticks();
        CHECK(std::abs(math::distance(bot.pos, last) - 0.2) < 0.001); // as fast as on open ground, not faster
    }
    CHECK(ticks > 2 * SECOND);
    for (int i = 0; i < 2 * SECOND && walk.isOnTheWay(); ++i) walk.update(bot, room.graph), fake::ticks();
    CHECK(!walk.isOnTheWay() && !bot.walksTo);
    CHECK(math::distance(bot.pos, room.graph.nodes()[way.back()].pos) < 0.35);
}

TEST("bots walk no further than the place below when they drop down more than a step") {
    Arena room;
    room.walls = {box(0, 86, 0, 4, 89, 10)};
    auto  way = room.way(math::v3(0.5, 89, 5.5), room.east);
    auto& bot = fake::of(*spawnSimulatedPlayer("Bot", math::v3(0.5, 89, 5.5)));
    BotWalk walk;
    walk.start(bot, way);
    int above = 0;
    for (int i = 0; i < 5 * SECOND && walk.steps().size() > 1; ++i) {
        walk.update(bot, room.graph);
        Vec3 next = room.graph.nodes()[walk.steps()[0]].pos;
        if (next.y < bot.pos.y - 1.3) {
            ++above;
            CHECK_EQ(bot.walksTo->x, next.x);
            CHECK_EQ(bot.walksTo->z, next.z);
        }
        fake::ticks();
        if (bot.pos.x > 4.3) bot.pos.y = 86;
    }
    CHECK(above > 0);
    CHECK(walk.steps().size() <= 1);
}

TEST("bots wait for the map to be loaded") {
    Arena room;
    fake::reset();
    fake::world().loaded = false;
    room.graph.addStart(room.west);
    CHECK(!room.graph.explore(1000));
    CHECK(room.graph.nodes().empty());
    fake::world().loaded = true;
    CHECK(room.graph.explore(1000));
    CHECK_EQ(room.graph.nodes().size(), 100u);

    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    fake::world().loaded = false;
    match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
    fake::ticks(10 * SECOND);
    CHECK_EQ(ann.health, ann.maxHealth);
    fake::world().loaded = true;
    CHECK(match.within(60 * SECOND, [&] { return MatchStats::get(bot.name).kills > 0; }));
}

TEST("bots play unless an admin switches it off, also after a restart") {
    Game game;
    BotBrain::setActive(false);
    fake::disable();
    fake::ticks();
    fake::enable();
    CHECK(BotBrain::isActive());
}

TEST("bots stand still until they are told to play") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
    ann.pos   = math::add(bot.pos, Vec3{0, 0, 6});
    auto pos  = bot.pos;
    fake::ticks(15 * SECOND);
    CHECK_EQ(math::distance(bot.pos, pos), 0.0);
    CHECK_EQ(ann.health, ann.maxHealth);

    BotBrain::setActive(true);
    CHECK(match.within(30 * SECOND, [&] { return MatchStats::get(bot.name).kills > 0; }));
    CHECK(match.within(30 * SECOND, [&] { return math::distance(bot.pos, pos) > 5; }));

    BotBrain::setActive(false);
    pos = bot.pos;
    CHECK(!isUsingItem(bot));
    fake::ticks(5 * SECOND);
    CHECK_EQ(math::distance(bot.pos, pos), 0.0);
}

TEST("bots come nearer with a gun that does not reach far") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
    BotBrain::setActive(true);
    ann.pos = math::v3(180.5, 60, -15.5); // under the ground: nobody finds her before she can be hurt
    fake::ticks(8 * SECOND);
    for (auto [gun, reach] : {std::pair{"sg200", 6.0}, std::pair{"p90", 20.0}, std::pair{"ak47", 40.0}}) {
        CHECK(!LoadoutManager::setPrimaryFree(bot, gun));
        double nearest = 1000;
        for (int i = 0; i < 20 * SECOND; ++i) {
            ann.pos    = math::v3(185.5, 86, 0.5);
            ann.health = ann.maxHealth = 1000; // not dead by one shot
            if (i < 4) { // it looks for enemies every third tick
                bot.pos = math::v3(125.5, 86, 0.5);
                fake::select(bot, 0);
                fake::aimAt(bot, ann.pos);
            }
            fake::ticks();
            if (bot.slot != 0 || ActorManager::getActor(bot.inventory[0])->ammo == 0) break; // the pistol, or it hides to reload
            nearest = std::min(nearest, math::distance(bot.pos, ann.pos));
        }
        CHECK(nearest < reach + 0.1);
        CHECK(nearest > reach - 5); // it does not stand still there
    }
}

TEST("bots do not shoot through a wall or smoke, or at teammates") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bob = match.defender("Bob");
    auto& bot = match.bot(TeamEnum::Defender);
    match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
    BotBrain::setActive(true);
    fake::ticks(8 * SECOND); // nobody is invincible any more
    auto keepPlace = [&](int ticks) { // Bob is nearer, but not in the way
        while (ticks-- > 0) {
            bot.pos = math::v3(150.5, 86, 0.5);
            bob.pos = math::v3(152.5, 86, 3.5);
            ann.pos = math::v3(150.5, 86, 8.5);
            fake::ticks();
        }
    };
    ann.health = ann.maxHealth;
    fake::world().walls.push_back(box(140, 86, 4, 160, 90, 5));
    keepPlace(10 * SECOND);
    CHECK_EQ(ann.health, ann.maxHealth);

    AreaEffectSystem::createSmoke(0, math::v3(150.5, 86, 5.5), 15 * SECOND);
    fake::world().walls.pop_back();
    keepPlace(8 * SECOND);
    CHECK_EQ(ann.health, ann.maxHealth);

    keepPlace(15 * SECOND);
    CHECK(MatchStats::get(bot.name).kills > 0);
    CHECK_EQ(bob.health, bob.maxHealth);
}

TEST("bots choose a gun once in a life") {
    int changes = 0;
    for (int i = 0; i < 10; ++i) {
        Match match;
        match.attacker("Ann").pos = math::v3(180.5, 60, -15.5);
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
        auto gun = typeOf(bot.inventory[0]);
        CHECK(!gun.empty());
        fake::ticks(5 * SECOND);
        changes += typeOf(bot.inventory[0]) != gun;
    }
    CHECK_EQ(changes, 0);
}

TEST("bots plant the C4, also when a corner of the map is never loaded") {
    Match match;
    fake::world().loadedToX = 185;
    makeBombSite(150, 5);
    auto& bot = match.bot(TeamEnum::Attacker);
    auto& bob = match.defender("Bob");
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    CHECK(findItem(bot, ItemIds::C4).has_value());
    bob.pos = math::v3(180.5, 60, -15.5); // under the ground, where nobody finds him
    CHECK(match.within(60 * SECOND, [] { return phase() == "bombplant.c4planted"; }));
    CHECK_EQ(MatchStats::get(bot.name).plants, 1);
}

TEST("bots defuse the C4") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    match.plant(ann, 150, 5);
    CHECK(match.within(40 * SECOND, [&] { return MatchStats::get(bot.name).defuses == 1; }));
    CHECK(runUntil("bombplant.roundend", 1 * SECOND));
}

TEST("bots go on defusing when somebody pushes them a little") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    auto& c4   = match.plant(ann, 150, 5);
    auto  work = [] { return C4Manager::getHandler().work(); };
    CHECK(match.within(40 * SECOND, [&] { return work().has_value(); }));
    fake::ticks(1 * SECOND);
    int left = work()->ticksLeft;
    bot.pos  = math::add(c4.pos, Vec3{1.6f, 0, 0}); // further than it goes to begin
    fake::ticks(1 * SECOND);
    CHECK(work() && work()->ticksLeft == left - 1 * SECOND);
    CHECK(match.within(5 * SECOND, [&] { return MatchStats::get(bot.name).defuses == 1; }));
}

TEST("bots pick up a C4 that lies on the ground") {
    Match match;
    auto& cid    = match.attacker("Cid");
    auto& picker = match.bot(TeamEnum::Attacker);
    auto& dee    = match.defender("Dee");
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    dee.pos = math::v3(180.5, 60, -15.5);
    CHECK_EQ(fake::countItems(cid, ItemIds::C4), 1); // rather a person than a bot
    fake::select(cid, 3);
    fake::ticks(5);
    cid.pos = math::v3(150.5, 86, 5.5);
    fake::drop(cid);
    CHECK(match.within(30 * SECOND, [&] { return fake::countItems(picker, ItemIds::C4) == 1; }));
}

TEST("bots that rest at a place go at once when the C4 is dropped") {
    Match match;
    makeBombSite(150, 5);
    auto& cid    = match.attacker("Cid");
    auto& picker = match.bot(TeamEnum::Attacker);
    auto& dee    = match.defender("Dee");
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    dee.pos = cid.pos = math::v3(180.5, 60, -15.5);
    fake::select(cid, 3);
    for (int time = 0; time < 4; ++time) {
        int still = 0; // it has just come to a place
        CHECK(match.within(60 * SECOND, [&] {
            still = picker.walksTo ? 0 : still + 1;
            return still >= 5 && math::distance(picker.pos, math::v3(151, 86, 6)) < 14;
        }));
        cid.pos = math::add(picker.pos, Vec3{picker.pos.x > 151 ? -6.0f : 6.0f, 0, 0});
        fake::ticks();
        fake::drop(cid);
        CHECK(match.within(4 * SECOND, [&] { return fake::countItems(picker, ItemIds::C4) == 1; }));
        // and back again
        cid.inventory[3] = picker.inventory[3];
        picker.inventory[3] = {};
        cid.pos = math::v3(180.5, 60, -15.5);
        fake::ticks(1 * SECOND);
    }
}

TEST("bots cover a person who defuses, and take over when nobody goes on") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& cid = match.defender("Cid");
    fake::Actor* bots[] = {&match.bot(TeamEnum::Defender), &match.bot(TeamEnum::Defender)};
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    auto& c4  = match.plant(ann, 150, 5);
    auto  any = [&] { return holdsC4Item(*bots[0]) || holdsC4Item(*bots[1]); };
    cid.pos   = c4.pos;
    fake::select(cid, 3);
    fake::ticks(1 * SECOND);

    int held = 0;
    for (int time = 0; time < 4; ++time) { // always lets go before the end
        fake::use(cid);
        for (int i = 0; i < 5 * SECOND; ++i) fake::ticks(), held += any();
        fake::release(cid);
        for (int i = 0; i < 1 * SECOND; ++i) fake::ticks(), held += any();
    }
    CHECK_EQ(held, 0);
    for (auto* bot : bots) CHECK(math::distance(bot->pos, c4.pos) < 11); // they have come

    CHECK(match.within(8 * SECOND, any)); // he is still there, but does not go on
    CHECK(!(holdsC4Item(*bots[0]) && holdsC4Item(*bots[1])));
    CHECK(match.within(8 * SECOND, [] { return phase() == "bombplant.roundend"; }));
    CHECK_EQ(MatchStats::get(bots[0]->name).defuses + MatchStats::get(bots[1]->name).defuses, 1);
}

TEST("bots take over at once when the person who defused has left or died") {
    for (bool dies : {false, true}) {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& cid = match.defender("Cid");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.action");
        auto& c4 = match.plant(ann, 150, 5);
        cid.pos  = c4.pos;
        fake::select(cid, 3);
        fake::ticks(1 * SECOND);
        fake::use(cid);
        fake::ticks(3 * SECOND);
        if (dies) fake::hurt(cid, nullptr, 1000);
        else cid.pos = UNDERGROUND;
        fake::release(cid);
        bot.pos = c4.pos;
        CHECK(match.within(1 * SECOND, [&] { return holdsC4Item(bot); }));
    }
}

TEST("bots on their way to the C4 do not rest at it when a person defuses") {
    for (int time = 0; time < 5; ++time) {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& cid = match.defender("Cid");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.action");
        auto& c4 = match.plant(ann, 150, 5);
        cid.pos  = c4.pos;
        fake::select(cid, 3);
        CHECK(match.within(20 * SECOND, [&] { return math::distance(bot.pos, c4.pos) < 5; }));
        fake::use(cid);
        int rests = 0;
        for (int i = 0; i < 5 * SECOND; ++i) {
            fake::ticks();
            rests += !bot.walksTo && math::distance(bot.pos, c4.pos) < 1.5;
        }
        CHECK(rests < 10);
    }
}

TEST("bots send the nearest one to the C4, but not one that has to fight") {
    for (bool fights : {false, true}) {
        Match match;
        fake::world().walls.push_back(box(140, 86, 8, 175, 95, 9));
        auto& ann  = match.attacker("Ann");
        auto& eve  = match.attacker("Eve");
        auto& near = match.bot(TeamEnum::Defender);
        auto& far  = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = eve.pos = UNDERGROUND;
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        match.learnMap();
        takeGrenades(near);
        takeGrenades(far);
        match.plant(fake::countItems(ann, ItemIds::C4) ? ann : eve, 150, 5, [&] {
            near.pos = math::v3(151.5, 86, 12.5);
            far.pos  = math::v3(130.5, 86, 2.5);
        });
        eve.health = 1000; // also for a sniper
        if (fights) {
            eve.pos = math::v3(154.5, 86, 12.5); // behind the wall for the other bot
            hit(eve, near);
        }
        int  nearHolds = 0;
        bool farHolds  = false;
        for (int i = 0; i < 14 * SECOND && !farHolds && phase() == "bombplant.c4planted"; ++i) {
            eve.health = 1000;
            fake::ticks();
            nearHolds += holdsC4Item(near);
            farHolds   = holdsC4Item(far);
        }
        CHECK_EQ(farHolds, fights);
        CHECK_EQ(nearHolds > 0, !fights);
    }
}

TEST("bots go on to the C4 after a fight in which they stood in each other") {
    for (int time = 0; time < 8; ++time) {
        Match match;
        auto& ann = match.attacker("Ann");
        fake::Actor* bots[] = {&match.bot(TeamEnum::Defender), &match.bot(TeamEnum::Defender)};
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = UNDERGROUND;
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        match.learnMap();
        for (auto* bot : bots) CHECK(!LoadoutManager::setPrimaryFree(*bot, "ak47"));
        for (auto* bot : bots) takeGrenades(*bot);
        auto& c4 = match.plant(ann, 175, 5, [&] {
            for (auto* bot : bots) bot->pos = math::v3(130.5, 86, 5.5);
        });
        fake::ticks(10);
        for (auto* bot : bots) bot->pos = math::v3(132.5, 86, 5.5);
        ann.pos = math::v3(140.5, 86, 5.5);
        for (int i = 0; i < 2 * SECOND; ++i) ann.health = 1000, fake::ticks();
        CHECK(math::distance(bots[0]->pos, bots[1]->pos) > 0.9);
        ann.pos = UNDERGROUND;
        int rests = 0; // on the way
        for (int i = 0; i < 10 * SECOND; ++i) {
            fake::ticks();
            for (auto* bot : bots) rests += !bot->walksTo && math::distance(bot->pos, c4.pos) > 12;
        }
        CHECK(rests < 40);
    }
}

TEST("bots do not stay for ever below a C4 that they cannot reach") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    auto& c4 = match.plant(ann, 150, 5);
    c4.pos.y = 89;
    auto away = [&] {
        bot.pos.y = 86; // cannot fly
        return std::hypot(bot.pos.x - c4.pos.x, bot.pos.z - c4.pos.z);
    };
    CHECK(match.within(20 * SECOND, [&] { return away() < 1.5; }));
    CHECK(match.within(35 * SECOND, [&] { return away() > 2.5; }));
    CHECK_EQ(phase(), "bombplant.c4planted");
}

TEST("bots let go of the defuser when they are no longer the one who defuses") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& cid = match.defender("Cid");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    auto& c4 = match.plant(ann, 150, 5);
    CHECK(match.within(30 * SECOND, [&] { return holdsC4Item(bot); }));
    cid.pos = c4.pos;
    fake::select(cid, 3);
    fake::ticks(1 * SECOND);
    CHECK(holdsC4Item(bot)); // he only stands there
    fake::release(bot);      // both press again in the same tick
    fake::use(cid);
    fake::ticks(5);
    CHECK(isUsingItem(cid));
    CHECK(!isUsingItem(bot));
    fake::ticks(2 * SECOND);
    CHECK(bot.slot != 3); // has a gun in the hand
}

TEST("bots stop planting and defusing for an enemy, but not right before the end") {
    for (bool planting : {true, false}) {
        for (bool late : {false, true}) {
            Match match;
            makeBombSite(150, 5);
            auto& eve = planting ? match.defender("Eve") : match.attacker("Eve");
            auto& bot = match.bot(planting ? TeamEnum::Attacker : TeamEnum::Defender);
            BotBrain::setActive(true);
            match.begin(GameModeEnum::BombPlant, "bombplant.action");
            eve.pos = UNDERGROUND;
            if (!planting) match.plant(eve, 140, 5);
            CHECK(match.within(40 * SECOND, [&] { return holdsC4Item(bot); }));
            fake::ticks(planting ? (late ? 55 : 10) : (late ? 105 : 10));
            CHECK(holdsC4Item(bot));
            Vec3 view = viewDirection(bot);
            view.y    = 0;
            eve.pos   = math::add(bot.pos, math::scale(math::normalize(view), 6));
            fake::ticks(10);
            CHECK_EQ(holdsC4Item(bot), late);
            if (late) CHECK(match.within(2 * SECOND, [&] { return planting ? MatchStats::get(bot.name).plants == 1 : MatchStats::get(bot.name).defuses == 1; }));
            else CHECK(match.within(20 * SECOND, [&] { return !MemberManager::isFighting(eve); }));
        }
    }
}

TEST("bots that are hit while they plant turn round, and go on when nobody is there") {
    Match match;
    makeBombSite(150, 5);
    auto& eve = match.defender("Eve");
    auto& bot = match.bot(TeamEnum::Attacker);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    eve.pos = UNDERGROUND;
    CHECK(match.within(40 * SECOND, [&] { return holdsC4Item(bot); }));
    fake::ticks(10);
    Vec3 view = viewDirection(bot);
    view.y    = 0;
    eve.pos   = math::sub(bot.pos, math::scale(math::normalize(view), 10));
    fake::ticks(15);
    CHECK(holdsC4Item(bot)); // it has not seen or heard anybody
    eve.pos = math::add(eve.pos, Vec3{0, -26, 0});
    applyAreaDamage(bot, 1, eve.id, "fragmentation"); // tells nothing about where she is
    fake::ticks(5);
    CHECK(holdsC4Item(bot));
    hit(eve, bot);
    fake::ticks(3);
    CHECK(!holdsC4Item(bot));
    CHECK(angleTo(bot, eve.pos) < 10);
    CHECK(match.within(15 * SECOND, [] { return phase() == "bombplant.c4planted"; }));
}

TEST("bots hear shots, but not those of teammates, from far away or of a silenced gun") {
    struct Case { double distance; char const* gun; bool teammate; bool turns; };
    for (auto [distance, gun, teammate, turns] : {Case{25, "ak47", false, true}, Case{25, "ak47", true, false}, Case{38, "ak47", false, false}, Case{25, "usp_s", false, false}}) {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bob = match.defender("Bob");
        auto& bot = match.bot(TeamEnum::Defender);
        match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
        BotBrain::setActive(true);
        ann.pos = bob.pos = UNDERGROUND;
        fake::ticks(10 * SECOND);
        auto& shooter = teammate ? bob : ann;
        bool  pistol  = std::string(gun) == "usp_s";
        CHECK(!(pistol ? LoadoutManager::setSecondaryFree(shooter, gun) : LoadoutManager::setPrimaryFree(shooter, gun)));
        fake::select(shooter, pistol ? 1 : 0);
        fake::ticks(2 * SECOND);
        fake::world().walls.push_back(box(119, 86, 8, 191, 95, 9)); // sees nobody
        int turned = 0;
        for (int time = 0; time < 10; ++time) {
            bot.pos     = math::v3(125.5, 86, 0.5);
            shooter.pos = math::add(bot.pos, math::v3(distance * 0.8, 0, distance * 0.6));
            fake::click(shooter);
            fake::ticks(3);
            bot.pos = math::v3(125.5, 86, 0.5);
            turned += angleTo(bot, shooter.pos) < 15;
            shooter.pos = UNDERGROUND;
            fake::ticks(4 * SECOND);
        }
        CHECK(turns ? turned >= 8 : turned <= 6);
    }
}

TEST("bots defend one site in a round and come when the C4 has been planted") {
    constexpr int TIMES  = 12;
    int           west   = 0, walks = 0;
    double        widest = 0;
    for (int time = 0; time < TIMES; ++time) {
        Match match;
        makeBombSite(130, 5);
        makeBombSite(178, 5);
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(30 * SECOND);
        bool   atWest = false, atEast = false;
        Vec3   first    = bot.pos;
        double farthest = 0, toWest = 0, toEast = 0;
        for (int i = 0; i < 30 * SECOND; ++i) {
            fake::ticks();
            atWest |= bot.pos.x < 150;
            atEast |= bot.pos.x > 160;
            farthest = std::max(farthest, (double)math::distance(bot.pos, first));
            toWest   = std::max(toWest, (double)math::distance(bot.pos, math::v3(131.5, 86, 6.5)));
            toEast   = std::max(toEast, (double)math::distance(bot.pos, math::v3(179.5, 86, 6.5)));
        }
        CHECK(atWest != atEast);
        walks += farthest > 4;
        west   += atWest;
        widest  = std::max(widest, atWest ? toWest : toEast);
        auto& c4 = match.plant(ann, atWest ? 178 : 130, 5);
        CHECK(match.within(30 * SECOND, [&] { return math::distance(bot.pos, c4.pos) < 2; }));
    }
    CHECK(walks > TIMES / 2);         // about there
    CHECK(west > 0 && west < TIMES); // by chance never: 1 of 2000 runs
    CHECK(widest > 12 && widest < 22);
}

// A small one in the east and one with 20 times the room in the west.
void makeUnequalBombSites() {
    makeBombSite(180, 5);
    for (int x = 0; x < 4; ++x)
        for (int z = 0; z < 5; ++z) makeBombSite(124 + 3 * x, 3 * z);
}

TEST("bots that defend are spread evenly over the sites, however large they are and wherever a person stands") {
    constexpr int TIMES = 12;
    int           east  = 0;
    for (int time = 0; time < TIMES; ++time) {
        Match match;
        makeUnequalBombSites();
        auto& ann = match.attacker("Ann");
        auto& cid = match.defender("Cid");
        std::vector<fake::Actor*> bots;
        for (int i = 0; i < 5; ++i) bots.push_back(&match.bot(TeamEnum::Defender));
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        cid.pos = math::v3(181.5, 86, 6.5);
        fake::ticks(30 * SECOND);
        auto there = std::ranges::count_if(bots, [](auto* bot) { return bot->pos.x > 155; });
        CHECK(there == 2 || there == 3);
        east += there == 3;
    }
    CHECK(east > 0 && east < TIMES); // by chance never: 1 of 2000 runs
}

TEST("bots attack a small site as often as a large one, all of them the same") {
    constexpr int TIMES = 24;
    int           east  = 0;
    for (int time = 0; time < TIMES; ++time) {
        Match match;
        makeUnequalBombSites();
        auto& dan = match.defender("Dan");
        std::vector<fake::Actor*> bots;
        for (int i = 0; i < 3; ++i) bots.push_back(&match.bot(TeamEnum::Attacker));
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        dan.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(20 * SECOND);
        auto there = std::ranges::count_if(bots, [](auto* bot) { return bot->pos.x > 155; });
        CHECK(there == 0 || there == 3);
        east += there == 3;
    }
    CHECK(east >= 4 && east <= 20); // by chance not: 1 of 3600 runs
}

TEST("bots wait for the rest of the map to choose a site, but come at once after the plant") {
    constexpr int TIMES = 24;
    int           east  = 0;
    for (int time = 0; time < TIMES; ++time) {
        Match match;
        fake::world().loadedToX = 185;
        makeBombSite(130, 5);
        makeBombSite(187, 5);
        auto& ann = match.attacker("Ann");
        auto& bot   = match.bot(TeamEnum::Defender);
        auto& other = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = UNDERGROUND;
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        Vec3 first = bot.pos;
        fake::ticks(5 * SECOND);
        CHECK(math::distance(bot.pos, first) < 1);
        if (time % 2) { // it never gets to know the rest
            fake::ticks(8 * SECOND);
            auto& c4 = match.plant(ann, 140, 5); // one goes to defuse, one covers
            CHECK(match.within(9 * SECOND, [&] { return math::distance(bot.pos, c4.pos) < 12 && math::distance(other.pos, c4.pos) < 12; }));
            continue;
        }
        fake::world().loadedToX = 1e9;
        match.learnMap();
        fake::ticks(20 * SECOND);
        east += bot.pos.x > 160;
    }
    CHECK(east > 0 && east < TIMES / 2);
}

TEST("bots that rest go to have a look where a shot was heard, but not always") {
    constexpr int TIMES = 12;
    int           looks = 0;
    for (int time = 0; time < TIMES; ++time) {
        Match match;
        makeBombSite(138, 5);
        fake::world().walls.push_back(box(154, 86, -10, 155, 95, 20));
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.action");
        ann.pos = UNDERGROUND;
        CHECK(!LoadoutManager::setPrimaryFree(ann, "ak47"));
        fake::select(ann, 0);
        match.learnMap();
        Vec3 const place = math::v3(158.5, 86, 5.5);
        int        still = 0;
        CHECK(match.within(100 * SECOND, [&] {
            still = bot.walksTo ? 0 : still + 1;
            return still >= 5 && math::distance(bot.pos, place) < 29 && bot.pos.x < 153;
        }));
        ann.pos = place;
        fake::click(ann);
        fake::ticks(2);
        ann.pos = UNDERGROUND;
        looks += match.within(15 * SECOND, [&] { return math::distance(bot.pos, place) < 2; });
    }
    CHECK(looks > 0 && looks < TIMES);
}

TEST("bots do not walk or stand in each other") {
    Match match;
    makeBombSite(150, 5);
    auto& eve = match.defender("Eve");
    std::vector<fake::Actor*> bots;
    for (int i = 0; i < 5; ++i) bots.push_back(&match.bot(TeamEnum::Attacker));
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.preroundstart");
    match.learnMap();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    eve.pos = UNDERGROUND;
    int pairs = 0, longest = 0, ticks = 0, rests = 0, near = 0;
    std::vector<int> still(5);
    std::map<std::pair<int, int>, int> together;
    for (; ticks < 60 * SECOND && phase() != "bombplant.roundend"; ++ticks) {
        fake::ticks();
        for (int a = 0; a < 5; ++a) still[a] = bots[a]->walksTo ? 0 : still[a] + 1;
        for (int a = 0; a < 5; ++a)
            for (int b = a + 1; b < 5; ++b) {
                if (still[a] > 20 && still[b] > 20) ++rests, near += math::distance(bots[a]->pos, bots[b]->pos) < 2.5;
                bool close = math::distance(bots[a]->pos, bots[b]->pos) < 0.8;
                pairs += close;
                auto& time = together[{a, b}];
                time       = close ? time + 1 : 0;
                longest    = std::max(longest, time);
            }
    }
    std::cout << "    together: " << 100.0 * pairs / ticks << " %, longest " << longest << " ticks, rest too near: " << 100.0 * near / std::max(rests, 1) << " %\n";
    CHECK(pairs < ticks / 10);
    CHECK(near <= rests / 40);
    CHECK(longest < 30);
}

TEST("grenades end where the bots expect it, also after they have come off a wall") {
    Match match;
    match.attacker("Ann");
    match.defender("Bob");
    match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
    fake::world().walls.push_back(box(160, 86, -10, 161, 92, 20));
    Vec3 const eye = math::v3(145.5, 87.62, 3.5);
    for (auto type : {"fragmentation", "smoke_grenade", "incendiary_grenade"}) {
        for (double y : {-0.3, 0.0, 0.3, 0.8, 2.0}) {
            Vec3  view     = math::normalize(math::v3(1, y, 0.2));
            auto  expected = GrenadeFlight::endOf(0, eye, view, GrenadeSystem::triggerOf(type));
            auto& grenade  = fake::of(*spawnEntity(0, std::string("xblockfire:") + type, eye));
            grenade.velocity = math::scale(view, GrenadeFlight::SPEED);
            Grenades grenades;
            grenades.thrown.push_back({grenade.type, "", eye, eye, grenade.id});
            grenades.ticks(12 * SECOND);
            CHECK(expected.has_value());
            CHECK(math::distance(expected->at, grenades.thrown[0].last) < 1.2); // it flies more than a block in a tick
        }
    }
}

TEST("bots buy grenades and armor besides a gun, within the points, and not all of them a sniper rifle") {
    int throwables = 0, primaries = 0, armor = 0, pistols = 0;
    for (int i = 0; i < 8; ++i) {
        Match match;
        match.defender("Bob").pos = UNDERGROUND;
        std::vector<fake::Actor*> bots;
        for (int n = 0; n < 5; ++n) bots.push_back(&match.bot(TeamEnum::Attacker));
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.preroundstart");
        int limit = i % 4 == 0 ? 8 : i % 4 == 1 ? 20 : i % 4 == 2 ? 33 : 35;
        setVariable("attacker_score", i % 4);
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        int snipers = 0, bought = 0;
        for (auto* bot : bots) {
            auto& loadout = LoadoutManager::getLoadout(*bot);
            int   total   = LoadoutManager::getThrowableTotal(*bot);
            CHECK(EconomyManager::getUsedPoints(*bot) <= limit);
            CHECK(total <= THROWABLE_TOTAL_LIMIT);
            bought += total;
            armor += loadout.armorTier != ArmorTier::None;
            primaries += loadout.primary.has_value();
            pistols += !loadout.primary && loadout.secondary != "glock17";
            snipers += loadout.primary && ShopCatalogLookup::getProduct(*loadout.primary)->role == GunRole::Far;
            if (limit > 8) CHECK(loadout.primary.has_value());
            // the grenades leave the points for light armor
            int guns = ShopCatalogLookup::getProduct(loadout.secondary)->pointCost + (loadout.primary ? ShopCatalogLookup::getProduct(*loadout.primary)->pointCost : 0);
            CHECK((loadout.armorTier != ArmorTier::None || guns > limit - ShopCatalogLookup::getArmorProduct(ArmorTier::Light)->pointCost));
        }
        CHECK(bought >= (limit > 8 ? 5 : 1)); // a better pistol and armor can take all of the first points
        CHECK(snipers <= 1);
        throwables += bought;
    }
    std::cout << "    " << throwables << " throwables, " << primaries << " primaries, " << armor << " armor, " << pistols << " better pistols for 40 bots\n";
    CHECK(armor > 5);
    CHECK(pistols > 0);
}

TEST("bots buy anew in every round, and only once") {
    Match match;
    auto& bob = match.defender("Bob");
    std::vector<fake::Actor*> bots;
    for (int n = 0; n < 5; ++n) bots.push_back(&match.bot(TeamEnum::Attacker));
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    for (int round = 0; round < 3; ++round) {
        bob.pos = UNDERGROUND;
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        std::vector<std::map<std::string, int>> bought;
        for (auto* bot : bots) {
            auto& loadout = LoadoutManager::getLoadout(*bot);
            CHECK(loadout.primary.has_value() == (round > 0)); // whatever it had before
            if (round == 2) CHECK(loadout.armorTier != ArmorTier::None || LoadoutManager::getThrowableTotal(*bot) == THROWABLE_TOTAL_LIMIT || *loadout.primary == "awp");
            bought.push_back(loadout.throwables);
        }
        fake::ticks(5 * SECOND);
        for (std::size_t i = 0; i < bots.size(); ++i) CHECK(LoadoutManager::getLoadout(*bots[i]).throwables == bought[i]);
        fake::hurt(bob, nullptr, 1000);
        CHECK(runUntil("bombplant.roundend", 3 * SECOND));
        fake::respawn(bob);
        CHECK(runUntil("bombplant.preroundstart", 20 * SECOND));
    }
}

// The first shot is accurate in any stance, so it only helps in a spray that does not fit the enemy any more. Now and then:
// who crouches is easy to hit.
TEST("bots crouch now and then to shoot from afar, but not when they could not see over something then") {
    struct Case {
        char const* gun;
        double      distance, wall;
        bool        crouches;
    };
    for (auto const& [gun, distance, wall, crouches] : {
             Case{"ak47", 18, 0, true}, Case{"usp_s", 18, 0, true}, Case{"ak47", 4, 0, false}, Case{"sg200", 5, 0, false},
             Case{"m249", 18, 0, false}, // crouching hardly helps it
             Case{"ak47", 18, 1.45, false}, // it sees her head over the wall
         }) {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
        BotBrain::setActive(true);
        ann.pos = UNDERGROUND;
        fake::ticks(8 * SECOND);
        if (std::string(gun) == "usp_s") {
            LoadoutManager::clearPrimary(bot);
            CHECK(!LoadoutManager::setSecondaryFree(bot, gun));
        } else CHECK(!LoadoutManager::setPrimaryFree(bot, gun));
        takeGrenades(bot);
        if (wall > 0) fake::world().walls.push_back(box(131, 86, -10, 132, 86 + wall, 20));
        int crouched = 0, shots = 0;
        for (int i = 0; i < 20 * SECOND; ++i) {
            ann.pos    = math::v3(130.5 + distance, 86, 3.5);
            ann.health = 1000;
            bot.pos    = math::v3(130.5, 86, 3.5);
            if (i < 4) fake::aimAt(bot, ann.pos);
            if (auto held = ActorManager::getActor(bot.inventory[0]); held && held->ammo < 5) held->ammo = held->config.magazine.ammo; // else it takes the pistol
            fake::ticks();
            crouched += bot.sneaking;
            shots    += isUsingItem(bot);
        }
        CHECK(shots > 2);
        if (crouches) {
            CHECK(crouched > 2 * SECOND);
            CHECK(crouched < 18 * SECOND);
        } else {
            CHECK_EQ(crouched, 0);
        }
        ann.pos = UNDERGROUND;
        fake::ticks(2 * SECOND);
        CHECK(!bot.sneaking);
    }
}

namespace {
// A bot and somebody it fights, on the open ground of map 0.
struct Duel : Match {
    fake::Actor& ann = attacker("Ann");
    fake::Actor& it  = bot(TeamEnum::Defender);
    fake::Actor& bob = defender("Bob"); // a person, out of the way
    Vec3         start;

    explicit Duel(char const* gun, bool pistol = false) {
        begin(GameModeEnum::Deathmatch, "deathmatch.action");
        BotBrain::setActive(true);
        ann.pos = bob.pos = UNDERGROUND;
        learnMap();
        fake::ticks(8 * SECOND); // it has chosen a gun itself, and nobody is invincible any more
        arm(gun, pistol);
        fake::ticks(2 * SECOND);
    }
    void arm(char const* gun, bool pistol) {
        LoadoutManager::getLoadout(it).throwables.clear();
        if (pistol) {
            LoadoutManager::clearPrimary(it);
            CHECK(!LoadoutManager::setSecondaryFree(it, gun));
        } else CHECK(!LoadoutManager::setPrimaryFree(it, gun));
        LoadoutManager::applyCurrentHotbar(it);
        fake::select(it, mSlot = pistol ? 1 : 0);
    }
    // Ann does not die and stands `distance` blocks in front of the bot.
    void fight(Vec3 const& from, double distance, int ticks, auto&& eachTick) {
        start = from;
        for (int i = 0; i < ticks; ++i) {
            ann.pos    = math::add(from, math::v3(distance, 0, 0));
            ann.health = ann.maxHealth = 1000;
            if (i < 4) {
                it.pos = from;
                fake::aimAt(it, ann.pos);
            }
            fake::ticks();
            eachTick();
        }
    }
    GunActor& gun() { return *ActorManager::getActor(it.inventory[mSlot]); }

private:
    int mSlot = 0;
};
Vec3 const OPEN = math::v3(135.5, 86, 5.5);
} // namespace

TEST("bots walk to and fro in a fight, near more than from afar, and stay about where it began") {
    int    walked[2] = {}, turns = 0;
    double farthest  = 0;
    for (bool far : {false, true}) {
        Duel duel("m4a4");
        Vec3 last = OPEN;
        int  side = 0;
        duel.fight(OPEN, far ? 30 : 5, 20 * SECOND, [&] {
            Vec3 step = math::sub(duel.it.pos, last);
            last      = duel.it.pos;
            if (math::length(step) < 0.01) return;
            ++walked[far];
            int now = step.z > 0.05 ? 1 : step.z < -0.05 ? -1 : side;
            turns  += now != side;
            side    = now;
            farthest = std::max(farthest, math::distance(duel.it.pos, OPEN));
        });
    }
    std::cout << "    walks " << walked[0] / 4 << " % of the time, from afar " << walked[1] / 4 << " %; " << turns << " turns, up to " << farthest << " blocks away\n";
    CHECK(farthest < 5.5);
    CHECK(walked[0] > 6 * SECOND);
    CHECK(walked[1] < walked[0] * 3 / 4);
    CHECK(turns > 10);
}

TEST("bots do not step off a ledge, into a fire or into a teammate in a fight") {
    // On a wall of three blocks, 5 blocks above the ground.
    {
        Match match;
        auto& walls = fake::world().walls;
        for (int i = 0; i < 5; ++i) walls.push_back(box(128 + i, 86, 4, 129 + i, 87 + i, 7));
        walls.push_back(box(133, 86, 4, 150, 91, 7));
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
        BotBrain::setActive(true);
        ann.pos = UNDERGROUND;
        match.learnMap();
        fake::ticks(8 * SECOND);
        LoadoutManager::setPrimaryFree(bot, "m4a4");
        takeGrenades(bot);
        int walked = 0;
        for (int i = 0; i < 30 * SECOND; ++i) {
            ann.pos    = math::v3(141.5, 91, 5.5);
            ann.health = ann.maxHealth = 1000;
            if (i < 4) bot.pos = math::v3(137.5, 91, 5.5), fake::aimAt(bot, ann.pos);
            fake::ticks();
            walked += bot.walksTo.has_value();
            CHECK(bot.pos.z > 4 && bot.pos.z < 7);
            if (bot.walksTo && i > SECOND) CHECK_EQ(bot.walksTo->y, 91.0f);
        }
        CHECK(walked > 0);
    }
    Duel  duel("m4a4");
    auto& bob  = duel.bob;
    int   near = 0;
    bob.pos = math::add(OPEN, math::v3(0, 0, 2.5));
    duel.fight(OPEN, 5, 30 * SECOND, [&] {
        bob.pos    = math::add(OPEN, math::v3(0, 0, 2.5));
        bob.health = bob.maxHealth;
        if (AreaEffectSystem::burningPlaces(0).empty())
            AreaEffectSystem::createFireArea({.dimension = 0, .origin = math::add(OPEN, math::v3(0, 0, -4)), .duration = 40 * SECOND, .radius = 2, .damageInterval = 10, .damagePerTick = 1});
        near += math::distance(duel.it.pos, bob.pos) < 0.9;
    });
    CHECK_EQ(near, 0);
    CHECK_EQ(duel.it.health, duel.it.maxHealth);
}

TEST("bots spray when somebody is near, and from afar only as long as the shots still hit") {
    struct Seen {
        double hottest = 0; // of a shot
        double coolest = 1; // of a first shot, the hottest of them
        int    shots = 0, bursts = 0;
    };
    auto watch = [](char const* gun, bool pistol, double distance) {
        Duel duel(gun, pistol);
        Seen seen{.coolest = 0};
        int  ammo = duel.gun().ammo;
        double heat = 0;
        bool held = false;
        duel.fight(OPEN, distance, 30 * SECOND, [&] {
            auto& actor = duel.gun();
            if (actor.ammo < ammo) {
                seen.shots  += ammo - actor.ammo;
                seen.hottest = std::max(seen.hottest, heat);
                if (!held) ++seen.bursts, seen.coolest = std::max(seen.coolest, heat);
            }
            held = isUsingItem(duel.it);
            ammo = actor.ammo;
            if (ammo < 5) actor.ammo = ammo = actor.config.magazine.ammo;
            heat = actor.heat();
        });
        std::cout << "    " << gun << " at " << distance << ": " << (double)seen.shots / std::max(1, seen.bursts) << " shots at once, up to heat " << seen.hottest << ", begins below " << seen.coolest << "\n";
        return seen;
    };
    auto near = watch("ak47", false, 5), middle = watch("ak47", false, 15), far = watch("ak47", false, 30);
    CHECK(near.hottest > 0.95);
    CHECK((double)near.shots / near.bursts > (double)middle.shots / middle.bursts);
    CHECK((double)middle.shots / middle.bursts > (double)far.shots / far.bursts);
    CHECK(far.hottest < 0.95); // crouching
    CHECK(far.coolest < 0.5);
    // A pistol is not clicked faster than it settles, unless they are very near.
    CHECK(watch("usp_s", true, 4).hottest > 0.3);
    CHECK(watch("usp_s", true, 15).hottest < 0.5);
    CHECK(watch("deagle", true, 15).hottest < 0.6);
}

TEST("bots pull down against the spray, but not perfectly") {
    Duel   duel("ak47");
    double height[2] = {}; // of its aim above the chest in degrees, in the first shots and in a spray
    int    count[2]  = {};
    duel.fight(OPEN, 10, 200 * SECOND, [&] {
        auto& gun = duel.gun();
        if (gun.ammo < 5) gun.ammo = 30;
        bool sprays = gun.heat() > 0.8;
        if (duel.it.sneaking || (!sprays && gun.heat() > 0.15)) return;
        Vec3   chest = math::lerp(duel.ann.pos, headLocation(duel.ann), 0.7);
        double level = std::asin(math::normalize(math::sub(chest, headLocation(duel.it))).y) * 57.3;
        height[sprays] += std::asin(viewDirection(duel.it).y) * 57.3 - level;
        ++count[sprays];
    });
    CHECK(count[0] > SECOND);
    CHECK(count[1] > SECOND);
    double down = height[0] / count[0] - height[1] / count[1], up = BulletSystem::middleOfFan(duel.gun().config.sprayFan->most);
    std::cout << "    pulls " << 100 * down / up << " % of it down\n";
    CHECK(down > 0.15 * up);
    CHECK(down < 0.9 * up);
}

TEST("bots do not pull down for a pistol they only click once it has settled") {
    for (auto const* gun : {"deagle", "usp_s"}) {
        Duel   duel(gun, true);
        int    ammo = duel.gun().ammo, shots = 0;
        double height = 0, aim = 0; // of the aim above the chest, in degrees
        duel.fight(OPEN, 15, 200 * SECOND, [&] {
            auto& actor = duel.gun();
            if (actor.ammo < ammo) height += aim, ++shots;
            if (actor.ammo < 3) actor.ammo = actor.config.magazine.ammo;
            ammo       = actor.ammo;
            Vec3 chest = math::lerp(duel.ann.pos, headLocation(duel.ann), 0.7);
            aim = (std::asin(viewDirection(duel.it).y) - std::asin(math::normalize(math::sub(chest, headLocation(duel.it))).y)) * 57.3;
        });
        std::cout << "    " << gun << ": " << shots << " shots, " << height / std::max(1, shots) << " degrees above the chest\n";
        CHECK(shots > 50);
        CHECK(height / shots > -0.2); // now and then it aims at the head
    }
}

TEST("bots with a sniper rifle walk only between the shots") {
    Duel duel("ssg08");
    Vec3 last = OPEN;
    int  ammo = duel.gun().ammo, still = 0, shots = 0, walked = 0;
    duel.fight(OPEN, 20, 40 * SECOND, [&] {
        auto& gun = duel.gun();
        if (gun.ammo < ammo) {
            ++shots;
            CHECK(still >= 6); // until the behavior pack counts it as standing
        }
        if (gun.ammo < 2) gun.ammo = gun.config.magazine.ammo;
        ammo    = gun.ammo;
        still   = math::distance(duel.it.pos, last) > 0.01 ? 0 : still + 1;
        walked += still == 0;
        last    = duel.it.pos;
    });
    CHECK(shots > 8);
    CHECK(walked > 0);
}

TEST("bots walk as slowly as a person while they hold the trigger of an automatic gun") {
    for (auto [gun, pace] : {std::pair{"ak47", 0.75}, std::pair{"ump45", 0.85}, std::pair{"m4a4", 0.80}, std::pair{"p90", 0.90}, std::pair{"m249", 0.60}}) {
        Duel duel(gun);
        int  ticks = 0;
        bool held  = false;
        duel.fight(OPEN, 5, 10 * SECOND, [&] {
            if (duel.gun().ammo < 5) duel.gun().ammo = 25;
            if (!duel.it.walksTo) return;
            bool now = isUsingItem(duel.it); // its feet react in the next tick
            if (std::exchange(held, now) != now) return;
            CHECK_EQ(duel.it.pace, now ? pace : 1.0);
            ticks += now;
        });
        CHECK(ticks > 10);
    }
}

TEST("bots reload behind something when it is near, and come back") {
    int hidden = 0, reloaded = 0, back = 0;
    constexpr int RUNS = 10;
    for (int run = 0; run < RUNS; ++run) {
        Match match;
        fake::world().walls.push_back(box(137, 86, 7, 138, 90, 11));
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
        BotBrain::setActive(true);
        ann.pos = UNDERGROUND;
        match.learnMap();
        fake::ticks(8 * SECOND);
        LoadoutManager::setPrimaryFree(bot, "m4a4");
        takeGrenades(bot);
        auto gun = ActorManager::getActor(bot.inventory[0]);
        bool hid = false, full = false, seen = false;
        for (int i = 0; i < 15 * SECOND; ++i) {
            ann.pos    = math::v3(155.5, 86, 5.5);
            ann.health = ann.maxHealth = 1000;
            if (i < 4) bot.pos = math::v3(135.5, 86, 5.5), fake::aimAt(bot, ann.pos);
            if (i == 2 * SECOND) gun->ammo = 0;
            fake::ticks();
            bool sees = !isLineBlocked(0, headLocation(bot), headLocation(ann));
            if (i > 2 * SECOND) {
                hid  |= !sees && gun->ammo == 0 && i < 8 * SECOND; // later it hides once more
                full |= hid && gun->ammo == gun->config.magazine.ammo;
                seen |= full && sees;
            }
        }
        hidden += hid, reloaded += full, back += seen;
    }
    std::cout << "    " << hidden << " hid, " << reloaded << " reloaded, " << back << " came back of " << RUNS << "\n";
    CHECK(hidden >= RUNS / 5); // sometimes it finds no place, and reloads where it stands
    CHECK(reloaded >= hidden - 1);
    CHECK(back >= reloaded - 1);
}

TEST("bots reload behind something, but not in a fire") {
    int hidden = 0;
    for (int run = 0; run < 10; ++run) {
        Match match;
        fake::world().walls.push_back(box(137, 86, 7, 138, 90, 11));
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
        BotBrain::setActive(true);
        ann.pos = UNDERGROUND;
        match.learnMap();
        fake::ticks(8 * SECOND);
        LoadoutManager::setPrimaryFree(bot, "m249"); // reloads for long
        takeGrenades(bot);
        auto gun   = ActorManager::getActor(bot.inventory[0]);
        int  still = 0;
        for (int i = 0; i < 8 * SECOND && still < 5; ++i) {
            ann.pos    = math::v3(155.5, 86, 5.5);
            ann.health = ann.maxHealth = 1000;
            if (i < 4) bot.pos = math::v3(135.5, 86, 5.5), fake::aimAt(bot, ann.pos);
            if (i == 2 * SECOND) gun->ammo = 0;
            fake::ticks();
            bool isHidden = i > 2 * SECOND && gun->ammo == 0 && isLineBlocked(0, headLocation(bot), headLocation(ann));
            still         = isHidden && !bot.walksTo ? still + 1 : 0;
        }
        if (still < 5) continue; // it found no place
        ++hidden;
        Vec3 const fire = bot.pos;
        AreaEffectSystem::createFireArea({.dimension = 0, .origin = fire, .duration = 10 * SECOND, .radius = 2, .damageInterval = 10, .damagePerTick = 1});
        int burns = 0;
        for (int i = 0; i < 2 * SECOND; ++i) fake::ticks(), burns += math::distance(bot.pos, fire) < 1.8;
        CHECK(burns < 25);
    }
    CHECK(hidden > 0);
}

TEST("bots take the pistol when there is no ammunition left for the other gun") {
    int shots = 0, hidden = 0;
    for (int run = 0; run < 6; ++run) {
        Match match;
        fake::world().walls.push_back(box(137, 86, 7, 138, 90, 11));
        makeBombSite(180, 30);
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(!LoadoutManager::setPrimaryFree(bot, "m4a4"));
        CHECK(!LoadoutManager::setSecondaryFree(bot, "usp_s"));
        takeGrenades(bot);
        auto gun = ActorManager::getActor(bot.inventory[0]), pistol = ActorManager::getActor(bot.inventory[1]);
        gun->ammo = gun->storageAmmo = 0;
        for (int i = 0; i < 8 * SECOND; ++i) {
            ann.pos    = math::v3(150.5, 86, 5.5);
            ann.health = ann.maxHealth = 1000;
            if (i < 4) bot.pos = math::v3(135.5, 86, 5.5), fake::aimAt(bot, ann.pos);
            int before = pistol->ammo;
            fake::ticks();
            shots  += pistol->ammo < before;
            if (pistol->ammo < 5) pistol->ammo = 12; // no reason to hide
            hidden += isLineBlocked(0, headLocation(bot), headLocation(ann));
        }
    }
    CHECK(shots > 6 * 8);
    CHECK(hidden < 6 * SECOND / 2); // a step aside
}

TEST("bots shoot on as soon as the spray has settled, and change to the pistol at once") {
    Duel duel("ak47");
    int  settled = 0, most = 0, shots = 0, ammo = duel.gun().ammo;
    duel.fight(OPEN, 30, 60 * SECOND, [&] {
        auto& gun = duel.gun();
        if (gun.ammo < 5) gun.ammo = ammo = 30;
        shots  += gun.ammo < ammo;
        ammo    = gun.ammo;
        settled = isUsingItem(duel.it) || gun.heat() > 0 || shots == 0 ? 0 : settled + 1;
        most    = std::max(most, settled);
    });
    std::cout << "    " << shots << " shots in a minute, waits up to " << most << " ticks after it has settled\n";
    CHECK(shots > 60);
    CHECK(most <= 10);

    int slowest = 0;
    for (int run = 0; run < 10; ++run) {
        Duel near("ak47");
        CHECK(!LoadoutManager::setSecondaryFree(near.it, "usp_s"));
        int since = -1, pistol = -1;
        near.fight(OPEN, 5, 5 * SECOND, [&] {
            if (since >= 0) ++since;
            if (since < 0 && isUsingItem(near.it)) near.gun().ammo = 0, since = 0; // just pressed
            if (pistol < 0 && ActorManager::getActor(near.it.inventory[1])->ammo < 12) pistol = since;
        });
        CHECK(pistol > 0);
        slowest = std::max(slowest, pistol);
    }
    std::cout << "    the pistol shoots " << slowest << " ticks after the magazine was empty\n";
    CHECK(slowest < 22);
}

TEST("bots are about as dangerous as in 1.0.3") {
    // Seconds until somebody with 40 health who walks to and fro is dead. 1.0.3 with the spray of 1.0.4: 1.5, 2.2, 4.2.
    for (auto [distance, least, most] : {std::tuple{5.0, 1.4, 2.3}, std::tuple{12.0, 1.8, 3.2}, std::tuple{30.0, 2.6, 5.5}}) {
        constexpr int RUNS = 60;
        double        sum  = 0;
        Duel          duel("ak47");
        for (int run = 0; run < RUNS; ++run) {
            duel.ann.pos = UNDERGROUND;
            fake::ticks(4 * SECOND);
            duel.arm("ak47", false);
            fake::ticks(2 * SECOND);
            duel.it.pos     = OPEN;
            duel.ann.health = duel.ann.maxHealth = 1000;
            int    ticks = 0, side = 1, left = 6;
            double z     = 0;
            for (; ticks < 20 * SECOND && duel.ann.health > 960; ++ticks) {
                if (--left <= 0 || std::abs(z + side * 0.2) > 3) side = -side, left = 8 + (int)(math::random() * 14);
                z           += side * 0.2;
                duel.ann.pos = math::add(OPEN, math::v3(distance, 0, z));
                if (ticks < 4) fake::aimAt(duel.it, duel.ann.pos);
                fake::ticks();
            }
            sum += (double)ticks / SECOND;
        }
        std::cout << "    " << distance << " blocks: " << sum / RUNS << " s\n";
        CHECK(sum / RUNS > least);
        CHECK(sum / RUNS < most);
    }
}

TEST("bots throw a grenade to where an enemy has gone out of sight, but not at a teammate") {
    for (bool teammate : {false, true}) {
        int throws = 0;
        for (auto type : {"fragmentation", "incendiary_grenade", "flashbang"}) {
            Match match;
            auto& ann = match.attacker("Ann");
            auto& bob = match.defender("Bob");
            auto& bot = match.bot(TeamEnum::Defender);
            match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
            BotBrain::setActive(true);
            ann.pos = bob.pos = UNDERGROUND;
            match.learnMap();
            fake::ticks(8 * SECOND);
            CHECK(!LoadoutManager::setPrimaryFree(bot, "ak47"));
            giveGrenade(bot, type);
            Vec3 const seen = math::v3(150.5, 86, 3.5);
            fake::world().walls.push_back(box(149, 86, 5, 150, 90, 12));
            Grenades grenades;
            for (int i = 0; i < 1 * SECOND; ++i) {
                bot.pos    = math::v3(135.5, 86, 3.5);
                ann.pos    = seen;
                ann.health = 1000;
                if (i < 4) fake::aimAt(bot, ann.pos);
                if (teammate) bob.pos = math::v3(152.5, 86, 1.5), fake::aimAt(bob, ann.pos);
                grenades.ticks();
            }
            ann.pos = UNDERGROUND;
            CHECK_EQ(grenades.thrown.size(), 0u);
            int ticks = 5 * SECOND;
            for (; ticks > 0 && grenades.thrown.empty(); --ticks) grenades.ticks();
            Vec3 const from = bot.pos;
            grenades.ticks(22); // the fuse is longer
            if (grenades.count("fragmentation") > 0) CHECK(math::distance(bot.pos, from) < 0.5);
            grenades.ticks(ticks);
            throws += grenades.count(type);
            if (!grenades.thrown.empty()) CHECK(math::distance(grenades.thrown[0].last, seen) < 4.5);
            CHECK_EQ(bot.health, bot.maxHealth); // nor does it walk into its own
        }
        CHECK_EQ(throws, teammate ? 0 : 3);
    }
}

TEST("bots do not throw a grenade at an enemy who has died") {
    for (int time = 0; time < 6; ++time) {
        int  delay = time % 3; // they look about every third tick
        bool hides = time >= 3;
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
        BotBrain::setActive(true);
        ann.pos = UNDERGROUND;
        match.learnMap();
        fake::ticks(8 * SECOND);
        CHECK(!LoadoutManager::setPrimaryFree(bot, "ak47"));
        giveGrenade(bot, "flashbang");
        Grenades grenades;
        for (int i = 0; i < 1 * SECOND + delay; ++i) {
            bot.pos    = math::v3(135.5, 86, 3.5);
            ann.pos    = math::v3(150.5, 86, 3.5);
            ann.health = 1000;
            if (i < 4) fake::aimAt(bot, ann.pos);
            grenades.ticks();
        }
        if (hides) ann.pos = UNDERGROUND, grenades.ticks(4); // and is killed there by somebody else
        fake::hurt(ann, &bot.player(), 2000);
        grenades.ticks(4 * SECOND);
        CHECK_EQ(grenades.thrown.size(), 0u);
    }
}

TEST("bots do not throw the grenade when an enemy comes in sight") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
    BotBrain::setActive(true);
    ann.pos = UNDERGROUND;
    match.learnMap();
    fake::ticks(8 * SECOND);
    CHECK(!LoadoutManager::setPrimaryFree(bot, "ak47"));
    giveGrenade(bot, "fragmentation");
    Grenades grenades;
    auto     show = [&](Vec3 const& place) {
        for (int i = 0; i < 1 * SECOND; ++i) {
            ann.pos    = place;
            ann.health = 1000;
            if (i < 4) fake::aimAt(bot, ann.pos);
            grenades.ticks();
        }
    };
    bot.pos = math::v3(135.5, 86, 3.5);
    show(math::v3(150.5, 86, 3.5));
    ann.pos = UNDERGROUND;
    bool holds = false;
    for (int i = 0; i < 5 * SECOND && !holds; ++i) {
        grenades.ticks();
        holds = isUsingItem(bot) && bot.slot == 6;
    }
    CHECK(holds);
    show(math::add(bot.pos, math::v3(12, 0, 0)));
    CHECK_EQ(grenades.thrown.size(), 0u);
    CHECK_EQ(typeOf(bot.inventory[6]), "xblockfire:fragmentation_item");
    CHECK(bot.slot == 0);
}

TEST("bots smoke the C4 before they defuse it, and attack somebody who defuses it") {
    {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = UNDERGROUND;
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        match.learnMap();
        giveGrenade(bot, "smoke_grenade");
        auto&    c4 = match.plant(ann, 165, 5, [&] { bot.pos = math::v3(140.5, 86, 5.5); });
        Grenades grenades;
        for (int i = 0; i < 40 * SECOND && MatchStats::get(bot.name).defuses == 0; ++i) grenades.ticks();
        CHECK_EQ(MatchStats::get(bot.name).defuses, 1);
        CHECK_EQ(grenades.count("smoke_grenade"), 1);
        if (!grenades.thrown.empty()) CHECK(math::distance(grenades.thrown[0].last, c4.pos) < 4.5);
    }
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bob = match.defender("Bob");
    auto& bot = match.bot(TeamEnum::Attacker);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    bob.pos = ann.pos = UNDERGROUND;
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    match.learnMap();
    giveGrenade(bot, "incendiary_grenade");
    if (!fake::countItems(ann, ItemIds::C4)) LoadoutManager::applyCurrentHotbar(ann);
    auto& planter = fake::countItems(ann, ItemIds::C4) ? ann : bot;
    auto& c4      = match.plant(planter, 165, 5, [&] { if (&planter != &bot) bot.pos = math::v3(150.5, 86, 5.5); });
    fake::world().walls.push_back(box(158, 86, -25, 159, 89, 40)); // it does not see him
    bot.pos = math::v3(150.5, 86, 5.5);
    Grenades grenades;
    fake::select(bob, 3);
    grenades.ticks(5);
    bob.pos = math::add(c4.pos, math::v3(1, 0, 0));
    fake::use(bob);
    for (int i = 0; i < 6 * SECOND && grenades.thrown.empty(); ++i) {
        if (bot.pos.x > 153) bot.pos.x = 150.5f; // right behind the wall it would have to throw too steeply
        grenades.ticks();
    }
    CHECK_EQ(grenades.count("incendiary_grenade"), 1);
}

TEST("bots go round a fire or wait") {
    Match match;
    makeBombSite(178, 5);
    auto& ann = match.defender("Ann");
    auto& bot = match.bot(TeamEnum::Attacker);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    ann.pos = UNDERGROUND;
    fake::world().walls.push_back(box(150, 86, -25, 151, 95, 2)); // a gap of 4 blocks
    fake::world().walls.push_back(box(150, 86, 6, 151, 95, 40));
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    match.learnMap();
    takeGrenades(bot);
    CHECK(match.within(20 * SECOND, [&] { return bot.pos.x > 138; })); // on its way
    CHECK(bot.pos.x < 144);
    AreaEffectSystem::createFireArea({.dimension = 0, .origin = math::v3(150.5, 86, 4), .duration = 7 * SECOND, .radius = 4, .damageInterval = 10, .damagePerTick = 5});
    bot.health = bot.maxHealth;
    fake::ticks(7 * SECOND);
    CHECK_EQ(bot.health, bot.maxHealth);
    CHECK(match.within(20 * SECOND, [&] { return bot.pos.x > 152; }));
}

TEST("bots that rest leave a fire") {
    Match match;
    makeBombSite(150, 5);
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    ann.pos = UNDERGROUND;
    match.learnMap();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    takeGrenades(bot);
    for (int time = 0; time < 4; ++time) {
        fake::ticks(1 * SECOND);
        int still = 0;
        CHECK(match.within(40 * SECOND, [&] { return (still = bot.walksTo ? 0 : still + 1) >= 5; }));
        Vec3 const fire = bot.pos;
        AreaEffectSystem::createFireArea({.dimension = 0, .origin = fire, .duration = 4 * SECOND, .radius = 4, .damageInterval = 10, .damagePerTick = 1});
        fake::ticks(60);
        CHECK(math::distance(bot.pos, fire) > 3.8);
        float health = bot.health;
        fake::ticks(12);
        CHECK_EQ(bot.health, health); // not right beside it either
    }
}

TEST("bots leave a dead end through the fire") {
    Match match;
    makeBombSite(178, 5);
    fake::world().walls.push_back(box(135, 86, 1, 156, 95, 2));
    fake::world().walls.push_back(box(135, 86, 5, 156, 95, 6));
    fake::world().walls.push_back(box(155, 86, 1, 156, 95, 6));
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    ann.pos = UNDERGROUND;
    match.learnMap();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    takeGrenades(bot);
    bot.pos = math::v3(154.5, 86, 3.5);
    AreaEffectSystem::createFireArea({.dimension = 0, .origin = math::v3(150.5, 86, 3.5), .duration = 7 * SECOND, .radius = 4, .damageInterval = 10, .damagePerTick = 1});
    CHECK(match.within(4 * SECOND, [&] { return bot.pos.x < 146; }));
}

namespace {
// Two bomb sites far from each other, and a wall between them.
struct TwoSites : Match {
    Vec3 const west = math::v3(127.5, 86, 6.5), east = math::v3(181.5, 86, 6.5);
    TwoSites() {
        makeBombSite(126, 5);
        makeBombSite(180, 5);
        fake::world().walls.push_back(box(154, 86, -25, 155, 95, 30));
    }
    // One who fights at this place, for some seconds. Nobody is really there.
    void fight(fake::Actor& teammate, std::vector<fake::Actor*> const& enemies, Vec3 const& place, int seconds, auto eachTick) {
        for (int i = 0; i < seconds * SECOND; ++i) {
            teammate.pos = place;
            teammate.health = 1000;
            if (i % 10 == 0) for (auto* enemy : enemies) hit(*enemy, teammate);
            fake::ticks();
            eachTick();
        }
    }
};
} // namespace

TEST("bots that defend the other site come to help, but not more of them than are needed") {
    struct Case {
        int enemies, bots;
        int come; // at least; exactly when nobody or all of them
    };
    for (auto const& [enemies, bots, come] : {Case{1, 2, 1}, Case{1, 1, 0}, Case{2, 1, 1}, Case{3, 4, 3}}) {
        TwoSites match;
        auto&    bob = match.defender("Bob");
        std::vector<fake::Actor*> attackers, defenders;
        for (int i = 0; i < enemies; ++i) attackers.push_back(&match.attacker("Ann" + std::to_string(i)));
        for (int i = 0; i < bots; ++i) defenders.push_back(&match.bot(TeamEnum::Defender));
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        for (auto* one : attackers) one->pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        bob.pos = UNDERGROUND;
        for (auto* bot : defenders) takeGrenades(*bot);
        fake::ticks(20 * SECOND); // all of them are at their sites
        // Bob fights at the site where fewer bots are.
        int  atWest  = (int)std::ranges::count_if(defenders, [](auto* bot) { return bot->pos.x < 154; });
        bool west    = atWest * 2 < bots || (atWest * 2 == bots && bots > 1);
        auto isThere = [&](fake::Actor* bot) { return (bot->pos.x < 154) == west; };
        int  before  = (int)std::ranges::count_if(defenders, isThere);
        for (auto* one : attackers) one->pos = UNDERGROUND;
        match.fight(bob, attackers, west ? match.west : match.east, 18, [] {});
        int after = (int)std::ranges::count_if(defenders, isThere);
        std::cout << "    " << enemies << " enemies: " << before << " of " << bots << " bots there, then " << after << "\n";
        if (come == 0) CHECK_EQ(after, 0);
        else CHECK(after >= std::min(come, bots));
        if (enemies == 1 && before <= 1) CHECK(after <= 1);
    }
}

TEST("bots of the attackers help a teammate in a fight nearby") {
    int helped = 0;
    for (int i = 0; i < 6; ++i) {
        TwoSites match;
        auto& ann = match.attacker("Ann");
        auto& dee = match.defender("Dee");
        auto& bot = match.bot(TeamEnum::Attacker);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        dee.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        ann.pos = UNDERGROUND;
        takeGrenades(bot);
        fake::ticks(12 * SECOND);
        if (fake::countItems(bot, ItemIds::C4)) continue;
        bool   west  = bot.pos.x < 154;
        Vec3   place = math::v3(west ? 145.5 : 163.5, 86, 30.5);
        double nearest = 1000;
        match.fight(ann, {&dee}, place, 16, [&] { nearest = std::min(nearest, (double)math::distance(bot.pos, place)); });
        helped += nearest < 9;
        CHECK(nearest < 9);
    }
    CHECK(helped > 0);
}

TEST("bots go on to the fight of one teammate, even if another one fights somewhere else") {
    TwoSites match;
    auto& ann = match.attacker("Ann");
    auto& eve = match.attacker("Eve");
    auto& bob = match.defender("Bob");
    auto& cid = match.defender("Cid");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    ann.pos = eve.pos = UNDERGROUND;
    match.learnMap();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    takeGrenades(bot);
    bot.pos = math::v3(154.5, 86, 35.5); // between the two
    bool reached = false;
    for (int i = 0; i < 20 * SECOND && !reached; ++i) {
        cid.pos    = match.east;
        cid.health = 1000;
        if (i % 10 == 0) hit(eve, cid);
        bob.pos    = match.west;
        bob.health = 1000;
        if (i % 10 == 0) hit(ann, bob);
        fake::ticks();
        reached = math::distance(bot.pos, bob.pos) < 9 || math::distance(bot.pos, cid.pos) < 9;
    }
    CHECK(reached);
}

TEST("bots smoke the site they are about to enter, one of them for all") {
    Match match;
    makeBombSite(180, 5);
    auto& ann = match.defender("Ann");
    fake::Actor* bots[] = {&match.bot(TeamEnum::Attacker), &match.bot(TeamEnum::Attacker), &match.bot(TeamEnum::Attacker)};
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    ann.pos = UNDERGROUND;
    match.learnMap();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    for (auto* bot : bots) {
        giveGrenade(*bot, "smoke_grenade");
        bot->pos = math::v3(145.5, 86, 6.5);
    }
    Grenades grenades;
    grenades.ticks(14 * SECOND);
    CHECK_EQ(grenades.count("smoke_grenade"), 1);
    if (!grenades.thrown.empty()) CHECK(math::distance(grenades.thrown[0].last, math::v3(181.5, 86, 6.5)) < 6);
}

TEST("bots do not walk into the blast of a teammate, and do not stop to throw when there is little time") {
    Match match;
    makeBombSite(180, 5);
    auto& ann = match.attacker("Ann");
    auto& eve = match.defender("Eve");
    auto& bot = match.bot(TeamEnum::Attacker);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    ann.pos = eve.pos = UNDERGROUND;
    match.learnMap();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    takeGrenades(bot);
    CHECK(match.within(20 * SECOND, [&] { return bot.pos.x > 145 && bot.walksTo; }));
    Vec3 const at = math::add(bot.pos, math::v3(9, 0, 0));
    BotGrenades::thrown(ann, {"fragmentation", at, 3});
    double nearest = 1000;
    for (int i = 0; i < 30; ++i) fake::ticks(), nearest = std::min(nearest, (double)math::distance(bot.pos, at));
    CHECK(nearest > 8);
    CHECK(match.within(10 * SECOND, [&] { return bot.pos.x > at.x; }));

    for (bool late : {false, true}) {
        Match other;
        auto& cid = other.attacker("Cid");
        auto& dee = other.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        other.begin(GameModeEnum::BombPlant, "bombplant.buying");
        cid.pos = UNDERGROUND;
        other.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        takeGrenades(dee);
        other.plant(cid, 165, 5, [&] { dee.pos = UNDERGROUND; });
        while (late && PhaseManager::getPhase().currentTick() > 280) dee.pos = UNDERGROUND, fake::ticks();
        giveGrenade(dee, "smoke_grenade");
        dee.pos = math::v3(148.5, 86, 5.5);
        Grenades grenades;
        grenades.ticks(8 * SECOND);
        CHECK_EQ(grenades.count("smoke_grenade"), late ? 0 : 1);
    }
}

namespace {
// The C4 lies at 150, 5, a person has just defused it, and a bot stands behind a wall where nobody sees it.
struct Defused : Match {
    fake::Actor &ann = attacker("Ann"), &cid = defender("Cid");
    fake::Actor& bot;
    explicit Defused(TeamEnum team) : bot(Match::bot(team)) {
        fake::world().walls.push_back(box(140, 86, -4, 141, 95, 12));
        makeBombSite(180, 5);
        BotBrain::setActive(true);
        begin(GameModeEnum::BombPlant, "bombplant.buying");
        cid.pos = UNDERGROUND;
        learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        takeGrenades(bot);
        auto stays = [&] { bot.pos = math::v3(136.5, 86, 5.5); };
        Vec3 place = plant(ann, 150, 5, stays).pos;
        cid.pos    = place;
        fake::select(cid, 3);
        for (int i = 0; i < 1 * SECOND; ++i) stays(), fake::ticks();
        fake::use(cid);
        CHECK(within(8 * SECOND, [&] {
            stays();
            return MatchStats::get("Cid").defuses == 1;
        }));
        fake::release(cid);
        cid.pos = ann.pos = UNDERGROUND;
        (team == TeamEnum::Attacker ? cid : ann).pos = place;
    }
};
} // namespace

TEST("bots go on fighting after the C4 has been defused, until the next round") {
    for (auto team : {TeamEnum::Attacker, TeamEnum::Defender}) {
        Defused match(team);
        auto&   enemy  = team == TeamEnum::Attacker ? match.cid : match.ann;
        float   health = enemy.health;
        CHECK(match.within(130, [&] { return enemy.health < health; }));
        CHECK_EQ(phase(), "bombplant.roundend");
        CHECK(runUntil("bombplant.buying", 10 * SECOND));
        fake::ticks(5);
        Vec3 place = match.bot.pos;
        fake::ticks(3 * SECOND);
        CHECK(math::distance(match.bot.pos, place) < 0.1);
    }
}

TEST("bots that have defused the C4 turn to an enemy at once") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    match.plant(ann, 150, 5);
    CHECK(match.within(40 * SECOND, [&] { return MatchStats::get(bot.name).defuses == 1; }));
    Vec3 view = viewDirection(bot);
    view.y    = 0;
    ann.pos   = math::add(bot.pos, math::scale(math::normalize(view), 6));
    float health = ann.health;
    CHECK(match.within(3 * SECOND, [&] { return ann.health < health; }));
    CHECK(bot.slot != 3);
}

TEST("bots rest after a round when nobody is left to fight, and after the match") {
    {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        ann.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(match.within(20 * SECOND, [&] { return bool(bot.walksTo); }));
        fake::hurt(ann, nullptr, 2000);
        CHECK(runUntil("bombplant.roundend", 2 * SECOND));
        fake::ticks(5);
        Vec3 place = bot.pos;
        fake::ticks(4 * SECOND);
        CHECK(math::distance(bot.pos, place) < 0.1);
    }
    Defused match(TeamEnum::Attacker);
    setVariable("defender_score", BombPlantConfig::rules().winningScore);
    match.cid.pos = UNDERGROUND;
    CHECK(runUntil("bombplant.gameover", 2 * SECOND));
    fake::ticks(5);
    match.cid.pos = math::add(match.bot.pos, math::v3(3, 0, 0));
    Vec3  place   = match.bot.pos;
    float health  = match.cid.health;
    fake::ticks(4 * SECOND);
    CHECK_EQ(match.cid.health, health);
    CHECK(math::distance(match.bot.pos, place) < 0.1);
}

TEST("bots do not plant any more when the round is decided") {
    Match match;
    makeBombSite(150, 5);
    auto& eve = match.defender("Eve");
    auto& bot = match.bot(TeamEnum::Attacker);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.action");
    eve.pos = UNDERGROUND;
    CHECK(match.within(40 * SECOND, [&] {
        auto work = C4Manager::getHandler().work();
        return work && work->ticksLeft <= 25;
    }));
    fake::hurt(eve, nullptr, 2000);
    CHECK(runUntil("bombplant.roundend", 2 * SECOND));
    fake::ticks(2 * SECOND);
    CHECK(fake::ofType(EntityIds::PlantedC4).empty());
    CHECK_EQ(fake::countItems(bot, ItemIds::C4), 1);
    CHECK(!isUsingItem(bot));
}

TEST("bots go for the enemies when the time is up, also when they are told to play only then") {
    for (bool later : {false, true}) {
        Match match;
        makeBombSite(180, 5);
        fake::world().walls.push_back(box(140, 86, -4, 141, 95, 12));
        auto& eve = match.defender("Eve");
        auto& bot = match.bot(TeamEnum::Attacker);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        eve.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        takeGrenades(bot);
        if (later) BotBrain::setActive(false);
        eve.pos = later ? math::v3(148.5, 86, 5.5) : math::v3(130.5, 86, 5.5);
        CHECK(match.within(125 * SECOND, [&] {
            bot.pos = math::v3(144.5, 86, 5.5);
            return PhaseManager::isPhaseTransitioning();
        }));
        float health = eve.health;
        if (later) {
            CHECK(runUntil("bombplant.roundend", 1 * SECOND));
            BotBrain::setActive(true);
        }
        CHECK(match.within(130, [&] { return eve.health < health; }));
    }
}

TEST("bots do not let somebody defuse behind smoke: they shoot at the C4 or go there") {
    enum class Case { Clear, Walled, OnlyStands, OnTop };
    int hit = 0;
    // Where a bot could hit him by chance only, he stands as far from the C4 as he may.
    for (auto kind : {Case::Clear, Case::Walled, Case::Clear, Case::Walled, Case::OnlyStands, Case::OnTop}) {
        Match match;
        if (kind == Case::Walled) fake::world().walls.push_back(box(156, 86, -1, 157, 95, 12));
        auto& ann = match.attacker("Ann");
        auto& bob = match.defender("Bob");
        auto& bot = match.bot(TeamEnum::Attacker);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        bob.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        takeGrenades(bot);
        LoadoutManager::setPrimaryFree(bot, "ak47");
        Vec3 const start = kind == Case::OnTop ? math::v3(165.5, 86, 5.5) : math::v3(150.5, 86, 5.5);
        Vec3 const place = match.plant(ann, 165, 5, [&] { bot.pos = start; }).pos;
        ann.pos          = math::v3(125.5, 60, -15.5);
        AreaEffectSystem::createSmoke(0, place, 15 * SECOND);
        fake::select(bob, 3);
        for (int i = 0; i < 1 * SECOND; ++i) bot.pos = start, fake::ticks();
        bob.pos      = math::add(place, kind == Case::OnTop ? math::v3(1.4, 0, 0) : math::v3(0.4, 0, 1.2));
        float health = bob.health;
        if (kind != Case::OnlyStands) fake::use(bob);
        for (int i = 0; i < 6 * SECOND && bob.health == health; ++i) {
            if (kind == Case::OnlyStands || kind == Case::OnTop) bot.pos = start;
            fake::ticks();
            if (kind != Case::Walled || i != 35) continue;
            CHECK(bot.walksTo); // straight there, with the eyes on the C4
            CHECK(angleTo(bot, place) < 5);
        }
        if (kind == Case::OnlyStands) CHECK_EQ(bob.health, health);
        else if (kind == Case::OnTop) CHECK(bob.health < health); // beside it, not at its own feet
        else hit += bob.health < health;
    }
    std::cout << "    hit " << hit << " of 4\n";
    CHECK(hit >= 2);
}

TEST("bots that shoot at the C4 behind smoke turn round when they are hit from behind") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bob = match.defender("Bob");
    auto& cid = match.defender("Cid");
    auto& bot = match.bot(TeamEnum::Attacker);
    BotBrain::setActive(true);
    match.begin(GameModeEnum::BombPlant, "bombplant.buying");
    bob.pos = cid.pos = UNDERGROUND;
    match.learnMap();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    takeGrenades(bot);
    LoadoutManager::setPrimaryFree(bot, "ak47");
    Vec3 const start = math::v3(150.5, 86, 5.5);
    Vec3 const place = match.plant(ann, 165, 5, [&] { bot.pos = start; }).pos;
    ann.pos          = math::v3(125.5, 60, -15.5);
    AreaEffectSystem::createSmoke(0, place, 15 * SECOND);
    fake::select(bob, 3);
    for (int i = 0; i < 1 * SECOND; ++i) bot.pos = start, fake::ticks();
    bob.pos    = place;
    bob.health = 1000;
    fake::use(bob);
    CHECK(match.within(2 * SECOND, [&] { return isUsingItem(bot) && angleTo(bot, place) < 10; }));
    cid.pos = math::v3(138.5, 86, 5.5);
    hit(cid, bot);
    CHECK(match.within(2 * SECOND, [&] { return isUsingItem(bot) && angleTo(bot, cid.pos) < 10; }));
}

TEST("bots go into the smoke to stop a defuser who is near") {
    int stopped = 0;
    constexpr int RUNS = 8;
    for (int run = 0; run < RUNS; ++run) {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bob = match.defender("Bob");
        auto& bot = match.bot(TeamEnum::Attacker);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        bob.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        takeGrenades(bot);
        Vec3 const start = math::v3(157.5, 86, 5.5);
        Vec3 const place = match.plant(ann, 165, 5, [&] { bot.pos = start; }).pos;
        ann.pos          = math::v3(125.5, 60, -15.5);
        AreaEffectSystem::createSmoke(0, place, 15 * SECOND);
        fake::select(bob, 3);
        for (int i = 0; i < 1 * SECOND; ++i) bot.pos = start, fake::ticks();
        bob.pos = math::add(place, math::v3(0.4, 0, 1.2));
        fake::use(bob);
        for (int i = 0; i < 7 * SECOND && MemberManager::isFighting(bob); ++i) fake::ticks();
        stopped += MatchStats::get("Bob").defuses == 0;
    }
    std::cout << "    stopped " << stopped << " of " << RUNS << "\n";
    CHECK(stopped >= RUNS / 2);
}

TEST("bots with a shotgun go to somebody who defuses far away") {
    for (int run = 0; run < 4; ++run) {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bob = match.defender("Bob");
        auto& bot = match.bot(TeamEnum::Attacker);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.buying");
        bob.pos = UNDERGROUND;
        match.learnMap();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(!LoadoutManager::setPrimaryFree(bot, "sg200"));
        takeGrenades(bot);
        Vec3 const start = math::v3(150.5, 86, 5.5);
        Vec3 const place = match.plant(ann, 165, 5, [&] { bot.pos = start; }).pos;
        ann.pos          = math::v3(125.5, 60, -15.5);
        bob.pos          = math::add(place, math::v3(0.4, 0, 1.2));
        bob.health = bob.maxHealth = 1000;
        fake::select(bob, 3);
        fake::ticks(5);
        fake::aimAt(bot, bob.pos);
        fake::use(bob);
        double nearest = 100;
        for (int i = 0; i < 5 * SECOND; ++i) fake::ticks(), nearest = std::min(nearest, math::distance(bot.pos, bob.pos));
        CHECK(nearest < 7);
        CHECK(bob.health < bob.maxHealth);
    }
}

TEST("bots do not shoot blinded or at somebody invincible, and rather take the pistol than reload") {
    Match match;
    auto& ann = match.attacker("Ann");
    auto& bot = match.bot(TeamEnum::Defender);
    match.begin(GameModeEnum::Deathmatch, "deathmatch.action");
    BotBrain::setActive(true);
    ann.pos = UNDERGROUND;
    fake::ticks(8 * SECOND);
    CHECK(!LoadoutManager::setPrimaryFree(bot, "ak47"));
    CHECK(!LoadoutManager::setSecondaryFree(bot, "usp_s")); // reaches her
    int  shots = 0;
    Subs subs;
    subs.add(gameEvents::loudShot(), [&](Player& shooter) { shots += &shooter == &bot.player(); });
    auto face = [&](auto eachTick) {
        shots = 0;
        for (int i = 0; i < 3 * SECOND; ++i) {
            bot.pos    = math::v3(130.5, 86, 0.5);
            ann.pos    = math::v3(142.5, 86, 0.5);
            ann.health = 1000;
            if (i < 4) fake::aimAt(bot, ann.pos);
            eachTick();
            fake::ticks();
        }
        ann.pos = UNDERGROUND;
        fake::ticks(4 * SECOND);
        return shots;
    };
    CHECK_EQ(face([&] { prop::setNative(bot, prop::kFlashGlow, 2); }), 0);
    prop::setNative(bot, prop::kFlashGlow, 0);
    CHECK_EQ(face([&] { InvincibilitySystem::setInvincible(ann, 2); }), 0);
    CHECK(face([] {}) > 0);

    bool empty = false, pistol = false, reloads = false;
    face([&] {
        if (!empty && shots > 0) { // in the middle of the fight
            ActorManager::getActor(bot.inventory[0])->ammo = 0;
            bot.sounds.clear();
            empty = true;
        }
        pistol  |= bot.slot == 1;
        reloads |= empty && !pistol && fake::heard(bot, "xblockfire.reload.ak47");
    });
    CHECK(empty);
    CHECK(pistol);
    CHECK(!reloads);
    subs.clear();
}

TEST("bots that fall to death just before the next round are back in it") {
    for (int later : {0, 3, 5}) {
        Match match;
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        match.begin(GameModeEnum::BombPlant, "bombplant.action");
        fake::hurt(ann, nullptr, 1000); // decides the round
        CHECK(runUntil("bombplant.roundend", 20));
        fake::respawn(ann);
        for (int i = 0; i < 10 * SECOND && !PhaseManager::isPhaseTransitioning(); ++i) fake::ticks();
        CHECK(!bot.deathScreen);
        fake::ticks(later);
        fake::hurt(bot, nullptr, 1000);
        CHECK(runUntil("bombplant.buying", 20));
        fake::ticks(2 * SECOND);
        CHECK(!bot.deathScreen);
        CHECK(MemberManager::isFighting(bot));
        CHECK_EQ(bot.health, bot.maxHealth);
        CHECK(math::distance(bot.pos, fake::world().spawn) > 50);
    }
}
