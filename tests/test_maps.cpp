// Which map is played: the rotation after a match, the choice of an admin, and the map after a restart.

#include "GameTest.h"

#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/ui/hud/components/Minimap.h"
#include "xbf/game/world/MapRegister.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>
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

TEST("maps: five spawns for each team in both modes, one for spectators, none twice") {
    Game game;
    for (auto const& [id, map] : MapRegister::availableMaps()) {
        CHECK_EQ(map.id, id);
        auto const& positions = map.positions;
        CHECK_EQ(positions.spawns.Spectator.size(), 1u);
        for (auto const& [attackers, defenders] :
             {std::pair{&positions.spawns.Attacker, &positions.spawns.Defender},
              std::pair{&positions.dm_spawns.Attacker, &positions.dm_spawns.Defender}}) {
            CHECK_EQ(attackers->size(), 5u);
            CHECK_EQ(defenders->size(), 5u);
            std::set<std::tuple<double, double, double>> places;
            for (auto const* team : {attackers, defenders}) {
                for (auto const& at : *team) {
                    places.emplace(at.x, at.y, at.z);
                    // the maps lie side by side, 1024 blocks apart
                    CHECK(std::abs(at.x - (*attackers)[0].x) < 512);
                }
            }
            CHECK_EQ(places.size(), 10u);
        }
        // every spawn is on the minimap
        auto const& area = map.minimap;
        CHECK(area.size > 0);
        for (auto const* list : {&positions.spawns.Attacker, &positions.spawns.Defender, &positions.dm_spawns.Attacker, &positions.dm_spawns.Defender})
            for (auto const& at : *list) {
                CHECK(at.x >= area.originX && at.x < area.originX + area.size);
                CHECK(at.z >= area.originZ && at.z < area.originZ + area.size);
            }
    }
}

TEST("maps: the walkable area fills the minimap, the shorter side in the middle") {
    Game game;
    // The area a player can walk to (first block, block after the last, as gen_minimap.py finds it) and the cells of
    // the blocks at its edges.
    struct Area {
        int id, west, east, north, south;
        int westCell, eastCell, northCell, southCell;
    };
    for (auto const& a : {Area{0, 125, 184, -23, 41, 3, 61, 0, 63},
                          Area{2, 951, 1063, -14, 104, 1, 62, 0, 63},
                          Area{3, 1972, 2094, -3, 126, 1, 62, 0, 63},
                          Area{4, 2961, 3061, -324, -203, 5, 58, 0, 63},
                          Area{5, 4026, 4165, -62, 38, 0, 63, 9, 54}}) {
        auto const& area = MapRegister::getMap(a.id).minimap;
        // the middle of the corner blocks
        CHECK_EQ(Minimap::cell(a.west + 0.5, area.originX, area.size), a.westCell);
        CHECK_EQ(Minimap::cell(a.east - 0.5, area.originX, area.size), a.eastCell);
        CHECK_EQ(Minimap::cell(a.north + 0.5, area.originZ, area.size), a.northCell);
        CHECK_EQ(Minimap::cell(a.south - 0.5, area.originZ, area.size), a.southCell);
        // the square is as long as the longest side, the other one has as much room before it as after it
        CHECK_EQ(area.size, std::max(a.east - a.west, a.south - a.north));
        CHECK_EQ(a.west - area.originX, area.originX + area.size - a.east);
        CHECK_EQ(a.north - area.originZ, area.originZ + area.size - a.south);
    }
    // outside the square: the cell at that edge
    CHECK_EQ(Minimap::cell(-1000, 0, 100), 0);
    CHECK_EQ(Minimap::cell(100, 0, 100), Minimap::SIZE - 1);
    CHECK_EQ(Minimap::cell(1000, 0, 100), Minimap::SIZE - 1);
}

TEST("map rotation: without a match.json of its own every map is played in turn") {
    Game             game;
    std::vector<int> all;
    for (auto const& [id, map] : MapRegister::availableMaps()) all.push_back(id);
    CHECK((all == std::vector{0, 2, 3, 4, 5}));
    CHECK((MatchSettings::get().mapRotation == all));
    CHECK_EQ(map(), 0);

    game.attacker("Ann");
    for (int next : {2, 3, 4, 5, 0}) {
        playMatch(game, "bombplant");
        CHECK(runUntil("bombplant.idle", 15 * 20));
        CHECK_EQ(map(), next);
    }
}
