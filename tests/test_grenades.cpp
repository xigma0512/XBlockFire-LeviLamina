// How grenades fly and when they go off.

#include "Flight.h"
#include "GameTest.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/area_effect/AreaEffectSystem.h"
#include "xbf/game/combat/weapon/systems/grenade/FlashGlow.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Property.h"

#include <cmath>
#include <string>
#include <vector>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {
double const GROUND = 86;
Vec3 const   EYES   = math::v3(100.5, GROUND + 1.62, 100.5);

Vec3 view(double degrees) {
    double pitch = degrees * 3.14159265 / 180;
    return math::v3(std::cos(pitch), std::sin(pitch), 0);
}

struct Flight {
    int  landed = -1, wentOff = -1; // ticks after the throw
    Vec3 firstGround{0, 0, 0}, end{0, 0, 0};
};
Flight watch(std::string const& type, double degrees) {
    Flight  flight;
    ActorId id = actorIdOf(*spawnEntity(0, "xblockfire:" + type, EYES));
    if (auto* grenade = findActor(id)) setVelocity(*grenade, math::scale(view(degrees), GrenadeFlight::SPEED));
    std::string sound = type == "flashbang" ? "xblockfire.flash_explode" : "xblockfire.smoke_explode";
    auto&       ear   = fake::of(*allPlayers()[0]);
    ear.sounds.clear();
    bool flies = true;
    for (int tick = 0; tick < 15 * SECOND && flight.wentOff < 0; ++tick) {
        fake::ticks();
        auto* grenade = findActor(id);
        if (!grenade || !isValid(grenade)) break;
        if (fake::heard(ear, sound)) {
            flight.wentOff = tick;
            flight.end     = location(*grenade);
            break;
        }
        bool wasFalling = velocity(*grenade).y < 0;
        if (flies) flies = moveGrenade(fake::of(*grenade));
        if (flight.landed < 0 && wasFalling && (!flies || velocity(*grenade).y > 0)) {
            flight.landed      = tick;
            flight.firstGround = location(*grenade);
        }
        flight.end = location(*grenade);
        if (fake::heard(ear, sound)) flight.wentOff = tick; // in the tick in which it came to rest
    }
    return flight;
}
} // namespace

TEST("grenades: the way the thrower moves is added, and every jump throw is the same") {
    Vec3 const thrown = math::scale(view(20), GrenadeFlight::SPEED);
    Vec3 const still  = GrenadeFlight::launched(thrown, math::v3(0, 0, 0), false);
    CHECK(std::abs(math::length(still) - GrenadeFlight::SPEED) < 1e-3);
    CHECK(still.y > thrown.y); // a little above the crosshair

    Vec3 const run = math::sub(GrenadeFlight::launched(thrown, math::v3(0.2, 0, -0.1), false), still);
    CHECK(math::distance(run, math::v3(0.438, 0, -0.219)) < 1e-3);
    // wherever in the jump, and also when falling
    for (double y : {0.4, 0.0, -0.4}) {
        CHECK(math::distance(GrenadeFlight::launched(thrown, math::v3(0, y, 0), false), still) < 1e-6);
        CHECK(math::distance(GrenadeFlight::launched(thrown, math::v3(0, y, 0), true), math::add(still, math::v3(0, 0.478, 0))) < 1e-3);
    }
}

