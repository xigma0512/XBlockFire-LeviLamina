// The C4 from the hand of a carrier to the end of the round, and the shop that stays open after the buying phase.

#include "GameTest.h"

#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/core/shop/ShopCatalog.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "xbf/api/Math.h"

#include <algorithm>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

void makeBombSite(Vec3 const& at) {
    fake::world().blocks[{(int)std::floor(at.x), 80, (int)std::floor(at.z)}] = "minecraft:redstone_block";
}

bool canWalk(fake::Actor& player) { return player.permissions.try_emplace("lateral_movement", true).first->second; }
bool isPlanted() { return !fake::ofType(EntityIds::PlantedC4).empty(); }
bool isDropped() { return !fake::ofType(EntityIds::DroppedC4).empty(); }
bool reads(fake::Actor& player, char const* langKey) { return player.actionBar.contains(L::translate(langKey)); }

// The only entity of this type; one that is not in the world when there is none or more.
fake::Actor& only(char const* type) {
    static fake::Actor missing;
    auto               found = fake::ofType(type);
    CHECK_EQ(found.size(), 1u);
    return found.size() == 1 ? *found[0] : missing;
}

// Everywhere: carried, thrown, on the ground, planted.
int c4Count() {
    int count = (int)(fake::ofType(EntityIds::PlantedC4).size() + fake::ofType(EntityIds::DroppedC4).size());
    for (auto* player : fake::ofType("minecraft:player"))
        count += (int)std::ranges::count_if(player->inventory, [](auto const& item) {
            return typeOf(item) == ItemIds::C4 && !prop::isShownItem(item); // the dead see the C4 of a teammate
        });
    for (auto* item : fake::ofType("minecraft:item")) count += typeOf(*item->dropped) == ItemIds::C4;
    return count;
}

// Ticks until it is so, at most `limit`.
int ticksUntil(int limit, auto condition) {
    int ticks = 0;
    while (ticks < limit && !condition()) fake::ticks(), ++ticks;
    return ticks;
}

void hold(fake::Actor& player, char const* item) {
    fake::select(player, findItem(player, item).value_or(3));
    fake::ticks(1 * SECOND); // raised
    fake::use(player);
}

void plant(fake::Actor& player) {
    makeBombSite(player.pos);
    hold(player, ItemIds::C4);
    CHECK(runUntil("bombplant.c4planted", 5 * SECOND));
    fake::release(player);
}

void kill(fake::Actor& player) {
    fake::hurt(player, nullptr, 1000);
    fake::ticks(10);
    fake::respawn(player);
    fake::ticks();
}

bool canBuy(fake::Actor& player) { return BombPlantShopRules::canBuy(player); }
int  shopItems(fake::Actor& player) { return fake::countItems(player, ItemIds::Shop); }

void buy(fake::Actor& player, char const* product) {
    CHECK(!BombPlantShopRules::toggle(player, *ShopCatalogLookup::getProduct(product), false, BombPlantShopRules::pointLimit()));
}

} // namespace

