// Who sees whom through the walls, and what spectators see above the heads. How it is drawn and sent is not tested here.

#include "GameTest.h"

#include "xbf/api/Events.h"
#include "xbf/game/core/c4/C4Manager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/xray/TeamXray.h"

using namespace xbf;
using namespace xbf::game;
using namespace check;
using fake::xrayExtras;
using fake::xrayMark;

namespace {
constexpr int NOTHING = 0, ALLY = 1, ATTACKER = 3, DEFENDER = 5; // gen_rp.py: XRAY_COLORS
}

TEST("x-ray: the marks of every pair of teams") {
    using enum xray::Team;
    using xray::markFor;
    for (bool visible : {false, true}) {
        CHECK_EQ(markFor(Attacker, Attacker, visible), ALLY + visible);
        CHECK_EQ(markFor(Defender, Defender, visible), ALLY + visible);
        CHECK_EQ(markFor(Spectator, Attacker, visible), ATTACKER + visible);
        CHECK_EQ(markFor(Spectator, Defender, visible), DEFENDER + visible);
        CHECK_EQ(markFor(Attacker, Defender, visible), NOTHING);
        CHECK_EQ(markFor(Defender, Attacker, visible), NOTHING);
        for (auto team : {None, Attacker, Defender, Spectator}) {
            CHECK_EQ(markFor(team, Spectator, visible), NOTHING);
            CHECK_EQ(markFor(team, None, visible), NOTHING);
            CHECK_EQ(markFor(None, team, visible), NOTHING);
        }
    }
}

TEST("x-ray: spectators see both teams, the dead only their own") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dan = game.defender("Dan");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    fake::ticks(5);
    CHECK_EQ(xrayMark(eve, ann), NOTHING); // the lobby
    game.start();
    CHECK(runUntil("bombplant.action", 15 * SECOND));

    CHECK_EQ(xrayMark(eve, ann), ATTACKER);
    CHECK_EQ(xrayMark(eve, cid), DEFENDER);
    CHECK_EQ(xrayMark(ann, eve), NOTHING);
    CHECK_EQ(xrayMark(ann, bob), ALLY);
    CHECK_EQ(xrayMark(ann, cid), NOTHING);
    CHECK_EQ(xrayMark(cid, ann), NOTHING);

    shootDown(ann, cid);
    CHECK(!MemberManager::isFighting(cid));
    CHECK(cid.mode == xbf::GameMode::Spectator);
    CHECK_EQ(xrayMark(cid, ann), NOTHING);
    CHECK_EQ(xrayMark(cid, dan), ALLY);
    CHECK_EQ(xrayMark(eve, cid), NOTHING);

    // An admin takes the dead player out of the team, and puts the player back into it.
    TeamSelection::apply(cid, TeamEnum::Spectator, true);
    CHECK_EQ(xrayMark(cid, ann), ATTACKER);
    CHECK_EQ(xrayMark(cid, dan), DEFENDER);
    TeamSelection::apply(cid, TeamEnum::Defender, true);
    CHECK_EQ(xrayMark(cid, ann), NOTHING);

    // Whoever joins a team stops seeing the other one at once, not with the next round.
    TeamSelection::apply(eve, TeamEnum::Attacker, false);
    CHECK(!MemberManager::isFighting(eve));
    CHECK_EQ(xrayMark(eve, ann), ALLY);
    CHECK_EQ(xrayMark(eve, dan), NOTHING);

    game.stop(false);
    fake::ticks(20);
    CHECK_EQ(xrayMark(eve, ann), NOTHING);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("x-ray: a reconnecting player never counts as a spectator") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 15 * SECOND));
    fake::leave(bob);
    fake::ticks(5);

    // Still connecting: known to the server, but not in the room yet. Asking for the team registers the player.
    auto& again = beginToJoin("Bob");
    CHECK(MemberManager::getPlayerTeam(again) == TeamEnum::Spectator);
    CHECK_EQ(xrayMark(again, ann), NOTHING);
    CHECK_EQ(xrayMark(again, cid), NOTHING);
    events::playerJoin().emit(again);
    CHECK_EQ(xrayMark(again, ann), ALLY);
    CHECK_EQ(xrayMark(again, cid), NOTHING);

    auto& late = fake::join("Fay"); // was not in this match
    CHECK_EQ(xrayMark(late, ann), ATTACKER);
    CHECK_EQ(xrayMark(late, cid), DEFENDER);
}

TEST("x-ray: attackers and spectators see the C4") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    game.start();
    CHECK(runUntil("bombplant.action", 15 * SECOND));
    CHECK_EQ(xrayExtras(eve), 0u);
    C4Manager::dropFrom(ann);
    fake::ticks(2);
    CHECK_EQ(xrayExtras(ann), 1u);
    CHECK_EQ(xrayExtras(eve), 1u);
    CHECK_EQ(xrayExtras(cid), 0u);
}

TEST("above the heads: spectators see the health of everybody alive, and who has the C4") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    auto& dan = game.defender("Dan");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    fake::ticks(30);
    CHECK(eve.overhead.empty()); // the lobby
    game.start();
    CHECK(runUntil("bombplant.action", 15 * SECOND));
    fake::ticks(5);

    auto bar   = [](char const* color, int filled) { return color + std::string(filled, '|') + "§8" + std::string(20 - filled, '|'); };
    auto above = [&](fake::Actor& target) { return eve.overhead[target.id]; };
    auto c4    = std::string("§f\xEE\x88\x80 ");
    CHECK_EQ(above(ann), c4 + bar("§a", 20));
    CHECK_EQ(above(cid), bar("§a", 20));

    cid.health = 20;
    fake::ticks(2);
    CHECK_EQ(above(cid), bar("§e", 10));
    cid.health = 0.5f; // alive: never an empty bar
    fake::ticks(2);
    CHECK_EQ(above(cid), bar("§c", 1));

    C4Manager::dropFrom(ann);
    fake::ticks(2);
    CHECK_EQ(above(ann), bar("§a", 20));

    shootDown(ann, cid);
    fake::ticks(2);
    CHECK(!MemberManager::isFighting(cid));
    CHECK(!eve.overhead.contains(cid.id));
    CHECK(eve.overhead.contains(dan.id));
    for (auto* player : {&ann, &cid, &dan}) CHECK(player->overhead.empty()); // nor the dead

    // In a team now: nothing stays.
    TeamSelection::apply(eve, TeamEnum::Attacker, false);
    fake::ticks(2);
    CHECK(eve.overhead.empty());
    TeamSelection::apply(cid, TeamEnum::Spectator, true);
    fake::ticks(2);
    CHECK_EQ(cid.overhead.size(), 2u);

    game.stop(false);
    fake::ticks(20);
    CHECK(cid.overhead.empty());
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("above the heads: nothing stays when the plugin is disabled") {
    Game  game;
    game.attacker("Ann");
    game.defender("Cid");
    auto& eve = fake::join("Eve");
    MemberManager::chooseTeam(eve, TeamEnum::Spectator);
    game.start();
    CHECK(runUntil("bombplant.action", 15 * SECOND));
    fake::ticks(5);
    CHECK_EQ(eve.overhead.size(), 2u);
    fake::disable();
    CHECK(eve.overhead.empty());
}
