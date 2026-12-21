#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"

#include "xbf/api/PreciseClock.h"

namespace xbf::game {

// Fire
bool GunRuntimeState::isFireCoolingDown(PlayerId playerId) { return get(playerId).fireCooldownTaskId.has_value(); }

void GunRuntimeState::startFireCooldown(PlayerId playerId, TaskId taskId) {
    clearFireCooldown(playerId);
    get(playerId).fireCooldownTaskId = taskId;
}

void GunRuntimeState::clearFireCooldown(PlayerId playerId) {
    auto& state = get(playerId);
    if (!state.fireCooldownTaskId) return;

    mClearRun(*state.fireCooldownTaskId);
    state.fireCooldownTaskId.reset();
    deleteIfEmpty(playerId);
}

void GunRuntimeState::setFullAutoTask(PlayerId playerId, TaskId taskId, bool untilDone) {
    stopFiring(playerId);
    auto& state          = get(playerId);
    state.fullAutoTaskId = taskId;
    state.fireUntilDone  = untilDone;
}

void GunRuntimeState::releaseTrigger(PlayerId playerId) {
    if (!get(playerId).fireUntilDone) stopFiring(playerId);
}

bool GunRuntimeState::hasFullAutoTask(PlayerId playerId) { return get(playerId).fullAutoTaskId.has_value(); }

bool GunRuntimeState::isFullAutoTask(PlayerId playerId, TaskId taskId) { return get(playerId).fullAutoTaskId == taskId; }

void GunRuntimeState::stopFiring(PlayerId playerId) {
    auto& state = get(playerId);
    if (!state.fullAutoTaskId) return;

    mClearRun(*state.fullAutoTaskId);
    state.fullAutoTaskId.reset();
    state.fireUntilDone = false;
    deleteIfEmpty(playerId);
}

void GunRuntimeState::setPendingReleaseFire(PlayerId playerId, PendingReleaseFire pending) {
    get(playerId).pendingReleaseFire = std::move(pending);
}

void GunRuntimeState::clearPendingReleaseFire(PlayerId playerId) {
    get(playerId).pendingReleaseFire.reset();
    deleteIfEmpty(playerId);
}

std::optional<PendingReleaseFire> GunRuntimeState::consumePendingReleaseFire(PlayerId playerId) {
    auto& state   = get(playerId);
    auto  pending = std::move(state.pendingReleaseFire);
    state.pendingReleaseFire.reset();
    deleteIfEmpty(playerId);
    return pending;
}

// Reload
void GunRuntimeState::setReloadSession(PlayerId playerId, ReloadSession session) {
    cancelReload(playerId);
    get(playerId).reloadSession = std::move(session);
}

std::optional<ReloadSession> GunRuntimeState::cancelReload(PlayerId playerId) {
    auto& state = get(playerId);
    if (!state.reloadSession) return std::nullopt;

    auto session = *state.reloadSession;
    mClearRun(session.timeoutTaskId);
    mClearTickRun(session.progressTaskId);
    state.reloadSession.reset();
    deleteIfEmpty(playerId);
    return session;
}

std::optional<ReloadSession> GunRuntimeState::completeReload(PlayerId playerId) {
    auto& state   = get(playerId);
    auto  session = state.reloadSession;
    if (session) mClearTickRun(session->progressTaskId);

    state.reloadSession.reset();
    deleteIfEmpty(playerId);
    return session;
}

// Raise
void GunRuntimeState::setRaiseDuration(PlayerId playerId, int duration) { get(playerId).raiseDuration = duration; }

bool GunRuntimeState::isRaiseComplete(PlayerId playerId, std::int64_t remainingCooldown) {
    auto& state = get(playerId);
    if (!state.raiseDuration) return true;
    if (remainingCooldown > 0) return false;

    state.raiseDuration.reset();
    deleteIfEmpty(playerId);
    return true;
}

void GunRuntimeState::clearRaiseDuration(PlayerId playerId) {
    get(playerId).raiseDuration.reset();
    deleteIfEmpty(playerId);
}

// State control
void GunRuntimeState::cleanupPlayer(PlayerId playerId) {
    clearFireCooldown(playerId);
    stopFiring(playerId);
    clearPendingReleaseFire(playerId);
    cancelReload(playerId);
    clearRaiseDuration(playerId);
    mPlayers.erase(playerId);
}

void GunRuntimeState::deleteIfEmpty(PlayerId playerId) {
    auto it = mPlayers.find(playerId);
    if (it == mPlayers.end()) return;

    auto const& s = it->second;
    if (!s.fireCooldownTaskId && !s.fullAutoTaskId && !s.pendingReleaseFire && !s.reloadSession && !s.raiseDuration) {
        mPlayers.erase(it);
    }
}

GunRuntimeState& gunRuntimeState() {
    static GunRuntimeState state(
        [](TaskId taskId) { preciseClock::scheduler().clearRun(taskId); },
        [](TaskId taskId) { scheduler().clearRun(taskId); }
    );
    return state;
}

} // namespace xbf::game
