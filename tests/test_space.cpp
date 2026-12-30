// Where things are: walls, floors, and where a player was a moment ago.

#include "GameTest.h"

#include "xbf/api/Raycast.h"
#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/drops/DropScatter.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <map>
#include <numbers>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

// All places are relative to this one on the ground, away from the spawn points.
Vec3 at(double x, double y, double z) { return math::v3(200 + x, 86 + y, z); }
AABB box(Vec3 const& min, Vec3 const& max) { return AABB{min, max}; }

struct Match {
    Game         game;
    fake::Actor& ann = game.attacker("Ann");
    fake::Actor& bob = game.attacker("Bob");
    fake::Actor& cid = game.defender("Cid");

    Match() {
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK_EQ(fake::world().ground, 86.0);
        for (auto* player : {&ann, &bob, &cid}) player->pos = at(0, 0, 50); // out of the way
    }
};

void raisePistol(fake::Actor& shooter) {
    shooter.sneaking = true; // no random spread
    fake::select(shooter, 1);
    fake::ticks(1 * SECOND);
}

// One shot through this point. There must have been time for the cooldown.
bool hits(fake::Actor& shooter, fake::Actor& victim, Vec3 const& through) {
    victim.health = victim.maxHealth;
    fake::aimAt(shooter, math::sub(through, Vec3{0, 0.1f, 0})); // the bullet starts at the camera, 0.1 above headLocation()
    fake::click(shooter);
    return victim.health < victim.maxHealth;
}

// Rounded: every hit also takes 0.001 for the red flash.
int damageOf(fake::Actor const& victim) { return (int)std::lround(victim.maxHealth - victim.health); }

} // namespace

TEST("rayBox: the distance to a box") {
    AABB const cube = box(Vec3{2, 0, 0}, Vec3{3, 1, 1});
    auto       ray  = [&](Vec3 const& from, Vec3 const& direction, double max) {
        return rayBox(from, math::normalize(direction), cube, max).value_or(-1);
    };
    CHECK_EQ(ray({0, 0.5f, 0.5f}, {1, 0, 0}, 10), 2.0);
    CHECK_EQ(ray({5, 0.5f, 0.5f}, {-1, 0, 0}, 10), 2.0);
    CHECK_EQ(ray({2.5f, 0.5f, 0.5f}, {0, 1, 0}, 10), 0.0);
    CHECK_EQ(ray({0, 0.5f, 0.5f}, {1, 0, 0}, 1.9), -1.0);   // too far
    CHECK_EQ(ray({0, 0.5f, 0.5f}, {-1, 0, 0}, 10), -1.0);   // behind
    CHECK_EQ(ray({0, 1.5f, 0.5f}, {1, 0, 0}, 10), -1.0);    // beside, in parallel
    CHECK(std::abs(ray({0, -1.5f, 0.5f}, {1, 1, 0}, 10) - 2 * std::numbers::sqrt2) < 1e-5);
    CHECK_EQ(ray({0, 0.5f, 0.5f}, {1, 1, 0}, 10), -1.0);    // above it by the time it gets there
}

TEST("lag compensation: a bullet hits where the shooter saw the target, up to the limit") {
    struct Case {
        std::optional<int> ping;
        bool               enabled;
        int                maxRewindMs;
        double             rewindMs; // docs/CONFIGURATION.md: ping + 140, at most maxRewindMs, which is at most 500
        bool               bot = false;
    };
    for (auto const& [ping, enabled, maxRewindMs, rewindMs, bot] : {
             Case{30,           true,  250,   170},
             Case{85,           true,  250,   225},
             Case{std::nullopt, true,  250,   140},
             Case{900,          true,  250,   250},
             Case{900,          true,  10000, 500},
             Case{30,           false, 250,   0  },
             Case{std::nullopt, true,  250,   0,  true}, // sees everybody where they are
    }) {
        Match match;
        auto& [game, ann, bob, cid] = match;
        fake::setConfig<WeaponSettings::Config>("weapon.json", [=](auto& config) {
            config.lagCompensation.enabled     = enabled;
            config.lagCompensation.maxRewindMs = maxRewindMs;
        });
        WeaponSettings::load();
        ann.ping      = ping;
        ann.simulated = bot;
        ann.pos       = at(0, 0, 0);
        raisePistol(ann);

        constexpr double SPEED = 1.5, HALF_WIDTH = 0.3; // so fast that the ticks before and after are both a miss
        for (double offset : {-0.25, 0.25, -0.35, 0.35}) {
            // Cid runs along x. Now he is so far on that Ann still sees him right in front of her.
            for (int ticksAgo = 20; ticksAgo >= 0; --ticksAgo) {
                cid.pos = at((rewindMs / 50 - ticksAgo) * SPEED, 0, 8);
                fake::ticks();
            }
            CHECK_EQ(hits(ann, cid, at(offset, 1, 8 - HALF_WIDTH)), std::abs(offset) < HALF_WIDTH);
        }
    }
}

