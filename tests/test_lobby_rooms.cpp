// A server as players meet it: the small lobby, rooms and bots that come by themselves, countdowns, team choice, places
// that are kept, the vote for the next map, and the menus for all of it (match.json rooms, with its defaults).

#include "GameTest.h"
#include "fake/FakeForm.h"

#include "xbf/game/command/handlers/Bots.h"
#include "xbf/game/command/handlers/Rooms.h"
#include "xbf/game/core/MapVote.h"
#include "xbf/game/core/Matchmaking.h"
#include "xbf/game/core/players/BotManager.h"
#include "xbf/game/core/players/TeamSelection.h"
#include "xbf/game/player/LobbyInventory.h"
#include "xbf/game/settings/Ids.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace xbf;
using namespace xbf::game;
using namespace check;
using enum TeamEnum;

namespace {

struct Server {
    Server() {
        fake::reset();
        fake::setBaseConfig<MatchSettings::Config>("match.json", [](MatchSettings::Config&) {});
        fake::enable();
        BotBrain::setActive(false);
        fake::ticks(25);
    }
    ~Server() { fake::reset(); }
};

Room&    room(int number) { return Rooms::get(number - 1); }
RoomId   roomOf(fake::Actor& player) { return MemberManager::roomOf(player); }
TeamEnum teamOf(fake::Actor& player) { return MemberManager::getPlayerTeam(player); }

fake::Actor& joinRoom(std::string const& name, int number = 1) {
    auto& player = fake::join(name);
    RoomCommand::enterRoom(player, number, false);
    return player;
}

int countBots(Room& room) {
    auto players = room.players();
    return (int)std::ranges::count_if(players, [](Player* player) { return BotManager::isBot(*player); });
}

int countdown(Room& room) { return room.phases().getPhase().currentTick(); }

bool wasTold(fake::Actor const& player, std::string const& text) {
    return std::ranges::any_of(player.messages, [&](auto const& message) { return message.contains(text); });
}

// The button whose text contains this, on the last form.
bool press(fake::Actor& player, std::string const& text, int nth = 0) {
    auto page = player.form;
    if (!page) return false;
    for (int i = 0; auto const& button : page->buttons) {
        if (!button.starts_with("xt") && button.contains(text) && nth-- == 0) {
            player.form = nullptr;
            page->onButton(player, i, std::nullopt);
            fake::ticks(3);
            return true;
        }
        ++i;
    }
    std::cout << "    no button \"" << text << "\"\n";
    return false;
}

void useItem(fake::Actor& player, char const* type) {
    auto slot = findItem(player, type);
    CHECK(slot.has_value());
    if (!slot) return;
    fake::select(player, *slot);
    fake::ticks(2);
    fake::use(player);
    fake::release(player);
    fake::ticks(5);
}

void playToTheEnd() {
    CHECK(runUntil("bombplant.action", 40 * SECOND));
    setVariable("attacker_score", 4);
    for (auto* loser : MemberManager::getPlayers(kFirstRoom, {.team = Defender, .is_alive = true}))
        fake::hurt(fake::of(*loser), nullptr, 1000);
    CHECK(runUntil("bombplant.roundend", 20));
    CHECK(runUntil("bombplant.gameover", 20 * SECOND));
}

} // namespace

// ---- small lobby and rooms ----

TEST("lobby rooms: who joins is in no room, with the game menu in the first slot, and there is a room of each mode") {
    Server server;
    auto&  ann = fake::join("Ann");
    auto&  boss = fake::join("Boss");
    boss.op     = true;
    fake::ticks(25);

    CHECK_EQ(roomOf(ann), kLobbyRoom);
    CHECK_EQ(findItem(ann, ItemIds::LobbyMenu).value_or(-1), SMALL_MENU_SLOT);
    CHECK(!findItem(ann, "minecraft:nether_star") && !findItem(ann, "minecraft:book") && !findItem(ann, ItemIds::AdminMenu));
    CHECK(findItem(boss, ItemIds::AdminMenu).has_value());
    CHECK_EQ(Rooms::all().size(), 2u);
    CHECK(room(1).gameMode() == GameModeEnum::BombPlant);
    CHECK(room(2).gameMode() == GameModeEnum::Deathmatch);
}

