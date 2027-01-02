// Several rooms: opening and closing them, moving between them, and that each runs on its own.

#include "GameTest.h"

#include "xbf/game/command/handlers/Bots.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/Lang.h"

#include <algorithm>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

Room& room(int number) { return Rooms::get(number - 1); }

std::string phaseOf(int number) { return std::string(room(number).phases().getPhase().phaseId()); }

int numberOf(fake::Actor& player) { return MemberManager::roomOf(player.player()) + 1; }

void moveTo(fake::Actor& player, int number) { CHECK(RoomCommand::joinRoom({&player.player()}, number).success); }

void openRoom(std::string const& mode = "BombPlant", int map = 0) {
    CHECK(RoomCommand::addRoom(mode, map).success);
    fake::ticks(10);
}

void start(int number) {
    CHECK(RoomCommand::forcestart(room(number)).success);
    fake::ticks(10);
}

bool runRoomUntil(int number, std::string const& id, int ticks) {
    for (; ticks > 0 && phaseOf(number) != id; --ticks) fake::ticks();
    if (phaseOf(number) != id) std::cout << "    room " << number << " is still in " << phaseOf(number) << "\n";
    return phaseOf(number) == id;
}

bool read(fake::Actor& player, std::string const& text) {
    return std::ranges::any_of(player.messages, [&](std::string const& message) { return message.contains(text); });
}

// Two rooms with a player of each team in each.
struct TwoRooms : Game {
    fake::Actor& ann = attacker("Ann");
    fake::Actor& cid = defender("Cid");
    fake::Actor& bob = attacker("Bob");
    fake::Actor& dee = defender("Dee");

    TwoRooms() {
        openRoom();
        moveTo(bob, 2);
        moveTo(dee, 2);
    }
};

} // namespace

TEST("rooms: up to five, the first one stays") {
    Game game;
    for (int i = 2; i <= 5; ++i) openRoom("BombPlant", 2); // also the same map more than once
    CHECK_EQ(Rooms::all().size(), 5u);
    CHECK(!RoomCommand::addRoom("BombPlant", 0).success);
    CHECK(!RoomCommand::removeRoom(1).success);
    CHECK(!RoomCommand::removeRoom(6).success);

    CHECK(RoomCommand::removeRoom(3).success);
    CHECK_EQ(Rooms::all().size(), 4u);
    CHECK(!RoomCommand::removeRoom(3).success);
    openRoom("Deathmatch", 4); // the lowest free number again
    CHECK(Rooms::find(2) != nullptr);
    CHECK(room(3).gameMode() == GameModeEnum::Deathmatch);
    CHECK_EQ(room(3).gameMapId(), 4);
}

TEST("rooms: who comes is in the first one, and may be moved") {
    TwoRooms game;
    CHECK_EQ(numberOf(game.ann), 1);
    CHECK_EQ(numberOf(game.bob), 2);
    CHECK_EQ(room(1).players().size(), 2u);
    CHECK_EQ(room(2).players().size(), 2u);
    CHECK(MemberManager::getPlayerTeam(game.bob) == TeamEnum::Attacker); // the choice comes along

    game.ann.messages.clear();
    game.bob.messages.clear();
    auto& eve = fake::join("Eve");
    CHECK_EQ(numberOf(eve), 1);
    CHECK(read(game.ann, L::translate("member.join", "Eve")));
    CHECK(!read(game.bob, L::translate("member.join", "Eve")));
    CHECK(!RoomCommand::joinRoom({&eve.player()}, 3).success);
}

TEST("rooms: each has its own match") {
    TwoRooms game;
    start(2);
    CHECK(runRoomUntil(2, "bombplant.buying", 100));
    CHECK(phaseOf(1).ends_with(".idle"));

    start(1);
    CHECK(runRoomUntil(1, "bombplant.buying", 100));
    CHECK(RoomCommand::forcestop(room(2)).success);
    CHECK(runRoomUntil(2, "bombplant.idle", 100));
    CHECK(room(1).phases().matchRunning());
}

TEST("rooms: removing one ends its match and brings its players to the first") {
    TwoRooms game;
    start(1);
    start(2);
    CHECK(runRoomUntil(2, "bombplant.action", 30 * SECOND));
    CHECK(RoomCommand::removeRoom(2).success);
    fake::ticks(10);

    CHECK_EQ(numberOf(game.bob), 1);
    CHECK_EQ(numberOf(game.dee), 1);
    CHECK_EQ(room(1).players().size(), 4u);
    CHECK(room(1).phases().matchRunning());
    CHECK(!MemberManager::isFighting(game.bob)); // watches until the next round
    CHECK_EQ(fake::countItems(game.bob, ItemIds::C4), 0);

    fake::ticks(5 * SECOND);
    openRoom(); // the number is used again, from the start
    CHECK(phaseOf(2).ends_with(".idle"));
    moveTo(game.bob, 2);
    moveTo(game.dee, 2);
    start(2);
    CHECK(runRoomUntil(2, "bombplant.action", 30 * SECOND));
}

