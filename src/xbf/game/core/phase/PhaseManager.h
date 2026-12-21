#pragma once

#include "xbf/game/core/phase/IPhaseHandler.h"

#include <memory>

namespace xbf::game {

// modules/core/gamephase/PhaseManager.ts
//  updatePhase(): request is DROPPED while a transition is running. Timeline: next tick on_exit() + clear
//  sidebar, 5 ticks without a running phase, then on_entry() and on_running() every tick.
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

} // namespace PhaseManager

} // namespace xbf::game
