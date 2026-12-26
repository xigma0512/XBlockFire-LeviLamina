// What a shot's spread depends on (SprayFan or stance), the shaking of the camera, walking slower with the trigger held, and the
// log of the test servers.

#include "GameTest.h"

#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/util/Property.h"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <string>
#include <tuple>
#include <utility>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr int PRIMARY = 0, SECONDARY = 1, KNIFE = 2;

// Ann shoots at Cid, who does not die, 12 blocks away. In a deathmatch bullets never run out.
struct Duel {
    Game game;
    fake::Actor& ann = game.attacker("Ann");
    fake::Actor& cid = game.defender("Cid");

    Duel() {
        game.setMode(GameModeEnum::Deathmatch);
        game.start();
        CHECK(runUntil("deathmatch.action", 15 * SECOND));
        fake::ticks(6 * SECOND); // nobody is invincible any more
        ann.pos    = Vec3{1000.5f, 86, 0.5f};
        cid.health = cid.maxHealth = 100'000;
        away(12);
    }

    void away(float distance) {
        cid.pos = math::add(ann.pos, Vec3{0, 0, distance});
        fake::ticks(SECOND); // also for the lag compensation
    }
    void ready(std::string const& gun) {
        fake::select(ann, KNIFE);
        auto const* product = ShopCatalogLookup::getProduct(gun);
        if (product->category == ShopCategoryId::Primary) CHECK(!LoadoutManager::setPrimaryFree(ann, gun));
        else CHECK(!LoadoutManager::setSecondaryFree(ann, gun));
        fake::select(ann, product->slot);
        fake::ticks(2 * SECOND);
    }
    GunActor& gun() { return *ActorManager::getActor(ann.inventory[ann.slot]); }

    // Holds the trigger for this many shots of an automatic gun. How many of them shook the camera.
    int spray(int shots) {
        int before = ann.shakes, ammo = gun().ammo;
        fake::use(ann);
        for (int t = 0; t < 10 * SECOND && gun().ammo > ammo - shots; ++t) fake::ticks();
        fake::release(ann);
        CHECK_EQ(ammo - gun().ammo, shots);
        return ann.shakes - before;
    }
    ShotSpread::Spread next() { return ShotSpread::of(ann, gun(), gun().nextShot()); }
};

std::vector<nlohmann::json> logLines(std::string const& type) {
    std::vector<nlohmann::json> found;
    std::error_code             none;
    int                         files = 0;
    for (auto const& entry : std::filesystem::directory_iterator(fake::dataFolder() / "firing", none)) {
        ++files;
        std::ifstream file(entry.path(), std::ios::binary);
        for (std::string line; std::getline(file, line);) {
            CHECK(!line.contains("Ann") && !line.contains("Cid") && !line.contains("xuid"));
            auto json = nlohmann::json::parse(line, nullptr, false);
            CHECK(json.is_object());
            if (json.is_object() && json["type"] == type) found.push_back(json);
        }
    }
    CHECK_EQ(files, 1);
    return found;
}

bool near(double a, double b, double by = 0.02) { return std::abs(a - b) < by; }

} // namespace

TEST("firing: automatic guns and pistols have the fan, shotguns and sniper rifles spread by stance as ever") {
    Duel duel;
    for (auto const* id : {"ak47", "m4a4", "mdr", "m249", "ump45", "p90", "skorpion", "glock17", "usp_s", "deagle"}) {
        duel.ready(id);
        auto const& config = gunConfig(id);
        CHECK(config.sprayFan.has_value());
        if (!config.sprayFan) continue;
        // or it would close during the spray
        if (config.fire.mode == FireModeEnum::FullyAuto) CHECK(config.sprayFan->restMs > config.fire.rate);
        for (bool moving : {false, true}) { // the first shot
            prop::setNative(duel.ann, prop::kIsMoving, moving);
            CHECK_EQ(duel.next().radians, 0.0);
            CHECK_EQ(duel.next().fan, 0.0);
        }
    }
    struct Case {
        char const* gun;
        double      standing, moving, sneaking;
    };
    for (auto const& [id, standing, moving, sneaking] :
         {Case{"sg200", 0.08, 0.12, 0.06},
          Case{"sawed_off", 0.16, 0.18, 0.13}, Case{"ssg08", 0, 0.3, 0}, Case{"awp", 0, 0.5, 0}}) {
        duel.ready(id);
        CHECK(!gunConfig(id).sprayFan);
        prop::setNative(duel.ann, prop::kIsMoving, false);
        CHECK(near(duel.next().radians, standing, 1e-9));
        prop::setNative(duel.ann, prop::kIsMoving, true);
        CHECK(near(duel.next().radians, moving, 1e-9));
        duel.ann.sneaking = true;
        CHECK(near(duel.next().radians, sneaking, 1e-9));
        duel.ann.sneaking = false;
        CHECK_EQ(duel.next().fan, 0.0);
    }
}

