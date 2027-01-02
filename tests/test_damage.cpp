// What a hit costs: the part of the body, the distance, armor, teammates. Expected values: docs/CONFIGURATION.md and
// GunConfigs.cpp.

#include "GameTest.h"

#include "xbf/game/combat/weapon/config/gun/GunConfigs.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lifetime.h"

#include <cmath>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

Vec3 const MIDDLE{0.5f, 86, 0.5f}; // on the ground, nothing around it

Vec3 at(float x, float z = 0) { return math::add(MIDDLE, Vec3{x, 0, z}); }

int lost(fake::Actor const& player) { return (int)std::lround(player.maxHealth - player.health); }

void take(fake::Actor& player, int slot) {
    fake::select(player, slot);
    fake::ticks(1 * SECOND); // it is raised
}

// What one bullet costs the victim, who stands in the direction of +z. The shooter crouches: no random spread.
int shot(fake::Actor& shooter, fake::Actor& victim, float height) {
    constexpr float CAMERA = 0.1f; // the bullet starts this much above where aimAt() looks from
    shooter.sneaking       = true;
    fake::ticks(SECOND / 2); // no cooldown, and nobody has moved within the time of the lag compensation
    victim.health = victim.maxHealth;
    fake::aimAt(shooter, math::add(victim.pos, Vec3{0, height - CAMERA, -0.3f})); // the front of the hitbox
    fake::click(shooter);
    fake::ticks(3);
    return lost(victim);
}

int stab(fake::Actor& attacker, fake::Actor& victim) {
    victim.health = victim.maxHealth;
    fake::aimAt(attacker, math::add(victim.pos, Vec3{0, 1.2f, 0}));
    fake::ticks(SECOND / 2);
    fake::click(attacker);
    return lost(victim);
}

// Lets go of a grenade as a client does. The behavior pack then spawns it, and the test moves it.
fake::Actor& throwGrenade(fake::Actor& thrower, std::string const& id) {
    auto slot = findItem(thrower, "xblockfire:" + id + "_item");
    CHECK(slot.has_value());
    take(thrower, slot.value_or(0));
    fake::use(thrower);
    fake::ticks(5);
    fake::release(thrower);
    fake::ticks(3);
    auto& grenade = fake::of(*spawnEntity(0, "xblockfire:" + id, headLocation(thrower)));
    fake::ticks(2);
    return grenade;
}

void land(fake::Actor& grenade, Vec3 const& on) {
    BlockPos block{(int)std::floor(on.x), (int)on.y - 1, (int)std::floor(on.z)};
    fake::hitBlock(grenade, BlockHit{block, BlockFace::Up, on});
}

} // namespace

TEST("bullets: head, body and legs of a standing and of a crouching enemy") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    cid.pos = at(0, 5);
    take(ann, 1);
    auto const& damage = gunConfig("glock17").damage.near;

    CHECK_EQ(shot(ann, cid, 0.2f), damage.legs);
    CHECK_EQ(shot(ann, cid, 0.8f), damage.legs);
    CHECK_EQ(shot(ann, cid, 0.9f), damage.body);
    CHECK_EQ(shot(ann, cid, 1.4f), damage.body);
    CHECK_EQ(shot(ann, cid, 1.5f), damage.head);
    CHECK_EQ(shot(ann, cid, 1.75f), damage.head);

    cid.sneaking = true; // 1.5 blocks high instead of 1.8: every part is lower, too
    CHECK_EQ(shot(ann, cid, 0.65f), damage.legs);
    CHECK_EQ(shot(ann, cid, 0.75f), damage.body);
    CHECK_EQ(shot(ann, cid, 1.15f), damage.body);
    CHECK_EQ(shot(ann, cid, 1.25f), damage.head);
    CHECK_EQ(shot(ann, cid, 1.45f), damage.head);
    CHECK_EQ(shot(ann, cid, 1.6f), 0);
}

TEST("bullets: near is up to 7 blocks, medium up to 20") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    take(ann, 1);
    auto const& gun = gunConfig("glock17").damage;
    struct Case {
        float               distance;
        IDamageTable const& damage;
    };
    for (auto const& [distance, damage] : {Case{7, gun.near}, {7.1f, gun.medium}, {20, gun.medium}, {20.1f, gun.far}, {60, gun.far}}) {
        cid.pos = at(0, distance);
        CHECK_EQ(shot(ann, cid, 0.5f), damage.legs);
        CHECK_EQ(shot(ann, cid, 1.2f), damage.body);
        CHECK_EQ(shot(ann, cid, 1.65f), damage.head);
    }
}