TEST("lag compensation: the damage is that of the distance the shooter saw") {
    Match match;
    auto& [game, ann, bob, cid] = match;
    ann.pos  = at(0, 0, 0);
    ann.ping = 60; // 200 ms, four ticks
    raisePistol(ann);
    auto const& damage = gunConfig("glock17").damage;
    struct Case {
        double seen, speed; // blocks, per tick: away from Ann or towards her
        int    expected;
    };
    for (auto const& [seen, speed, expected] : {Case{6.5, 0.4, damage.near.body}, Case{7.5, -0.4, damage.medium.body}}) {
        for (int ticksAgo = 20; ticksAgo >= 0; --ticksAgo) {
            cid.pos = at(0, 0, seen + (4 - ticksAgo) * speed);
            fake::ticks();
        }
        CHECK(hits(ann, cid, at(0, 1, seen - 0.3)));
        CHECK_EQ(damageOf(cid), expected);
    }
}

TEST("lag compensation: nobody is hit where they were before a teleport") {
    Match match;
    auto& [game, ann, bob, cid] = match;
    ann.pos  = at(0, 0, 0);
    ann.ping = 30;
    raisePistol(ann);

    Vec3 const from = at(0, 6, 8), front{0, 1, -0.3f};
    auto       hitsAfter = [&](Vec3 const& move, int ticks, bool oldPlace) {
        cid.pos = from;
        fake::ticks(1 * SECOND);
        cid.pos = math::add(from, move);
        fake::ticks(ticks);
        return hits(ann, cid, math::add(oldPlace ? from : cid.pos, front));
    };
    struct Case {
        Vec3 move;
        bool isTeleport; // docs/TECHNICAL.md: more than 2 blocks to the side or 5 up or down
    };
    for (auto const& [move, isTeleport] : {
             Case{{1.9f, 0, 0}, false}, Case{{0, -4.9f, 0}, false}, Case{{2.1f, 0, 0}, true}, Case{{0, -5.1f, 0}, true}
    }) {
        CHECK_EQ(hitsAfter(move, 1, true), !isTeleport);
        CHECK_EQ(hitsAfter(move, 1, false), isTeleport);
    }
    CHECK(hitsAfter({0, -6, 0}, 0, false)); // in the tick of the teleport
}

TEST("walls stop bullets and the knife, also for who stands right behind") {
    Match match;
    auto& [game, ann, bob, cid] = match;
    auto& walls = fake::world().walls;
    ann.pos     = at(0.7, 0, 9);
    cid.pos     = at(0.7, 0, 3.68);
    raisePistol(ann);
    Vec3 const head = at(0.7, 1.7, 3.98);

    walls = {box(at(-5, 0, 4), at(5, 3, 5))};
    CHECK(!hits(ann, cid, head));
    fake::ticks(5);
    ann.pos = at(-4, 0, 9); // at an angle
    fake::ticks(5);
    CHECK(!hits(ann, cid, head));
    fake::ticks(5);
    walls = {box(at(-5, 0, 4), at(5, 1.3, 5))}; // looks over it
    CHECK(hits(ann, cid, head));

    auto stab = [&] {
        cid.health = cid.maxHealth;
        fake::aimAt(ann, at(0.7, 1.2, 3.98));
        fake::ticks(1 * SECOND);
        fake::click(ann);
        return cid.health < cid.maxHealth;
    };
    fake::select(ann, 2);
    ann.pos = at(0.7, 0, 5.3);
    walls   = {box(at(-5, 0, 4), at(5, 3, 5))};
    CHECK(!stab());
    walls.clear();
    CHECK(stab());
    // leaning against a door, a fence or a glass pane
    for (double thickness : {0.1875, 0.25, 0.125}) {
        walls = {box(at(-5, 0, 3.98), at(5, 3, 3.98 + thickness))};
        CHECK(!stab());
    }
    walls.clear();
    fake::aimAt(ann, at(1.2, 1.2, 3.98)); // just past the shoulder still counts
    fake::ticks(1 * SECOND);
    cid.health = cid.maxHealth;
    fake::click(ann);
    CHECK(cid.health < cid.maxHealth);

    // At somebody on a ledge: wherever the aim is between the slack below the feet and the head, also on the edge itself
    ann.pos = at(0, 0, 1.2);
    cid.pos = at(0, 2, 0);
    walls   = {box(at(-5, 0, -5), at(5, 2, 0.3))};
    for (double height : {1.8, 1.85, 1.9, 1.95, 2.0, 2.5}) {
        fake::aimAt(ann, at(0, height, 0.3));
        fake::ticks(1 * SECOND);
        cid.health = cid.maxHealth;
        fake::click(ann);
        CHECK(cid.health < cid.maxHealth);
    }
}