TEST("firing: the AWP hits what it aims at as soon as the scope is open") {
    Duel duel;
    duel.ready("awp");
    duel.away(60);
    fake::aimAt(duel.ann, math::add(duel.cid.pos, Vec3{0, 1, 0}));
    fake::ticks();
    duel.ann.sounds.clear();
    for (int shot = 0; shot < 5; ++shot) {
        float before = duel.cid.health;
        fake::use(duel.ann);
        fake::ticks(1);
        fake::release(duel.ann);
        fake::ticks(5);
        CHECK(duel.cid.health < before);
        fake::ticks(2 * SECOND);
    }
    CHECK(!fake::heard(duel.ann, "random.click"));
}

TEST("firing: the MDR scatters more from burst to burst, but not when there is a pause between them") {
    Duel duel;
    duel.ready("mdr");
    auto burst = [&](int pause) {
        double heat = duel.gun().nextShot().heat;
        fake::click(duel.ann);
        fake::ticks(pause);
        return heat;
    };
    CHECK_EQ(burst(8), 0.0); // as fast as clicking goes
    CHECK(burst(8) > 0.5);
    CHECK(burst(8) > 0.9);
    fake::ticks(SECOND);
    CHECK_EQ(burst(14), 0.0);
    CHECK_EQ(burst(14), 0.0);
}

TEST("firing: the fan of the submachine guns opens faster than that of the rifles") {
    auto const time = [](char const* id) { return gunConfig(id).sprayFan->shots * gunConfig(id).fire.rate; };
    for (auto const* smg : {"ump45", "p90", "skorpion"})
        for (auto const* rifle : {"ak47", "m4a4"}) {
            CHECK(gunConfig(smg).sprayFan->shots < gunConfig(rifle).sprayFan->shots);
            CHECK(time(smg) < time(rifle));
        }
}

TEST("firing: a pistol scatters more and more when clicked faster than it settles, and not at all when clicked slowly") {
    Duel duel;
    struct Case {
        char const* gun;
        int         fast, slow; // ticks from click to click
    };
    for (auto const& [id, fast, slow] : {Case{"glock17", 2, 7}, Case{"glock17", 4, 7}, Case{"usp_s", 2, 7}, Case{"usp_s", 4, 7}, Case{"deagle", 4, 9}, Case{"deagle", 7, 9}}) {
        duel.ready(id);
        auto click = [&](int ticks) {
            double heat = duel.gun().nextShot().heat;
            int    ammo = duel.gun().ammo;
            fake::click(duel.ann);
            CHECK_EQ(duel.gun().ammo, ammo - 1); // none is lost, also at 10 clicks a second (Deagle: 5)
            fake::ticks(ticks);
            return heat;
        };
        double last = -1;
        for (int i = 0; i < 4; ++i) {
            double heat = click(fast);
            CHECK(heat > last + 0.05 || heat == 1.0);
            last = heat;
        }
        CHECK(last > 0.4 || std::string(id) == "deagle"); // 350 ms is not its fastest
        fake::ticks(2 * SECOND);
        for (int i = 0; i < 3; ++i) CHECK_EQ(click(slow), 0.0);
        fake::ticks(2 * SECOND);
    }
}

