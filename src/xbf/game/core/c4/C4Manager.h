#pragma once

#include "xbf/game/core/c4/IC4StateHandler.h"

#include "mc/deps/core/math/Vec3.h"

#include <memory>
#include <optional>

namespace xbf::game {

// The single global C4 state machine.
//  - The initial Idle state's on_entry runs on the next tick; on_running runs every tick of the active state.
//  - updateState(): old.on_exit(), stop old per-tick task, new.on_entry() (synchronous), new per-tick task
//    (first on_running one tick later).
// Replaced handlers are kept alive until the next tick, so updateState() is safe to call from inside the
// current handler's on_running() or event listeners.
namespace C4Manager {

// Creates the Idle state. Must run before the first updateState().
void init();
void shutdown();

void updateState(std::unique_ptr<IC4StateHandler> newState);
IC4StateHandler& getHandler();
// The carrier leaves the fight: the C4 stays where they stand. Nothing when the player does not carry it.
void dropFrom(Player& player);
// The same for somebody who died at `place`: it is thrown from there to `spot` (DropScatter.h).
void dropFrom(Player& player, Vec3 const& place, std::optional<Vec3> const& spot);
// The dropped or planted C4; nullptr while it is carried.
Actor* entity();

} // namespace C4Manager

// Removes the C4 from the world.
void resetC4ToIdle();

} // namespace xbf::game
