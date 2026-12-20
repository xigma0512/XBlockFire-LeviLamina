# LeviLamina 26.51.7 - World / Actor / Item API notes (for XBlockFire native port)

Header root (called `$INC` below):
`C:/Users/xigma0512/AppData/Local/.xmake/packages/l/levilamina/26.51.7/bdc70bb746204c1d865b4c1d8bc7db8c/include`
LL source (tag v26.51.7) cloned at `C:/Users/xigma0512/AppData/Local/Temp/claude/s/449447482256/scratchpad/ll-src` (impls under `src/ll/**` and `src/mc/**`; LL-added helper impls such as `src/mc/world/actor/Actor.cpp`).

All signatures below were copied from the headers (`$INC/mc/...`, `$INC/ll/...`) unless marked UNVERIFIED.

## 0. General conventions / pitfalls

- Every `mc/**` method declared `MCAPI` is a reverse-engineered BDS symbol; `LLAPI`/`LLNDAPI` are implemented by LeviLamina (see `ll-src/src/mc/...`). Both are callable.
- Member variables are wrapped in `::ll::TypedStorage<A,S,T>`; for scalars/pointers it collapses to the raw type, for class types you use it like `T` via implicit conversion / `->` / `.get()`.
- Everything touching the world must run on the **server thread** (event callbacks, ServerLevelTickEvent, `ll::thread::ServerThreadExecutor::getDefault().execute(fn)` / `executeAfter(fn, duration)`). Never touch Actor/Level from worker threads.
- `Actor*`/`Player*` pointers dangle after the entity is removed/disconnects. Store `ActorUniqueID` (`actor.getOrCreateUniqueID()`) and re-resolve with `Level::fetchEntity(id, false)` / `Level::getPlayer(ActorUniqueID)` each tick. Do not cache raw pointers across ticks.
- `Vec3` is `ll::math::floatN3<Vec3>`: fields `x,y,z` (float), `length()`, `lengthSqr()` (return double), `dot(Vec3)`, `distanceTo(Vec3)`, `normalize()` (in `$INC/mc/math/vector/base/Field.h` and `component/FloatN.h`). `Vec2` has `x` = pitch, `y` = yaw (Actor::getRotation returns Vec2 `mRot`; UNVERIFIED which field is which, standard BDS is x=pitch, y=yaw in degrees).
- Includes: use `#include "mc/world/actor/Actor.h"`, `"mc/world/actor/player/Player.h"`, `"mc/world/actor/Mob.h"`, `"mc/server/ServerPlayer.h"`, `"mc/world/level/Level.h"`, `"mc/world/level/BlockSource.h"`, `"mc/world/level/block/Block.h"`, `"mc/world/item/ItemStack.h"`, `"mc/deps/core/math/Vec3.h"`, `"mc/world/level/BlockPos.h"`, `"mc/world/phys/HitResult.h"`.
- Getting the Level: `ll::service::getLevel()` (`$INC/ll/api/service/Bedrock.h`: `LLNDAPI optional_ref<Level> getLevel();`). From an actor: `actor.getLevel()` returns `Level&` (`[[nodiscard]] Level& getLevel() const` in Actor.h).

## 1. Player / Actor basics (`$INC/mc/world/actor/Actor.h`)

```cpp
// position / rotation
[[nodiscard]] Vec3 const& getPosition() const;         // mStateVectorComponent->mPos  (this is the FEET-ish origin used by engine; for players it is ~eye-height-offset? see getFeetPos)
LLNDAPI class Vec3 getFeetPos() const;                  // via CommandSelectorBase::getFeetPos (use this for "feet")
LLNDAPI class Vec3 getHeadPos() const;                  // getAttachPos(ActorLocation::Head) = eye/head position, use as ray origin
LLNDAPI class BlockPos getFeetBlockPos() const;
[[nodiscard]] Vec3 const& getPosDelta() const;          // raw per-tick delta
[[nodiscard]] Vec2 const& getRotation() const;          // mActorRotationComponent->mRot (pitch/yaw degrees)
MCAPI ::Vec3 getViewVector(float a = 0.0f) const;       // unit look direction
MCFOLD float getYHeadRot() const;
MCAPI ::Vec2 getInterpolatedRotation(float a) const;
LLNDAPI Vec3  getVelocity() const;                      // mob-aware (uses PostTickPositionDeltaComponent); per tick
LLNDAPI float getPosDeltaPerSecLength() const;
LLNDAPI AABB const& getAABB() const;
LLNDAPI bool isOnGround() const;
LLNDAPI ::DimensionType getDimensionId() const;
MCAPI ::Dimension& getDimension() const;
MCFOLD ::BlockSource& getDimensionBlockSource() const;  // use this for raycasts/getBlock in the actor's dimension
LLNDAPI std::string const& getTypeName() const;          // canonical name e.g. "minecraft:player", "xblockfire:foo"
MCAPI ::ActorType getEntityTypeId() const;
LLNDAPI bool isPlayer() const;
// ids
MCAPI ::ActorRuntimeID getRuntimeID() const;            // ActorRuntimeID{ uint64 rawID } (implicitly convertible to uint64)
MCAPI ::ActorUniqueID const& getOrCreateUniqueID() const; // ActorUniqueID{ int64 rawID }, has operator==, std::hash
// state
virtual bool isAlive() const;   LLNDAPI bool isDead() const;
virtual void kill();
LLNDAPI int getHealth() const;  LLNDAPI int getMaxHealth() const;   // INT (truncated)
MCAPI void heal(int heal);
LLNDAPI bool getStatusFlag(::ActorFlags flag) const;     // isSneaking(), isSprinting(), isSwimming() ... inline wrappers
virtual bool isInvisible() const;   MCAPI void setInvisible(bool value);
MCAPI bool isCreative() const; MCAPI bool isSpectator() const; MCAPI bool isSurvival() const;
// names / tags
MCAPI std::string const& getNameTag() const;
MCAPI void setNameTag(std::string const& name);
LLAPI void setName(std::string const& name);             // setNameTag + refresh() (sends dirty synched data). prefer this
LLAPI void refresh();                                    // _sendDirtyActorData()
MCAPI bool addTag(std::string const&);  MCAPI bool hasTag(std::string const&) const;  MCAPI bool removeTag(std::string const&);  MCAPI bool hasTags() const;
// ownership
virtual void setOwner(::ActorUniqueID const ownerId);    MCAPI ::Mob* getOwner() const;   MCAPI ::ActorUniqueID const getOwnerId() const;
```

Player-specific (`$INC/mc/world/actor/player/Player.h`):