TEST("firing: wide at once after a jump, and three ticks after walking off a step") {
    Duel  duel;
    auto& ann = duel.ann;
    for (auto const* gun : {"ak47", "p90", "skorpion"}) {
        double const air = 0.10;
        duel.ready(gun);
        double ground = duel.next().radians;

        ann.onGround = false; // a step down
        fake::ticks(2);
        CHECK_EQ(duel.next().radians, ground);
        fake::ticks(1);
        CHECK_EQ(duel.next().radians, air);
        ann.onGround = true;
        fake::ticks();
        CHECK_EQ(duel.next().radians, ground);

        fake::jump(ann); // the level moves the player a tick later
        CHECK_EQ(duel.next().radians, air);
        fake::ticks(1);
        CHECK_EQ(duel.next().radians, air);
        ann.onGround = false;
        fake::ticks(1);
        CHECK_EQ(duel.next().radians, air);
        ann.onGround = true;
        fake::ticks(1);
        CHECK_EQ(duel.next().radians, ground);

        fake::jump(ann); // under a ceiling: it never leaves the ground
        fake::ticks(10);
        CHECK_EQ(duel.next().radians, ground);
    }
}

TEST("firing: Q while the trigger is held stops the AK47 and the UMP45, but the item stays in use") {
    Duel duel;
    for (auto const* gun : {"ak47", "ump45", "m4a4", "awp"}) {
        duel.ready(gun);
        bool slowed = gun == std::string("ak47") || gun == std::string("ump45");
        fake::click(duel.ann); // a reload needs an empty place
        fake::ticks(2 * SECOND);
        fake::use(duel.ann);
        fake::ticks(5);
        fake::drop(duel.ann);
        int ammo = duel.gun().ammo;
        CHECK_EQ(isUsingItem(duel.ann), slowed);
        fake::ticks(10);
        CHECK_EQ(duel.gun().ammo, ammo); // reloading, no shot
        fake::ticks(4 * SECOND);
        CHECK_EQ(duel.gun().ammo, gunConfig(gun).magazine.ammo);
        CHECK_EQ(isUsingItem(duel.ann), slowed);
        fake::release(duel.ann);
        fake::ticks(5);
        CHECK_EQ(duel.gun().ammo, gunConfig(gun).magazine.ammo);
    }
}

TEST("recoil: the fan opens with every shot, up to a limit, and closes quickly after a rest") {
    Duel duel;
    for (auto const& [gun, most] : {std::pair{"ak47", 3.5}, std::pair{"ump45", 2.5}}) {
        duel.ready(gun);
        CHECK(near(gunConfig(gun).sprayFan->most, most, 1e-9));
        GunActor other(gunConfig(gun)); // without the waiting between the shots
        for (int shot = 0; shot < 15; ++shot) {
            auto counted = other.countShot();
            CHECK_EQ(counted.number, shot + 1);
            CHECK(near(counted.heat, std::min((double)shot / gunConfig(gun).sprayFan->shots, 1.0), 1e-9));
            auto spread = ShotSpread::of(duel.ann, other, counted);
            CHECK(near(spread.fan, most * counted.heat, 1e-9));
            CHECK(near(spread.radians, gunConfig(gun).sprayFan->random * counted.heat, 1e-9)); // the first goes to the crosshair
        }
    }
    auto heat = [&] { return duel.gun().nextShot().heat; };
    duel.ready("ak47");
    CHECK_EQ(heat(), 0.0);
    duel.spray(6);
    CHECK(near(heat(), 6.0 / 7, 1e-9));
    fake::ticks(4); // 200 ms
    CHECK(near(heat(), 6.0 / 7, 1e-9));
    fake::ticks(3);
    CHECK(near(heat(), 6.0 / 7 - 0.5, 1e-9));
    duel.spray(1); // goes on from there
    CHECK(near(heat(), 0.5, 1e-9));
    fake::ticks(7);
    CHECK_EQ(heat(), 0.0);

    // belongs to the gun
    duel.spray(3);
    auto& ak = duel.gun();
    fake::select(duel.ann, SECONDARY);
    fake::ticks();
    CHECK(near(ak.nextShot().heat, 3.0 / 7, 1e-9));
    CHECK_EQ(heat(), 0.0);
    duel.ready("ak47");
    duel.spray(3);
    CHECK(!LoadoutManager::setPrimaryFree(duel.ann, "ak47"));
    CHECK(near(heat(), 3.0 / 7, 1e-9));
}

