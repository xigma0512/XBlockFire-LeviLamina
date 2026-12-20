# Port spec: guns / weapon core (XBlockFire)

Source root: `scripts_addon/scripts/modules/combat/weapon/`. Grenade files (GrenadeComponent, actors/entity/grenade, systems/grenade, ActorTypeTables) are OUT of scope, except where the player entity JSON references them. Covered here: `actors/Actor.ts`, `actors/item/**`, `components/**`, `config/gun/**`, `systems/ActorManager.ts`, `systems/bullet/**`, `systems/gun/**`, enums/typedefs, BP `items/guns/*.json`, BP `entities/player.json`, BP `animation_controllers/player.animation_controllers.json`.

Conventions: tick = 1/20 s. `system.runTimeout(fn, n)` = run after n ticks. `system.run(fn)` = next tick. `system.runInterval(fn, n)` = every n ticks, FIRST run after n ticks (not immediately); with no period = every tick.

---
## 1. Enums and typedefs

- `FireModeEnum` (numeric): `Fully-Auto`=0, `Semi-Auto`=1.
- `GunTypeEnum`: AWP=0, AK47=1, M4A4=2, SG200=3, P90=4, Glock17=5, Deagle=6.
- `GrenadeTypeEnum` (out of scope): Flashbang=0, SmokeGrenade=1, Fragmentation=2, IncendiaryGrenade=3.
- `GunReloadStateEnum` = 'idle' | 'pre_reload' | 'reloading' | 'success' | 'fail' (values of player enum property `player:state.reload`).
- `BulletHitPartType` = 'head'|'body'|'legs'; `DamageDistanceType` = 'near'|'medium'|'far'; `IDamageTable` = {head, body, legs}.
- WeaponTypes.d.ts `PendingReleaseFire{triggerTick,clearRun}` and `ReloadSession{reloadTaskId,clearRun,finishTick,ammoToAdd}` are STALE/unused; real types are in GunRuntimeState.ts (section 5.1).

---
## 2. Actor / Component model

### 2.1 Component ids
gun, gun_fire, gun_recoil, gun_reload, gun_offset, gun_magazine, gun_damage, gun_raise, item, item_weight, entity, projectile_rebound, grenade. `REQUIRED_GUN_COMPONENTS` = item,item_weight,gun,gun_raise,gun_magazine,gun_fire,gun_recoil,gun_damage,gun_reload,gun_offset (declared, never validated).

### 2.2 Gun component data (plain structs built from config)
- `gun`: gunTypeId.
- `item_weight`: weight (float; applied as player movement speed).
- `item`: nametag, lore[], keepOnDeath (default false), lockMode (default none), canDestroy?, canPlaceOn?.
- `gun_raise`: raise_time (ticks).
- `gun_magazine`: `ammo` (mutable, init = config ammo), `capacity` (const = initial ammo), `storageAmmo` (mutable, = ammo * count). E.g. AK47: mag 25, capacity 25, storage 125.
- `gun_fire`: fire_mode, release_to_fire, bullet_spread (really PELLETS PER SHOT, not an angle), fire_rate (ticks between shots).
- `gun_recoil`: scope_recoil{level,duration}, hipfire_recoil{level,duration}.
- `gun_damage`: near/medium/far each {head, body, legs}.
- `gun_reload`: reload_time (ticks).
- `gun_offset`: hipfire, scope, movement.
- `entity`(entityTypeId, spawnOptions) and `projectile_rebound`(bounceFactor): grenade only.

### 2.3 Actor base (Actor.ts)
- `Actor`: typeId (string = config id e.g. 'ak47'), `uuid` (random UUID string per instance), components map, `hasComponent`, `getComponent`.
- `ItemActor(typeId, ItemStack)`: ctor stores item and calls `ActorManager.setActor(item, this)`. `setItem()` applies the `item` component to the stack: `nameTag = nametag`, `setLore(lore)` (empty), `keepOnDeath`, `lockMode`, `setCanDestroy(undefined)`, `setCanPlaceOn(undefined)`. Abstract `clone()` returns a NEW instance of same class (new uuid, FULL fresh ammo).
- `GunActor(config)`: `new ItemStack(config.itemTypeId, 1)`, builds all components from config, then `setItem()`.
- AK47, AWP, Deagle, Glock17, M4A4, P90, SG200: `super(GUN_CONFIGS.<id>)`; `clone()` = `new SameClass()`.

### 2.4 ActorManager (systems/ActorManager.ts)
- `_entities: Map<entityId, Actor>` (grenades), `_items: Map<uuid, Actor>`.
- `setActor(ItemStack, actor)`: item dynamic property `item:uuid` (string) = actor.uuid; `_items[uuid] = actor`. For Entity: `_entities[entity.id] = actor`.
- `isActor(ItemStack)`: read dynamic property `item:uuid`; undefined/not string -> false; else `_items.has(id)`. `getActor` same, returns actor.
- `removeActor(uuid)`: delete from `_items` and any `_entities` entries with that uuid.
- Event `world.beforeEvents.entityRemove` -> `system.runTimeout(2 ticks)`: if removedEntity `isActor`, `removeActor(actor.uuid)` (entity actors only).
- Identity semantics: an item's identity = `item:uuid` dynamic property on the ItemStack. Magazine and reserve ammo live ONLY in the in-memory actor => lost on server restart (items keep uuid but are no longer `isActor`, guns stop working). C++ port must decide persistence (e.g. ammo in item NBT/dynamic data) but keep "ammo per item instance".
- External users: `ui/hotbar/Hotbar.ts` (~L46-51) clones actors when saving/restoring hotbar (`itemActor.clone()`, `ActorManager.removeActor(old.uuid)`), and creates default `new Glock17().item` for hotbar slot index 1; `modules/core/LoadoutManager.ts` L134 gives guns via `new product.itemActor().item`; `ui/form/shop/ShopCatalog.ts` shop items: Glock17, Deagle, AK47, M4A4, SG200, P90, AWP; `ui/hud/views/WeaponView.ts` reads `gun_magazine` ammo/storageAmmo of hotbar items for HUD.

