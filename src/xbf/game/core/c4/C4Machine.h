#pragma once

#include "xbf/api/Events.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

#include "mc/deps/core/math/Vec3.h"

#include <memory>
#include <optional>
#include <vector>

namespace xbf::game {

class Room;

// The C4 state machine of one room.
//  - The initial Idle state's on_entry runs on the next tick; on_running runs every tick of the active state.
//  - updateState(): old.on_exit(), stop old per-tick task, new.on_entry() (synchronous), new per-tick task
//    (first on_running one tick later).
// Replaced handlers are kept alive until the next tick, so updateState() is safe to call from inside the
// current handler's on_running() or event listeners.
class C4Machine {
public:
    explicit C4Machine(Room& room) : mRoom(room) {}
    C4Machine(C4Machine const&)            = delete;
    C4Machine& operator=(C4Machine const&) = delete;

    // Creates the Idle state. Must run before the first updateState().
    void init();
    void shutdown();

    void             updateState(std::unique_ptr<IC4StateHandler> newState);
    IC4StateHandler& getHandler();
    // The carrier leaves the fight: the C4 stays where they stand. Nothing when the player does not carry it.
    void dropFrom(Player& player);
    // The same for somebody who died at `place`: it is thrown from there to `spot` (DropScatter.h).
    void dropFrom(Player& player, Vec3 const& place, std::optional<Vec3> const& spot);
    // The dropped or planted C4; nullptr while it is carried.
    Actor* entity();
    // Removes the C4 from the world.
    void reset();

    // Somebody of the room may have it in the inventory.
    [[nodiscard]] bool carried() const;
    // The entity is the dropped or planted C4 of this room.
    [[nodiscard]] bool owns(ActorId entity) const;

private:
    void startRunning();
    void bury(std::shared_ptr<IC4StateHandler> handler);
    void keepInSlot();
    void dropFromLeaver(Player& player);
    void answerDefuser(events::ItemUse& ev);

    Room&                            mRoom;
    std::shared_ptr<IC4StateHandler> mHandler;
    TaskId                           mTask = kNoTask;
    // Handlers replaced this tick: destroyed one tick later (they may still be on the call stack).
    std::vector<std::shared_ptr<IC4StateHandler>> mGraveyard;
    TaskId                                        mGraveyardTask = kNoTask;
    SubscriptionId                                mLeaveSub      = 0;
    SubscriptionId                                mItemUseSub    = 0;
    SubscriptionId                                mTickSub       = 0;
};

// Who has just thrown this C4 item: the nearest attacker of a room where it is carried; nullptr when none is near.
Player* c4ThrowerOf(Actor& item);

} // namespace xbf::game
