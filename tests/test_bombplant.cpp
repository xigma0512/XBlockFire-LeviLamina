// Bomb plant: who is in which team, when the sides change, and what ends a round or the match.

#include "GameTest.h"

#include "xbf/game/core/LoadoutManager.h"
#include "xbf/game/core/mode/bombplant/BombPlantShopRules.h"
#include "xbf/game/core/mode/bombplant/MatchRules.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/Lifetime.h"
#include "xbf/game/util/Property.h"
#include "xbf/game/world/MapRegister.h"

#include "xbf/api/Events.h"
#include "xbf/api/SimulatedPlayers.h"

#include <algorithm>
#include <functional>
#include <set>

using namespace xbf;
using namespace xbf::game;
using namespace check;
using enum TeamEnum;

namespace {

constexpr char const* SMOKE = "xblockfire:smoke_grenade";

// What the players are told about the match.
struct Announcements {
    std::vector<RoundDecidedEvent> rounds;
    std::vector<std::string>       news;
    std::string                    phase; // the last one, without colors
    Subs                           subs;

    Announcements() {
        subs.add(gameEvents::roundDecided(), [this](RoundDecidedEvent const& ev) { rounds.push_back(ev); });
        subs.add(gameEvents::matchNotice(), [this](MatchNoticeEvent const& ev) {
            if (ev.kind == MatchNoticeEvent::Kind::News) return news.push_back(ev.text);
            phase = ev.text;
            for (size_t color; (color = phase.find("§")) != std::string::npos;) phase.erase(color, std::string("§").size() + 1);
        });
    }
    ~Announcements() { subs.clear(); }

    int count(std::string const& text) const {
        return (int)std::ranges::count_if(news, [&](auto const& line) { return line.contains(text); });
    }
    // The only round so far.
    bool decided(TeamEnum winner, RoundEndReason reason, bool matchOver = false) const {
        return rounds.size() == 1 && rounds[0].winner == winner && rounds[0].reason == reason && rounds[0].matchOver == matchOver;
    }
};

TeamEnum teamOf(fake::Actor& player) { return MemberManager::getPlayerTeam(player); }
int      sizeOf(TeamEnum team) { return (int)MemberManager::getPlayers({.team = team}).size(); }
int      ticksLeft() { return PhaseManager::getPhase().currentTick(); }

// As the command /xblockfire:select_team, and admin.select_team.
auto choose(fake::Actor& player, std::optional<TeamEnum> team) { return TeamSelection::apply(player, team, false); }
auto adminMoves(fake::Actor& player, TeamEnum team) { return TeamSelection::apply(player, team, true); }

bool wasTold(fake::Actor const& player, std::string const& text) {
    return std::ranges::any_of(player.messages, [&](auto const& message) { return message.contains(text); });
}

// Watches: nothing to fight with, no team armor, no shop.
bool watches(fake::Actor& player) {
    auto isGear = [](ItemStack const& item) { return !isEmpty(item) && typeOf(item) != ItemIds::LobbyMenu; };
    return !MemberManager::isFighting(player) && player.mode == xbf::GameMode::Spectator
        && std::ranges::none_of(player.inventory, isGear) && !isGear(player.cursor) && std::ranges::none_of(player.armor, isGear);
}

bool fights(fake::Actor& player, TeamEnum team) {
    return MemberManager::isFighting(player) && teamOf(player) == team && player.mode == xbf::GameMode::Adventure
        && fake::countItems(player, ItemIds::Knife) == 1 && fake::countItems(player, ItemIds::Defuser) == (team == Defender);
}

void kill(fake::Actor& player) { fake::hurt(player, nullptr, 1000); }

// The next round, up to the end that the other team is shot. The dead press "Respawn".
void playRound(TeamEnum winner) {
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    auto losers = MemberManager::getPlayers({.team = winner == Attacker ? Defender : Attacker, .is_alive = true});
    for (auto* loser : losers) kill(fake::of(*loser));
    CHECK(runUntil("bombplant.roundend", 20));
    for (auto* loser : losers) fake::respawn(fake::of(*loser));
}

void plant(fake::Actor& player) {
    fake::world().blocks[{(int)std::floor(player.pos.x), 80, (int)std::floor(player.pos.z)}] = "minecraft:redstone_block";
    fake::select(player, *findItem(player, ItemIds::C4));
    fake::ticks(1 * SECOND);
    fake::use(player);
    CHECK(runUntil("bombplant.c4planted", 10 * SECOND));
    fake::release(player);
}

} // namespace

