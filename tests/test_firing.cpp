// The prototype "slower while firing" (AK47, UMP45, AWP): what a shot's spread depends on, the opening fan, and the log of
// the test servers. Most of these tests use the recoil mode "step".

#include "GameTest.h"

#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/combat/weapon/systems/gun/Recoil.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/util/Property.h"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <string>
#include <utility>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr int PRIMARY = 0, SECONDARY = 1, KNIFE = 2;

// Ann shoots at Cid, who does not die, 12 blocks away. In a deathmatch bullets never run out.
struct Duel {
    struct Server : Game {
        Server(std::string const& mode, bool sprayLimit) {
            fake::disable();
            fake::setConfig<WeaponSettings::Config>("weapon.json", [=](auto& config) {
                config.recoilMode = mode;
                config.sprayLimit = sprayLimit;
            });
            fake::enable();
            fake::ticks(10);
        }
    } game;
    fake::Actor& ann = game.attacker("Ann");
    fake::Actor& cid = game.defender("Cid");

    explicit Duel(std::string const& mode = "step", bool sprayLimit = true) : game(mode, sprayLimit) {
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

    // Holds the trigger for this many shots of an automatic gun. How many were wide, by the shake of the camera.
    int spray(int shots) {
        int before = ann.shakes, ammo = gun().ammo;
        fake::use(ann);
        for (int t = 0; t < 10 * SECOND && gun().ammo > ammo - shots; ++t) fake::ticks();
        fake::release(ann);
        CHECK_EQ(ammo - gun().ammo, shots);
        return ann.shakes - before;
    }
    // Looks through the scope for this long, then fires. Whether the shot was wide.
    bool scoped(int ticks) {
        int before = ann.shakes, ammo = gun().ammo;
        fake::use(ann);
        fake::ticks(ticks);
        fake::release(ann);
        CHECK_EQ(ammo - gun().ammo, 1);
        fake::ticks(2 * SECOND);
        return ann.shakes > before;
    }
    bool nextIsWide() { return ShotSpread::of(ann, gun(), gun().nextShot()).wide(); }
    double nextSpread(int scopedMs = 0) { return ShotSpread::of(ann, gun(), gun().nextShot(), scopedMs).radians; }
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

TEST("firing: the same spread standing, crouching and walking") {
    Duel duel;
    struct Case {
        char const* gun;
        double      accurate;
    };
    for (auto const& [gun, accurate] : {Case{"ak47", 0.004}, Case{"ump45", 0.020}, Case{"awp", 0}}) {
        duel.ready(gun);
        for (bool sneaking : {false, true})
            for (bool moving : {false, true}) {
                duel.ann.sneaking = sneaking;
                prop::setNative(duel.ann, prop::kIsMoving, moving);
                CHECK_EQ(duel.nextSpread(500), accurate);
            }
        duel.ann.sneaking = false;
        prop::setNative(duel.ann, prop::kIsMoving, false);
    }
    // the others as before
    duel.ready("m4a4");
    CHECK_EQ(duel.nextSpread(), 0.025);
    prop::setNative(duel.ann, prop::kIsMoving, true);
    CHECK_EQ(duel.nextSpread(), 0.05);
    duel.ann.sneaking = true;
    CHECK_EQ(duel.nextSpread(), 0.001);
}

TEST("firing: the first five shots of the AK47 hit what a walking shooter aims at 30 blocks away") {
    Duel duel;
    duel.ready("ak47");
    prop::setNative(duel.ann, prop::kIsMoving, true);
    duel.away(30);
    fake::aimAt(duel.ann, math::add(duel.cid.pos, Vec3{0, 1, 0}));
    fake::ticks();
    float before = duel.cid.health;
    duel.spray(5);
    fake::ticks(5);
    CHECK_EQ(std::lround(before - duel.cid.health), 5 * LoadoutManager::applyArmorReduction(duel.cid, gunConfig("ak47").damage.far.body));
}

TEST("firing: the spray is accurate for a number of shots, and again after a pause of 0.4 s") {
    Duel duel;
    duel.ready("ak47");
    CHECK_EQ(duel.spray(8), 3);
    CHECK_EQ(duel.nextSpread(), 0.035);
    fake::ticks(7); // 350 ms after the last shot
    CHECK(duel.nextIsWide());
    fake::ticks(1);
    CHECK(!duel.nextIsWide());
    CHECK_EQ(duel.spray(5), 0);

    duel.ready("ump45");
    CHECK_EQ(duel.spray(6), 0);
    CHECK_EQ(duel.nextSpread(), 0.035);

    // letting go does not start a new one: seven clicks as fast as the gun fires
    duel.ready("ak47");
    int before = duel.ann.shakes;
    for (int i = 0; i < 7; ++i) {
        fake::click(duel.ann);
        fake::ticks(4);
    }
    CHECK_EQ(duel.ann.shakes - before, 2);
}

TEST("firing: the spray belongs to the gun, also when it is put away or another one is bought") {
    Duel duel;
    duel.ready("ak47");
    duel.spray(5);
    auto& ak = duel.gun();
    fake::select(duel.ann, SECONDARY);
    fake::ticks();
    CHECK_EQ(ak.nextShot().number, 6);
    CHECK_EQ(duel.gun().nextShot().number, 1);
    fake::select(duel.ann, PRIMARY);
    fake::ticks();
    CHECK(duel.nextIsWide());

    duel.ready("ak47");
    duel.spray(5);
    CHECK(!LoadoutManager::setPrimaryFree(duel.ann, "ak47"));
    CHECK_EQ(duel.gun().ammo, 30); // a new one
    CHECK_EQ(duel.gun().nextShot().number, 6);
    CHECK(duel.nextIsWide());
}

TEST("firing: without the spray limit every shot on the ground is accurate") {
    Duel duel("step", false);
    duel.ready("ak47");
    CHECK_EQ(duel.spray(12), 0);
    CHECK_EQ(duel.nextSpread(), 0.004);
    duel.ann.onGround = false;
    fake::ticks(3);
    CHECK_EQ(duel.nextSpread(), 0.10);
}

TEST("firing: wide at once after a jump, and three ticks after walking off a step") {
    Duel  duel;
    auto& ann = duel.ann;
    for (auto const* gun : {"ak47", "ump45", "awp"}) {
        double air = std::string(gun) == "awp" ? 0.5 : 0.10;
        duel.ready(gun);
        double ground = duel.nextSpread(1000);

        ann.onGround = false; // a step down
        fake::ticks(2);
        CHECK_EQ(duel.nextSpread(1000), ground);
        fake::ticks(1);
        CHECK_EQ(duel.nextSpread(1000), air);
        ann.onGround = true;
        fake::ticks();
        CHECK_EQ(duel.nextSpread(1000), ground);

        fake::jump(ann); // the level moves the player a tick later
        CHECK_EQ(duel.nextSpread(1000), air);
        fake::ticks(1);
        CHECK_EQ(duel.nextSpread(1000), air);
        ann.onGround = false;
        fake::ticks(1);
        CHECK_EQ(duel.nextSpread(1000), air);
        ann.onGround = true;
        fake::ticks(1);
        CHECK_EQ(duel.nextSpread(1000), ground);

        fake::jump(ann); // under a ceiling: it never leaves the ground
        fake::ticks(10);
        CHECK_EQ(duel.nextSpread(1000), ground);
    }
}

TEST("firing: the AWP is accurate after half a second in the scope, and clicks then") {
    Duel  duel;
    auto& ann   = duel.ann;
    auto  click = [&] { return fake::heard(ann, "random.click"); };
    duel.ready("awp");
    CHECK_EQ(duel.nextSpread(490), 0.5);
    CHECK_EQ(duel.nextSpread(500), 0.0);

    ann.sounds.clear();
    CHECK(duel.scoped(9)); // 450 ms
    CHECK(!click());
    prop::setNative(ann, prop::kIsMoving, true);
    CHECK(!duel.scoped(10));
    CHECK(click());

    // not while a shot is not possible yet: 0.5 s in the scope, but the bolt takes a second
    fake::click(ann);
    ann.sounds.clear();
    fake::use(ann);
    fake::ticks(15);
    CHECK(!click());
    fake::ticks(5);
    CHECK_EQ(std::ranges::count(ann.sounds, "random.click"), 1);
    fake::ticks(20);
    CHECK_EQ(std::ranges::count(ann.sounds, "random.click"), 1);
    fake::release(ann);

    // the client sends the use again while it is held: the scope has been open all the time
    fake::ticks(2 * SECOND);
    int before = ann.shakes;
    fake::use(ann);
    fake::ticks(8);
    fake::use(ann);
    fake::ticks(4);
    fake::release(ann);
    CHECK_EQ(ann.shakes, before);

    // put away in the scope
    fake::ticks(2 * SECOND);
    ann.sounds.clear();
    fake::use(ann);
    fake::ticks(5);
    fake::select(ann, KNIFE);
    fake::ticks(20);
    CHECK(!click());
}

TEST("firing: a wide shot sounds lower, for the shooter alone") {
    Duel duel;
    duel.ready("ak47");
    duel.spray(5);
    CHECK_EQ(duel.ann.pitch["xblockfire.fire.ak47"], 1.0f);
    fake::ticks(SECOND);
    duel.spray(6);
    CHECK(duel.ann.pitch["xblockfire.fire.ak47"] < 1.0f);
    CHECK(!duel.cid.pitch.contains("xblockfire.fire.ak47.3d")); // played at a place, not to him alone

    // the client would play the first shot of a press at the normal pitch: the server does it instead
    auto predicted = [&] { return prop::nativeString(duel.ann, "player:predict_gun").value_or(""); };
    fake::ticks(5);
    CHECK_EQ(predicted(), "none");
    fake::ticks(5);
    CHECK_EQ(predicted(), "ak47");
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
    Duel duel("fan");
    for (auto const& [gun, most] : {std::pair{"ak47", 3.5}, std::pair{"ump45", 2.5}}) {
        duel.ready(gun);
        CHECK(near(gunConfig(gun).sprayFan->most, most, 1e-9));
        CHECK(gunConfig(gun).sprayFan->restMs > gunConfig(gun).fire.rate); // or it would close during the spray
        GunActor other(gunConfig(gun)); // without the waiting between the shots
        for (int shot = 0; shot < 15; ++shot) {
            auto counted = other.countShot();
            CHECK_EQ(counted.number, shot + 1);
            CHECK(near(counted.heat, std::min(shot * 0.1, 1.0), 1e-9));
            auto spread = ShotSpread::of(duel.ann, other, counted);
            CHECK(near(spread.fan, most * counted.heat, 1e-9));
            CHECK(near(spread.radians, gunConfig(gun).sprayFan->random * counted.heat, 1e-9)); // the first goes to the crosshair
        }
    }
    auto heat = [&] { return duel.gun().nextShot().heat; };
    duel.ready("ak47");
    CHECK_EQ(heat(), 0.0);
    duel.spray(9);
    CHECK(near(heat(), 0.9, 1e-9));
    fake::ticks(4); // 200 ms
    CHECK(near(heat(), 0.9, 1e-9));
    fake::ticks(3);
    CHECK(near(heat(), 0.4, 1e-9));
    duel.spray(1); // goes on from there
    CHECK(near(heat(), 0.5, 1e-9));
    fake::ticks(7);
    CHECK_EQ(heat(), 0.0);

    // belongs to the gun
    duel.spray(3);
    auto& ak = duel.gun();
    fake::select(duel.ann, SECONDARY);
    fake::ticks();
    CHECK(near(ak.nextShot().heat, 0.3, 1e-9));
    CHECK_EQ(heat(), 0.0);
    duel.ready("ak47");
    duel.spray(3);
    CHECK(!LoadoutManager::setPrimaryFree(duel.ann, "ak47"));
    CHECK(near(heat(), 0.3, 1e-9));
}

TEST("recoil: the bullets scatter into a fan above the crosshair, further with every shot") {
    Duel duel("fan");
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
                double heat      = std::min(0.1 * (double)i, 1.0);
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

    Recoil::setMode(Recoil::Mode::Step); // at once
    for (auto const& hole : holes(5)) CHECK(std::hypot(hole.aside, hole.up) < 0.75);
}

TEST("recoil: less spread when crouching but not none, the same standing and walking, and wide in the air") {
    Duel duel("fan");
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
    duel.ready("awp"); // as before
    CHECK_EQ(duel.nextSpread(490), 0.5);
    CHECK_EQ(duel.nextSpread(500), 0.0);
}

TEST("recoil: the camera shakes harder the wider the fan, up to a limit, and the shots sound normal") {
    Duel duel("fan");
    auto predicted = [&] { return prop::nativeString(duel.ann, "player:predict_gun").value_or(""); };
    duel.ready("ak47");
    CHECK_EQ(duel.spray(1), 1);
    CHECK(near(duel.ann.shake, 0.02, 1e-6));
    fake::ticks(SECOND);
    CHECK_EQ(duel.spray(6), 6);
    CHECK(near(duel.ann.shake, 0.04, 1e-6));
    CHECK_EQ(duel.spray(9), 9);
    CHECK(near(duel.ann.shake, 0.06, 1e-6));
    // crouching: far less, and still more with every shot
    duel.ann.sneaking = true;
    fake::ticks(SECOND);
    duel.gun().ammo = 30;
    CHECK_EQ(duel.spray(1), 1);
    CHECK(near(duel.ann.shake, 0.01, 1e-6));
    CHECK_EQ(duel.spray(14), 14);
    CHECK(near(duel.ann.shake, 0.02, 1e-6));
    duel.ann.sneaking = false;
    CHECK_EQ(duel.ann.pitch["xblockfire.fire.ak47"], 1.0f);
    fake::ticks(4);
    CHECK_EQ(predicted(), "ak47"); // also for a shot in the middle of the spray
}

TEST("recoil: the mode of weapon.json, and of the command until the next start") {
    {
        Duel duel("step");
        CHECK(Recoil::mode() == Recoil::Mode::Step);
        Recoil::setMode(Recoil::Mode::Fan);
        CHECK(Recoil::mode() == Recoil::Mode::Fan);
    }
    Duel unknown("climb"); // there was one
    CHECK(Recoil::mode() == Recoil::Mode::Fan);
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
        CHECK_EQ(shot["spread"], i < 5 ? "accurate" : "wide");
        CHECK(i < 5 ? shot["reason"].is_null() : shot["reason"] == "spray");
        CHECK_EQ(shot["mode"], "step");
        CHECK_EQ(shot["fan"], 0.0);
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

