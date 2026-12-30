// When a gun can be fired and reloaded, and how fast one walks with it.
// The clicks of these tests come between two ticks, so whatever is over in the middle of a tick is noticed at its end.

#include "GameTest.h"

#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/util/Property.h"

#include "xbf/api/PreciseClock.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr int PRIMARY = 0, SECONDARY = 1, KNIFE = 2;
constexpr int TICK_MS = 50;

int inTicks(int ms) { return (ms + TICK_MS - 1) / TICK_MS * TICK_MS; }

// Ann in a deathmatch, where bullets never run out. Cid is far away and hears every shot.
struct Range {
    Game         game;
    fake::Actor& ann = game.attacker("Ann");
    fake::Actor& cid = game.defender("Cid");

    Range() {
        game.setMode(GameModeEnum::Deathmatch);
        game.start();
        CHECK(runUntil("deathmatch.action", 15 * SECOND));
        ann.rot = {-90, 0}; // up
        mTask   = preciseClock::scheduler().runInterval([this] { listen(preciseClock::nowMs() - preciseClock::STEP_MS); }, 1);
    }
    ~Range() { preciseClock::scheduler().clearRun(mTask); }

    // The time of every shot since the last call of clear(), counted from there.
    std::vector<int> const& shots() {
        listen(preciseClock::nowMs());
        return mShots;
    }
    void clear() {
        shots();
        mShots.clear();
        mStart = preciseClock::nowMs();
    }

    // As the shop does it.
    void buy(std::string const& gun) {
        bool primary = ShopCatalogLookup::getProduct(gun)->category == ShopCategoryId::Primary;
        CHECK(!(primary ? LoadoutManager::setPrimaryFree(ann, gun) : LoadoutManager::setSecondaryFree(ann, gun)));
    }
    // Buys it, takes it in hand and waits until it can be fired.
    void ready(std::string const& gun) {
        int slot = ShopCatalogLookup::getProduct(gun)->slot;
        fake::select(ann, KNIFE);
        buy(gun);
        fake::select(ann, slot);
        fake::ticks(2 * SECOND);
        clear();
    }
    GunActor& gun() { return *ActorManager::getActor(ann.inventory[ann.slot]); }

    // Clicks in every tick from now on. The time of the first shot, -1: none.
    int clickUntilShot(int ms = 10'000) {
        clear();
        for (; ms >= 0; ms -= TICK_MS) {
            fake::click(ann);
            if (!shots().empty()) return shots()[0];
            fake::ticks();
        }
        return -1;
    }

private:
    void listen(std::int64_t now) {
        for (; mHeard < cid.sounds.size(); ++mHeard)
            if (cid.sounds[mHeard].starts_with("xblockfire.fire.")) mShots.push_back((int)(now - mStart));
    }

    TaskId           mTask;
    std::size_t      mHeard = 0;
    std::int64_t     mStart = 0;
    std::vector<int> mShots;
};

std::vector<GunConfigType const*> allGuns() {
    std::vector<GunConfigType const*> guns;
    for (auto const& product : shopCatalog())
        if (product.isGun()) guns.push_back(&gunConfig(product.productId));
    return guns;
}

std::string text(std::vector<int> const& times) {
    std::string all;
    for (int time : times) all += std::to_string(time) + " ";
    return all;
}

bool near(double a, double b) { return std::abs(a - b) < 1e-5; }

} // namespace

