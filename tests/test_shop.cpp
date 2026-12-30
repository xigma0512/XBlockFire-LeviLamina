// The shop of bomb plant: points, limits and what the players then carry. Prices and points: docs/CONFIGURATION.md.

#include "GameTest.h"

#include "xbf/game/combat/weapon/GunActor.h"
#include "xbf/game/combat/weapon/systems/ActorManager.h"
#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/Ids.h"

#include <algorithm>
#include <array>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

std::string const OK, NO_POINTS = "shop.error.no_points", FULL = "shop.error.item_limit_reached",
                      ALL_FULL = "shop.error.throwable_total_limit_reached";

// As the form does when a card is clicked: a dark one buys, a lit one gives back.
std::string click(fake::Actor& player, std::string const& id, bool owned) {
    auto const* product = ShopCatalogLookup::getProduct(id);
    CHECK(product != nullptr);
    CHECK(BombPlantShopRules::canBuy(player));
    return BombPlantShopRules::toggle(player, *product, owned, BombPlantShopRules::pointLimit()).value_or(OK);
}
std::string buy(fake::Actor& player, std::string const& id) { return click(player, id, false); }
std::string giveBack(fake::Actor& player, std::string const& id) { return click(player, id, true); }

int points(fake::Actor& player) { return EconomyManager::getUsedPoints(player); }
int guns(fake::Actor& player, std::string const& id) { return fake::countItems(player, "xblockfire:" + id); }
int grenades(fake::Actor& player, std::string const& id) { return fake::countItems(player, "xblockfire:" + id + "_item"); }

// As at the start of the match: a full pistol, and all of the points.
bool hasOnlyThePistol(fake::Actor& player) {
    auto pistol = ActorManager::getActor(player.inventory[1]);
    bool others = false;
    for (auto const& product : shopCatalog())
        if (product.productId != DEFAULT_SECONDARY) others |= guns(player, product.productId) + grenades(player, product.productId) > 0;
    return !others && guns(player, DEFAULT_SECONDARY) == 1 && pistol && pistol->ammo == pistol->config.magazine.ammo && points(player) == 0
        && LoadoutManager::getLoadout(player).armorTier == ArmorTier::None && fake::countItems(player, ItemIds::Knife) == 1
        && fake::countItems(player, ItemIds::Defuser) == (MemberManager::getPlayerTeam(player) == TeamEnum::Defender);
}

// From the shop of one round to that of the next.
void winRound(fake::Actor& winner, fake::Actor& loser) {
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    shootDown(winner, loser);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
}

} // namespace

TEST("shop: the eight points of the first round, and giving back") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));

    CHECK_EQ(buy(ann, "ak47"), NO_POINTS);
    CHECK_EQ(buy(ann, "ump45"), NO_POINTS); // the cheapest primary
    CHECK_EQ(buy(ann, "armor_heavy"), NO_POINTS);
    CHECK_EQ(guns(ann, "ak47"), 0);
    CHECK_EQ(points(ann), 0);

    CHECK_EQ(buy(ann, "deagle"), OK);
    CHECK_EQ(guns(ann, "deagle"), 1);
    CHECK_EQ(guns(ann, "glock17"), 0);
    CHECK_EQ(buy(ann, "armor_light"), NO_POINTS);
    CHECK_EQ(buy(ann, "flashbang"), OK);
    CHECK_EQ(points(ann), 7);
    CHECK_EQ(buy(ann, "flashbang"), NO_POINTS);
    CHECK_EQ(grenades(ann, "flashbang"), 1);

    CHECK_EQ(buy(ann, "usp_s"), OK); // three points less than the Deagle
    CHECK_EQ(buy(ann, "armor_light"), OK);
    CHECK_EQ(points(ann), 8);
    CHECK_EQ(buy(ann, "flashbang"), NO_POINTS);

    CHECK_EQ(giveBack(ann, "armor_light"), OK);
    CHECK_EQ(giveBack(ann, "usp_s"), OK);
    CHECK_EQ(guns(ann, "usp_s"), 0);
    CHECK_EQ(guns(ann, "glock17"), 1);
    CHECK_EQ(points(ann), 2);
}

