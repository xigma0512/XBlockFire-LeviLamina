// The prototype "slower while firing" (AK47, UMP45, AWP): what a shot's spread depends on, the climbing recoil, and the log of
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
#include <deque>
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
    bool nextIsWide() { return ShotSpread::of(ann, gun(), gun().sprayLength() + 1).wide(); }
    double nextSpread(int scopedMs = 0) { return ShotSpread::of(ann, gun(), gun().sprayLength() + 1, scopedMs).radians; }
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

TEST("recoil: every shot climbs, up to a limit, and the climb goes back evenly after a rest") {
    Duel duel("climb");
    struct Case {
        char const* gun;
        double      perShot, most;
        int         rate;
    };
    for (auto const& [gun, perShot, most, rate] : {Case{"ak47", 0.4, 4.5, 150}, Case{"ump45", 0.25, 3.0, 140}}) {
        duel.ready(gun);
        GunActor other(gunConfig(gun)); // without the waiting between the shots
        for (int shot = 0; shot < 15; ++shot) {
            auto   counted = other.countShot();
            double climb   = std::min(perShot * shot, most);
            CHECK_EQ(counted.number, shot + 1);
            CHECK(near(counted.climb, climb, 1e-9));
            CHECK(near(counted.rise, std::min(perShot, most - climb), 1e-9));
        }
    }
    duel.ready("ak47");
    CHECK_EQ(duel.gun().climb(), 0.0);
    duel.spray(3);
    CHECK(near(duel.gun().climb(), 1.2, 1e-9));
    fake::ticks(4); // 200 ms
    CHECK(near(duel.gun().climb(), 1.2, 1e-9));
    fake::ticks(3);
    CHECK(near(duel.gun().climb(), 0.6, 1e-9));
    duel.spray(1); // goes on from there
    CHECK(near(duel.gun().climb(), 1.0, 1e-9));
    fake::ticks(9);
    CHECK(near(duel.gun().climb(), 1.0 / 6, 1e-9));
    fake::ticks(1);
    CHECK_EQ(duel.gun().climb(), 0.0);

    // belongs to the gun
    duel.spray(3);
    auto& ak = duel.gun();
    fake::select(duel.ann, SECONDARY);
    fake::ticks();
    CHECK(near(ak.climb(), 1.2, 1e-9));
    CHECK_EQ(duel.gun().climb(), 0.0);
    duel.ready("ak47");
    duel.spray(3);
    CHECK(!LoadoutManager::setPrimaryFree(duel.ann, "ak47"));
    CHECK(near(duel.gun().climb(), 1.2, 1e-9));
}

TEST("recoil: the climb is the same in every stance, and lifts the bullets above the crosshair") {
    Duel duel("climb");
    duel.ready("ak47");
    fake::world().walls.push_back(AABB{Vec3{990, 80, 12.5f}, Vec3{1010, 100, 13}}); // 12 blocks away
    duel.cid.pos = math::add(duel.ann.pos, Vec3{0, 0, 100});
    // the heights of the bullet holes, as degrees above the crosshair
    auto holes = [&](int shots) {
        fake::look(duel.ann, {0, 0});
        fake::ticks(SECOND);
        fake::world().particles.clear();
        duel.gun().ammo = 30;
        duel.spray(shots);
        fake::ticks(5);
        double              eye = headLocation(duel.ann).y + 0.1;
        std::vector<double> found;
        for (auto const& particle : fake::world().particles)
            if (particle.id.starts_with("xblockfire:bullet_hole")) found.push_back(std::atan2(particle.at.y - eye, 12) * 57.29578);
        return found;
    };
    for (bool sneaking : {false, true})
        for (bool moving : {false, true}) {
            duel.ann.sneaking = sneaking;
            prop::setNative(duel.ann, prop::kIsMoving, moving);
            auto heights = holes(14);
            CHECK_EQ(heights.size(), 14u);
            double by = sneaking ? 0.5 : 0.95; // 0.004 or 0.008 rad about two axes, at most
            for (std::size_t i = 0; i < heights.size(); ++i) CHECK(near(heights[i], std::min(0.4 * (double)i, 4.5), by));
        }
    duel.ann.sneaking = false;

    // the others: at once by the command
    for (auto mode : {Recoil::Mode::View, Recoil::Mode::Step}) {
        Recoil::setMode(mode);
        for (double height : holes(5)) CHECK(near(height, 0, 0.95));
    }
}