TEST("c4: planting takes 3.5 seconds without a break, and may begin by walking into the site") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    makeBombSite(ann.pos);
    fake::ticks(5);
    hold(ann, ItemIds::C4);
    fake::ticks(5 * SECOND);
    CHECK_EQ(phase(), "bombplant.buying");
    CHECK(!canWalk(ann)); // a planting that ends would let her walk before the round begins
    fake::release(ann);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(!isPlanted());

    // Beside the site: only a message. A use that is refused by the server makes the client walk in jerks.
    Vec3 site = ann.pos;
    ann.pos   = math::add(site, Vec3{5, 0, 0});
    hold(ann, ItemIds::C4);
    fake::ticks(2);
    CHECK(reads(ann, "c4.planting.outside_range"));
    fake::ticks(5 * SECOND);
    CHECK(ann.inUse.has_value());
    CHECK(canWalk(ann));

    ann.pos = site; // still holding
    fake::ticks(3 * SECOND);
    CHECK(!canWalk(ann));
    CHECK(!isPlanted());
    fake::release(ann);
    fake::ticks(2);
    CHECK(canWalk(ann));
    CHECK_EQ(fake::countItems(ann, ItemIds::C4), 1);

    fake::use(ann); // from the beginning
    int ticks = ticksUntil(10 * SECOND, isPlanted);
    CHECK(ticks >= 70);
    CHECK(ticks <= 72);
    CHECK_EQ(c4Count(), 1);
    CHECK(runUntil("bombplant.c4planted", 20));
    CHECK(canWalk(ann));
    CHECK_EQ(MatchStats::get("Ann").plants, 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4: who has begun may slide a little: with a high ping the player stops late") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    Vec3 site = ann.pos;
    for (int x = -2; x <= 2; ++x) makeBombSite(math::add(site, Vec3{(float)x, 0, 0}));

    // Not before the C4 is raised
    fake::select(ann, findItem(ann, ItemIds::C4).value_or(3));
    fake::ticks();
    fake::use(ann);
    fake::ticks();
    CHECK(canWalk(ann));
    fake::ticks(1 * SECOND);
    CHECK(!canWalk(ann));
    ann.pos = math::add(site, Vec3{3, 0, 0});
    fake::ticks(2);
    CHECK(canWalk(ann)); // too far
    fake::release(ann);
    ann.pos = site;
    fake::ticks(5);

    fake::use(ann);
    fake::ticks(1 * SECOND);
    ann.pos = math::add(site, Vec3{2, 0, 0});
    CHECK(runUntil("bombplant.c4planted", 3 * SECOND));
    fake::release(ann);

    Vec3 c4 = only(EntityIds::PlantedC4).pos;
    cid.pos = math::add(c4, Vec3{1, 0, 0});
    hold(cid, ItemIds::Defuser);
    fake::ticks(10);
    cid.pos = math::add(c4, Vec3{2.5f, 0, 0});
    CHECK(runUntil("bombplant.roundend", 6 * SECOND));
    CHECK_EQ(MatchStats::get("Cid").defuses, 1);
}

TEST("c4: defusing takes 6 seconds beside it, for a living defender, also when all attackers are dead") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(ann);
    Vec3 c4 = only(EntityIds::PlantedC4).pos;
    kill(ann);
    fake::ticks(2 * SECOND);
    CHECK_EQ(phase(), "bombplant.c4planted");
    CHECK_EQ(score("defender"), 0);

    cid.pos = math::add(c4, Vec3{2, 0, 0}); // too far to begin
    hold(cid, ItemIds::Defuser);
    fake::ticks(2);
    CHECK(reads(cid, "c4.defuse.no_range"));
    fake::ticks(7 * SECOND);
    CHECK(canWalk(cid));
    CHECK_EQ(phase(), "bombplant.c4planted");

    cid.pos = math::add(c4, Vec3{1, 0, 0}); // still holding
    fake::ticks(5 * SECOND);
    CHECK(!canWalk(cid));
    cid.pos = math::add(c4, Vec3{4, 0, 0});
    fake::ticks(2);
    CHECK(reads(cid, "c4.defuse.interrupted"));
    CHECK(canWalk(cid));
    fake::ticks(2 * SECOND);
    CHECK_EQ(phase(), "bombplant.c4planted");

    cid.pos = c4; // from the beginning
    fake::ticks(3 * SECOND);
    dee.pos = c4; // the next one needs the whole time as well
    hold(dee, ItemIds::Defuser);
    fake::ticks(1 * SECOND);
    CHECK(canWalk(dee));
    kill(cid);
    CHECK(canWalk(cid));
    CHECK(!canWalk(dee));
    fake::release(dee);
    fake::ticks(2);
    fake::use(dee);
    int ticks = ticksUntil(10 * SECOND, [] { return !isPlanted(); });
    CHECK(ticks >= 6 * SECOND);
    CHECK(ticks <= 6 * SECOND + 2);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK(canWalk(dee));
    CHECK_EQ(score("defender"), 1);
    CHECK_EQ(score("attacker"), 0);
    CHECK_EQ(MatchStats::get("Dee").defuses, 1);
    CHECK_EQ(MatchStats::get("Cid").defuses, 0);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4: who plants or defuses is not pushed, whoever stands in them is") {
    Game  game;
    game.attacker("Ann");
    game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    bool  annHasIt = fake::countItems(fake::of(*findPlayerByName("Ann")), ItemIds::C4) == 1;
    auto& planter  = fake::of(*findPlayerByName(annHasIt ? "Ann" : "Bob"));
    auto& mate     = fake::of(*findPlayerByName(annHasIt ? "Bob" : "Ann"));
    // One tick with the other one in the player.
    auto isPushed = [](fake::Actor& player, fake::Actor& other) {
        other.pos       = math::add(player.pos, Vec3{0.3f, 0, 0});
        player.velocity = other.velocity = Vec3{0, 0, 0};
        fake::ticks();
        CHECK(other.velocity.x > 0);
        other.pos = math::add(player.pos, Vec3{5, 0, 0});
        return player.velocity.x != 0;
    };

    CHECK(isPushed(planter, mate));
    makeBombSite(planter.pos);
    hold(planter, ItemIds::C4);
    fake::ticks(5);
    CHECK(!isPushed(planter, mate));
    CHECK(!isPushed(planter, cid));
    fake::release(planter); // gives up
    fake::ticks(2);
    CHECK(isPushed(planter, mate));
    plant(planter);
    CHECK(isPushed(planter, mate));

    cid.pos = only(EntityIds::PlantedC4).pos;
    hold(cid, ItemIds::Defuser);
    fake::ticks(5);
    CHECK(!isPushed(cid, mate));
    fake::release(cid);
    fake::ticks(2);
    CHECK(isPushed(cid, mate));
}

