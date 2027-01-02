#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/core/GameModeEnum.h"
#include "xbf/game/core/IGameMode.h"
#include "xbf/game/core/c4/C4Machine.h"
#include "xbf/game/core/phase/MapLoading.h"
#include "xbf/game/core/phase/PhaseRunner.h"
#include "xbf/game/player/MatchStats.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/MatchSettings.h"
#include "xbf/game/util/RoomId.h"
#include "xbf/game/util/Variable.h"

#include <memory>
#include <vector>

namespace xbf::game {

// A match of its own: mode, map and everything that goes with them. It stays the same object when either changes.
class Room {
public:
    Room(RoomId id, GameModeEnum gameMode, int gameMapId);
    Room(Room const&)            = delete;
    Room& operator=(Room const&) = delete;

    [[nodiscard]] RoomId       id() const { return mId; }
    [[nodiscard]] GameModeEnum gameMode() const { return mGameMode; }
    [[nodiscard]] int          gameMapId() const { return mGameMapId; }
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
};

// All rooms there are. There is one so far.
namespace Rooms {
// The plugin starts: bomb plant on the map of the last time (data/room.json), else on the first one of the rotation.
void createFirst();
// Drops them (shutdown).
void shutdown();

[[nodiscard]] std::vector<Room*> const& all();
// An id without a room gives the first one, which is made if need be (bomb plant on map 0, without createFirst()).
[[nodiscard]] Room& get(RoomId id);
// The room of this player.
[[nodiscard]] Room& of(PlayerId player);
[[nodiscard]] Room& of(Player const& player);
} // namespace Rooms

} // namespace xbf::game
