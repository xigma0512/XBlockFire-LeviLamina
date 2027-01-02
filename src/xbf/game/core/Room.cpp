#include "xbf/game/core/Room.h"

#include "xbf/game/core/GameModeRegistry.h"
#include "xbf/game/core/drops/DroppedWeapons.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/world/MapRegister.h"

#include "mc/world/actor/player/Player.h"

#include "xbf/api/ConfigFile.h"

namespace xbf::game {

// data/room.json: the map of the first room. Not the mode: a deathmatch that an admin was trying out should not come back.
struct SavedRoom {
    int version = 1;
    int map     = -1;
};

namespace {
std::vector<std::unique_ptr<Room>> rooms; // by id
std::vector<Room*>                 pointers;

Room& create(GameModeEnum mode, int gameMapId) {
    auto& room = *rooms.emplace_back(std::make_unique<Room>((RoomId)rooms.size(), mode, gameMapId));
    pointers.push_back(&room);
    return room;
}
} // namespace

Room::Room(RoomId id, GameModeEnum gameMode, int gameMapId)
: mId(id),
  mGameMode(gameMode),
  mGameMapId(gameMapId),
  mActiveMode(GameModeRegistry::getMode(gameMode)) {}

std::vector<Player*> Room::present() const {
    auto players = allPlayers();
    std::erase_if(players, [this](Player* player) { return MemberManager::roomOf(*player) != mId; });
    return players;
}

void Room::change(GameModeEnum gameMode, int gameMapId) {
    DroppedWeapons::clearAll(mId);
    bool newMap = mGameMapId != gameMapId;
    mGameMode   = gameMode;
    mGameMapId  = gameMapId;
    mActiveMode = GameModeRegistry::getMode(gameMode);
    if (newMap && mId == kFirstRoom) saveDataFile(SavedRoom{.map = gameMapId}, "room.json");
}

namespace Rooms {
void createFirst() {
    SavedRoom saved;
    loadDataFile(saved, "room.json");
    auto const& rotation = MatchSettings::get().mapRotation;
    int         map      = MapRegister::hasMap(saved.map) ? saved.map : rotation.empty() ? 0 : rotation.front();
    xbf::logger().info("Map: starts with {}", map);
    pointers.clear();
    rooms.clear();
    create(GameModeEnum::BombPlant, map);
}

void shutdown() {
    DroppedWeapons::clearAll();
    pointers.clear();
    rooms.clear();
}

std::vector<Room*> const& all() { return pointers; }

Room& get(RoomId id) { return id >= 0 && id < (RoomId)rooms.size() ? *rooms[id] : gameroom(); }
Room& of(PlayerId player) { return get(MemberManager::roomOf(player)); }
Room& of(Player const& player) { return of(idOf(player)); }
} // namespace Rooms

Room& gameroom() { return rooms.empty() ? create(GameModeEnum::BombPlant, 0) : *rooms.front(); }

} // namespace xbf::game