TEST("fragmentation and flashbang: a wall or a floor protects, the edge of a stair does not") {
    struct Case {
        std::vector<AABB> walls;
        Vec3              grenade, player;
        int               damage; // docs/CONFIGURATION.md: 30 in the middle to 5 at 5.5 blocks
        bool              flashed;
    };
    std::vector<AABB> stairs;
    for (double i = 0; i < 6; ++i) stairs.push_back(box(at(i / 2, i / 2, 0), at(4, i / 2 + 0.5, 1)));

    Match match;
    auto& cid = match.cid;
    for (auto const& [walls, grenade, player, damage, flashed] : {
             Case{{}, at(0, 0, 0), at(2.2, 0, 0), 20, true},
             Case{{}, at(0, 0, 0), at(5.6, 0, 0), 0, true}, // a flash has no range
             Case{{box(at(1, 0, -3), at(2, 3, 3))}, at(0, 0, 0), at(2.4, 0, 0), 0, false},
             Case{{box(at(-3, 3, -3), at(3, 3.5, 3))}, at(0, 3.5, 0), at(0, 0, 0), 0, false}, // upstairs
             Case{{box(at(-3, 3, -3), at(3, 3.5, 3))}, at(0, 0, 0), at(0, 3.5, 0), 0, false}, // downstairs
             Case{{box(at(-3, 3, -3), at(3, 3.1875, 3))}, at(0, 2.95, 0), at(1, 3.1875, 0), 0, false}, // in the air, just under a trapdoor
             // on the lowest step, close to the next one, which is between the grenade and the player further up
             Case{stairs, at(0.35, 0.5, 0.5), at(1.7, 2, 0.5), 21, true},
         }) {
        fake::ticks(8 * SECOND); // the last flash is over
        CHECK_EQ(prop::nativeInt(cid, prop::kFlashGlow).value_or(0), 0);
        fake::world().walls = walls;
        cid.pos             = player;
        cid.health          = cid.maxHealth;
        for (auto type : {"xblockfire:fragmentation", "xblockfire:flashbang"}) CHECK(spawnEntity(0, type, grenade) != nullptr);
        fake::ticks(2 * SECOND + 5);
        CHECK_EQ(damageOf(cid), damage);
        CHECK_EQ(prop::nativeInt(cid, prop::kFlashGlow).value_or(0) > 0, flashed);
    }
}

