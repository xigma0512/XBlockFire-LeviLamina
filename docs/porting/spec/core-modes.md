# Port Spec: core / game modes / loadout / events / UnCommonItems

Scope (TS root `scripts_addon/scripts/`): `modules/core/{GameRoom,GameModeEnum,LoadoutManager}.ts`, `modules/core/gamemodes/**`, `modules/core/index.ts` (EMPTY file, 0 bytes), `event/{EventEmitter,GameEvent}.ts`, `modules/combat/ItemManager.ts`.
Excluded (other specs): `core/gamephase/**`, `core/c4state/**`. Related files read only for interface context: `ui/form/shop/ShopCatalog.ts`, `ShopTypes.d.ts`, `ui/hotbar/Hotbar.ts`, `utils/ItemStackFactory.ts`, `utils/Variable.ts`, `command/handlers/Rooms.ts`, `modules/player/PlayerDeathHandler.ts`, `modules/player/AlliesMarker.ts`, `settings/config.ts`.

Coordinator decisions: target is native C++ LeviLamina; the old `AlliesMarker` particle marker is REMOVED and replaced by a team silhouette (see section 10 for the mode hooks).

---
## 0. Module overview / dependency graph

```
GameRoomFactory.createRoom(mode,mapId) --> GameRoom{gameMode,gameMapId,activeMode:IGameMode,modeTaskIds}
                                                |  GameModeRegistry.getMode(modeEnum)
                                                v
                IGameMode  <-- BombPlantMode / DeathmatchMode
   (phase factories, tasks, onPlayerDeath, shop, loadout, point limit, allies marker hook)

gameEvents (EventEmitter): 'playerDied', 'gunFired'
LoadoutManager (per-player loadout state + hotbar writer) <-- EconomyManager (BombPlant points), DeathmatchLoadout
UnCommonItems (armor ItemStacks stored in a world chest)
Variable store (utils/Variable.ts): global string->any map used for scores/kills/deaths
```

Global "variable" store (utils/Variable.ts, needed for DeathmatchState): a single process-global `Map<string, any>` with `variable(k)`, `set_variable(k,v)`, `clear_variable(k)`, `reset_variables()` (clears EVERYTHING, including BombPlant keys such as attacker_score/defender_score and all `<name>.kills/.deaths`). In C++: a global `unordered_map<string, variant<int,bool,string,...>>`. Keys used elsewhere: `attacker_score`, `defender_score`, `winner`, `<playerName>.kills`, `<playerName>.deaths`.

---
## 1. GameModeEnum.ts

String enum (value equals name; used for command enum `xblockfire:enum.gamemode` via `Object.values`, so order matters: BombPlant, Deathmatch):
- `BombPlant = "BombPlant"`
- `Deathmatch = "Deathmatch"`

## 2. IGameMode.d.ts (interface)

```
modeId: GameModeEnum (readonly)
createIdlePhase(): IPhaseHandler          // required
createForceStartPhase(): IPhaseHandler    // required
setupModeTasks(): number | number[]       // required; returns scheduler task id(s) to cancel on room close
// optional (callers use `?.`; absent => no-op / fallback):
onPlayerDeath?(deadPlayer, attacker?)
getShopPointLimit?(attackerScore, defenderScore): number
onAlliesMarkerUpdate?(viewer, groupPlayers[])
openShop?(player)
applyLoadout?(player)
```
`IPhaseHandler` is a global ambient type (gamephase scope). C++: abstract class; optional methods get default empty bodies. `getShopPointLimit` caller fallback (BombPlantShop `?? EquipmentPointManager.getPointLimit(...)`) is never hit since both modes implement it.

## 3. GameModeRegistry.ts

- Static `Map<GameModeEnum, IGameMode>` pre-populated at class-load: `BombPlant -> new BombPlantMode()`, `Deathmatch -> new DeathmatchMode()` (stateless singletons).
- `register(mode)`: `modes.set(mode.modeId, mode)` (overwrite).
- `getMode(id)`: returns the mode, or **falls back to BombPlant** if unknown.