TEST("lobby rooms: the platform of the small lobby is built once") {
    Server server;
    auto   fills = [] {
        return std::ranges::count_if(fake::world().commands, [](auto const& line) { return line.starts_with("fill "); });
    };
    CHECK(fills() > 0);
    fake::world().commands.clear();
    fake::disable();
    fake::enable();
    fake::ticks(40);
    CHECK_EQ(fills(), 0);
}

TEST("lobby rooms: quick join fills the room with the most people, and leaving keeps no place") {
    Server server;
    auto&  ann = fake::join("Ann");
    auto&  bob = fake::join("Bob");
    useItem(ann, ItemIds::LobbyMenu);
    CHECK(press(ann, "快速加入"));
    CHECK_EQ(roomOf(ann), 0);
    CHECK(ann.form != nullptr); // the menu of the room
    useItem(bob, ItemIds::LobbyMenu);
    CHECK(press(bob, "快速加入"));
    CHECK_EQ(roomOf(bob), 0);
    CHECK(findItem(bob, ItemIds::LobbyMenu).has_value());

    CHECK(RoomCommand::leaveRoom(bob).success);
    fake::ticks(5);
    CHECK_EQ(roomOf(bob), kLobbyRoom);
    CHECK_EQ(MemberManager::people(kFirstRoom).total(), 1);
}

TEST("lobby rooms: the list shows the rooms, to play in them or to watch") {
    Server server;
    auto&  ann = fake::join("Ann");
    auto&  bob = fake::join("Bob");
    useItem(ann, ItemIds::LobbyMenu);
    CHECK(press(ann, "死鬥"));
    CHECK_EQ(roomOf(ann), 1);
    useItem(bob, ItemIds::LobbyMenu);
    CHECK(press(bob, "觀戰", 1));
    CHECK_EQ(roomOf(bob), 1);
    CHECK_EQ(MemberManager::people(1).total(), 1);
}

TEST("lobby rooms: a full room takes no more, and quick join opens the way to another") {
    Server server;
    for (int i = 0; i < 10; ++i) joinRoom("P" + std::to_string(i));
    auto& late = fake::join("Late");
    CHECK(!RoomCommand::enterRoom(late, 1, false).success);
    CHECK_EQ(roomOf(late), kLobbyRoom);
    CHECK(RoomCommand::quickJoin(late).success);
    CHECK_EQ(roomOf(late), 1);
    CHECK(RoomCommand::enterRoom(late, 1, true).success); // watching is no playing
    CHECK_EQ(roomOf(late), 0);
}

// ---- countdown and teams ----

TEST("lobby rooms: a long countdown from six people on, a short one from ten, and the long one goes on after it") {
    Server server;
    for (int i = 0; i < 5; ++i) joinRoom("P" + std::to_string(i));
    fake::ticks(5);
    CHECK(MemberManager::checkStart(kFirstRoom).state == MemberManager::StartCheck::State::NeedPlayers);

    joinRoom("P5");
    fake::ticks(20 * SECOND);
    CHECK(countdown(room(1)) > 150 * SECOND && countdown(room(1)) < 165 * SECOND);

    for (int i = 6; i < 10; ++i) joinRoom("P" + std::to_string(i));
    fake::ticks(5);
    CHECK(countdown(room(1)) <= 20 * SECOND);

    CHECK(RoomCommand::leaveRoom(fake::of(*room(1).players()[0])).success);
    fake::ticks(5);
    CHECK(countdown(room(1)) > 100 * SECOND && countdown(room(1)) < 165 * SECOND);

    CHECK(runUntil("bombplant.buying", 170 * SECOND)); // starts although it is not full
}

TEST("lobby rooms: below six the countdown is over, and begins again in full") {
    Server server;
    for (int i = 0; i < 6; ++i) joinRoom("P" + std::to_string(i));
    fake::ticks(30 * SECOND);
    CHECK(RoomCommand::leaveRoom(fake::of(*room(1).players()[0])).success);
    fake::ticks(5);
    joinRoom("Again");
    fake::ticks(5);
    CHECK(countdown(room(1)) > 178 * SECOND);
}