// ---- teams ----

TEST("teams: everybody keeps the choice, the others make the teams even") {
    Game                      game;
    std::vector<fake::Actor*> undecided;
    for (auto name : {"Una", "Uma", "Ulf", "Udo", "Uwe"}) undecided.push_back(&fake::join(name));
    auto& ann = fake::join("Ann");
    auto& bob = fake::join("Bob");
    auto& cid = fake::join("Cid");
    auto& dee = fake::join("Dee");
    choose(ann, Attacker);
    choose(bob, Attacker);
    choose(cid, Attacker);
    choose(dee, Spectator);
    BotManager::add(Attacker);

    // At least twice, and until it was not the same one of the undecided who had to attack: they are drawn.
    std::set<fake::Actor*> drawn;
    for (int match = 1; match <= 2 || (drawn.size() < 2 && match <= 40); ++match) {
        game.start();
        CHECK(runUntil("bombplant.buying", 20));
        CHECK_EQ(sizeOf(Attacker), 5);
        CHECK_EQ(sizeOf(Defender), 4);
        CHECK(teamOf(ann) == Attacker && teamOf(bob) == Attacker && teamOf(cid) == Attacker);
        CHECK(teamOf(dee) == Spectator);
        for (auto* player : undecided) {
            CHECK(wasTold(*player, teamOf(*player) == Attacker ? "分配到 §6進攻方" : "分配到 §b防守方"));
            player->messages.clear();
            if (teamOf(*player) == Attacker) drawn.insert(player);
        }
        CHECK(!wasTold(ann, "分配到"));

        game.stop(false);
        CHECK(runUntil("bombplant.idle", 20));
        CHECK_EQ(sizeOf(Attacker), 4); // the bot too
        CHECK_EQ(sizeOf(Defender), 0);
    }
    CHECK(drawn.size() >= 2);
}

TEST("teams: what is decided while a player is still loading stays") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& old = game.attacker("Fay");
    auto& eve = beginToJoin("Eve");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    CHECK(teamOf(eve) == Defender);
    events::playerJoin().emit(eve);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(eve, Defender)); // from the first round on

    // Moved by an admin before she is back, although she has been an attacker.
    fake::leave(old);
    fake::ticks(5);
    auto& fay = beginToJoin("Fay");
    adminMoves(fay, Defender);
    events::playerJoin().emit(fay);
    CHECK(watches(fay));
    playRound(Defender);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(fay, Defender));
    CHECK(fights(ann, Attacker));
    CHECK(fights(cid, Defender));
}