TEST("incendiary: fire spreads over the ground, not through walls or to another floor") {
    struct Case {
        char const*       what;
        std::vector<AABB> walls;
        Vec3              landed, burning, safe; // two players
        bool              inAir = false;         // both
    };
    AABB const upperFloor = box(at(-6, 3, -6), at(7, 3.5, 7));
    Vec3 const middle     = at(0.5, 0, 0.5);

    Match match;
    auto& [game, ann, bob, cid] = match;
    for (auto const& [what, walls, landed, burning, safe, inAir] : {
             Case{"at most 4 blocks", {}, middle, at(4.5, 0, 0.5), at(5.5, 0, 0.5)},
             Case{"in a circle", {}, middle, at(2.5, 0, 2.5), at(3.5, 0, 3.5)},
             Case{"a jump", {}, middle, at(1.5, 1.2, 0.5), at(1.5, 1.6, 0.5), true},
             Case{"wall", {box(at(2, 0, -6), at(3, 3, 7))}, middle, at(1.5, 0, 0.5), at(3.5, 0, 0.5)},
             Case{"door", {box(at(2, 0, -6), at(2.1875, 2, 7))}, middle, at(1.5, 0, 0.5), at(3.5, 0, 0.5)},
             Case{"fence", {box(at(2.4, 0, -6), at(2.6, 1.5, 7))}, middle, at(1.5, 0, 0.5), at(3.5, 0, 0.5)},
             Case{"around a pillar, not onto it", {box(at(1, 0, 0), at(2, 2, 1))}, middle, at(2.5, 0, 0.5), at(1.5, 2, 0.5)},
             Case{"up a step of 1, not of 1.5", {box(at(2, 0, -6), at(7, 1, 7)), box(at(-6, 0, -6), at(-1, 1.5, 7))}, middle,
                  at(2.5, 1, 0.5), at(-1.5, 1.5, 0.5)},
             Case{"upstairs", {upperFloor}, at(0.5, 3.5, 0.5), at(1.5, 3.5, 0.5), at(1.5, 0, 0.5)},
             Case{"downstairs", {upperFloor}, middle, at(1.5, 0, 0.5), at(1.5, 3.5, 0.5)},
             Case{"off a ledge of 1, not of 2", {box(at(-1, 0, -6), at(2, 2, 7)), box(at(-7, 0, -6), at(-1, 1, 7))}, at(0.5, 2, 0.5),
                  at(-1.5, 1, 0.5), at(2.9, 0, 0.5)},
         }) {
        fake::world().walls = walls;
        ann.pos             = burning;
        cid.pos             = safe;
        ann.onGround = cid.onGround = !inAir;
        auto* grenade = spawnEntity(0, "xblockfire:incendiary_grenade", landed);
        fake::hitBlock(*grenade, BlockHit{BlockPos{}, BlockFace::Up, landed});
        int burnt = 0, spared = 0;
        for (int tick = 0; tick < 8 * SECOND; ++tick) {
            for (auto* player : {&ann, &cid}) player->health = player->maxHealth;
            fake::ticks();
            burnt  += damageOf(ann);
            spared += damageOf(cid);
        }
        if (burnt != 70 || spared != 0) std::cout << "    " << what << "\n";
        CHECK_EQ(burnt, 70); // docs/CONFIGURATION.md: 5 every half second for 7 seconds
        CHECK_EQ(spared, 0);
    }
}

TEST("incendiary: the whole area burns at once, then its flames are spread over the ticks") {
    constexpr int COLUMNS = 49, FLAMES = 3 * COLUMNS; // a circle of 4 blocks; every column three times in a cycle
    constexpr int CYCLE = 5, DURATION = 7 * SECOND, LAST = DURATION - CYCLE;

    Match match;
    auto& cid     = match.cid;
    auto* grenade = spawnEntity(0, "xblockfire:incendiary_grenade", at(0.5, 0, 0.5));
    fake::hitBlock(*grenade, BlockHit{BlockPos{}, BlockFace::Up, at(0.5, 0, 0.5)});

    using Columns = std::map<std::pair<int, int>, int>; // how many flames each got
    auto nextTick = [&](Columns& columns) {
        cid.particles.clear();
        fake::ticks();
        int count = 0;
        for (auto const& particle : cid.particles) {
            if (particle.id != "minecraft:basic_flame_particle") continue;
            ++count;
            ++columns[{(int)std::floor(particle.at.x), (int)std::floor(particle.at.z)}];
        }
        return count;
    };
    auto isEverywhere = [](Columns const& columns, int times) {
        return columns.size() == COLUMNS && std::ranges::all_of(columns, [&](auto const& column) { return column.second >= times; });
    };

    Columns first;
    CHECK_EQ(nextTick(first), COLUMNS);
    CHECK(isEverywhere(first, 1));

    int most = 0, mostLater = 0, incomplete = 0;
    for (int tick = 1; tick <= LAST; tick += CYCLE) {
        Columns cycle;
        for (int i = 0; i < CYCLE; ++i) {
            int  count = nextTick(cycle);
            auto& peak = tick == 1 ? most : mostLater;
            peak       = std::max(peak, count);
        }
        if (!isEverywhere(cycle, 3)) ++incomplete;
    }
    CHECK_EQ(most, COLUMNS); // one in each
    CHECK_EQ(mostLater, 30); // a fifth of them
    CHECK_EQ(incomplete, 0);

    Columns after; // what was lit last burns out by itself
    int     late = 0;
    for (int i = 0; i < 2 * SECOND; ++i) late += nextTick(after);
    CHECK_EQ(late, 0);
}