```cpp
LLNDAPI std::string getRealName() const;                // the account/gamertag name
virtual std::string getXuid() const;                    // "" for simulated players
LLNDAPI mce::UUID const& getUuid() const;               // .asString() to print (UNVERIFIED method name; check mce/UUID.h)
LLNDAPI NetworkIdentifier const& getNetworkIdentifier() const;
LLNDAPI SubClientId const& getClientSubId() const;
LLAPI void sendMessage(std::string_view msg) const;     // plain chat text to this player
LLAPI void disconnect(std::string_view reason) const;
LLNDAPI bool isOperator() const;
LLNDAPI int getSelectedItemSlot() const;
LLNDAPI ItemStack const& getSelectedItem() const;       // CONST ref
LLAPI void setSelectedItem(ItemStack const& item) const;
MCAPI ::ItemStack const& setSelectedSlot(int slot);
MCAPI ::GameType getPlayerGameType() const;
virtual void setPlayerGameType(::GameType gameType);    // ServerPlayer overrides (sends packet). GameType: Survival=0 Creative=1 Adventure=2 Default=5 Spectator=6 (mc/world/level/GameType.h)
virtual std::string  getXuid() const;
virtual void sendNetworkPacket(::Packet& packet) const; // send a vanilla packet to this player
LLNDAPI optional_ref<ConnectionRequest const> getConnectionRequest() const;
```

Fetching players (`$INC/mc/world/level/Level.h`):

```cpp
virtual void forEachPlayer(::std::function<bool(::Player&)> callback) /*override*/;           // return true to keep iterating (standard BDS semantic; UNVERIFIED -> return true always unless you want to stop)
virtual void forEachPlayer(::std::function<bool(::Player const&)> callback) const;
virtual ::Player* getPlayer(::std::string const& name) const;
virtual ::Player* getPlayer(::mce::UUID const& uuid) const;
virtual ::Player* getPlayer(::ActorUniqueID entityID) const;
virtual ::Player* getPlayerByXuid(::std::string const& xuid) const;
virtual ::Actor* fetchEntity(::ActorUniqueID actorId, bool getRemoved) const;
virtual ::Actor* getRuntimeEntity(::ActorRuntimeID actorId, bool getRemoved) const;
virtual ::std::vector<::Actor*> getRuntimeActorList() const;                 // ALL actors (also in ILevel.h)
virtual ::std::unordered_map<::mce::UUID, ::PlayerListEntry> const& getPlayerList() const;
```
Also `Dimension::forEachPlayer(::brstd::function_ref<bool(::Player&)>) const` (`mc/world/level/dimension/Dimension.h`).
Also `ll::service::PlayerInfo::getInstance()` (`ll/api/service/PlayerInfo.h`): `fromUuid/fromXuid/fromName(...) -> optional_ref<PlayerInfoEntry const>`, `entries()` generator (includes offline players).

Casting: `Actor` -> `Player`: check `actor.isPlayer()` then `static_cast<Player*>(&actor)`; or `Player::tryGetFromEntity(EntityContext&, bool)`. For ServerPlayer: `static_cast<ServerPlayer&>(player)` (only server-side players exist on BDS; simulated players are ServerPlayer too).

Snippet:

```cpp
auto& level = *ll::service::getLevel();
level.forEachPlayer([&](Player& p) {
    Vec3 eye  = p.getHeadPos();
    Vec3 look = p.getViewVector();
    Vec2 rot  = p.getRotation();       // x=pitch y=yaw (verify)
    p.sendMessage("xuid=" + p.getXuid());
    return true;
});
```

### Teleport

