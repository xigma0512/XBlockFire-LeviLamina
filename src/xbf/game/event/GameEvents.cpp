#include "xbf/game/event/GameEvents.h"

namespace xbf::game::gameEvents {

Signal<PlayerDiedEvent const&>& playerDied() {
    static Signal<PlayerDiedEvent const&> s;
    return s;
}

Signal<DeathCountedEvent const&>& deathCounted() {
    static Signal<DeathCountedEvent const&> s;
    return s;
}

Signal<>& phaseTicked() {
    static Signal<> s;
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

Signal<>& matchStopped() {
    static Signal<> s;
    return s;
}

Signal<>& returningToLobby() {
    static Signal<> s;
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

Signal<Player&, bool>& scopeChanged() {
    static Signal<Player&, bool> s;
    return s;
}

} // namespace xbf::game::gameEvents
