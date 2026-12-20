# LeviLamina 26.51.7 - Framework API notes (for native plugin port)

Include root: `C:/Users/xigma0512/AppData/Local/.xmake/packages/l/levilamina/26.51.7/bdc70bb746204c1d865b4c1d8bc7db8c/include`
(`ll/api/**` = LeviLamina API, `mc/**` = reverse-engineered BDS headers). LL source (tag v26.51.7) cloned at
`C:/Users/xigma0512/AppData/Local/Temp/claude/s/449447482256/scratchpad/ll-src` (`src/ll/api/**`, `src-test/server/**`).
All signatures below were copied from those headers unless marked UNVERIFIED. "Compiles" is UNVERIFIED everywhere (nothing was built).

General rule: gameplay events/hook callbacks run on the **server thread**. Everything that touches Level/Actor/Player must run there.
Other threads must hop via `ll::thread::ServerThreadExecutor::getDefault().execute(...)`.

---------------------------------------------------------------------------------------------------

## 1. Mod lifecycle

Headers: `ll/api/mod/NativeMod.h`, `ll/api/mod/Mod.h`, `ll/api/mod/RegisterHelper.h`, `ll/api/io/Logger.h`

```cpp
namespace ll::mod {
class NativeMod : public Mod {
    LLNDAPI static std::shared_ptr<NativeMod> current(sys_utils::HandleT handle = sys_utils::getCurrentModuleHandle());
    LLNDAPI static std::shared_ptr<NativeMod> getByHandle(sys_utils::HandleT handle);
};
class Mod {
    LLNDAPI std::filesystem::path const& getModDir() const;
    LLNDAPI std::filesystem::path const& getDataDir() const;     // plugins/<name>/data
    LLNDAPI std::filesystem::path const& getConfigDir() const;   // plugins/<name>/config
    LLNDAPI std::optional<std::filesystem::path> getWorldDataDir() const;
    LLNDAPI std::optional<std::filesystem::path> getWorldConfigDir() const;
    LLNDAPI std::filesystem::path const& getLangDir() const;
    LLNDAPI std::filesystem::path const& getResourceDir() const;
    LLNDAPI std::filesystem::path const& getBehaviorDir() const;
    LLNDAPI io::Logger& getLogger() const;
    LLNDAPI std::string const& getName() const;
    LLNDAPI Manifest const& getManifest() const;
    bool isEnabled() const;
};
}
```
(Exact default dir locations: UNVERIFIED - read `Mod.cpp` if you need the literal path; do not hard-code, always call getDataDir()/getConfigDir().)

Registration macro (`RegisterHelper.h`): the class must have `bool load()`; optional `bool enable()`, `bool disable()`, `bool unload()`.
```cpp
#define LL_REGISTER_MOD(CLAZZ, BINDER)   // defines extern "C" ll_mod_load(NativeMod&) ; static_asserts CLAZZ::load() -> bool
```
Template layout (verified from scratchpad `tmpl/`):
```cpp
// MyMod.h
class MyMod {
public:
    static MyMod& getInstance();
    MyMod() : mSelf(*ll::mod::NativeMod::current()) {}
    ll::mod::NativeMod& getSelf() const { return mSelf; }
    bool load(); bool enable(); bool disable();
private: ll::mod::NativeMod& mSelf;
};
// MyMod.cpp
MyMod& MyMod::getInstance() { static MyMod i; return i; }
bool MyMod::enable() { getSelf().getLogger().info("hi {}", 1); return true; }
LL_REGISTER_MOD(my_mod::MyMod, my_mod::MyMod::getInstance());
```
Also add `MemoryOperators.cpp` with `#define LL_MEMORY_OPERATORS` + `#include "ll/api/memory/MemoryOperators.h"` (template does this).

Logger (`ll::io::Logger`, fmt-style): `info/warn/error/debug/trace/fatal(fmt::format_string<Args...>, args...)` and overloads taking `std::string&&` / string-likes.
Global core logger: `ll::getLogger()` (from `ll/core/LeviLamina.h`, internal; use mod logger instead). Custom logger:
`ll::io::LoggerRegistry::getInstance().getOrCreate("Name")` returns `shared_ptr<Logger>` (used in FormTest).

manifest.json (template; fields `${...}` filled by levibuildscript): `{"name","entry","version","type":"native","platform"}`; type `"native"`.
xmake template (`tmpl/xmake.lua`): `add_requires("levilamina")`, `add_requires("levibuildscript")`, target `set_kind("shared")`,
rules `@levibuildscript/linkrule` + `@levibuildscript/modpacker`, `set_languages("c++20")`, clang-cl toolchain on windows,
defines `NOMINMAX UNICODE _HAS_CXX23=1`, flags `/EHa /utf-8` etc. Copy that file wholesale.

