// A primary gun on the ground: whoever has none gets it by walking into it.

#include "GameTest.h"

#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/combat/weapon/systems/gun/GunRaiseSystem.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Property.h"

#include "xbf/api/Math.h"

#include <algorithm>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr int         PRIMARY = 0, SECONDARY = 1, KNIFE = 2, C4 = 3, FLASHBANG = 5;
constexpr int         DEATH = 6; // ticks until it counts and the gun falls
constexpr char const* GUN = "xblockfire:dropped_gun";

std::string primaryOf(fake::Actor& player) { return typeOf(player.inventory[PRIMARY]); }
bool        hasPrimary(fake::Actor& player) { return !isEmpty(player.inventory[PRIMARY]); }
int         onGround() { return (int)fake::ofType(GUN).size(); }
bool        reloads(fake::Actor& player) { return prop::nativeString(player, prop::kStateReload).value_or("") == "reloading"; }

// A round in which everybody has only the pistol and is far from the others and from `spot`. Cid and Dee are there to die.
struct Round {
    Game         game;
    fake::Actor &ann = game.attacker("Ann"), &bob = game.attacker("Bob");
    fake::Actor &cid = game.defender("Cid"), &dee = game.defender("Dee"), &eve = game.defender("Eve");
    fake::Actor* bot = nullptr;
    Vec3         spot;

    explicit Round(bool withBot = false) {
        if (withBot) BotManager::add(TeamEnum::Attacker), bot = fake::ofType("minecraft:player").back();
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        spot    = ann.pos;
        float x = 20;
        for (auto* player : fake::ofType("minecraft:player")) player->pos = away(x += 10);
        fake::ticks();
    }
    Vec3 away(float x, float y = 0, float z = 0) const { return math::add(spot, Vec3{x, y, z}); }

    // The victim dies with this gun (none: with the pistol), which then lies at `at`.
    fake::Actor& drop(fake::Actor& victim, char const* primary, Vec3 const& at) {
        if (primary) CHECK(!LoadoutManager::setPrimaryFree(victim, primary));
        auto before = fake::ofType(GUN);
        fake::hurt(victim, nullptr, 1000);
        fake::ticks(DEATH);
        for (auto* gun : fake::ofType(GUN))
            if (std::ranges::find(before, gun) == before.end()) {
                gun->pos = at;
                fake::ticks(2 * SECOND); // the check of the throw is over: it stays where the test puts it
                gun->pos = at;
                return *gun;
            }
        CHECK(!"a gun on the ground");
        return victim;
    }
};

} // namespace

