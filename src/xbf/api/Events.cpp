#include "xbf/api/Events.h"

#include "xbf/api/Actors.h"
#include "xbf/api/ChunkLoading.h"
#include "xbf/api/Items.h"
#include "xbf/api/Performance.h"
#include "xbf/api/PreciseClock.h"
#include "xbf/api/Scheduler.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/player/PlayerAttackEvent.h"
#include "ll/api/event/player/PlayerChatEvent.h"
#include "ll/api/event/player/PlayerDieEvent.h"
#include "ll/api/event/player/PlayerDisconnectEvent.h"
#include "ll/api/event/player/PlayerInteractBlockEvent.h"
#include "ll/api/event/player/PlayerJoinEvent.h"
#include "ll/api/event/player/PlayerPickUpItemEvent.h"
#include "ll/api/event/player/PlayerUseItemEvent.h"
#include "ll/api/event/world/ServerLevelTickEvent.h"
#include "ll/api/io/Logger.h"
#include "ll/api/utils/ErrorUtils.h"
#include "ll/api/memory/Hook.h"

#include "mc/entity/components_json_legacy/ProjectileComponent.h"
#include "mc/network/NetworkIdentifier.h"
#include "mc/network/ServerNetworkHandler.h"
#include "mc/network/connection/DisconnectFailReason.h"
#include "mc/network/connection/DisconnectionStage.h"
#include "mc/network/packet/InventoryTransactionPacket.h"
#include "mc/network/packet/ItemStackRequestPacket.h"
#include "mc/network/packet/MobEquipmentPacket.h"
#include "mc/network/packet/PlayerActionPacket.h"
#include "mc/network/packet/PlayerAuthInputPacket.h"
#include "mc/server/ServerPlayer.h"
#include "mc/world/actor/Actor.h"
#include "mc/world/actor/ActorDamageSource.h"
#include "mc/world/actor/ActorSwingSource.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/actor/player/PlayerItemInUse.h"
#include "mc/world/inventory/transaction/ItemUseInventoryTransaction.h"
#include "mc/world/inventory/transaction/ItemUseOnActorInventoryTransaction.h"
#include "mc/world/Minecraft.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/block/actor/BlockActor.h"
#include "mc/world/level/block/actor/BlockActorType.h"
#include "mc/world/phys/HitResult.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace xbf::events {

#define XBF_SIGNAL(name, ...)                                                                                          \
    Signal<__VA_ARGS__>& name() {                                                                                      \
        static Signal<__VA_ARGS__> s;                                                                                  \
        return s;                                                                                                      \
    }

XBF_SIGNAL(itemUse, ItemUse&)
XBF_SIGNAL(useButton, Player&)
XBF_SIGNAL(blockUse, BlockUse&)
XBF_SIGNAL(playerChat, PlayerChat&)
XBF_SIGNAL(authInput, Player&, Vec2 const&)
XBF_SIGNAL(playerJump, Player&)
XBF_SIGNAL(itemReleaseUse, Player&, ItemStack const&, int)
XBF_SIGNAL(itemStopUse, Player&, ItemStack const&, int)
XBF_SIGNAL(itemCompleteUse, Player&, ItemStack const&, int)
XBF_SIGNAL(playerJoin, Player&)
XBF_SIGNAL(playerLeave, Player&)
XBF_SIGNAL(playerDie, Player&, Actor*)
XBF_SIGNAL(playerAttack, Player&, Actor&)
XBF_SIGNAL(leftClick, Player&)
XBF_SIGNAL(actorSpawn, Actor&)
XBF_SIGNAL(actorRemoved, ActorId, std::string const&)
XBF_SIGNAL(hotbarSlotChange, Player&, int, int)
XBF_SIGNAL(playerPropertyChange, Player&, std::string const&, std::string const&, std::string const&)
XBF_SIGNAL(tick)
XBF_SIGNAL(worldLoad)

#undef XBF_SIGNAL