Pitfalls
- `NativeMod::current()` default arg uses the *calling module's* handle; call it inside your own DLL (it is a default arg in `Listener::create`, `getOrCreateCommand` -> correct automatically).
- On `disable()`, remove event listeners you added manually (commands/hooks owned by the mod are auto-disabled by LL; hooks from `LL_AUTO_*_HOOK` unregister automatically).

---------------------------------------------------------------------------------------------------

## 2. Event bus

Headers: `ll/api/event/EventBus.h`, `Listener.h`, `ListenerBase.h`, `Cancellable.h`, `Event.h`

```cpp
namespace ll::event {
enum class EventPriority { Highest=0, High=100, Normal=200, Low=300, Lowest=400 };   // lower number runs first
using ListenerId  = uint64;
using ListenerPtr = std::shared_ptr<ListenerBase>;

template <std::derived_from<Event> T> class Listener : public ListenerBase {
    using callback_fn = std::function<void(T&)>;
    static std::shared_ptr<Listener> create(callback_fn fn, EventPriority priority = EventPriority::Normal,
                                            std::weak_ptr<mod::Mod> mod = mod::NativeMod::current());
};
class EventBus {
    LLNDAPI static EventBus& getInstance();
    template <std::derived_from<Event> T, std::derived_from<ListenerBase> L = Listener<T>, class... Args>
    auto emplaceListener(Args&&... args);                 // returns shared_ptr<L>, nullptr on failure
    template <class T,...> bool addListener(std::shared_ptr<L<LT...>> const&);  // addListener<EventT>(ptr)
    template <std::derived_from<Event> T> bool removeListener(ListenerPtr const&);
    bool removeListener(ListenerPtr const&);               // remove from all events
    bool removeListener(ListenerId id);
    template <class T> void publish(T&& event);           // T must be a final class
    template <std::derived_from<Event> T> size_t getListenerCount();
};
template <class T> class Cancellable : public T {
    bool isCancelled(); void setCancelled(bool); void cancel();
};
}
```
Listen with `Listener<T>` where T must be a **final** event class (the concrete one, e.g. `PlayerUseItemEvent`), but a listener of a base type
can be attached to several final events via `addListener<Final>(shared_ptr<Listener<Base>>)` (see EventTest).

Usage:
```cpp
#include "ll/api/event/EventBus.h"
#include "ll/api/event/player/PlayerJoinEvent.h"
auto& bus = ll::event::EventBus::getInstance();
mJoin = bus.emplaceListener<ll::event::PlayerJoinEvent>([](ll::event::PlayerJoinEvent& ev) {
    ServerPlayer& p = ev.self();        // ServerPlayerEvent::self() returns ServerPlayer&
    if (/*deny*/ false) ev.cancel();
}, ll::event::EventPriority::Normal);
// in disable():
bus.removeListener(mJoin);              // mJoin is ll::event::ListenerPtr
```
Event namespaces are `ll::event::inline player`, `::inline entity`, `::inline world`, `::inline server`, `::inline command`, `::inline io`, so `ll::event::PlayerJoinEvent` works.

Pitfalls
- Event classes are accessors-only wrappers around references into the live game call. Do not store `Player&`/`ItemStack&`/`float&` beyond the callback; store `ActorUniqueID`/UUID and re-lookup.
- Cancelled events still reach later (lower-priority) listeners; check `isCancelled()` in later listeners if you care. (Dispatch semantics: UNVERIFIED - EventBus.cpp not read.)
- Only `Cancellable<...>` events honor cancel (see table).

### 2.1 FULL list of events (all headers under ll/api/event/**)

Base classes: `Event` > `ActorEvent{Actor& self()}` > `MobEvent{Mob& self()}` > `PlayerEvent{Player& self()}` > `ServerPlayerEvent{ServerPlayer& self()}`.
`PlayerEvent` > `PlayerClickEvent` > `PlayerRightClickEvent` / `PlayerLeftClickEvent` (abstract; listen on the final ones).
`LevelEvent{Level& level()}`, `WorldEvent{BlockSource& blockSource()}`.

