#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/GunActor.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>

namespace xbf::game {

struct ReloadSession {
    TaskId       timeoutTaskId;  // preciseClock::scheduler()
    TaskId       progressTaskId; // scheduler()
    std::string  reloadSound;
    std::int64_t startMs  = 0; // preciseClock::nowMs()
    int          duration = 0; // ms
};

// What the gun in a player's hand is doing. The tasks run on the precise clock, except the reload's progress bar.
class GunRuntimeState {
public:
    // Fire (its cooldown belongs to the gun: GunActor)
    // The task firing on by itself. `untilDone`: a burst, which goes on after the trigger is released (releaseTrigger does
    // not end it).
    void               setFullAutoTask(PlayerId playerId, TaskId taskId, bool untilDone = false);
    [[nodiscard]] bool hasFullAutoTask(PlayerId playerId) const;
    void               stopFiring(PlayerId playerId);
    void               releaseTrigger(PlayerId playerId);

    // The gun that fires when the trigger is released. `scopeTask` runs while it is held.
    struct ReleaseFire {
        std::shared_ptr<GunActor> gun;
        std::int64_t              sinceMs   = 0; // preciseClock::nowMs()
        TaskId                    scopeTask = kNoTask;
    };
    void        setPendingReleaseFire(PlayerId playerId, std::shared_ptr<GunActor> actor, TaskId scopeTask);
    [[nodiscard]] bool hasPendingReleaseFire(PlayerId playerId, GunActor const& gun) const;
    void        clearPendingReleaseFire(PlayerId playerId);
    ReleaseFire consumePendingReleaseFire(PlayerId playerId); // without a gun: none

    // Reload. player:state.reload follows a tick later: only animations and the behavior pack go by it.
    // cancelReload and completeReload return the session that ended. `taskId` starts a reload that was asked for too early.
    [[nodiscard]] bool           isReloading(PlayerId playerId) const;
    ReloadSession const*         reloadSession(PlayerId playerId) const; // nullptr: none is running
    void                         setPendingReload(PlayerId playerId, TaskId taskId);
    void                         setReloadSession(PlayerId playerId, ReloadSession session);
    std::optional<ReloadSession> cancelReload(PlayerId playerId);
    std::optional<ReloadSession> completeReload(PlayerId playerId);

    void cleanupPlayer(PlayerId playerId);
    void clear() { mPlayers.clear(); }

private:
    struct GunPlayerState {
        TaskId                       fullAutoTaskId = kNoTask;
        bool                         fireUntilDone  = false;
        ReleaseFire                  pendingReleaseFire;
        TaskId                       pendingReloadTaskId = kNoTask; // preciseClock::scheduler()
        std::optional<ReloadSession> reloadSession;
    };

    [[nodiscard]] GunPlayerState const* find(PlayerId playerId) const;

    std::unordered_map<PlayerId, GunPlayerState> mPlayers;
};

GunRuntimeState& gunRuntimeState();

} // namespace xbf::game