TEST("teams: a reconnect does not change the side, the change of sides in the meantime does") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto* dee = &game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    fake::leave(*dee);
    fake::ticks(5);
    dee = &fake::join("Dee");
    CHECK(watches(*dee));
    CHECK(wasTold(*dee, "你已回到防守方，下一回合上場"));
    choose(*dee, Attacker); // to see where the others are
    CHECK(wasTold(*dee, "下一場比賽生效"));
    CHECK(teamOf(*dee) == Defender);
    playRound(Attacker);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(*dee, Defender));

    playRound(Attacker);
    playRound(Defender);
    CHECK(runUntil("bombplant.action", 30 * SECOND)); // the fourth
    fake::leave(bob);
    playRound(Attacker);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(ann, Defender));
    CHECK(fights(cid, Attacker));
    auto& again = fake::join("Bob");
    CHECK(watches(again));
    CHECK(teamOf(again) == Defender);
    playRound(Attacker);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(again, Defender));

    game.stop(false);
    CHECK(runUntil("bombplant.idle", 20));
    CHECK(teamOf(*dee) == Attacker); // the choice from above
    CHECK(teamOf(again) == Attacker);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("teams: who comes back in the last round before a change of sides is told the next side") {
    Game game;
    game.attacker("Ann");
    game.attacker("Bob");
    game.defender("Cid");
    auto* dee = &game.defender("Dee");
    game.start();
    auto comesBack = [&](std::string const& side) {
        fake::leave(*dee);
        fake::ticks(5);
        dee = &fake::join("Dee");
        CHECK(wasTold(*dee, "你已回到" + side + "，下一回合上場"));
    };
    for (int round = 1; round <= 8; ++round) { // 4:4, always won by the first team
        bool secondHalf = round > 4;
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(fights(*dee, secondHalf ? Attacker : Defender));
        bool switches = round == 4 || round == 8;
        bool attacks  = secondHalf != switches;
        comesBack(attacks ? "進攻方" : "防守方");
        playRound(Attacker);
        comesBack(attacks ? "進攻方" : "防守方"); // the round has ended, the sides are still the old ones
    }
    CHECK(runUntil("bombplant.action", 30 * SECOND)); // the overtime
    CHECK(fights(*dee, Defender));
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("teams: an admin moves the living with the next round, everybody else at once") {
    using enum TeamSelection::TeamChange;
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    auto& eve = game.defender("Eve");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    CHECK(adminMoves(cid, Attacker) == NextLife);
    CHECK(wasTold(cid, "管理員把你調到進攻方，下一回合生效"));
    CHECK(fights(cid, Defender));
    kill(dee);
    fake::ticks(10);
    fake::respawn(dee);
    CHECK(adminMoves(dee, Attacker) == Now);
    CHECK(teamOf(dee) == Attacker);
    CHECK(!MemberManager::isFighting(dee)); // but does not fight before the next round either
    CHECK(adminMoves(eve, Attacker) == NextLife);
    CHECK(adminMoves(eve, Defender) == Stays); // changed their mind

    // Out at once, and the C4 stays for the others.
    auto& carrier = fake::countItems(ann, ItemIds::C4) > 0 ? ann : bob;
    auto& other   = &carrier == &ann ? bob : ann;
    CHECK(adminMoves(carrier, Spectator) == Now);
    CHECK(watches(carrier));
    CHECK_EQ(fake::ofType(EntityIds::DroppedC4).size(), 1u);
    fake::ticks(5);
    CHECK_EQ(phase(), "bombplant.action");
    playRound(Attacker);

    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(cid, Attacker));
    CHECK(fights(dee, Attacker));
    CHECK(fights(eve, Defender));
    CHECK(watches(carrier));
    // Back into the match without the admin, from the next round on, also into the other team.
    CHECK(choose(carrier, Defender) == Now);
    CHECK(watches(carrier));
    playRound(Attacker);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(carrier, Defender));
    CHECK(fights(other, Attacker));
}

TEST("teams: an admin's move just before the change of sides names the team after it, for the living") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& eve = game.attacker("Eve");
    auto& fay = game.attacker("Fay");
    auto& cid = game.defender("Cid");
    game.start();
    for (int round = 1; round <= 3; ++round) playRound(Attacker);
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    adminMoves(bob, Defender);
    adminMoves(fay, Attacker);
    fake::leave(fay); // the move waits for her
    kill(eve);
    fake::ticks(10);
    fake::respawn(eve);
    adminMoves(eve, Defender); // now, and goes along with the defenders
    CHECK(fights(bob, Attacker));
    playRound(Attacker);

    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(ann, Defender));
    CHECK(fights(bob, Defender));
    CHECK(fights(eve, Attacker));
    CHECK(fights(cid, Attacker));
    CHECK(teamOf(fake::join("Fay")) == Attacker);
}

TEST("spectators never get weapons, and join the fight only with a new round") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dee = fake::join("Dee");
    choose(dee, Spectator);
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    auto& eve = fake::join("Eve");
    CHECK(wasTold(eve, "你正在觀戰"));
    for (int round = 1; round <= 5; ++round) { // the sides change too
        CHECK(watches(dee));
        CHECK(watches(eve));
        CHECK_EQ(fake::countItems(ann, ItemIds::C4) + fake::countItems(cid, ItemIds::C4), 1);
        playRound(round % 2 ? Attacker : Defender);
        CHECK(runUntil("bombplant.buying", 10 * SECOND));
        CHECK(watches(dee));
        CHECK(watches(eve));
        CHECK(runUntil("bombplant.action", 30 * SECOND));
    }

    // Has a team now, but does not save this round for it.
    CHECK(teamOf(ann) == Defender);
    choose(eve, Defender);
    CHECK(teamOf(eve) == Defender);
    CHECK(watches(eve));
    int before = score("attacker");
    playRound(Attacker);
    CHECK_EQ(score("attacker"), before + 1);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(eve, Defender));
    CHECK(watches(dee));
    CHECK_EQ(fake::logged("E "), 0);
}