namespace {

std::atomic<bool>         gInstalled = false; // the tick does nothing while false
ProjectileHitBlockHandler gProjectileHandler;
PlayerDropHandler         gDropHandler;
PlayerPickUpHandler       gPickUpHandler;
PlayerSwingHandler        gSwingHandler;
std::vector<std::function<void()>> gAfterPacket;

std::vector<ll::event::ListenerPtr> gListeners;

// ---- polling state ----------------------------------------------------------
struct KnownActor {
    std::string   type;
    std::uint64_t seen; // the last poll that found it
};
std::unordered_map<ActorId, KnownActor> gKnownActors;
std::uint64_t                           gPoll = 0;
bool                                                                           gActorsPrimed = false;
std::unordered_map<PlayerId, int>                                              gSlots;
std::unordered_set<PlayerId>                                                   gSlotLeft; // the slot in gSlots, since the last poll
std::vector<std::string>                                                       gWatchedProps;
std::unordered_map<PlayerId, std::unordered_map<std::string, std::string>>     gPropValues;

// ---- item use bookkeeping --------------------------------------------------------
int                      gCompleting = 0;
std::optional<ItemStack> gDeferredStopItem;
int                      gDeferredStopDuration = 0;

std::string propToString(PropertyValue const& v) {
    return std::visit(
        [](auto&& x) -> std::string {
            using T = std::decay_t<decltype(x)>;
            if constexpr (std::is_same_v<T, std::string>) return x;
            else if constexpr (std::is_same_v<T, bool>) return x ? "true" : "false";
            else return std::to_string(x);
        },
        v
    );
}

Actor* damagingEntity(ActorDamageSource const& source) {
    if (!source.isEntitySource()) return nullptr;
    ActorUniqueID uid = source.isChildEntitySource() ? source.getEntityUniqueID() : source.getDamagingEntityUniqueID();
    if (uid.rawID == -1 || uid.rawID == 0) uid = source.getEntityUniqueID();
    auto* lv = level();
    return lv ? lv->fetchEntity(uid, false) : nullptr;
}

// The player who sent a packet; nullptr while joining. Split-screen players share one connection.
Player* playerOf(NetworkIdentifier const& source, SubClientId subId) {
    for (auto* player : allPlayers())
        if (!player->isSimulatedPlayer() && player->getClientSubId() == subId && player->getNetworkIdentifier() == source)
            return player;
    return nullptr;
}

// Blocks that take any item from a player and give it back later.
bool storesItems(BlockActorType type) {
    switch (type) {
    case BlockActorType::Chest:
    case BlockActorType::EnderChest:
    case BlockActorType::ShulkerBox:
    case BlockActorType::BarrelBlock:
    case BlockActorType::Furnace:
    case BlockActorType::BlastFurnace:
    case BlockActorType::Smoker:
    case BlockActorType::BrewingStand:
    case BlockActorType::Dispenser:
    case BlockActorType::Dropper:
    case BlockActorType::Hopper:
    case BlockActorType::Crafter:
    case BlockActorType::ItemFrame:
    case BlockActorType::GlowItemFrame:
    case BlockActorType::DecoratedPot:
    case BlockActorType::Shelf: return true;
    default: return false;
    }
}

bool reactsToUse(Block const& block) {
    if (block.getBlockType().isInteractiveBlock()) return true;
    std::string const& name = block.getTypeName(); // the engine does not count these
    return name == "minecraft:crafting_table" || name == "minecraft:cake" || name == "minecraft:dragon_egg"
        || name.ends_with("_with_berries"); // cave vines
}

void pollActors() {
    auto* lv = level();
    if (!lv) return;
    ++gPoll;
    std::vector<Actor*>         spawned;
    for (auto* a : lv->getRuntimeActorList()) {
        if (!a || a->isPlayer()) continue;
        ActorId id = actorIdOf(*a);
        auto [it, isNew] = gKnownActors.try_emplace(id);
        it->second.seen  = gPoll;
        if (isNew) {
            it->second.type = a->getTypeName();
            if (gActorsPrimed && !static_cast<bool>(a->mRemoved)) spawned.push_back(a);
        }
    }
    std::vector<std::pair<ActorId, std::string>> removed;
    for (auto it = gKnownActors.begin(); it != gKnownActors.end();) {
        if (it->second.seen != gPoll) {
            removed.emplace_back(it->first, std::move(it->second.type));
            it = gKnownActors.erase(it);
        } else {
            ++it;
        }
    }
    gActorsPrimed = true;
    for (auto& [id, type] : removed) {
        actorRemoved().emit(id, type);
    }
    for (auto* a : spawned) {
        if (isValid(a)) actorSpawn().emit(*a);
    }
}

// After everything that can select a slot: a poll once per tick does not see a player who is back at the old one.
void noteSlot(Player& player) {
    auto it = gSlots.find(idOf(player));
    if (it != gSlots.end() && it->second != player.getSelectedItemSlot()) gSlotLeft.insert(it->first);
}

void pollPlayers() {
    for (auto* p : allPlayers()) {
        PlayerId id   = idOf(*p);
        int      slot = p->getSelectedItemSlot();
        auto     it   = gSlots.find(id);
        bool     left = gSlotLeft.erase(id) > 0;
        if (it == gSlots.end()) {
            gSlots[id] = slot;
        } else if (it->second != slot || left) {
            int prev   = it->second;
            it->second = slot;
            hotbarSlotChange().emit(*p, prev, slot);
        }
        if (gWatchedProps.empty()) continue;
        auto& values = gPropValues[id];
        for (auto const& name : gWatchedProps) {
            auto v = getProperty(*p, name);
            if (!v) continue;
            std::string now  = propToString(*v);
            auto        prev = values.find(name);
            if (prev == values.end()) {
                values[name] = now;
            } else if (prev->second != now) {
                std::string old = prev->second;
                prev->second    = now;
                playerPropertyChange().emit(*p, name, old, now);
            }
        }
    }
}

// ---- runOnTickThread ----------------------------------------------------------
std::atomic<std::thread::id> gTickThread;
std::mutex                   gTickMutex; // also guards gHandoff
std::condition_variable      gHandoffDone;
std::function<void()>        gHandoff;

void takeHandoff() {
    if (!gHandoff) return;
    std::exchange(gHandoff, nullptr)();
    gHandoffDone.notify_all();
}

void onTick() {
    gTickThread = std::this_thread::get_id();
    std::lock_guard lock(gTickMutex); // for the whole tick: runOnTickThread() returns only between two ticks
    takeHandoff();
    if (!gInstalled) return;
    flushAfterPacket();
    preciseClock::onLevelTick();
    Scheduler::get().tick();
    {
        work::Timer timer;
        pollPlayers();
        pollActors();
    }
    tick().emit();
}

void beforeMainLoop() {
    if (std::this_thread::get_id() != gTickThread.load()) return; // before the first level tick
    std::lock_guard lock(gTickMutex);
    if (gInstalled) Performance::beginPass();
}

// The server's main loop: also runs between two level ticks. The level tick itself happens inside.
void onMainLoop() {
    if (std::this_thread::get_id() != gTickThread.load()) return; // before the first level tick
    std::lock_guard lock(gTickMutex);
    if (!gInstalled) return;
    try {
        preciseClock::onMainLoop();
        Performance::endPass();
    } catch (...) { // not inside an event listener: nothing else would catch it before the server's main loop
        ll::error_utils::printCurrentException(logger());
    }
}

} // namespace