TEST("lobby rooms: a player cannot make the teams differ by more than two, an admin can") {
    Server server;
    auto&  ann = joinRoom("Ann");
    auto&  bob = joinRoom("Bob");
    auto&  cid = joinRoom("Cid");
    CHECK(TeamSelection::apply(ann, Attacker, false) != TeamSelection::TeamChange::Refused);
    CHECK(TeamSelection::apply(bob, Attacker, false) != TeamSelection::TeamChange::Refused);
    CHECK(TeamSelection::apply(cid, Attacker, false) == TeamSelection::TeamChange::Refused);
    CHECK(MemberManager::chosenTeam(cid) != Attacker);
    CHECK(TeamSelection::apply(cid, Attacker, true) != TeamSelection::TeamChange::Refused);
    CHECK(MemberManager::chosenTeam(cid) == Attacker);
}

// ---- bots, mid-match, places ----

TEST("lobby rooms: bots fill a running match, make way for people, and go when nobody is left") {
    Server server;
    auto&  ann = joinRoom("Ann");
    CHECK_EQ(countBots(room(1)), 0);
    CHECK(RoomCommand::forcestart(room(1)).success);
    CHECK(runUntil("bombplant.action", 40 * SECOND));
    fake::ticks(2 * SECOND);
    CHECK_EQ(countBots(room(1)), 9);

    auto& bob = fake::join("Bob");
    CHECK(RoomCommand::enterRoom(bob, 1, false).success);
    CHECK(teamOf(bob) != Spectator && teamOf(bob) != teamOf(ann));
    fake::ticks(2 * SECOND);
    CHECK_EQ(countBots(room(1)), 9); // the one that is too many is still fighting
    setVariable("attacker_score", 0);
    for (auto* loser : MemberManager::getPlayers(kFirstRoom, {.team = Defender, .is_alive = true}))
        fake::hurt(fake::of(*loser), nullptr, 1000);
    CHECK(runUntil("bombplant.buying", 30 * SECOND));
    fake::ticks(3 * SECOND);
    CHECK_EQ(countBots(room(1)), 8);

    CHECK(RoomCommand::leaveRoom(ann).success);
    CHECK(RoomCommand::leaveRoom(bob).success);
    fake::ticks(3 * SECOND);
    CHECK(room(1).phases().inLobby());
    CHECK_EQ(countBots(room(1)), 0);
}

TEST("lobby rooms: in a deathmatch a bot makes way at once") {
    Server server;
    joinRoom("Ann", 2);
    fake::ticks(5);
    CHECK(RoomCommand::forcestart(room(2)).success);
    fake::ticks(40 * SECOND);
    CHECK_EQ(countBots(room(2)), 9);
    auto& bob = fake::join("Bob");
    CHECK(RoomCommand::enterRoom(bob, 2, false).success);
    fake::ticks(2);
    CHECK_EQ(countBots(room(2)), 8);
}

TEST("lobby rooms: the limit between the teams is a setting, 0 for none") {
    Server server;
    fake::setConfig<MatchSettings::Config>("match.json", [](MatchSettings::Config& c) { c.rooms.teamBalance = 0; });
    fake::disable();
    fake::enable();
    fake::ticks(25);
    auto& ann = joinRoom("Ann");
    auto& bob = joinRoom("Bob");
    auto& cid = joinRoom("Cid");
    for (auto* player : {&ann, &bob, &cid})
        CHECK(TeamSelection::apply(*player, Attacker, false) != TeamSelection::TeamChange::Refused);
}

TEST("lobby rooms: without switching during a match, a team counts from the next one, but watchers still join") {
    Server server;
    fake::setConfig<MatchSettings::Config>("match.json", [](MatchSettings::Config& c) { c.rooms.midMatchSwitch = false; });
    fake::disable();
    fake::enable();
    fake::ticks(25);
    auto& ann = joinRoom("Ann");
    CHECK(RoomCommand::forcestart(room(1)).success);
    CHECK(runUntil("bombplant.action", 40 * SECOND));
    auto const mine  = teamOf(ann);
    auto const other = mine == Attacker ? Defender : Attacker;
    CHECK(TeamSelection::apply(ann, other, false) == TeamSelection::TeamChange::NextMatch);
    CHECK(!MemberManager::pendingTeam(ann));
    auto& bob = fake::join("Bob");
    CHECK(RoomCommand::enterRoom(bob, 1, false).success);
    CHECK(teamOf(bob) != Spectator);
}