| Event (final class) | Header | Cancel? | Accessors (copied) |
|---|---|---|---|
| PlayerConnectEvent (ServerPlayerEvent) | player/PlayerConnectEvent.h | yes | `NetworkIdentifier const& networkIdentifier()`, `ConnectionRequest const& connectionRequest()` |
| PlayerJoinEvent (ServerPlayerEvent) | player/PlayerJoinEvent.h | yes | `self()` -> ServerPlayer&. Fired on SetLocalPlayerAsInitializedPacket (player fully loaded). |
| PlayerDisconnectEvent | player/PlayerDisconnectEvent.h | no | `self()` -> ServerPlayer&. Hook on `ServerPlayer::disconnect`, published BEFORE the original runs. |
| PlayerRespawnEvent (PlayerEvent) | player/PlayerRespawnEvent.h | no | `self()`. Published only when health <= 0 at `Player::respawn` (not on join). |
| PlayerDieEvent (PlayerEvent) | player/PlayerDieEvent.h | no | `ActorDamageSource const& source()`. Published before `Player::die` original. |
| MobDieEvent (MobEvent) | entity/MobDieEvent.h | no | `ActorDamageSource const& source()`, `Mob& self()` |
| ActorHurtEvent (ActorEvent) | entity/ActorHurtEvent.h | **yes** | `ActorDamageSource const& source()`, `float& damage()` (**mutable -> damage can be modified**); cancel => hurt cancelled. `self()` is Actor& (check `isPlayer()`). Hooked on `ScriptActorGameplayHandler::$handleEvent(ActorBeforeHurtEvent&)` (runs before damage is applied). |
| PlayerAttackEvent (PlayerLeftClickEvent) | player/PlayerAttackEvent.h | yes | `Actor& target()`, `SharedTypes::Legacy::ActorDamageCause const& cause()`. Hook on `Player::attack`; cancel returns empty ActorHurtResult. This is the "player attacks entity" event. |
| PlayerSwingEvent (PlayerLeftClickEvent) | player/PlayerSwingEvent.h | no | none (AnimatePacket Swing). |
| PlayerUseItemEvent (PlayerRightClickEvent) | player/PlayerUseItemEvent.h | yes | `ItemStack& item()`. Hook `PlayerTransactionSubject::$baseUseItem` (use item in air / hold use). |
| PlayerInteractBlockEvent (PlayerRightClickEvent) | player/PlayerInteractBlockEvent.h | yes | `ItemStack& item()`, `BlockPos const& blockPos()`, `FacingID const& face()`, `Vec3 const& clickPos()`, `optional_ref<Block const> block()`. This is "use item on". Hook `GameMode::$useItemOn`. |
| PlayerPlacingBlockEvent / PlayerPlacedBlockEvent | player/PlayerPlaceBlockEvent.h | Placing: yes; Placed: no | `BlockPos const& pos()`; Placing: `uchar const& face()`; Placed: `Block const& placedBlock()` |
| PlayerDestroyBlockEvent (PlayerLeftClickEvent) | player/PlayerDestroyBlockEvent.h | yes | `BlockPos const& pos()` |
| PlayerPickUpItemEvent | player/PlayerPickUpItemEvent.h | yes | `ItemActor& itemActor()`, `int& orgCount()`, `int& favoredSlot()`. Hook `Player::take`. |
| PlayerAddExperienceEvent | player/PlayerAddExperienceEvent.h | yes | `int& experience()` (mutable) |
| PlayerChatEvent (ServerPlayerEvent) | player/PlayerChatEvent.h | yes | `std::string& message()` (mutable copy of text) |
| PlayerChangePermEvent | player/PlayerChangePermEvent.h | yes | `PlayerPermissionLevel& newPerm()` |
| PlayerJumpEvent | player/PlayerJumpEvent.h | yes | `Vec3 const& fromPosition()`, `Vec3 const& toPosition()` |
| PlayerSneakingEvent / PlayerSneakedEvent (base PlayerSneakEvent, ServerPlayerEvent) | player/PlayerSneakEvent.h | yes (both) | `self()`. Sneaking = start, Sneaked = stop (hook in `player/PlayerSneakAndSprintEvent.cpp` on PlayerActionPacket; exact mapping UNVERIFIED - read that .cpp before relying on it). |
| PlayerSprintingEvent / PlayerSprintedEvent | player/PlayerSprintEvent.h | no | `self()` |
| ServerStartedEvent | server/ServerStartedEvent.h | no | `ServerInstance& server()` |
| ServerStoppingEvent | server/ServerStoppingEvent.h | no | `ServerInstance& server()` |
| ServerLevelTickEvent (LevelEvent) | world/ServerLevelTickEvent.h | no | `Level& level()`. Hook `ServerLevel::$_subTick`, published BEFORE original, once per server level tick (20 Hz). |
| BlockChangedEvent (WorldEvent) | world/BlockChangedEvent.h | no | `uint const& layer()`, `Block const& previousBlock()`, `Block const& newBlock()`, `BlockPos const& pos()` |
| FireSpreadEvent (WorldEvent) | world/FireSpreadEvent.h | yes | `BlockPos const& pos()` |
| SpawningMobEvent / SpawnMobEvent | world/SpawnMobEvent.h | Spawning: yes | `identifier()`, `optional_ref<Actor> spawner()`, `Vec3 const& pos()`, `bool& naturalSpawn()`, ... |
| ExecutingCommandEvent / ExecutedCommandEvent | command/ExecuteCommandEvent.h | Executing: yes | `CommandContext& commandContext()`, `bool& suppressOutput()`, Executed: `MCRESULT& result()` |
| ServerCommandRegisterEvent | command/ServerCommandRegisterEvent.h | no | `CommandRegistry& commandRegistry()`, `bool isClientHostedServer()` |
| ConsoleOutputtingEvent / ConsoleOutputtedEvent | io/ConsoleOutputEvent.h | Outputting: yes | `std::string& message()` |
| ServiceRegisterEvent / ServiceUnregisterEvent | service/ServiceEvents.h | no | `shared_ptr<Service> const& service()` |