---
## 3. Gun configuration table (config/gun/GunConfigs.ts)
`defaultItem(nametag)` = {nametag, lore: [], keepOnDeath: true, lockMode: ItemLockMode.slot} for all guns.
Times in ticks. "pellets" = bulletSpread.

| id | itemTypeId | nametag | weight | GunTypeEnum | raise | mag x count (storage) | fire mode | releaseToFire | pellets | rate | reload |
|---|---|---|---|---|---|---|---|---|---|---|---|
| glock17 | xblockfire:glock17 | Glock17 | 0.12 | Glock17 | 7 | 12 x5 (60) | Semi | false | 1 | 3 | 25 |
| deagle | xblockfire:deagle | Deagle | 0.12 | Deagle | 8 | 7 x5 (35) | Semi | false | 1 | 5 | 36 |
| ak47 | xblockfire:ak47 | AK47 | 0.10 | AK47 | 15 | 25 x5 (125) | Full | false | 1 | 3 | 45 |
| m4a4 | xblockfire:m4a4 | M4A4 | 0.10 | M4A4 | 15 | 30 x5 (150) | Full | false | 1 | 2 | 40 |
| awp | **minecraft:spyglass** | AWP | 0.095 | AWP | 20 | 5 x5 (25) | Semi | **true** | 1 | 20 | 60 |
| p90 | xblockfire:p90 | P90 | 0.11 | P90 | 12 | 50 x5 (250) | Full | false | 1 | 2 | 50 |
| sg200 | xblockfire:sg200 | SG200 | 0.09 | SG200 | 20 | 6 x5 (30) | Semi | false | **8** | 20 | 40 |

Recoil (camerashake level / duration, all durations 0.2):
| id | scope | hipfire |
|---|---|---|
| glock17 | 0.02 | 0.04 |
| deagle | 0.02 | 0.06 |
| ak47, m4a4, p90 | 0.02 | 0.06 |
| awp | 0.06 | 0.10 |
| sg200 | 0.08 | 0.12 |

Offset (spread; scope used when sneaking; movement added to hipfire when moving and not sneaking):
| id | scope | hipfire | movement |
|---|---|---|---|
| glock17 | 0 | 0.005 | 0.004 |
| deagle | 0.001 | 0.008 | 0.012 |
| ak47 | 0.001 | 0.035 | 0.04 |
| m4a4 | 0.001 | 0.025 | 0.025 |
| awp | 0 | 0.008 | 0.5 |
| p90 | 0.008 | 0.02 | 0.008 |
| sg200 | 0.05 | 0.09 | 0.06 |

Damage (head/body/legs); near <= 7 blocks, medium <= 20, far > 20:
| id | near | medium | far |
|---|---|---|---|
| glock17 | 10/8/6 | 8/7/5 | 6/5/3 |
| deagle | 16/13/10 | 14/11/9 | 11/9/7 |
| ak47 | 12/10/8 | 11/9/7 | 9/8/6 |
| m4a4 | 11/9/7 | 10/8/6 | 8/7/5 |
| awp | 100/58/45 | 100/58/43 | 100/58/40 |
| p90 | 7/6/5 | 5/5/4 | 3/3/2 |
| sg200 | 5/4/3 | 3/2/1 | 1/1/0 |
(SG200 damage is PER PELLET; 8 pellets, each independently raycast and damaging.)

AWP is a vanilla `minecraft:spyglass` (client scope overlay on hold). BP anim controllers special-case spyglass by item name. Player health in BP is 40.