TEST("c4: only one defender defuses at a time, the others wait and then need the whole time") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(ann);
    Vec3 c4 = only(EntityIds::PlantedC4).pos;

    cid.pos = dee.pos = c4;
    hold(cid, ItemIds::Defuser);
    fake::ticks(1 * SECOND);
    hold(dee, ItemIds::Defuser);
    fake::ticks(2);
    CHECK(!canWalk(cid));
    CHECK(canWalk(dee));
    CHECK(reads(dee, "c4.defuse.busy"));
    CHECK(!reads(cid, "c4.defuse.busy"));

    // Whoever waits does not disturb the first one.
    fake::release(dee);
    fake::ticks(2);
    fake::use(dee);
    fake::ticks(1 * SECOND);
    CHECK(!canWalk(cid));
    CHECK(canWalk(dee));

    // The first one lets go: the next one begins at once, from the beginning, and the first one has to wait now.
    fake::release(cid);
    fake::ticks(2);
    CHECK(canWalk(cid));
    CHECK(!canWalk(dee));
    fake::use(cid);
    fake::ticks(2);
    CHECK(canWalk(cid));
    CHECK(reads(cid, "c4.defuse.busy"));
    CHECK(!reads(dee, "c4.defuse.busy"));
    int ticks = ticksUntil(10 * SECOND, [] { return !isPlanted(); });
    CHECK(ticks >= 6 * SECOND - 5);
    CHECK(ticks <= 6 * SECOND);
    CHECK_EQ(MatchStats::get("Dee").defuses, 1);
    CHECK_EQ(MatchStats::get("Cid").defuses, 0);
    CHECK(canWalk(dee));
}

TEST("c4: both begin in the same tick: one of them defuses") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(ann);
    cid.pos = dee.pos = only(EntityIds::PlantedC4).pos;
    for (auto* player : {&cid, &dee}) fake::select(*player, 3);
    fake::ticks(1 * SECOND);
    for (auto* player : {&cid, &dee}) fake::use(*player);
    fake::ticks(2);
    CHECK(canWalk(cid) != canWalk(dee));
    CHECK(runUntil("bombplant.roundend", 7 * SECOND));
    CHECK_EQ(MatchStats::get("Cid").defuses + MatchStats::get("Dee").defuses, 1);
    CHECK(canWalk(cid));
    CHECK(canWalk(dee));
}

TEST("c4: the next one takes over when the first one dies, leaves or walks away") {
    for (int how = 0; how < 3; ++how) {
        Game  game;
        auto& ann = game.attacker("Ann");
        auto& cid = game.defender("Cid");
        auto& dee = game.defender("Dee");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        plant(ann);
        Vec3 c4 = only(EntityIds::PlantedC4).pos;
        cid.pos = dee.pos = c4;
        hold(cid, ItemIds::Defuser);
        fake::ticks(3 * SECOND);
        hold(dee, ItemIds::Defuser);
        fake::ticks(2);
        CHECK(canWalk(dee));
        if (how == 0) kill(cid);
        else if (how == 1) fake::leave(cid);
        else cid.pos = math::add(c4, Vec3{4, 0, 0});
        fake::ticks(2);
        CHECK(!canWalk(dee));
        fake::ticks(4 * SECOND); // the time of the first one does not count
        CHECK(isPlanted());
        CHECK(runUntil("bombplant.roundend", 3 * SECOND));
        CHECK_EQ(MatchStats::get("Dee").defuses, 1);
    }
}