TEST("every gun: no shot before it is raised, and none while it is reloaded") {
    Range range;
    auto& ann = range.ann;
    for (auto const* gun : allGuns()) {
        std::string name = gun->id + ": ";
        fake::select(ann, KNIFE);
        fake::ticks(1 * SECOND); // the shot of the gun before does not count any more
        range.buy(gun->id);
        fake::ticks();
        fake::select(ann, ShopCatalogLookup::getProduct(gun->id)->slot);
        // the raise begins with the next tick, the clicks at once
        CHECK_EQ(name + std::to_string(range.clickUntilShot()), name + std::to_string(TICK_MS + inTicks(gun->raiseTime)));

        // Q right after the shot: first the bolt, then the magazine
        fake::drop(ann);
        CHECK_EQ(name + std::to_string(range.clickUntilShot()), name + std::to_string(inTicks(gun->fire.rate + gun->reloadTime)));
        CHECK_EQ(range.gun().ammo, gun->magazine.ammo - 1);
    }
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("a gun is raised again after every change of the slot, also one that nobody has been told of yet") {
    Range range;
    auto& ann   = range.ann;
    int   raise = TICK_MS + 750; // AK47
    range.ready("ak47");
    fake::select(ann, SECONDARY);
    fake::ticks(1 * SECOND);
    fake::select(ann, PRIMARY); // used in the same tick, as if it were the pistol that has been raised
    CHECK_EQ(range.clickUntilShot(), raise);

    // there and back within a tick, the slot is the same as before
    fake::ticks(1 * SECOND);
    fake::select(ann, SECONDARY);
    fake::select(ann, PRIMARY);
    CHECK_EQ(range.clickUntilShot(), raise);

    // the trigger held: neither the old gun nor the new one fires on
    fake::ticks(1 * SECOND);
    range.clear();
    fake::use(ann);
    fake::ticks(11);
    CHECK_EQ(range.shots().size(), 4u);
    fake::select(ann, SECONDARY);
    range.clear(); // the fifth shot would come in the tick of the change
    fake::ticks(1 * SECOND);
    CHECK_EQ(text(range.shots()), "");
    fake::release(ann);

    // through the scope, and let go in the tick of the change or after it
    for (int ticks : {0, 1}) {
        range.ready("awp");
        fake::use(ann);
        fake::select(ann, SECONDARY);
        fake::select(ann, PRIMARY);
        fake::ticks(ticks);
        fake::release(ann);
        CHECK_EQ(text(range.shots()), "");
    }
}

TEST("a gun that is bought into the hand is raised, and takes over the fire rate of the old one") {
    Range range;
    auto& ann = range.ann;
    range.ready("ak47");
    range.buy("m4a4");
    CHECK_EQ(range.clickUntilShot(), 750);
    range.ready("ak47");
    range.buy("ak47");
    CHECK_EQ(range.clickUntilShot(), 750);
    range.ready("ak47");
    range.buy("deagle"); // not into the hand
    CHECK_EQ(range.clickUntilShot(), 0);

    range.ready("awp");
    fake::click(ann);
    range.buy("ssg08"); // raised after 800 ms, but the AWP fires once a second
    CHECK_EQ(range.clickUntilShot(), 1000);

    // the magazine was for the old gun
    range.ready("ak47");
    fake::click(ann);
    fake::ticks(5);
    fake::drop(ann);
    fake::ticks(5);
    range.buy("m4a4");
    CHECK_EQ(range.clickUntilShot(), 750);
}

TEST("a gun from the ground is raised") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee"); // the round goes on
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    shootDown(ann, cid);
    auto guns = fake::ofType("xblockfire:dropped_gun");
    CHECK_EQ(guns.size(), 1u);
    fake::select(ann, SECONDARY);
    fake::ticks(1 * SECOND);

    auto shots = [&] { return std::ranges::count(dee.sounds, "xblockfire.fire.glock17.3d"); };
    auto before = shots();
    int  looks  = prop::nativeInt(ann, prop::kInspectSeq).value_or(0);
    fake::attack(ann, *guns[0]);
    for (int ms = 0; ms < 350; ms += TICK_MS) {
        fake::click(ann);
        fake::ticks();
    }
    CHECK_EQ(shots() - before, 0);
    fake::click(ann);
    CHECK_EQ(shots() - before, 1);
    CHECK_EQ(prop::nativeInt(ann, prop::kInspectSeq).value_or(0), looks); // the click took the gun, and did not inspect it
}

TEST("a click that picks up a gun does not inspect the knife in hand") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.defender("Dee"); // the round goes on
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    shootDown(ann, cid);
    auto guns = fake::ofType("xblockfire:dropped_gun");
    CHECK_EQ(guns.size(), 1u);
    fake::select(ann, KNIFE);
    fake::ticks(2 * SECOND);

    auto looks  = [&] { return prop::nativeInt(ann, prop::kInspectSeq).value_or(0); };
    int  before = looks();
    fake::attack(ann, *guns[0]);
    fake::ticks(2);
    CHECK_EQ(guns[0]->removed, true);
    fake::leftClick(ann); // the same press
    fake::ticks(2);
    CHECK_EQ(looks(), before);
    fake::ticks(1 * SECOND);
    fake::leftClick(ann);
    fake::ticks(2);
    CHECK_EQ(looks(), (before + 1) % 4);
}