TEST("shop: another primary costs the difference only, and grenades have two limits") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    winRound(ann, cid);

    // 20 points
    CHECK_EQ(buy(ann, "ak47"), OK);
    CHECK_EQ(buy(ann, "armor_light"), OK);
    CHECK_EQ(points(ann), 18);
    CHECK_EQ(buy(ann, "m4a4"), OK); // costs the same
    CHECK_EQ(points(ann), 18);
    CHECK_EQ(guns(ann, "ak47"), 0);
    CHECK_EQ(guns(ann, "m4a4"), 1);
    CHECK_EQ(buy(ann, "m249"), NO_POINTS); // three more
    CHECK_EQ(guns(ann, "m4a4"), 1);
    CHECK_EQ(giveBack(ann, "armor_light"), OK);
    CHECK_EQ(buy(ann, "m249"), OK);
    CHECK_EQ(points(ann), 17);
    CHECK_EQ(buy(ann, "ump45"), OK);
    CHECK_EQ(points(ann), 9);
    CHECK_EQ(buy(ann, "armor_heavy"), OK); // all of the points
    CHECK_EQ(buy(ann, "sg200"), NO_POINTS);
    CHECK_EQ(points(ann), 20);
    CHECK_EQ(giveBack(ann, "armor_heavy"), OK);
    CHECK_EQ(giveBack(ann, "ump45"), OK);
    CHECK_EQ(guns(ann, "ump45"), 0);
    CHECK_EQ(points(ann), 0);

    CHECK_EQ(buy(ann, "smoke_grenade"), OK);
    CHECK_EQ(buy(ann, "smoke_grenade"), FULL);
    CHECK_EQ(buy(ann, "flashbang"), OK);
    CHECK_EQ(buy(ann, "flashbang"), OK);
    CHECK_EQ(buy(ann, "flashbang"), FULL);
    CHECK_EQ(buy(ann, "fragmentation"), OK);
    CHECK_EQ(points(ann), 11);
    CHECK_EQ(buy(ann, "incendiary_grenade"), ALL_FULL); // the points are there
    CHECK_EQ(grenades(ann, "incendiary_grenade"), 0);
    CHECK_EQ(giveBack(ann, "flashbang"), OK);
    CHECK_EQ(buy(ann, "incendiary_grenade"), OK);
    CHECK_EQ(points(ann), 14);
    CHECK_EQ(grenades(ann, "smoke_grenade") + grenades(ann, "flashbang") + grenades(ann, "fragmentation"), 3);
}

TEST("shop: every round begins with the pistol only, for the dead, the survivors and who comes in later") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    // the second half starts after the fourth round, on the other side
    std::pair sides{&ann, &cid}; // who survives, who dies
    for (int limit : {8, 20, 33, 35, 8, 20}) {
        CHECK_EQ(BombPlantShopRules::pointLimit(), limit);
        for (auto* player : {&ann, &cid}) {
            CHECK(hasOnlyThePistol(*player));
            CHECK_EQ(buy(*player, "usp_s"), OK);
            CHECK_EQ(buy(*player, limit == 8 ? "flashbang" : "ump45"), OK);
            CHECK_EQ(buy(*player, "armor_light"), OK);
        }
        auto old = std::array{ann.inventory[0], ann.inventory[1], cid.inventory[0], cid.inventory[1]};
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        for (auto* player : {&ann, &cid}) {
            fake::select(*player, findItem(*player, limit == 8 ? "xblockfire:flashbang_item" : "xblockfire:ump45").value_or(8)); // what is in the hand goes too
            ActorManager::getActor(player->inventory[1])->ammo = 3;
        }
        fake::hurt(*sides.second, nullptr, 1000);
        CHECK(runUntil("bombplant.buying", 10 * SECOND));
        fake::respawn(*sides.second);
        std::swap(sides.first, sides.second);
        for (auto const& gun : old) CHECK(!ActorManager::getActor(gun)); // also for a copy hidden somewhere
    }

    auto& eve = fake::join("Eve");
    TeamSelection::apply(eve, TeamEnum::Defender, false);
    winRound(ann, cid);
    CHECK(hasOnlyThePistol(eve));
    CHECK(runUntil("bombplant.action", 30 * SECOND)); // nobody buys
    for (auto* player : {&ann, &cid, &eve}) CHECK(hasOnlyThePistol(*player));
}

TEST("shop: a gun taken from the dead does not come along into the next round") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    winRound(ann, cid);
    CHECK_EQ(buy(cid, "ak47"), OK);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    shootDown(ann, cid);
    auto onGround = fake::ofType("xblockfire:dropped_gun");
    CHECK_EQ(onGround.size(), 1u);
    fake::select(ann, 0);
    fake::attack(ann, *onGround.front());
    CHECK_EQ(guns(ann, "ak47"), 1);
    auto rifle = ann.inventory[0];
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    CHECK(hasOnlyThePistol(ann));
    CHECK(hasOnlyThePistol(cid));
    CHECK(!ActorManager::getActor(rifle));
}

TEST("shop: what is bought stays for the round, also in the time after the buying phase") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    CHECK_EQ(buy(ann, "skorpion"), OK);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(buy(ann, "armor_light"), OK);
    fake::ticks(25 * SECOND);
    CHECK(!BombPlantShopRules::canBuy(ann));
    CHECK_EQ(guns(ann, "skorpion"), 1);
    CHECK_EQ(points(ann), 7);
}

TEST("shop: only for those who fight, and only they are told how to open it") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    auto& dee = fake::join("Dee");
    TeamSelection::apply(dee, TeamEnum::Spectator, false);
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    auto& eve = fake::join("Eve"); // no team yet
    fake::ticks(5);
    auto isTold = [](fake::Actor const& player) { return player.subtitle.contains("開啟商店"); };
    CHECK(BombPlantShopRules::canBuy(ann));
    CHECK(isTold(ann));
    for (auto* watcher : {&dee, &eve}) {
        CHECK(!BombPlantShopRules::canBuy(*watcher));
        CHECK(gameroom().activeMode().shopClosedReason(*watcher) != nullptr);
        CHECK(!isTold(*watcher));
    }
}
