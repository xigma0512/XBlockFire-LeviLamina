#pragma once

#include "xbf/api/Server.h"
#include "xbf/game/core/c4/C4StateEnum.h"

#include <optional>

namespace xbf::game {

// Somebody is planting or defusing.
struct C4Work {
    PlayerId player;
    int      ticksLeft;
    int      ticksTotal;
};

class Room;

class IC4StateHandler {
public:
    virtual ~IC4StateHandler() = default;

    [[nodiscard]] virtual C4StateEnum stateTag() const = 0;
    // Planted / Dropped: id of the C4 world entity (resolve with xbf::findActor, may be gone). Others: nullopt.
    [[nodiscard]] virtual std::optional<ActorId> entityId() const { return std::nullopt; }

    [[nodiscard]] virtual std::optional<C4Work> work() const { return std::nullopt; }

    // The room whose C4 it is; before on_entry().
    virtual void attach(Room& room) { mRoom = &room; }

    virtual void on_entry()   = 0;
    virtual void on_running() = 0; // every tick while the state is active
    virtual void on_exit()    = 0;

protected:
    [[nodiscard]] Room& room() const { return *mRoom; }

private:
    Room* mRoom = nullptr;
};

} // namespace xbf::game