TEST("every gun: clicking is not faster than the fire rate, and holding is exactly as fast") {
    Range range;
    auto& ann = range.ann;
    for (auto const* gun : allGuns()) {
        std::string name    = gun->id + ": ";
        auto const& fire    = gun->fire;
        int         presses = std::min(5, gun->magazine.ammo / fire.burstCount);

        std::vector<int> clicked, held;
        for (int press = 0; press < presses; ++press)
            for (int shot = 0; shot < fire.burstCount; ++shot) clicked.push_back(press * inTicks(fire.rate) + shot * fire.burstInterval);
        range.ready(gun->id);
        for (int ms = 0; ms < presses * inTicks(fire.rate); ms += TICK_MS) {
            fake::click(ann);
            fake::ticks();
        }
        CHECK_EQ(name + text(range.shots()), name + text(clicked));

        range.ready(gun->id);
        fake::use(ann);
        fake::ticks(1 * SECOND);
        if (fire.mode == FireModeEnum::FullyAuto)
            for (int ms = 0; ms <= 1000; ms += fire.rate) held.push_back(ms);
        else if (!fire.releaseToFire)
            for (int shot = 0; shot < fire.burstCount; ++shot) held.push_back(shot * fire.burstInterval);
        CHECK_EQ(name + text(range.shots()), name + text(held));
        fake::release(ann);
        if (fire.releaseToFire) held.push_back(1000); // let go: the shot
        fake::ticks(1 * SECOND);
        CHECK_EQ(name + text(range.shots()), name + text(held));
    }

    // pressed again too early, and held: as soon as the gun is ready, not in the next tick
    range.ready("p90");
    fake::click(ann);
    fake::ticks();
    fake::use(ann);
    fake::ticks(4);
    CHECK_EQ(text(range.shots()), "0 80 160 240 ");

    // clicking after a burst: the last shot of it counts, not the press
    range.ready("ak47");
    fake::use(ann);
    fake::ticks(4); // two shots
    fake::release(ann);
    CHECK_EQ(range.clickUntilShot(), 300 - 200);
}

TEST("the MDR fires three bullets per press, unless it is put away or reloaded") {
    Range range;
    auto& ann = range.ann;
    range.ready("mdr");
    fake::click(ann); // let go at once
    fake::ticks(1 * SECOND);
    CHECK_EQ(text(range.shots()), "0 60 120 ");
    CHECK_EQ(range.gun().ammo, 21);

    for (bool putAway : {true, false}) {
        range.ready("mdr");
        fake::click(ann);
        fake::ticks(); // 50 ms: the second bullet is still to come
        if (putAway) fake::select(ann, KNIFE);
        else fake::drop(ann);
        fake::ticks(1 * SECOND);
        CHECK_EQ(text(range.shots()), "0 ");
    }
}

TEST("the fire rate belongs to the gun: another one need not wait, and it goes on while the gun is put away") {
    Range range;
    auto& ann = range.ann;
    range.ready("awp");
    fake::click(ann);
    fake::select(ann, SECONDARY);
    CHECK_EQ(range.clickUntilShot(), TICK_MS + 350); // the Glock17 is raised, the AWP would need 1000 ms

    range.ready("ssg08");
    fake::click(ann);
    fake::select(ann, SECONDARY);
    fake::select(ann, PRIMARY);
    CHECK_EQ(range.clickUntilShot(), 900); // raised after 50 + 800 ms

    range.ready("awp");
    fake::click(ann);
    fake::select(ann, SECONDARY);
    fake::ticks(10);
    fake::select(ann, PRIMARY);
    CHECK_EQ(range.clickUntilShot(), TICK_MS + 1000); // only raised, the cooldown is over before
}