TEST("drops: places on the floor, apart, that can be reached from the body") {
    struct Room {
        char const*       what;
        std::vector<AABB> walls;
        Vec3              feet;
        AABB              area; // the things lie on its bottom, their middle inside
        int               all;  // of two things; -1: some, there is not much room
        bool              pond = false;
    };
    constexpr double GUN  = 0.4; // half of its width
    auto             tile = [](double x, double z, double x2, double z2, double y) { return box(at(x, y - 0.5, z), at(x2, y, z2)); };
    for (auto const& [what, walls, feet, area, all, pond] : {
             Room{"open ground", {}, at(0, 0, 0), box(at(-3, 0, -3), at(3, 1, 3)), 2},
             Room{"killed in a jump", {}, at(0, 1.2, 0), box(at(-3, 0, -3), at(3, 1, 3)), 2},
             Room{"between thin walls", {box(at(-9, 0, 1), at(9, 3, 1.1)), box(at(-9, 0, -1.1), at(9, 3, -1))}, at(0, 0, 0),
                  box(at(-3, 0, -1 + GUN), at(3, 1, 1 - GUN)), -1},
             Room{"low ceiling", {box(at(0.5, 0.7, -9), at(9, 3, 9))}, at(0, 0, 0), box(at(-3, 0, -3), at(0.5 - GUN, 1, 3)), -1},
             Room{"a step up", {box(at(0.5, 0, -9), at(9, 0.5, 9))}, at(0, 0, 0), box(at(-3, 0, -3), at(0.5 - GUN, 1, 3)), -1},
             Room{"on a small roof", {tile(-1.5, -1.5, 1.5, 1.5, 3)}, at(0, 3, 0), box(at(-1.5, 3, -1.5), at(1.5, 4, 1.5)), -1},
             Room{"with only the heels on the roof", {tile(-3, -3, 0, 3, 3)}, at(0.2, 3, 0), box(at(-3, 3, -3), at(0, 4, 3)), -1},
             Room{"beside a pond", {}, at(0.5, 0, 0), box(at(0, 0, -3), at(3, 1, 3)), -1, true},
             Room{"in a shaft", {box(at(-2, 0, -2), at(-0.5, 3, 2)), box(at(0.5, 0, -2), at(2, 3, 2)), box(at(-2, 0, -2), at(2, 3, -0.5)),
                  box(at(-2, 0, 0.5), at(2, 3, 2))}, at(0, 0, 0), {}, 0},
         }) {
        fake::reset();
        fake::world().walls = walls;
        for (int x = -4; x < 0 && pond; ++x)
            for (int z = -4; z < 4; ++z) fake::world().blocks[{200 + x, 86, z}] = "minecraft:water";
        int found = 0, bad = 0, close = 0, few = 0;
        for (int i = 0; i < 200; ++i) { // the directions are drawn at random
            auto spots = DropScatter::findSpots(feet, 2);
            int  count = 0;
            for (auto const& spot : spots) {
                if (!spot) continue;
                ++count;
                bool inside = spot->x >= area.min.x - 1e-3 && spot->x <= area.max.x + 1e-3 && spot->z >= area.min.z - 1e-3
                           && spot->z <= area.max.z + 1e-3 && std::abs(spot->y - area.min.y) < 1e-3;
                bad += !inside;
            }
            if (count == 2) close += std::hypot(spots[0]->x - spots[1]->x, spots[0]->z - spots[1]->z) < 2 * GUN;
            if (all >= 0) few += count != all;
            found += count;
        }
        if (bad || close || few || (all && found < 100)) std::cout << "    " << what << ": " << found << " places\n";
        CHECK_EQ(bad, 0);
        CHECK_EQ(close, 0);
        CHECK_EQ(few, 0);
        CHECK(!all || found >= 100);
    }
    fake::reset();
}

