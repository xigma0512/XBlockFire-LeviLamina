#include "xbf/game/event/GameEvents.h"

namespace xbf::game {

char const* toString(RoundEndReason reason) {
    switch (reason) {
    case RoundEndReason::Eliminated: return "eliminated";
    case RoundEndReason::TimeUp: return "time";
    case RoundEndReason::Exploded: return "exploded";
    case RoundEndReason::Defused: return "defused";
    case RoundEndReason::TeamLeft: return "left";
    case RoundEndReason::Unknown: break;
    }
    return "unknown";
}

} // namespace xbf::game

namespace xbf::game::gameEvents {

Signal<PlayerHurtEvent const&>& playerHurt() {
    static Signal<PlayerHurtEvent const&> s;
    return s;
}

Signal<PlayerDiedEvent const&>& playerDied() {
    static Signal<PlayerDiedEvent const&> s;
    return s;
}

Signal<DeathCountedEvent const&>& deathCounted() {
    static Signal<DeathCountedEvent const&> s;
    return s;
}

Signal<KillConfirmedEvent const&>& killConfirmed() {
    static Signal<KillConfirmedEvent const&> s;
    return s;
}

Signal<RoomId>& phaseTicked() {
    static Signal<RoomId> s;
    return s;
}

Signal<RoomId>& roundStarted() {
    static Signal<RoomId> s;
    return s;
}

Signal<Player&>& c4Planted() {
    static Signal<Player&> s;
    return s;
}

Signal<Player&>& c4Defused() {
    static Signal<Player&> s;
    return s;
}

Signal<RoundDecidedEvent const&>& roundDecided() {
    static Signal<RoundDecidedEvent const&> s;
    return s;
}

Signal<MatchFinishedEvent const&>& matchFinished() {
    static Signal<MatchFinishedEvent const&> s;
    return s;
}

Signal<RoomId>& matchStopped() {
    static Signal<RoomId> s;
    return s;
}

Signal<RoomId>& returningToLobby() {
    static Signal<RoomId> s;
    return s;
}

Signal<MatchNoticeEvent const&>& matchNotice() {
    static Signal<MatchNoticeEvent const&> s;
    return s;
}

Signal<PlayerHintEvent const&>& playerHint() {
    static Signal<PlayerHintEvent const&> s;
    return s;
}

Signal<ItemWaitEvent const&>& itemWait() {
    static Signal<ItemWaitEvent const&> s;
    return s;
}

Signal<Player&>& leavingRoom() {
    static Signal<Player&> s;
    return s;
}
Signal<Player&>& loudShot() {
    static Signal<Player&> s;
    return s;
}

Signal<Player&, bool>& crosshairChanged() {
    static Signal<Player&, bool> s;
    return s;
}

Signal<Player&, bool>& scopeChanged() {
    static Signal<Player&, bool> s;
    return s;
}

Signal<Player&>& adminMenuRequested() {
    static Signal<Player&> signal;
    return signal;
}

Signal<Player&>& roomListRequested() {
    static Signal<Player&> signal;
    return signal;
}

Signal<RoomId>& mapVoteOpened() {
    static Signal<RoomId> signal;
    return signal;
}

Signal<RoomId>& mapVoteClosed() {
    static Signal<RoomId> signal;
    return signal;
}

} // namespace xbf::game::gameEvents