TEST("lobby rooms: nothing of a room stays on the screen of who leaves it") {
    Server server;
    auto&  ann = joinRoom("Ann");
    CHECK(RoomCommand::forcestart(room(1)).success);
    CHECK(runUntil("bombplant.action", 40 * SECOND));
    auto enemies = MemberManager::getPlayers(kFirstRoom, {.team = teamOf(ann) == Attacker ? Defender : Attacker, .is_alive = true});
    CHECK(!enemies.empty());
    if (!enemies.empty()) fake::hurt(fake::of(*enemies[0]), &ann.player(), 1000);
    fake::ticks(2 * SECOND);
    CHECK(!ann.bossBar.empty() && !ann.list.empty() && !ann.sidebar.empty());

    CHECK(RoomCommand::leaveRoom(ann).success);
    CHECK(ann.bossBar.empty());
    CHECK(ann.list.empty());
    CHECK(ann.sidebar.empty());
}

TEST("lobby rooms: bots cannot be added by hand while they come by themselves") {
    Server server;
    CHECK(!BotCommand::addBots(room(1), Attacker, 1, std::nullopt).success);
}

TEST("lobby rooms: a disconnect keeps room and team for two minutes") {
    Server server;
    auto*  ann = &joinRoom("Ann");
    auto*  bob = &joinRoom("Bob", 2);
    TeamSelection::apply(*ann, Defender, false);
    fake::leave(*ann);
    fake::leave(*bob);
    fake::ticks(60 * SECOND);
    CHECK_EQ(MemberManager::people(kFirstRoom).total(), 1);
    ann = &fake::join("Ann");
    CHECK_EQ(roomOf(*ann), 0);
    CHECK(MemberManager::chosenTeam(*ann) == Defender);

    fake::ticks(70 * SECOND);
    bob = &fake::join("Bob");
    CHECK_EQ(roomOf(*bob), kLobbyRoom);
    CHECK_EQ(MemberManager::people(1).total(), 0);
}

TEST("lobby rooms: a match waits for who has disconnected, but not for ever") {
    Server server;
    auto&  ann = joinRoom("Ann");
    CHECK(RoomCommand::forcestart(room(1)).success);
    CHECK(runUntil("bombplant.action", 40 * SECOND));
    fake::leave(ann);
    fake::ticks(5 * SECOND);
    CHECK(room(1).phases().matchRunning());
    fake::ticks(130 * SECOND);
    CHECK(room(1).phases().inLobby());
}

TEST("lobby rooms: only an admin sees through walls while watching") {
    Server server;
    auto&  ann  = joinRoom("Ann");
    auto&  cid  = joinRoom("Cid");
    auto&  boss = fake::join("Boss");
    auto&  eve  = fake::join("Eve");
    boss.op     = true;
    CHECK(RoomCommand::enterRoom(boss, 1, true).success);
    CHECK(RoomCommand::enterRoom(eve, 1, true).success);
    CHECK(RoomCommand::forcestart(room(1)).success);
    CHECK(runUntil("bombplant.action", 40 * SECOND));
    CHECK(fake::xrayMark(boss, ann) != 0);
    CHECK_EQ(fake::xrayMark(eve, ann), 0);
    CHECK_EQ(fake::xrayMark(eve, cid), 0);
}