---
## 4. BP gun items (items/guns/*.json)
Six files: ak47, deagle, glock17, m4a4, p90, sg200 (no AWP file; it is spyglass). Identical shape, `format_version 1.20.80`, `minecraft:item`:
- description.identifier `xblockfire:<id>`, menu_category.category "equipment".
- components: `minecraft:tags.tags` = ["xblockfire:equipment", "xblockfire:gun", "xblockfire:<main_weapon|secondary_weapon>"]; `minecraft:display_name.value` = "AK47"/"Deagle"/"Glock17"/"M4A4"/"P90"/"SG200"; `minecraft:icon` = "<id>"; `minecraft:max_stack_size` 1; `minecraft:food {can_always_eat:true}`; `minecraft:use_modifiers {use_duration:4000}`; `minecraft:hand_equipped` true.
- main_weapon: ak47, m4a4, p90, sg200. secondary_weapon: deagle, glock17.
- The food + use_modifiers pair makes right-click-and-hold start an "item use" so `itemUse` fires on press and `itemStopUse`/`itemReleaseUse` fire on release (use_duration 4000 = effectively forever). Keep items as-is; the C++ plugin must hook the equivalent "use started / use released / use stopped" signals. AWP gets the same via spyglass.
- Tags are consumed by the player animation controllers (section 8).
- No `minecraft:cooldown` component is declared on the items (the script's raise "cooldown category" is purely server-tracked).

---
## 5. Systems

### 5.1 GunRuntimeState (systems/gun/GunRuntimeState.ts) - per-player runtime state
Map<playerId, GunPlayerState>; fields (all optional): `fireCooldownTaskId`, `fullAutoTaskId`, `pendingReleaseFire {actor, fireMode, fireRate}`, `reloadSession {timeoutTaskId, progressTaskId, reloadSound?}`, `raiseDuration`. Entry deleted when all empty. `clearRun` = system.clearRun(taskId).
- `isFireCoolingDown(id)`: fireCooldownTaskId defined.
- `startFireCooldown(id, taskId)`: `clearFireCooldown` first (cancels previous), then set. `clearFireCooldown`: if set, clearRun + unset.
- `setFullAutoTask(id, taskId)`: `stopFiring(id)` first, then set. `hasFullAutoTask`; `isFullAutoTask(id, taskId)` = equality. `stopFiring(id)`: clearRun fullAuto task, unset.
- `setPendingReleaseFire` (overwrite), `clearPendingReleaseFire`, `consumePendingReleaseFire` (return then unset).
- `setReloadSession(id, s)`: `cancelReload(id)` first, then set. `cancelReload(id)`: if session: clearRun(timeoutTaskId) and clearRun(progressTaskId), unset, return session; else undefined. `completeReload(id)`: clearRun(progressTaskId) only, unset, return session (undefined if none).
- Raise: `setRaiseDuration`, `getRaiseDuration`, `clearRaiseDuration`. `isRaiseComplete(id, remainingCooldown)`: raiseDuration undefined -> true; remainingCooldown > 0 -> false; else clear raiseDuration, true.
- `cleanupPlayer(id)`: clear cooldown, stopFiring, clear pending, cancelReload, clear raise, delete entry.
- Gotcha: `get()` creates an entry even for queries (harmless).

### 5.2 Offset / spread
`getPlayerGunOffset(player, gunActor)` (GunOffsetSystem.ts): `isMoving` = native property `player:is_moving` (bool, driven by the movement anim controller).
- `player.isSneaking` -> `offset.scope` (movement ignored).
- else moving -> `offset.hipfire + offset.movement`.
- else `offset.hipfire`.

`OffsetCalculator.addRandomOffset(vec, u)` (OffsetCaculator.ts): copy vec into a Vector3Builder; draw THREE independent uniforms `(rand*2-1)*u` for x, y, z; apply `rotateX(ox)`, `rotateY(oy)`, `rotateZ(oz)` in that order (angles in RADIANS, rotation about WORLD axes, from @minecraft/math Vector3Builder; check its sign convention if needed, distribution is symmetric); return normalized. Because rotations are about world axes, spread is anisotropic depending on look direction. Other helpers (addVerticalOffset, addHorizontalRandomOffset) are unused.

### 5.3 BulletSystem.shoot(owner: Player, gunActor)  (systems/bullet/BulletSystem.ts)
MAX_DISTANCE = 100.
1. `eyeLocation = owner.getHeadLocation() + (0, 0.12, 0)`.
2. `viewVector = owner.getViewDirection()`; `shootVector = addRandomOffset(viewVector, getPlayerGunOffset(owner, gunActor))`.
3. Block raycast: `dimension.getBlockFromRay(eyeLocation, shootVector, { maxDistance: 100 })` in try/catch (error -> undefined). Default options: liquids and passable blocks ignored. Hit = {block, face, faceLocation}.
4. `hitBlockDistance` = 100 if no hit, else `distance(eyeLocation, raycast.block.location)` - distance to the block's integer origin corner, NOT the true intersection (imprecise: up to ~1.7 blocks error). Preserve or fix with a note.
5. Entity raycast: `dimension.getEntitiesFromRay(eyeLocation, shootVector, { excludeNames: [owner.name], maxDistance: hitBlockDistance })`, filtered by (a) entity dynamic property `player:is_alive` truthy (this removes all non-player entities, since only players have it), (b) if a Player: `!InvincibilitySystem.isInvincible(player)`. Take first (`.at(0)`, nearest first) or none. (`if (distance == -1)` branch is dead.)
6. `system.run(() => {...})` (next tick):
   - `finalDistance = hitBlockDistance`; if hitEntity && `hitEntity.distance < hitBlockDistance` -> `finalDistance = hitEntity.distance`.
   - `exactHitLocation = eyeLocation + shootVector * finalDistance`.
   - `BulletAnimation.spawnBulletEffects(owner, exactHitLocation, hitBlock)` (the bullet hole spawns whenever the block ray hit, even if an entity was closer).
   - If hitEntity is a Player: `hitHeight = eyeLocation.y + shootVector.y * hitEntity.distance`; `DamageSystem.applyBulletDamage(owner, target, gunActor, hitHeight)`. Non-player entities are never damaged.
Deps: `InvincibilitySystem` (modules/combat/InvincibilitySystem).

### 5.4 DamageSystem.applyBulletDamage(attacker, target, gunActor, hitHeight) (systems/bullet/BulletDamage.ts)
Constants: NEAR_DISTANCE=7, MEDIUM_DISTANCE=20; sounds `game.player.hurt`, `damage.fallsmall`.
1. `isTeamDamage`: `MemberManager.getPlayerTeam(attacker) === MemberManager.getPlayerTeam(target)` -> return (nothing happens, no sound). If both teams are undefined it also returns.
2. Distance bucket: `distance(attacker.location, target.location)` (feet to feet, not hit distance): <=7 near, <=20 medium, else far.
3. Hit part: `h = |hitHeight - target.location.y|`: `h<=0.85` legs; `h<=1.45` body; else head.
4. `rawDamage = gun_damage[bucket][part]`; `damage = LoadoutManager.applyArmorReduction(target, rawDamage)` (external).
5. If `!target.hasComponent('health')` return. `health = target.getComponent('health')`.
6. If `health.currentValue - damage > 0`: `health.setCurrentValue(current - damage)`. Else: `gameEvents.emit('playerDied', { attacker, deadPlayer: target })` (health is NOT set to 0 here; the death handler `modules/player/PlayerDeathHandler` does the rest).
7. In both cases afterward: `target.addEffect('slowness', 5, {amplifier: 0, showParticles: false})` (5 ticks); `Sound.playTo('game.player.hurt', target)`; `target.applyDamage(0.001, {cause: EntityDamageCause.override})` (hurt flash only); `Sound.playTo('damage.fallsmall', attacker, {pitch: 2.5})` (hit-marker sound).

### 5.5 BulletAnimation.spawnBulletEffects(shooter, hitLocation, raycast?) (systems/bullet/BulletAnimation.ts)
GUN_OFFSET = {right: -0.45, up: 0.1, forward: 1.5}; STEP = 0.5.
1. If `raycast` -> `spawnBulletHole(raycast)`.
2. `muzzlePos = getOffsetLocation(shooter, GUN_OFFSET)`: `viewDir = getViewDirection()`, `eye = getHeadLocation()` (no +0.12). `right = (viewDir.z, 0, -viewDir.x)`; normalize in XZ; if horizontal magnitude < 0.001 (looking straight up/down) fallback: `yaw = (rotation.y + 90) deg -> rad`, `right = (-sin(yaw), 0, cos(yaw))`. `up = cross(right, viewDir)`. Result = `eye + viewDir*forward + right*rightOffset + up*upOffset`.
3. For EACH viewer in `world.getAllPlayers()`: `total = distance(muzzle, hit)`; if viewer is the shooter: if `total <= 2` skip entirely; start = `lerp(muzzle, hit, 2/total)` (shooter doesn't see first 2 blocks); else start = muzzle. Then `renderTraceLine(viewer, start, hit)`.
4. `renderTraceLine`: `d = distance(start,end)`; d==0 -> return; `count = floor(d/0.5)`; for i in 0..count inclusive: `pos = lerp(start,end, i*0.5/d)`; `viewer.dimension.spawnParticle('xblockfire:bullet_trajectory', pos)` in try/catch. QUIRK: `Dimension.spawnParticle` is visible to ALL players in that dimension, so the loop duplicates the tracer once per online player (the shooter's own shortened line is overdrawn by the others' full lines). Intended behavior was per-viewer; C++ should send per viewer (shooter shortened by 2 blocks) or once.
5. `spawnBulletHole(raycast)`: offset = 0.02. `hitLoc = block origin (x,y,z) + raycast.faceLocation`. Add by face: Up: y += 1.02; Down: y += -0.02; South: z += 1.02; North: z += -0.02; East: x += 1.02; West: x += -0.02. BUG: faceLocation is already on the surface, so +1.02 on Up/South/East pushes the decal a full block away from the surface; correct would be +0.02. Particle by face: Up/Down `xblockfire:bullet_hole_xz`; South/North `xblockfire:bullet_hole_xy`; East/West `xblockfire:bullet_hole_yz`. Spawned via `raycast.block.dimension.spawnParticle(type, loc)` in try/catch. NO molang variables passed in any particle spawn in this scope.

### 5.6 GunAnimations (systems/gun/GunAnimations.ts)
- `playGunFireAnimation(owner, gunActor)`: `owner.runCommand("camerashake add @s <level> <duration> rotational")` with (level,duration) = scope_recoil if `owner.isSneaking`, else hipfire_recoil (e.g. `camerashake add @s 0.06 0.2 rotational`). Then `Sound.playPerspective` with base `xblockfire.fire.<typeId>`: the owner hears `xblockfire.fire.<id>` (default options), all other online players (excluding owner by NAME) hear `xblockfire.fire.<id>.3d` at `owner.location` with `{volume: 4}`.
- `playGunReloadAnimation`: same with `xblockfire.reload.<id>` / `xblockfire.reload.<id>.3d`, volume 4.
- `playGunRaiseAnimation`: `Sound.playTo('xblockfire.raise.<id>', owner)` (owner only).
- Sound util: `playTo(id, target, opts)` = `player.playSound(id, opts ?? {})`; `playPerspective`: `owner.playSound(self, selfOptions ?? {})`; each listener with name != owner.name `playSound(world, {...options, location})`.
- typeId values: glock17, deagle, ak47, m4a4, awp, p90, sg200.

### 5.7 GunRaiseSystem (systems/gun/GunRaiseSystem.ts)
Constants: cooldown category `xblockfire:raise_gun`, DEFAULT_RAISE_TIME = 8.
- `startRaise(player, gunActor)`: `raiseTime = gun_raise.raise_time ?? 8`; if <= 0 return; `player.startItemCooldown('xblockfire:raise_gun', raiseTime)`; `gunRuntimeState.setRaiseDuration(id, raiseTime)`; `GunFireCooldownView.startRaise(player, raiseTime)` (HUD module `ui/hud/views/GunFireCooldownView`); `GunAnimations.playGunRaiseAnimation`.
- `isRaised(player)` = `gunRuntimeState.isRaiseComplete(id, player.getItemCooldown('xblockfire:raise_gun'))`. In C++ simply track `raiseEndTick = currentTick + raiseTime` per player (no MC item-cooldown API needed since no item declares the category).
- `cleanupPlayer`: clearRaiseDuration.
- `world.afterEvents.playerHotbarSelectedSlotChange` (payload: player, itemStack = newly selected item or undefined, previous/new slot): (1) clearPendingReleaseFire; (2) stopFiring; (3) `cancelReload(id)`; if a session existed: `player.stopSound(session.reloadSound)` and set native `player:state.reload` = 'fail'; (4) if new item is an actor with `gun` component -> `startRaise(player, actor)`. The fire-cooldown timer is NOT cleared on switch; the raise record is NOT cleared when switching to a non-gun.
- `world.beforeEvents.playerLeave`: `gunRuntimeState.cleanupPlayer(player.id)`.

### 5.8 GunWeight (systems/gun/GunWeight.ts)
`world.afterEvents.playerHotbarSelectedSlotChange`: `movement = player.getComponent('movement')`; `weight = movement.defaultValue`; if `ev.itemStack` is an actor with `item_weight` -> `weight = item_weight.weight`; `movement.setCurrentValue(weight)`. Guns: 0.09-0.12 (see table); any non-actor item resets to default (BP player movement 0.13). Runs only on slot change (not on item pickup/respawn).

### 5.9 GunFireSystem (systems/gun/GunFireSystem.ts)
Event subscriptions:
1. `world.beforeEvents.itemUse` (source Player): require native `player:can_use_item` true (else return; false during freeze/round end, set by game phase modules); `handItem = mainhand item`, must exist and `ActorManager.isActor`; actor must have `gun` component; `isReloading = native 'player:state.reload' === 'reloading'`; `if (isReloading && !release_to_fire) return` (only AWP can prime while reloading); `GunFireSystem.startFiring(player, actor)`. Relies on exactly one `itemUse` per right-click press.
2. `world.afterEvents.itemReleaseUse`: release path (below).
3. `world.afterEvents.itemStopUse`: `clearPendingReleaseFire(id)`; `stopFiring(id)`.
4. `world.afterEvents.playerLeave` (playerId): `cleanupPlayer(playerId)`.

`startFiring`: Fully-Auto -> `fullAutoFire`; Semi-Auto -> `semiAutoFire`.

`fullAutoFire(player, actor)`:
- Return if `!isRaised`, or `hasFullAutoTask(id)`, or `isFireCoolingDown(id)`.
- `rate = fire_rate`; `fire(player, actor)` immediately (result ignored; NO `gunFired` event); `taskId = system.runInterval(() => { if (!isFullAutoTask(id, taskId)) return; fire(player, actor); }, rate)`; `cooldownTaskId = runTimeout(() => clearFireCooldown(id), rate)`; `startFireCooldown(id, cooldownTaskId)`; `setFullAutoTask(id, taskId)`.
- The interval does not re-check hand item/alive/ammo/can_use_item/raise; it stops only via `stopFiring` (itemStopUse, slot change, reload start, leave). With empty mag it keeps calling `fire`, i.e. the empty-click sound repeats every `rate` ticks until release.

`semiAutoFire(player, actor)`:
- If `release_to_fire` (AWP): `setPendingReleaseFire(id, {actor, fireMode, fireRate})` and return (no raise/cooldown/ammo checks at press).
- Else: return if `!isRaised` or `isFireCoolingDown`; `if (fire(player, actor)) emitGunFired(player, fireMode, fireRate)`; then ALWAYS start cooldown: `startFireCooldown(id, runTimeout(clearFireCooldown, fireRate))` (even after an empty click).

`fire(player, gunActor)` -> bool:
- `mag = gun_magazine`; if `mag.ammo <= 0`: `system.run(() => Sound.playTo('xblockfire.empty_gun', player))`, return false.
- `mag.ammo--` (1 per trigger pull regardless of pellets); for `bullet_spread` iterations (1, or 8 for SG200) call `BulletSystem.shoot(player, gunActor)`; `system.run(() => GunAnimations.playGunFireAnimation(player, gunActor))` (one shake + one sound per pull); return true.

Release path (`itemReleaseUse`, AWP): `pending = consumePendingReleaseFire(source.id)`; none -> return; if native `player:state.reload === 'reloading'` return; if `!isRaised` return; if `isFireCoolingDown` return; `if (fire(source, pending.actor)) emitGunFired(source, pending.fireMode, pending.fireRate)`; then `startFireCooldown(id, runTimeout(clearFireCooldown, pending.fireRate))`. NOTE ordering: `itemStopUse` also fires on release and clears the pending; the script depends on `itemReleaseUse` being processed before `itemStopUse`. In C++ implement: on use release -> fire if pending; on use cancel/slot change -> discard pending.

`gunFired` payload: `{shooter: Player, fireMode: FireModeEnum, fireRate: number}` via `gameEvents.emit` (event/EventEmitter, type in event/GameEvent.ts). Only the semi-auto paths emit it (full-auto never does). No subscriber found outside weapon/ in the files grepped (check HUD `GunFireCooldownView`).

### 5.10 GunReloadSystem (systems/gun/GunReloadSystem.ts)
Trigger chain: sneak + attack swing while holding a main/secondary weapon or spyglass -> anim controller enters `pre_reload` -> entity event `property:state.reload.pre_reload` -> script `world.afterEvents.dataDrivenEntityTrigger` (only if `ev.entity instanceof Player`) -> `new GunReloadSystem(player).playerReload()`. Also eventId `property:state.reload.fail` -> `cancelActiveReload()`. The reload input is "sneak + left click". C++ may either keep the BP controllers and listen to those events, or implement directly from input; preserve the property state machine if controllers are kept.

`playerReload()`: try { hand item must exist; must be actor; `canReload(actor)` else throw; `startReload(actor)` } catch -> `cancelReload()`.
- `canReload`: `isRaised(player)`; native `player:state.reload !== 'reloading'`; has `gun_magazine`; `ammo < capacity` AND (`isDeathmatchInfiniteAmmoActive()` OR `storageAmmo > 0`). `isDeathmatchInfiniteAmmoActive()` = `gameroom().gameMode === GameModeEnum.Deathmatch` (modules/core/GameRoom, GameModeEnum).
- `startReload(actor)`: `reloadTime = gun_reload.reload_time`; `startTick = system.currentTick`; `gunRuntimeState.stopFiring(id)`; `progressTask = system.runInterval(() => player.onScreenDisplay.setActionBar(progressBar(reloadTime, system.currentTick - startTick, 30)))` (every tick); `timeoutTask = system.runTimeout(() => finishReload(actor), reloadTime)`; `setReloadSession(id, {timeoutTaskId, progressTaskId, reloadSound: 'xblockfire.reload.<typeId>'})`; set native `player:state.reload` = 'reloading'; `GunAnimations.playGunReloadAnimation`.
  - `progressBar(duration, current, 30, '|', '|')` (utils/others/Format): returns 'Invalid progress bar parameters.' if duration<=0, current<0 or current>duration; else `filled = round(current/duration*30)`; string = `FC.Green + '|'*filled + FC.Gray + '|'*(30-filled)` (FC = utils/FormatCode; presumably §a/§7, verify).
- `finishReload(actor)`: `session = completeReload(id)` (clears the progress interval); no session -> return; else `complete(actor)`.
- `complete(actor)`: no magazine -> `cancelReload()`; `needed = capacity - ammo`; `infinite = isDeathmatchInfiniteAmmoActive()` (re-evaluated); `transfer = infinite ? needed : min(needed, storageAmmo)`; `ammo += transfer`; `if (!infinite) storageAmmo -= transfer`; set native `player:state.reload` = 'success'. (Leftover rounds in mag are kept; mag topped up.) Does not verify the same weapon is still held (slot change cancels; controller also fails if item swapped); does not clear the action bar; no finish sound.
- `cancelReload()`: `session = gunRuntimeState.cancelReload(id)`; if `session?.reloadSound` -> `player.stopSound(reloadSound)` (stops only the owner's copy; other players' `.3d` sound keeps playing); set native `player:state.reload` = 'fail'. This is also the way a rejected reload resets the controller (pre_reload -> fail -> idle). The 'fail' write leads the controller to fire `property:state.reload.fail`, which re-invokes `cancelActiveReload` (idempotent).
- Reload is blocked while the gun is still being raised.

### 5.11 Other module interfaces
`GunFireCooldownView.startRaise(player, raiseTime)` (ui/hud/views/GunFireCooldownView.ts) is invoked from GunRaiseSystem. Not read in this scope.

---
## 6. Events and interfaces summary
Emitted (`gameEvents`): `playerDied {attacker: Player, deadPlayer: Player}` (type `{deadPlayer: Player, attacker?: Entity}`) on lethal bullet; `gunFired {shooter, fireMode, fireRate}` (semi-auto only).
Consumed from others: `LoadoutManager.applyArmorReduction(target, dmg) -> number`; `MemberManager.getPlayerTeam(player)`; `InvincibilitySystem.isInvincible(player)`; `gameroom().gameMode`, `GameModeEnum.Deathmatch`; `Sound`; `GunFireCooldownView.startRaise`; `progressBar`; `getPlayerHandItem(player)` = `player.getComponent('equippable').getEquipmentSlot(Mainhand).getItem()`; property helpers (`entity_native_property`, `set_entity_native_property`, `entity_dynamic_property`, `set_entity_dynamic_property`).
Provided to others: `ActorManager` (isActor/getActor/setActor/removeActor), the 7 gun actor classes, `GUN_CONFIGS`, `gunRuntimeState`, `GunRaiseSystem.isRaised`.

Properties:
- Item dynamic: `item:uuid` (string).
- Entity dynamic: `player:is_alive` (boolean; set by game phase modules, e.g. PreRoundStart/RoundEnd/deathmatch Action/PreStart/Gameover, PlayerDeathHandler).
- Native (BP) player properties: `player:state.reload` (enum), `player:is_moving` (bool), `player:can_use_item` (bool; set true at Buying/Deathmatch Action/respawn, false at PreRoundStart/Gameover), `player:is_holding_gun` (bool). Grenade: `grenade:throwing_type`, `grenade:type` (out of scope).

Script API summary (this scope): `world.beforeEvents.itemUse/entityRemove/playerLeave`, `world.afterEvents.itemReleaseUse/itemStopUse/playerLeave/playerHotbarSelectedSlotChange/dataDrivenEntityTrigger`; `system.run/runTimeout/runInterval/clearRun/currentTick`; `Dimension.getBlockFromRay(loc, dir, {maxDistance:100})`, `Dimension.getEntitiesFromRay(loc, dir, {excludeNames, maxDistance})`, `Dimension.spawnParticle(id, loc)` (no molang); `Player.getViewDirection/getHeadLocation/getRotation/isSneaking`; `player.getItemCooldown/startItemCooldown`; `player.playSound/stopSound`; `player.onScreenDisplay.setActionBar(string)`; `player.runCommand('camerashake add @s ...')`; components `health` (`currentValue`, `setCurrentValue`), `movement` (`defaultValue`, `setCurrentValue`), `equippable`; `Player.addEffect('slowness', 5, {amplifier:0, showParticles:false})`; `Player.applyDamage(0.001, {cause: override})`; ItemStack API (ctor, nameTag, setLore, keepOnDeath, lockMode, setCanDestroy, setCanPlaceOn, dynamic properties); `Entity.getProperty/setProperty`. NOT used here: applyKnockback, camera, inputPermissions, tags, scoreboard, setTitle.

---
## 7. BP entities/player.json (overrides `minecraft:player`, format 1.21.0)
- description: identifier `minecraft:player`, spawn_category creature, is_spawnable false, is_summonable false.
- `scripts.animate`: main_weapon_reload, secondary_weapon_reload, player_movement, player_gun_holding, throwing_flashbang, throwing_smoke_grenade, throwing_fragmentation, throwing_incendiary_grenade.
- `animations` map: secondary_weapon_reload -> `controller.animation.player.secondary_weapon.reload`; main_weapon_reload -> `controller.animation.player.main_weapon.reload`; player_movement -> `controller.animation.player.movement`; player_gun_holding -> `controller.animation.player.gun_holding`; throwing_flashbang -> `controller.animation.player.grenade.flashbang`; throwing_smoke_grenade -> `...grenade.smoke_grenade`; throwing_fragmentation -> `...grenade.fragmentation`; throwing_incendiary_grenade -> `...grenade.incendiary_grenade` (the four grenade controllers are NOT in player.animation_controllers.json; defined elsewhere).
- Properties (all `client_sync: true`): `player:state.reload` enum [idle, pre_reload, reloading, success, fail] default idle; `player:is_moving` bool false; `player:can_use_item` bool false; `player:is_holding_gun` bool false.
- Component groups: `throwing_smoke_grenade`, `throwing_flashbang`, `throwing_fragmentation`, `throwing_incendiary_grenade`: each `minecraft:spawn_entity` with two entries (single_use true, min/max_wait_time 0, num_to_spawn 1): spawn `xblockfire:smoke_grenade` / `xblockfire:flashbang` / `xblockfire:fragmentation` / `xblockfire:incendiary_grenade` with spawn_event `set_overhand` when `is_sneaking == false`, `set_underhand` when `is_sneaking == true`.
- Components: 
  - `minecraft:damage_sensor`: one trigger, filters any_of [ all_of(self has_tag "attacker", other has_tag "attacker"), all_of(self has_tag "defender", other has_tag "defender") ], `deals_damage: false` (blocks damage between same-side players; tags set by team modules).
  - `type_family` ["player"]; `health` value 40, max 40; `player.saturation` value 5, max 20; `is_hidden_when_invisible`; `collision_box` width 0.55, height 1.8; `movement` value 0.13; `can_climb`; `attack` damage 0; `nameable` always_show false, allow_name_tag_renaming false; `physics` push_towards_closest_space true; `pushable` is_pushable true, is_pushable_by_piston true; `conditional_bandwidth_optimization` {}; `block_climber` {}.
  - Keep this BP in the pack (health 40 and movement 0.13 depend on it).
- Events:
  - `event:throwing_<smoke_grenade|flashbang|fragmentation|incendiary_grenade>`: add same-named component group; `queue_command` `clear @s xblockfire:<smoke_grenade_item|flashbang_item|fragmentation_item|incendiary_grenade_item> 0 1`.
  - `property:state.reload.idle` -> player:state.reload = "idle"; `...pre_reload` -> "pre_reload"; `...reloading` -> "reloading"; `...success` -> **"idle"** (maps to idle, not success); `...fail` -> "fail".
  - `property:add_moving` / `property:remove_moving` -> player:is_moving true / false.
  - `property:holding_gun` / `property:not_holding_gun` -> player:is_holding_gun true / false.
  Script listens (dataDrivenEntityTrigger) only to `property:state.reload.pre_reload` and `property:state.reload.fail`.

---
## 8. BP animation_controllers/player.animation_controllers.json (format 1.10.0)
### controller.animation.player.main_weapon.reload and controller.animation.player.secondary_weapon.reload
States: `idle` (initial), `pre_reload`, `reloading`, `success`, `fail`; every state's on_entry runs `/event entity @s property:state.reload.<state>`.
- idle -> pre_reload (main): `q.is_sneaking&&v.attack_time&&q.is_alive&&q.property('player:state.reload') != 'reloading'&&q.equipped_item_all_tags('slot.weapon.mainhand', 'xblockfire:main_weapon')` OR the same with `q.is_item_name_any('slot.weapon.mainhand', 0, 'minecraft:spyglass')` replacing the tag test (AWP). Secondary controller: only the `xblockfire:secondary_weapon` tag form.
- pre_reload -> reloading when `q.property('player:state.reload') == 'reloading'`; -> fail when == 'fail'.
- reloading -> success when property == 'success'; -> fail when `(!has main_weapon tag && !spyglass) || !q.is_alive` (secondary: `!has secondary_weapon tag || !q.is_alive`); -> fail when property == 'fail'.
- success -> idle: `1` (success on_entry event sets property to idle).
- fail -> idle when `!v.attack_time` (waits for swing to end).
Reload input = sneak + attack swing.

### controller.animation.player.movement
not_moving (initial; on_entry `property:remove_moving`) <-> moving (on_entry `property:add_moving`). not_moving -> moving: `q.is_moving&&q.is_alive`. moving -> not_moving: `!q.is_moving || !q.is_alive`.

### controller.animation.player.gun_holding
not_holding (initial; on_entry `property:not_holding_gun`) <-> holding (on_entry `property:holding_gun`). not_holding -> holding: `q.equipped_item_all_tags('slot.weapon.mainhand', 'xblockfire:gun')&&q.is_alive` OR `q.is_item_name_any('slot.weapon.mainhand', 0, 'minecraft:spyglass')&&q.is_alive`. holding -> not_holding: `!q.equipped_item_all_tags('slot.weapon.mainhand','xblockfire:gun')&&!q.is_item_name_any('slot.weapon.mainhand',0,'minecraft:spyglass')||!q.is_alive`.
Any vanilla spyglass counts as a gun in the controllers, regardless of actor registry. `player:is_holding_gun` is not read by scripts in this scope (client/RP use).

---
## 9. Tricky behaviors / bugs worth preserving or deliberately fixing
1. Full-auto never emits `gunFired`; semi-auto does (only when a bullet was actually fired).
2. Ammo state is in-memory per ItemActor keyed by item uuid; Hotbar clone resets to full ammo; server restart loses all gun actors.
3. `bullet_spread` = pellet count; angular spread is the `offset` (radians, uniform per axis around world X/Y/Z).
4. `hitBlockDistance` uses block origin, not intersection; decal offset adds 1.02 on positive faces.
5. Bullet hole spawns even if an entity was hit earlier along the ray.
6. Damage distance bucket is attacker-feet to target-feet; hit part from ray Y at entry vs victim feet (legs <= 0.85, body <= 1.45, head otherwise).
7. Same-team check treats (undefined, undefined) as same team.
8. Lethal shot only emits `playerDied` (does not set health 0); non-lethal sets health = health - armor-reduced damage. Damage is applied one tick after the shot (`system.run`).
9. Hit feedback: slowness I for 5 ticks, `game.player.hurt` to victim, `applyDamage(0.001, override)`, `damage.fallsmall` pitch 2.5 to attacker (also on lethal hits).
10. Raise gate (hotbar change -> `raiseTime` ticks) blocks fire and reload; AWP press primes without raise check but release checks it.
11. Fire cooldown via timer-task existence; semi-auto cooldown also started on empty clicks; full-auto interval period = fire_rate.
12. Full-auto interval persists with empty mag (empty-click sound every rate ticks); reload start stops it.
13. Reload = sneak + swing; cancelled by slot change/leave; tops up magazine (reserve decremented unless Deathmatch = infinite); 30-char action bar progress every tick.
14. AWP can prime during reload, but release path refuses while reloading.
15. Movement speed = gun weight set on slot change only; default restored for non-actor items.
16. Tracer particles duplicated per viewer (see 5.5).
17. WeaponTypes.d.ts PendingReleaseFire/ReloadSession are obsolete.
18. Resource ids: sounds `xblockfire.fire.<id>`, `xblockfire.fire.<id>.3d` (vol 4), `xblockfire.reload.<id>` (+`.3d`, vol 4), `xblockfire.raise.<id>`, `xblockfire.empty_gun`, vanilla `game.player.hurt`, `damage.fallsmall`; particles `xblockfire:bullet_trajectory`, `xblockfire:bullet_hole_xz|xy|yz`; command `camerashake add @s <level> <dur> rotational`.
