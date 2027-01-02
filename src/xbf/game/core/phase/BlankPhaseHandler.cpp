#include "xbf/game/core/phase/BlankPhaseHandler.h"

#include "xbf/game/core/Room.h"

namespace xbf::game {

void BlankPhase::on_running() {
    // room().phases().updatePhase ignores a null phase (no mode registered yet) so this never crashes.
    room().phases().updatePhase(room().activeMode().createIdlePhase());
}

} // namespace xbf::game
