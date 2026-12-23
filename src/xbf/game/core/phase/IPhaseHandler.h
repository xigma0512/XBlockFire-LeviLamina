#pragma once

#include <string_view>

namespace xbf::game {

// PhaseManager calls the lifecycle methods. A phase with something on the screen emits gameEvents::phaseTicked every tick;
// ui/hud/Hud chooses the view by the phase id.
class IPhaseHandler {
public:
    virtual ~IPhaseHandler() = default;

    [[nodiscard]] virtual std::string_view phaseId() const     = 0; // e.g. "bombplant.idle"
    [[nodiscard]] virtual int              currentTick() const = 0; // remaining ticks, -1 when not timed

    virtual void on_entry()   = 0;
    virtual void on_running() = 0; // once per tick while active
    virtual void on_exit()    = 0;
};

} // namespace xbf::game