TEST("recoil: a small deviation, less when crouching but not none, and wide in the air") {
    Duel duel("climb");
    struct Case {
        char const* gun;
        double      standing, sneaking;
    };
    for (auto mode : {Recoil::Mode::Climb, Recoil::Mode::View})
        for (auto const& [gun, standing, sneaking] : {Case{"ak47", 0.008, 0.004}, Case{"ump45", 0.020, 0.014}}) {
            Recoil::setMode(mode);
            duel.ready(gun);
            duel.spray(8); // later shots, too
            for (bool moving : {false, true}) {
                prop::setNative(duel.ann, prop::kIsMoving, moving);
                CHECK_EQ(duel.nextSpread(), standing);
                duel.ann.sneaking = true;
                CHECK_EQ(duel.nextSpread(), sneaking);
                duel.ann.sneaking = false;
            }
            duel.ann.onGround = false;
            fake::ticks(3);
            CHECK_EQ(duel.nextSpread(), 0.10);
            duel.ann.onGround = true;
            fake::ticks(1);
            fake::jump(duel.ann);
            CHECK_EQ(duel.nextSpread(), 0.10);
            fake::ticks(10);
        }
    duel.ready("awp"); // as before
    CHECK_EQ(duel.nextSpread(490), 0.5);
    CHECK_EQ(duel.nextSpread(500), 0.0);
}

TEST("recoil: climbing shots sound normal, shake the camera a little each, and the view kick not at all") {
    Duel duel("climb");
    auto predicted = [&] { return prop::nativeString(duel.ann, "player:predict_gun").value_or(""); };
    duel.ready("ak47");
    CHECK_EQ(duel.spray(9), 9);
    CHECK_EQ(duel.ann.pitch["xblockfire.fire.ak47"], 1.0f);
    fake::ticks(4);
    CHECK_EQ(predicted(), "ak47"); // also for a shot in the middle of the spray

    Recoil::setMode(Recoil::Mode::View);
    CHECK_EQ(duel.spray(9), 0);
    CHECK_EQ(duel.ann.pitch["xblockfire.fire.ak47"], 1.0f);
}

namespace {

// Ann's client in the mode "view". What the server sends arrives `latency` ticks later and replaces the pitch.
struct Client {
    Duel&  duel;
    int    latency = 0;
    bool   obeys   = true;
    double up      = 0; // degrees

    void tick(double mouse = 0) {
        duel.ann.ping = latency * 50;
        for (; mSeen < duel.ann.turned.size(); ++mSeen) mWay.push_back({mTick + latency, -(double)duel.ann.turned[mSeen].x});
        for (; !mWay.empty() && mWay.front().first <= mTick; mWay.pop_front())
            if (obeys) up = mWay.front().second;
        up += mouse;
        fake::look(duel.ann, {(float)-up, 90});
        fake::ticks();
        ++mTick;
    }
    // Holds the trigger for these shots; `mouse` moves the view in every tick.
    void spray(int shots, std::function<double()> const& mouse = [] { return 0.0; }) {
        int ammo = duel.gun().ammo;
        fake::use(duel.ann);
        for (int t = 0; t < 10 * SECOND && duel.gun().ammo > ammo - shots; ++t) tick(mouse());
        fake::release(duel.ann);
    }
    void wait(int ticks) {
        while (ticks-- > 0) tick();
    }
    std::size_t sent() const { return duel.ann.turned.size(); }

    std::deque<std::pair<int, double>> mWay{};
    std::size_t                        mSeen = 0;
    int                                mTick = 0;
};

} // namespace