// The small lobby and room 1 share a world: the C4 that the x-ray asks for on behalf of the admin who stands there must
// not take what is thrown in room 1 for its own.
TEST("lobby rooms: with an admin in the small lobby, a C4 thrown while buying stays on the ground") {
    Server server;
    auto&  boss = fake::join("Boss");
    boss.op     = true;
    fake::ticks(25);
    // The x-ray asks every tick what else this viewer sees: the C4 of the room they are in.
    auto xrayAsks = [&] { CHECK_EQ(fake::xrayExtras(boss), 0u); fake::ticks(5); };
    xrayAsks();
    joinRoom("Ann");
    joinRoom("Cid");
    CHECK_EQ(roomOf(boss), kLobbyRoom);
    CHECK(RoomCommand::forcestart(room(1)).success);

    auto loose = [] { return fake::ofType(EntityIds::DroppedC4).size(); };
    for (int round = 1; round <= 2; ++round) {
        CHECK(runUntil("bombplant.buying", 40 * SECOND));
        fake::ticks(1 * SECOND);
        fake::Actor* carrier = nullptr;
        for (auto* player : fake::ofType("minecraft:player"))
            if (findItem(*player, ItemIds::C4)) carrier = player;
        CHECK(carrier != nullptr);
        if (!carrier) return;
        fake::select(*carrier, *findItem(*carrier, ItemIds::C4));
        fake::ticks(2);
        fake::drop(*carrier);
        fake::ticks(1 * SECOND);
        CHECK_EQ(loose(), 1u);
        CHECK(!findItem(*carrier, ItemIds::C4));
        CHECK_EQ(fake::logged("E "), 0);
        xrayAsks();
        CHECK_EQ(loose(), 1u);

        if (round == 2) break;
        // The next round: now the C4 of room 1 starts to listen after the one of the lobby.
        CHECK(runUntil("bombplant.action", 40 * SECOND));
        for (auto* loser : MemberManager::getPlayers(kFirstRoom, {.team = Defender, .is_alive = true}))
            fake::hurt(fake::of(*loser), nullptr, 1000);
        CHECK(runUntil("bombplant.roundend", 20));
    }
}

// ---- the vote ----

TEST("lobby rooms: after a match, the map is the one that was voted for") {
    Server server;
    auto&  ann = joinRoom("Ann");
    CHECK(RoomCommand::forcestart(room(1)).success);
    int const played = room(1).gameMapId();
    playToTheEnd();
    fake::ticks(6 * SECOND);

    auto choices = MapVote::choices(ann);
    CHECK_EQ(choices.size(), 3u);
    CHECK(std::ranges::none_of(choices, [&](auto const& c) { return c.map == played; }));
    CHECK(findItem(ann, ItemIds::MapVote).has_value());
    if (choices.size() != 3) return;
    CHECK(ann.form != nullptr && ann.form->title.contains("投票下一張地圖"));
    CHECK(press(ann, "0 票", 2));
    CHECK(MapVote::choices(ann)[2].own);
    CHECK(MapVote::cast(ann, choices[1].map)); // a change of mind
    CHECK(runUntil("bombplant.idle", 30 * SECOND));
    CHECK_EQ(room(1).gameMapId(), choices[1].map);
    CHECK(!findItem(ann, ItemIds::MapVote));
}

// ---- the admin menu ----

TEST("lobby rooms: an admin runs the rooms from the small lobby") {
    Server server;
    auto&  boss = fake::join("Boss");
    boss.op     = true;
    fake::ticks(25);
    useItem(boss, ItemIds::AdminMenu);
    CHECK(press(boss, "房間 3（未開）"));
    CHECK(press(boss, "爆破模式"));
    CHECK_EQ(Rooms::all().size(), 3u);

    CHECK(press(boss, "房間3"));
    CHECK(press(boss, "進入房間"));
    CHECK_EQ(roomOf(boss), 2);
    CHECK(press(boss, "返回"));
    CHECK(press(boss, "房間3"));
    CHECK(press(boss, "關閉房間"));
    CHECK(press(boss, "關閉房間")); // there is a person in it: asked once more
    CHECK_EQ(Rooms::all().size(), 2u);
    CHECK_EQ(roomOf(boss), kLobbyRoom);

    CHECK(press(boss, "自動補機器人"));
    CHECK(!MatchSettings::get().rooms.autoBots);
    CHECK(press(boss, "自動建房"));
    CHECK(!MatchSettings::get().rooms.autoRooms);
}