TEST("recoil: the bullets scatter into a fan above the crosshair, further with every shot") {
    Duel duel;
    duel.ready("ak47");
    fake::world().walls.push_back(AABB{Vec3{980, 60, 12.5f}, Vec3{1020, 120, 13}}); // 12 blocks away
    duel.cid.pos = math::add(duel.ann.pos, Vec3{0, 0, 100});
    struct Hole {
        double aside, up; // degrees from the crosshair
    };
    auto holes = [&](int shots) {
        fake::aimAt(duel.ann, math::add(headLocation(duel.ann), Vec3{0, 0, 50}));
        fake::ticks(SECOND);
        fake::world().particles.clear();
        duel.gun().ammo = 30;
        duel.spray(shots);
        fake::ticks(5);
        double            eye = headLocation(duel.ann).y + 0.1;
        std::vector<Hole> found;
        for (auto const& particle : fake::world().particles)
            if (particle.id.starts_with("xblockfire:bullet_hole"))
                found.push_back({std::atan2(particle.at.x - duel.ann.pos.x, 12) * 57.29578, std::atan2(particle.at.y - eye, 12) * 57.29578});
        return found;
    };
    for (bool sneaking : {false, true}) {
        duel.ann.sneaking = sneaking;
        double left = 0, right = 0;
        for (int spray = 0; spray < 5; ++spray) {
            auto found = holes(20);
            CHECK_EQ(found.size(), 20u);
            for (std::size_t i = 0; i < found.size(); ++i) {
                auto [aside, up] = found[i];
                double heat      = std::min((double)i / 7, 1.0);
                double most      = 3.5 * heat * (sneaking ? 0.6 : 1);
                double error     = 0.02 + (sneaking ? 0.45 : 0.75) * heat; // `random` about two axes, and the plane of the wall
                CHECK(std::hypot(aside, up) < most + error);
                CHECK(std::hypot(aside, up) > most / 2 - error);
                CHECK(std::abs(aside) < up + 2 * error); // 45 degrees to either side
                left  = std::min(left, aside);
                right = std::max(right, aside);
            }
        }
        CHECK(left < -0.6);
        CHECK(right > 0.6);
    }
    duel.ann.sneaking = false;

    // straight up there is no "above"
    fake::aimAt(duel.ann, math::add(headLocation(duel.ann), Vec3{0, 50, 0}));
    fake::ticks(SECOND);
    duel.gun().ammo = 30;
    duel.spray(10);
}

TEST("recoil: less spread when crouching but not none, the same standing and walking, and wide in the air") {
    Duel duel;
    struct Case {
        char const* gun;
        double      standing, sneaking, most;
    };
    for (auto const& [gun, standing, sneaking, most] : {Case{"ak47", 0.008, 0.004, 3.5}, Case{"ump45", 0.020, 0.014, 2.5}}) {
        duel.ready(gun);
        auto next = [&] { return ShotSpread::of(duel.ann, duel.gun(), {.number = 20, .heat = 1}); };
        for (bool moving : {false, true}) {
            prop::setNative(duel.ann, prop::kIsMoving, moving);
            CHECK_EQ(next().radians, standing);
            CHECK(near(next().fan, most, 1e-9));
            duel.ann.sneaking = true;
            CHECK_EQ(next().radians, sneaking);
            CHECK(near(next().fan, most * 0.6, 1e-9));
            duel.ann.sneaking = false;
        }
        duel.ann.onGround = false;
        fake::ticks(3);
        CHECK_EQ(next().radians, 0.10);
        duel.ann.onGround = true;
        fake::ticks(1);
        fake::jump(duel.ann);
        CHECK_EQ(next().radians, 0.10);
        fake::ticks(10);
    }
}

TEST("recoil: the camera shakes from the second shot on, harder the wider the fan, and the shots sound normal") {
    Duel duel;
    auto predicted = [&] { return prop::nativeString(duel.ann, "player:predict_gun").value_or(""); };
    for (auto const& [gun, sneaking, most] : {std::tuple{"ak47", false, 0.03}, {"ak47", true, 0.01}, {"ump45", false, 0.03}, {"ump45", true, 0.01}}) {
        duel.ready(gun);
        duel.ann.sneaking = sneaking;
        CHECK_EQ(duel.spray(1), 0);
        fake::ticks(SECOND);
        CHECK_EQ(duel.spray(4), 3);
        CHECK(near(duel.ann.shake, most * 3 / gunConfig(gun).sprayFan->shots, 1e-6));
        CHECK_EQ(duel.spray(9), 9);
        CHECK(near(duel.ann.shake, most, 1e-6));
        CHECK_EQ(duel.ann.pitch[std::string("xblockfire.fire.") + gun], 1.0f);
        fake::ticks(4);
        CHECK_EQ(predicted(), gun); // also for a shot in the middle of the spray
        fake::ticks(SECOND);
    }
}

