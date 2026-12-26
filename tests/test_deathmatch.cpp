// Deathmatch: the respawn, how a match is decided, and what counts as a kill or an assist.

#include "GameTest.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/gun/WeaponSettings.h"
#include "xbf/game/core/mode/deathmatch/DeathmatchShopRules.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/world/MapRegister.h"

#include <cmath>
#include <initializer_list>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

constexpr char const* FRAG = "xblockfire:fragmentation";
constexpr char const* FIRE = "xblockfire:incendiary_grenade";

bool fights(fake::Actor& player) { return MemberManager::isFighting(player); }

struct Deathmatch : Game {
    std::uint64_t began = 0; // tick

    // Without health packs (test_health_packs.cpp): here many are killed in one place, with next to no health.
    void begin() {
        auto config                   = MatchSettings::get();
        config.deathmatch.healthPacks = false;
        MatchSettings::set(config);
        setMode(GameModeEnum::Deathmatch);
        start();
        CHECK(runUntil("deathmatch.action", 15 * SECOND));
        began = scheduler().currentTick();
        fake::ticks(6 * SECOND); // nobody is invincible any more
    }
    void runTo(int ticksAfterBegin) { fake::ticks((int)(began + ticksAfterBegin - scheduler().currentTick())); }
};

// Places of the tests: far from each other and from the spawns of the map, where respawned players are.
Vec3 place(int number) { return Vec3{1000.5f + 100.0f * number, 86, 0.5f}; }

// The gun is raised and aimed at the victim, who will not survive a shot.
void aimToKill(fake::Actor& shooter, fake::Actor& victim) {
    victim.pos       = math::add(shooter.pos, Vec3{0, 0, 2});
    victim.health    = 1;
    shooter.sneaking = true; // no random spread
    fake::select(shooter, 1);
    fake::aimAt(shooter, math::add(victim.pos, Vec3{0, 1.2f, 0}));
    fake::ticks(1 * SECOND);
}

// Returns in the tick of the death.
void shoot(fake::Actor& shooter, fake::Actor& victim) {
    fake::click(shooter);
    for (int i = 0; i < 5 && fights(victim); ++i) fake::ticks();
    CHECK(!fights(victim));
}

void kill(fake::Actor& shooter, fake::Actor& victim) {
    aimToKill(shooter, victim);
    shoot(shooter, victim);
}

// Up to the moment the button is released. The rest is up to the behavior pack: it takes the item and spawns the grenade.
void letGo(fake::Actor& thrower, std::string const& type) {
    auto slot = findItem(thrower, type + "_item");
    CHECK(slot.has_value());
    if (!slot) return;
    fake::select(thrower, *slot);
    fake::ticks(1 * SECOND);
    fake::use(thrower);
    fake::ticks(2);
    fake::release(thrower);
    clearSlot(thrower, *slot);
    fake::ticks(3);
}

fake::Actor& appear(std::string const& type, Vec3 const& at) {
    auto& grenade    = fake::of(*spawnEntity(0, type, at));
    grenade.velocity = Vec3{0, 0, 1.4f};
    fake::ticks(2);
    return grenade;
}

fake::Actor& throwGrenade(fake::Actor& thrower, std::string const& type) {
    letGo(thrower, type);
    return appear(type, headLocation(thrower));
}

void explodeAt(fake::Actor& frag, Vec3 const& at) {
    frag.pos = math::add(at, Vec3{0, 0.2f, 0});
    fake::ticks(2 * SECOND);
}

void burnAt(fake::Actor& incendiary, Vec3 const& at) {
    BlockPos ground{(int)std::floor(at.x), (int)at.y - 1, (int)std::floor(at.z)};
    incendiary.pos = at;
    fake::hitBlock(incendiary, {ground, BlockFace::Up, at});
}

// Holds the knife (1 damage, 20 times a second) until it has taken this much.
void stab(fake::Actor& attacker, fake::Actor& victim, int damage) {
    victim.pos = math::add(attacker.pos, Vec3{0, 0, 1.2f});
    fake::select(attacker, 2);
    fake::aimAt(attacker, math::add(victim.pos, Vec3{0, 1.2f, 0}));
    fake::ticks(1 * SECOND);
    double before = MatchStats::get(attacker.name).damage;
    fake::use(attacker);
    for (int i = 0; i < 3 * SECOND && MatchStats::get(attacker.name).damage < before + damage; ++i) fake::ticks();
    fake::release(attacker);
    CHECK_EQ(MatchStats::get(attacker.name).damage, before + damage);
}