## 4. GameRoom.ts

`class GameRoom` (not exported) with static `gameroom` singleton:
- fields: `gameMode`, `gameMapId: number`, `activeMode: IGameMode`, private `modeTaskIds: number[]`, `isClosed=false`.
- ctor(gameMode, gameMapId): `activeMode = GameModeRegistry.getMode(gameMode)`; `tasks = activeMode.setupModeTasks()`; `modeTaskIds = Array.isArray(tasks) ? tasks : [tasks]`.
- `close()`: idempotent; `system.clearRun(id)` for each; clears list; `isClosed = true`.
`GameRoomFactory.createRoom(mode, mapId)`: `GameRoom.gameroom?.close(); GameRoom.gameroom = new GameRoom(mode, mapId)`.
`gameroom()`: lazy default: if none exists create `new GameRoom(GameModeEnum.BombPlant, 0)` (map id 0), return it.

Key behaviors:
- Changing mode OR map via commands recreates the room, preserving the other value: `createRoom(mode, gameroom().gameMapId)` / `createRoom(gameroom().gameMode, mapId)`. It does NOT reset the current phase, scores, teams, players or loadouts. Phases pick up the new mode via `gameroom().activeMode.createIdlePhase()` (BlankPhaseHandler) or `createForceStartPhase()` (/forcestart).
- Commands (Rooms.ts): `setting_gamemode` validates against `Object.values(GameModeEnum)` else returns message `§7>> §c未知的遊戲模式` status 1; success: chat `§e遊戲模式 - §a<mode>`, message `§7>> §e設定遊戲模式為 §a<mode>`. `setting_map` checks `MapRegister.availableMaps.has(mapId)` (else `§7>> §c未知的地圖編號`); chat string is `$§e遊戲地圖 - §a<map.name>` (note the stray leading `$` bug in the TS template literal), message `§7>> §e設定遊戲地圖為 §a<map.name>`. `/forcestart` (admin): `PhaseManager.updatePhase(activeMode.createForceStartPhase())`, chat `§d遊戲已強制開始`, message `§7>> §d強制開始`. (BombPlant => `PreRoundStartPhase`; Deathmatch => `DeathmatchPreStartPhase`.)
- `setupModeTasks` in BOTH modes registered a 3-tick interval running `AlliesMarker.updateMark()`. In the C++ port replace with the silhouette-mark sync task (3-tick cadence is reasonable) registered through the same hook so `close()` cancels it. Store task handles in `std::vector`, or use a room-generation token.
- Callers of `gameroom()`: command Rooms.ts; BlankPhaseHandler (`createIdlePhase`); bombplant/deathmatch phases (`gameMapId`, `gameMode`, `activeMode.applyLoadout?.()`); PlayerDeathHandler (`activeMode.onPlayerDeath?.()`); ShopListener (`activeMode.openShop?.()`); BombPlantShop (`getShopPointLimit`); AlliesMarker; HUD views; `gameroom().gameMode === Deathmatch` checks in GunReloadSystem (line 112, infinite reserve ammo in Deathmatch) and WeaponView (shows '∞' instead of storageAmmo).

## 5. event/ (EventEmitter.ts, GameEvent.ts)

`GameEvent` payload map:
- `playerDied`: `{ deadPlayer: Player; attacker?: Entity }` (attacker may be any Entity; the consumer filters `instanceof Player`).
- `gunFired`: `{ shooter: Player; fireMode: FireModeEnum; fireRate: number }` (FireModeEnum from combat/weapon/WeaponEnum).

`EventEmitter` (singleton `gameEvents`): `Map<eventName, Listener[]>`.
- `subscribe(name, fn)` appends, returns fn.
- `unsubscribe(name, fn)`: replaces the list with one filtered by identity (safe during emit).
- `emit(name, data)`: no entry => return; else synchronous `forEach` in subscription order. An exception in a listener propagates and aborts later listeners.
Emitters: `playerDied` from PlayerDeathHandler (delayed `system.runTimeout(..., 5)` after `entityDie`), BulletDamage.ts:33, ExplosionSystem.ts:78, AreaEffectSystem.ts:117; `gunFired` from GunFireSystem.ts:89.
Subscribers: `playerDied` -> PlayerDeathHandler (ONLY consumer); `gunFired` -> GunFireCooldownView.ts:75 (HUD cooldown).
C++: typed synchronous signals (two event structs); main thread only.