TEST("Q during the cooldown reloads as soon as it is over, unless the gun is put away") {
    Range range;
    auto& ann     = range.ann;
    auto  reloads = [&] { return std::ranges::count(ann.sounds, "xblockfire.reload.awp"); };
    range.ready("awp");
    fake::click(ann);
    fake::drop(ann);
    CHECK_EQ(fake::countItems(ann, "minecraft:spyglass"), 1); // still in the hand
    CHECK_EQ(fake::ofType("minecraft:item").size(), 0u);
    fake::ticks(19);
    CHECK_EQ(reloads(), 0);
    fake::ticks();
    CHECK_EQ(reloads(), 1);
    fake::ticks(20);
    fake::drop(ann); // does not start it over
    fake::ticks(39);
    CHECK_EQ(range.gun().ammo, 4);
    fake::ticks();
    CHECK_EQ(range.gun().ammo, 5);
    CHECK_EQ(reloads(), 1);

    // put away while it waits, and while it is reloaded
    for (int ticks : {0, 30}) {
        range.ready("ssg08"); // raised again before its cooldown is over
        ann.sounds.clear();
        fake::click(ann);
        fake::drop(ann);
        fake::ticks(ticks);
        fake::select(ann, SECONDARY);
        fake::select(ann, PRIMARY);
        fake::ticks(5 * SECOND);
        CHECK_EQ(fake::heard(ann, "xblockfire.reload.ssg08"), ticks > 0);
        CHECK_EQ(range.gun().ammo, 7);
    }

    // the trigger of an empty gun is no shot, and Q need not wait for it
    for (auto const* gun : allGuns()) {
        range.ready(gun->id);
        range.gun().ammo = 0;
        ann.sounds.clear();
        fake::click(ann);
        CHECK(fake::heard(ann, "xblockfire.empty_gun"));
        fake::drop(ann);
        CHECK_EQ(gun->id + (fake::heard(ann, "xblockfire.reload." + gun->id) ? " reloads" : " waits"), gun->id + " reloads");
        CHECK_EQ(text(range.shots()), "");
    }

    // Q lets go of the trigger
    range.ready("ak47");
    fake::use(ann);
    fake::ticks(4);
    fake::drop(ann);
    fake::ticks(4 * SECOND);
    CHECK_EQ(text(range.shots()), "0 150 ");
    CHECK_EQ(range.gun().ammo, 30);
}

TEST("the item in the hand sets the speed, whatever else changes it") {
    Range range;
    auto& ann = range.ann;
    for (auto const* gun : allGuns()) {
        range.ready(gun->id);
        CHECK(near(ann.speed, gun->weight * 0.92));
    }
    fake::select(ann, KNIFE);
    fake::ticks();
    CHECK(near(ann.speed, 0.13 * 0.92));

    range.ready("m249");
    CHECK(near(ann.speed, 0.08 * 0.92));
    range.buy("ak47"); // no change of the slot
    CHECK(near(ann.speed, 0.1 * 0.92));
    // the end of the slowness after a hit: the engine goes back to the speed of the behavior pack
    fake::hurt(ann, nullptr, 1);
    ann.speed = 0.13f;
    fake::ticks();
    CHECK(near(ann.speed, 0.1 * 0.92));
}

TEST("every shot tells the shooter's client one new shot_seq at once, also in a burst, after a reload and after another gun") {
    Range range;
    auto& ann  = range.ann;
    int   last = 0;
    // The times at which it was told, from the last clear() on, like range.shots().
    auto check = [&](std::string const& what) {
        std::vector<int> times, gaps, gapsTold;
        for (auto const& told : ann.toldNow) {
            CHECK_EQ(told.name, std::string(prop::kShotSeq));
            CHECK_EQ(what + std::to_string(told.value), what + std::to_string((last + 1) % 16));
            last = told.value;
            times.push_back((int)told.ms);
        }
        auto const& shots = range.shots();
        CHECK(shots.size() > 0);
        CHECK_EQ(times.size(), shots.size());
        for (std::size_t i = 1; i < std::min(shots.size(), times.size()); ++i) gaps.push_back(shots[i] - shots[i - 1]), gapsTold.push_back(times[i] - times[i - 1]);
        CHECK_EQ(what + text(gapsTold), what + text(gaps));
        CHECK_EQ(prop::nativeInt(ann, prop::kShotSeq).value_or(-1), last);
        ann.toldNow.clear();
        range.clear();
    };
    auto hold = [&](int ticks) {
        fake::use(ann);
        fake::ticks(ticks);
        fake::release(ann);
        fake::ticks();
    };
    for (auto const* gun : allGuns()) {
        if (gun->fire.releaseToFire) continue; // with the tick, see GunAnimations.cpp
        range.ready(gun->id);
        ann.toldNow.clear();
        last = prop::nativeInt(ann, prop::kShotSeq).value_or(0);
        hold(2 * SECOND); // more than 16 shots with the fast ones
        check(gun->id + ": ");
        fake::drop(ann); // reload
        fake::ticks(6 * SECOND);
        CHECK(ann.toldNow.empty());
        hold(SECOND / 2);
        check(gun->id + " reloaded: ");
    }
    for (auto const& told : range.cid.toldNow) CHECK_EQ(told.name, std::string()); // the others: with the tick
}

