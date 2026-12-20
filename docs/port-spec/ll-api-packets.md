# LeviLamina 26.51.7 - Packet / Hook API notes

Include root (xmake package): `C:/Users/xigma0512/AppData/Local/.xmake/packages/l/levilamina/26.51.7/bdc70bb746204c1d865b4c1d8bc7db8c/include`
(abbrev. `$INC`). Source clone for reference: `C:/Users/xigma0512/AppData/Local/Temp/claude/s/449447482256/scratchpad/ll-src` (tag v26.51.7; real usage in `src-test/server/TestDataItem.cpp`, `src/mc/network/Packet.cpp`).
Everything below was read from the headers unless tagged **UNVERIFIED**.

## 0. Packet model in this version (IMPORTANT, differs from old LL)

- Almost every packet is `class XxxPacket : public ::ll::PayloadPacket<::XxxPacketPayload>`; `PayloadPacket<P>` (in `$INC/mc/network/Packet.h`, line ~199) is `class PayloadPacket : public ::Packet, public PacketPayloadT` with a variadic forwarding ctor `PayloadPacket(Args&&... args) : Packet(), PacketPayloadT(std::forward<Args>(args)...)`.
  => the packet object IS the payload: set fields directly on the packet: `pkt.mTitleText = "x"` (members are `ll::TypedStorage<>`, assignable by `pkt.mField = v;` and readable via `*pkt.mField`/implicit conversion; see TestDataItem: `packet.mPackedItems->clear()`).
- Field names are `m<Name>` on the payload struct (listed per packet below).
- Packet ids: `$INC/mc/network/MinecraftPacketIds.h` (`enum class MinecraftPacketIds : int`): Text=9, AddPlayer=12, AddActor=13, RemoveActor=14, MovePlayer=19, ActorEvent=27, MobEffect=28, UpdateAttributes=29, SetActorData=39, SetActorMotion=40, SetHealth=42, Animate=44, PlayerList=63, PlaySound=86, SetTitle=88, SetDisplayObjective=107, SetScore=108, SetScoreboardIdentity=112, SpawnParticleEffect=118, CameraShake=159, PlayerFogSetting=160, ClientBoundDebugRendererPacket=164, ToastRequest=186, UpdateAbilitiesPacket=187, CameraInstruction=300, SetPlayerInventoryOptions=307.
  (MoveActorAbsolute/MoveActorDelta ids: grep the same file - not looked up.)
- Two different `Packet` classes exist: global `::Packet` (`mc/network/Packet.h`, BDS) and `ll::network::Packet` (`ll/api/network/packet/Packet.h`, for custom LL packets). Use the global `::Packet` for vanilla packets.
- Ctor pitfall: `PlaySoundPacket`/`SetActorDataPacket`/... use a variadic template ctor. `PlaySoundPacket`'s variadic ctor does NOT initialise `mSerializationMode` (others init it to SideBySideLogOnMismatch / CerealOnly). Safest way to get a correctly initialised packet = `MinecraftPackets::createPacket(id)` (see 1.2). For `SetTitlePacket`, `SpawnParticleEffectPacket`, `SetActorDataPacket` the ctor initialises it, so direct construction is fine.

## 1. Sending

### 1.1 Header `$INC/mc/network/Packet.h` (class `::Packet`) - all LLAPI
```cpp
LLAPI void sendTo(Player const& player) const;
LLAPI void sendTo(BlockPos const& pos, DimensionType dimId, optional_ref<Player const> except = std::nullopt) const; // all players near pos (2D chunk range)
LLAPI void sendTo(Actor const& actor, optional_ref<Player const> except = std::nullopt) const;                       // all players that see actor
LLAPI void sendToClient(NetworkIdentifier const& identifier, ::SubClientId clientId) const;
LLAPI void sendToClient(NetworkIdentifierWithSubId const& identifierWithSubId) const;
LLAPI void sendToClients() const;   // broadcast to every client
LLAPI void sendToClients(NetworkIdentifier const& exceptId, ::SubClientId exceptSubid) const;
LLAPI void sendToServer() const;
```
Implementation (`ll-src/src/mc/network/Packet.cpp`): `sendTo(player)` = `sendToClient(player.getNetworkIdentifier(), player.getClientSubId())` = `Minecraft::mPacketSender.sendToClient(id, *this, subId)` (a `LoopbackPacketSender`). Everything is `const`, so a packet can be built once and sent to many players.
Also: `virtual void Player::sendNetworkPacket(::Packet& packet) const;` (`mc/world/actor/player/Player.h:729`; ServerPlayer overrides) - equivalent for a single player, takes non-const ref.
Also `LLAPI void Player::sendMessage(std::string_view msg) const;` (Player.h:277) = plain chat text; `Player::displayClientMessage(std::string const&, std::optional<std::string> const)` (line 587).
Pitfall: send from the server thread only (packet send is not thread-safe; use `ll::thread::ServerThreadExecutor` / event callbacks / `ll::coro` server tick). Players should be `isValid` / fully joined; sending to a player in the middle of connect is harmless but ignored.