void runOnTickThread(std::function<void()> fn) {
    if (std::this_thread::get_id() == gTickThread.load()) {
        fn();
        return;
    }
    std::unique_lock lock(gTickMutex);
    gHandoff = std::move(fn);
    if (gHandoffDone.wait_for(lock, std::chrono::seconds(5), [] { return !gHandoff; })) return;
    std::exchange(gHandoff, nullptr)(); // no tick for 5 s: the level has stopped ticking
}

bool slotChangePending(Player& player) {
    auto it = gSlots.find(idOf(player));
    return it != gSlots.end() && (it->second != player.getSelectedItemSlot() || gSlotLeft.contains(it->first));
}

void watchPlayerProperty(std::string const& name) {
    for (auto const& n : gWatchedProps)
        if (n == name) return;
    gWatchedProps.push_back(name);
}

void setProjectileHitBlockHandler(ProjectileHitBlockHandler handler) { gProjectileHandler = std::move(handler); }
void setPlayerDropHandler(PlayerDropHandler handler) { gDropHandler = std::move(handler); }
void setPlayerPickUpHandler(PlayerPickUpHandler handler) { gPickUpHandler = std::move(handler); }
void setPlayerSwingHandler(PlayerSwingHandler handler) { gSwingHandler = std::move(handler); }
void runAfterPacket(std::function<void()> fn) { gAfterPacket.push_back(std::move(fn)); }
void flushAfterPacket() {
    while (!gAfterPacket.empty()) {
        auto batch = std::move(gAfterPacket);
        gAfterPacket.clear();
        for (auto& fn : batch) fn();
    }
}

} // namespace xbf::events