// The resource pack starts the draw of the gun by it (tools/rp/gen_gun_anim.py).
TEST("every raise has a new number in player:raise_seq, which names the gun, told to the client at once") {
    Range range;
    auto& ann   = range.ann;
    int   last  = prop::nativeInt(ann, prop::kRaiseSeq).value_or(0);
    auto  raise = [&](std::string const& gun, auto&& act) {
        ann.toldNow.clear();
        act();
        int  value = prop::nativeInt(ann, prop::kRaiseSeq).value_or(-1);
        auto what  = gun + ": ";
        CHECK_EQ(what + std::to_string(value), what + std::to_string(gunNumber(gun) * 16 + (last % 16 + 1) % 16));
        CHECK_EQ(std::ranges::count_if(ann.toldNow, [&](auto const& told) { return told.name == prop::kRaiseSeq && told.value == value; }), 1);
        last = value;
    };
    CHECK_EQ(gunNumber("glock17"), 1);
    CHECK_EQ(gunNumber("usp_s"), 14);
    for (auto const* gun : allGuns()) {
        CHECK(gunNumber(gun->id) >= 1 && gunNumber(gun->id) <= 14);
        fake::select(ann, KNIFE);
        range.buy(gun->id);
        fake::ticks();
        raise(gun->id, [&] {
            fake::select(ann, ShopCatalogLookup::getProduct(gun->id)->slot);
            fake::ticks();
        });
    }
    // another one of the same kind in the hand, more often than the counter has numbers
    for (int i = 0; i < 20; ++i) {
        raise("ak47", [&] {
            range.buy("ak47");
            if (ann.slot != PRIMARY) fake::select(ann, PRIMARY);
            fake::ticks();
        });
    }
}

TEST("the knife: every swing is one step of shot_seq, odd and even in turn, and odd again after a pause") {
    Range range;
    auto& ann  = range.ann;
    auto  seq  = [&] { return prop::nativeInt(ann, prop::kShotSeq).value_or(0); };
    int   last = 0;
    // "a" / "b" for every swing in these ticks
    auto swings = [&](int ticks) {
        std::string sides;
        for (; ticks > 0; --ticks) {
            fake::ticks();
            if (seq() == last) continue;
            last   = seq();
            sides += last % 2 == 1 ? "a" : "b";
        }
        return sides;
    };
    range.ready("glock17");
    fake::click(ann); // leaves an odd number behind or an even one: the first slash does not depend on it
    fake::ticks();
    fake::select(ann, KNIFE);
    last = seq();
    fake::use(ann); // still being raised
    CHECK_EQ(swings(6), "");
    fake::release(ann);
    CHECK_EQ(swings(1 * SECOND), "");

    fake::use(ann);
    CHECK_EQ(swings(3 * SECOND + 5), "abababa"); // at once, then every half second
    fake::release(ann);
    CHECK_EQ(swings(2 * SECOND), "");
    for (int i = 0; i < 2; ++i) {
        fake::click(ann);
        CHECK_EQ(swings(SECOND + SECOND / 4), "a"); // a pause before each: the first slash again
    }
    // put away in the middle of a hold: no swing is left over for the next item
    fake::use(ann);
    CHECK_EQ(swings(SECOND / 4), "a");
    fake::select(ann, SECONDARY);
    CHECK_EQ(swings(1 * SECOND), "");
}

