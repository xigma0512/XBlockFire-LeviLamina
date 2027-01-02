#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/IGameMode.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/phase/MapLoading.h"
#include "xbf/game/core/phase/PhaseRunner.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/GameMaps.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/RoomId.h"
#include "xbf/game/util/Variable.h"

#include <memory>
#include <vector>

namespace xbf::game {

class Room;
namespace Rooms {
Room* open(GameModeEnum gameMode, int gameMapId);
}

// A match of its own: mode, map and everything that goes with them. It stays the same object when either changes.
class Room {
public:
    Room(RoomId id, GameModeEnum gameMode, int gameMapId);
    Room(Room const&)            = delete;
    Room& operator=(Room const&) = delete;

    [[nodiscard]] RoomId       id() const { return mId; }
    [[nodiscard]] GameModeEnum gameMode() const { return mGameMode; }
    [[nodiscard]] int          gameMapId() const { return mGameMapId; }
    // The places of the map where this room plays it: every room has its own copy.
    [[nodiscard]] GameMapType const& map() const;
    [[nodiscard]] IGameMode&   activeMode() const { return *mActiveMode; }

    [[nodiscard]] PhaseRunner& phases() { return mPhases; }
    [[nodiscard]] C4Machine&   c4() { return mC4; }
    [[nodiscard]] MapLoading&  mapLoading() { return mMapLoading; }

    // Those of the running (or last) match: they do not change during it.
    [[nodiscard]] MatchSettings::Config const& rules() const { return mRules; }
    // A match begins: from now on by what is set now.
    void beginMatch() { mRules = MatchSettings::get(); }

    // Its online players (MemberManager). Pointers are valid for the current tick only.
    [[nodiscard]] std::vector<Player*> players(PlayerOptions const& options = {}) const {
        return MemberManager::getPlayers(mId, options);
    }

    // Everybody who sees and hears the room: its players, in the first room also those who have not joined yet.
    [[nodiscard]] std::vector<Player*> present() const;

    // Of the running match: scores, kills, deaths.
    [[nodiscard]] Variables& variables() { return mVariables; }
    [[nodiscard]] StatsBook& stats() { return mStats; }

    // Another mode or map. Removes what lies on the ground first.
    void change(GameModeEnum gameMode, int gameMapId);

    // Closed (core/RoomControl.h): nobody is in it and nothing of it runs, until it is opened again.
    [[nodiscard]] bool isOpen() const { return mOpen; }

    // Opened by itself (core/RoomKeeper.h), and closed by itself when nobody needs it.
    [[nodiscard]] bool openedByItself() const { return mByItself; }
    void               setOpenedByItself() { mByItself = true; }

private:
    RoomId                     mId;
    GameModeEnum               mGameMode;
    int                        mGameMapId;
    std::shared_ptr<IGameMode> mActiveMode;
    PhaseRunner                mPhases{*this};
    C4Machine                  mC4{*this};
    MapLoading                 mMapLoading{mId};
    MatchSettings::Config      mRules = MatchSettings::get();
    Variables                  mVariables;
    StatsBook                  mStats{mVariables};
    bool                       mOpen     = true;
    bool                       mByItself = false;

    friend void setOpen(Room& room, bool open);
    friend Room* Rooms::open(GameModeEnum gameMode, int gameMapId);
};

// All rooms. The first one is there from the start, up to kMaxRooms with those that are opened later.
namespace Rooms {
// The plugin starts: bomb plant on the map of the last time (data/room.json), else on the first one of the rotation.
void createFirst();
// Drops them (shutdown).
void shutdown();

// The open ones, by id. Without the small lobby.
[[nodiscard]] std::vector<Room*> const& all();
// Null: no open room with this id.
[[nodiscard]] Room* find(RoomId id);
// For core/RoomControl.h, which also starts and stops what runs in a room. open(): the lowest free id, null when all are
// open. The object of a closed room is used again and never destroyed before shutdown(): tasks may still hold it.
Room* open(GameModeEnum gameMode, int gameMapId);
void  close(Room& room);
// kLobbyRoom gives the small lobby: a room without a match. Every other id without an open room gives the first one, which
// is made if need be (bomb plant on map 0, without createFirst()).
[[nodiscard]] Room& get(RoomId id);
// The room of this player.
[[nodiscard]] Room& of(PlayerId player);
[[nodiscard]] Room& of(Player const& player);
} // namespace Rooms

} // namespace xbf::game