// ---- rounds ----

TEST("the next round: full health, nothing hidden outside the hotbar, no assist for old damage") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    auto pistol       = ann.inventory[1];
    ann.inventory[20] = pistol;
    ann.cursor        = pistol;
    MatchStats::addDamage(bob, cid, 30); // as a hit does
    fake::hurt(cid, &(::Actor&)bob, 30);
    CHECK_EQ(cid.health, 10.0f);
    playRound(Defender);
    CHECK(MemberManager::isFighting(cid));

    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    CHECK_EQ(cid.health, 40.0f);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    ann.inventory[20] = pistol; // Ann was dead: now as a survivor
    ann.cursor        = pistol;
    fake::hurt(cid, &(::Actor&)ann, 1000);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK_EQ(MatchStats::get("Ann").kills, 1);
    CHECK_EQ(MatchStats::get("Bob").assists, 0);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(isEmpty(ann.inventory[20]));
    CHECK(isEmpty(ann.cursor));
    CHECK(!isEmpty(ann.inventory[1]));
}

TEST("the next round: who dies just before it has died in the old one, and plays") {
    for (int later : {0, 2, 5}) { // ticks after the old round is over; the new one begins 6 ticks after it
        Game  game;
        auto& ann = game.attacker("Ann");
        auto& cid = game.defender("Cid");
        game.start();
        playRound(Attacker);
        for (int i = 0; i < 10 * SECOND && !PhaseManager::isPhaseTransitioning(); ++i) fake::ticks();
        fake::ticks(later);
        CHECK_EQ(phase(), "bombplant.roundend");
        std::string atDeath;
        Subs        subs;
        subs.add(gameEvents::deathCounted(), [&](DeathCountedEvent const&) { atDeath += MemberManager::isFighting(cid) ? "new" : "old"; });
        kill(ann);
        CHECK(runUntil("bombplant.buying", 20));
        fake::respawn(ann); // the body comes back only now
        fake::ticks(1 * SECOND);
        CHECK_EQ(MatchStats::get("Ann").deaths, 1);
        CHECK_EQ(atDeath, "old");
        CHECK(fights(ann, Attacker));
        CHECK_EQ(ann.health, 40.0f);
        CHECK_EQ(fake::countItems(ann, ItemIds::C4), 1);
        CHECK(std::ranges::any_of(MapRegister::getMap(0).positions.spawns.Attacker, [&](auto const& spawn) {
            return math::distance(spawn.toVec3(), ann.pos) < 0.01;
        }));
        CHECK(fights(cid, Defender));
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(1 * SECOND);
        CHECK_EQ(phase(), "bombplant.action");
        CHECK_EQ(MatchStats::get("Ann").deaths, 1);
        subs.clear();
    }
}

TEST("the next round: a grenade let go in the last moment of a round does not appear in it") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    CHECK(!BombPlantShopRules::toggle(ann, *ShopCatalogLookup::getProduct("smoke_grenade"), false, BombPlantShopRules::pointLimit()));
    auto slot = findItem(ann, "xblockfire:smoke_grenade_item");
    CHECK(slot.has_value());
    playRound(Attacker);
    fake::select(ann, slot.value_or(4));
    fake::ticks(1 * SECOND);
    fake::use(ann);
    for (int i = 0; i < 10 * SECOND && !PhaseManager::isPhaseTransitioning(); ++i) fake::ticks();
    CHECK(PhaseManager::isPhaseTransitioning());
    fake::release(ann);
    for (int i = 0; i < 20 && phase() == "bombplant.roundend"; ++i) fake::ticks();
    CHECK_EQ(phase(), "bombplant.preroundstart");
    CHECK(spawnEntity(0, SMOKE, headLocation(ann)) != nullptr);
    fake::ticks(3);
    CHECK(fake::ofType(SMOKE).empty());

    CHECK(runUntil("bombplant.action", 30 * SECOND)); // but later ones do
    CHECK(spawnEntity(0, SMOKE, headLocation(ann)) != nullptr);
    fake::ticks(3);
    CHECK_EQ(fake::ofType(SMOKE).size(), 1u);
}

