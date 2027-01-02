#include "xbf/game/core/c4/C4Machine.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Events.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/core/Hotbar.h"
#include "xbf/game/core/c4/states/Dropped.h"
#include "xbf/game/core/c4/states/Idle.h"
#include "xbf/game/core/Room.h"
#include "xbf/game/core/phase/bombplant/BombPlantPhaseEnum.h"
#include "xbf/game/event/GameEvents.h"
#include "xbf/game/player/MemberManager.h"
#include "xbf/game/settings/Ids.h"
#include "xbf/game/util/FormatCode.h"
#include "xbf/game/util/Lang.h"
#include "xbf/game/util/Property.h"

#include "mc/world/actor/player/Player.h"

#include <string>
#include <vector>

namespace xbf::game {

namespace {

// Where the player has it. Not the picture in the hand of somebody who watches the carrier.
std::optional<int> slotOfC4(Player& player) {
    auto slot = findItem(player, ItemIds::C4);
    if (slot && *slot != kNotInInventory && prop::isShownItem(getSlot(player, *slot))) return std::nullopt;
    return slot;
}

bool carriesC4(Player& player) { return slotOfC4(player).has_value(); }

} // namespace

void C4Machine::startRunning() {
    mTask = scheduler().runInterval([this] {
        if (!mHandler) return;
        auto handler = mHandler; // keep alive if on_running() swaps the state
        handler->on_running();
    });
}

void C4Machine::bury(std::shared_ptr<IC4StateHandler> handler) {
    mGraveyard.push_back(std::move(handler));
    if (mGraveyardTask == kNoTask) {
        mGraveyardTask = scheduler().run([this] {
            mGraveyardTask = kNoTask;
            mGraveyard.clear();
        });
    }
}

// Q drops only what is not locked in its slot, so the C4 can be moved, too. It goes back like the guns (GunSlotGuard).
void C4Machine::keepInSlot() {
    if (!mRoom.phases().matchRunning()) return;
    for (auto* player : allPlayers()) {
        if (&Rooms::of(*player) != &mRoom || !hasLivingBody(*player)) continue;
        auto slot = slotOfC4(*player);
        if (!slot || *slot == kNotInInventory || *slot == C4_SLOT) continue;
        ItemStack c4 = getSlot(*player, *slot), other = getSlot(*player, C4_SLOT);
        setSlot(*player, C4_SLOT, c4);
        setSlot(*player, *slot, other);
        if (selectedSlot(*player) == C4_SLOT) ItemRaise::itemChanged(*player);
    }
}

// The carrier disconnects: the C4 stays where they stood.
void C4Machine::dropFromLeaver(Player& player) {
    if (&Rooms::of(player) != &mRoom || !carriesC4(player)) return;
    clearItemType(player, ItemIds::C4); // it is saved with the player
    // Next tick: not at all when the server is stopping.
    scheduler().run([this, where = location(player), phase = std::string(mRoom.phases().getPhase().phaseId())] {
        if (!mHandler || !mRoom.phases().matchRunning()) return; // nor when the match has just been cleared away
        auto now = mRoom.phases().getPhase().phaseId();
        if (now != phase && now == BombPlantPhaseEnum::PreRoundStart) return; // the new round has handed out its own
        auto state = mHandler->stateTag();
        if (state == C4StateEnum::Idle || state == C4StateEnum::Planting)
            updateState(std::make_unique<C4DroppedState>(where));
    });
}

// Nothing to defuse unless the C4 is planted; C4PlantedState answers then.
void C4Machine::answerDefuser(events::ItemUse& ev) {
    if (typeOf(ev.item) != ItemIds::Defuser || prop::isShownItem(ev.item) || (mHandler && mHandler->stateTag() == C4StateEnum::Planted)) return;
    if (&Rooms::of(ev.player) != &mRoom) return;
    gameEvents::playerHint().emit({ev.player, cat(FC::Red, L::translate("c4.defuse.no_range")), 40});
}

void C4Machine::init() {
    if (!mLeaveSub) mLeaveSub = events::playerLeave().subscribe([this](Player& player) { dropFromLeaver(player); });
    if (!mItemUseSub) mItemUseSub = events::itemUse().subscribe([this](events::ItemUse& ev) { answerDefuser(ev); });
    if (!mTickSub) mTickSub = events::tick().subscribe([this] { keepInSlot(); });
    mHandler = std::make_shared<C4IdleState>();
    mHandler->attach(mRoom);
    auto initial = mHandler;
    scheduler().run([this, initial] {
        // It may have been replaced in the meantime; that state has already been entered.
        if (mHandler == initial) initial->on_entry();
    });
    startRunning();
}

void C4Machine::shutdown() {
    if (mLeaveSub) events::playerLeave().unsubscribe(mLeaveSub);
    if (mItemUseSub) events::itemUse().unsubscribe(mItemUseSub);
    if (mTickSub) events::tick().unsubscribe(mTickSub);
    mLeaveSub = mItemUseSub = mTickSub = 0;
    if (mTask != kNoTask) scheduler().clearRun(mTask);
    mTask = kNoTask;
    if (mGraveyardTask != kNoTask) scheduler().clearRun(mGraveyardTask);
    mGraveyardTask = kNoTask;
    mGraveyard.clear();
    if (mHandler) mHandler->on_exit();
    mHandler.reset();
}

void C4Machine::updateState(std::unique_ptr<IC4StateHandler> newState) {
    if (!newState) return;
    if (!mHandler) init(); // defensive: never reached when init() ran

    auto old = mHandler;
    old->on_exit();
    scheduler().clearRun(mTask);

    mHandler = std::move(newState);
    mHandler->attach(mRoom);
    bury(std::move(old));
    mHandler->on_entry();
    startRunning();
}

void C4Machine::dropFrom(Player& player, Vec3 const& place, std::optional<Vec3> const& spot) {
    if (!carriesC4(player)) return;
    clearItemType(player, ItemIds::C4);
    updateState(std::make_unique<C4DroppedState>(place, spot));
}

void C4Machine::dropFrom(Player& player) { dropFrom(player, location(player), std::nullopt); }

IC4StateHandler& C4Machine::getHandler() {
    if (!mHandler) init();
    return *mHandler;
}

Actor* C4Machine::entity() {
    // The small lobby has no C4. Asking (the x-ray does) must not start a state there: nothing would ever end it, and it
    // would listen for the C4 of the rooms in the same world.
    if (mRoom.id() == kLobbyRoom) return nullptr;
    auto  id    = getHandler().entityId();
    auto* actor = id ? findActor(*id) : nullptr;
    return actor && isValid(actor) ? actor : nullptr;
}

void C4Machine::reset() {
    // Also one that was thrown in this very tick: the new state would take it, seen at the end of the tick, for a throw.
    for (auto* item : actorsOfType(0, "minecraft:item")) {
        auto const* stack = droppedItemOf(*item);
        if (!stack || typeOf(*stack) != ItemIds::C4) continue;
        auto* thrower = c4ThrowerOf(*item);
        if (!thrower || &Rooms::of(*thrower) == &mRoom) removeEntity(*item);
    }
    updateState(std::make_unique<C4IdleState>());
}

bool C4Machine::carried() const {
    if (!mHandler) return true;
    auto state = mHandler->stateTag();
    return state == C4StateEnum::Idle || state == C4StateEnum::Planting;
}

bool C4Machine::owns(ActorId entity) const { return mHandler && mHandler->entityId() == entity; }

Player* c4ThrowerOf(Actor& item) {
    Vec3    loc     = location(item);
    Player* thrower = nullptr; // the nearest: it has just left their hand
    for (auto* room : Rooms::all()) {
        if (!room->c4().carried()) continue;
        for (auto* player : room->players({.team = TeamEnum::Attacker})) {
            if (!MemberManager::isFighting(*player) || dimensionOf(*player) != dimensionOf(item)) continue;
            if (!thrower || xbf::math::distance(headLocation(*player), loc) < xbf::math::distance(headLocation(*thrower), loc))
                thrower = player;
        }
    }
    return thrower && xbf::math::distance(headLocation(*thrower), loc) <= 2 ? thrower : nullptr;
}

} // namespace xbf::game
