#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/api/Server.h"
#include "xbf/game/combat/weapon/WeaponEnum.h"
#include "xbf/game/combat/weapon/actors/Actor.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>

namespace xbf::game {

// systems/gun/GunRuntimeState.ts
using ClearRun = std::function<void(TaskId)>;

struct PendingReleaseFire {
    std::shared_ptr<ItemActor> actor;
    FireModeEnum               fireMode;
    int                        fireRate;
};

struct ReloadSession {
    TaskId                     timeoutTaskId;
    TaskId                     progressTaskId;
    std::optional<std::string> reloadSound;
};

class GunRuntimeState {
public:
    explicit GunRuntimeState(ClearRun clearRun) : mClearRun(std::move(clearRun)) {}

    // Fire
    bool isFireCoolingDown(PlayerId playerId);
    void startFireCooldown(PlayerId playerId, TaskId taskId);
    void clearFireCooldown(PlayerId playerId);

    void setFullAutoTask(PlayerId playerId, TaskId taskId);
    bool hasFullAutoTask(PlayerId playerId);
    bool isFullAutoTask(PlayerId playerId, TaskId taskId);
    void stopFiring(PlayerId playerId);

    void                              setPendingReleaseFire(PlayerId playerId, PendingReleaseFire pending);
    void                              clearPendingReleaseFire(PlayerId playerId);
    std::optional<PendingReleaseFire> consumePendingReleaseFire(PlayerId playerId);

    // Reload
    void                         setReloadSession(PlayerId playerId, ReloadSession session);
    std::optional<ReloadSession> getReloadSession(PlayerId playerId);
    bool                         hasReloadSession(PlayerId playerId);
    std::optional<ReloadSession> cancelReload(PlayerId playerId);
    std::optional<ReloadSession> completeReload(PlayerId playerId);

    // Raise
    void               setRaiseDuration(PlayerId playerId, int duration);
    std::optional<int> getRaiseDuration(PlayerId playerId);
    bool               isRaiseComplete(PlayerId playerId, int remainingCooldown);
    void               clearRaiseDuration(PlayerId playerId);

    // State control
    void cleanupPlayer(PlayerId playerId);
    void clear() { mPlayers.clear(); }

private:
    struct GunPlayerState {
        std::optional<TaskId>             fireCooldownTaskId;
        std::optional<TaskId>             fullAutoTaskId;
        std::optional<PendingReleaseFire> pendingReleaseFire;
        std::optional<ReloadSession>      reloadSession;
        std::optional<int>                raiseDuration;
    };

    GunPlayerState& get(PlayerId playerId) { return mPlayers[playerId]; }
    void            deleteIfEmpty(PlayerId playerId);

    ClearRun                                       mClearRun;
    std::unordered_map<PlayerId, GunPlayerState>   mPlayers;
};

GunRuntimeState& gunRuntimeState();

} // namespace xbf::game