TEST("firing log: one line per shot of a real player") {
    Duel  duel;
    auto& ann = duel.ann;
    duel.ready("ak47");
    Vec3 aim = math::add(duel.cid.pos, Vec3{0, 1, 0});
    fake::aimAt(ann, aim);
    fake::ticks();
    fake::use(ann);
    for (int i = 0; i < 20; ++i) { // seven shots
        fake::aimAt(ann, aim); // the client says it in every tick
        duel.cid.pos.x += 0.1f; // 2 blocks a second, out of the line after a while
        fake::ticks();
    }
    fake::release(ann);
    fake::ticks(5);

    auto shots = logLines("shot");
    CHECK_EQ(shots.size(), 7u);
    if (shots.size() != 7) return;
    for (std::size_t i = 0; i < shots.size(); ++i) {
        auto const& shot = shots[i];
        CHECK_EQ(shot["gun"], "ak47");
        CHECK_EQ(shot["shot"], (int)i + 1);
        CHECK(near(shot["fan"], 0.5 * (double)i, 0.006));
        CHECK(near(shot["random"], 0.008 / 7 * (double)i, 1e-9));
        CHECK_EQ(shot["inAir"], false);
        CHECK_EQ(shot["held"], i > 0); // was it already, when the shot fell
        CHECK(near(shot["distance"], 12, 0.2));
        CHECK_EQ(shot["shooterSpeed"], 0.0);
    }
    CHECK_EQ(shots[0]["hit"], true);
    CHECK_EQ(shots[6]["hit"], false); // 1.5 blocks beside him
    CHECK(near(shots[6]["targetSpeed"], 2, 0.1));

    // nobody near the crosshair
    fake::ticks(SECOND);
    fake::aimAt(ann, math::add(ann.pos, Vec3{0, 2, -10}));
    fake::ticks(2);
    fake::click(ann);
    fake::ticks(5);
    auto last = logLines("shot").back();
    CHECK_EQ(last["hit"], false);
    CHECK(last["distance"].is_null());
    CHECK(last["targetSpeed"].is_null());

    // not those of bots
    auto count           = logLines("shot").size();
    duel.cid.simulated   = true;
    fake::click(duel.cid);
    fake::ticks(5);
    CHECK_EQ(logLines("shot").size(), count);
}

TEST("firing log: every pull of the trigger, also one that comes too early") {
    Duel duel;
    duel.ready("deagle");
    fake::click(duel.ann);
    fake::ticks(1);
    fake::click(duel.ann);
    auto clicks = logLines("click");
    CHECK_EQ(clicks.size(), 2u);
    if (clicks.size() != 2) return;
    CHECK_EQ(clicks[0]["gun"], "deagle");
    CHECK_EQ(clicks[0]["wait"], 0);
    CHECK_EQ(clicks[1]["wait"], gunConfig("deagle").fire.rate - 50);
    CHECK_EQ(logLines("shot").size(), 1u);
}

TEST("firing log: the walking speed with and without the trigger, from a straight walk") {
    Duel  duel;
    auto& ann = duel.ann;
    duel.ready("ak47");
    auto walk = [&](float perTick, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            ann.pos.x += perTick;
            fake::ticks();
        }
    };
    walk(0.2f, 60);
    fake::use(ann);
    walk(0.15f, 60);
    fake::release(ann);
    fake::ticks(5);

    auto lines = logLines("walk");
    CHECK_EQ(lines.size(), 2u);
    if (lines.size() != 2) return;
    CHECK_EQ(lines[0]["gun"], "ak47");
    CHECK_EQ(lines[0]["held"], false);
    CHECK(near(lines[0]["speed"], 4));
    CHECK(lines[0]["share"].is_null());
    CHECK_EQ(lines[1]["held"], true);
    CHECK(near(lines[1]["speed"], 3));
    CHECK(near(lines[1]["share"], 0.75, 0.011));

    // to and fro, as in a duel: says nothing about the speed
    for (int i = 0; i < 20; ++i) walk(i % 2 ? 0.2f : -0.2f, 6);
    CHECK_EQ(logLines("walk").size(), 2u);
}