TEST("a gun in the hand of somebody who does not fight does not fire") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    auto shoots = [&](fake::Actor& player) {
        player.pos = math::add(cid.pos, Vec3{0, 0, -3});
        fake::select(player, 1);
        fake::ticks(1 * SECOND);
        cid.health = cid.maxHealth;
        fake::aimAt(player, math::add(cid.pos, Vec3{0, 1, 0}));
        fake::click(player);
        fake::ticks(5);
        player.pos = math::add(cid.pos, Vec3{20, 0, 0}); // out of the way of the next one
        return cid.health < cid.maxHealth;
    };
    CHECK(shoots(ann));
    CHECK(shoots(bob));
    auto pistol = ann.inventory[1];
    prop::setAlive(ann, false);
    CHECK(shoots(bob));
    CHECK(!shoots(ann));
    adminMoves(ann, Spectator);
    ann.inventory[1] = pistol;
    CHECK(!shoots(ann));
}

TEST("match: the sides and the points change after the fourth round, five rounds win") {
    Game          game;
    Announcements told;
    auto&         ann = game.attacker("Ann");
    auto&         cid = game.defender("Cid");
    auto&         eve = game.defender("Eve");
    auto&         dee = fake::join("Dee");
    choose(dee, Spectator);
    game.start();

    playRound(Attacker);
    playRound(Attacker);
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    auto const& rifle = *ShopCatalogLookup::getProduct("ak47");
    CHECK(!BombPlantShopRules::toggle(ann, rifle, false, BombPlantShopRules::pointLimit()));
    CHECK_EQ(fake::countItems(ann, "xblockfire:ak47"), 1);
    playRound(Attacker);
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK_EQ(fake::countItems(ann, "xblockfire:ak47"), 0); // only for the round
    CHECK(fights(ann, Attacker));
    playRound(Defender);
    fake::ticks(5 * SECOND);
    CHECK_EQ(score("attacker"), 3);
    CHECK_EQ(score("defender"), 1);
    CHECK(teamOf(ann) == Attacker); // not while the result is on the screen
    CHECK_EQ(told.count("攻守互換"), 0);

    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    CHECK_EQ(told.count("攻守互換"), 1);
    CHECK_EQ(score("attacker"), 1); // the points belong to the players
    CHECK_EQ(score("defender"), 3);
    CHECK(fights(ann, Defender));
    CHECK(fights(cid, Attacker)); // has survived with a defuser
    CHECK(fights(eve, Attacker));
    CHECK_EQ(fake::countItems(cid, ItemIds::C4) + fake::countItems(eve, ItemIds::C4), 1);
    CHECK_EQ(fake::countItems(ann, "xblockfire:ak47"), 0);

    playRound(Attacker);
    playRound(Defender);
    CHECK_EQ(score("defender"), 4);
    CHECK(runUntil("bombplant.action", 30 * SECOND)); // four are not enough
    CHECK_EQ(told.count("攻守互換"), 1);
    for (auto* player : {&ann, &cid, &dee}) player->sounds.clear();
    playRound(Defender);
    CHECK(runUntil("bombplant.gameover", 20));
    CHECK_EQ(score("attacker"), 2);
    CHECK_EQ(score("defender"), 5);
    CHECK(fake::heard(ann, "xblockfire.match_win"));
    CHECK(fake::heard(cid, "xblockfire.match_lose"));
    CHECK(fake::heard(dee, "xblockfire.match_win"));
    CHECK(!fake::heard(ann, "xblockfire.round_win"));
    CHECK(runUntil("bombplant.idle", 15 * SECOND));
    CHECK_EQ(told.rounds.size(), 7u);
}

// The seconds of the next buying phase.
int buyingSeconds() {
    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    return (ticksLeft() + SECOND - 1) / SECOND;
}

TEST("match: more time to buy in the first round of the match and of each half") {
    Game game;
    game.attacker("Ann");
    game.defender("Cid");
    game.start();
    for (int round = 1; round <= 6; ++round) {
        CHECK_EQ(buyingSeconds(), round == 1 || round == 5 ? 20 : 10);
        playRound(round % 2 ? Attacker : Defender);
    }
}

