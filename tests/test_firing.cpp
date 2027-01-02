// What a shot's spread depends on (SprayFan or stance), the shaking of the camera, and Q with the trigger of a gun held that
// slows its shooter down.

#include "GameTest.h"

#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/util/Property.h"

#include <algorithm>
#include <cmath>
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
    ShotSpread::Spread next() { return ShotSpread::of(ann, gun(), gun().heat()); }
};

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
         {Case{"sg200", 0.05, 0.075, 0.0375},
          Case{"sawed_off", 0.14, 0.1575, 0.114}, Case{"ssg08", 0, 0.3, 0}, Case{"awp", 0, 0.5, 0}}) {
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
        double heat = duel.gun().heat();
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
            double heat = duel.gun().heat();
            int    ammo = duel.gun().ammo;
            fake::click(duel.ann);
            CHECK_EQ(duel.gun().ammo, ammo - 1); // none is lost, also at 10 clicks a second (Deagle: 5)
            fake::ticks(ticks);
            return heat;
        };
        double last = -1;
        for (int i = 0; i < 4; ++i) {
            double heat = click(fast);
            // one shot opens the fan of the Deagle: from the second on it is the same every time
            CHECK(heat > last + 0.05 || heat == 1.0 || (gunConfig(id).sprayFan->shots == 1 && heat == last));
            last = heat;
        }
        CHECK(last > 0.4 || std::string(id) == "deagle"); // 350 ms is not its fastest
        fake::ticks(2 * SECOND);
        for (int i = 0; i < 3; ++i) CHECK_EQ(click(slow), 0.0);
        fake::ticks(2 * SECOND);
    }
}

TEST("firing: a jump never makes a shot tighter than on the ground") {
    Duel  duel;
    auto& ann = duel.ann;
    for (auto const& product : shopCatalog()) {
        if (!product.isGun() || !gunConfig(product.productId).sprayFan) continue;
        for (bool sneaks : {false, true}) {
            duel.ready(product.productId);
            ann.sneaking = sneaks;
            for (double heat : {0.0, 0.5, 1.0}) {
                ann.onGround = true;
                fake::ticks();
                auto ground  = ShotSpread::of(ann, duel.gun(), heat);
                ann.onGround = false;
                fake::ticks(3);
                auto air = ShotSpread::of(ann, duel.gun(), heat);
                CHECK(air.radians >= ground.radians);
                CHECK(air.fan >= ground.fan);
                CHECK(air.radians >= 0.10);
            }
            ann.onGround = true;
            ann.sneaking = false;
        }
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

TEST("firing: every automatic gun slows its shooter down while the trigger is held, no other gun does") {
    for (auto const* gun : {"glock17", "usp_s", "skorpion", "deagle", "ak47", "m4a4", "mdr", "m249", "ump45", "p90", "sg200", "sawed_off", "ssg08", "awp"}) {
        auto const& fire = gunConfig(gun).fire;
        CHECK_EQ(fire.walkWhenHeld < 1, fire.mode == FireModeEnum::FullyAuto);
    }
}

TEST("firing: Q while the trigger is held stops a gun that slows the shooter down, but the item stays in use") {
    Duel duel;
    for (auto [gun, slowed] : {std::pair{"ak47", true}, std::pair{"ump45", true}, std::pair{"m4a4", true}, std::pair{"p90", true}, std::pair{"skorpion", true},
                               std::pair{"m249", true}, std::pair{"mdr", false}, std::pair{"awp", false}}) {
        duel.ready(gun);
        fake::click(duel.ann); // a reload needs an empty place
        fake::ticks(2 * SECOND);
        fake::use(duel.ann);
        fake::ticks(5);
        fake::drop(duel.ann);
        int ammo = duel.gun().ammo;
        CHECK_EQ(isUsingItem(duel.ann), slowed);
        fake::ticks(10);
        CHECK_EQ(duel.gun().ammo, ammo); // reloading, no shot
        fake::ticks(5 * SECOND); // the M249 takes 4.5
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
        GunActor other(gunConfig(gun), kFirstRoom); // without the waiting between the shots
        for (int shot = 0; shot < 15; ++shot) {
            double counted = other.countShot();
            CHECK(near(counted, std::min((double)shot / gunConfig(gun).sprayFan->shots, 1.0), 1e-9));
            auto spread = ShotSpread::of(duel.ann, other, counted);
            CHECK(near(spread.fan, most * counted, 1e-9));
            CHECK(near(spread.radians, gunConfig(gun).sprayFan->random * counted, 1e-9)); // the first goes to the crosshair
        }
    }
    auto heat = [&] { return duel.gun().heat(); };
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
    CHECK(near(ak.heat(), 3.0 / 7, 1e-9));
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
        auto next = [&] { return ShotSpread::of(duel.ann, duel.gun(), 1); };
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

TEST("recoil: the camera shakes from the first shot on, harder the wider the fan") {
    Duel duel;
    auto predicted = [&] { return prop::nativeString(duel.ann, "player:predict_gun").value_or(""); };
    for (auto const& [gun, sneaking, most] : {std::tuple{"ak47", false, 0.03}, {"ak47", true, 0.01}, {"ump45", false, 0.03}, {"ump45", true, 0.01}}) {
        duel.ready(gun);
        duel.ann.sneaking = sneaking;
        CHECK_EQ(duel.spray(1), 1);
        CHECK(near(duel.ann.shake, most * 0.5, 1e-6)); // the fan is closed: half of it counts
        fake::ticks(SECOND);
        CHECK_EQ(duel.spray(4), 4);
        CHECK(near(duel.ann.shake, most * std::max(3.0 / gunConfig(gun).sprayFan->shots, 0.5), 1e-6));
        CHECK_EQ(duel.spray(9), 9);
        CHECK(near(duel.ann.shake, most, 1e-6));
        fake::ticks(4);
        CHECK_EQ(predicted(), gun); // also for a shot in the middle of the spray
        fake::ticks(SECOND);
    }
}