TEST("weapon.json: values out of range are corrected") {
    using WeaponSettings::Config;
    struct Case {
        Config set, used;
    };
    auto config = [](double scale, int sneak, WeaponSettings::LagCompensation lag, WeaponSettings::Knife knife) {
        return Config{.moveSpeedScale = scale, .swiftSneakLevel = sneak, .lagCompensation = lag, .knife = knife};
    };
    // the limits of docs/CONFIGURATION.md
    Case const cases[] = {
        {config(0, -1, {true, -1, -1}, {-5, 0, 0, 0}),           config(0.1, 0, {true, 0, 0}, {0, 0.5, 0.5, 0.01})  },
        {config(99, 9, {true, 9999, 9999}, {50, 99, 99, 99}),    config(2, 3, {true, 500, 300}, {50, 4, 20, 1})     },
        {config(1.5, 2, {true, 400, 200}, {20, 3, 2.5, 0.2}),    config(1.5, 2, {true, 400, 200}, {20, 3, 2.5, 0.2})},
    };
    for (auto const& [set, used] : cases) {
        Game game;
        fake::disable();
        fake::setConfig<Config>("weapon.json", [&](auto& config) { config = set; });
        fake::enable();
        fake::ticks(10);
        auto& ann = game.attacker("Ann");
        game.defender("Cid");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::select(ann, KNIFE);
        fake::ticks();
        CHECK(near(ann.speed, used.knife.moveSpeed * used.moveSpeedScale));
        fake::select(ann, SECONDARY);
        fake::ticks();
        CHECK(near(ann.speed, 0.12 * used.moveSpeedScale)); // Glock17

        auto const& now = WeaponSettings::get();
        CHECK_EQ(now.swiftSneakLevel, used.swiftSneakLevel);
        CHECK_EQ(now.lagCompensation.maxRewindMs, used.lagCompensation.maxRewindMs);
        CHECK_EQ(now.lagCompensation.interpolationMs, used.lagCompensation.interpolationMs);
        CHECK_EQ(now.knife.damage, used.knife.damage);
        CHECK_EQ(now.knife.range, used.knife.range);
        CHECK_EQ(now.knife.attacksPerSecond, used.knife.attacksPerSecond);
    }
}

TEST("left click inspects the gun or the knife in hand, and never while it is busy") {
    Range range;
    auto& ann = range.ann;
    auto  seq = [&](fake::Actor& player) { return prop::nativeInt(player, prop::kInspectSeq).value_or(0); };
    // whether a left click now shows the weapon
    auto inspects = [&](fake::Actor& player) {
        fake::ticks(1 * SECOND); // the clicks before are over
        int before = seq(player);
        fake::leftClick(player);
        fake::ticks(2);
        return seq(player) != before;
    };
    for (std::string gun : {"glock17", "ak47", "awp", "sg200"}) {
        range.ready(gun);
        CHECK(inspects(ann));
        CHECK(inspects(ann)); // again
    }
    fake::select(ann, KNIFE);
    CHECK(inspects(ann));

    // the button held on a block: a click again and again, for the game, but one for the player
    fake::ticks(1 * SECOND);
    int before = seq(ann);
    for (int i = 0; i < 2 * SECOND; ++i) {
        fake::leftClick(ann);
        fake::ticks();
    }
    CHECK_EQ(seq(ann), (before + 1) % 4);

    // using it, or raising it
    range.ready("ak47");
    fake::use(ann);
    CHECK(!inspects(ann));
    fake::release(ann);
    CHECK(inspects(ann));
    fake::select(ann, KNIFE);
    before = seq(ann);
    fake::leftClick(ann);
    fake::ticks(2);
    CHECK_EQ(seq(ann), before);

    // reloading: neither shown nor in the way
    range.ready("m249");
    fake::click(ann);
    fake::ticks(1 * SECOND);
    fake::drop(ann);
    CHECK(!inspects(ann));
    CHECK_EQ(prop::nativeString(ann, prop::kStateReload).value_or(""), "reloading");
    fake::ticks(5 * SECOND);
    CHECK(inspects(ann));
    range.clear();
    fake::use(ann); // a shot does not wait for it
    fake::release(ann);
    CHECK_EQ(range.shots().size(), 1u);

    // nothing to look at: a grenade, an empty hand
    fake::select(ann, 3);
    CHECK(!inspects(ann));
    fake::select(ann, 8);
    CHECK(!inspects(ann));

    // the dead watch others: their own clicks show nothing
    range.ready("ak47");
    fake::hurt(ann, nullptr, 1000);
    CHECK(!inspects(ann));
}

