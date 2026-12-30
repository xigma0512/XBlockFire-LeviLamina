#include "xbf/game/core/phase/PhaseManager.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/phase/BlankPhaseHandler.h"
#include "xbf/game/event/GameEvents.h"

namespace xbf::game::PhaseManager {

namespace {
std::shared_ptr<IPhaseHandler> phaseHandler;
TaskId                         taskId         = kNoTask;
bool                           isTransitioning = false;

// What has to happen however the block is left. A fault in a phase gets past the transition to whoever called the tick; without
// this no phase could begin any more.
template <class F>
struct AtExit {
    F run;
    ~AtExit() { run(); }
};

void ensure() {
    if (!phaseHandler) phaseHandler = std::make_shared<BlankPhase>();
}

void startRunner() {
    taskId = scheduler().runInterval(
        [] {
            if (isTransitioning) return;
            auto handler = phaseHandler; // keep alive during the call
            handler->on_running();
        },
        1
    );
}

void stopRunner() {
    scheduler().clearRun(taskId);
    taskId = kNoTask;
}

// The second step of a transition.
void enter(std::shared_ptr<IPhaseHandler> const& next) {
    phaseHandler = next;
    AtExit finish{[] {
        startRunner();
        isTransitioning = false;
    }};
    phaseHandler->on_entry();
}

// The first step.
void leave(std::shared_ptr<IPhaseHandler> const& next) {
    bool const toLobby = next->phaseId().ends_with(".idle");
    bool       left    = false; // on_exit() has come back

    // In this order when the block is left: destroyed from the last to the first.
    AtExit schedule{[&next] { scheduler().runTimeout([next] { enter(next); }, 5); }};
    AtExit stop{[&left, toLobby] {
        if (left) return;
        stopRunner();
        // As a task: a second fault while the first is on its way out would end the server.
        if (toLobby) scheduler().run([] { gameEvents::returningToLobby().emit(); });
    }};

    phaseHandler->on_exit();
    left = true;
    stopRunner();
    if (toLobby) gameEvents::returningToLobby().emit();
}
} // namespace

void init() {
    phaseHandler = std::make_shared<BlankPhase>();
    phaseHandler->on_entry();
    isTransitioning = false;
    startRunner();
}

void shutdown() {
    if (taskId != kNoTask) scheduler().clearRun(taskId);
    taskId = kNoTask;
    phaseHandler.reset();
    isTransitioning = false;
}

void updatePhase(std::unique_ptr<IPhaseHandler> newPhase) {
    if (!newPhase) return;
    ensure();
    if (isTransitioning) return;
    isTransitioning = true;

    std::shared_ptr<IPhaseHandler> next = std::move(newPhase);
    scheduler().run([next] { leave(next); });
}

IPhaseHandler& getPhase() {
    ensure();
    return *phaseHandler;
}

bool isPhaseTransitioning() { return isTransitioning; }

bool inLobby() {
    auto id = getPhase().phaseId();
    return id.ends_with(".idle") || id == "blank";
}

bool matchRunning() { return !inLobby() && !(isTransitioning && getPhase().phaseId().ends_with(".gameover")); }

} // namespace xbf::game::PhaseManager
