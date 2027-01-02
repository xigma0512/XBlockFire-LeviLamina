#pragma once

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/phase/IPhaseHandler.h"

#include <memory>

namespace xbf::game {

//  updatePhase(): request is DROPPED while a transition is running. Timeline: next tick on_exit(), and
//  gameEvents::returningToLobby when an idle phase follows; 5 ticks without a running phase, then on_entry() and
//  on_running() every tick.
// The phases of one room.
class PhaseRunner {
public:
    explicit PhaseRunner(Room& room) : mRoom(room) {}
    PhaseRunner(PhaseRunner const&)            = delete;
    PhaseRunner& operator=(PhaseRunner const&) = delete;

    // Creates the BlankPhase (on_entry) and starts the per-tick runner.
    void init();
    void shutdown();

    // A null phase is ignored (and does not start a transition).
    void updatePhase(std::unique_ptr<IPhaseHandler> newPhase);

    // Current phase (the old one stays current during the transition gap). Never null after init().
    IPhaseHandler&     getPhase();
    [[nodiscard]] bool isPhaseTransitioning() const { return mTransitioning; }

    // No match running: idle (waiting for players) or blank phase.
    bool inLobby();
    // Not in the lobby, and not on the way there after a match.
    bool matchRunning();

private:
    void ensure();
    void startRunner();
    void stopRunner();
    void enter(std::shared_ptr<IPhaseHandler> const& next);
    void leave(std::shared_ptr<IPhaseHandler> const& next);

    Room&                          mRoom;
    std::shared_ptr<IPhaseHandler> mPhase;
    TaskId                         mTask          = kNoTask;
    bool                           mTransitioning = false;
    int                            mRun           = 0; // counts shutdown(): tasks of before it do nothing
};

} // namespace xbf::game