**NOT available as ready-made events** (no header exists in 26.51.7):
- Player drop item -> hook `Player::drop` yourself: header `mc/world/actor/player/Player.h` line 522 `virtual bool drop(::ItemStack const& item, bool const randomly)`, MCAPI `bool $drop(::ItemStack const& item, bool const randomly)` (line 1208). Use `LL_TYPE_INSTANCE_HOOK(H, HookPriority::Normal, Player, &Player::$drop, bool, ItemStack const& item, bool const randomly) { if (deny) return false; return origin(item, randomly); }`. (Hook compile/behavior UNVERIFIED; whether `$drop` vs `drop` is the right identifier follows the LL pattern `&Player::$die`/`&Player::$respawn`.)
- Player interact with entity (right-click entity) -> hook `Player::interact`: `MCAPI ::InteractionResult interact(::Actor& actor, ::Vec3 const& location);` (Player.h line 972). Hook identifier `&Player::interact` (UNVERIFIED that it is the hookable server path; check also `GameMode`/`ServerNetworkHandler::handle(InventoryTransactionPacket)`).
- Player sneak is via events above; "item use" for entity-targeted use also not provided.

Modify damage example:
```cpp
#include "ll/api/event/entity/ActorHurtEvent.h"
bus.emplaceListener<ll::event::ActorHurtEvent>([](ll::event::ActorHurtEvent& ev) {
    if (!ev.self().isPlayer()) return;
    ev.damage() = ev.damage() * 0.5f;          // modify
    // ev.cancel();                              // or cancel
    ActorUniqueID attacker = ev.source().getDamagingEntityUniqueID(); // virtual on ActorDamageSource
});
```
`ActorDamageSource` (`mc/world/actor/ActorDamageSource.h`): has `mCause` (`SharedTypes::Legacy::ActorDamageCause`), virtual `getEntityUniqueID()`, `getDamagingEntityUniqueID()`, `getDamagingEntityType()`, `getDamagingEntityCategories()`. To get the Actor: `ll::service::getLevel()->fetchEntity(id, false)` (`Level::fetchEntity(ActorUniqueID, bool getRemoved) const` -> `Actor*`).

Hook macro summary (`ll/api/memory/Hook.h`):
```cpp
LL_TYPE_INSTANCE_HOOK(DEF_TYPE, PRIORITY, TYPE, IDENTIFIER, RET_TYPE, ...params)   // manual: DEF_TYPE::hook()/unhook()
LL_AUTO_TYPE_INSTANCE_HOOK(...same...)                                              // auto register/unregister
// body: use origin(args...) to call original; `this` is TYPE*
```
Priority enum `ll::memory::HookPriority { Highest=0, High=100, Normal=200, Low=300, Lowest=400 }`.

---------------------------------------------------------------------------------------------------

## 3. Commands

Headers: `ll/api/command/CommandRegistrar.h`, `CommandHandle.h`, `Overload.h`, `Command.h`, `SoftEnum.h`, `Optional.h`, `EnumName.h`, `ParamTraits.h`; `mc/server/commands/{CommandOrigin,CommandOutput,CommandPermissionLevel,CommandFlag,CommandOriginType}.h`