PlayerDeathHandler `playerDied` listener (context; belongs to player scope):
1. ignore if `!MemberManager.includePlayer(deadPlayer)`; ignore if dead player already in `deathPlayers` set (entries removed after 20 ticks).
2. dynamic property `player:is_alive=false`; `variable("<name>.deaths") += 1`; if attacker is a Player and != dead: death message and `<name>.kills += 1`.
3. `gameroom().activeMode.onPlayerDeath?.(deadPlayer, attacker /*Player|undefined*/)`.
=> kills/deaths counters are incremented BEFORE the mode hook.

## 6. modules/combat/ItemManager.ts (`UnCommonItems`)

Purpose: obtain pre-made team armor ItemStacks (custom attributes/textures) by cloning from a chest in the world.
- Config (`settings/config.ts` `Config.uncommon_items`): `CONTAINER_LOCATION = {x:155, y:123, z:-2}` (overworld); slot map `ITEM_LIST`: `defender_helmet:0, defender_chestplate:1, defender_leggings:2, defender_boots:3, attacker_helmet:4, attacker_chestplate:5, attacker_leggings:6, attacker_boots:7`.
- `getItem(type)`: lazily caches the chest's `inventory` container in a static. Looks up `world.getDimension('overworld').getBlock(CONTAINER_LOCATION)`; throws `Error('Cannot found UnCommonItems container.')` if block undefined (chunk not loaded) or lacks `inventory` component. Then `container.getItem(slot)?.clone()`; throws `Error('<type> item is undefined')` if empty. Sets clone's `lockMode = ItemLockMode.slot`; returns it.
- Quirks: container cached forever (no revalidation); throws when the chunk is not loaded at first call (map needs a ticking area there).
C++ port: either keep the chest approach (read block entity container at those coords, clone ItemStack, set lock-in-slot) or construct the armor in code (needs same item ids/NBT as the chest contents; inspect the world file/resource pack for exact ids). Keep lock mode = in-slot and the slot indices.
Users: PreRoundStart.ts (~lines 139-150, head/chest/legs/feet per team) and `DeathmatchLoadout.applyTeamArmor`.

## 7. LoadoutManager.ts

Per-player shopping loadout + writer of hotbar slots. Keyed by Player object identity (`Map<Player, PlayerLoadout>`); in C++ key by XUID/UUID and clean up on disconnect (note: in TS a rejoining player is a new object so gets a default loadout; keep that by clearing on leave).

```
PlayerLoadout { primary?: string (productId); secondary: string; armorTier: 'none'|'light'|'heavy'; throwables: Map<productId, amount> (insertion ordered) }
```
Default (`initialize`/`initializePlayer`, aliases): `{ secondary:'glock17', armorTier:'none', throwables:{}, primary: undefined }`.
`getLoadout(player)`: lazily initializes if missing.
`remove`/`removePlayer` (aliases): delete entry. Callers of `initializePlayer`: BombPlant Idle.ts:95 and Deathmatch Idle.ts:80 (per player at Idle/reset).