// ---- hooks (outside namespace for macro friendliness) -------------------------------

LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfPlayerDropHook,
    HookPriority::Normal,
    Player,
    &Player::$drop,
    bool,
    ItemStack const& item,
    bool const       randomly
) {
    using namespace xbf;
    if (events::gDropHandler && events::gDropHandler(*this, item)) return true;
    return origin(item, randomly);
}

// Flush runAfterPacket() work once each packet that can move items has been handled.
#define XBF_AFTER_PACKET_HOOK(NAME, PACKET_PARAM)                                                                     \
    LL_AUTO_TYPE_INSTANCE_HOOK(                                                                                        \
        NAME,                                                                                                          \
        HookPriority::Normal,                                                                                          \
        ServerNetworkHandler,                                                                                          \
        static_cast<void (ServerNetworkHandler::*)(NetworkIdentifier const&, PACKET_PARAM)>(                           \
            &ServerNetworkHandler::$handle                                                                             \
        ),                                                                                                             \
        void,                                                                                                          \
        NetworkIdentifier const& source,                                                                               \
        PACKET_PARAM             packet                                                                                \
    ) {                                                                                                                \
        origin(source, std::move(packet));                                                                             \
        xbf::events::flushAfterPacket();                                                                               \
    }

XBF_AFTER_PACKET_HOOK(XbfAfterInventoryTransactionHook, std::shared_ptr<InventoryTransactionPacket>)
XBF_AFTER_PACKET_HOOK(XbfAfterItemStackRequestHook, ItemStackRequestPacket const&)
XBF_AFTER_PACKET_HOOK(XbfAfterPlayerActionHook, PlayerActionPacket const&)

#undef XBF_AFTER_PACKET_HOOK

LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfMobEquipmentHook,
    HookPriority::Normal,
    ServerNetworkHandler,
    static_cast<void (ServerNetworkHandler::*)(NetworkIdentifier const&, std::shared_ptr<MobEquipmentPacket>)>(
        &ServerNetworkHandler::$handle
    ),
    void,
    NetworkIdentifier const&            source,
    std::shared_ptr<MobEquipmentPacket> packet
) {
    using namespace xbf;
    SubClientId subId = packet->mSenderSubId; // before the packet is moved away
    origin(source, std::move(packet));
    if (!events::gInstalled) return;
    if (auto* player = events::playerOf(source, subId)) events::noteSlot(*player);
}

LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfPlayerAuthInputHook,
    HookPriority::Normal,
    ServerNetworkHandler,
    static_cast<void (ServerNetworkHandler::*)(NetworkIdentifier const&, PlayerAuthInputPacket const&)>(
        &ServerNetworkHandler::$handle
    ),
    void,
    NetworkIdentifier const&     source,
    PlayerAuthInputPacket const& packet
) {
    using namespace xbf;
    Vec2 rot  = *packet.mRot;
    bool jump = packet.mInputData->contains(PlayerAuthInputPacket::InputData::StartJumping);
    auto& input = const_cast<PlayerAuthInputPacket&>(packet).mInputData.get();
    if (events::gInstalled && events::gSwingHandler && input.contains(PlayerAuthInputPacket::InputData::MissedSwing)) {
        auto* swinging = events::playerOf(source, packet.mSenderSubId);
        if (swinging && events::gSwingHandler(*swinging)) {
            input.mContainer.set((std::size_t)PlayerAuthInputPacket::InputData::MissedSwing, false);
        }
    }
    origin(source, packet);
    events::flushAfterPacket();
    if (!events::gInstalled) return;
    auto* player = events::playerOf(source, packet.mSenderSubId);
    if (!player) return;
    events::authInput().emit(*player, rot);
    if (jump) events::playerJump().emit(*player);
}

// What the client says about the use button, before anything decides whether the item, the block or the actor reacts to it.
LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfItemUseTransactionHook,
    HookPriority::Normal,
    ItemUseInventoryTransaction,
    &ItemUseInventoryTransaction::$handle,
    InventoryTransactionError,
    Player& player,
    bool    isSenderAuthority
) {
    using enum ItemUseInventoryTransaction::ActionType;
    bool pressed = mActionType == Place || mActionType == Use;
    auto result  = origin(player, isSenderAuthority);
    if (pressed && xbf::events::gInstalled) xbf::events::useButton().emit(player);
    return result;
}

LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfItemUseOnActorTransactionHook,
    HookPriority::Normal,
    ItemUseOnActorInventoryTransaction,
    &ItemUseOnActorInventoryTransaction::$handle,
    InventoryTransactionError,
    Player& player,
    bool    isSenderAuthority
) {
    bool pressed = mActionType != ItemUseOnActorInventoryTransaction::ActionType::Attack;
    auto result  = origin(player, isSenderAuthority);
    if (pressed && xbf::events::gInstalled) xbf::events::useButton().emit(player);
    return result;
}

// The client says why the arm swings: Attack for every left click, whether on nothing, on a block or on a player. Item use,
// building and the drop key are something else.
LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfPlayerSwingHook,
    HookPriority::Normal,
    ServerPlayer,
    &ServerPlayer::$swing,
    bool,
    ActorSwingSource swingSource,
    HandSlot         handSlot
) {
    using namespace xbf;
    if (events::gInstalled && (swingSource == ActorSwingSource::Attack || swingSource == ActorSwingSource::Mine)
        && !(events::gSwingHandler && events::gSwingHandler(*this)))
        events::leftClick().emit(*this);
    return origin(swingSource, handSlot);
}

// The server's own log only says that a player is gone, not why.
LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfDisconnectReasonHook,
    HookPriority::Normal,
    ServerNetworkHandler,
    &ServerNetworkHandler::$onDisconnect,
    void,
    NetworkIdentifier const&               id,
    Connection::DisconnectFailReason const reason,
    Connection::DisconnectionStage const   stage,
    std::string const&                     message,
    std::string const&                     body,
    bool                                   skipMessage,
    std::string const&                     telemetry
) {
    xbf::logger().info("Disconnect: reason {}, stage {}, message '{}' '{}' '{}'", (int)reason, (int)stage, message, body, telemetry);
    origin(id, reason, stage, message, body, skipMessage, telemetry);
}

LL_AUTO_TYPE_INSTANCE_HOOK(XbfReleaseUsingItemHook, HookPriority::Normal, Player, &Player::releaseUsingItem, void) {
    using namespace xbf;
    std::optional<ItemStack> item;
    int                      duration = 0;
    if (auto const* it = xbf::itemInUse(*this)) {
        item     = *it;
        duration = this->getItemUseDuration();
        events::itemReleaseUse().emit(*this, *item, duration);
    }
    origin();
}

LL_AUTO_TYPE_INSTANCE_HOOK(XbfStopUsingItemHook, HookPriority::Normal, Player, &Player::stopUsingItem, void) {
    using namespace xbf;
    std::optional<ItemStack> item;
    int                      duration = 0;
    if (auto const* it = xbf::itemInUse(*this)) {
        item     = *it;
        duration = this->getItemUseDuration();
    }
    origin();
    if (!item) return;
    if (events::gCompleting > 0) {
        events::gDeferredStopItem     = std::move(item);
        events::gDeferredStopDuration = duration;
        return;
    }
    events::itemStopUse().emit(*this, *item, duration);
}

LL_AUTO_TYPE_INSTANCE_HOOK(XbfCompleteUsingItemHook, HookPriority::Normal, Player, &Player::completeUsingItem, void) {
    using namespace xbf;
    std::optional<ItemStack> item;
    if (auto const* it = xbf::itemInUse(*this)) item = *it;
    ++events::gCompleting;
    origin();
    --events::gCompleting;
    if (item) events::itemCompleteUse().emit(*this, *item, 0);
    if (events::gCompleting == 0 && events::gDeferredStopItem) {
        auto stopItem = std::move(*events::gDeferredStopItem);
        events::gDeferredStopItem.reset();
        events::itemStopUse().emit(*this, stopItem, events::gDeferredStopDuration);
    }
}

