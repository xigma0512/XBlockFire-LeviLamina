// Test bots that play: the way they find, whom they see, and what they do with the C4.

#include "GameTest.h"

#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/core/bots/BotBrain.h"
#include "xbf/game/core/bots/NavGraph.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

AABB box(double x0, double y0, double z0, double x1, double y1, double z1) { return AABB{math::v3(x0, y0, z0), math::v3(x1, y1, z1)}; }

// A room of 10 x 10 blocks on the ground (y = 86), and the way from its west to its east side.
struct Room {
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
        CHECK(runUntil(phase, 15 * SECOND));
    }
    // Until it is so.
    bool within(int ticks, auto condition) {
        for (; ticks > 0 && !condition(); --ticks) fake::ticks();
        return condition();
    }
    // Takes 2 ms of each tick, so more ticks on a busy computer.
    void learnMap() { CHECK(within(300 * SECOND, [] { return fake::logged("Bots: the map has") > 0; })); }
    // By a person who is under the ground; the C4 lies on it.
    fake::Actor& plant(fake::Actor& ann, int x, int z) {
        fake::world().blocks[{x, 40, z}] = "minecraft:redstone_block";
        ann.pos = math::v3(x + 0.5, 60, z + 0.5);
        fake::select(ann, 3);
        fake::ticks(1 * SECOND);
        fake::use(ann);
        CHECK(runUntil("bombplant.c4planted", 6 * SECOND));
        fake::release(ann);
        auto& c4 = *fake::ofType(EntityIds::PlantedC4)[0];
        c4.pos.y = 86;
        return c4;
    }
};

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
    Room room;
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
    Room room;
    Vec3 const above = math::v3(0.5, 89, 5.5);
    room.walls       = {box(0, 86, 0, 5, 89, 10)};
    CHECK(!room.way(above, room.east).empty());
    CHECK(room.way(room.east, above).empty());
    room.walls = {box(0, 86, 0, 5, 91, 10)};
    CHECK(room.way(math::v3(0.5, 91, 5.5), room.east).empty());
}

TEST("bots find a way: rather where no teammate goes, but also past them when there is no other") {
    Room room;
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

TEST("bots wait for the map to be loaded") {
    Room room;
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
    for (auto [gun, reach] : {std::pair{"sg200", 8.0}, std::pair{"p90", 20.0}, std::pair{"ak47", 40.0}}) {
        CHECK(!LoadoutManager::setPrimaryFree(bot, gun));
        double nearest = 1000;
        for (int i = 0; i < 20 * SECOND; ++i) {
            ann.pos    = math::v3(185.5, 86, 0.5);
            ann.health = ann.maxHealth;
            if (i < 4) { // it looks for enemies every third tick
                bot.pos = math::v3(125.5, 86, 0.5);
                fake::select(bot, 0);
                fake::aimAt(bot, ann.pos);
            }
            fake::ticks();
            if (bot.slot != 0) break; // the magazine is empty; it goes on with the pistol
            nearest = std::min(nearest, math::distance(bot.pos, ann.pos));
        }
        CHECK(nearest < reach + 0.1);
        CHECK(nearest > reach - 3);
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

    cid.pos = UNDERGROUND;
    CHECK(match.within(8 * SECOND, any));
    CHECK(!(holdsC4Item(*bots[0]) && holdsC4Item(*bots[1])));
    CHECK(match.within(8 * SECOND, [] { return phase() == "bombplant.roundend"; }));
    CHECK_EQ(MatchStats::get(bots[0]->name).defuses + MatchStats::get(bots[1]->name).defuses, 1);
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
    bot.pos = math::add(c4.pos, Vec3{6, 0, 0}); // in the same tick a person begins
    cid.pos = c4.pos;
    fake::select(cid, 3);
    fake::ticks(1 * SECOND);
    bot.pos = math::add(c4.pos, Vec3{6, 0, 0});
    fake::use(cid);
    fake::ticks(5);
    CHECK(!holdsC4Item(bot));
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
    fake::hurt(bot, &eve.player(), 1);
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
    for (int time = 0; time < 6; ++time) {
        Match match;
        makeBombSite(130, 5);
        makeBombSite(178, 5);
        auto& ann = match.attacker("Ann");
        auto& bot = match.bot(TeamEnum::Defender);
        BotBrain::setActive(true);
        match.begin(GameModeEnum::BombPlant, "bombplant.action");
        ann.pos = UNDERGROUND;
        match.learnMap();
        fake::ticks(35 * SECOND); // it may have rested somewhere before
        bool   atWest = false, atEast = false;
        Vec3   first    = bot.pos;
        double farthest = 0;
        for (int i = 0; i < 30 * SECOND; ++i) {
            fake::ticks();
            atWest |= bot.pos.x < 150;
            atEast |= bot.pos.x > 160;
            farthest = std::max(farthest, (double)math::distance(bot.pos, first));
        }
        CHECK(atWest != atEast);
        CHECK(farthest > 4); // walks about there
        auto& c4 = match.plant(ann, atWest ? 178 : 130, 5);
        CHECK(match.within(30 * SECOND, [&] { return math::distance(bot.pos, c4.pos) < 2; }));
    }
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
    CHECK(runUntil("bombplant.action", 15 * SECOND));
    eve.pos = UNDERGROUND;
    int pairs = 0, longest = 0, ticks = 0;
    std::map<std::pair<int, int>, int> together;
    for (; ticks < 60 * SECOND && phase() != "bombplant.roundend"; ++ticks) {
        fake::ticks();
        for (int a = 0; a < 5; ++a)
            for (int b = a + 1; b < 5; ++b) {
                bool close = math::distance(bots[a]->pos, bots[b]->pos) < 0.8;
                pairs += close;
                auto& time = together[{a, b}];
                time       = close ? time + 1 : 0;
                longest    = std::max(longest, time);
            }
    }
    std::cout << "    together: " << 100.0 * pairs / ticks << " %, longest " << longest << " ticks\n";
    CHECK(pairs < ticks / 20);
    CHECK(longest < 30);
}
