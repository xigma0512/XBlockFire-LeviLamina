#include "xbf/game/combat/weapon/systems/gun/GunRuntimeState.h"

#include "xbf/api/PreciseClock.h"

#include <utility>

namespace xbf::game {

GunRuntimeState::GunPlayerState const* GunRuntimeState::find(PlayerId playerId) const {
    auto it = mPlayers.find(playerId);
    return it == mPlayers.end() ? nullptr : &it->second;
}

// Fire
bool GunRuntimeState::isFireCoolingDown(PlayerId playerId) const { return fireCooldownLeft(playerId) > 0; }

int GunRuntimeState::fireCooldownLeft(PlayerId playerId) const {
    auto const* state = find(playerId);
    auto        now   = preciseClock::scheduler().currentTick();
    return state && state->fireReadyAt > now ? (int)(state->fireReadyAt - now) : 0;
}

void GunRuntimeState::startFireCooldown(PlayerId playerId, int steps) {
    mPlayers[playerId].fireReadyAt = preciseClock::scheduler().currentTick() + (std::uint64_t)steps;
}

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

void GunRuntimeState::setPendingReleaseFire(PlayerId playerId, std::shared_ptr<GunActor> actor) {
    mPlayers[playerId].pendingReleaseFire = std::move(actor);
}

void GunRuntimeState::clearPendingReleaseFire(PlayerId playerId) { mPlayers[playerId].pendingReleaseFire.reset(); }

std::shared_ptr<GunActor> GunRuntimeState::consumePendingReleaseFire(PlayerId playerId) {
    return std::exchange(mPlayers[playerId].pendingReleaseFire, nullptr);
}

// Reload
void GunRuntimeState::setReloadSession(PlayerId playerId, ReloadSession session) {
    cancelReload(playerId);
    mPlayers[playerId].reloadSession = std::move(session);
}

std::optional<ReloadSession> GunRuntimeState::cancelReload(PlayerId playerId) {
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
    cancelReload(playerId);
    mPlayers.erase(playerId);
}

GunRuntimeState& gunRuntimeState() {
    static GunRuntimeState state;
    return state;
}

} // namespace xbf::game