TEST("armor: hits it takes to kill, with the USP-S and with the knife") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    LoadoutManager::setSecondaryFree(ann, "usp_s");
    struct Case {
        ArmorTier armor;
        int       bullets, stabs;
    };
    for (auto const& [armor, bullets, stabs] : {Case{ArmorTier::None, 7, 4}, {ArmorTier::Light, 8, 4}, {ArmorTier::Heavy, 10, 5}}) {
        LoadoutManager::setArmorFree(cid, armor);
        auto hits = [](int damage) { return damage > 0 ? (40 + damage - 1) / damage : 0; };
        take(ann, 1);
        cid.pos = at(0, 12);
        CHECK_EQ(hits(shot(ann, cid, 1.2f)), bullets);
        take(ann, 2);
        cid.pos = at(0, 1.2f);
        CHECK_EQ(hits(stab(ann, cid)), stabs);
    }
}

// Armor rounds up, so a point of damage more or less can change these.
TEST("deagle: head shots it takes to kill, near, at medium distance and far") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    struct Case {
        ArmorTier armor;
        int       near, medium, far;
    };
    for (auto const& [armor, near, medium, far] : {Case{ArmorTier::None, 2, 2, 3}, {ArmorTier::Light, 2, 3, 4}, {ArmorTier::Heavy, 3, 3, 4}}) {
        LoadoutManager::setArmorFree(cid, armor);
        LoadoutManager::setSecondaryFree(ann, "deagle"); // fully loaded
        take(ann, 1);
        for (auto [distance, expected] : {std::pair{5.0f, near}, {12.0f, medium}, {25.0f, far}}) {
            cid.pos    = at(0, distance);
            int damage = shot(ann, cid, 1.65f);
            CHECK(damage > 0);
            if (damage > 0) CHECK_EQ((40 + damage - 1) / damage, expected);
        }
    }
}

TEST("bullets go past teammates, and the knife does not hurt them") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    bob.pos = at(0, 3);
    cid.pos = at(0, 5);
    take(ann, 1);
    CHECK_EQ(shot(ann, cid, 1.2f), gunConfig("glock17").damage.near.body); // Bob stands in between
    CHECK_EQ(lost(bob), 0);

    // Nobody behind Bob: the hole is in the wall behind him.
    cid.pos = at(5);
    fake::world().walls = {AABB{at(-2, 8), math::add(at(2, 9), Vec3{0, 3, 0})}};
    auto holes = [] {
        std::vector<Vec3> found;
        for (auto const& particle : fake::world().particles)
            if (particle.id == "xblockfire:bullet_hole_xy") found.push_back(particle.at);
        return found;
    };
    CHECK_EQ(shot(ann, bob, 1.2f), 0);
    CHECK_EQ(holes().size(), 1u);
    CHECK(!holes().empty() && std::abs(holes()[0].z - at(0, 8).z) < 0.1f);
    fake::world().walls.clear();
    bob.pos = at(5);

    take(ann, 2);
    bob.pos = at(0, 1.2f);
    CHECK_EQ(stab(ann, bob), 0);
    bob.pos = at(5);
    cid.pos = at(0, 1.2f);
    CHECK_EQ(stab(ann, cid), 13);
    CHECK_EQ(MatchStats::get("Ann").kills, 0);
}

TEST("a fragmentation grenade hurts everybody by the distance, whatever the armor") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    auto& eve = game.defender("Eve");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    LoadoutManager::addThrowable(ann, "fragmentation");
    LoadoutManager::setArmorFree(bob, ArmorTier::Heavy);
    LoadoutManager::setArmorFree(dee, ArmorTier::Light);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    bob.pos = at(2.2f);
    cid.pos = at(0, -2.2f);
    dee.pos = at(5.5f);
    eve.pos = at(-5.6f);
    auto& grenade = throwGrenade(ann, "fragmentation");
    grenade.pos   = MIDDLE;
    fake::ticks(1 * SECOND);
    CHECK_EQ(lost(ann), 0); // the fuse
    fake::ticks(1 * SECOND);
    CHECK_EQ(lost(ann), 30);
    CHECK_EQ(lost(bob), 20);
    CHECK_EQ(lost(cid), 20);
    CHECK_EQ(lost(dee), 5);
    CHECK_EQ(lost(eve), 0);
}

TEST("an incendiary grenade burns everybody who stands in it, twice a second for seven seconds") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    LoadoutManager::addThrowable(ann, "incendiary_grenade");
    LoadoutManager::setArmorFree(bob, ArmorTier::Heavy);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    bob.pos = at(1, 1);
    cid.pos = at(-3);
    dee.pos = at(5);
    land(throwGrenade(ann, "incendiary_grenade"), MIDDLE);
    for (int second = 1; second <= 8; ++second) {
        int expected = second <= 7 ? 10 : 0;
        fake::ticks(1 * SECOND);
        for (auto* player : {&ann, &bob, &cid}) {
            CHECK_EQ(lost(*player), expected);
            player->health = player->maxHealth;
        }
        CHECK_EQ(lost(dee), 0);
    }
}

