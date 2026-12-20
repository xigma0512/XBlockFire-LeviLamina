#include "xbf/game/event/GameEvents.h"

namespace xbf::game::gameEvents {

Signal<PlayerDiedEvent const&>& playerDied() {
    static Signal<PlayerDiedEvent const&> s;
    return s;
}

Signal<GunFiredEvent const&>& gunFired() {
    static Signal<GunFiredEvent const&> s;
    return s;
}

} // namespace xbf::game::gameEvents