TEST("grenades: a real throw takes the movement since the release, and a jump counts right at a wall too") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    std::optional<PlayerId> owner; // the engine may know it or not
    // 4 ticks from the release to the grenade, as on the server
    auto thrown = [&](Vec3 const& step, bool jumps) -> fake::Actor& {
        fake::ticks(1 * SECOND); // the last jump is over
        ann.pos = math::v3(100.5, GROUND, 100.5);
        setSlot(ann, 4, makeItem("xblockfire:flashbang_item"));
        fake::select(ann, 4);
        fake::ticks(1 * SECOND);
        fake::use(ann);
        fake::ticks(5);
        if (jumps) fake::jump(ann);
        fake::release(ann);
        ann.pos = math::add(ann.pos, step);
        for (int i = 0; i < 4; ++i) {
            fake::ticks();
            ann.pos = math::add(ann.pos, step);
        }
        auto& grenade    = fake::of(*spawnEntity(0, "xblockfire:flashbang", headLocation(ann)));
        grenade.velocity = math::scale(view(20), GrenadeFlight::SPEED);
        grenade.owner    = owner;
        return grenade;
    };
    auto velocityOf = [&](Vec3 const& step, bool jumps) {
        auto& grenade = thrown(step, jumps);
        ann.pos       = math::add(ann.pos, step);
        fake::ticks();
        return grenade.velocity;
    };
    Vec3 const still = velocityOf(math::v3(0, 0, 0), false);
    for (auto const& known : {std::optional<PlayerId>{}, std::optional{idOf(ann)}}) {
        owner = known;
        CHECK(math::distance(math::sub(velocityOf(math::v3(0.2, 0, 0.1), false), still), math::v3(0.438, 0, 0.219)) < 0.01);
    }
    CHECK(math::distance(math::sub(velocityOf(math::v3(0, 0.2, 0), true), still), math::v3(0, 0.478, 0)) < 0.01);
    CHECK(math::distance(velocityOf(math::v3(30, 0, 0), false), still) < 0.01); // a teleport

    // Against a wall in its first tick, before anybody has heard of the grenade.
    auto hitsWall = [&](bool jumps) {
        auto&    grenade = thrown(math::v3(0, 0, 0), jumps);
        BlockHit hit;
        hit.face   = BlockFace::West;
        hit.hitPos = math::add(grenade.pos, math::v3(0.5, 0.2, 0));
        CHECK(fake::hitBlock(grenade, hit));
        CHECK(grenade.velocity.x < 0);
        return grenade.velocity.y;
    };
    CHECK(std::abs(hitsWall(true) - hitsWall(false) - 0.478 * 0.45) < 0.01);
}

TEST("smoke: it opens too when it stops on something that is no block") {
    Game game;
    game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    auto& ear     = fake::of(*allPlayers()[0]);
    auto& grenade = fake::of(*spawnEntity(0, "xblockfire:smoke_grenade", EYES));
    ear.sounds.clear();
    for (int i = 0; i < 40; ++i) grenade.pos.x += 0.3f, fake::ticks();
    CHECK(!fake::heard(ear, "xblockfire.smoke_explode"));
    fake::ticks(12);
    CHECK(fake::heard(ear, "xblockfire.smoke_explode"));

    auto* flashbang = spawnEntity(0, "xblockfire:flashbang", EYES); // the others lie still too
    fake::ticks(2);
    CHECK_EQ(prop::nativeInt(*flashbang, prop::kGrenadeSpin).value_or(4), 4);
    fake::ticks(10);
    CHECK_EQ(prop::nativeInt(*flashbang, prop::kGrenadeSpin).value_or(4), 0);
}

TEST("incendiary: it burns too when it stops on something that is no block") {
    Game game;
    game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    auto& ear     = fake::of(*allPlayers()[0]);
    auto& grenade = fake::of(*spawnEntity(0, "xblockfire:incendiary_grenade", EYES));
    ear.sounds.clear();
    for (int i = 0; i < 40; ++i) grenade.pos.x += 0.3f, fake::ticks();
    CHECK(!fake::heard(ear, "xblockfire.inc_explode")); // not in the air
    fake::ticks(12);
    CHECK(fake::heard(ear, "xblockfire.inc_explode"));
}

TEST("flashbang: thrown up it goes off in the air, thrown straight ahead on the ground") {
    Game game;
    game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    for (double degrees : {40, 50, 60, 70}) {
        auto flight = watch("flashbang", degrees);
        CHECK(flight.landed < 0);
        CHECK(flight.wentOff >= 27 && flight.wentOff <= 29);
        CHECK(flight.end.y > GROUND + 4);
    }
    auto flight = watch("flashbang", 0);
    CHECK(flight.landed > 0);
    CHECK(flight.wentOff >= 27 && flight.wentOff <= 29);
}

TEST("smoke: it opens where it comes to rest, however long it flies") {
    Game game;
    game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    int last = 0;
    for (double degrees : {0, 15, 30, 45}) {
        auto flight = watch("smoke_grenade", degrees);
        CHECK(flight.landed > 0);
        CHECK(flight.wentOff > flight.landed);
        CHECK(flight.wentOff > last); // the higher the later
        CHECK(flight.end.y < GROUND + 0.2);
        last = flight.wentOff;
        CHECK(AreaEffectSystem::isSmokeBetween(0, math::add(flight.end, math::v3(-3, 1, 0)), math::add(flight.end, math::v3(3, 1, 0))));
        AreaEffectSystem::clearAll();
        auto expected = GrenadeFlight::endOf(0, EYES, view(degrees), GrenadeSystem::triggerOf("smoke_grenade"));
        CHECK(expected.has_value());
        if (expected) CHECK(math::distance(expected->at, flight.end) < 0.3 && std::abs(expected->ticks - flight.wentOff) < 3);
        // the numbers of the arcs, docs/CONFIGURATION.md
        if (degrees == 30) CHECK(std::abs(flight.firstGround.x - EYES.x - 29) < 2);
    }
    CHECK(last > 3 * SECOND);
    CHECK(last < 5 * SECOND);
}