namespace {
int count(std::string const& particle) {
    return (int)std::ranges::count(fake::world().particles, particle, &fake::Particle::id);
}
int timesHeard(fake::Actor const& player, std::string const& sound) { return (int)std::ranges::count(player.sounds, sound); }
} // namespace

TEST("the knife leaves a mark on the block it reaches, along the cut, and not when somebody is hit or in between") {
    Range range;
    auto& ann = range.ann;
    auto& cid = range.cid;
    auto  eye = [&] { return headLocation(ann); };
    fake::select(ann, KNIFE);
    fake::ticks(2 * SECOND);
    ann.rot = {0, 0}; // looks along +z
    fake::ticks();

    auto swing = [&] {
        fake::ticks(1 * SECOND);
        fake::world().particles.clear();
        ann.sounds.clear();
        fake::click(ann);
        fake::ticks();
        return std::pair{count("xblockfire:knife_mark_xy"), timesHeard(ann, "xblockfire.knife_wall")};
    };
    using Result = std::pair<int, int>;
    CHECK(swing() == (Result{0, 0})); // air

    auto wall = [&](double distance) {
        Vec3 e = eye();
        fake::world().walls = {AABB{math::v3(e.x - 3, e.y - 3, e.z + distance), math::v3(e.x + 3, e.y + 3, e.z + distance + 1)}};
    };
    double reach = WeaponSettings::get().knife.range;
    wall(reach + 0.05);
    CHECK(swing() == (Result{0, 0}));
    wall(reach - 0.05);
    CHECK(swing() == (Result{1, 1}));

    // on the wall, a little off its surface, and slanting like the cut: from the upper right to the lower left
    auto const& mark = *std::ranges::find(fake::world().particles, "xblockfire:knife_mark_xy", &fake::Particle::id);
    std::map<std::string, float> vars(mark.vars.begin(), mark.vars.end());
    double front = eye().z + reach - 0.05;
    CHECK(mark.at.z < front && mark.at.z > front - 0.05);
    CHECK(std::abs(vars["variable.dz"]) < 1e-3);
    // looking along +z the right side is -x
    CHECK(vars["variable.dx"] * vars["variable.dy"] < 0);

    // an enemy in front of the wall is hit: no mark, no sound of the wall
    cid.pos = math::add(ann.pos, Vec3{0, 0, 0.9f});
    fake::ticks();
    CHECK(swing() == (Result{0, 0}));
}

TEST("bullets on a wall: heard near the hole only, once for all pellets, and not more than about ten times a second") {
    Range range;
    auto& ann = range.ann;
    auto& cid = range.cid;
    Vec3  far = math::add(ann.pos, Vec3{0, 0, 40});
    fake::world().walls = {AABB{math::v3(far.x - 20, far.y - 20, far.z), math::v3(far.x + 20, far.y + 20, far.z + 1)}};
    constexpr const char* SOUND = "xblockfire.bullet_wall";
    auto shoot = [&](std::string const& gun, int ticks) {
        range.ready(gun);
        ann.rot = {0, 0};
        fake::ticks(2);
        ann.sounds.clear();
        cid.sounds.clear();
        fake::use(ann);
        fake::ticks(ticks);
        fake::release(ann);
        fake::ticks(2);
    };
    cid.pos = math::add(far, Vec3{3, 0, -4});
    shoot("sg200", 1);
    CHECK_EQ(timesHeard(ann, SOUND), 0);
    CHECK_EQ(timesHeard(cid, SOUND), 1);
    shoot("p90", 2 * SECOND);
    CHECK_EQ(timesHeard(ann, SOUND), 0);
    int often = timesHeard(cid, SOUND);
    CHECK(often >= 10 && often <= 22);

    cid.pos = math::add(far, Vec3{0, 0, -20}); // too far from the hole
    shoot("glock17", 1);
    CHECK_EQ(timesHeard(cid, SOUND), 0);
    fake::world().walls.clear(); // into the sky
    ann.rot = {-90, 0};
    cid.pos = math::add(ann.pos, Vec3{3, 0, 0});
    fake::ticks(2);
    cid.sounds.clear();
    fake::click(ann);
    fake::ticks(2);
    CHECK_EQ(timesHeard(cid, SOUND), 0);
}

