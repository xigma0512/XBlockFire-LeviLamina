#pragma once

#include <string_view>

namespace xbf::game {

class Room;

// PhaseRunner calls the lifecycle methods. A phase with something on the screen emits gameEvents::phaseTicked every tick;
// ui/hud/Hud chooses the view by the phase id.
class IPhaseHandler {
public:
    virtual ~IPhaseHandler() = default;

    [[nodiscard]] virtual std::string_view phaseId() const     = 0; // e.g. "bombplant.idle"
    [[nodiscard]] virtual int              currentTick() const = 0; // remaining ticks, -1 when not timed

    // The room it is the phase of, before anything else is called. A phase as long as the rules of the room say reads them here.
    virtual void attach(Room& room) { mRoom = &room; }

    virtual void on_entry()   = 0;
    virtual void on_running() = 0; // once per tick while active
    virtual void on_exit()    = 0;

protected:
    [[nodiscard]] Room& room() const { return *mRoom; }

private:
    Room* mRoom = nullptr;
};

} // namespace xbf::game