TEST("view kick: every shot lifts the view once, whatever the ping, and it comes back by itself") {
    for (int latency : {0, 1, 2, 4}) {
        Duel duel("view");
        duel.ready("ak47");
        Client client{.duel = duel, .latency = latency, .up = -10};
        client.wait(5);
        CHECK_EQ(client.sent(), 0u);
        double highest = client.up;
        client.spray(5);
        CHECK_EQ(duel.ann.turned.back().y, 90.0f);
        for (int i = 0; i < 4 + latency; ++i) {
            highest = std::max(highest, client.up);
            client.tick();
        }
        highest = std::max(highest, client.up);
        CHECK(near(highest, -10 + 5 * 0.4, 0.01));
        for (std::size_t i = 1; i < 5; ++i) CHECK(duel.ann.turned[i].x < duel.ann.turned[i - 1].x); // the kicks
        client.wait(6);
        CHECK(client.up < highest - 0.1); // on the way, not at once
        client.wait(SECOND);
        CHECK(near(client.up, -10, 0.11));
        CHECK(client.sent() <= 5u + 4);
        auto sent = client.sent();
        client.wait(2 * SECOND);
        CHECK_EQ(client.sent(), sent);
    }
}

TEST("view kick: what the player pulls down is not given back") {
    for (int latency : {0, 1, 2}) {
        // against all of it
        Duel duel("view");
        duel.ready("ak47");
        Client client{.duel = duel, .latency = latency};
        client.wait(5);
        client.spray(8, [&] { return -client.up; });
        for (int i = 0; i < 8 + 2 * latency; ++i) client.tick(-client.up); // the last kick
        CHECK(near(client.up, 0, 0.01));
        auto sent = client.sent();
        client.wait(2 * SECOND);
        CHECK_EQ(client.sent(), sent);
        CHECK(near(client.up, 0, 0.01));

        // against a part: never below where it began
        client.wait(5);
        client.spray(8, [&] { return client.up > 0 ? -0.05 : 0; });
        double lowest = client.up;
        for (int i = 0; i < 2 * SECOND; ++i) {
            client.tick();
            lowest = std::min(lowest, client.up);
        }
        CHECK(lowest > -0.01);
        CHECK(client.up < 0.2);

        // more than all of it: the view stays there
        client.wait(5);
        client.spray(3);
        client.wait(1 + latency);
        client.tick(-5);
        double pulled = client.up;
        client.wait(2 * SECOND);
        CHECK(near(client.up, pulled, 0.01));
    }
}

TEST("view kick: pulling down evenly holds the view, also when every kick undoes a part of it") {
    for (int latency : {0, 1, 2, 3}) {
        Duel duel("view");
        duel.ready("ak47");
        Client client{.duel = duel, .latency = latency};
        client.wait(5);
        double highest = 0, lowest = 0;
        client.spray(11, [&] { // as many as climb
            highest = std::max(highest, client.up);
            lowest  = std::min(lowest, client.up);
            return client.sent() > 0 ? -0.4 / 3 : 0; // three ticks from shot to shot
        });
        CHECK(highest < 1); // without the mouse: 4.4
        CHECK(lowest > -1);
        client.wait(2 * SECOND);
        CHECK(near(client.up, 0, 1));
    }
}

TEST("view kick: the way back ends when the player moves the view") {
    for (double mouse : {1.5, -1.5}) {
        Duel duel("view");
        duel.ready("ak47");
        Client client{.duel = duel};
        client.wait(5);
        client.spray(10);
        client.wait(6); // on the way back
        double before = client.up;
        CHECK(before < 10 * 0.4 - 0.1);
        CHECK(before > 1);
        client.tick(mouse);
        client.tick(); // a step may have been on the way
        double after = client.up;
        auto   sent  = client.sent();
        client.wait(2 * SECOND);
        CHECK_EQ(client.sent(), sent);
        CHECK_EQ(client.up, after);
    }
}

TEST("view kick: firing again on the way back goes on from there") {
    Duel duel("view");
    duel.ready("ak47");
    Client client{.duel = duel};
    client.wait(5);
    client.spray(5);
    client.wait(7);
    client.spray(3);
    client.wait(2);
    CHECK(client.up > 3 * 0.4);
    CHECK(client.up < 8 * 0.4);
    client.wait(2 * SECOND);
    CHECK(near(client.up, 0, 0.11));
}

TEST("view kick: a client that does not obey is not turned down afterwards") {
    Duel duel("view");
    duel.ready("ak47");
    Client client{.duel = duel, .obeys = false};
    client.wait(5);
    client.spray(5);
    client.wait(1); // the last shot waits for the next input
    CHECK_EQ(client.sent(), 5u);
    client.wait(2 * SECOND);
    CHECK_EQ(client.sent(), 5u);
}