int ticksUntilBack(fake::Actor& player) {
    int ticks = 0;
    for (; !fights(player) && ticks < 20 * SECOND; ++ticks) fake::ticks();
    return ticks;
}
bool isRespawnTime(int ticks) { return std::abs(ticks - 5 * SECOND) <= 2; }

bool isAtSpawnOf(TeamEnum team, fake::Actor const& player) {
    auto const& spawns = MapRegister::getMap(0).positions.dm_spawns;
    return std::ranges::any_of(team == TeamEnum::Attacker ? spawns.Attacker : spawns.Defender, [&](Position const& spawn) {
        return math::distance(spawn.toVec3(), player.pos) < 0.01;
    });
}

bool reads(fake::Actor const& player, std::string const& text) {
    return std::ranges::any_of(player.messages, [&](auto const& message) { return message.contains(text); });
}

} // namespace

TEST("deathmatch: back after 5 seconds with everything, and grenades only then") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.begin();
    CHECK(gameroom().activeMode().shopClosedReason(cid) == nullptr); // for 10 seconds
    ann.pos = place(0);
    cid.pos = place(1);
    explodeAt(throwGrenade(cid, FRAG), place(2));
    fake::ticks(35 * SECOND);
    CHECK_EQ(fake::countItems(cid, "xblockfire:fragmentation_item"), 0);

    kill(ann, cid);
    CHECK(cid.mode == xbf::GameMode::Spectator);
    CHECK_EQ(fake::countItems(cid, ItemIds::Knife), 0);
    CHECK_EQ(score("attacker"), 1);
    CHECK(isRespawnTime(ticksUntilBack(cid)));
    CHECK(cid.mode == xbf::GameMode::Adventure);
    CHECK_EQ(cid.health, 40.0f);
    CHECK(isAtSpawnOf(TeamEnum::Defender, cid));
    CHECK_EQ(cid.permissions["lateral_movement"], true);
    for (auto item : {ItemIds::Knife, "xblockfire:glock17", "xblockfire:fragmentation_item", "xblockfire:incendiary_grenade_item",
                      "xblockfire:smoke_grenade_item", "xblockfire:flashbang_item"})
        CHECK_EQ(fake::countItems(cid, item), 1);

    // Safe at first, and time to choose a gun, which stays for the next lives.
    CHECK(gameroom().activeMode().shopClosedReason(cid) == nullptr);
    CHECK(!DeathmatchShopRules::choose(cid, *ShopCatalogLookup::getProduct("ak47")));
    aimToKill(ann, cid);
    fake::click(ann);
    fake::ticks(5);
    CHECK(fights(cid));
    fake::ticks(10 * SECOND);
    CHECK(gameroom().activeMode().shopClosedReason(cid) != nullptr);
    kill(ann, cid);
    CHECK_EQ(score("attacker"), 2);
    CHECK_EQ(MatchStats::get("Cid").deaths, 2);
    CHECK(isRespawnTime(ticksUntilBack(cid)));
    CHECK_EQ(fake::countItems(cid, "xblockfire:ak47"), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("deathmatch: no shop for the dead, and a grenade held since the start has to be pressed again") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.pre_start", 20));
    fake::select(ann, findItem(ann, std::string(FRAG) + "_item").value_or(4));
    fake::ticks(1 * SECOND);
    fake::use(ann);
    CHECK(isUsingItem(ann));
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    CHECK(!isUsingItem(ann));
    fake::ticks(6 * SECOND);
    ann.pos = place(0);
    CHECK(gameroom().activeMode().shopClosedReason(cid) == nullptr);
    kill(ann, cid);
    CHECK(gameroom().activeMode().shopClosedReason(cid) != nullptr); // the ten seconds are not over
}

TEST("deathmatch: a team that leaves loses") {
    for (bool attackersLeave : {false, true}) {
        Deathmatch game;
        auto&      ann = game.attacker("Ann");
        auto&      cid = game.defender("Cid");
        game.begin();
        fake::leave(attackersLeave ? ann : cid);
        CHECK(runUntil("deathmatch.gameover", 1 * SECOND));
        CHECK(fake::heard(attackersLeave ? cid : ann, "xblockfire.match_win"));
    }
}