TEST("gun pickup: who has no primary gun gets one by touching it, with its magazine") {
    Round round;
    auto& ann = round.ann;
    CHECK(!LoadoutManager::setPrimaryFree(round.cid, "ak47"));
    auto gun     = ActorManager::getActor(round.cid.inventory[PRIMARY]);
    gun->ammo    = 7;
    gun->storageAmmo = 11;
    round.drop(round.cid, nullptr, round.spot);
    fake::select(ann, KNIFE);
    fake::ticks(1 * SECOND);
    // Boxes: 0.6 x 1.8 for the player, 0.8 x 0.4 for the gun.
    for (Vec3 const& at : {round.away(0.75f), round.away(0, 0, -0.75f), round.away(0, 0.5f), round.away(0, -1.9f)}) {
        ann.pos = at;
        fake::ticks(3);
        CHECK(!hasPrimary(ann));
    }
    int sent = ann.inventoriesSent, looks = prop::nativeInt(ann, prop::kInspectSeq).value_or(0);
    ann.pos = round.away(0.65f);
    fake::ticks();
    CHECK_EQ(primaryOf(ann), "xblockfire:ak47");
    CHECK_EQ(onGround(), 0);
    auto taken = ActorManager::getActor(ann.inventory[PRIMARY]);
    CHECK(taken == gun);
    CHECK_EQ(taken->ammo, 7);
    CHECK_EQ(taken->storageAmmo, 11);
    CHECK_EQ(ann.slot, KNIFE);
    CHECK(fake::heard(ann, "xblockfire.raise.ak47"));
    CHECK_EQ(ann.inventoriesSent, sent);
    CHECK_EQ(prop::nativeInt(ann, prop::kInspectSeq).value_or(0), looks);
    fake::ticks(1 * SECOND);
    CHECK_EQ(fake::countItems(ann, "xblockfire:ak47"), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("gun pickup: a player with a primary gun keeps it, wherever it is, and swaps with a click as before") {
    Round round;
    auto& ann = round.ann;
    CHECK(!LoadoutManager::setPrimaryFree(ann, "m4a4"));
    auto& gun = round.drop(round.cid, "ak47", round.spot);
    ann.pos   = round.spot;
    fake::ticks(5);
    CHECK_EQ(primaryOf(ann), "xblockfire:m4a4");
    CHECK_EQ(onGround(), 1);

    std::swap(ann.cursor, ann.inventory[PRIMARY]); // moves it in the inventory screen
    fake::ticks(5);
    CHECK_EQ(onGround(), 1);
    std::swap(ann.cursor, ann.inventory[PRIMARY]);

    fake::attack(ann, gun);
    CHECK_EQ(primaryOf(ann), "xblockfire:ak47");
    fake::ticks(1 * SECOND); // stands on the own gun now
    CHECK_EQ(primaryOf(ann), "xblockfire:ak47");
    CHECK_EQ(onGround(), 1);
    // Somebody without one takes that at once.
    round.bob.pos = ann.pos;
    fake::ticks();
    CHECK_EQ(primaryOf(round.bob), "xblockfire:m4a4");
    CHECK_EQ(onGround(), 0);
}

TEST("gun pickup: a pistol needs the click") {
    Round round;
    auto& gun = round.drop(round.cid, nullptr, round.spot);
    round.ann.pos = round.spot;
    fake::ticks(1 * SECOND);
    CHECK_EQ(onGround(), 1);
    CHECK(!hasPrimary(round.ann));
    clearSlot(round.ann, SECONDARY); // not even into an empty slot
    fake::ticks(5);
    CHECK_EQ(onGround(), 1);
    fake::attack(round.ann, gun);
    CHECK_EQ(typeOf(round.ann.inventory[SECONDARY]), "xblockfire:glock17");
}

TEST("gun pickup: never by the dead, the spectators or those who are leaving") {
    Round round;
    auto &bob = round.bob, &dee = round.dee, &eve = round.eve;
    // The owner lies on it.
    CHECK(!LoadoutManager::setPrimaryFree(round.cid, "ak47"));
    round.cid.pos = round.spot;
    fake::hurt(round.cid, nullptr, 1000);
    fake::ticks(DEATH);
    for (int i = 0; i < 2 * SECOND; ++i) round.cid.pos = fake::ofType(GUN).at(0)->pos, fake::ticks();
    CHECK_EQ(onGround(), 1);
    auto& gun = *fake::ofType(GUN)[0];
    gun.pos   = round.spot;

    fake::respawn(round.cid); // sees the picture of a teammate now
    fake::hurt(dee, nullptr, 1000);
    fake::ticks(DEATH);
    for (auto* other : fake::ofType(GUN)) if (other != &gun) other->pos = round.away(-50);
    for (int i = 0; i < 5; ++i) round.cid.pos = dee.pos = round.spot, fake::ticks();
    CHECK(!gun.removed);

    CHECK(TeamSelection::apply(bob, TeamEnum::Spectator, true) == TeamSelection::TeamChange::Now);
    for (int i = 0; i < 5; ++i) bob.pos = round.spot, fake::ticks();
    CHECK(!gun.removed);

    eve.pos = round.away(0.4f);
    fake::leave(eve);
    fake::ticks(5);
    CHECK(!gun.removed);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("gun pickup: who dies right after it drops it again") {
    Round round;
    round.drop(round.cid, "ak47", round.spot);
    round.ann.pos = round.spot;
    fake::ticks();
    CHECK(hasPrimary(round.ann));
    fake::hurt(round.ann, nullptr, 1000);
    fake::ticks(DEATH);
    CHECK_EQ(onGround(), 1);
    round.bob.pos = fake::ofType(GUN)[0]->pos;
    fake::ticks();
    CHECK_EQ(primaryOf(round.bob), "xblockfire:ak47");
}

TEST("gun pickup: a gun in the air is caught, and the check of its throw does nothing any more") {
    Round round;
    CHECK(!LoadoutManager::setPrimaryFree(round.cid, "ak47"));
    fake::hurt(round.cid, nullptr, 1000);
    fake::ticks(DEATH);
    auto& gun     = *fake::ofType(GUN).at(0);
    gun.pos       = round.away(0, 1.2f);
    round.ann.pos = round.spot;
    fake::ticks();
    CHECK(hasPrimary(round.ann));
    fake::ticks(3 * SECOND);
    CHECK_EQ(onGround(), 0);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("gun pickup: a reload of the pistol goes on") {
    Round round;
    auto& ann = round.ann;
    round.drop(round.cid, "ak47", round.spot);
    fake::select(ann, SECONDARY);
    fake::ticks(1 * SECOND);
    auto pistol  = ActorManager::getActor(ann.inventory[SECONDARY]);
    pistol->ammo = 1;
    fake::drop(ann); // Q
    fake::ticks(2);
    CHECK(reloads(ann));
    ann.pos = round.spot;
    fake::ticks(2);
    CHECK_EQ(primaryOf(ann), "xblockfire:ak47");
    CHECK(reloads(ann));
    CHECK_EQ(ann.slot, SECONDARY);
    CHECK_EQ(pistol->ammo, 1);
    fake::ticks(4 * SECOND);
    CHECK(!reloads(ann));
    CHECK_EQ(pistol->ammo, pistol->config.magazine.ammo);
    auto rifle = ActorManager::getActor(ann.inventory[PRIMARY]);
    CHECK_EQ(rifle->ammo, rifle->config.magazine.ammo);
}

TEST("gun pickup: into the empty hand it has to be raised, like after a click") {
    Round round;
    auto& ann = round.ann;
    round.drop(round.cid, "ak47", round.spot);
    fake::select(ann, PRIMARY);
    fake::ticks(1 * SECOND);
    ann.pos = round.spot;
    fake::ticks();
    CHECK(hasPrimary(ann));
    CHECK(!GunRaiseSystem::isRaised(ann));
    fake::ticks(3 * SECOND);
    CHECK(GunRaiseSystem::isRaised(ann));
}

TEST("gun pickup: it does not end what the player does with another item") {
    for (int slot : {SECONDARY, KNIFE, C4, FLASHBANG}) {
        Round round;
        auto& ann = round.ann;
        LoadoutManager::addThrowable(ann, "flashbang");
        if (fake::countItems(round.bob, ItemIds::C4) > 0) std::swap(round.bob.inventory[C4], ann.inventory[C4]);
        CHECK(!isEmpty(ann.inventory[slot]));
        round.drop(round.cid, "ak47", round.spot);
        ann.pos = round.away(1.5f);
        for (Vec3 const& at : {round.spot, ann.pos}) // a bomb site under both places
            fake::world().blocks[{(int)std::floor(at.x), 80, (int)std::floor(at.z)}] = "minecraft:redstone_block";
        fake::select(ann, slot);
        fake::ticks(1 * SECOND);
        fake::use(ann);
        fake::ticks(5);
        bool stopped = !ann.permissions.try_emplace("lateral_movement", true).first->second;
        CHECK_EQ(stopped, slot == C4); // is planting
        int sent = ann.inventoriesSent;
        ann.pos  = round.spot;
        fake::ticks(5);
        CHECK(hasPrimary(ann));
        CHECK(ann.inUse.has_value());
        CHECK_EQ(ann.slot, slot);
        CHECK_EQ(ann.inventoriesSent, sent);
        CHECK_EQ(!ann.permissions["lateral_movement"], slot == C4);
        if (slot == C4) CHECK(runUntil("bombplant.c4planted", 4 * SECOND));
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("gun pickup: the nearest of two players gets it, and nobody gets two") {
    for (bool annIsNearer : {true, false}) {
        Round round;
        round.drop(round.cid, "ak47", round.spot);
        round.ann.pos = round.away(annIsNearer ? 0.1f : 0.4f);
        round.bob.pos = round.away(annIsNearer ? -0.4f : -0.1f);
        fake::ticks(5);
        CHECK_EQ(hasPrimary(round.ann), annIsNearer);
        CHECK_EQ(hasPrimary(round.bob), !annIsNearer);
        CHECK_EQ(onGround(), 0);
    }
    Round round;
    round.drop(round.cid, "ak47", round.away(0.3f));
    round.drop(round.dee, "m249", round.away(-0.1f));
    round.ann.pos = round.spot;
    fake::ticks(5);
    CHECK_EQ(primaryOf(round.ann), "xblockfire:m249"); // the nearer one
    CHECK_EQ(onGround(), 1);
    CHECK_EQ(fake::countItems(round.ann, "xblockfire:ak47"), 0);

    // Two players, two guns
    round.ann.pos = round.away(50);
    round.drop(round.ann, "m4a4", round.away(-0.1f));
    round.bob.pos = round.spot;
    round.eve.pos = round.away(0.1f);
    fake::ticks();
    CHECK(hasPrimary(round.bob) && hasPrimary(round.eve));
    CHECK(primaryOf(round.bob) != primaryOf(round.eve));
}

TEST("gun pickup: a click and a touch in the same tick are one pickup") {
    Round round;
    auto& gun     = round.drop(round.cid, "ak47", round.spot);
    round.bob.pos = round.spot;
    fake::attack(round.ann, gun);
    fake::ticks(5);
    CHECK_EQ(hasPrimary(round.ann) + hasPrimary(round.bob), 1);
    CHECK_EQ(onGround(), 0);
}

TEST("gun pickup: a bot does not take it by standing there") {
    Round round(true);
    auto& gun = round.drop(round.cid, "ak47", round.spot);
    round.bot->pos = round.spot;
    fake::ticks(1 * SECOND);
    CHECK(!hasPrimary(*round.bot));
    fake::attack(*round.bot, gun);
    CHECK(hasPrimary(*round.bot));
}