Armor: `getArmorReduction`: light = 0.30, heavy = 0.45, none = 0. `applyArmorReduction(player, damage) = Math.ceil(damage * (1 - reduction))` (CEIL, doubles; use `std::ceil(damage * (1.0 - r))` with `double`, NOT float, to match). Used by BulletDamage.ts:25 on the target before applying damage.
`getThrowableAmount(player,id)`: amount or 0. `getThrowableTotal`: sum of amounts.
`isProductSelected(player, product)`: primary -> `loadout.primary === id`; secondary -> `loadout.secondary === id`; throwable -> amount > 0; else (armor) -> `loadout.armorTier === product.armorTier`.
`clearPrimary`: primary=undefined, `applyHotbar`.
`removeThrowable(id)`: amount<=1 => delete entry else amount-1; `applyHotbar`.
`clearThrowables`: clear map; `applyHotbar`.
`describeLoadout(player)` returns `{primary, secondary, armor, throwables}` strings: primary = product name or `'無'`; secondary = product name or `'Glock17'`; armor = armor product name or `'無護甲'`; throwables = `"<name> x<amount>"` joined by `', '`, or `'None'` when empty (productId if name lookup fails).
`requireItemProduct(id, category)`: if product missing or category mismatch throw `LoadoutError('shop.error.product_not_found')` (LoadoutError extends Error; message is a LANG KEY shown to the player by shop UI catch blocks).
`setPrimaryFree(id)`: require 'primary', set, `applyHotbar`. `setSecondaryFree(id)`: require 'secondary', set, `applyHotbar`. `setArmorFree(tier)`: `getArmorProduct(tier)` else throw `LoadoutError('shop.error.product_not_found')`; sets armorTier; does NOT call applyHotbar. `applyCurrentHotbar(player)`: public wrapper of `applyHotbar`.

`applyHotbar(player)` exact algorithm:
1. `hotbar = HotbarManager.getPlayerHotbar(player)` = snapshot of inventory container slots 0..8.
2. `items[0] = primary ? createProductItem(requireItemProduct(primary,'primary')) : undefined`.
3. `items[1] = createProductItem(requireItemProduct(secondary,'secondary'))` (always a fresh item, i.e. a new weapon actor each call => ammo/state reset whenever the hotbar is re-applied; preserved behavior).
4. For every catalog product in category 'throwable': `items[product.slot] = undefined` (slots 4,5,6,7 cleared).
5. For each `[productId, amount]` in loadout.throwables: `item = createProductItem(requireItemProduct(id,'throwable')); item.amount = amount; items[product.slot] = item`.
6. `HotbarManager.sendHotbar(player, hotbar)` => `container.setItem(i, items[i])` for i in 0..8 (all 9 slots written; unmodified ones re-written from snapshot).
`createProductItem(product)`: if product has `itemActor` (guns): `item = new product.itemActor().item` (constructs a weapon Actor registered with ActorManager and yields the ItemStack with weapon lore/state); if `item.lockMode === none` set `slot`. Else (grenades): `ItemStackFactory.new({typeId: product.itemStackTypeId, lockMode: slot})`.
`ItemStackFactory.new` defaults: amount 1, nameTag undefined, lore undefined, keepOnDeath false, lockMode none, canDestroy/canPlaceOn undefined.

Cross-ref ShopCatalog (UI scope owns it, but required here). `THROWABLE_TOTAL_LIMIT = 4`. Products (id | category | name | pointCost | slot | maxAmount | item):
- glock17 | secondary | Glock17 | 0 | 1 | 1 | actor Glock17
- deagle | secondary | Deagle | 4 | 1 | 1 | actor Deagle
- ak47 | primary | AK47 | 8 | 0 | 1; m4a4 | primary | M4A4 | 8 | 0 | 1; sg200 | primary | SG200 | 6 | 0 | 1; p90 | primary | P90 | 5 | 0 | 1; awp | primary | AWP | 12 | 0 | 1 (all with actors)
- smoke_grenade | throwable | 煙霧彈 | 2 | 4 | 1 | `xblockfire:smoke_grenade_item`
- flashbang | throwable | 閃光彈 | 1 | 5 | 2 | `xblockfire:flashbang_item`
- fragmentation | throwable | 破片手雷 | 2 | 6 | 1 | `xblockfire:fragmentation_item`
- incendiary_grenade | throwable | 燃燒手雷 | 3 | 7 | 1 | `xblockfire:incendiary_grenade_item`
- armor_none | armor | 無護甲 | 0 | tier none; armor_light | 輕型護甲(30) | 4 | light; armor_heavy | 重型護甲(45) | 8 | heavy
Hotbar layout: 0 primary, 1 secondary, 2 (Deathmatch melee; BombPlant per phases), 3 (c4/defuser per phase scope), 4-7 throwables, 8 (Deathmatch shop feather).

