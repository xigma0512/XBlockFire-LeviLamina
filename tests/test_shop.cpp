// The shop of bomb plant: points, limits and what the players then carry. Prices and points: docs/CONFIGURATION.md.

#include "GameTest.h"

#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/bombplant/EconomyManager.h"
#include "xbf/game/core/players/TeamSelection.h"

#include <algorithm>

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

// From the shop of one round to that of the next.
void winRound(fake::Actor& winner, fake::Actor& loser) {
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    shootDown(winner, loser);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
}

} // namespace

TEST("shop: the ten points of the first round, and giving back") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));

    CHECK_EQ(buy(ann, "ak47"), NO_POINTS);
    CHECK_EQ(buy(ann, "armor_heavy"), NO_POINTS);
    CHECK_EQ(guns(ann, "ak47"), 0);
    CHECK_EQ(points(ann), 0);

    CHECK_EQ(buy(ann, "deagle"), OK);
    CHECK_EQ(guns(ann, "deagle"), 1);
    CHECK_EQ(guns(ann, "glock17"), 0);
    CHECK_EQ(buy(ann, "armor_light"), OK);
    CHECK_EQ(buy(ann, "flashbang"), OK);
    CHECK_EQ(points(ann), 10);
    CHECK_EQ(buy(ann, "flashbang"), NO_POINTS);
    CHECK_EQ(grenades(ann, "flashbang"), 1);

    CHECK_EQ(buy(ann, "usp_s"), OK); // two points less than the Deagle
    CHECK_EQ(buy(ann, "flashbang"), OK);
    CHECK_EQ(grenades(ann, "flashbang"), 2);
    CHECK_EQ(points(ann), 10);

    CHECK_EQ(giveBack(ann, "flashbang"), OK);
    CHECK_EQ(grenades(ann, "flashbang"), 1);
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
    CHECK_EQ(points(ann), 11);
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

TEST("shop: the equipment is kept until a round has fewer points") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    CHECK_EQ(BombPlantShopRules::pointLimit(), 10);
    CHECK_EQ(buy(cid, "armor_light"), OK);
    CHECK_EQ(buy(cid, "smoke_grenade"), OK);
    for (int limit : {20, 33, 40}) {
        winRound(ann, cid);
        CHECK_EQ(BombPlantShopRules::pointLimit(), limit);
        if (limit == 20) CHECK_EQ(buy(ann, "ak47"), OK);
        if (limit == 33) CHECK_EQ(buy(ann, "usp_s"), OK);
        if (limit == 40) CHECK_EQ(buy(ann, "armor_heavy"), OK);
        CHECK_EQ(guns(ann, "ak47"), 1);
    }
    CHECK_EQ(points(ann), 27);
    ann.messages.clear();
    cid.messages.clear();
    winRound(ann, cid);

    CHECK_EQ(BombPlantShopRules::pointLimit(), 10);
    auto toldSo = [](fake::Actor const& player) {
        return std::ranges::any_of(player.messages, [](auto const& line) { return line.contains("已重置部分裝備"); });
    };
    CHECK(toldSo(ann));
    CHECK_EQ(guns(ann, "ak47"), 0);
    CHECK_EQ(guns(ann, "usp_s"), 1); // the pistol fits
    CHECK_EQ(points(ann), 2);
    CHECK(!toldSo(cid)); // died in every round and keeps his
    CHECK_EQ(grenades(cid, "smoke_grenade"), 1);
    CHECK_EQ(points(cid), 7);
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
    auto isTold = [](fake::Actor const& player) { return player.subtitle.contains("羽毛"); };
    CHECK(BombPlantShopRules::canBuy(ann));
    CHECK(isTold(ann));
    for (auto* watcher : {&dee, &eve}) {
        CHECK(!BombPlantShopRules::canBuy(*watcher));
        CHECK(gameroom().activeMode().shopClosedReason(*watcher) != nullptr);
        CHECK(!isTold(*watcher));
    }
}