TEST("bomb plant: a reload takes the bullets from the spare ammo, as long as there are any") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::select(ann, SECONDARY);
    fake::ticks(1 * SECOND);
    auto& gun      = *ActorManager::getActor(ann.inventory[SECONDARY]);
    int   magazine = gun.config.magazine.ammo, spare = gun.storageAmmo;
    auto  reload   = [&] {
        fake::drop(ann);
        fake::ticks(5 * SECOND);
    };
    CHECK(spare >= magazine);
    gun.ammo = 5;
    reload();
    CHECK_EQ(gun.ammo, magazine);
    CHECK_EQ(gun.storageAmmo, spare - (magazine - 5));

    gun.ammo        = 1;
    gun.storageAmmo = 3;
    reload();
    CHECK_EQ(gun.ammo, 4);
    CHECK_EQ(gun.storageAmmo, 0);
    ann.sounds.clear();
    reload();
    CHECK_EQ(gun.ammo, 4);
    CHECK(!fake::heard(ann, "xblockfire.reload.glock17"));
}

TEST("the client is told which gun a press would fire right now") {
    Range range;
    auto& ann  = range.ann;
    auto  told = [&] { return getPropertyString(ann, "player:predict_gun").value_or("none"); };
    for (auto const* gun : allGuns()) {
        range.ready(gun->id);
        fake::ticks();
        bool predicted = gun->fire.mode == FireModeEnum::FullyAuto || (!gun->fire.releaseToFire && gun->fire.rate > 600);
        CHECK_EQ(gun->id + " " + told(), gun->id + " " + (predicted ? gun->id : "none"));
    }

    range.ready("ak47"); // one shot in 150 ms
    CHECK_EQ(told(), "ak47");
    fake::click(ann);
    fake::ticks();
    CHECK_EQ(told(), "none");
    fake::ticks(3);
    CHECK_EQ(told(), "ak47");
    fake::drop(ann);
    CHECK_EQ(told(), "none");
    fake::ticks(1 * SECOND);
    CHECK_EQ(told(), "none");
    fake::ticks(4 * SECOND);
    CHECK_EQ(told(), "ak47");
    range.gun().ammo = 0;
    fake::ticks();
    CHECK_EQ(told(), "none");
    range.gun().ammo = 1;
    fake::select(ann, KNIFE);
    fake::ticks(2);
    CHECK_EQ(told(), "none");
    fake::select(ann, PRIMARY);
    fake::ticks(5);
    CHECK_EQ(told(), "none"); // being raised
    fake::ticks(1 * SECOND);
    CHECK_EQ(told(), "ak47");
}

TEST("a reload that is cancelled takes its progress bar off the screen") {
    Range range;
    auto& ann = range.ann;
    // what the behavior pack says
    auto  holdsGun = [&](bool value) { prop::setNative(ann, prop::kIsHoldingGun, value); };
    auto  reload   = [&] {
        range.ready("ak47");
        holdsGun(true);
        fake::click(ann);
        fake::ticks(1 * SECOND);
        fake::drop(ann);
        fake::ticks(10);
        CHECK(!ann.actionBar.empty()); // the bar
        CHECK(!ann.actionBar.contains("/"));
    };
    reload();
    fake::select(ann, KNIFE);
    holdsGun(false);
    fake::ticks();
    CHECK_EQ(ann.actionBar, "");
    fake::ticks(5);
    CHECK_EQ(ann.actionBar, "");

    // the ammo stays: at the end of a reload, and of the other gun that cancels one
    reload();
    fake::ticks(5 * SECOND);
    CHECK(ann.actionBar.contains(std::to_string(range.gun().ammo) + "/"));
    range.buy("glock17");
    reload();
    fake::select(ann, SECONDARY);
    fake::ticks(5);
    CHECK(ann.actionBar.contains(std::to_string(range.gun().ammo) + "/"));
}