TEST("view kick: not above the zenith, not for bots and the dead, not in the other modes") {
    Duel duel("view");
    auto& ann = duel.ann;
    duel.ready("ak47");
    Client client{.duel = duel, .up = 89.5};
    client.wait(5);
    client.spray(5);
    client.wait(1);
    CHECK_EQ(ann.turned.back().x, -90.0f);
    CHECK(std::ranges::all_of(ann.turned, [](Vec2 const& rot) { return rot.x >= -90; }));
    client.wait(2 * SECOND);

    auto sent     = client.sent();
    ann.simulated = true;
    client.spray(3);
    client.wait(2);
    ann.simulated = false;
    client.wait(2 * SECOND);
    CHECK_EQ(client.sent(), sent);

    for (auto mode : {Recoil::Mode::Climb, Recoil::Mode::Step}) {
        Recoil::setMode(mode);
        client.spray(5);
        client.wait(2 * SECOND);
        CHECK_EQ(client.sent(), sent);
    }
    Recoil::setMode(Recoil::Mode::View);
    client.up = 0;
    client.wait(5);
    client.spray(5);
    client.wait(2);
    sent = client.sent();
    fake::hurt(ann, nullptr, 1000);
    client.wait(SECOND / 2);
    CHECK_EQ(client.sent(), sent);
}

TEST("view kick: with a delay the client gets it later, from a pitch of that time before") {
    Duel duel("view");
    duel.ready("ak47");
    Recoil::setMode(Recoil::Mode::View, 100);
    Client client{.duel = duel};
    client.wait(5);
    client.spray(1);
    CHECK_EQ(client.sent(), 0u);
    client.tick(); // the shot
    CHECK_EQ(client.sent(), 0u);
    client.tick(-1);
    CHECK_EQ(client.sent(), 1u);
    if (client.sent() == 0) return;
    CHECK(near(-duel.ann.turned[0].x, 0.4, 0.001)); // the mouse has moved since: undone
}

TEST("recoil: the mode of weapon.json, and of the command until the next start") {
    {
        Duel duel("view");
        CHECK(Recoil::mode() == Recoil::Mode::View);
        CHECK_EQ(Recoil::viewDelayMs(), 0);
        Recoil::setMode(Recoil::Mode::View, 9999);
        CHECK_EQ(Recoil::viewDelayMs(), 500);
        Recoil::setMode(Recoil::Mode::Step, 60);
        CHECK_EQ(Recoil::viewDelayMs(), 0); // only of the view kick
        Recoil::setMode(Recoil::Mode::View, 60);
        CHECK_EQ(Recoil::viewDelayMs(), 60);
    }
    Duel unknown("nonsense");
    CHECK(Recoil::mode() == Recoil::Mode::Climb);
    CHECK_EQ(Recoil::viewDelayMs(), 0);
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

TEST("firing log: the climb, and what the client makes of the view kick") {
    Duel duel("view");
    duel.ready("ak47");
    Client client{.duel = duel, .latency = 1};
    client.wait(5);
    client.spray(3, [] { return -0.05; });
    client.wait(2 * SECOND);

    auto shots = logLines("shot");
    CHECK_EQ(shots.size(), 3u);
    if (shots.size() != 3) return;
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK_EQ(shots[i]["mode"], "view");
        CHECK(near(shots[i]["climb"], 0.4 * (double)i, 0.001));
        CHECK(shots[i]["pitch"].is_number());
        CHECK(near(shots[i]["sent"], duel.ann.turned[i].x, 0.006));
    }
    int  arrived = 0;
    auto views   = logLines("view");
    for (auto const& view : views) arrived += (int)view["arrived"];
    auto returns = logLines("return");
    CHECK(!returns.empty());
    CHECK_EQ(arrived, 3 + (int)returns.size());
    CHECK(std::ranges::any_of(views, [](auto const& view) { return near(view["moved"], -0.05, 0.001); }));
    CHECK(std::ranges::all_of(views, [](auto const& view) { return view["lost"] == 0; }));
    CHECK(views.size() < 40); // not for ever

    Recoil::setMode(Recoil::Mode::Climb);
    client.spray(1);
    client.wait(5);
    CHECK_EQ(logLines("shot").back()["mode"], "climb");
    CHECK(logLines("shot").back()["sent"].is_null());
}
