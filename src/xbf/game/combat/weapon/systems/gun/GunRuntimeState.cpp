#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"

#include "xbf/api/PreciseClock.h"

#include <utility>

namespace xbf::game {

GunRuntimeState::GunPlayerState const* GunRuntimeState::find(PlayerId playerId) const {
    auto it = mPlayers.find(playerId);
    return it == mPlayers.end() ? nullptr : &it->second;
}

// Fire
void GunRuntimeState::setFullAutoTask(PlayerId playerId, TaskId taskId, bool untilDone) {
    stopFiring(playerId);
    auto& state          = mPlayers[playerId];
    state.fullAutoTaskId = taskId;
    state.fireUntilDone  = untilDone;
}

bool GunRuntimeState::hasFullAutoTask(PlayerId playerId) const {
    auto const* state = find(playerId);
    return state && state->fullAutoTaskId != kNoTask;
}

void GunRuntimeState::stopFiring(PlayerId playerId) {
    auto& state = mPlayers[playerId];
    preciseClock::scheduler().clearRun(std::exchange(state.fullAutoTaskId, kNoTask));
    state.fireUntilDone = false;
}

void GunRuntimeState::releaseTrigger(PlayerId playerId) {
    if (!mPlayers[playerId].fireUntilDone) stopFiring(playerId);
}

void GunRuntimeState::setPendingReleaseFire(PlayerId playerId, std::shared_ptr<GunActor> actor, TaskId scopeTask) {
    clearPendingReleaseFire(playerId);
    mPlayers[playerId].pendingReleaseFire = {std::move(actor), preciseClock::nowMs(), scopeTask};
}

bool GunRuntimeState::hasPendingReleaseFire(PlayerId playerId, GunActor const& gun) const {
    auto const* state = find(playerId);
    return state && state->pendingReleaseFire.gun.get() == &gun;
}

void GunRuntimeState::clearPendingReleaseFire(PlayerId playerId) { consumePendingReleaseFire(playerId); }

GunRuntimeState::ReleaseFire GunRuntimeState::consumePendingReleaseFire(PlayerId playerId) {
    auto pending = std::exchange(mPlayers[playerId].pendingReleaseFire, {});
    preciseClock::scheduler().clearRun(pending.scopeTask);
    return pending;
}

// Reload
bool GunRuntimeState::isReloading(PlayerId playerId) const {
    auto const* state = find(playerId);
    return state && state->reloadSession.has_value();
}

ReloadSession const* GunRuntimeState::reloadSession(PlayerId playerId) const {
    auto const* state = find(playerId);
    return state && state->reloadSession ? &*state->reloadSession : nullptr;
}

void GunRuntimeState::setPendingReload(PlayerId playerId, TaskId taskId) {
    auto& state = mPlayers[playerId];
    preciseClock::scheduler().clearRun(std::exchange(state.pendingReloadTaskId, taskId));
}

void GunRuntimeState::setReloadSession(PlayerId playerId, ReloadSession session) {
    cancelReload(playerId);
    mPlayers[playerId].reloadSession = std::move(session);
}

std::optional<ReloadSession> GunRuntimeState::cancelReload(PlayerId playerId) {
    setPendingReload(playerId, kNoTask);
    auto session = completeReload(playerId);
    if (session) preciseClock::scheduler().clearRun(session->timeoutTaskId);
    return session;
}

std::optional<ReloadSession> GunRuntimeState::completeReload(PlayerId playerId) {
    auto session = std::exchange(mPlayers[playerId].reloadSession, std::nullopt);
    if (session) scheduler().clearRun(session->progressTaskId);
    return session;
}

void GunRuntimeState::cleanupPlayer(PlayerId playerId) {
    stopFiring(playerId);
    clearPendingReleaseFire(playerId);
    cancelReload(playerId);
    mPlayers.erase(playerId);
}

GunRuntimeState& gunRuntimeState() {
    static GunRuntimeState state;
    return state;
}

} // namespace xbf::game