```cpp
class CommandRegistrar {
    LLNDAPI static CommandRegistrar& getInstance(bool isClientSide);
    static CommandRegistrar& getServerInstance();
    LLNDAPI CommandHandle& getOrCreateCommand(std::string const& name, std::string const& description = {},
        CommandPermissionLevel requirement = CommandPermissionLevel::Any,
        CommandFlag flag = CommandFlagValue::NotCheat, std::weak_ptr<mod::Mod> mod = mod::NativeMod::current());
    LLAPI bool tryRegisterEnum<T>() / tryRegisterRuntimeEnum<T>() / tryRegisterSoftEnum<SoftEnum<T>>();
    LLAPI bool tryRegisterSoftEnum(std::string const& name, std::vector<std::string> values);
    LLAPI bool addSoftEnumValues / removeSoftEnumValues / setSoftEnumValues(std::string const& name, std::vector<std::string>);
    LLAPI CommandOutput executeCommand(std::string_view, CommandOrigin&, CommandOutputType = AllOutput, CurrentCmdVersion = Latest) const noexcept;
};
class CommandHandle {
    template <reflection::Reflectable Params = EmptyParam> auto overload(std::weak_ptr<mod::Mod> = NativeMod::current()) -> Overload<Params>;
    LLNDAPI RuntimeOverload runtimeOverload(...);
    LLAPI CommandHandle& alias(std::string_view alias);
};
template <Reflectable Params> class Overload {
    Overload& required(ParamName); Overload& optional(ParamName);   // ParamName = consteval member-name string checked against Params
    Overload& text(std::string_view);                                // literal keyword (sub-command)
    Overload& postfix(std::string_view); Overload& option(CommandParameterOption); Overload& modify(Fn);
    template <class Fn> void execute(Fn&& fn);
};
```
Executor signatures accepted (Command.h): `fn(CommandOrigin const&, CommandOutput&, Params const&, ::Command const&)`, or without the last arg, or `(CommandOrigin const&, CommandOutput&)`, or `()`. Exceptions thrown from the executor are caught and printed as command errors.

Permission levels (`CommandPermissionLevel : uchar`): `Any=0, GameDirectors=1, Admin=2, Host=3, Owner=4, Internal=5`.
Flags (`CommandFlagValue : ushort`): `None, UsageTest, HiddenFromCommandBlockOrigin, HiddenFromPlayerOrigin, HiddenFromAutomationOrigin, SyncLocal, ExecuteDisallowed, TypeMessage, NotCheat(=1<<7), Async, NoEditor, Hidden`. Use `CommandFlagValue::None` for commands that should be cheat-style / not disable achievements; default NotCheat (LL FormTest uses `None`).

Supported param member types (ParamTraits specializations): `int, float, bool, std::string, enum (any enum class -> hard enum), SoftEnum<E>, CommandSelector<Actor>, CommandSelector<Player>, WildcardCommandSelector<Actor>, CommandPosition, CommandPositionFloat, RelativeFloat, CommandIntegerRange, CommandWildcardInt, CommandMessage, CommandRawText, CommandFilePath, CommandItem, CommandBlockName, DimensionType, MobEffect const*, ActorDefinitionIdentifier const*, Json::Value, std::vector<BlockStateCommandParam>, CommandOperator, CommandCompareOperator, std::unique_ptr<::Command>` and `ll::command::Optional<T>` wrapper for optional params (members must be default-constructible; `Optional<T>::has_value()/value()/value_or()/operator*`). Params struct must be reflectable aggregate (plain struct).
Enum names: enum registered under name = unprefixed C++ type name (`enum_name_v<T>`); magic_enum names used for values.

Usage:
```cpp
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandOriginType.h"
#include "mc/world/actor/player/Player.h"

struct TeamParam { enum class Op { join, leave } op; ll::command::Optional<std::string> name; };

auto& cmd = ll::command::CommandRegistrar::getInstance(false)     // false = server side
    .getOrCreateCommand("team", "team command", CommandPermissionLevel::Any, CommandFlagValue::None);
cmd.overload<TeamParam>().required("op").optional("name").execute(
    [](CommandOrigin const& ori, CommandOutput& out, TeamParam const& p) {
        auto* ent = ori.getEntity();                       // Actor* (null for console)
        if (!ent || !ent->isPlayer()) { out.error("Players only"); return; }
        auto& player = *static_cast<Player*>(ent);
        out.success("ok {}", p.name.value_or(std::string{"-"}));
    });
cmd.overload().text("reload").execute([](CommandOrigin const&, CommandOutput& out) { out.success("reloaded"); });  // no params
```
CommandOutput: `out.success(std::string_view msgId, params = {})`, `out.success(fmt, first, args...)` (fmt overload requires >=1 arg), `out.error(std::string_view, params={})`, `out.error(fmt, first, args...)`.
CommandOrigin (`mc/server/commands/CommandOrigin.h`): `virtual Actor* getEntity() const`, `virtual std::string getName() const`, `virtual CommandPermissionLevel getPermissionsLevel() const`, `virtual CommandOriginType getOriginType() const` (`Player=0, CommandBlock=1, ..., DevConsole=3, DedicatedServer=7, Entity=8, ...`).
Soft enum (dynamic autocomplete, e.g. team names): param member `ll::command::SoftEnum<MyEnumTag> name;` (it derives std::string), register values once with `registrar.tryRegisterSoftEnum("name", {...})` then update with `setSoftEnumValues`.