TEST("a fall is the kill of the enemy who hit last, for ten seconds") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      bob = game.attacker("Bob");
    auto&      cid = game.defender("Cid");
    auto&      dee = game.defender("Dee");
    game.begin();
    ann.pos = place(0);
    bob.pos = place(3);
    auto hit = [](fake::Actor& shooter, fake::Actor& victim) {
        aimToKill(shooter, victim);
        victim.health = victim.maxHealth;
        fake::click(shooter);
        fake::ticks(3);
        CHECK(fights(victim) && victim.health < victim.maxHealth);
    };
    auto burn = [](fake::Actor& thrower, fake::Actor& victim) {
        victim.pos = place(1);
        burnAt(throwGrenade(thrower, FIRE), victim.pos);
        fake::ticks(2 * SECOND);
        CHECK(fights(victim) && victim.health < victim.maxHealth);
        victim.pos = place(2);
    };
    auto fall = [](fake::Actor& victim) {
        fake::hurt(victim, nullptr, 1000);
        fake::ticks(10);
        fake::respawn(victim);
        CHECK(!fights(victim));
        CHECK(isRespawnTime(ticksUntilBack(victim) + 5));
        CHECK(isAtSpawnOf(TeamEnum::Defender, victim));
        fake::ticks(6 * SECOND); // not invincible any more
    };
    auto kills = [](fake::Actor& player) { return MatchStats::get(player.name).kills; };

    hit(bob, cid);
    hit(ann, cid);
    fall(cid);
    CHECK_EQ(kills(ann), 1);
    CHECK_EQ(kills(bob), 0);
    CHECK_EQ(score("attacker"), 1);
    burn(bob, cid);
    fall(cid);
    CHECK_EQ(kills(bob), 1);
    CHECK_EQ(score("attacker"), 2);

    fall(cid); // nothing of the life before
    hit(ann, cid);
    burn(dee, cid); // a teammate does not take it from the enemy
    fall(cid);
    CHECK_EQ(kills(ann), 2);
    hit(ann, cid);
    fake::ticks(10 * SECOND);
    fall(cid);
    CHECK_EQ(kills(ann), 2);
    CHECK_EQ(kills(bob), 1);
    CHECK_EQ(kills(dee), 0);
    CHECK_EQ(score("attacker"), 3);
    CHECK_EQ(MatchStats::get("Cid").deaths, 5);
}

TEST("deathmatch: who is back sooner than the death counts is out of the fight at once") {
    Deathmatch game;
    game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.begin();
    fake::hurt(cid, nullptr, 1000);
    fake::respawn(cid);
    fake::ticks();
    CHECK(!fights(cid));
    CHECK_EQ(MatchStats::get("Cid").deaths, 1);
    fake::ticks(10);
    CHECK_EQ(MatchStats::get("Cid").deaths, 1);
}

TEST("deathmatch: a body that comes back only after the respawn is put where the player should be") {
    Deathmatch game;
    game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.begin();
    fake::hurt(cid, nullptr, 1000);
    fake::ticks(6 * SECOND);
    CHECK(fights(cid));
    fake::respawn(cid);
    fake::ticks(2);
    CHECK(isAtSpawnOf(TeamEnum::Defender, cid));
    CHECK_EQ(cid.health, 40.0f);
}

