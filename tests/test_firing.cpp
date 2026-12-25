// The prototype "slower while firing" (AK47, UMP45, AWP): what a shot's spread depends on.

#include "GameTest.h"

#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/bullet/ShotSpread.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/util/Property.h"

#include <cmath>
#include <algorithm>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr int PRIMARY = 0, SECONDARY = 1, KNIFE = 2;

// Ann shoots at Cid, who does not die, 12 blocks away. In a deathmatch bullets never run out.
struct Duel {
    struct Server : Game {
        explicit Server(bool sprayLimit) {
            if (sprayLimit) return;
            fake::disable();
            fake::setConfig<WeaponSettings::Config>("weapon.json", [](auto& config) { config.sprayLimit = false; });
            fake::enable();
            fake::ticks(10);
        }
    } game;
    fake::Actor& ann = game.attacker("Ann");
    fake::Actor& cid = game.defender("Cid");

    explicit Duel(bool sprayLimit = true) : game(sprayLimit) {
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
        while (gun().ammo > ammo - shots) fake::ticks();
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
    bool nextIsWide() { return ShotSpread::of(ann, gun(), gun().sprayLength() + 1).wide(); }
    double nextSpread(int scopedMs = 0) { return ShotSpread::of(ann, gun(), gun().sprayLength() + 1, scopedMs).radians; }
};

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
    CHECK_EQ(ak.sprayLength(), 5);
    CHECK_EQ(duel.gun().sprayLength(), 0);
    fake::select(duel.ann, PRIMARY);
    fake::ticks();
    CHECK(duel.nextIsWide());

    duel.ready("ak47");
    duel.spray(5);
    CHECK(!LoadoutManager::setPrimaryFree(duel.ann, "ak47"));
    CHECK_EQ(duel.gun().ammo, 30); // a new one
    CHECK_EQ(duel.gun().sprayLength(), 5);
    CHECK(duel.nextIsWide());
}

TEST("firing: without the spray limit every shot on the ground is accurate") {
    Duel duel(false);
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