Pitfalls
- Overload `required/optional` names are checked at compile time against struct member names (consteval). Order of calls = order of command tokens.
- Registering in `enable()` works with LL (registrar tracks mod); LL's own test registers in a ServerScriptManager hook (not required).
- `getEntity()` can be non-player entity (`/execute as`); check `isPlayer()`.
- Command arguments of selectors need `CommandSelector<Player>::results(origin)` to resolve - UNVERIFIED (see `mc/server/commands/CommandSelector.h`).
- Command registered with `Async`/`NotCheat` flags: verify behaviour in game. Hidden flags only affect UI listing.

---------------------------------------------------------------------------------------------------

## 4. Forms

Headers: `ll/api/form/SimpleForm.h`, `ModalForm.h`, `CustomForm.h`, `FormBase.h`; `mc/network/packet/ModalFormCancelReason.h`

```cpp
namespace ll::form {
using FormCancelReason = std::optional<ModalFormCancelReason>;       // enum class ModalFormCancelReason : uchar { UserClosed=0, UserBusy=1 }
class SimpleForm : public Form {
    explicit SimpleForm(std::string const& title, std::string const& content = {});
    using Callback = std::function<void(Player&, int, FormCancelReason)>;   // int = button index (-1 on cancel: UNVERIFIED)
    using ButtonCallback = std::function<void(Player&)>;
    SimpleForm& setTitle(..); setContent(..); appendHeader(..); appendLabel(..); appendDivider();
    SimpleForm& appendButton(std::string const& text, std::string const& imageData, std::string const& imageType, ButtonCallback = {});  // imageType "url"|"path"
    SimpleForm& appendButton(std::string const& text, ButtonCallback = {});
    SimpleForm& sendTo(Player& player, Callback callback = Callback());      // if Callback given, per-button callbacks are ignored
    SimpleForm& sendUpdate(Player&, Callback = {});
};
enum class ModalFormSelectedButton : bool { Upper = true, Lower = false };
using ModalFormResult = std::optional<ModalFormSelectedButton>;
class ModalForm : public Form {
    ModalForm(std::string title, std::string content, std::string upperButton, std::string lowerButton);
    using Callback = std::function<void(Player&, ModalFormResult, FormCancelReason)>;
    ModalForm& setTitle/setContent/setUpperButton/setLowerButton(std::string const&);
    bool sendTo(Player&, Callback = {});  bool sendUpdate(Player&, Callback = {});
};
using CustomFormElementResult = std::variant<std::monostate, uint64, double, std::string>;
using CustomFormResult        = std::optional<std::unordered_map<std::string, CustomFormElementResult>>;  // nullopt = cancelled
class CustomForm : public Form {
    explicit CustomForm(std::string const& title);
    using Callback = std::function<void(Player&, CustomFormResult const&, FormCancelReason)>;
    CustomForm& setTitle(..); setSubmitButton(..); appendHeader/appendLabel(text); appendDivider();
    CustomForm& appendInput(name, text, placeholder = {}, defaultVal = {}, tooltip = {});
    CustomForm& appendToggle(name, text, bool defaultVal = false, tooltip = {});
    CustomForm& appendDropdown(name, text, std::vector<std::string> const& options, size_t defaultVal = 0, tooltip = {});
    CustomForm& appendSlider(name, text, double min, double max, double step = 0.0, double defaultVal = 0.0, tooltip = {});
    CustomForm& appendStepSlider(name, text, std::vector<std::string> const& steps, size_t defaultVal = 0, tooltip = {});
    CustomForm& sendTo(Player&, Callback = {});  CustomForm& sendUpdate(Player&, Callback = {});
};
class Form { static bool sendRawTo(Player&, std::string const& formData, RawFormCallback = {}); }  // raw JSON
}
```
Usage:
```cpp
ll::form::SimpleForm form{"Team", "Pick one"};
form.appendButton("Red", [](Player& p){ /* picked red */ })
    .appendButton("Blue", [](Player& p){ /* blue */ })
    .sendTo(player);           // form objects can be temporaries; sendTo copies data into the pending-form callback
// with single callback instead:
form.sendTo(player, [](Player& p, int idx, ll::form::FormCancelReason r) { if (r) return; /*idx*/ });
ll::form::CustomForm cf{"Settings"};
cf.appendToggle("t","Toggle").appendSlider("s","S",0,10,1).sendTo(player,
  [](Player&, ll::form::CustomFormResult const& d, ll::form::FormCancelReason) {
     if (!d) return;                                   // cancelled
     auto& v = d->at("t");                              // variant: toggle => uint64 (0/1) (UNVERIFIED), slider => double, input => string, dropdown => uint64 index
  });
```
Pitfalls
- Callbacks fire later on the server thread (network handler). Don't keep `Player&` outside; use the one passed in.
- Only Player on ServerPlayer; forms to a player with a form already open yield `FormCancelReason::UserBusy`.
- Result variant element types per control are UNVERIFIED; check `src/ll/api/form/CustomForm.cpp` for exact mapping.
- Modal result `nullopt` means cancelled (check `FormCancelReason`).

