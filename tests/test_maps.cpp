// Which map is played: the rotation after a match, the choice of an admin, and the map after a restart.

#include "GameTest.h"

#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/world/MapRegister.h"

#include <algorithm>
#include <vector>

using namespace xbf;
using namespace xbf::game;
using namespace check;

namespace {

void setRotation(std::vector<int> const& maps) {
    fake::setConfig<MatchSettings::Config>("match.json", [=](auto& config) { config.mapRotation = maps; });
}

void restartPlugin() {
    fake::disable();
    fake::ticks();
    fake::enable();
    fake::ticks(10);
}

int map() { return gameroom().gameMapId(); }

int announced(fake::Actor const& player) {
    return (int)std::ranges::count_if(player.messages, [](auto const& text) { return text.find("下一張地圖") != std::string::npos; });
}

// The other team leaves: the match is over.
void playMatch(Game& game, std::string const& mode) {
    auto& other = game.defender("Cid");
    game.start();
    CHECK(runUntil(mode + ".action", 30 * 20));
    fake::leave(other);
    CHECK(runUntil(mode + ".gameover", 20));
}

} // namespace

TEST("map rotation: the next map after every match, in both modes") {
    for (auto [mode, name] : {std::pair{GameModeEnum::BombPlant, "bombplant"}, std::pair{GameModeEnum::Deathmatch, "deathmatch"}}) {
        std::string prefix = name;
        Game        game;
        setRotation({4, 0, 99, 0});
        restartPlugin();
        CHECK_EQ(map(), 4); // nothing saved yet: the first of the list
        CHECK_EQ(fake::logged("there is no map 99"), 1);
        CHECK_EQ(fake::logged("map 0 is in the list twice"), 1);
        game.setMode(mode);

        auto& ann = game.attacker("Ann");
        for (int next : {0, 4}) {
            int before = map(), seen = announced(ann);
            playMatch(game, prefix);
            fake::ticks(5 * 20);
            CHECK_EQ(map(), before); // the result is still on the screen
            CHECK(runUntil(prefix + ".idle", 10 * 20));
            CHECK_EQ(map(), next);
            CHECK(gameroom().gameMode() == mode);
            CHECK_EQ(announced(ann), seen + 1);
            CHECK_EQ(fake::logged("Map rotation: " + std::to_string(before) + " -> " + std::to_string(next)), 1);
        }

        // an admin chooses a map that is not in the list
        GameRoomFactory::createRoom(mode, 2);
        auto& cid = game.defender("Cid");
        game.start();
        CHECK(runUntil(prefix + ".action", 30 * 20));
        game.stop(true);
        CHECK(runUntil(prefix + ".action", 30 * 20));
        CHECK_EQ(map(), 2);
        game.stop(false);
        CHECK(runUntil(prefix + ".idle", 20));
        CHECK_EQ(map(), 2); // stopped, not played to the end

        fake::leave(cid);
        playMatch(game, prefix);
        CHECK(runUntil(prefix + ".idle", 15 * 20));
        CHECK_EQ(map(), 4);
        CHECK_EQ(fake::logged("E "), 0);
    }
}

TEST("map rotation: an empty list, or only this map, changes and says nothing") {
    for (auto const& maps : {std::vector<int>{}, std::vector<int>{2}}) {
        Game game;
        setRotation(maps);
        restartPlugin();
        int first = maps.empty() ? 0 : 2;
        CHECK_EQ(map(), first);
        auto& ann = game.attacker("Ann");
        playMatch(game, "bombplant");
        CHECK(runUntil("bombplant.idle", 15 * 20));
        CHECK_EQ(map(), first);
        CHECK_EQ(announced(ann), 0);
    }
}

TEST("the map outlives a restart, the mode does not") {
    Game game;
    CHECK_EQ(map(), 0);
    GameRoomFactory::createRoom(GameModeEnum::Deathmatch, 2);
    restartPlugin();
    CHECK_EQ(map(), 2);
    CHECK(gameroom().gameMode() == GameModeEnum::BombPlant);

    // a map that no longer exists
    GameRoomFactory::createRoom(GameModeEnum::BombPlant, 99);
    setRotation({4, 0});
    restartPlugin();
    CHECK_EQ(map(), 4);
}

TEST("a map that is taken out for now is skipped, also by a server that still has it in its files") {
    Game game;
    CHECK(!MapRegister::hasMap(3));
    GameRoomFactory::createRoom(GameModeEnum::BombPlant, 3); // data/room.json of an older version
    setRotation({0, 2, 3, 4});                               // match.json of an older version
    restartPlugin();
    CHECK_EQ(map(), 0);
    CHECK_EQ(fake::logged("there is no map 3"), 1);

    game.attacker("Ann");
    for (int next : {2, 4, 0}) {
        playMatch(game, "bombplant");
        CHECK(runUntil("bombplant.idle", 15 * 20));
        CHECK_EQ(map(), next);
    }
}