```cpp
LLAPI void teleport(class Vec3 const& pos, DimensionType dimId, class Vec2 const& rotation);   // absolute rotation (impl converts to relative; uses TeleportCommand::applyTarget)
LLAPI void teleport(class Vec3 const& pos, DimensionType dimId);
virtual void teleportTo(::Vec3 const& pos, bool shouldStopRiding, int cause, int sourceEntityType, bool keepVelocity); // raw engine method, Player/Mob override
```
`pos` here is in the same coordinate space as `getPosition()`/`/tp` (feet position per LL impl via TeleportCommand::computeTarget; UNVERIFIED whether a player's `teleport(pos)` expects feet or engine pos - the impl feeds it to TeleportCommand which takes the command (feet) position, so use feet coords). Use `actor.getDimensionId()` for same-dimension teleport. Impl: `ll-src/src/mc/world/actor/Actor.cpp:173`.

### Health

- Read: `getHealth()`/`getMaxHealth()` (ints). Heal: `heal(int)`.
- Set absolute: `BaseAttributeMap` (`$INC/mc/world/attribute/BaseAttributeMap.h`):
  ```cpp
  LLNDAPI bool setCurrentValue(Attribute const& attribute, float value);
  LLNDAPI bool setMaxValue(Attribute const& attribute, float value);
  LLNDAPI bool setDefaultValue(Attribute const& attribute, float value);
  ```
  Actor accessor: `MCAPI ::gsl::not_null<::BaseAttributeMap*> getAttributes();` (non-const overload) and `MCAPI ::AttributeInstanceConstRef getAttribute(::Attribute const&) const;`
  Attribute ids (`$INC/mc/world/attribute/SharedAttributes.h`): `SharedAttributes::HEALTH()`, `MOVEMENT_SPEED()`, `ABSORPTION()`, `KNOCKBACK_RESISTANCE()`, `ATTACK_DAMAGE()`, `JUMP_STRENGTH()`, `LUCK()`, `FOLLOW_RANGE()` (all `MCAPI static ::Attribute const& X();`).
  ```cpp
  actor.getAttributes()->setCurrentValue(SharedAttributes::HEALTH(), 20.0f);   // UNVERIFIED that it syncs to client immediately; BaseAttributeMap::setDirty(AttributeInstance const&) exists (LLAPI void setDirty). Normal engine tick sends dirty attributes.
  ```
- `AttributeInstance` direct fields: `mCurrentValue`, `mCurrentMaxValue`, `mCurrentMinValue`, `mDefaultValue` (TypedStorage<4,4,float>). Prefer the map setters.

### Damage (`ActorDamageSource`, `$INC/mc/world/actor/ActorDamageSource.h`, `ActorDamageByActorSource.h`, `ActorDamageByChildActorSource.h`)

Easiest, LL helper (`Actor.h`):

```cpp
LLAPI bool hurtByCause(
    float damage,
    ::SharedTypes::Legacy::ActorDamageCause cause = ::SharedTypes::Legacy::ActorDamageCause::Override,
    optional_ref<Actor> attacker = std::nullopt);
```
Impl (`ll-src/src/mc/world/actor/Actor.cpp:124`): with attacker -> `_hurt(ActorDamageByActorSource(attacker, cause), damage, HurtParameters(true,false))` (knockback=true, ignition=false), without -> plain `ActorDamageSource(cause, {})`. Return = `ActorHurtResult` converted to bool (UNVERIFIED conversion; treat as "damage applied").
Cause enum `SharedTypes::Legacy::ActorDamageCause` (`$INC/mc/deps/shared_types/legacy/actor/ActorDamageCause.h`): None=-1, Override=0, Contact=1, EntityAttack=2, Projectile=3, Suffocation, Fall=5, Fire=6, FireTick, Lava, Drowning, BlockExplosion=10, EntityExplosion=11, Void=12, SelfDestruct, Magic=14, Wither, Starve, Anvil, Thorns, FallingBlock, Piston, FlyIntoWall, Magma, Fireworks, Lightning, Charging, Temperature, Freezing, Stalactite, Stalagmite, RamAttack, SonicBoom, Campfire, SoulCampfire, MaceSmash=34, All=35.

Manual control:
```cpp
// ctors (MCAPI)
ActorDamageSource(::SharedTypes::Legacy::ActorDamageCause cause, ::std::string deathMessageOverride);
ActorDamageByActorSource(::Actor const& actor, ::SharedTypes::Legacy::ActorDamageCause cause);
ActorDamageByChildActorSource(::Actor const& childActor, ::Actor const& actor, ::SharedTypes::Legacy::ActorDamageCause cause); // child=projectile, actor=owner/killer
// apply
MCAPI ::ActorHurtResult hurt(::ActorDamageSource const& source, float damage, ::HurtParameters const& hurtParameters);
virtual ::ActorHurtResult _hurt(::ActorDamageSource const&, float damage, ::HurtParameters const&);
// HurtParameters (mc/world/actor/HurtParameters.h) : struct { TypedStorage bool mKnockback; bool mIgnition; optional<Vec3> mAimDirection; float mExtraKnockbackPower; }
```
`HurtParameters(true,false)` is used in LL's .cpp (a ctor that is not shown in the header, so in your plugin set fields: `HurtParameters hp{}; hp.mKnockback = false; ...` - UNVERIFIED that value-init gives zeros; set all four fields explicitly).
Damage source getters (virtual): `getDamagingEntityUniqueID()`, `getEntityUniqueID()`, `getDamagingEntityType()`, `isFire()`, ... For a killer lookup: `level.fetchEntity(src.getDamagingEntityUniqueID(), false)`.
`mCause` is public member of ActorDamageSource.
Hurt is reduced by armor/resistance for causes where `isReducedByArmorReduction()`; cause `Override` (0) bypasses armor and resistance (same as script `applyDamage` default) - UNVERIFIED but standard BDS behaviour. Note: `_hurt` goes through `Mob::_hurt` and respects invulnerability frames (hurt cooldown, `mInvulnerableTime`) - for rapid fire (multi-shot) you may see ignored hits. UNVERIFIED; test.

Death & damage events (LL events): `ll::event::ActorHurtEvent` (`$INC/ll/api/event/entity/ActorHurtEvent.h`: `Cancellable<ActorEvent>`, `source()`, `damage()` returns `float&` -> you can change damage). CAUTION: in the LL source its hook is on `ScriptActorGameplayHandler::$handleEvent(ActorBeforeHurtEvent&)` (script gameplay handler) - UNVERIFIED that it fires when no script module is loaded; if it doesn't, hook `Actor::_hurt`/`Mob::_hurt` yourself with `LL_TYPE_INSTANCE_HOOK`. Other events: `MobDieEvent(Mob&, ActorDamageSource const&)` (`entity/MobDieEvent.h`), `PlayerDieEvent(Player&, ActorDamageSource const&)` (`player/PlayerDieEvent.h`), `PlayerAttackEvent(Player& src, Actor& target, ActorDamageCause const&)` Cancellable (`player/PlayerAttackEvent.h`), `PlayerRespawnEvent`, `PlayerJoinEvent(ServerPlayer&)`, `PlayerDisconnectEvent`, `ServerLevelTickEvent(Level&)` (`world/ServerLevelTickEvent.h` - per-tick callback), `PlayerPickUpItemEvent`, `PlayerSneakingEvent` etc. (`player/PlayerSneakEvent.h`... see `$INC/ll/api/event/player/`), `ServerStartedEvent`, `ServerStoppingEvent` (`event/server`).

Listener registration:
```cpp
auto& bus = ll::event::EventBus::getInstance();
auto l = bus.emplaceListener<ll::event::PlayerUseItemEvent>([](ll::event::PlayerUseItemEvent& ev) { ... ev.cancel(); });
// bus.removeListener(l);   (LLAPI bool removeListener(ListenerPtr const&, EventIdView const&) + template overloads)
```
(Event bus details belong to the core-API notes.)

### Knockback / velocity

- There is NO `Actor::setVelocity` in this header set. Available:
  ```cpp
  virtual void lerpMotion(::Vec3 const& delta);   // Actor.h:382 ; sets motion (per-tick delta, in blocks/tick). Standard BDS: Actor::lerpMotion = mPosDelta = delta
  // Mob.h:107
  virtual void knockback(::Actor* source, float damage, float xd, float zd, ::KnockbackParameters const& parameters);
  ```
  `KnockbackParameters` (`$INC/mc/entity/utilities/KnockbackParameters.h`) is opaque (`UntypedStorage` fields with hash names, ctor/copy deleted by default) -> cannot build one portably. UNVERIFIED how to construct. Use `lerpMotion`.
- Raw write: `getPosDelta()` returns `Vec3 const&` into `mBuiltInComponents->mStateVectorComponent->mPosDelta` (`$INC/mc/deps/vanilla_components/StateVectorComponent.h`: `mPos, mPosPrev, mPosDelta`). `const_cast<Vec3&>(actor.getPosDelta()) = v;` works for non-player actors (UNVERIFIED but struct layout verified).
- PLAYERS: the server does not own player movement (client-authoritative-ish). After setting server-side motion you must send a `SetActorMotionPacket` to that player. Header `$INC/mc/network/packet/SetActorMotionPacket.h`: `class SetActorMotionPacket : public ll::PayloadPacket<SetActorMotionPacketPayload>` with payload `{ ActorRuntimeID mRuntimeId; Vec3 mMotion; PlayerInputTick mTick; }`, payload ctor `MCAPI explicit SetActorMotionPacketPayload(::Actor const& entity);`. Create with `MinecraftPackets::createPacket(MinecraftPacketIds::SetActorMotion)` (`mc/network/MinecraftPackets.h`: `MCAPI static std::shared_ptr<Packet> createPacket(MinecraftPacketIds)`; enum value name UNVERIFIED - check `mc/network/MinecraftPacketIds.h`), cast to `SetActorMotionPacket`, set `mRuntimeId`/`mMotion`, then `pkt->sendTo(player)` (`LLAPI void Packet::sendTo(Player const&) const`, `$INC/mc/network/Packet.h:48`). Alternative: `player.sendNetworkPacket(*pkt)`.
  Fallback that is proven to work and simple: `/camera`-free approach = run command `/knockback`?? NOT AVAILABLE in all versions (UNVERIFIED). Another fallback: `/effect @s levitation`/`/tp` small offsets. For recoil prefer client-side (scripted camera shake / resource-pack) or `applyKnockback` via ServerPlayer::knockback hook-less call: `static_cast<Mob&>(player).knockback(nullptr, 0.f, dx, dz, params)` needs KnockbackParameters (see above).

### Effects (`$INC/mc/world/effect/`)

```cpp
// MobEffectInstance.h
MCAPI MobEffectInstance(uint id, ::EffectDuration duration);            // EffectDuration { int mValue; }  (ticks)
//   public members: mId, mDuration, mAmplifier(int), mAmbient, mEffectVisible (bool) ... set after ctor to hide particles:
//   inst.mEffectVisible = false; inst.mAmplifier = 1; inst.mAmbient = false;
// Actor.h
MCAPI void addEffect(::MobEffectInstance const& effect);
MCAPI void removeEffect(int effectId);
MCAPI ::MobEffectInstance const* getEffect(uint effectId) const;        // nullptr if absent
MCFOLD ::std::vector<::MobEffectInstance> const& getAllEffects() const;
// MobEffect.h
MCAPI static ::MobEffect const* getByName(::std::string const& name);
MCAPI static ::std::string getNameById(uint effectId);
// MobEffectIds.h  (enum class MobEffectIds : uint)
Empty=0 MovementSpeed=1 MovementSlowdown=2 DigSpeed=3 DigSlowdown=4 DamageBoost=5 Heal=6 Harm=7 Jump=8 Confusion=9 Regeneration=10
DamageResistance=11 FireResistance=12 WaterBreathing=13 Invisibility=14 Blindness=15 NightVision=16 Hunger=17 Weakness=18 Poison=19
Wither=20 HealthBoost=21 Absorption=22 Saturation=23 Levitation=24 FatalPoison=25 ConduitPower=26 SlowFalling=27 BadOmen=28 VillageHero=29
Darkness=30 TrialOmen=31 WindCharged=32 Weaving=33 Oozing=34 Infested=35 RaidOmen=36 BreathOfTheNautilus=37
```
Mapping: speed=1, slowness=2, instant_health=Heal(6, instantaneous: use duration 1 and amplifier), resistance=DamageResistance(11), blindness=15, darkness=30.
```cpp
MobEffectInstance eff(static_cast<uint>(MobEffectIds::Blindness), EffectDuration{60 /*ticks*/});  // EffectDuration is aggregate with TypedStorage<4,4,int> mValue; brace-init OK? UNVERIFIED -> may need `EffectDuration d; d.mValue = 60;`
eff.mAmplifier = 0; eff.mEffectVisible = false;
player.addEffect(eff);
player.removeEffect((int)MobEffectIds::Blindness);
```
Fallback via command: `effect @s blindness 3 0 true`.

### Armor / equipment / inventory

```cpp
// Mob.h
LLAPI void refreshInventory();                                                   // resend inventory/equipment (use after changing items)
LLNDAPI ItemStack const& getItemSlot(::SharedTypes::Legacy::EquipmentSlot slot) const;
virtual bool setItemSlot(::SharedTypes::Legacy::EquipmentSlot slot, ::ItemStack const& item);
virtual void sendInventory(bool shouldSelectSlot);
// Actor.h
LLNDAPI ItemStack const& getArmor(::SharedTypes::Legacy::ArmorSlot slot) const;
LLNDAPI ItemStack const& getOffhandSlot() const;
LLNDAPI ::ItemStack const& getEquippedSlot(::SharedTypes::Legacy::EquipmentSlot slot) const;
// Player.h
virtual void setArmor(::SharedTypes::Legacy::ArmorSlot slot, ::ItemStack const& item);   // ServerPlayer overrides
virtual void setOffhandSlot(::ItemStack const& item);
virtual ::ItemStack const& getCarriedItem() const;  virtual void setCarriedItem(::ItemStack const& item);
LLNDAPI Inventory& getInventory() const;
LLAPI bool addAndRefresh(class ItemStack& item);            // give item + refresh; false if not fully added
virtual void sendInventory(bool shouldSelectSlot);          // Player.h:627
// enums
ArmorSlot (mc/deps/shared_types/legacy/actor/ArmorSlot.h): Head=0 Torso=1 Legs=2 Feet=3 Body=4
EquipmentSlot (mc/deps/shared_types/legacy/EquipmentSlot.h): Mainhand=0 Offhand=1 Head=2 Torso=3 Legs=4 Feet=5 Body=6 Hotbar=7 Inventory=8 ...
HandSlot (mc/world/item/HandSlot.h): Mainhand=0 Offhand=1
```
Inventory (`mc/world/actor/player/Inventory.h`, derives FillingContainer -> Container; `mc/world/Container.h`):
```cpp
virtual ::ItemStack const& getItem(int slot) const;                // Container.h:125
virtual void setItem(int slot, ::ItemStack const& item);           // Inventory.h:31
virtual bool add(::ItemStack& item);                                // Inventory.h:21
virtual void removeItem(int slot, int count);
virtual void removeAllItems();                                     // clear whole inventory (hotbar+main)
virtual int  getContainerSize() const;
LLNDAPI optional_ref<ItemStack> getItemNonConst(int index);        // mutable access (Container.h:58) -> edit NBT/count in place
virtual void setContainerChanged(int slot);                        // mark slot dirty so it syncs
```
Clear inventory pattern: `player.getInventory().removeAllItems(); player.setArmor(ArmorSlot::Head, ItemStack{}); ... ; player.setOffhandSlot(ItemStack{}); player.refreshInventory();` (`refreshInventory` is on Mob; Player inherits). Fallback command: `clear @s`.
Pitfall: `ItemStack` default ctor yields a null/air item (use `isNull()`); `getSelectedItem()` is const and is a COPY-less reference into the inventory. To mutate (e.g. write ammo into user data) use `player.getInventory().getItemNonConst(player.getSelectedItemSlot())`, then `inv.setContainerChanged(slot)` or `player.refreshInventory()` / `sendInventory(false)`. Changing a stack invalidates client prediction -> always refresh.

## 2. ItemStack (`$INC/mc/world/item/ItemStack.h`, `ItemStackBase.h`)

Construction (IMPORTANT: this version's `ItemStack` has NO name constructor; the doc in LL repo (`ItemStack{"diamond",1}`) is outdated for this header):
```cpp
// ItemStack.h
MCAPI ItemStack();                                  // null/air item
MCAPI ItemStack(::ItemStack const& rhs);
MCAPI ::ItemStack clone() const;
MCAPI static ::ItemStack fromTag(::CompoundTag const& tag);
// ItemStackBase.h  (ItemStack derives from it; its ctors are not inherited)
virtual void reinit(::std::string_view const name, int count, int auxValue);   // PUBLIC virtual: use this to build from a name
virtual void reinit(::Item const& item, int count, int auxValue);
virtual void reinit(::Block const& block, int count);
MCAPI void init(::Item const& item, int count, int auxValue, ::CompoundTag const* userData, bool doRemap);
// CommandUtils.h (namespace CommandUtils? file-level free functions; see header): 
MCAPI ::ItemStack createItemStack(::std::string const& itemName, int amount, int data);   // mc/server/commands/CommandUtils.h:56 (inside namespace CommandUtils - UNVERIFIED namespace; file has `namespace CommandUtils {`)
```
Recommended:
```cpp
ItemStack item;                                   // null
item.reinit("xblockfire:ak47", 1, 0);             // name incl. namespace; if unknown identifier the stack stays null -> check item.isNull()
if (item.isNull()) { /* unknown item */ }
```
Core API:
```cpp
LLNDAPI std::string getTypeName() const;          // "xblockfire:ak47" (full name, no "item." prefix; impl ll-src/src/mc/world/item/ItemStackBase.cpp:7)
LLNDAPI std::string getDescriptionName() const;
MCAPI std::string getName() const;  MCAPI std::string getRawNameId() const;
MCAPI bool isNull() const;
uchar mCount;                                     // public field (ItemStackBase.h:83); use set(int) to change
MCAPI void set(int inCount);   inline add(int)/remove(int)
MCAPI uchar getMaxStackSize() const;
MCAPI short getDamageValue() const;  LLAPI void setDamageValue(short);
LLNDAPI short getAuxValue() const;
MCAPI void setCustomName(::Bedrock::Safety::RedactableString const& name);  // NOTE param type; from std::string: Bedrock::Safety::RedactableString{"..."} (UNVERIFIED ctor; header mc/deps/core/... search RedactableString.h)
MCAPI std::string getCustomName() const;  MCAPI void resetHoverName();
MCAPI void setCustomLore(::std::vector<::std::string> const& lore);
MCAPI ::std::vector<::std::string> getCustomLore() const;
// user data NBT
std::unique_ptr<CompoundTag> mUserData;           // public member (ItemStackBase.h:80) - may be null
MCAPI void setUserData(::std::unique_ptr<::CompoundTag> tag);
MCAPI std::unique_ptr<CompoundTag> save(::SaveContext const&) const;
```
Per-item runtime state (ammo etc.) via user data:
```cpp
if (!item.mUserData) item.setUserData(std::make_unique<CompoundTag>());
(*item.mUserData)["xbf_ammo"] = 30;                          // int -> IntTag (CompoundTagVariant ctor for integral by size: 1B=ByteTag 2B=Short 4B=Int 8B=Int64)
int ammo = item.mUserData && item.mUserData->contains("xbf_ammo", Tag::Int)
         ? item.mUserData->at("xbf_ammo").get<IntTag>().data : 0;   // IntTag { int data; } (mc/deps/nbt/IntTag.h)
```
CompoundTag API (`$INC/mc/deps/nbt/CompoundTag.h`): `operator[](string_view)` (creates), `at()`, `contains(name)`, `contains(name, Tag::Type)`, `erase(name)`, `putInt/putString/putFloat/putBoolean/putByte/putShort/putInt64/putCompound`, `fromSnbt(string_view)`, `toBinaryNbt()`.
Pitfalls: custom user data makes stacks non-stackable and affects `ItemStack ==` comparisons; `ItemStack::mCount` is `uchar`. Custom name/lore set on a stack in a player slot only reaches the client after refresh/`setContainerChanged`. Items with user data tags that the client's resource pack doesn't expect are fine (arbitrary tags are preserved).

### Item cooldown (`Player.h`, `ItemStackBase.h`, `Item.h`)
```cpp
MCAPI void Player::startItemCooldown(::Item const& item, bool updateClient);                              // uses the item's cooldown component
MCAPI void Player::startItemCooldown(::HashedString const& type, int tickDuration, bool updateClient);   // arbitrary category, ticks
MCAPI int  Player::getItemCooldownLeft(::HashedString const& category) const;      // ticks
MCAPI bool Player::isItemOnCooldown(::HashedString const& category) const;
MCAPI float Player::getItemCooldownProgress(::HashedString const&) const;
MCAPI bool ItemStackBase::isOnCooldown(::Player& player, ::SharedTypes::ItemCooldownType type) const;   // ItemCooldownType { Use=0, Attack=1 }
MCAPI void ItemStackBase::startCooldown(::Player& player, ::SharedTypes::ItemCooldownType type) const;
// Item.h virtuals: getCooldownCategory() -> HashedString const&, getCooldownDuration() -> int, getCooldownType()
```
`minecraft:cooldown` item component (JSON, `{"category": "...", "duration": seconds}`) is enforced by the engine: right-click (use) while cooldown is active is rejected and the client shows the cooldown overlay; the server starts the cooldown after a successful use. `use_modifiers` / `minecraft:use_modifiers` ({use_duration, movement_modifier}) only scales client movement while "using" and defines the use duration (affects `Item::getMaxUseDuration` which is `virtual int getMaxUseDuration(ItemStack const*) const`); UNVERIFIED exact engine interplay. For custom fire-rate, manage your own tick timestamp in plugin state (do not rely on cooldown) or call `startItemCooldown(HashedString("xbf_ak47"), ticks, true)` which also draws the client overlay; `HashedString` ctor from `char const*`/string (UNVERIFIED, standard).

## 3. Using / right-click / charge detection

LL provides (all in `$INC/ll/api/event/player/`):

| Event | Header | Hooks (from ll-src) | Notes |
|---|---|---|---|
| `PlayerUseItemEvent : Cancellable<PlayerRightClickEvent>` (`ItemStack& item()`; ctor `(Player&, ItemStack&)`) | `PlayerUseItemEvent.h` | `PlayerTransactionSubject::$baseUseItem(ItemStack&, HandSlot const)` -> returns false if cancelled | Fires when the client sends an ItemUse transaction for an item without a block target (right-click in air / use). Player is from `mUnk18866d.as<Player&>()`. Fires **once per use request**; holding right-click on a "chargeable" item does not refire. |
| `PlayerInteractBlockEvent` | `PlayerInteractBlockEvent.h` | `GameMode::$useItemOn(ItemStack&, BlockPos const&, uchar face, Vec3 const& hit, HandSlot, Block const*, bool isFirstEvent)` | right-click on a block with item. Has `isFirstEvent` param in hook: guard against repeated hold-fire. |
| `PlayerSwingEvent : PlayerLeftClickEvent` | `PlayerSwingEvent.h` | `ServerNetworkHandler::$handle(NetworkIdentifier const&, AnimatePacket const&)` where `packet.mAction == Swing` | left-click swing (also fires when attacking / mining). |
| `PlayerAttackEvent` | `PlayerAttackEvent.h` | | entity hit |
| `PlayerSneaking/Sneaked/Sprinting/Sprinted` | `PlayerSneakEvent.h`, `PlayerSprintEvent.h` | PlayerActionPacket handler (`PlayerActionType::StartSneaking` ...) | |

Start/stop (charge) of item use - no LL event exists; use hooks with the macros in `$INC/ll/api/memory/Hook.h` (`LL_TYPE_INSTANCE_HOOK(DefName, HookPriority::Normal, Type, &Type::$method, Ret, args...)`, then `memory::HookRegistrar<DefName>` or `LL_AUTO_TYPE_INSTANCE_HOOK` for auto register; call `origin(...)`; use `$method` thunk names). Candidates (all signatures verified in headers):
```cpp
// Item.h  (virtual; the engine entry for "use"/"release")
virtual ::ItemStack& use(::ItemStack& item, ::Player& player, ::HandSlot handSlot) const;                   // $use  (Item.h:708) - called on use start for any item (right-click down)
virtual ::ItemUseMethod useTimeDepleted(::ItemStack& inoutInstance, ::Level* level, ::Player* player) const; // $useTimeDepleted (Item.h:724) - use duration ran out (fully "charged")
virtual void releaseUsing(::ItemStack& item, ::Player* player, int durationLeft) const;                      // $releaseUsing (Item.h:726) - player released the button before completion; durationLeft = remaining ticks => charge = maxUse - durationLeft
virtual int  getMaxUseDuration(::ItemStack const* instance) const;
// Player.h
MCAPI void Player::startUsingItem(::ItemStack const& instance, int duration);   // begins "using" (sets mItemInUse, PlayerItemInUse{mItem, mSlot, mShouldEmitGameEvents}); this is what chargeable items (bow/crossbow/custom with minecraft:use_modifiers) call
MCAPI void Player::stopUsingItem();
MCAPI void Player::releaseUsingItem();                                           // GameMode::releaseUsingItem() forwards here (virtual void GameMode::releaseUsingItem())
MCAPI void Player::completeUsingItem();
virtual int Player::getItemUseDuration() const;                                  // ticks used so far? (UNVERIFIED direction; PlayerItemInUse::getUsedDuration(EntityContext const&) exists too: mc/world/actor/player/PlayerItemInUse.h)
// GameMode.h
virtual bool GameMode::useItem(::ItemStack& item, ::HandSlot handSlot);          // $useItem  (GameMode.h:257)
MCAPI bool GameMode::baseUseItem(::ItemStack const& item, ::HandSlot handSlot);
virtual void GameMode::releaseUsingItem();                                       // $releaseUsingItem (GameMode.h:275)
```
Client signalling: right-click-hold start arrives as `PlayerActionType::StartUsingItem = 37` in `PlayerActionPacket` (`$INC/mc/network/packet/PlayerActionType.h`; payload fields `mPos, mFace, mAction, mRuntimeId`) and the ItemUse inventory transaction; release arrives as `InventoryTransaction` ItemRelease (`ServerNetworkHandler::$handle(NetworkIdentifier const&, std::shared_ptr<InventoryTransactionPacket>)`, header line 477) which ends up in `GameMode::releaseUsingItem`; hook `ServerNetworkHandler::$handle(NetworkIdentifier const&, PlayerActionPacket const&)` like LL does in `ll-src/src/ll/api/event/player/PlayerSneakAndSprintEvent.cpp` (use `thisFor<NetEventCallback>()->_getServerPlayer(id, packet.mSenderSubId)`) to catch `StartUsingItem`. Also `PlayerAuthInputPacketPayload::InputData` (`mc/network/packet/PlayerAuthInputPacketPayload.h`) has `PerformItemInteraction = 34` and other flags (e.g. use `StartUsingItem`-style flags: UNVERIFIED which exist - grep the enum).
Recommended design for a gun addon: (a) items declared in the behavior pack with `minecraft:use_modifiers`/`minecraft:chargeable` -> hook `Item::releaseUsing`/`Player::startUsingItem` to learn start/stop of hold; (b) or poll each `ServerLevelTickEvent` using `player.mItemInUse` (public `TypedStorage<8,168,PlayerItemInUse> mItemInUse` at Player.h:386) - UNVERIFIED reliability; (c) for plain right-click (semi-auto), `PlayerUseItemEvent` is enough. Auto-fire = need hold detection => (a).
How the old Script API maps: `itemStartUse` ~ `Player::startUsingItem` / `Item::use`; `itemStopUse`/`itemReleaseUse` ~ `Item::releaseUsing`; `itemUse` ~ `PlayerUseItemEvent`; `itemCompleteUse` ~ `Item::useTimeDepleted` / `Player::completeUsingItem`.

## 4. Entities: spawn / despawn / query

Spawn (`$INC/mc/world/level/Spawner.h`; get via `Level::getSpawner()` -> `virtual ::Spawner& getSpawner() const` at Level.h:483):
```cpp
virtual ::Mob*       spawnMob(BlockSource& region, ActorDefinitionIdentifier const& id, Actor* spawner, Vec3 const& pos, bool naturalSpawn, bool surface, bool fromSpawner);
virtual ::ItemActor* spawnItem(BlockSource& region, ItemStack const& inst, Actor* spawner, Vec3 const& pos, int throwTime);
virtual ::Actor*     spawnProjectile(BlockSource& region, ActorDefinitionIdentifier const& id, Actor* spawner, Vec3 const& position, Vec3 const& direction);
```
`ActorDefinitionIdentifier` (`mc/world/actor/ActorDefinitionIdentifier.h`): `explicit ActorDefinitionIdentifier(std::string const& fullName)`, `explicit ActorDefinitionIdentifier(char const*)`, `(ActorType, std::string initEvent)`, `(std::string nameSpace, std::string identifier, std::string initEvent)`.
`spawnProjectile(region, id, spawner, pos, direction)`: vanilla uses `direction` as the velocity-direction (magnitude may be used as speed; UNVERIFIED -> pass `dir * speed`); `spawner` becomes the owner (for kill credit). Works for any entity identifier (also non-projectile custom entities) - UNVERIFIED for non-projectiles.
```cpp
auto& level = player.getLevel();
auto& region = player.getDimensionBlockSource();
ActorDefinitionIdentifier id("xblockfire:bullet");
Actor* bullet = level.getSpawner().spawnProjectile(region, id, &player, player.getHeadPos(), player.getViewVector() * 3.0f);
```
Other spawn paths:
- `CommandUtils::spawnEntityAt(BlockSource& region, Vec3 const& pos, ActorDefinitionIdentifier const& type, ActorUniqueID& id, Actor* summoner) -> Actor*` (`mc/server/commands/CommandUtils.h:79`, free function in namespace `CommandUtils`; `id` is an out-param).
- NBT based (LL): `LLAPI optional_ref<Actor> BlockSource::spawnActor(CompoundTag const&)` (CompoundTag needs `identifier`, `Pos` list etc.).
- Command fallback: `summon xblockfire:bullet ~ ~ ~`.
- Clone: `LLAPI optional_ref<Actor> Actor::clone(Vec3 const& pos, optional<DimensionType>) const`.
Set velocity on spawned entity: `bullet->lerpMotion(vel)` (blocks/tick) - see section 1. Set owner: `bullet->setOwner(player.getOrCreateUniqueID())`.
Remove:
```cpp
virtual void Actor::remove();      // mark removed (immediate)
virtual void Actor::despawn();     // despawn (what script `remove()` / /event despawn uses; recommended for projectiles/markers)
virtual void Actor::kill();        // dies normally (loot, death anim)
```
(Verify behavior: `despawn()` -> `Actor::$despawn` MCAPI. For players do NOT call remove/despawn; use `disconnect`/`kill`.)

Query / iteration:
```cpp
// BlockSource.h
LLNDAPI std::vector<Actor*> getEntities(AABB const& range, float extendDistance = 2.0f, ActorType actorType = ActorType::TypeMask, bool ignoreType = false) const;
MCAPI ::std::vector<::Actor*> const& fetchEntities2(::ActorType type, ::AABB const& aabb, bool ignoreTargetType);
virtual ::gsl::span<::gsl::not_null<::Actor*>> fetchEntities(::Actor const* except, ::AABB const& bb, bool useHitbox, bool getDisplayEntities);
// Level.h
virtual ::std::vector<::Actor*> getRuntimeActorList() const;                       // all actors (filter by getTypeName()/dimension)
virtual ::std::vector<::OwnerPtr<::EntityContext>> const& getEntities() const;
virtual Actor* fetchEntity(ActorUniqueID, bool getRemoved) const;
```
There is NO `Dimension::forEachActor`. To find all "xblockfire:bullet" entities: iterate `level.getRuntimeActorList()` and compare `a->getTypeName()` and `a->getDimensionId()`. `AABB` ctor: `AABB(Vec3 const& min, Vec3 const& max)` (`mc/world/phys/AABB.h`), `AABB::aroundRadius(Vec3, float)`.
`Actor::getTypeName()` returns the canonical full name (`ActorDefinitionIdentifier::mCanonicalName`), e.g. `minecraft:player`.

## 5. Blocks / raycast

```cpp
// BlockSource.h (derives IBlockSource)
virtual ::Block const& getBlock(::BlockPos const& pos) const;
virtual ::Block const& getBlock(::BlockPos const& pos, uint layer) const;
virtual bool setBlock(::BlockPos const& pos, ::Block const& block, int updateFlags, ::ActorBlockSyncMessage const* syncMsg, ::BlockChangeContext const& changeSourceContext);
MCAPI bool setBlock(::BlockPos const&, ::Block const&, int updateFlags, std::shared_ptr<BlockActor>, ::ActorBlockSyncMessage const*, ::BlockChangeContext const&);  // 6-arg
virtual bool removeBlock(::BlockPos const& pos, ::BlockChangeContext const& changeSourceContext);
virtual bool hasBlock(::BlockPos const&) const;
virtual bool isSolidBlockingBlock(int x, int y, int z) const;
virtual bool isInWall(Vec3 const&) const;
MCAPI bool isUnobstructedByEntities(AABB const&, Actor const* ignoreEntity);
// Block.h
[[nodiscard]] std::string const& getTypeName() const;   // "minecraft:stone" (Block::getBlockType().getTypeName())
LLNDAPI bool isAir() const;
static optional_ref<Block const> tryGetFromRegistry(HashedString const& name);   // + overloads with data/states/CompoundTag
[[nodiscard]] ushort getData() const;  [[nodiscard]] Material const& getMaterial() const;
inline bool hasProperty(BlockProperty type) const;
// BlockType.h
virtual bool isSlabBlock() const;                         // access: block.getBlockType().isSlabBlock()
```
There is no `Block::isSolid()` public: `MCAPI bool _isSolid() const;` (Block.h:138; cached into `mCachedComponentData->mIsSolid`). Use `BlockSource::isSolidBlockingBlock(x,y,z)`, or `block.getBlockType().isSlabBlock()` / compare `getTypeName()` strings for slabs/glass/leaves.
`setBlock` pitfalls: `BlockChangeContext` ctor (mc/world/level/BlockChangeContext.h; UNVERIFIED) - simplest is the 3-arg inherited IBlockSource style; if too complex use command `setblock x y z <type>` as fallback.
```cpp
auto const& b = region.getBlock(BlockPos{x, y, z});          // BlockPos(int,int,int); also BlockPos(Vec3 const&) (used in ll-src Actor.cpp)
if (!b.isAir() && b.getTypeName() == "minecraft:glass") {...}
```
Raycast (block): 
```cpp
virtual ::HitResult clip(::Vec3 const& A, ::Vec3 const& B, bool checkAgainstLiquid, ::ShapeType shapeType, int maxDistance,
                         bool ignoreBorderBlocks, bool fullOnly, ::Actor* actor,
                         ::std::function<bool(::BlockSource const&, ::Block const&, bool)> const& shouldCheckBlock,
                         bool stopOnFirstLiquidHit) const;
virtual ::HitResult clip(::ClipParameters const& parameters) const;
```
LL's own use (`ll-src/src/mc/world/actor/Actor.cpp:132` traceRay): `region.clip(origin, origin + dir*tMax, true /*liquid*/, ShapeType::Outline /*or Collision*/, (int(tMax)+1)*2, false, false, nullptr, [](auto&&...){return true;}, false)`. `ShapeType` in `mc/world/level/ShapeType.h` (values UNVERIFIED: Outline, Collision, ...). `shouldCheckBlock(region, block, isSourceLiquid)` returns true to test the block => return false for blocks bullets pass through (glass, leaves, air-like).
Combined LL helper (block + entity, from head along view vector):
```cpp
LLNDAPI class HitResult traceRay(float tMax = 5.5f, bool includeActor = true, bool includeBlock = true,
    std::function<bool(class BlockSource const&, class Block const&, bool)> const& blockCheckFunction = ...) const;   // Actor member
```
HitResult (`$INC/mc/world/phys/HitResult.h`): fields `Vec3 mStartPos; Vec3 mRayDir; HitResultType mType; uchar mFacing; BlockPos mBlock; Vec3 mPos; WeakEntityRef mEntity; AABB mEntityAABB; bool mIsHitLiquid; uchar mLiquidFacing; BlockPos mLiquid; Vec3 mLiquidPos; bool mIndirectHit;` `explicit operator bool()` is true for Tile or Entity hit. `HitResultType` enum (`mc/world/phys/HitResultType.h`): Tile, Entity, EntityOutOfRange, NoHit (UNVERIFIED exact names; `HitResultType::Tile` and `::Entity` are used in headers). `MCAPI ::Actor* HitResult::getEntity() const;`
Entity ray (precise hitbox): `HitDetection::getClosestHitResult(BlockSource&, Actor* attacker, Actor* ignore, Vec3 const& from, Vec3 const& to) -> HitResult` (`mc/world/phys/HitDetection.h`, used in traceRay; parameter order per LL usage: `(getDimensionBlockSource(), (Actor*)this, (Actor*)this, origin, origin + rayDir * tMax)`). Manual alternative for per-bullet entity hit: `AABB::intersectSegment(...)` / `AABB::clip(Vec3 a, Vec3 b) -> AABBHitResult` (`MCAPI ::AABBHitResult clip(::Vec3 const& a, ::Vec3 const& b) const;` fields `mStartPos,mRayDir,mPos,mBlock,mFacing,mIsHit`) on each candidate from `getEntities(range)`.
Typical hitscan:
```cpp
Vec3 o = p.getHeadPos(); Vec3 d = p.getViewVector();
BlockSource& bs = p.getDimensionBlockSource();
HitResult blk = bs.clip(o, o + d*range, false, ShapeType::Collision, int(range)+1, false, false, &p,
    [](BlockSource const&, Block const& b, bool){ return !b.isAir(); }, false);
Vec3 end = blk ? blk.mPos : o + d*range;
for (Actor* a : bs.getEntities(AABB(min(o,end), max(o,end)), 1.0f)) { if (a == &p) continue; auto h = a->getAABB().clip(o, end); if (h.mIsHit) {...} }
```
(Verify `p.getViewVector()` returns head-direction; for players it is the view direction.)

## 6. Commands (fallback)

```cpp
// $INC/ll/api/command/CommandRegistrar.h
LLNDAPI static CommandRegistrar& getInstance(bool isClientSide);   [[nodiscard]] static CommandRegistrar& getServerInstance();
LLAPI CommandOutput executeCommand(std::string_view commandStr, ::CommandOrigin& origin,
        ::CommandOutputType outputType = CommandOutputType::AllOutput, ::CurrentCmdVersion version = CurrentCmdVersion::Latest) const noexcept;
// origins
ServerCommandOrigin(std::string const& requestId, ServerLevel& level, CommandPermissionLevel permission, DimensionType dimensionType);   // $INC/mc/server/commands/ServerCommandOrigin.h  (console-like, @s resolves to nothing)
PlayerCommandOrigin(::Level& level, ::ActorUniqueID playerId);                                                                              // $INC/mc/server/commands/PlayerCommandOrigin.h  (runs as that player; @s works)
```
Snippets:
```cpp
// as console (e.g. gamerule/time/weather); level must be ServerLevel&
auto& sl = static_cast<ServerLevel&>(*ll::service::getLevel());
ServerCommandOrigin origin("xbf", sl, CommandPermissionLevel::Internal, DimensionType{0});  // DimensionType is a struct/enum wrapper (mc/world/level/dimension/DimensionType.h); UNVERIFIED how to construct overworld => check header
ll::command::CommandRegistrar::getServerInstance().executeCommand("gamerule keepinventory true", origin);
// as player
PlayerCommandOrigin po(player.getLevel(), player.getOrCreateUniqueID());
auto out = CommandRegistrar::getServerInstance().executeCommand("title @s actionbar hi", po);
// out.mSuccessCount (uint), out.mMessages (vector<CommandOutputMessage>) from mc/server/commands/CommandOutput.h
```
Raw alternative: `MinecraftCommands::executeCommand(CommandContext&, bool suppressOutput) const` (`MCAPI ::MCRESULT`), `CommandContext(std::string const& cmd, std::unique_ptr<CommandOrigin> origin, int version)`; the `MinecraftCommands` object comes from `Minecraft::mCommands` (private-ish TypedStorage; `ll::service::getMinecraft()`; UNVERIFIED accessor `getCommands()` - prefer CommandRegistrar).
`CommandPermissionLevel` values: Any, GameDirectors, Admin, Host, Owner, Internal (`mc/server/commands/CommandPermissionLevel.h`; UNVERIFIED exact names).
Command fallbacks for client-visible effects: `/camera @s fade ...`, `/camera @s set minecraft:free ease 0.1 linear pos ... rot ...`, `/camera @s clear`, `/title @s title|subtitle|actionbar <text>`, `/titleraw`, `/inputpermission set @s movement disabled` (and `camera`), `/effect`, `/playsound`, `/particle`, `/tp`, `/event entity @s <event>`. Each parse is slowish; prefer packets/APIs for per-tick use. `sendMessage` for chat text; `title`/actionbar also available as packets (`SetTitlePacket`, `mc/network/packet/SetTitlePacket.h` UNVERIFIED payload fields).

## 7. Game rules, time, weather

```cpp
// Level.h
virtual int  getTime() const;   virtual void setTime(int time);                  // ticks; day = 24000 (UNVERIFIED if relative to total time)
virtual void updateWeather(float rainLevel, int rainTime, float lightningLevel, int lightningTime);
virtual ::GameRules& getGameRules();   virtual ::GameRules const& getGameRules() const;
virtual ::LevelData& getLevelData();
// GameRules.h
MCAPI bool getBool(::GameRuleId ruleType, bool defaultValue) const;              // GameRuleId = NewType<int> (mc/world/level/storage/GameRuleId.h)
MCAPI ::std::unique_ptr<::GameRulesChangedPacket> _setGameRule(::GameRule*, ::std::variant<cereal::NullType,bool,int,float>, ::GameRule::Type, bool returnPacket, bool* pValueValidated, bool* pValueChanged, ::GameRule::ValidationError*);
```
No simple named setter is exposed => set game rules / weather via command fallback (`gamerule pvp false`, `gamerule keepinventory true`, `gamerule doimmediaterespawn true`, `gamerule showdeathmessages false`, `weather clear`, `time set day`). Time/weather API (`setTime`, `updateWeather(0,0,0,0)` = clear) are directly callable. Weather object per dimension: `Dimension::mWeather` (`unique_ptr<Weather>`).

## 8. Misc helpers

- Scheduling: `ll::thread::ServerThreadExecutor::getDefault().execute(std::function<void()>)` and `.executeAfter(fn, Duration)` (`$INC/ll/api/thread/ServerThreadExecutor.h`; Duration = `std::chrono` duration, game ticks via `ll::chrono::ticks` in `$INC/ll/api/chrono/GameChrono.h`, 1 tick = 1/20 s, e.g. `executeAfter(fn, ll::chrono::ticks{5})` UNVERIFIED implicit conversion to Duration). Per-tick logic: listen to `ServerLevelTickEvent`.
- Coroutines: `$INC/ll/api/coro/*` (CoroTask, SleepAwaiter) - core notes.
- Item display name for kill feed: `item.getName()`/`getCustomName()`.
- `ActorFlags` enum (`mc/world/actor/ActorFlags.h`): `Sneaking=1, Sprinting=3, Invisible=5, ...`.
- Item pickup / drop: `PlayerPickUpItemEvent` (cancellable). Drop: `ServerLevel... Spawner::spawnItem`.
- Player disconnect hygiene: key plugin-side per-player state by `ActorUniqueID`/xuid and erase on `PlayerDisconnectEvent`.

## 9. UNVERIFIED / TODO list (consolidated)

1. `Vec2` field meaning of `Actor::getRotation()` (assumed x=pitch,y=yaw).
2. Whether `getAttributes()->setCurrentValue(HEALTH,...)` syncs to the client instantly (and behaves w.r.t. death at 0).
3. Player velocity application: exact SetActorMotionPacket creation (`MinecraftPacketIds` enum name, how to default-construct payload packet) and `KnockbackParameters` construction.
4. `ActorHurtEvent` firing without Script module (hook is on `ScriptActorGameplayHandler`).
5. `EffectDuration`/`HashedString`/`RedactableString` construction syntax; `DimensionType` and `CommandPermissionLevel` enumerators; `ShapeType`/`HitResultType` enumerator names.
6. `Spawner::spawnProjectile` speed semantics with `direction` and use for non-projectile entity definitions.
7. Detection of right-click hold (start/stop) - hooks proposed (Item::use, Item::releaseUsing, Player::startUsingItem) are verified to exist as symbols in headers but not validated at runtime.
8. Interplay of `minecraft:cooldown` and `use_modifiers` item components with custom use handling.
9. Invulnerability-frame behaviour for repeated `hurtByCause` calls.
