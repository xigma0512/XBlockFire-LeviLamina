#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"

#include <memory>

namespace xbf::game {

//  updatePhase(): request is DROPPED while a transition is running. Timeline: next tick on_exit(), and
//  gameEvents::returningToLobby when an idle phase follows; 5 ticks without a running phase, then on_entry() and
//  on_running() every tick.
namespace PhaseManager {

// Creates the BlankPhase (on_entry) and starts the per-tick runner.
void init();
void shutdown();

// A null phase is ignored (and does not start a transition).
void updatePhase(std::unique_ptr<IPhaseHandler> newPhase);

// Current phase (the old one stays current during the transition gap). Never null after init().
IPhaseHandler& getPhase();
bool           isPhaseTransitioning();

// No match running: idle (waiting for players) or blank phase.
bool inLobby();
// Not in the lobby, and not on the way there after a match.
bool matchRunning();

} // namespace PhaseManager

} // namespace xbf::game
