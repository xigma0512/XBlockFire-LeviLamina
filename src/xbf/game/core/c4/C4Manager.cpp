#include "xbf/game/core/c4/C4Manager.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/c4/states/Dropped.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <string>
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
SubscriptionId                                gItemUseSub    = 0;
SubscriptionId                                gTickSub       = 0;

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

// Where the player has it. Not the picture in the hand of somebody who watches the carrier.
std::optional<int> slotOfC4(Player& player) {
    auto slot = findItem(player, ItemIds::C4);
    if (slot && *slot != kNotInInventory && prop::isShownItem(getSlot(player, *slot))) return std::nullopt;
    return slot;
}

bool carriesC4(Player& player) { return slotOfC4(player).has_value(); }

// Q drops only what is not locked in its slot, so the C4 can be moved, too. It goes back like the guns (GunSlotGuard).
void keepInSlot() {
    if (!gameroom().phases().matchRunning()) return;
    for (auto* player : allPlayers()) {
        if (!hasLivingBody(*player)) continue;
        auto slot = slotOfC4(*player);
        if (!slot || *slot == kNotInInventory || *slot == C4_SLOT) continue;
        ItemStack c4 = getSlot(*player, *slot), other = getSlot(*player, C4_SLOT);
        setSlot(*player, C4_SLOT, c4);
        setSlot(*player, *slot, other);
        if (selectedSlot(*player) == C4_SLOT) ItemRaise::itemChanged(*player);
    }
}

// The carrier disconnects: the C4 stays where they stood.
void dropFromLeaver(Player& player) {
    if (!carriesC4(player)) return;
    clearItemType(player, ItemIds::C4); // it is saved with the player
    // Next tick: not at all when the server is stopping.
    scheduler().run([where = location(player), phase = std::string(gameroom().phases().getPhase().phaseId())] {
        if (!gHandler || !gameroom().phases().matchRunning()) return; // nor when the match has just been cleared away
        auto now = gameroom().phases().getPhase().phaseId();
        if (now != phase && now == BombPlantPhaseEnum::PreRoundStart) return; // the new round has handed out its own
        auto state = gHandler->stateTag();
        if (state == C4StateEnum::Idle || state == C4StateEnum::Planting)
            updateState(std::make_unique<C4DroppedState>(where));
    });
}

// Nothing to defuse unless the C4 is planted; C4PlantedState answers then.
void answerDefuser(events::ItemUse& ev) {
    if (typeOf(ev.item) != ItemIds::Defuser || prop::isShownItem(ev.item) || (gHandler && gHandler->stateTag() == C4StateEnum::Planted)) return;
    gameEvents::playerHint().emit({ev.player, cat(FC::Red, L::translate("c4.defuse.no_range")), 40});
}

} // namespace

void init() {
    if (!gLeaveSub) gLeaveSub = events::playerLeave().subscribe(dropFromLeaver);
    if (!gItemUseSub) gItemUseSub = events::itemUse().subscribe(answerDefuser);
    if (!gTickSub) gTickSub = events::tick().subscribe(keepInSlot);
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
    if (gItemUseSub) events::itemUse().unsubscribe(gItemUseSub);
    if (gTickSub) events::tick().unsubscribe(gTickSub);
    gLeaveSub = gItemUseSub = gTickSub = 0;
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

void dropFrom(Player& player, Vec3 const& place, std::optional<Vec3> const& spot) {
    if (!carriesC4(player)) return;
    clearItemType(player, ItemIds::C4);
    updateState(std::make_unique<C4DroppedState>(place, spot));
}

void dropFrom(Player& player) { dropFrom(player, location(player), std::nullopt); }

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

void resetC4ToIdle() {
    // Also one that was thrown in this very tick: the new state would take it, seen at the end of the tick, for a throw.
    for (auto* entity : actorsOfType(0, "minecraft:item"))
        if (auto const* item = droppedItemOf(*entity); item && typeOf(*item) == ItemIds::C4) removeEntity(*entity);
    C4Manager::updateState(std::make_unique<C4IdleState>());
}

} // namespace xbf::game