TEST("drops: the gun and the C4 of a dead player stay in the room and do not lie on each other") {
    Match match;
    auto& carrier = fake::countItems(match.ann, ItemIds::C4) > 0 ? match.ann : match.bob;
    carrier.pos   = at(0, 0, 0);
    fake::world().walls = {
        box(at(-3, 0, -3), at(-2.5, 3, 3)), box(at(2.5, 0, -3), at(3, 3, 3)),
        box(at(-3, 0, -3), at(3, 3, -2.5)), box(at(-3, 0, 2.5), at(3, 3, 3)),
    };
    fake::hurt(carrier, nullptr, 1000);
    fake::ticks(6);
    auto guns = fake::ofType("xblockfire:dropped_gun"), bombs = fake::ofType(EntityIds::DroppedC4);
    CHECK_EQ(guns.size(), 1u);
    CHECK_EQ(bombs.size(), 1u);
    if (guns.empty() || bombs.empty()) return;
    auto &gun = *guns[0], &bomb = *bombs[0];
    CHECK(gun.velocity.y > 0 && bomb.velocity.y > 0); // thrown
    fake::ticks(5);
    gun.pos  = at(5, 0, 0); // through the wall
    bomb.pos = at(0, -20, 0); // and out of the world
    fake::ticks(2 * SECOND);
    for (auto* thing : {&gun, &bomb}) {
        CHECK_EQ(thing->pos.y, at(0, 0, 0).y);
        CHECK(std::abs(thing->pos.x - 200) <= 2.1f && std::abs(thing->pos.z) <= 2.1f);
    }
    CHECK(math::distance(gun.pos, bomb.pos) >= 0.8);
    CHECK_EQ(fake::logged("E "), 0);
}

// Not in the original: there the throwables lie where the engine lets them pop to.
TEST("drops: every throwable gets a place of its own, 1 to 2.6 blocks away, or as near as the room needs") {
    constexpr double ITEM   = 0.2; // half of its width, and a little
    AABB const       around = box(at(-3, 0, -3), at(3, 1, 3));
    struct Spread {
        char const*       what;
        std::vector<AABB> walls;
        Vec3              feet;
        AABB              area;
        double            apart; // at least so far, where there is room
        bool              pond = false;
    };
    auto tile = [](double x, double z, double x2, double z2, double y) { return box(at(x, y - 0.5, z), at(x2, y, z2)); };
    for (auto const& [what, walls, feet, area, apart, pond] : {
             Spread{"open ground", {}, at(0, 0, 0), around, 1},
             Spread{"killed in a jump", {}, at(0, 1.2, 0), around, 1},
             Spread{"beside a wall", {box(at(0.31, 0, -9), at(0.4, 3, 9))}, at(0, 0, 0), box(at(-3, 0, -3), at(0.31 - ITEM, 1, 3)), 0.6},
             Spread{"in a passage", {box(at(-9, 0, 0.5), at(9, 3, 0.6)), box(at(-9, 0, -0.6), at(9, 3, -0.5))}, at(0, 0, 0),
                    box(at(-3, 0, -0.5 + ITEM), at(3, 1, 0.5 - ITEM)), 0},
             Spread{"in a shaft", {box(at(-2, 0, -2), at(-0.5, 3, 2)), box(at(0.5, 0, -2), at(2, 3, 2)), box(at(-2, 0, -2), at(2, 3, -0.5)),
                    box(at(-2, 0, 0.5), at(2, 3, 2))}, at(0, 0, 0), box(at(-0.5 + ITEM, 0, -0.5 + ITEM), at(0.5 - ITEM, 1, 0.5 - ITEM)), 0},
             Spread{"on a small roof", {tile(-1.5, -1.5, 1.5, 1.5, 3)}, at(0, 3, 0), box(at(-1.5, 3, -1.5), at(1.5, 4, 1.5)), 0},
             Spread{"beside a pond", {}, at(0.5, 0, 0), box(at(0, 0, -3.1), at(3.2, 1, 3.1)), 0.6, true},
         }) {
        fake::reset();
        fake::world().walls = walls;
        for (int x = -4; x < 0 && pond; ++x)
            for (int z = -4; z < 4; ++z) fake::world().blocks[{200 + x, 86, z}] = "minecraft:water";
        int    bad = 0, close = 0, near = 0, missing = 0;
        double farthest = 0;
        for (int i = 0; i < 200; ++i) {
            auto gunAndC4 = DropScatter::findSpots(feet, 2);
            auto spots    = DropScatter::findItemSpots(feet, 4, gunAndC4);
            for (int n = 0; n < 4; ++n) {
                auto const& spot = spots[n];
                if (!spot) {
                    ++missing;
                    continue;
                }
                bad += spot->x < area.min.x - 1e-3 || spot->x > area.max.x + 1e-3 || spot->z < area.min.z - 1e-3
                    || spot->z > area.max.z + 1e-3 || std::abs(spot->y - area.min.y) > 1e-3;
                double way = std::hypot(spot->x - feet.x, spot->z - feet.z);
                farthest   = std::max(farthest, way);
                near      += way < 1 - 1e-3;
                for (auto const& other : gunAndC4)
                    if (other) close += std::hypot(spot->x - other->x, spot->z - other->z) < apart;
                for (int m = 0; m < n; ++m)
                    if (spots[m]) close += std::hypot(spot->x - spots[m]->x, spot->z - spots[m]->z) < apart;
            }
        }
        if (bad || missing || (apart > 0 && (close || near)))
            std::cout << "    " << what << ": " << bad << " outside, " << missing << " without a place, " << close << " close, " << near << " near\n";
        CHECK_EQ(bad, 0);
        CHECK_EQ(missing, 0);
        CHECK(farthest <= 2.6 + 1e-3);
        if (apart == 0) continue;
        CHECK_EQ(close, 0);
        CHECK_EQ(near, 0);
        CHECK(farthest > 2);
    }
    fake::reset();
}