LL_AUTO_TYPE_INSTANCE_HOOK(
    XbfProjectileHitHook,
    HookPriority::Normal,
    ProjectileComponent,
    &ProjectileComponent::onHit,
    void,
    Actor&           owner,
    HitResult const& hit
) {
    using namespace xbf;
    if (hit.mType == HitResultType::Tile && events::gProjectileHandler) {
        BlockHit bh;
        bh.block  = hit.mBlock;
        bh.face   = static_cast<BlockFace>(std::min<int>(hit.mFacing, 5));
        bh.hitPos = hit.mPos;
        // A projectile can hit a block on its first tick, before the end-of-tick spawn poll has
        // emitted actorSpawn for it (Script fires entitySpawn on creation). Poll now so spawn
        // subscribers (e.g. grenade handlers) exist before the hit is handled.
        // They may change the velocity.
        events::pollActors();
        if (events::gProjectileHandler(owner, bh, owner.getPosDelta())) return;
    }
    origin(owner, hit);
}

LL_AUTO_TYPE_INSTANCE_HOOK(XbfMainLoopHook, HookPriority::Normal, Minecraft, &Minecraft::update, bool) {
    xbf::events::beforeMainLoop();
    bool result = origin();
    xbf::events::onMainLoop();
    return result;
}

namespace xbf::events {

void install() {
    if (gInstalled) return;
    gInstalled = true;
    auto& bus  = ll::event::EventBus::getInstance();

    gListeners.push_back(bus.emplaceListener<ll::event::ServerLevelTickEvent>([](ll::event::ServerLevelTickEvent&) { onTick(); }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerPickUpItemEvent>([](ll::event::PlayerPickUpItemEvent& ev) {
        if (gPickUpHandler && gPickUpHandler(ev.self(), ev.itemActor())) ev.cancel();
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerUseItemEvent>([](ll::event::PlayerUseItemEvent& ev) {
        noteSlot(ev.self()); // the packet of the use carries a slot too
        ItemUse e{ev.self(), ev.item()};
        itemUse().emit(e);
        if (e.cancel) ev.cancel();
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerInteractBlockEvent>([](ll::event::PlayerInteractBlockEvent& ev) {
        // Not for the others: a click on a wall comes with every shot, and cancelling it could send the item again.
        auto&       region = ev.self().getDimensionBlockSource();
        auto const* stored = region.getBlockEntity(ev.blockPos());
        if (!reactsToUse(region.getBlock(ev.blockPos())) && !(stored && storesItems(stored->getType()))) return;
        BlockUse e{ev.self()};
        blockUse().emit(e);
        if (e.cancel) ev.cancel();
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerChatEvent>([](ll::event::PlayerChatEvent& ev) {
        PlayerChat e{ev.self(), ev.message()};
        playerChat().emit(e);
        if (e.cancel) ev.cancel();
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerJoinEvent>([](ll::event::PlayerJoinEvent& ev) {
        Player& p = ev.self();
        gSlots[idOf(p)] = p.getSelectedItemSlot();
        playerJoin().emit(p);
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerDisconnectEvent>([](ll::event::PlayerDisconnectEvent& ev) {
        Player& p  = ev.self();
        PlayerId id = idOf(p);
        playerLeave().emit(p);
        gSlots.erase(id);
        gSlotLeft.erase(id);
        gPropValues.erase(id);
        clearAliveFlag(id);
        ChunkLoading::forget(p);
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerDieEvent>([](ll::event::PlayerDieEvent& ev) {
        playerDie().emit(ev.self(), damagingEntity(ev.source()));
    }));

    gListeners.push_back(bus.emplaceListener<ll::event::PlayerAttackEvent>([](ll::event::PlayerAttackEvent& ev) {
        if (gSwingHandler && gSwingHandler(ev.self())) ev.cancel();
        else playerAttack().emit(ev.self(), ev.target());
    }));
}

void stopTicking() {
    gInstalled = false;
    // Whatever changes until the next install() must not be reported as if it had just happened.
    gKnownActors.clear();
    gActorsPrimed = false;
    gSlots.clear();
    gSlotLeft.clear();
    gWatchedProps.clear();
    gPropValues.clear();
    gAfterPacket.clear();
    gDeferredStopItem.reset();
    clearAliveFlags();
    forgetWaitingPermissions();
    ChunkLoading::forgetAll();
}

void uninstall() {
    auto& bus = ll::event::EventBus::getInstance();
    for (auto& l : gListeners) bus.removeListener(l);
    gListeners.clear();
}

} // namespace xbf::events