TEST("match: overtime from 4:4 on, the sides change every round, two points ahead or ten points win") {
    struct Case {
        std::string rounds; // who wins them: a = Ann, c = Cid
        int         ann, cid;
    };
    for (auto const& [rounds, annScore, cidScore] :
         {Case{"aa", 6, 4}, Case{"acacaa", 8, 6}, Case{"cacc", 5, 7}, Case{"acacacacaca", 10, 9}, Case{"cacacacacac", 9, 10}}) {
        Game          game;
        Announcements told;
        auto&         ann = game.attacker("Ann");
        auto&         cid = game.defender("Cid");
        game.start();
        for (int round = 1; round <= 8; ++round) playRound(Attacker); // both teams have won as attackers
        CHECK_EQ(score("attacker"), 4);
        CHECK_EQ(score("defender"), 4);
        CHECK(teamOf(ann) == Defender);
        CHECK_EQ(told.count("攻守互換"), 1);

        int played = 0;
        for (char winner : rounds) {
            CHECK_EQ(buyingSeconds(), played == 0 ? 20 : 10);
            CHECK_EQ(told.count("攻守互換"), 2 + played);
            fake::ticks();
            CHECK_EQ(told.phase, "加時賽 · 購買階段");
            CHECK_EQ(BombPlantShopRules::pointLimit(), 35);
            CHECK(runUntil("bombplant.action", 30 * SECOND));
            CHECK(fights(ann, played % 2 ? Defender : Attacker));
            CHECK(fights(cid, played % 2 ? Attacker : Defender));
            for (auto* player : {&ann, &cid}) { // both were given a rifle in the round before
                CHECK(isEmpty(player->inventory[0]));
                CHECK(!LoadoutManager::setPrimaryFree(*player, "ak47"));
            }
            playRound(teamOf(winner == 'a' ? ann : cid));
            ++played;
        }
        CHECK(runUntil("bombplant.gameover", 20));
        CHECK_EQ(score(teamOf(ann) == Attacker ? "attacker" : "defender"), annScore);
        CHECK_EQ(score(teamOf(cid) == Attacker ? "attacker" : "defender"), cidScore);
        CHECK(fake::heard(annScore > cidScore ? ann : cid, "xblockfire.match_win"));
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("match: in the overtime, an admin names the team of now, and who comes back is told the next side") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    setVariable("attacker_score", 4);
    setVariable("defender_score", 4);

    CHECK(adminMoves(ann, Attacker) == TeamSelection::TeamChange::Stays);
    CHECK(adminMoves(bob, Defender) == TeamSelection::TeamChange::NextLife);
    CHECK(wasTold(bob, "調到現在的防守方"));
    fake::leave(dee);
    fake::ticks(5);
    auto& again = fake::join("Dee");
    CHECK(wasTold(again, "你已回到進攻方，下一回合上場"));
    playRound(Attacker);

    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(fights(ann, Defender)); // with the same team as before, on the other side
    CHECK(fights(bob, Attacker)); // with Cid and Dee
    CHECK(fights(cid, Attacker));
    CHECK(fights(again, Attacker));
}

// What an admin sets in the lobby or during a match.
void setRules(std::function<void(MatchSettings::BombPlantRules&)> const& edit) {
    auto config = MatchSettings::get();
    edit(config.bombPlant);
    CHECK(MatchSettings::set(config).corrections.empty());
}

TEST("rules: other scores, times and points, and the sides change one round before a victory") {
    Game          game;
    Announcements told;
    auto&         ann = game.attacker("Ann");
    game.defender("Cid");
    setRules([](auto& rules) {
        rules = {.winningScore = 3, .overtime = true, .firstBuyingSeconds = 15, .buyingSeconds = 5, .roundSeconds = 45, .c4Seconds = 20, .pointLimits = {12, 24}};
    });
    game.start();
    // 2:2 after four rounds that the attackers win, then up to 4:2
    for (int round = 1; round <= 6; ++round) {
        bool first = round == 1 || round == 3 || round == 5;
        CHECK_EQ(buyingSeconds(), first ? 15 : 5);
        CHECK_EQ(BombPlantShopRules::pointLimit(), round == 1 || round == 3 ? 12 : 24);
        CHECK_EQ(told.count("攻守互換"), round <= 2 ? 0 : round <= 4 ? 1 : round - 3);
        fake::ticks();
        CHECK_EQ(told.phase, round >= 5 ? "加時賽 · 購買階段" : "購買階段");
        CHECK(runUntil("bombplant.action", 20 * SECOND));
        CHECK(std::abs(ticksLeft() - 45 * SECOND) <= 1);
        playRound(round <= 4 ? Attacker : teamOf(ann));
    }
    CHECK(runUntil("bombplant.gameover", 20));
    CHECK_EQ(score(teamOf(ann) == Attacker ? "attacker" : "defender"), 4);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("rules: to 13, the sides change after round 12, and the overtime ends two ahead or at 18") {
    Game game;
    setRules([](auto& rules) { rules.winningScore = 13; });
    MatchSettings::beginMatch();
    CHECK(!MatchRules::switchesSides(6, 5));
    CHECK(MatchRules::switchesSides(7, 5));
    CHECK(MatchRules::switchesSides(12, 0));
    CHECK(!MatchRules::switchesSides(8, 5));
    CHECK_EQ(MatchRules::roundOfHalf(6, 5), 12);
    CHECK_EQ(MatchRules::roundOfHalf(6, 6), 1);
    CHECK(!MatchRules::winner(12, 11));
    CHECK(MatchRules::winner(13, 11) == Attacker);
    CHECK(MatchRules::overtimeBegins(12, 12));
    CHECK(!MatchRules::winner(13, 12));
    CHECK(MatchRules::winner(14, 12) == Attacker);
    CHECK(!MatchRules::winner(16, 17));
    CHECK(MatchRules::winner(17, 18) == Defender);
}

TEST("rules: without an overtime, the round at 4:4 decides") {
    Game          game;
    Announcements told;
    game.attacker("Ann");
    game.defender("Cid");
    setRules([](auto& rules) { rules.overtime = false; });
    game.start();
    for (int round = 1; round <= 9; ++round) {
        buyingSeconds();
        fake::ticks();
        CHECK_EQ(told.phase, "購買階段");
        playRound(Attacker);
    }
    CHECK(runUntil("bombplant.gameover", 20));
    CHECK_EQ(score("attacker"), 5);
    CHECK_EQ(score("defender"), 4);
    CHECK_EQ(told.count("攻守互換"), 1);
}

TEST("rules: the time of the C4") {
    for (int seconds : {15, 50, 120}) {
        Game  game;
        auto& ann = game.attacker("Ann");
        game.defender("Cid");
        setRules([=](auto& rules) { rules.c4Seconds = seconds; });
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        plant(ann);
        CHECK(std::abs(ticksLeft() - seconds * SECOND) <= 1);
        ann.pos = Vec3{500, 86, 500};
        fake::ticks((seconds - 1) * SECOND);
        CHECK_EQ(phase(), "bombplant.c4planted");
        CHECK(runUntil("bombplant.roundend", 2 * SECOND));
        CHECK_EQ(score("attacker"), 1);
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("rules: a running match keeps its own, the next one and one that is started over have the new ones") {
    for (bool restart : {false, true}) {
        Game game;
        game.attacker("Ann");
        game.defender("Cid");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        setRules([](auto& rules) {
            rules = {.winningScore = 2, .overtime = false, .firstBuyingSeconds = 15, .buyingSeconds = 6,
                     .roundSeconds = 60, .c4Seconds = 20, .pointLimits = {50}};
        });
        CHECK(ticksLeft() > 100 * SECOND);
        for (int round = 1; round <= 2; ++round) {
            playRound(Attacker);
            CHECK_EQ(buyingSeconds(), 10);
            CHECK_EQ(BombPlantShopRules::pointLimit(), round == 1 ? 20 : 33);
        }
        CHECK_EQ(score("attacker"), 2); // would have won by the new ones

        game.stop(restart);
        if (!restart) {
            CHECK(runUntil("bombplant.idle", 20));
            game.start();
        }
        CHECK_EQ(buyingSeconds(), 15);
        CHECK_EQ(BombPlantShopRules::pointLimit(), 50);
        CHECK(runUntil("bombplant.action", 40 * SECOND));
        CHECK(std::abs(ticksLeft() - 60 * SECOND) <= 1);
        playRound(Attacker);
        playRound(Defender); // the same players
        CHECK(runUntil("bombplant.gameover", 20));
    }
}

TEST("round: time counts more than a team that has left, and that more than the dead") {
    // The last defender dies in the last tick, or one tick earlier.
    for (bool inTime : {false, true}) {
        Game          game;
        Announcements told;
        game.attacker("Ann");
        auto& cid = game.defender("Cid");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(ticksLeft() - (inTime ? 7 : 6));
        kill(cid);
        fake::ticks(5); // until the death counts
        CHECK(!MemberManager::isFighting(cid));
        CHECK_EQ(ticksLeft(), inTime ? 2 : 1);
        CHECK(told.rounds.empty());
        CHECK(runUntil("bombplant.roundend", 7));
        CHECK(inTime ? told.decided(Attacker, RoundEndReason::Eliminated) : told.decided(Defender, RoundEndReason::TimeUp));
        CHECK_EQ(score("attacker"), inTime ? 1 : 0);
        CHECK_EQ(score("defender"), inTime ? 0 : 1);
    }
    // The last defender leaves in the last tick: only this round is over. Back in time, the match goes on.
    {
        Game          game;
        Announcements told;
        auto&         ann = game.attacker("Ann");
        auto&         cid = game.defender("Cid");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(ticksLeft() - 1);
        fake::leave(cid);
        CHECK(runUntil("bombplant.roundend", 7));
        CHECK(told.decided(Defender, RoundEndReason::TimeUp));
        auto& again = fake::join("Cid");
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        fake::ticks(1 * SECOND);
        CHECK(fights(again, Defender));
        CHECK(fights(ann, Attacker));
    }
    // The last attacker is dead when the last defender leaves.
    {
        Game          game;
        Announcements told;
        auto&         ann = game.attacker("Ann");
        auto&         cid = game.defender("Cid");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        kill(ann);
        fake::ticks(5);
        CHECK(!MemberManager::isFighting(ann));
        fake::leave(cid);
        CHECK(runUntil("bombplant.gameover", 7));
        CHECK(told.decided(Attacker, RoundEndReason::TeamLeft, true));
    }
    // The last of both teams die at once: one point, for the attackers.
    {
        Game          game;
        Announcements told;
        auto&         ann = game.attacker("Ann");
        auto&         cid = game.defender("Cid");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        kill(ann);
        kill(cid);
        CHECK(runUntil("bombplant.roundend", 20));
        CHECK(told.decided(Attacker, RoundEndReason::Eliminated));
        CHECK_EQ(score("attacker"), 1);
        CHECK_EQ(score("defender"), 0);
    }
}

TEST("round: after planting, only the defenders who leave end the match, and not in the last tick") {
    struct Case {
        char const* leaves;
        bool        lastTick;
        char const* next;
    };
    for (auto [leaves, lastTick, next] : {Case{"Cid", false, "bombplant.gameover"}, Case{"Cid", true, "bombplant.roundend"},
                                          Case{"Ann", false, "bombplant.c4planted"}}) {
        Game          game;
        Announcements told;
        auto&         ann = game.attacker("Ann");
        auto&         cid = game.defender("Cid");
        game.start();
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        plant(ann);
        cid.pos = ann.pos;
        if (lastTick) {
            cid.pos.x += 100; // survives the explosion
            fake::ticks(ticksLeft() - 1);
            told.rounds.clear(); // told once at the explosion, and again when the phase ends
        }
        fake::leave(leaves == ann.name ? ann : cid);
        CHECK(runUntil(next, 7));
        if (leaves == cid.name) {
            CHECK(told.decided(Attacker, lastTick ? RoundEndReason::Exploded : RoundEndReason::TeamLeft, !lastTick));
            continue;
        }
        // Nobody left to defend against, but the C4 still has to be defused.
        fake::ticks(1 * SECOND);
        CHECK_EQ(phase(), "bombplant.c4planted");
        fake::select(cid, *findItem(cid, ItemIds::Defuser));
        fake::use(cid);
        CHECK(runUntil("bombplant.roundend", 10 * SECOND));
        CHECK(told.decided(Defender, RoundEndReason::Defused));
        CHECK_EQ(score("defender"), 1);
        CHECK(runUntil("bombplant.gameover", 25 * SECOND)); // nobody came back
    }
}