TEST("deathmatch: leaving, watching or being moved while waiting for the respawn") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.defender("Dee");
    game.begin();
    ann.pos = place(0);

    kill(ann, cid);
    fake::ticks(2 * SECOND);
    fake::leave(cid);
    fake::ticks(1 * SECOND);
    CHECK_EQ(phase(), "deathmatch.action");
    auto& again = fake::join("Cid");
    CHECK(MemberManager::getPlayerTeam(again) == TeamEnum::Defender);
    CHECK(isRespawnTime(ticksUntilBack(again)));
    CHECK_EQ(again.health, 40.0f);
    CHECK_EQ(MatchStats::get("Cid").deaths, 1);

    fake::ticks(6 * SECOND);
    kill(ann, again);
    fake::ticks(2 * SECOND);
    TeamSelection::apply(again, TeamEnum::Spectator, true);
    fake::ticks(10 * SECOND);
    CHECK(!fights(again));
    CHECK(again.mode == xbf::GameMode::Spectator);
    TeamSelection::apply(again, TeamEnum::Defender, false);
    CHECK(isRespawnTime(ticksUntilBack(again)));

    // The five seconds start again with the new choice.
    fake::ticks(6 * SECOND);
    kill(ann, again);
    fake::ticks(2 * SECOND);
    TeamSelection::apply(again, TeamEnum::Spectator, true);
    fake::ticks(1 * SECOND);
    TeamSelection::apply(again, TeamEnum::Defender, false);
    CHECK(isRespawnTime(ticksUntilBack(again)));

    // An admin moves somebody who is alive: with the next respawn, and until then it is a kill of an enemy.
    fake::ticks(6 * SECOND);
    TeamSelection::apply(again, TeamEnum::Attacker, true);
    CHECK(MemberManager::getPlayerTeam(again) == TeamEnum::Defender);
    kill(ann, again);
    CHECK_EQ(score("attacker"), 4);
    CHECK(isRespawnTime(ticksUntilBack(again)));
    CHECK(MemberManager::getPlayerTeam(again) == TeamEnum::Attacker);
    CHECK(isAtSpawnOf(TeamEnum::Attacker, again));
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("deathmatch: 50 kills win, and nothing counts after that") {
    Deathmatch                game;
    std::vector<fake::Actor*> throwers, victims;
    for (int i = 0; i < 5; ++i) throwers.push_back(&game.attacker("A" + std::to_string(i)));
    for (int i = 0; i < 10; ++i) victims.push_back(&game.defender("D" + std::to_string(i)));
    game.begin();
    for (int i = 0; i < 5; ++i) throwers[i]->pos = place(i);
    auto &ann = *throwers[0], &bob = *throwers[1], &last = *victims[9];

    // One grenade each: 10, 20, 30, 40, 49.
    for (int i = 0; i < 5; ++i) {
        for (auto* victim : victims) {
            victim->pos    = place(10);
            victim->health = 1;
        }
        if (i == 4) last.pos = place(11);
        explodeAt(throwGrenade(*throwers[i], FRAG), place(10));
        fake::ticks(12 * SECOND);
    }
    CHECK_EQ(score("attacker"), 49);
    CHECK_EQ(phase(), "deathmatch.action");
    CHECK_EQ(MatchStats::get("A1").kills, 10);
    CHECK_EQ(MatchStats::get("A1").damage, 10.0); // what they had left

    aimToKill(bob, *victims[0]);
    kill(ann, last);
    CHECK_EQ(score("attacker"), 50);
    fake::ticks(2);
    CHECK_EQ(phase(), "deathmatch.action"); // decided, but not over yet
    shoot(bob, *victims[0]);
    CHECK(runUntil("deathmatch.gameover", 10));
    CHECK(fake::heard(ann, "xblockfire.match_win"));
    CHECK(fake::heard(last, "xblockfire.match_lose"));
    kill(bob, *victims[1]);
    CHECK_EQ(score("attacker"), 50);
    CHECK_EQ(MatchStats::get("A0").kills, 11);
    CHECK_EQ(MatchStats::get("A1").kills, 10);
    CHECK_EQ(MatchStats::get("A1").damage, 10.0);
    CHECK_EQ(MatchStats::get("D0").deaths, 5);
    CHECK_EQ(MatchStats::get("D1").deaths, 5);

    fake::ticks(6 * SECOND);
    CHECK_EQ(phase(), "deathmatch.gameover");
    CHECK(!fights(last)); // nobody comes back into a match that is over
    CHECK(runUntil("deathmatch.idle", 5 * SECOND));
    CHECK(last.mode == xbf::GameMode::Adventure);
    CHECK_EQ(fake::countItems(last, ItemIds::LobbyMenu), 1);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("deathmatch: after 10 minutes the team with more kills wins") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    game.begin();
    cid.pos = place(0);
    kill(cid, ann);
    game.runTo((10 * 60 - 1) * SECOND);
    CHECK_EQ(phase(), "deathmatch.action");
    CHECK(runUntil("deathmatch.gameover", 2 * SECOND));
    CHECK(!reads(ann, "驟死賽"));
    CHECK(fake::heard(cid, "xblockfire.match_win"));
    CHECK(fake::heard(ann, "xblockfire.match_lose"));
}