---------------------------------------------------------------------------------------------------

## 5. Scheduling (server thread, ticks)

Headers: `ll/api/thread/ServerThreadExecutor.h`, `ll/api/chrono/GameChrono.h`, `ll/api/coro/{Executor,CoroTask,SleepAwaiter}.h`, `ll/api/data/CancellableCallback.h`

```cpp
namespace ll::thread {
class ServerThreadExecutor final : public coro::Executor {
    void execute(std::function<void()>) const override;                                   // queue to run on next server level tick
    std::shared_ptr<data::CancellableCallback> executeAfter(std::function<void()>, Duration) const override; // Duration = std::chrono::steady_clock::duration
    LLNDAPI static ServerThreadExecutor const& getDefault();
};}
namespace ll::chrono { using ticks = std::chrono::duration<int64, std::ratio<1,20>>; ... }
constexpr ll::chrono::ticks operator""_tick(::uint64);        // in ll::literals::chrono_literals
class data::CancellableCallback { bool cancel(); bool call(); };
```
Implementation facts (read from `ServerThreadExecutor.cpp`): the executor is driven by a `ServerLevelTickEvent` listener at priority Low; `executeAfter` converts the duration via `ceil<ticks>` to a tick count (NOT wall clock), `tick<=0` runs via `execute()` and returns **nullptr**. So "delay N ticks" = `executeAfter(fn, ll::chrono::ticks{N})` (ticks converts implicitly to steady_clock::duration; exact conversion). Per tick, queued work is capped by 30 ms (checked every 16 tasks).

Delay N ticks / cancel:
```cpp
using namespace ll::chrono_literals;   // for _tick; or ll::chrono::ticks{40}
auto handle = ll::thread::ServerThreadExecutor::getDefault().executeAfter([]{ /* runs on server thread */ }, ll::chrono::ticks{40});
if (handle) handle->cancel();          // handle may be nullptr when delay <= 0
```
Repeating every tick / every N ticks - option A (simplest, recommended): a `ServerLevelTickEvent` listener with a counter.
```cpp
static uint64_t tick = 0;
mTick = bus.emplaceListener<ll::event::ServerLevelTickEvent>([](auto&) {
    if (++tick % 5 == 0) { /* every 5 ticks */ }
});                                     // cancel: bus.removeListener(mTick) or set a flag
```
Option B: self-rescheduling lambda (cancel by dropping flag/handle).
```cpp
void loop() { ll::thread::ServerThreadExecutor::getDefault().executeAfter([]{ doWork(); loop(); }, ll::chrono::ticks{1}); }
```
Option C: coroutine on the server executor (pattern from LL ExecTest `co_await 2_tick;`, `co_await 0.5s`):
```cpp
#include "ll/api/coro/CoroTask.h"
#include "ll/api/chrono/GameChrono.h"
ll::coro::CoroTask<> gameLoop() {
    using namespace ll::chrono_literals;
    for (;;) { co_await 1_tick; /* every tick */ if (stop) co_return; }
}
gameLoop().launch(ll::thread::ServerThreadExecutor::getDefault());   // void launch(NonNullExecutorRef)
```
`launch` returns void; a launched coroutine cannot be cancelled externally -> use an atomic flag. `CoroTask<T>::syncLaunch(executor)` blocks until done (do not call from the server thread).
Other: `ll::thread::ServerTickSyncSleep<Clock>` (blocking sleep for worker threads, synced to ticks), clocks `ll::chrono::ServerClock::now()` (tick-based, `duration=ticks`) and `GameTickClock`.

Pitfalls
- Tasks run only when the level ticks: nothing runs while server is empty/paused? (BDS ticks regardless when running; sleeping-server behavior UNVERIFIED).
- `executeAfter` after the mod is unloaded would call into freed code: cancel pending handles in `disable()`.
- Do not assume `executeAfter` timing is wall time: lag => delays stretch.
- `Level` tick count: `Level::getCurrentTick()` returns `Tick const&` (field `tickID`) (`mc/world/level/Level.h` line 613) - useful for absolute timers.

---------------------------------------------------------------------------------------------------

## 6. Services / Level access