TEST("c4: it explodes after 50 seconds, through walls, and the attackers win although they are dead") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(fake::countItems(ann, ItemIds::C4) ? ann : bob);
    kill(ann);
    kill(bob);
    Vec3 c4 = only(EntityIds::PlantedC4).pos;
    cid.pos = math::add(c4, Vec3{8, 0, 0});
    dee.pos = math::add(c4, Vec3{21, 0, 0}); // the radius is 20
    fake::world().walls.push_back(AABB{math::add(c4, Vec3{3, 0, -20}), math::add(c4, Vec3{4, 20, 20})});

    int ticks = ticksUntil(60 * SECOND, [] { return !isPlanted(); });
    CHECK(ticks >= 48 * SECOND); // it was planted almost two seconds before
    CHECK(ticks <= 50 * SECOND);
    CHECK(!MemberManager::isFighting(cid));
    CHECK(MemberManager::isFighting(dee));
    CHECK_EQ(dee.health, 40.0f);
    CHECK_EQ(MatchStats::get("Ann").kills + MatchStats::get("Bob").kills, 0);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK_EQ(score("attacker"), 1);

    // The next one goes off when the round has already been decided: no second point.
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::world().walls.clear();
    plant(fake::countItems(ann, ItemIds::C4) ? ann : bob);
    fake::ticks(48 * SECOND);
    kill(cid);
    kill(dee);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK(isPlanted());
    fake::ticks(2 * SECOND);
    CHECK(!isPlanted());
    CHECK(!MemberManager::isFighting(ann));
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    CHECK_EQ(score("attacker"), 2);
    CHECK_EQ(score("defender"), 0);
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4: one in every round, for a human before a bot") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    for (int i = 0; i < 4; ++i) BotManager::add(TeamEnum::Attacker);
    auto& bot = *fake::ofType("minecraft:player").back();
    game.start();
    for (int round = 1; round <= 4; ++round) {
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK_EQ(c4Count(), 1);
        CHECK_EQ(fake::countItems(ann, ItemIds::C4), 1);
        // What the next round finds: a survivor with the C4, the C4 on the ground, a planted one.
        if (round <= 2) {
            fake::select(ann, 3);
            fake::drop(ann);
            fake::ticks(2);
        }
        if (round == 1) fake::attack(bot, only(EntityIds::DroppedC4));
        if (round == 3) plant(ann);
        fake::ticks(5);
        CHECK_EQ(fake::countItems(bot, ItemIds::C4), round == 1 ? 1 : 0);
        CHECK_EQ(c4Count(), 1);
        kill(cid);
        CHECK(runUntil("bombplant.roundend", 20));
    }
    // The sides are switched.
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    CHECK(MemberManager::getPlayerTeam(cid) == TeamEnum::Attacker);
    CHECK_EQ(fake::countItems(cid, ItemIds::C4), 1);
    CHECK_EQ(c4Count(), 1);

    // Nobody but bots: one of them has it.
    MemberManager::chooseTeam(ann, TeamEnum::Defender);
    game.stop(true);
    fake::ticks(5);
    CHECK(runUntil("bombplant.buying", 20));
    CHECK_EQ(MemberManager::getPlayers({.team = TeamEnum::Attacker}).size(), 4u);
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(fake::countItems(ann, ItemIds::C4) + fake::countItems(cid, ItemIds::C4), 0);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4: it stays with the dead, the disconnected and those who are moved to the spectators, for the next attacker") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& eve = game.attacker("Eve");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    // Whoever has it goes to a place of their own.
    std::vector<fake::Actor*> attackers{&ann, &bob, &eve};
    auto carrier = [&]() -> fake::Actor& {
        auto found = std::ranges::find_if(attackers, [](auto* player) { return fake::countItems(*player, ItemIds::C4) > 0; });
        CHECK(found != attackers.end());
        return found == attackers.end() ? *attackers[0] : **found;
    };
    auto pickUp = [&](fake::Actor& player) {
        fake::attack(player, only(EntityIds::DroppedC4));
        fake::ticks(2);
    };

    auto& dead  = carrier();
    Vec3  where = dead.pos = math::add(dead.pos, Vec3{30, 0, 0});
    kill(dead); // comes back at the spawn point
    fake::ticks(2 * SECOND);
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(math::distance(only(EntityIds::DroppedC4).pos, where), 0);
    // Thrown to different sides, not on top of each other.
    Vec3 c4 = only(EntityIds::DroppedC4).velocity, gun = only("xblockfire:dropped_gun").velocity;
    CHECK(c4.x * gun.x + c4.z * gun.z < 0);
    std::erase(attackers, &dead);

    pickUp(cid); // a defender
    pickUp(dead);
    CHECK(isDropped());
    pickUp(*attackers[0]);
    CHECK(!isDropped());
    CHECK_EQ(fake::countItems(*attackers[0], ItemIds::C4), 1);
    CHECK_EQ(c4Count(), 1);

    auto& leaver = carrier();
    leaver.pos   = math::add(leaver.pos, Vec3{0, 0, 40});
    where        = leaver.pos;
    fake::leave(leaver);
    CHECK_EQ(fake::countItems(leaver, ItemIds::C4), 0); // would come back with the saved player
    fake::ticks(5);
    std::erase(attackers, &leaver);
    CHECK_EQ(c4Count(), 1);
    CHECK_EQ(math::distance(only(EntityIds::DroppedC4).pos, where), 0);

    auto& last = *attackers[0];
    pickUp(last);
    CHECK_EQ(fake::countItems(last, ItemIds::C4), 1);
    where = last.pos = math::add(last.pos, Vec3{0, 0, -40});
    CHECK(TeamSelection::apply(last, TeamEnum::Spectator, true) == TeamSelection::TeamChange::Now);
    fake::ticks(2);
    CHECK_EQ(c4Count(), 1);
    CHECK(isDropped());
    CHECK_EQ(math::distance(only(EntityIds::DroppedC4).pos, where), 0);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4: moved to another slot it goes back, and nothing that comes in the same tick takes its place") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.defender("Dee"); // the round goes on
    game.start();
    auto moveTo = [&](int slot) {
        if (typeOf(ann.inventory[3]) == ItemIds::C4) std::swap(ann.inventory[3], ann.inventory[slot]);
    };
    auto isBack = [&] { return typeOf(ann.inventory[3]) == ItemIds::C4 && c4Count() == 1; };

    CHECK(runUntil("bombplant.preroundstart", 20));
    for (int i = 0; i < 20 && phase() != "bombplant.buying"; ++i) moveTo(8), fake::ticks(); // where the shop comes
    CHECK_EQ(phase(), "bombplant.buying");
    fake::ticks();
    CHECK(isBack());
    CHECK_EQ(shopItems(ann), 1);

    for (int slot : {0, 1, 2, 4, 7, 8, 20}) {
        moveTo(slot);
        fake::ticks();
        CHECK(isBack());
    }
    CHECK_EQ(fake::countItems(ann, "xblockfire:glock17"), 1);
    CHECK_EQ(typeOf(ann.inventory[2]), ItemIds::Knife);

    moveTo(0);
    CHECK(!LoadoutManager::setPrimaryFree(ann, "ump45"));
    fake::ticks();
    CHECK(isBack());
    CHECK_EQ(typeOf(ann.inventory[0]), "xblockfire:ump45");
    moveTo(1);
    CHECK(!LoadoutManager::setSecondaryFree(ann, "deagle"));
    fake::ticks();
    CHECK(isBack());
    CHECK_EQ(typeOf(ann.inventory[1]), "xblockfire:deagle");
    for (auto id : {"flashbang", "smoke_grenade", "fragmentation"}) {
        auto const& product = *ShopCatalogLookup::getProduct(id);
        moveTo(product.slot);
        LoadoutManager::addThrowable(ann, id);
        fake::ticks();
        CHECK(isBack());
        CHECK_EQ(typeOf(ann.inventory[product.slot]), product.itemStackTypeId);
    }

    // From the ground.
    CHECK(!LoadoutManager::setPrimaryFree(cid, "ak47"));
    LoadoutManager::addThrowable(cid, "incendiary_grenade");
    LoadoutManager::clearPrimary(ann);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    kill(cid);
    moveTo(0);
    fake::attack(ann, only("xblockfire:dropped_gun"));
    fake::ticks(2);
    CHECK(isBack());
    CHECK_EQ(typeOf(ann.inventory[0]), "xblockfire:ak47");
    auto const& fire = *ShopCatalogLookup::getProduct("incendiary_grenade");
    moveTo(fire.slot);
    fake::pickUp(ann, only("minecraft:item"));
    fake::ticks(2);
    CHECK(isBack());
    CHECK_EQ(typeOf(ann.inventory[fire.slot]), fire.itemStackTypeId);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4: it lies where the carrier died, also when the body is back at the world spawn before the death counts") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.attacker("Bob");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    auto& carrier = fake::countItems(ann, ItemIds::C4) > 0 ? ann : fake::of(*findPlayerByName("Bob"));
    Vec3  where = carrier.pos = math::add(carrier.pos, Vec3{30, 0, 0});
    fake::hurt(carrier, nullptr, 1000);
    fake::respawn(carrier); // without a death screen it is this quick
    fake::ticks(2 * SECOND);
    CHECK_EQ(math::distance(only(EntityIds::DroppedC4).pos, where), 0);
    CHECK_EQ(math::distance(only("xblockfire:dropped_gun").pos, where), 0);
}

