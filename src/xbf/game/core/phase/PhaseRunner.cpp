#include "xbf/game/core/phase/PhaseRunner.h"

#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/BlankPhaseHandler.h"
#include "xbf/game/event/GameEvents.h"

namespace xbf::game {

namespace {
// What has to happen however the block is left. A fault in a phase gets past the transition to whoever called the tick; without
// this no phase could begin any more.
template <class F>
struct AtExit {
    F run;
    ~AtExit() { run(); }
};
} // namespace

void PhaseRunner::ensure() {
    if (mPhase) return;
    mPhase = std::make_shared<BlankPhase>();
    mPhase->attach(mRoom);
}

void PhaseRunner::startRunner() {
    mTask = scheduler().runInterval(
        [this] {
            if (mTransitioning) return;
            auto handler = mPhase; // keep alive during the call
            handler->on_running();
        },
        1
    );
}

void PhaseRunner::stopRunner() {
    scheduler().clearRun(mTask);
    mTask = kNoTask;
}

// The second step of a transition.
void PhaseRunner::enter(std::shared_ptr<IPhaseHandler> const& next) {
    mPhase = next;
    AtExit finish{[this] {
        startRunner();
        mTransitioning = false;
    }};
    mPhase->on_entry();
}

// The first step.
void PhaseRunner::leave(std::shared_ptr<IPhaseHandler> const& next) {
    bool const   toLobby = next->phaseId().ends_with(".idle");
    bool         left    = false; // on_exit() has come back
    RoomId const id      = mRoom.id();

    // In this order when the block is left: destroyed from the last to the first.
    AtExit schedule{[this, &next] { scheduler().runTimeout([this, next, run = mRun] { if (run == mRun) enter(next); }, 5); }};
    AtExit stop{[this, &left, toLobby, id] {
        if (left) return;
        stopRunner();
        // As a task: a second fault while the first is on its way out would end the server.
        if (toLobby) scheduler().run([id] { gameEvents::returningToLobby().emit(id); });
    }};

    mPhase->on_exit();
    left = true;
    stopRunner();
    if (toLobby) gameEvents::returningToLobby().emit(id);
}

void PhaseRunner::init() {
    mPhase.reset();
    ensure();
    mPhase->on_entry();
    mTransitioning = false;
    startRunner();
}

void PhaseRunner::shutdown() {
    if (mTask != kNoTask) scheduler().clearRun(mTask);
    mTask = kNoTask;
    mPhase.reset();
    mTransitioning = false;
    ++mRun;
}

void PhaseRunner::updatePhase(std::unique_ptr<IPhaseHandler> newPhase) {
    if (!newPhase) return;
    ensure();
    if (mTransitioning) return;
    mTransitioning = true;

    std::shared_ptr<IPhaseHandler> next = std::move(newPhase);
    next->attach(mRoom);
    scheduler().run([this, next, run = mRun] { if (run == mRun) leave(next); });
}

IPhaseHandler& PhaseRunner::getPhase() {
    ensure();
    return *mPhase;
}

bool PhaseRunner::inLobby() {
    auto id = getPhase().phaseId();
    return id.ends_with(".idle") || id == "blank";
}

bool PhaseRunner::matchRunning() { return !inLobby() && !(mTransitioning && getPhase().phaseId().ends_with(".gameover")); }

} // namespace xbf::game