TEST("the explosion of the C4 kills both teams within 20 blocks, through walls and armor") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    bool  annHasIt = fake::countItems(ann, ItemIds::C4) > 0;
    auto& planter  = annHasIt ? ann : bob;
    auto& mate     = annHasIt ? bob : ann;
    planter.pos    = at(0);
    fake::world().blocks[{0, 80, 0}] = "minecraft:redstone_block"; // a bomb site
    take(planter, 3);
    fake::use(planter);
    CHECK(runUntil("bombplant.c4planted", 10 * SECOND));
    fake::release(planter);

    for (auto* player : {&planter, &cid}) LoadoutManager::setArmorFree(*player, ArmorTier::Heavy);
    planter.pos = at(0, 19.9f); // where heavy armor would save the player
    mate.pos    = at(0, -20.5f);
    cid.pos     = at(5);
    dee.pos     = at(-20.5f);
    fake::world().walls.push_back(AABB{math::add(MIDDLE, Vec3{2, 0, -5}), math::add(MIDDLE, Vec3{3, 5, 5})});
    fake::ticks(49 * SECOND);
    CHECK(MemberManager::isFighting(planter));
    CHECK(runUntil("bombplant.roundend", 2 * SECOND));
    CHECK(!MemberManager::isFighting(planter));
    CHECK(!MemberManager::isFighting(cid));
    CHECK_EQ(lost(mate), 0);
    CHECK_EQ(lost(dee), 0);
    CHECK_EQ(score("attacker"), 1);
    CHECK_EQ(MatchStats::get(planter.name).kills, 0); // nobody's kill
    CHECK_EQ(MatchStats::get("Cid").deaths, 1);
}

TEST("deathmatch: nothing hurts right after the respawn") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    shootDown(ann, cid);
    auto& grenade = throwGrenade(ann, "incendiary_grenade");
    ann.pos       = at(0);
    fake::select(ann, 1);
    for (int i = 0; i < 6 * SECOND && !MemberManager::isFighting(cid); ++i) grenade.pos.y += 0.1f, fake::ticks(); // it flies
    CHECK(MemberManager::isFighting(cid));

    cid.pos = at(0, 1.2f);
    land(grenade, cid.pos);
    fake::ticks(1 * SECOND);
    CHECK_EQ(lost(cid), 0);
    CHECK_EQ(shot(ann, cid, 1.2f), 0);
    take(ann, 2);
    CHECK_EQ(stab(ann, cid), 0);

    CHECK(lost(ann) > 0);
    ann.health = ann.maxHealth; // so that she survives the fire, too
    fake::ticks(3 * SECOND);
    CHECK(lost(cid) > 0); // it still burns
    ann.pos = at(20);
    cid.pos = at(20, 1.2f);
    CHECK_EQ(stab(ann, cid), 11); // light armor
}

TEST("damage that takes the last bit of health kills") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    auto& eve = game.defender("Eve");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    LoadoutManager::addThrowable(ann, "fragmentation");
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos = at(0);
    bob.pos = dee.pos = eve.pos = at(40);
    cid.pos = at(0, 5);
    take(ann, 1);
    std::string weapons; // the engine would not know them
    Subs        subs;
    subs.add(gameEvents::deathCounted(), [&](DeathCountedEvent const& ev) { weapons += ev.weapon + " "; });
    int body = gunConfig("glock17").damage.near.body;
    cid.maxHealth = (float)body + 1; // shot() fills it up
    CHECK_EQ(shot(ann, cid, 1.2f), body);
    CHECK(MemberManager::isFighting(cid));
    cid.maxHealth = (float)body;
    shot(ann, cid, 1.2f);
    CHECK(!MemberManager::isFighting(cid));

    auto& grenade = throwGrenade(ann, "fragmentation"); // 20 damage at 2.2 blocks
    ann.pos       = at(40);
    dee.pos       = at(0, -2.2f);
    eve.pos       = at(2.2f);
    dee.health    = 21;
    eve.health    = 20;
    grenade.pos   = MIDDLE;
    fake::ticks(3 * SECOND);
    CHECK(MemberManager::isFighting(dee));
    CHECK(!MemberManager::isFighting(eve));
    CHECK_EQ(weapons, "glock17 fragmentation ");
    subs.clear();
}