TEST("rooms: removed while its phase changes") {
    TwoRooms game;
    CHECK(RoomCommand::forcestart(room(2)).success);
    fake::ticks(2); // between two phases
    CHECK(room(2).phases().isPhaseTransitioning());
    CHECK(RoomCommand::removeRoom(2).success);
    openRoom();
    CHECK(phaseOf(2).ends_with(".idle"));
    fake::ticks(2 * SECOND);
    CHECK(phaseOf(2).ends_with(".idle"));
    CHECK_EQ(room(2).players().size(), 0u);
}

TEST("rooms: out of a running match and back into the same team") {
    TwoRooms game;
    start(1);
    CHECK(runRoomUntil(1, "bombplant.action", 30 * SECOND));
    moveTo(game.cid, 2);
    CHECK_EQ(numberOf(game.cid), 2);
    CHECK(TeamSelection::apply(game.cid, TeamEnum::Attacker, false) == TeamSelection::TeamChange::Now); // room 2 is in the lobby

    moveTo(game.cid, 1);
    CHECK(MemberManager::getPlayerTeam(game.cid) == TeamEnum::Defender);
    CHECK(!MemberManager::isFighting(game.cid));
}

TEST("rooms: a death does not follow into another room") {
    TwoRooms game;
    RoomCommand::settingGamemode(room(1), "Deathmatch");
    fake::ticks(10);
    start(1);
    CHECK(runRoomUntil(1, "deathmatch.action", 30 * SECOND));
    fake::hurt(game.cid, nullptr, 1000);
    fake::ticks(5);
    moveTo(game.cid, 2);
    Vec3 lobby = game.cid.pos;
    fake::ticks(10 * SECOND);
    CHECK_EQ(numberOf(game.cid), 2);
    CHECK_EQ(math::distance(game.cid.pos, lobby), 0.0); // no respawn of the match that was left
}

TEST("rooms: bots are added to a room and cleared from it") {
    Game game;
    openRoom();
    CHECK(BotCommand::addBots(room(2), TeamEnum::Attacker, 2, std::nullopt).success);
    CHECK(BotCommand::addBots(room(1), TeamEnum::Defender, 1, std::nullopt).success);
    CHECK_EQ(room(2).players().size(), 2u);
    CHECK_EQ(room(1).players().size(), 1u);
    CHECK(MemberManager::getPlayerTeam(*room(2).players().front()) == TeamEnum::Attacker);
    CHECK(BotCommand::clearBots(&room(2)).success);
    fake::ticks(5);
    CHECK_EQ(BotManager::list().size(), 1u);
    CHECK(BotCommand::clearBots(nullptr).success);
    fake::ticks(5);
    CHECK_EQ(BotManager::list().size(), 0u);
}

TEST("rooms: a round of one leaves the C4 of another on the ground") {
    TwoRooms game;
    auto& eve = fake::join("Eve"); // keeps the round of room 2 going when the carrier leaves
    TeamSelection::apply(eve, TeamEnum::Attacker, false);
    moveTo(eve, 2);
    start(2);
    CHECK(runRoomUntil(2, "bombplant.action", 30 * SECOND));
    auto* carrier = &game.bob;
    if (fake::countItems(game.bob, ItemIds::C4) == 0) carrier = &eve;
    auto& mate = carrier == &eve ? game.bob : eve;
    mate.pos   = math::add(mate.pos, Vec3{-30, 0, 0});
    // The one who threw it is gone.
    carrier->pos = math::add(carrier->pos, Vec3{40, 0, 0});
    fake::select(*carrier, 3);
    fake::ticks(SECOND);
    fake::drop(*carrier);
    fake::ticks(2 * SECOND);
    CHECK_EQ(fake::ofType(EntityIds::DroppedC4).size(), 1u);
    fake::leave(*carrier);
    fake::ticks(SECOND);
    CHECK_EQ(fake::ofType(EntityIds::DroppedC4).size(), 1u);

    start(1); // sets up its own C4
    CHECK(runRoomUntil(1, "bombplant.action", 30 * SECOND));
    CHECK_EQ(phaseOf(2), std::string("bombplant.action"));
    CHECK_EQ(fake::ofType(EntityIds::DroppedC4).size(), 1u);
    CHECK(room(2).c4().entity() != nullptr);
}
