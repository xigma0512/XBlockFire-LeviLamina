// Whole matches, from game::init() to game::shutdown(), with the real code of game/.

#include "GameTest.h"

#include "xbf/game/core/phase/BlankPhaseHandler.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeammateView.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/settings/Ids.h"

#include "xbf/api/Events.h"
#include "xbf/api/Math.h"

#include <algorithm>
#include <stdexcept>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

fake::Actor& carrierOfC4(fake::Actor& a, fake::Actor& b) { return fake::countItems(a, ItemIds::C4) > 0 ? a : b; }

} // namespace

TEST("bomb plant: a round is won by shooting everybody") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    auto& dee = game.defender("Dee");
    CHECK(runUntil("bombplant.idle", 20));
    game.start();
    CHECK(runUntil("bombplant.buying", 20));
    CHECK_EQ(fake::countItems(ann, ItemIds::C4) + fake::countItems(bob, ItemIds::C4), 1);
    CHECK_EQ(fake::countItems(cid, ItemIds::Defuser), 1);
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    shootDown(ann, cid);
    CHECK(!MemberManager::isFighting(cid));
    fake::ticks(2 * SECOND); // the place of the own death first
    CHECK(TeammateView::watchedBy(cid) == &dee.player());
    CHECK_EQ(phase(), "bombplant.action");
    CHECK_EQ(fake::ofType("xblockfire:dropped_gun").size(), 1u);
    shootDown(ann, dee);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK_EQ(score("attacker"), 1);
    CHECK_EQ(score("defender"), 0);
    CHECK_EQ(MatchStats::get("Ann").kills, 2);
    CHECK_EQ(MatchStats::get("Ann").headshots, 2);
    CHECK_EQ(MatchStats::get("Cid").deaths, 1);

    CHECK(runUntil("bombplant.buying", 10 * SECOND));
    CHECK(MemberManager::isFighting(cid));
    CHECK_EQ(fake::ofType("xblockfire:dropped_gun").size(), 0u);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("a shot goes where the player looks now, not where the last tick saw them look") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    cid.pos      = math::add(ann.pos, Vec3{0, 0, 2});
    ann.sneaking = true;
    fake::select(ann, 1);
    fake::aimAt(ann, math::add(ann.pos, Vec3{5, 1.5f, 0}));
    fake::ticks(1 * SECOND);
    fake::aimAt(ann, math::add(cid.pos, Vec3{0, 1.55f, 0}));
    fake::click(ann);
    fake::ticks(5);
    CHECK(cid.health < 40);
}

TEST("bomb plant: planting and defusing by holding the item") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    auto& cid = game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));

    auto& planter = carrierOfC4(ann, bob);
    fake::select(planter, 3);
    fake::ticks(1 * SECOND);
    fake::use(planter);
    fake::ticks(10 * SECOND);
    CHECK_EQ(phase(), "bombplant.action"); // not a bomb site
    fake::release(planter);

    fake::world().blocks[{(int)std::floor(planter.pos.x), 80, (int)std::floor(planter.pos.z)}] = "minecraft:redstone_block";
    fake::use(planter);
    fake::ticks(5);
    CHECK_EQ(planter.permissions["lateral_movement"], false);
    fake::release(planter); // too early
    fake::ticks(10 * SECOND);
    CHECK_EQ(phase(), "bombplant.action");
    CHECK_EQ(planter.permissions["lateral_movement"], true);

    fake::use(planter);
    CHECK(runUntil("bombplant.c4planted", 10 * SECOND));
    fake::release(planter);
    CHECK_EQ(fake::countItems(planter, ItemIds::C4), 0);
    CHECK_EQ(fake::ofType(EntityIds::PlantedC4).size(), 1u);
    CHECK_EQ(MatchStats::get(planter.name).plants, 1);

    cid.pos = planter.pos;
    fake::select(cid, *findItem(cid, ItemIds::Defuser));
    fake::use(cid);
    CHECK(runUntil("bombplant.roundend", 10 * SECOND));
    CHECK_EQ(score("defender"), 1);
    CHECK_EQ(MatchStats::get("Cid").defuses, 1);
    CHECK_EQ(fake::ofType(EntityIds::PlantedC4).size(), 0u);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("bomb plant: a whole match by time, with the change of sides") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.start();
    for (int round = 1; round <= 6; ++round) {
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(MemberManager::getPlayerTeam(ann) == (round <= 4 ? TeamEnum::Attacker : TeamEnum::Defender));
        CHECK(runUntil("bombplant.roundend", 125 * SECOND));
    }
    // Time is always won by the defenders: 0:4, then 4:0 for the new attackers, then two rounds for the new defenders.
    CHECK_EQ(score("attacker"), 4);
    CHECK_EQ(score("defender"), 2);
    CHECK(MemberManager::getPlayerTeam(cid) == TeamEnum::Attacker);

    for (int round = 7; round <= 8; ++round) {
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(runUntil("bombplant.roundend", 125 * SECOND));
    }
    CHECK_EQ(score("attacker") + score("defender"), 8); // 4:4
    // The defenders change every round now, so nobody gets two points ahead: the tenth point decides.
    for (int round = 9; round <= 19; ++round) {
        CHECK(runUntil("bombplant.action", 30 * SECOND));
        CHECK(runUntil(round < 19 ? "bombplant.roundend" : "bombplant.gameover", 130 * SECOND));
    }
    CHECK_EQ(score("defender"), 10);
    CHECK_EQ(score("attacker"), 9);
    // Make sure that both are on the other side now.
    MemberManager::setPlayerTeam(ann, TeamEnum::Defender);
    MemberManager::setPlayerTeam(cid, TeamEnum::Attacker);
    CHECK(runUntil("bombplant.idle", 15 * SECOND));
    CHECK(MemberManager::getPlayerTeam(ann) == TeamEnum::Attacker); // the chosen teams again
    CHECK(MemberManager::getPlayerTeam(cid) == TeamEnum::Defender);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("deathmatch: a kill counts and the dead come back") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    shootDown(ann, cid);
    CHECK(!MemberManager::isFighting(cid));
    CHECK_EQ(MatchStats::get("Ann").kills, 1);
    CHECK_EQ(fake::ofType("xblockfire:dropped_gun").size(), 0u);
    fake::ticks(6 * SECOND);
    CHECK(MemberManager::isFighting(cid));
    CHECK(cid.mode == xbf::GameMode::Adventure);
    CHECK_EQ(cid.health, 40.0f);
    CHECK_EQ(fake::logged("E "), 0);
}