TEST("drops: the throwables of a dead player fly apart, also two of a kind, and one that was picked up stays with its new owner") {
    Match match;
    auto& [game, ann, bob, cid] = match;
    CHECK(!LoadoutManager::setPrimaryFree(bob, "ak47"));
    for (auto id : {"flashbang", "flashbang", "smoke_grenade", "fragmentation"}) LoadoutManager::addThrowable(bob, id);
    bob.pos = at(0, 0, 0);
    ann.pos = at(20, 0, 0);
    cid.pos = at(-20, 0, 0);
    fake::hurt(bob, nullptr, 1000);
    for (int t = 0; t < SECOND && fake::ofType("minecraft:item").empty(); ++t) fake::ticks();
    auto items = fake::ofType("minecraft:item");
    CHECK_EQ(items.size(), 4u);
    if (items.size() != 4) return;
    for (auto* item : items) CHECK_EQ(amountOf(*item->dropped), 1);

    // As the engine of the server moves an item, on the open ground of the fake world.
    for (int t = 0; t < 25; ++t) {
        fake::ticks();
        for (auto* item : items) {
            Vec3 v = math::sub(item->velocity, Vec3{0, 0.04f, 0}), to = math::add(item->pos, v);
            bool lies      = to.y <= at(0, 0, 0).y;
            item->pos      = lies ? Vec3{to.x, at(0, 0, 0).y, to.z} : to;
            float slip     = lies ? 0.6f * 0.98f : 0.98f;
            item->velocity = Vec3{v.x * slip, lies ? 0 : v.y * 0.98f, v.z * slip};
        }
    }
    std::vector<Vec3> lying;
    for (auto* item : items) lying.push_back(item->pos);
    for (int i = 0; i < 4; ++i) {
        double way = math::distance(lying[i], at(0, 0, 0));
        CHECK(way > 0.9 && way < 2.7);
        for (int j = 0; j < i; ++j) CHECK(math::distance(lying[i], lying[j]) > 1);
    }

    auto id = typeOf(*items[0]->dropped);
    fake::pickUp(ann, *items[0]);
    CHECK_EQ(fake::countItems(ann, id), 1);
    CHECK_EQ(fake::ofType("minecraft:item").size(), 3u);
    auto& lost  = *items[3];
    Vec3  there = lying[3];
    lost.pos    = at(9, -20, 0); // fell out of the world
    fake::ticks(SECOND);
    CHECK_EQ(fake::ofType("minecraft:item").size(), 3u);
    CHECK_EQ(math::distance(items[1]->pos, lying[1]), 0.0); // short of the place or not, it stays where it lies
    CHECK(math::distance(lost.pos, there) < 0.1);
    CHECK(lost.pos.y > there.y); // the engine pushes out what begins inside the floor
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("drops: one gun and every grenade, for the living, as long as there is room") {
    Match match;
    auto& [game, ann, bob, cid] = match;
    auto kill = [](fake::Actor& player) {
        fake::hurt(player, nullptr, 1000);
        fake::ticks(10);
        fake::respawn(player);
    };
    auto onGround = [](std::string const& id) {
        int amount = 0;
        for (auto* entity : fake::ofType("minecraft:item"))
            if (typeOf(*entity->dropped) == "xblockfire:" + id + "_item") amount += amountOf(*entity->dropped);
        return amount;
    };
    auto pickUp = [](fake::Actor& player, std::string const& id) {
        for (auto* entity : fake::ofType("minecraft:item"))
            if (typeOf(*entity->dropped) == "xblockfire:" + id + "_item") return fake::pickUp(player, *entity);
    };
    auto carries = [](fake::Actor& player, std::string const& id) { return fake::countItems(player, "xblockfire:" + id + "_item"); };

    CHECK(!LoadoutManager::setPrimaryFree(bob, "ak47"));
    for (auto id : {"flashbang", "flashbang", "smoke_grenade", "incendiary_grenade"}) LoadoutManager::addThrowable(bob, id);
    for (auto id : {"flashbang", "fragmentation"}) LoadoutManager::addThrowable(ann, id);
    ann.pos = math::add(bob.pos, Vec3{10, 0, 0}); // or they would touch the gun
    cid.pos = math::add(bob.pos, Vec3{-10, 0, 0});
    kill(bob);
    auto guns = fake::ofType("xblockfire:dropped_gun");
    CHECK_EQ(guns.size(), 1u);
    CHECK_EQ(getPropertyInt(*guns[0], "xblockfire:gun_index").value_or(0), 3); // the AK47, not the pistol
    CHECK_EQ(onGround("flashbang"), 2);
    CHECK_EQ(onGround("smoke_grenade") + onGround("incendiary_grenade"), 2);

    // Two flashbangs at most, and four grenades.
    pickUp(ann, "flashbang");
    CHECK_EQ(carries(ann, "flashbang"), 2);
    CHECK_EQ(onGround("flashbang"), 1);
    pickUp(ann, "flashbang");
    CHECK_EQ(carries(ann, "flashbang"), 2);
    pickUp(ann, "smoke_grenade");
    CHECK_EQ(carries(ann, "smoke_grenade"), 1);
    CHECK_EQ(onGround("smoke_grenade"), 0);
    pickUp(ann, "incendiary_grenade");
    CHECK_EQ(carries(ann, "incendiary_grenade"), 0);
    CHECK_EQ(onGround("incendiary_grenade"), 1);

    // Not in the middle of a reload.
    fake::select(ann, 1);
    fake::ticks(1 * SECOND);
    ActorManager::getActor(ann.inventory[1])->ammo = 1;
    fake::drop(ann);
    fake::ticks(2);
    fake::attack(ann, *guns[0]);
    CHECK(isEmpty(ann.inventory[0]));
    CHECK(!guns[0]->removed);
    fake::ticks(4 * SECOND);
    fake::attack(ann, *guns[0]);
    CHECK_EQ(typeOf(ann.inventory[0]), "xblockfire:ak47");
    CHECK(fake::ofType("xblockfire:dropped_gun").empty());

    // Whoever has no primary drops the pistol, and cannot pick up anything any more.
    kill(cid);
    guns = fake::ofType("xblockfire:dropped_gun");
    CHECK_EQ(guns.size(), 1u);
    CHECK_EQ(getPropertyInt(*guns[0], "xblockfire:gun_index").value_or(0), 1);
    pickUp(cid, "incendiary_grenade");
    CHECK_EQ(carries(cid, "incendiary_grenade"), 0);
    CHECK_EQ(onGround("incendiary_grenade"), 1);
    fake::attack(cid, *guns[0]);
    CHECK(!guns[0]->removed);
}