TEST("flashbang: weaker further away and for who does not look there, up or down as well") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    ann.pos = math::v3(0.5, 40, 0.5);
    auto blinded = [&](Vec3 const& grenade, Vec3 const& looksAt) {
        fake::ticks(8 * SECOND);
        cid.pos = math::v3(100.5, GROUND, 100.5);
        fake::aimAt(cid, looksAt);
        CHECK(spawnEntity(0, "xblockfire:flashbang", grenade) != nullptr);
        double until = 0;
        for (int i = 0; i < 2 * SECOND; ++i) {
            fake::ticks();
            until = std::max(until, FlashGlow::endsAt(cid.player()));
            if (until > 0) return until - (double)scheduler().currentTick();
        }
        return 0.0;
    };
    Vec3 const eyes = math::v3(100.5, GROUND + 1.62, 100.5);
    auto       from = [&](double x, double y) { return math::add(eyes, math::v3(x, y, 0)); };
    double     near = blinded(from(4, 0), from(4, 0)), far = blinded(from(40, 0), from(40, 0));
    CHECK(near > 5 * SECOND);
    CHECK(far > near * 0.4 && far < near * 0.65);
    CHECK_EQ(blinded(from(90, 0), from(90, 0)), 0.0);
    CHECK(blinded(from(4, 14), from(10, 0)) < near * 0.75); // high above who looks straight ahead
    CHECK(blinded(from(10, 6), from(10, 0)) > near * 0.8);
}

TEST("smoke: each puff becomes one that fades, before the old one is gone") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    Vec3 const place = math::v3(110.5, GROUND, 100.5);
    AreaEffectSystem::createSmoke(0, place, 18 * SECOND);
    auto isSeen = [&] { return !AreaEffectSystem::isSmokeBetween(0, math::add(place, math::v3(-3, 1, 0)), math::add(place, math::v3(3, 1, 0))); };
    int  lastCloud = 0, firstFade = 0, lastFade = 0, fades = 0, opens = 0;
    for (int tick = 1; tick <= 20 * SECOND; ++tick) {
        ann.particles.clear();
        fake::ticks();
        for (auto const& particle : ann.particles) {
            if (particle.id == "xblockfire:smoke_cloud") lastCloud = tick;
            if (particle.id != "xblockfire:smoke_fade") continue;
            if (!firstFade) firstFade = tick;
            lastFade = tick;
            ++fades;
        }
        if (!opens && isSeen()) opens = tick;
    }
    CHECK_EQ(fades, 87); // one for every puff
    // smoke_fade.json: thick for 2 seconds, thinner for 2; smoke_cloud.json is gone after 3
    CHECK(firstFade + 2 * SECOND >= 15 * SECOND + 10 && lastFade + 4 * SECOND <= 18 * SECOND + 1);
    CHECK(lastCloud + 3 * SECOND <= 16 * SECOND + 1 && lastCloud + 2 * SECOND >= firstFade);
    CHECK(opens >= 17 * SECOND && opens < 18 * SECOND);
}

TEST("grenades: they tumble in the air, slower after a bounce, and lie still in the end") {
    Game game;
    game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 60 * SECOND));
    ActorId id = actorIdOf(*spawnEntity(0, "xblockfire:fragmentation", math::v3(100.5, GROUND + 0.5, 100.5)));
    std::vector<int> spins;
    for (bool flies = true; flies;) {
        fake::ticks();
        auto* grenade = findActor(id);
        CHECK(grenade != nullptr);
        if (!grenade) break;
        flies    = moveGrenade(fake::of(*grenade));
        int spin = prop::nativeInt(*grenade, prop::kGrenadeSpin).value_or(4);
        if (spins.empty() || spins.back() != spin) spins.push_back(spin);
    }
    CHECK(spins == std::vector<int>({4, 2, 1, 0}));
}