TEST("both modes: restart, stop, and disabling the plugin during a match") {
    for (auto [mode, name] : {std::pair{GameModeEnum::BombPlant, "bombplant"}, std::pair{GameModeEnum::Deathmatch, "deathmatch"}}) {
        std::string prefix = name;
        Game        game;
        auto&       ann = game.attacker("Ann");
        auto&       cid = game.defender("Cid");
        BotManager::add(TeamEnum::Defender);
        game.setMode(mode);
        game.start();
        CHECK(runUntil(prefix + ".action", 30 * SECOND));
        shootDown(ann, cid);
        CHECK_EQ(MatchStats::get("Ann").kills, 1);

        game.stop(true);
        fake::ticks(10);
        CHECK(runUntil(prefix + ".action", 30 * SECOND));
        CHECK(MemberManager::isFighting(ann));
        CHECK(MemberManager::isFighting(cid));
        CHECK_EQ(MatchStats::get("Ann").kills, 0);
        CHECK_EQ(MatchStats::get("Ann").headshots, 0);
        CHECK_EQ(score("attacker") + score("defender"), 0);

        shootDown(ann, cid);
        fake::ticks(2 * SECOND);
        CHECK(TeammateView::watchedBy(cid)); // the bot
        game.stop(false);
        CHECK(runUntil(prefix + ".idle", 20));
        CHECK(!MemberManager::isFighting(ann));
        CHECK(cid.mode == xbf::GameMode::Adventure);
        CHECK_EQ(fake::countItems(ann, ItemIds::LobbyMenu), 1);
        CHECK_EQ(fake::countItems(ann, ItemIds::Knife), 0);
        for (auto* player : {&ann, &cid}) CHECK(std::ranges::all_of(player->armor, isEmpty)); // in the color of the team

        game.start();
        CHECK(runUntil(prefix + ".action", 30 * SECOND));
        fake::disable();
        fake::ticks(20);
        fake::enable();
        CHECK(runUntil("bombplant.idle", 20)); // the mode is not kept
        CHECK(!MemberManager::isFighting(ann));
        CHECK(!MemberManager::chosenTeam(ann)); // nothing is
        CHECK_EQ(MemberManager::getPlayers().size(), 2u); // the bot is gone
        CHECK_EQ(fake::countItems(ann, ItemIds::LobbyMenu), 1);
        CHECK_EQ(fake::countItems(ann, ItemIds::Knife), 0);
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("doors and chests are locked from the start of a match to its end") {
    Game  game;
    auto& ann = game.attacker("Ann");
    game.defender("Cid");
    auto isLocked = [&] {
        events::BlockUse use{ann};
        events::blockUse().emit(use);
        return use.cancel;
    };
    CHECK(!isLocked());
    game.start();
    CHECK_EQ(phase(), "bombplant.idle"); // the equipment is already handed out
    CHECK(isLocked());
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(isLocked());
    CHECK(runUntil("bombplant.roundend", 125 * SECOND));
    CHECK(isLocked());
    game.stop(false);
    CHECK(runUntil("bombplant.idle", 20));
    CHECK(!isLocked());
}

TEST("leaving during a match and coming back: the same team, from the next round") {
    Game  game;
    auto& ann = game.attacker("Ann");
    auto& bob = game.attacker("Bob");
    game.defender("Cid");
    game.start();
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    fake::leave(bob);
    fake::ticks(5);
    CHECK_EQ(phase(), "bombplant.action");
    auto& again = fake::join("Bob");
    fake::ticks(5);
    CHECK(MemberManager::getPlayerTeam(again) == TeamEnum::Attacker);
    CHECK(!MemberManager::isFighting(again));
    CHECK(runUntil("bombplant.roundend", 125 * SECOND));
    CHECK(runUntil("bombplant.action", 30 * SECOND));
    CHECK(MemberManager::isFighting(again));
    CHECK(MemberManager::isFighting(ann));
}

namespace {
// Counts what happens to it; throws in on_entry or on_exit when told to.
struct Faulty final : IPhaseHandler {
    struct Calls {
        int entered = 0, ran = 0, exited = 0;
    };
    Calls& calls;
    bool        entryThrows, exitThrows;
    char const* id;
    Faulty(Calls& calls, bool entryThrows, bool exitThrows, char const* id = "test.faulty")
    : calls(calls), entryThrows(entryThrows), exitThrows(exitThrows), id(id) {}

    [[nodiscard]] std::string_view phaseId() const override { return id; }
    [[nodiscard]] int              currentTick() const override { return -1; }
    void on_entry() override {
        ++calls.entered;
        PhaseManager::updatePhase(std::make_unique<BlankPhase>()); // ignored: still in the transition
        if (entryThrows) throw std::runtime_error("on_entry");
    }
    void on_running() override { ++calls.ran; }
    void on_exit() override {
        ++calls.exited;
        if (exitThrows) throw std::runtime_error("on_exit");
    }
};

// The loader catches what gets out of the tick; here the test does. The number of faults.
int ticksWithFaults(int count) {
    int faults = 0;
    while (count-- > 0) {
        try {
            fake::ticks();
        } catch (std::runtime_error const&) {
            ++faults;
        }
    }
    return faults;
}
} // namespace

TEST("a phase that throws when it begins does not stop the phases") {
    Faulty::Calls faulty, after;
    Game          game;
    PhaseManager::updatePhase(std::make_unique<Faulty>(faulty, true, false));
    CHECK_EQ(ticksWithFaults(5), 0); // one tick to the end of the old one, five more to the new one
    CHECK_EQ(faulty.entered, 0);
    CHECK_EQ(ticksWithFaults(1), 1);
    CHECK_EQ(faulty.entered, 1);
    CHECK(!PhaseManager::isPhaseTransitioning());
    CHECK_EQ(ticksWithFaults(3), 0);
    CHECK_EQ(faulty.ran, 3);

    PhaseManager::updatePhase(std::make_unique<Faulty>(after, false, false));
    CHECK_EQ(ticksWithFaults(6), 0);
    CHECK_EQ(faulty.exited, 1);
    CHECK_EQ(after.entered, 1);
    CHECK_EQ(ticksWithFaults(2), 0);
    CHECK_EQ(after.ran, 2);
}

TEST("a phase that throws when it ends does not stop the phases") {
    Faulty::Calls faulty, after, last;
    Game          game;
    PhaseManager::updatePhase(std::make_unique<Faulty>(faulty, false, true));
    CHECK_EQ(ticksWithFaults(6), 0);
    CHECK_EQ(ticksWithFaults(2), 0);
    CHECK_EQ(faulty.ran, 2);

    PhaseManager::updatePhase(std::make_unique<Faulty>(after, false, false));
    CHECK_EQ(ticksWithFaults(1), 1);
    CHECK_EQ(faulty.exited, 1);
    CHECK(PhaseManager::isPhaseTransitioning());
    CHECK_EQ(ticksWithFaults(4), 0);
    CHECK_EQ(after.entered, 0);
    CHECK_EQ(ticksWithFaults(1), 0);
    CHECK_EQ(after.entered, 1);
    CHECK(!PhaseManager::isPhaseTransitioning());
    CHECK_EQ(faulty.ran, 2); // not while or after it ends
    CHECK_EQ(ticksWithFaults(2), 0);
    CHECK_EQ(after.ran, 2);

    PhaseManager::updatePhase(std::make_unique<Faulty>(last, false, false));
    CHECK_EQ(ticksWithFaults(6), 0);
    CHECK_EQ(last.entered, 1);
}

TEST("who is told about the return to the lobby is told also when the old phase throws") {
    Faulty::Calls faulty, idle;
    Game          game;
    int           told = 0;
    auto          sub  = gameEvents::returningToLobby().subscribe([&](RoomId) { ++told; });
    PhaseManager::updatePhase(std::make_unique<Faulty>(faulty, false, true));
    CHECK_EQ(ticksWithFaults(6), 0);
    PhaseManager::updatePhase(std::make_unique<Faulty>(idle, false, false, "test.idle"));
    CHECK_EQ(ticksWithFaults(1), 1);
    CHECK_EQ(ticksWithFaults(5), 0);
    CHECK_EQ(told, 1);
    CHECK_EQ(idle.entered, 1);
    gameEvents::returningToLobby().unsubscribe(sub);
}
