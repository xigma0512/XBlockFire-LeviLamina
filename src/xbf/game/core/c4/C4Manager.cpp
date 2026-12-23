#include "xbf/game/core/c4/C4Manager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/core/c4/states/Dropped.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/phase/PhaseManager.h"

#include "mc/world/actor/player/Player.h"

#include <vector>

namespace xbf::game {

namespace C4Manager {

namespace {

std::shared_ptr<IC4StateHandler> gHandler;
TaskId                           gTaskId = kNoTask;
// Handlers replaced this tick: destroyed one tick later (they may still be on the call stack).
std::vector<std::shared_ptr<IC4StateHandler>> gGraveyard;
TaskId                                        gGraveyardTask = kNoTask;
SubscriptionId                                gLeaveSub      = 0;

constexpr const char* C4_ITEM_ID = "xblockfire:c4";

void startRunning() {
    gTaskId = scheduler().runInterval([] {
        if (!gHandler) return;
        auto handler = gHandler; // keep alive if on_running() swaps the state
        handler->on_running();
    });
}

void bury(std::shared_ptr<IC4StateHandler> handler) {
    gGraveyard.push_back(std::move(handler));
    if (gGraveyardTask == kNoTask) {
        gGraveyardTask = scheduler().run([] {
            gGraveyardTask = kNoTask;
            gGraveyard.clear();
        });
    }
}

// The carrier disconnects: the C4 stays where they stood.
void dropFromLeaver(Player& player) {
    if (!findItem(player, C4_ITEM_ID)) return;
    clearItemType(player, C4_ITEM_ID); // it is saved with the player
    // Next tick: not at all when the server is stopping.
    scheduler().run([where = location(player)] {
        if (!gHandler || PhaseManager::inLobby()) return;
        auto state = gHandler->stateTag();
        if (state == C4StateEnum::Idle || state == C4StateEnum::Planting)
            updateState(std::make_unique<C4DroppedState>(where));
    });
}

} // namespace

void init() {
    if (!gLeaveSub) gLeaveSub = events::playerLeave().subscribe(dropFromLeaver);
    gHandler = std::make_shared<C4IdleState>();
    auto initial = gHandler;
    scheduler().run([initial] {
        // It may have been replaced in the meantime; that state has already been entered.
        if (gHandler == initial) initial->on_entry();
    });
    startRunning();
}

void shutdown() {
    if (gLeaveSub) events::playerLeave().unsubscribe(gLeaveSub);
    gLeaveSub = 0;
    if (gTaskId != kNoTask) scheduler().clearRun(gTaskId);
    gTaskId = kNoTask;
    if (gGraveyardTask != kNoTask) scheduler().clearRun(gGraveyardTask);
    gGraveyardTask = kNoTask;
    gGraveyard.clear();
    if (gHandler) gHandler->on_exit();
    gHandler.reset();
}

void updateState(std::unique_ptr<IC4StateHandler> newState) {
    if (!newState) return;
    if (!gHandler) init(); // defensive: never reached when init() ran

    auto old = gHandler;
    old->on_exit();
    scheduler().clearRun(gTaskId);

    gHandler = std::move(newState);
    bury(std::move(old));
    gHandler->on_entry();
    startRunning();
}

IC4StateHandler& getHandler() {
    if (!gHandler) init();
    return *gHandler;
}

Actor* entity() {
    auto  id    = getHandler().entityId();
    auto* actor = id ? findActor(*id) : nullptr;
    return actor && isValid(actor) ? actor : nullptr;
}

} // namespace C4Manager

void resetC4ToIdle() { C4Manager::updateState(std::make_unique<C4IdleState>()); }

} // namespace xbf::game
