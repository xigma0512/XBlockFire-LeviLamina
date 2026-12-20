#pragma once

#include "xbf/game/core/c4/C4PhaseHooks.h"
#include "xbf/game/core/c4/IC4StateHandler.h"

#include <memory>

namespace xbf::game {

// modules/core/c4state/C4Manager.ts: the single global C4 state machine.
//  - The initial Idle state's on_entry runs on the next tick; on_running runs every tick of the active state.
//  - updateState(): old.on_exit(), stop old per-tick task, new.on_entry() (synchronous), new per-tick task
//    (first on_running one tick later).
// Replaced handlers are kept alive until the next tick, so updateState() is safe to call from inside the
// current handler's on_running() or event listeners.
//
// Accessors for BombPlantMode::onAlliesMarkerUpdate (dropped-C4 marker): getHandler().stateTag() == C4StateEnum::Dropped
// and getHandler().entityId() -> xbf::findActor().
namespace C4Manager {

// Creates the Idle state (the TS constructor). Must run before the first updateState().
void init();
void shutdown();

void updateState(std::unique_ptr<IC4StateHandler> newState);
IC4StateHandler& getHandler();

} // namespace C4Manager

// Convenience for callers resetting the C4 (Idle phases): C4Manager.updateState(new C4IdleState()).
void resetC4ToIdle();

} // namespace xbf::game