TEST("deathmatch: other kills, times and respawns, from the next match on") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    auto       set = [](MatchSettings::DeathmatchRules rules) {
        auto config       = MatchSettings::get();
        config.deathmatch = rules;
        CHECK(MatchSettings::set(config).corrections.empty());
    };
    set({.winningScore = 2, .matchSeconds = 90, .respawnSeconds = 1});
    game.begin();
    ann.pos = place(0);
    set({.winningScore = 1, .matchSeconds = 60, .respawnSeconds = 30}); // for the match after this one
    kill(ann, cid);
    CHECK(std::abs(ticksUntilBack(cid) - 1 * SECOND) <= 2);
    CHECK_EQ(phase(), "deathmatch.action");
    fake::ticks(6 * SECOND);
    kill(ann, cid);
    CHECK(runUntil("deathmatch.gameover", 10));
    CHECK(fake::heard(ann, "xblockfire.match_win"));
    CHECK(runUntil("deathmatch.idle", 15 * SECOND));

    set({.winningScore = 9, .matchSeconds = 60, .respawnSeconds = 30});
    game.begin();
    cid.pos = place(1);
    kill(cid, ann);
    fake::ticks(20 * SECOND);
    CHECK(!fights(ann));
    game.runTo(59 * SECOND);
    CHECK_EQ(phase(), "deathmatch.action");
    CHECK(runUntil("deathmatch.gameover", 2 * SECOND));
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("deathmatch: a draw goes on until the next kill of an enemy") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    auto&      dee = game.defender("Dee");
    game.begin();
    ann.pos = place(0);
    kill(ann, cid);
    fake::ticks(12 * SECOND);
    cid.pos = place(1);
    kill(cid, ann);
    game.runTo((10 * 60 - 1) * SECOND);
    CHECK(!reads(ann, "驟死賽"));
    fake::ticks(2 * SECOND);
    CHECK(reads(ann, "驟死賽"));
    fake::ticks(60 * SECOND);
    CHECK_EQ(phase(), "deathmatch.action");

    cid.pos = dee.pos = place(1);
    cid.health = dee.health = 1;
    explodeAt(throwGrenade(cid, FRAG), place(1));
    CHECK(!fights(cid));
    CHECK(!fights(dee));
    fake::hurt(ann, nullptr, 1000);
    fake::ticks(12 * SECOND);
    CHECK(fights(cid));
    CHECK_EQ(phase(), "deathmatch.action");
    CHECK_EQ(score("attacker"), 1);
    CHECK_EQ(score("defender"), 1);

    fake::respawn(ann);
    fake::ticks();
    cid.pos = place(1);
    kill(cid, ann);
    CHECK(runUntil("deathmatch.gameover", 10));
    CHECK_EQ(score("defender"), 2);
    CHECK(fake::heard(dee, "xblockfire.match_win"));
    CHECK(fake::heard(ann, "xblockfire.match_lose"));
}

TEST("an assist takes 40% of the health in the same life, from an enemy who is not the killer") {
    Deathmatch game;
    fake::setConfig<WeaponSettings::Config>("weapon.json", [](auto& config) {
        config.knife.damage           = 1;
        config.knife.attacksPerSecond = 20;
    });
    fake::disable();
    fake::ticks();
    fake::enable();
    fake::ticks(10);
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& dan = game.attacker("Dan");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.begin();
    int number = 0;
    for (auto* player : {&ann, &bob, &dan, &dee}) player->pos = place(number++);

    stab(bob, cid, 16);
    stab(dan, cid, 15);
    shootDown(ann, cid);
    CHECK_EQ(MatchStats::get("Ann").kills, 1);
    CHECK_EQ(MatchStats::get("Bob").assists, 1);
    CHECK_EQ(MatchStats::get("Dan").assists, 0);
    // All they had, but not more than that.
    CHECK(std::abs(MatchStats::get("Ann").damage - 9) < 0.1);

    fake::ticks(12 * SECOND);
    stab(bob, cid, 15); // 31 in both lives
    stab(ann, cid, 16);
    shootDown(ann, cid);
    CHECK_EQ(MatchStats::get("Ann").kills, 2);
    CHECK_EQ(MatchStats::get("Ann").assists, 0);
    CHECK_EQ(MatchStats::get("Bob").assists, 1);
    CHECK_EQ(MatchStats::get("Bob").kills, 0);

    fake::ticks(12 * SECOND);
    cid.pos = place(10);
    explodeAt(throwGrenade(dee, FRAG), cid.pos);
    CHECK(cid.health < 40 - 16);
    shootDown(ann, cid);
    CHECK_EQ(MatchStats::get("Ann").kills, 3);
    CHECK_EQ(MatchStats::get("Dee").assists, 0);
    CHECK_EQ(MatchStats::get("Dee").damage, 0.0);

    // a life that ends without a death
    fake::ticks(12 * SECOND);
    stab(bob, cid, 30);
    TeamSelection::apply(cid.player(), TeamEnum::Spectator, true);
    fake::ticks(1 * SECOND);
    TeamSelection::apply(cid.player(), TeamEnum::Defender, true);
    fake::ticks(12 * SECOND);
    CHECK(fights(cid));
    shootDown(ann, cid);
    CHECK_EQ(MatchStats::get("Ann").kills, 4);
    CHECK_EQ(MatchStats::get("Bob").assists, 1);
}