Header `ll/api/service/Bedrock.h`; namespace `ll::service::inline bedrock`:
```cpp
LLNDAPI optional_ref<Minecraft> getMinecraft(bool isClientSide = false);
LLNDAPI optional_ref<Level> getLevel();
LLNDAPI optional_ref<ServerNetworkHandler> getServerNetworkHandler(bool isClientSide = false);
LLNDAPI optional_ref<NetworkSystem> getNetworkSystem(bool isClientSide = false);
LLNDAPI optional_ref<CommandRegistry> getCommandRegistry(bool isClientSide = false);
LLNDAPI optional_ref<ServerInstance> getServerInstance();
```
`optional_ref<T>` (`mc/deps/core/utility/optional_ref.h`): `has_value()`, `explicit operator bool`, `value()` (throws if empty), `operator*`, `operator->`, `as_ptr()`, implicit `operator T&()`. Always check before use (empty before server start).

Usage:
```cpp
if (auto level = ll::service::getLevel()) {
    level->forEachPlayer([](Player& p) { return true; });     // callback returns bool: true = continue (UNVERIFIED semantics)
    Player* p = level->getPlayer(mce::UUID{...});              // overloads: (std::string const& name), (mce::UUID const&), (ActorUniqueID), getPlayerByXuid(std::string const&)
    Actor* a = level->fetchEntity(uniqueId, false);
    auto const& tick = level->getCurrentTick();
}
```
All in `mc/world/level/Level.h` (declared as `virtual` there; calling from a `Level&` works). Server-specific: `level->asServer()` -> `ServerLevel&`.
Player helpers (`mc/world/actor/player/Player.h`): `LLNDAPI mce::UUID const& getUuid() const`, `std::string getRealName() const`, `virtual std::string getXuid() const`, `NetworkIdentifier const& getNetworkIdentifier() const`, `void sendMessage(std::string_view) const`, `void disconnect(std::string_view reason) const`, `Inventory& getInventory() const`, `ItemStack const& getSelectedItem() const`, `bool isOperator() const`; Actor: `bool isPlayer() const`, `bool isSneaking() const`, `bool isOnGround() const`, `virtual CommandPermissionLevel getCommandPermissionLevel() const`.
Hooks into a ServerInstance start event: use `ll::event::ServerStartedEvent` (`ev.server()`).

---------------------------------------------------------------------------------------------------

## 7. Config (reflection JSON)

Header: `ll/api/Config.h`; namespace `ll::config`
```cpp
template <class T> concept IsConfig = ll::reflection::Reflectable<T> && std::integral<decltype(std::declval<T>().version)>;
template <IsConfig T, class J = nlohmann::ordered_json>
bool saveConfig(T const& config, std::filesystem::path const& path);
template <IsConfig T, class J = nlohmann::ordered_json, class F = bool(T&, J&)>
bool loadConfig(T& config, std::filesystem::path const& path, F&& updater = defaultConfigUpdater<T, J>);
// returns true if no rewrite was needed (file existed with same version); creates the file with defaults if missing
```
Config struct = plain aggregate with `int version = N;` (required) plus members (nested structs, vectors, maps, enums, std::string, bool, ints, floats, optional - per reflection support; exact support list UNVERIFIED -> see `ll/api/reflection/Serialization.h`).
```cpp
#include "ll/api/Config.h"
struct Config { int version = 1; bool debug = false; int roundSeconds = 300; struct { int x = 0; } spawn; std::vector<std::string> maps; };
Config cfg;
auto path = mSelf.getConfigDir() / "config.json";
std::filesystem::create_directories(mSelf.getConfigDir());      // getConfigDir may not exist yet (UNVERIFIED) -> create to be safe
if (!ll::config::loadConfig(cfg, path)) ll::config::saveConfig(cfg, path);   // pattern: rewrite file when version mismatched/missing (merged with defaults)
```
Pitfalls
- JSON parse uses `T::parse(content, nullptr, true, true)` (3rd arg allow_exceptions=true, 4th ignore_comments=true) so comments are tolerated; parse errors throw.
- On version mismatch the default updater erases "version" and merge-patches the file over defaults, then deserialize - fields removed from struct are dropped on next save.
- Needs `ll/api/reflection/*` and nlohmann; included transitively.

---------------------------------------------------------------------------------------------------

## 8. Checklist of UNVERIFIED items
- Exact default plugin data/config folder paths; whether `getConfigDir()` exists before first save.
- Hook identifiers for `Player::$drop` and `Player::interact` (no LL event exists; follow `LL_TYPE_INSTANCE_HOOK` pattern with `&Player::$xxx` as LL does for `$die`, `$respawn`, `$_subTick`).
- SimpleForm callback index on cancel; CustomForm variant types per control (uint64 for toggle/dropdown/stepSlider assumed).
- Sneaking vs Sneaked semantic mapping (read `ll-src/src/ll/api/event/player/PlayerSneakAndSprintEvent.cpp`).
- `Level::forEachPlayer` return-value semantics.
- Compilation of every snippet (none were built).