TEST("c4: Q throws it ahead, also while it is being planted") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    makeBombSite(ann.pos);
    for (bool planting : {false, true}) {
        fake::select(ann, 3);
        fake::ticks(1 * SECOND);
        fake::aimAt(ann, math::add(ann.pos, Vec3{10, 1.62f, 0}));
        if (planting) fake::use(ann);
        fake::ticks(1 * SECOND);
        CHECK_EQ(canWalk(ann), !planting);
        fake::drop(ann);
        fake::ticks(2);
        CHECK(canWalk(ann));
        CHECK_EQ(c4Count(), 1);
        auto& dropped = only(EntityIds::DroppedC4);
        CHECK(dropped.velocity.x > 0.3f);
        CHECK(dropped.velocity.y > 0.1f);
        fake::release(ann);
        fake::attack(ann, dropped);
        fake::ticks(2);
        CHECK_EQ(fake::countItems(ann, ItemIds::C4), 1);
    }
    CHECK_EQ(phase(), "bombplant.action");
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("c4: planting ends with the death or the connection of the player, and the C4 lies there") {
    for (bool leaves : {false, true}) {
        Game  game;
        auto& ann = game.attacker("Ann");
        auto& cid = game.defender("Cid");
        auto& bob = game.attacker("Bob");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        auto& planter = fake::countItems(ann, ItemIds::C4) ? ann : bob;
        auto& other   = &planter == &ann ? bob : ann;
        other.pos     = math::add(other.pos, Vec3{50, 0, 0}); // not in the line of fire
        makeBombSite(planter.pos);
        hold(planter, ItemIds::C4);
        fake::ticks(1 * SECOND);
        CHECK(!canWalk(planter));
        if (leaves) {
            fake::leave(planter);
        } else {
            cid.pos = math::add(planter.pos, Vec3{0, 0, -2});
            planter.health = 1;
            cid.sneaking   = true; // no random spread
            fake::select(cid, 1);
            fake::ticks(1 * SECOND);
            fake::aimAt(cid, math::add(planter.pos, Vec3{0, 1, 0}));
            fake::click(cid);
            fake::ticks(5);
            CHECK(!MemberManager::isFighting(planter));
            CHECK(canWalk(planter));
        }
        fake::ticks(5 * SECOND);
        CHECK(!isPlanted());
        CHECK(isDropped());
        CHECK_EQ(c4Count(), 1);
        CHECK_EQ(phase(), "bombplant.action");
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("c4: nothing is left when the plugin is disabled or the match is stopped while planting or defusing") {
    for (bool defusing : {false, true}) {
        for (auto end : {"disable", "stop", "restart"}) {
            Game  game;
            auto& ann = game.attacker("Ann");
            auto& cid = game.defender("Cid");
            game.start();
            CHECK(runUntil("bombplant.action", 30 * SECOND));
            auto& busy = defusing ? cid : ann;
            if (defusing) {
                plant(ann);
                cid.pos = ann.pos;
                hold(cid, ItemIds::Defuser);
            } else {
                makeBombSite(ann.pos);
                hold(ann, ItemIds::C4);
            }
            fake::ticks(2 * SECOND);
            CHECK(!canWalk(busy));

            if (end == std::string("disable")) {
                fake::disable();
                CHECK(canWalk(busy)); // nobody would let them walk again
                CHECK(!isPlanted());
                fake::ticks(5);
                fake::enable();
            } else {
                game.stop(end == std::string("restart"));
            }
            fake::ticks(20); // the button is still held
            if (end == std::string("restart")) {
                CHECK(runUntil("bombplant.action", 30 * SECOND));
                CHECK_EQ(fake::countItems(ann, ItemIds::C4), 1);
            } else {
                CHECK(runUntil("bombplant.idle", 20));
                CHECK_EQ(c4Count(), 0);
                fake::ticks(8 * SECOND);
                CHECK_EQ(c4Count(), 0);
            }
            CHECK(!isPlanted());
            fake::release(busy);
            fake::ticks(2);
            CHECK(canWalk(busy));
            CHECK_EQ(score("attacker") + score("defender"), 0);
            CHECK_EQ(fake::logged("E "), 0);
        }
    }
}

TEST("late shop: 20 seconds after the round has begun, for who stays there") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    int closed = ann.formsClosed;
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.pos    = math::add(ann.pos, Vec3{0.9f, 1.2f, 0}); // pushed by a teammate, and jumping
    fake::ticks(5 * SECOND);
    CHECK(canBuy(ann));
    CHECK_EQ(ann.formsClosed, closed); // it may be open since the buying phase

    int closedCid = cid.formsClosed;
    cid.pos       = math::add(cid.pos, Vec3{0, 0, 1.1f});
    fake::ticks(2);
    CHECK(!canBuy(cid));
    CHECK_EQ(cid.formsClosed, closedCid + 1);
    CHECK_EQ(shopItems(cid), 0);
    cid.pos = math::add(cid.pos, Vec3{0, 0, -1.1f});
    fake::ticks(2);
    CHECK(!canBuy(cid)); // not again in this round
    CHECK(canBuy(dee));

    fake::ticks(14 * SECOND);
    CHECK(canBuy(ann));
    CHECK_EQ(shopItems(ann), 1);
    buy(ann, "flashbang");
    CHECK_EQ(fake::countItems(ann, "xblockfire:flashbang_item"), 1);
    fake::ticks(1 * SECOND);
    CHECK(!canBuy(ann));
    CHECK(!canBuy(dee));
    CHECK_EQ(ann.formsClosed, closed + 1);
    CHECK_EQ(shopItems(ann), 0);

    kill(ann);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(canBuy(cid)); // the next round
    CHECK_EQ(shopItems(cid), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("late shop: closed by using anything but the shop, by death and by the end of the round") {
    Game  game;
    auto& c4      = game.attacker("Ann");
    auto& gun     = game.defender("Bob");
    auto& knife   = game.defender("Cid");
    auto& grenade = game.defender("Dee");
    auto& defuser = game.defender("Eve");
    auto& shop    = game.defender("Fay");
    auto& victim  = game.defender("Gus");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    buy(grenade, "smoke_grenade");
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::select(c4, 3);
    fake::select(gun, 1);
    fake::select(knife, 2);
    fake::select(grenade, 4);
    fake::select(defuser, 3);
    fake::select(shop, 8);
    fake::ticks(1 * SECOND);
    for (auto* player : {&c4, &gun, &knife, &grenade, &defuser, &shop, &victim}) {
        CHECK(canBuy(*player));
        fake::use(*player);
        CHECK_EQ(canBuy(*player), player == &shop || player == &victim); // in the same tick: the next click could be the shop
    }
    fake::ticks(5);
    CHECK_EQ(shopItems(gun), 1); // not while the button is held: a new inventory stops the fire
    for (auto* player : {&c4, &gun, &knife, &grenade, &defuser, &shop}) fake::release(*player);
    fake::ticks(2);
    for (auto* player : {&c4, &gun, &knife, &grenade, &defuser}) CHECK_EQ(shopItems(*player), 0);
    CHECK(canBuy(shop));
    CHECK_EQ(shopItems(shop), 1);

    CHECK(canBuy(victim));
    kill(victim);
    CHECK(!canBuy(victim));
    CHECK(canBuy(shop));
    kill(c4);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK(!canBuy(shop));
    CHECK_EQ(shopItems(shop), 0);

    // The planted C4 ends it, too.
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    plant(c4);
    CHECK(!canBuy(shop));
    CHECK_EQ(shopItems(shop), 0);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("late shop: a grenade held since the buying phase does not count until the button is pressed again") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    buy(cid, "smoke_grenade");
    fake::select(cid, ShopCatalogLookup::getProduct("smoke_grenade")->slot);
    fake::select(ann, 3);
    fake::ticks(1 * SECOND);
    fake::use(cid);
    fake::use(ann);
    CHECK(isUsingItem(cid));
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(!isUsingItem(cid));
    CHECK(isUsingItem(ann)); // the C4 may be held on the way to the bomb site
    fake::ticks(1 * SECOND);
    CHECK(canBuy(cid));
    CHECK_EQ(fake::countItems(cid, "xblockfire:smoke_grenade_item"), 1);
    fake::use(cid);
    CHECK(isUsingItem(cid));
    CHECK(!canBuy(cid));
}

TEST("late shop: closed when the match is stopped") {
    for (auto stopped : {"bombplant.buying", "bombplant.action"}) {
        for (bool restart : {false, true}) {
            Game  game;
            auto& ann = game.attacker("Ann");
            game.defender("Cid");
            game.start();
            CHECK(runUntil(stopped, 30 * SECOND));
            CHECK(canBuy(ann));
            int closed = ann.formsClosed;
            game.stop(restart);
            fake::ticks(2);
            if (stopped == std::string("bombplant.action")) CHECK(!canBuy(ann));
            CHECK(runUntil(restart ? "bombplant.buying" : "bombplant.idle", 30));
            CHECK(ann.formsClosed > closed);
            CHECK_EQ(canBuy(ann), restart);
            CHECK_EQ(shopItems(ann), restart ? 1 : 0);
            if (!restart) continue;
            buy(ann, "usp_s"); // the shop of the new match
            CHECK(runUntil("bombplant.action", 30 * SECOND));
            fake::ticks(19 * SECOND);
            CHECK(canBuy(ann));
            fake::ticks(1 * SECOND);
            CHECK(!canBuy(ann));
        }
    }
}

TEST("c4: who watches the planter hears what the planter hears, until the planting ends") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    auto& planter = fake::countItems(ann, ItemIds::C4) ? ann : bob;
    auto& mate    = &planter == &ann ? bob : ann;
    kill(mate);
    fake::ticks(2 * SECOND); // the own death comes first
    makeBombSite(planter.pos);
    hold(planter, ItemIds::C4);
    fake::ticks(1 * SECOND);
    for (auto* player : {&planter, &mate}) {
        CHECK(fake::heard(*player, "xblockfire.planting.self"));
        CHECK(!fake::heard(*player, "xblockfire.planting.broadcast"));
    }
    CHECK(fake::heard(cid, "xblockfire.planting.broadcast"));
    CHECK(!fake::heard(cid, "xblockfire.planting.self"));
    fake::release(planter);
    fake::ticks(2);
    for (auto* player : {&planter, &mate}) CHECK(std::ranges::contains(player->stoppedSounds, "xblockfire.planting.self"));
    CHECK(std::ranges::contains(cid.stoppedSounds, "xblockfire.planting.broadcast"));

    // Killed while planting: that ends it from outside.
    hold(planter, ItemIds::C4);
    fake::ticks(1 * SECOND);
    cid.stoppedSounds.clear();
    kill(planter);
    CHECK(std::ranges::contains(cid.stoppedSounds, "xblockfire.planting.broadcast"));
}

TEST("c4: one that is thrown in the tick of the new round's reset is gone, the new carrier has the only one") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    kill(cid);
    CHECK(runUntil("bombplant.roundend", 5 * SECOND));
    for (int i = 0; i < 30 * SECOND && !PhaseManager::isPhaseTransitioning(); ++i) fake::ticks();
    CHECK(PhaseManager::isPhaseTransitioning());
    fake::ticks(5); // the next one begins the new round
    CHECK_EQ(phase(), "bombplant.roundend");
    fake::select(ann, findItem(ann, ItemIds::C4).value_or(3));
    fake::drop(ann); // at the attacker spawn, where the new round puts her
    fake::ticks();
    CHECK_EQ(phase(), "bombplant.preroundstart");
    fake::ticks(5);
    CHECK_EQ(c4Count(), 1);
    CHECK(!isDropped());
    CHECK_EQ(fake::countItems(ann, ItemIds::C4), 1);
    CHECK_EQ(fake::logged("E "), 0);
}