TEST("killing teammates or oneself is a death and nothing else") {
    Deathmatch game;
    auto&      ann = game.attacker("Ann");
    auto&      cid = game.defender("Cid");
    auto&      dee = game.defender("Dee");
    game.begin();
    ann.pos = place(0);
    auto explodeAmong = [&](std::initializer_list<fake::Actor*> players) {
        for (auto* player : players) player->pos = place(1);
        auto& frag = throwGrenade(cid, FRAG);
        for (auto* player : players) player->health = 3;
        explodeAt(frag, place(1));
        for (auto* player : players) CHECK(!fights(*player));
    };
    explodeAmong({&cid, &dee});
    CHECK_EQ(score("attacker"), 0);
    CHECK_EQ(score("defender"), 0);
    CHECK_EQ(MatchStats::get("Cid").kills, 0);
    CHECK_EQ(MatchStats::get("Cid").damage, 0.0);
    CHECK_EQ(MatchStats::get("Cid").deaths, 1);
    CHECK_EQ(MatchStats::get("Dee").deaths, 1);
    CHECK(!fake::heard(cid, "xblockfire.kill"));

    fake::ticks(12 * SECOND);
    explodeAmong({&cid, &dee, &ann});
    CHECK_EQ(score("attacker"), 0);
    CHECK_EQ(score("defender"), 1);
    CHECK_EQ(MatchStats::get("Cid").kills, 1);
    CHECK_EQ(MatchStats::get("Cid").damage, 3.0);
    CHECK_EQ(MatchStats::get("Cid").deaths, 2);
    CHECK(fake::heard(cid, "xblockfire.kill"));
}

TEST("a grenade kills for whoever threw it, or for nobody") {
    // How far the grenade gets before Bob, who threw it, is gone.
    enum class Leaves { Never, BeforeItAppears, BeforeItKills, ToWatch };
    for (auto leaves : {Leaves::Never, Leaves::BeforeItAppears, Leaves::BeforeItKills, Leaves::ToWatch}) {
        for (std::string type : {FRAG, FIRE}) {
            Deathmatch game;
            auto&      ann = game.attacker("Ann");
            auto&      bob = game.attacker("Bob");
            auto&      cid = game.defender("Cid");
            game.begin();
            // Ann is nearer to the place where the grenade appears.
            bob.pos = place(0);
            ann.pos = math::add(bob.pos, Vec3{0, 0, 1.5f});
            cid.pos = place(1);
            letGo(bob, type);
            Vec3 at = math::add(headLocation(bob), Vec3{0, 0, 1.4f});
            if (leaves == Leaves::BeforeItAppears) fake::leave(bob);
            auto& grenade = appear(type, at);
            if (leaves == Leaves::BeforeItKills) fake::leave(bob);
            if (leaves == Leaves::ToWatch) TeamSelection::apply(bob.player(), TeamEnum::Spectator, true);
            cid.health = 7;
            if (type == FRAG) explodeAt(grenade, cid.pos);
            else burnAt(grenade, cid.pos);
            fake::ticks(1 * SECOND);

            bool counts = leaves == Leaves::Never;
            CHECK(!fights(cid));
            CHECK_EQ(MatchStats::get("Cid").deaths, 1);
            CHECK_EQ(MatchStats::get("Bob").kills, counts ? 1 : 0);
            CHECK_EQ(MatchStats::get("Ann").kills, 0);
            CHECK_EQ(MatchStats::get("Ann").damage, 0.0);
            CHECK_EQ(score("attacker"), counts ? 1 : 0);
            CHECK_EQ(fake::heard(bob, "xblockfire.kill"), counts);
            CHECK(!fake::heard(ann, "xblockfire.kill"));
            CHECK_EQ(phase(), "deathmatch.action");
        }
    }
}