## 8. BombPlant mode

### BombPlantConfig (ticks, 20 per second)
`IDLE_TIME 400`, `BUYING_TIME 400`, `ACTION_TIME 2400`, `C4_PLANTED_TIME 1000`, `ROUND_END_TIME 200`, `GAMEOVER_TIME 200`, `WINNING_SCORE 7`. (Consumers: gamephase/bombplant/*; RoundEnd.ts:57-67 winner when score >= 7; special case at `attacker+defender == WINNING_SCORE-1 (=6)`, see phases spec.)

### BombPlantMode (modeId BombPlant)
- `createIdlePhase()` -> `new IdlePhase()` (bombplant/Idle); `createForceStartPhase()` -> `new PreRoundStartPhase()`.
- `setupModeTasks()` -> 3-tick interval AlliesMarker.updateMark (replace per section 10).
- `onPlayerDeath(dead, attacker?)`: (1) `dropC4(dead)`; (2) dead's inventory `container.clearAll()` (`?.`); (3) `dead.setGameMode(Spectator)`. Attacker ignored (round scoring lives in the phase).
  - `dropC4`: if `container.find(new ItemStack('xblockfire:c4'))` is undefined return; else `C4Manager.updateState(new C4DroppedState(player.location))`. Runs BEFORE clearAll (order matters). C++: search inventory for typeId `xblockfire:c4`.
- `getShopPointLimit(a, d)` = `EquipmentPointManager.getPointLimit(a, d)`.
- `onAlliesMarkerUpdate(viewer, group)`: if viewer's team is Attacker and `C4Manager.getHandler()` has `stateTag === C4StateEnum.Dropped && entity`: `viewer.spawnParticle('xblockfire:allies_mark', loc, varMap)` where loc comes from `AlliesMarker.getMarkerTransform(viewer, c4entity.location + (0,2.3,0))` (null when distance <= 2 etc.) and `AlliesMarker.getVarMap(transform.size, {red:0, green:0, blue:1, alpha:1})` (BLUE marker). This is the dropped-C4 locator shown only to attackers. Decide in port whether to keep as an independent waypoint marker or drop. (`group` unused.)
- `openShop(player)`: if `PhaseManager.getPhase().phaseId !== BombPlantPhaseEnum.Buying` -> deferred (`system.run`, next tick) `player.sendMessage(FC.Red + L.translate('shop.error.not_buying'))` (`§c`); else deferred `Shop.openShop(player)` (BombPlantShop form). Deferral is needed because forms cannot open from inside the item-use event.
- `applyLoadout(player)` -> `LoadoutManager.applyCurrentHotbar(player)`.

### EquipmentPointManager (shop point budget)
`POINT_LIMITS = [6, 8, 10, 12, 14, 16, 16]` (length 7).
`getPointLimitForRound(round) = POINT_LIMITS[min(max(1, floor(round)), 7) - 1]`.
`getPointLimit(attackerScore, defenderScore) = getPointLimitForRound((a + d) % 7)`  (modulo array length; `round` = rounds already played).
Resulting limits by total rounds played t=a+d: t=0:6, 1:6, 2:8, 3:10, 4:12, 5:14, 6:16, 7:6 (wraps), 8:6, 9:8, 10:10, 11:12, 12:14, 13:16. Preserve exactly. PreRoundStart passes raw `variable(...)` values (could be undefined => NaN => undefined limit); in C++ scores are always initialized, BombPlantShop uses `|| 0`.

### EconomyManager (static; enforces points; throws LoadoutError(langKey))
- `getUsedPoints(player)`: sum pointCost of primary (if set), secondary, armor product (by tier), plus `pointCost * amount` for each throwable.
- `canAffordProduct(player, product, limit)`: `used + additional <= limit`; additional: throwable => full pointCost; primary/secondary/armor => `product.pointCost - (currently selected product in same category).pointCost` (no primary => 0).
- `setPrimary(player, id, limit)`: remember previous primary; `setPrimaryFree(id)`; if used > limit: rollback (previous ? `setPrimaryFree(previous)` : `clearPrimary`) then throw `LoadoutError('shop.error.no_points')`.
- `setSecondary`: same; rollback `setSecondaryFree(previous)`.
- `setArmor(tier)`: same; rollback `setArmorFree(previousTier)`.
- `addThrowable(player, id, limit)`: product = `requireItemProduct(id,'throwable')`; `current` = amount; `total` = `getThrowableTotal`; if `current >= product.maxAmount` throw `LoadoutError('shop.error.item_limit_reached')`; if `total >= 4` throw `LoadoutError('shop.error.throwable_total_limit_reached')` (check order: per-item max first, then total); `throwables.set(id, current+1)` (direct mutation, no hotbar yet); if over points: rollback (delete if current==0 else set current) and throw `no_points`; else `applyCurrentHotbar`.
- `sanitizeForCurrentRound(player, limit)` (called by PreRoundStart for every player each round): if used <= limit: `applyCurrentHotbar`, return false. Else: `clearPrimary`, `clearThrowables`, `setArmorFree('none')`; `secondary = getProduct(loadout.secondary)`; if missing or `secondary.pointCost > limit` => `setSecondaryFree('glock17')`; `applyCurrentHotbar`; return true (caller notifies the player the loadout was reset).
- Lang keys: `shop.error.not_buying`, `shop.error.product_not_found`, `shop.error.no_points`, `shop.error.item_limit_reached`, `shop.error.throwable_total_limit_reached` (values in lang files; copy).
- Loadouts persist across rounds and deaths; only `initializePlayer` at Idle (new game) resets.

## 9. Deathmatch mode

### DeathmatchConfig
`ACTION_TIME = 12000` (10*60*20), `WINNING_SCORE = 50` (team kills), `RESPAWN_DELAY = 100`, `THROWABLE_RESTOCK_INTERVAL = 600`, `GAMEOVER_TIME = 200`, `SHOP_ITEM_ID = 'minecraft:feather'`, `MELEE_ITEM_ID = 'minecraft:netherite_sword'`, `SHOP_POINT_LIMIT = 99999` (effectively free), `ARMOR_TIER = 'light'` (30% reduction for everyone).

### DeathmatchMode (modeId Deathmatch)
- `createIdlePhase()` -> `DeathmatchIdlePhase`; `createForceStartPhase()` -> `DeathmatchPreStartPhase`.
- `setupModeTasks()` -> 3-tick AlliesMarker update (see 10).
- `onPlayerDeath(dead, attacker?)`:
  1. `dead` inventory `clearAll()`; `dead.setGameMode(Spectator)`.
  2. If attacker: teams via `MemberManager.getPlayerTeam`; if `aTeam !== dTeam` AND both in {Attacker, Defender} => `DeathmatchState.addTeamScore(aTeam)`. Cross-team player kills only; suicides/world/teamkills score nothing.
  3. If `PhaseManager.getPhase().phaseId === DeathmatchPhaseEnum.Action`: `(phase as DeathmatchActionPhase).queueRespawn(dead)` (respawn after 100 ticks with countdown; see phase spec).
- `getShopPointLimit` -> 99999.
- `openShop(player)`: `canOpen()` := phaseId is `PreStart` or `Action`. If not: deferred `` `${FC.Red}Deathmatch shop is only available before and during action.` `` (hard-coded English, not a lang key). Else deferred `DeathmatchShop.open(player, 'primary', true, canOpen)` (initial tab 'primary', flag true, `canOpen` predicate re-checked by the UI).
- `applyLoadout(player)` -> `DeathmatchLoadout.apply(player)`.

### DeathmatchLoadout (static)
- `apply(player)` order: `clearObjectiveItems` -> `setArmorFree('light')` -> `clearThrowables` (calls applyHotbar) -> `applyCurrentHotbar` (applyHotbar again; two new weapon actors constructed, harmless duplicate) -> `applyMeleeItem` -> `restockThrowables` -> `applyShopItem` -> `applyTeamArmor`.
- `clearObjectiveItems`: for slot in 0..container.size-1, if item typeId is `xblockfire:c4` or `xblockfire:defuser` => `setItem(slot, undefined)`.
- `applyMeleeItem`: snapshot hotbar; `items[2] = new ItemStack('minecraft:netherite_sword')` with `lockMode = slot` (other defaults); send hotbar.
- `restockThrowables`: snapshot; `products` = catalog throwable products; `restocks = getDeathmatchThrowableRestocks(products, hotbar.items)` (maxAmount=1); none => return; for each restock with `itemStackTypeId`: `items[product.slot] = ItemStackFactory.new({typeId, amount:1, lockMode: slot})`; send. Called from `apply`, every 600 ticks by the Action phase for each player (line 65), and from DeathmatchShop line 94. Result: each of the 4 grenade types (slots 4-7) holds exactly 1; a slot with amount != 1 (e.g. 2 flashbangs) is replaced by 1 (amount reduced).
- `getDeathmatchThrowableRestocks(products, hotbarItems, maxAmount=1)`: keep products that have `itemStackTypeId` AND NOT (`hotbarItems[product.slot]?.typeId === product.itemStackTypeId && (item.amount ?? 1) === maxAmount`). I.e. restock when slot empty, holds another item, or amount != 1.
- `applyShopItem`: `items[8] = feather` (`minecraft:feather`, lockMode slot); send. (Right-click opens shop via ShopListener.)
- `clearShopItem`: if `items[8]?.typeId === 'minecraft:feather'` set undefined and send (called by Action phase at game end for all players).
- `applyTeamArmor`: team of player; return if not Attacker/Defender; `equippable.setEquipment(Head/Chest/Legs/Feet, ...)` with `UnCommonItems.getItem('attacker_helmet'|'attacker_chestplate'|'attacker_leggings'|'attacker_boots')` for Attacker, `defender_*` for Defender.
- Hotbar writes always snapshot-modify-send all 9 slots.

### DeathmatchSpawn
`randomSpawn(team in {Attacker,Defender})`: `map = MapRegister.getMap(gameroom().gameMapId)`; `spawns = map.positions.dm_spawns?.[team] ?? map.positions.spawns[team]` (DM-specific spawns if defined, else BombPlant team spawns); returns `spawns[floor(random()*len)]` (uniform). Empty array => undefined (guard in C++).

### DeathmatchState (global variable store, section 0)
Keys: `attacker_score`, `defender_score` (ints), `winner` (TeamEnum), `deathmatch_sudden_death` (bool), `<playerName>.kills`, `<playerName>.deaths` (ints).
- `reset(players)`: `reset_variables()` (wipes whole store), scores=0, `winner = TeamEnum.Spectator`, sudden_death=false, then for each player kills=0, deaths=0. Called by Deathmatch Idle.ts:85 with `MemberManager.getPlayers()`.
- `getScores()` -> `{attacker, defender}` (default 0). `addTeamScore(team)`: +1 for Attacker/Defender only. `setWinner`, `getWinner` (raw). `isSuddenDeath()`, `startSuddenDeath()`. `getKills(name)`, `getDeaths(name)` default 0.
Used by Gameover (stat lines `"<name> | K:<k> D:<d>"`), DeathmatchActionView HUD, Action phase (win check: score >= 50 wins; on timeout higher score wins, tie => sudden death during which the time counter stops decrementing).

---
## 10. Allies marker / silhouette replacement (guidance)

Original (to be removed): every 3 ticks, per viewer, per alive teammate (excluding self; `MemberManager.getPlayers({team, is_alive:true})`) spawn particle `xblockfire:allies_mark` to the viewer only at teammate location + (0,2.3,0), gated by raycast occlusion (`dimension.getBlockFromRay(headLoc, dir, {includeLiquidBlocks:false...})`, skip if distance <= 2) and size scaled with distance. Then `activeMode.onAlliesMarkerUpdate?.(viewer, groupPlayers)`. Only BombPlantMode implements the hook (blue dropped-C4 marker for attackers). Deathmatch has no override. Per coordinator decision the C++ version sends marker packets only to alive same-team non-self teammates (Attacker/Defender teams only), and the resource pack draws a through-wall outline only when occluded. Keep `onAlliesMarkerUpdate` as an optional hook if the dropped-C4 marker is retained.

---
## 11. API surface used in this scope (@minecraft/server)

- `system.runInterval(fn, 3)`, `system.clearRun(id)`, `system.run(fn)` (next tick), `system.runTimeout` (PlayerDeathHandler: 5-tick delay before emitting playerDied, 20-tick de-dup), `system.currentTick`.
- `Player.getComponent('inventory').container`: `.clearAll()`, `.find(ItemStack)`, `.getItem(i)`, `.setItem(i, item|undefined)`, `.size`.
- `Player.getComponent('equippable').setEquipment(EquipmentSlot.{Head,Chest,Legs,Feet}, item)`.
- `Player.setGameMode(GameMode.Spectator)`, `player.location`, `player.sendMessage(string)`, `player.spawnParticle(id, loc, MolangVariableMap)` (dropped-C4 marker only).
- `ItemStack`: `new ItemStack(typeId, amount)`, `.clone()`, `.amount`, `.lockMode = ItemLockMode.slot|none`, `.nameTag`, `.setLore`, `.keepOnDeath`, `.setCanDestroy/.setCanPlaceOn`.
- `world.getDimension('overworld').getBlock(pos)`, block `.getComponent('inventory').container`.
- No events subscribed in this scope (event/ is only the internal emitter); no dynamic properties, scoreboard, titles, sounds, camera, damage, or entity spawns here; no custom item components registered here.
- Item ids: `xblockfire:c4`, `xblockfire:defuser`, `xblockfire:smoke_grenade_item`, `xblockfire:flashbang_item`, `xblockfire:fragmentation_item`, `xblockfire:incendiary_grenade_item`, `minecraft:feather`, `minecraft:netherite_sword`; particle `xblockfire:allies_mark`.
- Format codes: `FC.Red`=`§c`, `FC.Yellow`=`§e`, `FC.Green`=`§a`, `FC.Gray`=`§7`, `FC.LightPurple`=`§d`; `L.translate(key, ...args)` for lang keys listed above.

## 12. Tricky behaviors / bugs worth preserving or consciously fixing
1. EquipmentPointManager uses `% 7` and clamps round to >= 1: totals 0 and 1 both give 6; totals 7 and 8 wrap back to 6 (reachable: games run up to 13 rounds).
2. `applyHotbar` constructs NEW weapon actors each call (ammo reset); every shop purchase and `sanitizeForCurrentRound` recreate guns. DeathmatchLoadout.apply calls it twice.
3. `setArmorFree` does not touch the hotbar; armor items are applied by phases/`UnCommonItems`, not LoadoutManager.
4. `EconomyManager.addThrowable` mutates the loadout before verifying points; rollback restores. Setters throw LoadoutError after rollback; UI shows `L.translate(error.message)`.
5. `dropC4` happens before `clearAll` in BombPlant death; Deathmatch removes c4/defuser explicitly at apply.
6. Deathmatch scoring only for cross-team player kills, even outside Action phase; respawn queued only in Action.
7. Deathmatch shop-denied message is hard-coded English; BombPlant's is a lang key.
8. `GameModeRegistry.getMode` unknown => BombPlant; `gameroom()` lazy default BombPlant/map 0; room recreation does not reset phase state.
9. `reset_variables()` in `DeathmatchState.reset` wipes all global variables.
10. `UnCommonItems` caches the chest container permanently and throws when its chunk is unloaded; armor application depends on chest at (155,123,-2) overworld slots 0-7.
11. `LoadoutManager.getLoadout` lazily re-creates a default loadout; keyed by Player object.
12. `core/index.ts` is empty (no barrel exports): nothing to port.
13. `setting_map` chat message has a stray `$` prefix (`$§e遊戲地圖 - ...`).
