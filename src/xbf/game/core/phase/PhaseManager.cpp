#include "xbf/game/core/phase/PhaseManager.h"

#include "xbf/api/Scheduler.h"
#include "xbf/game/core/phase/BlankPhaseHandler.h"
#include "xbf/game/ui/hud/components/TopBar.h"
#include "xbf/game/ui/hud/drivers/HudDriver.h"

namespace xbf::game::PhaseManager {

namespace {
std::shared_ptr<IPhaseHandler> phaseHandler;
TaskId                         taskId         = kNoTask;
bool                           isTransitioning = false;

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
    scheduler().run([next] {
        phaseHandler->on_exit();
        scheduler().clearRun(taskId);
        taskId = kNoTask;

        // Back to the lobby: nothing of the match stays on the screen. Between the phases of a match it does (no flicker).
        if (next->phaseId().ends_with(".idle")) {
            HudDriver::clearTitle(TopBar::CATEGORY);
            HudDriver::clearSidebar();
        }

        scheduler().runTimeout(
            [next] {
                phaseHandler = next;
                phaseHandler->on_entry();
                startRunner();
                isTransitioning = false;
            },
            5
        );
    });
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