### 1.2 Generic creation
`$INC/mc/network/MinecraftPackets.h`: `MCAPI static ::std::shared_ptr<::Packet> createPacket(::MinecraftPacketIds id);`
```cpp
auto p = MinecraftPackets::createPacket(MinecraftPacketIds::PlaySound);
auto& s = static_cast<PlaySoundPacket&>(*p);   // payload fields available
s.mName = "..."; ... ; s.sendTo(player);
```
Direct construction (as in LL's own code): `ClientboundDataDrivenUICloseScreenPacket packet; packet.mFormId = x; packet.sendTo(player);`.

## 2. Per-packet reference (field names = payload members)

### 2.1 SpawnParticleEffectPacket
Headers: `mc/network/packet/SpawnParticleEffectPacket.h`, `...PacketPayload.h`, `mc/util/MolangVariableMap.h`, `mc/util/MolangScriptArg.h`.
```cpp
struct SpawnParticleEffectPacketPayload {
    uchar                                mVanillaDimensionId;
    ActorUniqueID                        mActorId;       // default = invalid(-1)? UNVERIFIED default; set ActorUniqueID::INVALID_ID-like / -1 for "no actor"
    Vec3                                 mPos;
    std::string                          mEffectName;    // e.g. "minecraft:villager_happy" or resource-pack particle id
    std::optional<MolangVariableMap>     mMolangVariables;
    SpawnParticleEffectPacketPayload() = default;
    MCAPI SpawnParticleEffectPacketPayload(Vec3 const& pos, std::string const& name, uchar vanillaDimensionId, std::optional<MolangVariableMap> molangVariables);
};
class SpawnParticleEffectPacket : public PayloadPacket<SpawnParticleEffectPacketPayload>; // MCAPI explicit ctor(payload); variadic ctor too
```
**Molang variables are NOT a JSON string in this version** - they are a `std::optional<MolangVariableMap>` (binary-serialised on the wire). Set via (server-side, `LL_PLAT_S`):
```cpp
LLAPI void MolangVariableMap::setMolangVariable(HashedString const& variableName, MolangScriptArg const& value);
LLAPI void MolangVariableMap::setMolangVariable(uint64 hash, char const* name, MolangScriptArg const& value);
// MolangScriptArg(float val) exists (inline ctor)
```
Usage:
```cpp
MolangVariableMap vars;
vars.setMolangVariable(HashedString("variable.color_r"), MolangScriptArg(1.0f));   // name as used in particle json: "variable.xxx"
SpawnParticleEffectPacket pkt(SpawnParticleEffectPacketPayload(pos, "xbf:glow", (uchar)(int)VanillaDimensions::Overworld(), std::move(vars)));
pkt.sendTo(player);
```
Dimension id: `DimensionType` (`mc/world/level/dimension/DimensionType.h`) = struct with `int mValue`, implicit `operator int()`; `VanillaDimensions::Overworld()/Nether()/TheEnd()` (`mc/world/level/dimension/VanillaDimensions.h`); `actor.getDimensionId()`. Wire values 0/1/2 (standard protocol).
Alternative with no packet: `Level::spawnParticleEffect(std::string const& effectName, Vec3 const& spawnLocation, Dimension* dimension)` (Level.h:1084, virtual) - broadcasts to all in dim; not per-player.
Pitfalls: MolangVariableMap contains unique_ptrs - move it; `variable.` prefix in HashedString name - **UNVERIFIED** whether the map expects the bare name or "variable.x" (LL impl passes `variableName.getHash(), c_str(), value, allowSpecialCharacters=false`). Test in-game; fallback = send colour via different particle ids.

### 2.2 PlaySoundPacket (`mc/network/packet/PlaySoundPacket.h`, payload header)
```cpp
struct PlaySoundPacketPayload {
    std::string mName;  BlockPos mPos;  float mVolume;  float mPitch;  int mLoopCount;
    std::optional<ServerSoundHandle> mServerSoundHandle;  bool mBypassListenerRangeCheck;
    std::optional<float> mPlaybackPositionSeconds;
};
```
`mPos` is a `BlockPos` - header does not show the x8 encoding; wire protocol stores block-pos*8, so write `BlockPos{(int)(x*8), (int)(y*8), (int)(z*8)}` (or let the packet's write() do the encoding: **UNVERIFIED** - test by playing a sound at a known position and comparing). Variadic ctor leaves `mSerializationMode` uninitialised -> create via `MinecraftPackets::createPacket(MinecraftPacketIds::PlaySound)`. Initialise ALL members (mLoopCount=0? mBypass=false; leave optionals empty) - `createPacket` default-inits them but verify.
Per-player easier alternative: none found with a server-API in headers (check `Player::playSound`-like: not grepped - **UNVERIFIED**).

### 2.3 SetTitlePacket (`SetTitlePacket.h`, `SetTitlePacketPayload.h`)
```cpp
enum class SetTitlePacketPayload::TitleType : int { Clear=0, Reset=1, Title=2, Subtitle=3, Actionbar=4, Times=5, TitleTextObject=6, SubtitleTextObject=7, ActionbarTextObject=8 };
struct SetTitlePacketPayload { TitleType mType; std::string mTitleText, mFilteredTitleText; int mFadeInTime, mStayTime, mFadeOutTime; std::string mXuid, mPlatformOnlineId;
  SetTitlePacketPayload(); MCAPI SetTitlePacketPayload(TitleType type, std::string const& titleText, std::optional<std::string> filteredTitleText); };
```
```cpp
SetTitlePacket p; p.mType = SetTitlePacketPayload::TitleType::Times; p.mFadeInTime=5; p.mStayTime=40; p.mFadeOutTime=10; p.sendTo(player);
SetTitlePacket t; t.mType = SetTitlePacketPayload::TitleType::Title; t.mTitleText = "§cHi"; t.sendTo(player);   // Subtitle / Actionbar same; Clear/Reset for clearing
```
Times is in ticks. Order: Times, then Subtitle, then Title (title triggers display).

### 2.4 TextPacket (`TextPacket.h`, `TextPacketPayload.h`, `TextPacketType.h`)
```cpp
enum class TextPacketType : uchar { Raw=0, Chat=1, Translate=2, Popup=3, JukeboxPopup=4, Tip=5, SystemMessage=6, Whisper=7, Announcement=8, TextObjectWhisper=9, TextObject=10, TextObjectAnnouncement=11 };
struct TextPacketPayload {
  bool mLocalize; std::string mXuid, mPlatformId; std::optional<std::string> mFilteredMessage;
  std::variant<MessageOnly{mType,mMessage}, AuthorAndMessage{mType,mAuthor,mMessage}, MessageAndParams{mType,mMessage,mParams}> mBody; };
// ctors: AuthorAndMessage(type, author, message), MessageAndParams(type, message, params)
// MCAPI static TextPacket TextPacketPayload::createAnnouncement(author, message, ...)  (see header for full signature)
```
Which variant per type (protocol): Raw/Tip/Popup(JukeboxPopup w/ params)/SystemMessage/Translate -> `MessageOnly` or `MessageAndParams`; Chat/Whisper/Announcement -> `AuthorAndMessage`. Usage:
```cpp
TextPacket p; p.mBody = TextPacketPayload::MessageOnly{ ... };  // MessageOnly is an aggregate: mType, mMessage are TypedStorage -> assign fields on a local first
```
Cleaner: `TextPacket p; auto& m = p.mBody->emplace<TextPacketPayload::MessageOnly>(); m.mType = TextPacketType::Tip; m.mMessage = "..."; p.sendTo(player);` (**UNVERIFIED** compile detail: `mBody` is `TypedStorage<..., variant>`; use `*p.mBody` or `p.mBody.get()`/`->` - TestDataItem uses `packet.mPackedItems->clear()`, so `->` works.) Simple chat line: `player.sendMessage("...")`. For action-bar prefer SetTitle Actionbar (2.3); Tip=above hotbar legacy.

### 2.5 Fake sidebar: SetDisplayObjectivePacket + SetScorePacket (+ RemoveObjective)
```cpp
struct SetDisplayObjectivePacketPayload { std::string mDisplaySlotName, mObjectiveName, mObjectiveDisplayName, mCriteriaName; ObjectiveSortOrder mSortOrder; /* Ascending=0, Descending=1 (mc/world/scores/ObjectiveSortOrder.h) */ };
struct SetScorePacketPayload { std::vector<std::variant<RemoveScore, ChangePlayerScore, ChangeEntityScore, ChangeFakePlayerScore>> mScoreInfo; };
struct ChangeFakePlayerScore { ScoreboardId mScoreboardId; std::string mObjectiveName; int mScoreValue; std::string mFakePlayerName; };   // mc/network/packet/ChangeFakePlayerScore.h
struct RemoveScore          { ScoreboardId mScoreboardId; std::optional<std::string> mObjectiveName; };
```
Slot names: "sidebar", "list", "belowname"; criteria "dummy". Each fake line needs a distinct `ScoreboardId` (`mScoreboardId`): `ScoreboardId` has an id value - header `mc/world/scores/ScoreboardId.h` not read (**UNVERIFIED** how to construct; likely `ScoreboardId(int64 id)`/ default `INVALID` => use unique ids per line, e.g. line index). Also `SetScorePacket` needs a type (Change/Remove) - **UNVERIFIED** where this lives (the old `mType` field is not in the payload: type is derived from the variant alternative). To hide: send `SetDisplayObjectivePacket` with a different objective, or use `RemoveObjectivePacket` (`mc/network/packet/RemoveObjectivePacket.h`, not read). Sidebar title max ~; lines sorted by score. A per-player sidebar doesn't touch the real scoreboard.
Alternative with no objective bookkeeping: actionbar + a single multi-line SetTitle Actionbar, or custom UI via resource pack.

### 2.6 SetActorDataPacket (+ DataItem) - key for per-viewer glow/variant
```cpp
struct SetActorDataPacketPayload { ActorRuntimeID mId; std::vector<std::unique_ptr<DataItem>> mPackedItems; PropertySyncData mSynchedProperties; PlayerInputTick mTick;
  SetActorDataPacketPayload(); SetActorDataPacketPayload(SetActorDataPacketPayload const&);   // copy ctor exists
  MCAPI SetActorDataPacketPayload(ActorRuntimeID id, SynchedActorDataEntityWrapper& entityData, PropertyComponent*, uint64 tick, bool packAll); };
class SetActorDataPacket : PayloadPacket<...>  // variadic ctor, mSerializationMode = CerealOnly
```
Real working example (`ll-src/src-test/server/TestDataItem.cpp`):
```cpp
SetActorDataPacket packet{actor.getRuntimeID(), actor.mEntityData, nullptr, level.getCurrentTick().tickID, /*packAll=*/false};
packet.mPackedItems->clear();                                        // drop auto-packed dirty items
packet.mPackedItems->emplace_back(DataItem::create(ActorDataIDs::Name, std::string("x")));
packet.mPackedItems->emplace_back(DataItem::create(ActorDataIDs::NametagAlwaysShow, true));   // bool overload -> schar
packet.sendTo(player);   // or sendToClients()
```
`DataItem` (`mc/world/actor/DataItem.h`): `using TypeList = TypeList<schar, short, int, float, std::string, CompoundTag, BlockPos, int64, Vec3>` (DataItemType: Byte=0,Short=1,Int=2,Float=3,String=4,CompoundTag=5,Pos=6,Int64=7,Vec3=8). Factory overloads: `static std::unique_ptr<DataItem> create(ushort key, T&& value)`, `create(ushort, bool)`, `create(ActorDataIDs, T&&)`, `create(ActorDataIDs, bool)`. `std::unique_ptr<DataItem> clone() const`, `getId()`, `getType()`, `getData<T>()` (optional_ref<T>), `setData(T&&)`. Concrete `DataItem2<T>` has `mId`, `mValue`.
`ActorDataIDs` (`mc/world/actor/ActorDataIDs.h`, `enum class ActorDataIDs : uchar`): Reserved0=0 (**entity flags bitset, int64, bits 0..63**; remaining flag bits (64+) - **UNVERIFIED** id, probably Reserved092=92... check protocol), Variant=2 (int), ColorIndex=3, Name=4 (string), Owner=5, Target=6, AirSupply=7, EffectColor=8, Hurt=11, UsingItem=25, PlayerFlags=26 (byte), MarkVariant=43 (int), NametagAlwaysShow=81 (byte), Color2Index=82, Score=84, SkinId=104, NameRawText=112, Hitbox=118, PlayerLastDeathPos=127, CollisionBox=130, VisibleMobEffects=131, FilteredName=132. Full list in the header.
Flags: `ActorFlags` (`mc/world/actor/ActorFlags.h`, `enum class ActorFlags : int`, Onfire=0, Sneaking=1, Riding=2, Sprinting=3, Usingitem=4, Invisible=5, ... AlwaysShowName=15, Gliding=32, Moving=34, ... storage is `ActorDataFlagComponent : ActorDataComponentBase<brstd::bitset<131,uint64>>`). To send a flags item: `DataItem::create(ActorDataIDs::Reserved0, (int64)bits)` where bit n = `1ull << (int)ActorFlags::X`. Because a SetActorData with a partial flag word would overwrite ALL flags 0..63, always start from the actor's full current flags: `actor.mEntityData.getInt64(0)` (`SynchedActorDataEntityWrapper::getInt64(ushort id)`; also `getInt(id)`, `getInt8`, `getFloat`, `getString`, `hasData`, template `set(ushort id, T const&)`). `Actor::getStatusFlag(ActorFlags)` is LLNDAPI.
Setting server-side permanently (visible to everyone): `actor.mEntityData.set<int>((ushort)ActorDataIDs::MarkVariant, 1)` - sync is automatic via dirty flags. For per-viewer values use packet-level rewriting (section 3).
Pitfalls: `mTick` must be sensible (use `level.getCurrentTick().tickID` or leave 0); `packAll=true` sends everything incl. flags; entity id here is `ActorRuntimeID` (`getRuntimeID()`, `uint64 rawID`), NOT unique id.

### 2.7 AddPlayerPacket / AddActorPacket (where synced data lives)
```cpp
struct AddPlayerPacketPayload { mce::UUID mUuid; std::string mName; ActorRuntimeID mRuntimeId; std::string mPlatformOnlineId; Vec3 mPos, mVelocity; Vec2 mRot; float mYHeadRot;
  NetworkItemStackDescriptor mCarriedItem; GameType mPlayerGameType; SynchedActorData::CopyableDataList mUnpack /* <- DataItem list */; PropertySyncData mSynchedProperties;
  SerializedAbilitiesData mAbilitiesData; std::vector<ActorLink> mLinks; std::string mDeviceId; BuildPlatform mBuildPlatform; };
struct AddActorPacketPayload { ActorUniqueID mEntityId; ActorRuntimeID mRuntimeId; std::string mActorType; Vec3 mPos, mVelocity; Vec2 mRot; float mYHeadRotation, mYBodyRotation;
  std::vector<SyncedAttribute> mAttributes; SynchedActorData::CopyableDataList mData; PropertySyncData mSynchedProperties; std::vector<ActorLink> mLinks; };
```
(`mc/network/packet/AddPlayerPacketPayload.h`, `AddActorPacketPayload.h`; `SynchedActorData::CopyableDataList` in `mc/world/actor/SynchedActorData.h` - copyable list of DataItem; contents not read (**UNVERIFIED** internal member name, likely a vector<unique_ptr<DataItem>>)). So: entity flags/variant/markvariant/name for a player are in `AddPlayerPacket.mUnpack` on first spawn and in `SetActorDataPacket.mPackedItems` on updates. Rewrite both when doing per-viewer glow.

### 2.8 SetActorMotionPacket / MovePlayerPacket
```cpp
struct SetActorMotionPacketPayload { ActorRuntimeID mRuntimeId; Vec3 mMotion; PlayerInputTick mTick; };   // default ctor available
struct MovePlayerPacketPayload { ActorRuntimeID mPlayerID; Vec3 mPos; Vec2 mRot; float mYHeadRot; PlayerPositionModeComponent::PositionMode mResetPosition; bool mOnGround;
   ActorRuntimeID mRidingID; std::optional<MovePlayerTeleportData> mTeleportData; PlayerInputTick mTick;
   MCAPI MovePlayerPacketPayload(Player const& player, PositionMode resetPosition, int cause, int sourceEntityType); };
```
Knockback/launch: `SetActorMotionPacket p; p.mRuntimeId = player.getRuntimeID(); p.mMotion = {0,1,0}; p.sendTo(player);`. For teleport prefer `Actor::teleportTo(...)` (Player.h:698 virtual `teleportTo(...)`; exact signature - read header before use) instead of raw MovePlayer. Alt: `Actor::setPos`/`ServerPlayer` apply impulse via `Actor::push/applyImpulse` - **UNVERIFIED** grep before use.

### 2.9 CameraShakePacket
```cpp
struct CameraShakePacketPayload { float mIntensity; float mSeconds; CameraShakeType mShakeType; /* Positional=0, Rotational=1 */ CameraShakeAction mShakeAction; /* Add=0, Stop=1 */ };  // mc/deps/minecraft_camera/CameraShakeType.h, CameraShakeAction.h
```
`CameraShakePacket p; p.mIntensity=0.3f; p.mSeconds=0.5f; p.mShakeType=CameraShakeType::Rotational; p.mShakeAction=CameraShakeAction::Add; p.sendTo(player);` (mSerializationMode init by ctor? header shows template ctor - **UNVERIFIED**, prefer createPacket(MinecraftPacketIds::CameraShake)).

### 2.10 CameraInstructionPacket (fade)
```cpp
struct CameraInstructionPacketPayload { CameraInstruction mCameraInstruction; };   // mc/deps/minecraft_camera/CameraInstruction.h
struct CameraInstruction { optional<AttachToEntityInstruction> mAttachToEntity; optional<FadeInstruction> mFade; optional<FovInstruction> mFieldOfView; optional<SetInstruction> mSet; optional<SplineInstruction> mSpline; optional<TargetInstruction> mTarget; optional<bool> mClear, mDetachFromEntity, mRemoveTarget; };
struct CameraInstructionOptions::FadeInstruction { optional<TimeOption{float mFadeInTime, mHoldTime, mFadeOutTime}> mTime; optional<ColorOption{float mRed,mGreen,mBlue}> mColor; };
```
Fade: `auto p = MinecraftPackets::createPacket(MinecraftPacketIds::CameraInstruction); auto& c = static_cast<CameraInstructionPacket&>(*p); CameraInstructionOptions::FadeInstruction f; f.mTime = FadeInstruction::TimeOption{0.2f,0.1f,0.5f}; f.mColor = FadeInstruction::ColorOption{0,0,0}; c.mCameraInstruction->mFade = f; c.sendTo(player);` (optional members are TypedStorage-wrapped; `->`/`*` deref; **UNVERIFIED** aggregate-init of TimeOption TypedStorage members - assign fields individually). Fade requires client camera API support (Bedrock 1.20.30+; fine in 26.x).

### 2.11 PlayerFogPacket
`struct PlayerFogPacketPayload { std::vector<std::string> mFogStack; };` -> `p.mFogStack->push_back("minecraft:fog_default")`; send with `sendTo(player)`; empty stack resets.

### 2.12 ToastRequestPacket
`ToastRequestPacket(std::string const& title, std::string const& content)` (inline ctor in `ToastRequestPacket.h`); fields `mTitle, mContent`. `ToastRequestPacket("Title","Body").sendTo(player);`

### 2.13 SetPlayerInventoryOptionsPacket / UpdateAbilitiesPacket
`SetPlayerInventoryOptionsPacketPayload { InventoryOptions mInventoryOptions; }`; `InventoryOptions { InventoryLeftTabIndex mLeftInventoryTab; InventoryRightTabIndex mRightInventoryTab; bool mFiltering; InventoryLayout mLayoutInv; InventoryLayout mLayoutCraft; }` (`mc/world/inventory/InventoryOptions.h`).
`UpdateAbilitiesPacketPayload { SerializedAbilitiesData mData; }`; `SerializedAbilitiesData { ActorUniqueID mTargetPlayer; CommandPermissionLevel mCommandPermissions; PlayerPermissionLevel mPlayerPermissions; std::vector<SerializedLayer{ SerializedAbilitiesLayer mSerializedLayer; uint mAbilitiesSet; uint mAbilityValues; float mFlySpeed, mVerticalFlySpeed, mWalkSpeed; }> mLayers; }` (`mc/world/actor/SerializedAbilitiesData.h`). Prefer high-level `Player::setAbility(AbilitiesIndex, bool)` (LLAPI, Player.h) and let the engine sync.

### 2.14 ClientBoundDebugRendererPacket
Id exists (`MinecraftPacketIds::ClientBoundDebugRendererPacket=164`); `mc/network/packet/ClientboundDebugRendererPacket*.h` fields NOT read -> **UNVERIFIED**. Open `$INC/mc/network/packet/ClientboundDebugRenderer*` before using (useful for debug lines/boxes only).

### 2.15 Other
`ActorEventPacket`, `MobEffectPacket`, `PlayerListPacket`, `RemoveActorPacket`, `UpdateAttributesPacket`, `SetHealthPacket`, `SetScoreboardIdentityPacket` all exist in `mc/network/packet/` with `*Payload.h` (not detailed).

## 3. Hooking outgoing packets per recipient (needed to rewrite SetActorData / AddPlayer per viewer)

### 3.1 Hook macros (`$INC/ll/api/memory/Hook.h`, namespace ll::memory; macros are global)
```cpp
LL_TYPE_INSTANCE_HOOK(DEF_TYPE, PRIORITY, TYPE, IDENTIFIER, RET_TYPE, ...params)       // manual: DEF_TYPE::hook()/unhook()
LL_AUTO_TYPE_INSTANCE_HOOK(DEF_TYPE, PRIORITY, TYPE, IDENTIFIER, RET_TYPE, ...params)  // auto register at load, unregister at unload
LL_TYPE_STATIC_HOOK / LL_AUTO_TYPE_STATIC_HOOK, LL_INSTANCE_HOOK, LL_AUTO_INSTANCE_HOOK, plus *_EX variants adding a RegisterSaveOptions arg (SaveNone=0,SaveR10,SaveR11,SaveXmm4,SaveXmm5,SaveAll)
// PRIORITY: HookPriority::Normal (also Highest/High/Low/Lowest)
// IDENTIFIER: &Class::method (checked function pointer), ll::memory::unchecked(&Class::method), a symbol string, an address, or a signature
```
Inside the body: `origin(args...)` calls the original; `this` is the instance (typed as TYPE); the hook class is defined at global scope. Overloads: LL docs/test say the macro "chooses the non-const version if possible"; for overloaded virtuals cast the pointer explicitly: `static_cast<void (LoopbackPacketSender::*)(NetworkIdentifier const&, Packet const&, SubClientId)>(&LoopbackPacketSender::sendToClient)` (**UNVERIFIED** it compiles with the checked-pointer machinery; if not, wrap in `ll::memory::unchecked(...)`).
Real example (`ll-src/src-test/server/TestDataItem.cpp`):
```cpp
LL_AUTO_TYPE_INSTANCE_HOOK(ACTickHook, HookPriority::Normal, ItemActor, &ItemActor::postNormalTick, void) { origin(); /* ... */ }
```
Hooks on virtual functions hook through the vtable-resolved implementation (`ll::memory::virtualDetector` handles it). Hooking `$`-prefixed thunks is not needed.

### 3.2 Where to hook (exact header signatures)
`$INC/mc/network/NetworkSystem.h`:
```cpp
MCAPI void NetworkSystem::send(::NetworkIdentifier const& id, ::Packet const& packet, ::SubClientId recipientSubId);
MCAPI void NetworkSystem::sendToMultiple(::std::vector<::NetworkIdentifierWithSubId> const& ids, ::Packet const& packet);
MCAPI void NetworkSystem::_sendInternal(::NetworkIdentifier const& id, ::Packet const& packet, ::std::string const& data);
```
`$INC/mc/network/LoopbackPacketSender.h` (`: PacketSender`), virtuals:
```cpp
virtual void send(::Packet& packet);
virtual void sendTo(::NetworkIdentifier const& id, ::SubClientId subid, ::Packet& packet);
virtual void sendToServer(::Packet& packet);
virtual void sendToClient(::NetworkIdentifier const& id, ::Packet const& packet, ::SubClientId recipientSubId);
virtual void sendToClient(::UserEntityIdentifierComponent const* userIdentifier, ::Packet const& packet);
virtual void sendToClients(::std::vector<::NetworkIdentifierWithSubId> const& ids, ::Packet const& packet);
virtual void sendBroadcast(::Packet const& packet);
virtual void sendBroadcast(::NetworkIdentifier const& exceptId, ::SubClientId exceptSubid, ::Packet const& packet);
```
`NetworkIdentifierWithSubId { NetworkIdentifier id; SubClientId subClientId; }` (`mc/network/NetworkIdentifierWithSubId.h`). `NetworkIdentifier::operator==` exists.
**Recommended chokepoint**: `NetworkSystem::send(id, packet, subId)` - the per-recipient leaf (broadcast / multi / per-position sends presumably all end here; **UNVERIFIED** - also `sendToMultiple` and `_sendInternal` may serialise once and bypass `send`; hook `sendToMultiple` too (rewrite = split into per-id calls) and log in a test). Because serialisation (`packet.write`) happens inside, a rewritten copy passed to `origin(id, copy, subId)` is what the client receives.
```cpp
LL_AUTO_TYPE_INSTANCE_HOOK(NetSendHook, HookPriority::Normal, NetworkSystem,
    &NetworkSystem::send, void, NetworkIdentifier const& id, Packet const& packet, SubClientId sub) {
    if (packet.getId() == MinecraftPacketIds::SetActorData) {
        auto const& src = static_cast<SetActorDataPacket const&>(packet);
        // find viewer
        Player* viewer = nullptr;
        ll::service::getLevel()->forEachPlayer([&](Player& p){ if (p.getNetworkIdentifier()==id && p.getClientSubId()==sub){viewer=&p;return false;} return true; });
        if (viewer && needsRewrite(*viewer, src)) {
            SetActorDataPacket copy;               // variadic ctor with 0 args -> default payload
            copy.mId = *src.mId; copy.mTick = *src.mTick; copy.mSynchedProperties = *src.mSynchedProperties;
            for (auto& it : *src.mPackedItems) copy.mPackedItems->push_back(it->clone());
            /* modify / add DataItem::create(ActorDataIDs::Reserved0 /*flags*/, newFlags) or MarkVariant */
            return origin(id, copy, sub);
        }
    }
    origin(id, packet, sub);
}
```
(Adjust `*src.mField` access per the TypedStorage API; `packet.getId()` is the virtual `MinecraftPacketIds getId() const`.) Viewer lookup alternatives: `ServerNetworkHandler::_getServerPlayer(NetworkIdentifier const&, SubClientId)` (virtual, `mc/network/ServerNetworkHandler.h:625`, via `ll::service::getServerNetworkHandler()`), or keep your own `NetworkIdentifier -> player uuid` map filled on `ll::event::PlayerJoinEvent` (`ll/api/event/player/PlayerJoinEvent.h`); building such a map is cheaper than `forEachPlayer` per packet (hot path!).
For AddPlayer: same pattern with `MinecraftPacketIds::AddPlayer` -> `AddPlayerPacket`, edit `mUnpack` items (`SynchedActorData::CopyableDataList`; **UNVERIFIED** how to iterate it - read `mc/world/actor/SynchedActorData.h`). Copying an AddPlayerPacket: payload has a copy ctor (declared in header).
Pitfalls: (1) hook is called on the server main thread (and possibly network thread for some paths - **UNVERIFIED**; guard shared state with a mutex or only read immutable snapshots); (2) never modify `packet` in place (it is shared between recipients); (3) keep hook cheap, it runs for every packet to every player; (4) `Packet` objects may be shared_ptr-lived for the call only - don't store the reference; (5) hooking virtuals via `&LoopbackPacketSender::sendToClient` needs the overload cast.

## 4. Misc helpers confirmed
- Services: `ll/api/service/Bedrock.h`: `ll::service::getLevel()`, `getMinecraft(bool isClientSide=false)`, `getNetworkSystem()`, `getServerNetworkHandler()`, `getServerInstance()` - all `optional_ref<T>`; check before use.
- `Level::forEachPlayer(std::function<bool(Player&)>)` (return false to stop); `Level::getPlayer(std::string const&/mce::UUID const&/ActorUniqueID)`; `Level::getPlayerByXuid`.
- `Actor::getRuntimeID()` (`ActorRuntimeID`), `Actor::getOrCreateUniqueID()`, `Actor::getPosition()`, `Actor::getEyePos()`, `Actor::getDimensionId()` (DimensionType), `Actor::mEntityData` (`SynchedActorDataEntityWrapper`), `Actor::getNameTag()/setNameTag()`.
- `Player::getNetworkIdentifier()` / `getClientSubId()` (LLNDAPI).
- Events: `$INC/ll/api/event/player/*` (PlayerJoinEvent, PlayerDisconnectEvent, PlayerAttackEvent, PlayerRespawnEvent, ...), register via `ll::event::EventBus::getInstance().emplaceListener<Event>(cb)`.
