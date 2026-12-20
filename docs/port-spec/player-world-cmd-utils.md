# Port Spec: player / world / settings / utils / command / types / main / event

Source root: `scripts_addon/scripts`. All tick counts are Minecraft ticks (20/s). `test.ts` does NOT exist (main.ts imports `./test`; the bundle presumably tolerates it) - ignore. No `index.ts` content in `modules/core/index.ts` (0 lines).

## 0. main.ts (boot order)
Imports (side-effect registration, in order): `modules/combat`, `modules/core`, `modules/player` (only imports PlayerDeathHandler; MemberManager gets loaded transitively), `modules/world` (WorldSetup), `command/CommandRegistry`, `ui/index`, `test`. In C++: equivalent init order = combat, core, player listeners, world listeners, commands, ui.

---
## 1. modules/player

### 1.1 TeamEnum
String enum: `Attacker='Attacker'`, `Defender='Defender'`, `Spectator='Spectator'`. String values are used verbatim in command enum `xblockfire:enum.team`, chat (`command.join_team` prints the raw string, e.g. `Attacker`) and map spawn tables (`spawns.Attacker`). Default team of any player = Spectator.

### 1.2 MemberManager (singleton `MemberManager`)
State: `playerTeam: Map<Player, TeamEnum>` (keyed by Player object; in C++ key by player UUID/xuid or Player*, careful with lifetime).
Constants: `MEMBER_JOIN_SOUND_ID='random.pop'`, `MEMBER_LEAVE_SOUND_ID='random.pop2'`.
Methods:
- `joinRoom(player)`: `playerTeam[player]=Spectator`; chat `§a` + L('member.join', player.name) to ALL players (`getPlayers()` with no filter, includes the joiner); play sound `random.pop` to all players `{pitch:1.4, volume:0.8}`.
- `leaveRoom(player, playerName=player.name)`: erase from map; chat `§c` + L('member.leave', playerName) to all remaining players (player already gone from world list at that time because executed via system.run after beforeEvents.playerLeave); sound `random.pop2` `{pitch:0.8, volume:0.8}`.
- `includePlayer(player)`: map contains key.
- `getPlayers({team?, is_alive?})`: start from `world.getAllPlayers()` (ALL online players, not just map members). If `team` defined: keep players where `getPlayerTeam(p)===team` (NOTE: getPlayerTeam inserts Spectator for unknown players as side effect). If `is_alive` defined: keep players where dynamic property `player:is_alive` (boolean) `===` is_alive. NOTE: unset property is `undefined`, so `is_alive:false` does NOT match a player whose property was never set (strict ===); `is_alive:true` matches only explicitly true. Preserve: in C++ model as optional<bool> per player; `false` filter matches only explicit false.
- `setPlayerTeam(player, team)`: set.
- `getPlayerTeam(player)`: lazily insert Spectator, return.
Events subscribed:
- `world.afterEvents.worldLoad`: for every player already online -> `joinRoom` (no lobby setup here).
- `world.afterEvents.playerSpawn` with `initialSpawn===true`: `joinRoom(player)` then `setupLobbyPlayer(player)`.
- `world.beforeEvents.playerLeave`: capture player and name; `system.run(() => leaveRoom(player, name))` (next tick).
Persistence: team map is in-memory only; `player:is_alive` is an entity dynamic property (persisted in player data, boolean; set by game phases e.g. PreRoundStart sets true, death handler sets false). In C++ dynamic properties may be replaced by an in-memory map unless persistence across restarts is wanted (the script re-initialises at round start anyway).

### 1.3 LobbyInventory
`LOBBY_MENU_ITEM_ID='minecraft:compass'`, `LOBBY_MENU_SLOT=8`. `setupLobbyPlayer(player)`: get `inventory` component container; if missing return; `container.clearAll()`; create `new ItemStack('minecraft:compass')` with `nameTag='Game Menu'` (no lore, no lock mode); `container.setItem(8, item)`. LobbyMenuListener (other scope) matches on `typeId===LOBBY_MENU_ITEM_ID`.

### 1.4 PlayerDeathHandler
State: `deathPlayers: Set<Player>` (dedupe), `lastDamageByPlayer: Map<string playerName, {attacker: Player, expireTick}>`. Constants: `LAST_DAMAGE_TTL = 200` ticks (10*20), `PLAYER_KILL_SOUND_ID='random.levelup'`, `PLAYER_DEATH_SOUND_ID='random.hurt'`.
Flow:
1. `afterEvents.entityHurt` (payload: hurtEntity, damageSource{damagingEntity, cause}, damage): ignore unless hurtEntity is a Player AND `MemberManager.includePlayer`; ignore unless `damageSource.damagingEntity` is a Player; ignore self-damage (attacker===victim). Record `lastDamageByPlayer[victim.name] = {attacker, expireTick: currentTick+200}` (overwrites).
2. `afterEvents.entityDie` (payload: deadEntity, damageSource): ignore unless deadEntity is a member Player. `attacker = damageSource.damagingEntity ?? getRecentAttacker(dead)` (damagingEntity may be non-player Entity e.g. projectile owner/grenade entity - kept as Entity in event and filtered later). Then `system.runTimeout(() => emit('playerDied', {deadPlayer, attacker}), 5)` -> emission delayed 5 ticks.
   `getRecentAttacker`: read entry by name, ALWAYS delete entry; return undefined if none, if `currentTick > expireTick`, or if `!attacker.isValid`; else attacker.
   Quirk: lastDamage entry is NOT consumed when damagingEntity exists (it is deleted later in step 3).
3. `gameEvents.subscribe('playerDied')` handler (payload `{deadPlayer: Player, attacker?: Entity}`):
   - return if dead not member; return if `deathPlayers` has dead (dedupe window 20 ticks: add then `runTimeout(delete, 20)`).
   - `attacker = ev.attacker instanceof Player ? ev.attacker : undefined`.
   - delete `lastDamageByPlayer[dead.name]`.
   - set dynamic property `player:is_alive=false` on dead player.
   - variable `"<name>.deaths"` += 1 (via set_variable/variable, default 0).
   - if attacker && attacker !== dead: `showDeathMessage(dead, attacker)`; variable `"<name of attacker>.kills"` += 1.
   - `gameroom().activeMode.onPlayerDeath?.(dead, attacker)` (IGameMode hook; BombPlant: drop C4 if holding `xblockfire:c4`, clearAll inventory, setGameMode Spectator; Deathmatch has its own).
   Quirk: suicide/environment deaths count a death but no kill and no message. The handler fires even if the world is not in Action phase (game phases decide what to do).
4. `showDeathMessage(dead, attacker)`: teamPrefix(team)= Attacker ? `§c[A]` : `§b[D]` (Spectator also shows `§b[D]`). Broadcast chat (HudDriver.chat adds prefix `§l§7> `): `§l` + L('game.player_eliminated', prefix(attackerTeam), attacker.name, prefix(deadTeam), dead.name) = `"%1 %2 淘汰了 %3 %4"`. HudDriver.pushSubtitle(attacker, `§l\uE109§4<deadName>`, 80 ticks) (\uE109 = custom glyph, kill icon in resource pack font), pushSubtitle(dead, `§c` + L('game.killed_you', attackerName) with `§l` prefix -> `§l§c...`, 80 ticks). Sounds: `random.levelup` to attacker `{pitch:1.4, volume:1}`; `random.hurt` to dead `{volume:1, pitch:0.9}`.
Cross-module: emits/consumes `playerDied` on GameEvent bus; reads `gameroom().activeMode`; writes Variable store keys `<name>.kills`, `<name>.deaths` (reset in Idle phases / DeathmatchState, read in Gameover scoreboard text `K:%d D:%d` and Deathmatch state).

### 1.5 AlliesMarker (TO BE DROPPED; replaced by team-see-through silhouette)
For documentation: every 3 ticks (`BombPlantMode.setupModeTasks` and `DeathmatchMode` runInterval 3) `AlliesMarker.updateMark()`: for each viewer (all online players) get team; allies = alive players of same team (note viewer's own team Spectator => spectators see other alive spectators; is_alive filter strict true); for each ally != viewer: target = ally.location + (0,2.3,0); `getMarkerTransform(viewer,target)`: eye = viewer.getHeadLocation; if dist<=2 skip; raycast `getBlockFromRay(eye, dir, {includeLiquidBlocks:false, includePassableBlocks:false, maxDistance: dist})`; if hit, snap marker onto the hit block face (face-plane coordinate), offset by normal*0.1 + toViewer*0.1, size=max(0.01, 0.2*dist(eye,final)/distToTarget); default size 0.2. Particle `xblockfire:allies_mark` spawned for the viewer only with molang `color`(RGBA, green 0,1,0,1) , `width`=`height`=size. Then `activeMode.onAlliesMarkerUpdate?.(viewer, groupPlayers)`: BombPlant only: for Attacker viewers, if `C4Manager.getHandler().stateTag === Dropped && entity`, spawn the same particle (blue 0,0,1,1) over the dropped C4 entity (+2.3 y). **Decision: remove the ally marker; the dropped-C4 blue marker and the `onAlliesMarkerUpdate` hook should be preserved functionally or explicitly reassigned (the C4 marker is a gameplay feature, not an ally marker; flag to the integrator).**

---
## 2. modules/world

### 2.1 MapRegister (singleton)
`availableMaps: Map<number, GameMapType>` filled at construction from `settings/game_maps` (keys 0 and 1, `Number(key)`). `getMap(id)` returns or throws `Error("Cannot get map <id>.")`. Used by: command setting_map (`availableMaps.has`), LobbyMenu (iterates entries), PreRoundStart and DeathmatchSpawn (`getMap(gameroom().gameMapId)` for spawn positions).

### 2.2 WorldSetup
On `playerSpawn` with `initialSpawn`: 
- `player.onScreenDisplay.setHudVisibility(0 /*HudVisibility.Hide*/, [Armor, AirBubbles, StatusEffects, Hunger, ItemText])` (hides those 5 HUD elements; health, hotbar, crosshair etc. stay visible).
- `player.camera.setCamera('minecraft:first_person')`.
- After `system.runTimeout(..., 200)` (10 s): send 3 chat messages to that player: `§e` + L('prestart.suggest_settings'); L('prestart.camera_shake', '§a'); L('prestart.fov_adjust','§c'); then `Sound.playTo('note.bell', player)` (default options, i.e. volume 1 pitch 1). Quirk: the timeout captures the player object; if the player left, access throws (guard with validity check in C++).

---
## 3. settings

### 3.1 config.ts (`Config`)
```
Config.game = { AUTO_START_MIN_PLAYER: 10, LANGUAGE: 'zh_TW', DEBUG: true }
Config.uncommon_items.CONTAINER_LOCATION = {x:155, y:123, z:-2}   // chest in world holding armor items (used by combat/ItemManager)
Config.uncommon_items.ITEM_LIST = { defender_helmet:0, defender_chestplate:1, defender_leggings:2, defender_boots:3,
                                    attacker_helmet:4, attacker_chestplate:5, attacker_leggings:6, attacker_boots:7 }  // slot indices in that container
```
AUTO_START_MIN_PLAYER used in bombplant/deathmatch Idle phases (`playerAmount >= 10` start countdown; countdown cancels when < 10 after having started). `LANGUAGE` and `DEBUG` are not referenced elsewhere in this scope (Language.ts hard-codes zh_TW).

### 3.2 game_maps.ts (verbatim). Type: `GameMapType {id, name, description, positions:{spawns:{Attacker[],Defender[],Spectator[]}, dm_spawns:{Attacker[],Defender[]}}}`, Position {x,y,z} doubles.
Map 0: id 0, name `'Melon Map'`, description `'A Good Map'`.
- spawns.Attacker: (130.5,86,28.5) (130.5,86,26.5) (130.5,86,24.5) (128.5,86,27.5) (128.5,86,25.5)
- spawns.Defender: (178.5,86,-15.5) (178.5,86,-13.5) (178.5,86,-11.5) (180.5,86,-14.5) (180.5,86,-12.5)
- spawns.Spectator: (178.5,86,-15.5)
- dm_spawns.Attacker: (130.5,86,28.5) (128.5,86,27.5) (132.5,86,25.5) (126.5,86,24.5) (134.5,86,27.5)
- dm_spawns.Defender: (178.5,86,-15.5) (180.5,86,-14.5) (176.5,86,-12.5) (182.5,86,-11.5) (174.5,86,-13.5)
Map 1: id 1, name `'CS:GO DUST II'`, description `''`.
- spawns.Attacker: (1.5,81,-5.5) (-0.5,81,-5.5) (-2.5,81,-5.5) (-4.5,81,-5.5) (-6.5,81,-5.5)
- spawns.Defender: (-34.5,75,84.5) (-32.5,75,84.5) (-30.5,75,84.5) (-33.5,75,86.5) (-31.5,75,84.5)
- spawns.Spectator: (1.5,81,-5.5)
- dm_spawns.Attacker: (1.5,81,-5.5) (-0.5,81,-5.5) (-2.5,81,-3.5) (-4.5,81,-7.5) (-6.5,81,-5.5)
- dm_spawns.Defender: (-34.5,75,84.5) (-32.5,75,86.5) (-30.5,75,84.5) (-33.5,75,88.5) (-31.5,75,82.5)
Order of lists matters (spawn index assigned per player index by phases). Default room is `GameModeEnum.BombPlant`, map 0 (created lazily by `gameroom()`).

### 3.3 lang/zh_TW (verbatim; `%N` placeholders replaced by Nth arg)
```
system.name = XBlockFire
c4.dropped = C4 已掉落
c4.pickup.broadcast = 玩家 %1 撿起了 C4。
c4.planted.title = <<C4已被安裝>>
c4.defuse.no_range = 範圍內沒有 C4 可以拆除
c4.planting.not_attacker = 只有進攻方能夠安裝C4
c4.planting.outside_range = 此處無法安裝C4
game.assigned.attacker = 你已被分配到 §c進攻方 (Attacker)
game.assigned.defender = 你已被分配到 §b防守方 (Defender)
game.wait_players = 玩家人數不足，正在等待更多玩家...
game.switch_side.title = >> 攻守互換 <<
game.player_eliminated = %1 %2 淘汰了 %3 %4
game.killed_you = %1 擊殺了你
round.end.win = [ 回合勝利 ]
round.end.loss = [ 回合失敗 ]
game.over.attacker_win = <進攻方獲勝>
game.over.defender_win = <防守方獲勝>
hud.waiting = 等待更多玩家加入遊戲
hud.start_in = 遊戲將在 %1 秒後開始。
hud.buying.subtitle = <手持羽毛右鍵來打開商店>
hud.sidebar.map = 地圖: %1
hud.sidebar.mode = 模式: %1
hud.sidebar.players = 房間人數: %1
member.join = %1 加入了房間。
member.leave = %1 離開了房間。
command.join_team = %1 加入了 [%2]
prestart.suggest_settings = * 建議設定
prestart.camera_shake = * 設定->視訊->相機晃動%1(開啟)
prestart.fov_adjust = * 設定->視訊->視野可透過遊戲控制調整%1(關閉)
shop.title = 商店
shop.body = array joined with '\n':
   "---"
   "§e本回合裝備點數上限 §7- %1"
   "§c剩餘裝備點數 §7- %2"
   "---"
   "§f主武器 §7- %3"
   "§f副武器 §7- %4"
   "§f投擲物 §7- %5"
   "§f護甲 §7- %6"
   "---"
shop.remaining_points = 剩餘 %1P
shop.primary.clear = 清空
shop.throwable.clear = 清空 (%1/%2)
shop.error.prefix = %1
shop.error.no_points = 裝備點數不足
shop.error.item_limit_reached = 已達到該裝備上限
shop.error.throwable_total_limit_reached = 已達到投擲物總上限
shop.error.product_not_found = 找不到該商品
shop.error.not_buying = 只能在購買階段開啟商店
shop.loadout.reset = 上一回合配置超出本回合點數上限，已重置部分裝備。
deathmatch.sudden_death = 驟死賽開始，下一個有效擊殺決定勝負
deathmatch.respawn_in = > 重生倒數 %1 秒 <
```
(Source has a `// Game Over Messages` comment only.)

---
## 4. utils

### 4.1 Language.translate(key, ...args)
`value = dict[key]`; if falsy return the key itself; if array join with `'\n'`; for each arg index i (0-based) replace ALL occurrences of regex `%<i+1>` with `arg.toString()` sequentially (quirk: sequential global replace means an arg containing `%2` would be re-substituted by the next iteration; and `%1` replacement happens before `%10`... only up to %6 used, so safe). Missing placeholders stay literal. Implement with plain sequential string replace.

### 4.2 FormatCode (const enum, section-sign codes)
Black §0, DarkBlue §1, DarkGreen §2, DarkAqua §3, DarkRed §4, DarkPurple §5, Gold §6, Gray §7, DarkGray §8, Blue §9, Green §a, Aqua §b, Red §c, LightPurple §d, Yellow §e, White §f, MinecoinGold §g, MaterialQuartz §h, MaterialIron §i, MaterialNetherite §j, MaterialRedstone §m, MaterialCopper §n, MaterialGold §p, MaterialEmerald §q, MaterialDiamond §s, MaterialLapis §t, MaterialAmethyst §u, Obfuscated §k, Bold §l, **Underline §m (same code as MaterialRedstone - source bug/duplicate; MaterialRedstone and Underline are both `§m`)**, Italic §o, Reset §r.

### 4.3 ItemStackFactory.new({typeId, amount?=1, nametag?, lore?, keepOnDeath?=false, lockMode?=ItemLockMode.none, canDestroy?, canPlaceOn?})
Creates ItemStack(typeId, amount); sets nameTag (undefined => cleared), setLore(lore) (undefined clears), keepOnDeath default false, lockMode default none (values: none/inventory/slot), setCanDestroy / setCanPlaceOn (undefined clears). Used widely for hotbar items (feather shop item slot 8 lockMode slot, `xblockfire:defuser` slot 3 lockMode slot, DM loadout).

### 4.4 Property.ts (typed wrappers)
- Entity/ItemStack dynamic properties: `'item:uuid': string`, `'player:is_alive': boolean` (get/set via get/setDynamicProperty).
- Entity NATIVE properties (declared in BP entity json `properties`; accessed through entity.getProperty/setProperty): `'player:is_moving': boolean`, `'player:state.reload': GunReloadStateEnum`, `'player:can_use_item': boolean`, `'grenade:throwing_type': number`, `'grenade:type': GrenadeTypeEnum`. In C++ these must be set via the entity property API (resource pack animation/render controllers read them) - names must match the player/grenade entity JSON.
- World dynamic property and scoreboard property helpers exist with EMPTY key lists (unused): scoreboard helper auto-creates objective by name, returns 0 on error, sets with `Number(value)`.

### 4.5 Variable store (utils/Variable.ts)
Global in-memory `Map<string, any>`: `variable(k)`, `set_variable(k,v)`, `clear_variable(k)`, `reset_variables()` (clear all). Known keys: `round_winner` (TeamEnum), `winner` (TeamEnum), `attacker_score`, `defender_score` (numbers), `<playerName>.kills`, `<playerName>.deaths` (numbers; read may be undefined -> "undefined" printed in Gameover K:/D: if never set; Idle phases zero them for current players), deathmatch keys in DeathmatchState (ATTACKER_SCORE, DEFENDER_SCORE, WINNER (default Spectator), SUDDEN_DEATH bool). Implement as a typed map (variant<int,string,bool>). Quirk: `reset_variables()` is called in Idle phases/DeathmatchState init and wipes everything including kills/deaths, then names are re-zeroed for players present at that time (players joining later have undefined K/D until their first death/kill).

### 4.6 others/Common.randomUUID
Non-crypto v4-style UUID `xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx` seeded by time + Math.random; used for `Actor.uuid`. Any v4 generator is OK.

### 4.7 others/Entity.getPlayerHandItem(player)
`player.getComponent('equippable').getEquipmentSlot(Mainhand).getItem()` (may be undefined if empty hand; callers handle).

### 4.8 others/Format.progressBar(duration, currentTime, barLength=20, filledTag='|', emptyTag='|')
If `duration<=0 || currentTime<0 || currentTime>duration` return the literal `'Invalid progress bar parameters.'`. Else `filled = round(currentTime/duration*barLength)` (JS Math.round: half rounds up), `empty = barLength - filled`; return `§a` + filledTag*filled + `§7` + emptyTag*empty. Callers use barLength 30 mostly (reload, plant, defuse, invincibility with "無敵時間\n" prefix). Quirk: callers pass `currentTime--` so can occasionally pass out-of-range values producing the "Invalid" string.

### 4.9 others/Performance (SystemPerformance singleton `Performance`)
Every tick (runInterval 1): `tickTime = now_ms - lastTickTime`; keep rolling window of last 20 samples; `mspt = avg`; `tps = min(20, 1000/avg)`. Initial tps 20, mspt 0. Used by DebugInfo HUD component (other scope). In C++ replace with native TPS/MSPT measurement.

---
## 5. event bus
`gameEvents` (EventEmitter): `subscribe(name, listener)` (returns listener), `unsubscribe(name, listener)`, `emit(name, data)` synchronously invoking listeners in subscription order. Events (GameEvent type):
- `playerDied {deadPlayer: Player, attacker?: Entity}` - emitted only by PlayerDeathHandler (5 ticks after entityDie).
- `gunFired {shooter: Player, fireMode: FireModeEnum, fireRate: number}` - emitted by combat (other scope).
No exception isolation: a throwing listener aborts later listeners.

---
## 6. command (CommandRegistry + handlers/Rooms)
Registration timing: `system.beforeEvents.startup`: `RoomCommand.register()` then `registerAll(ev.customCommandRegistry)` which registers all enums first (`registerEnum(name, values)`) then commands (`registerCommand(info, callback)`). In LeviLamina: register via command registrar at plugin enable.
Enums: `xblockfire:enum.gamemode` = [`BombPlant`,`Deathmatch`]; `xblockfire:enum.team` = [`Attacker`,`Defender`,`Spectator`].
Commands (namespace `xblockfire:`; callbacks return `{message, status}` shown to caller; status 0 success, 1 failure; `select_team` and `admin_select_team` return undefined = no feedback):
1. `xblockfire:setting.gamemode` (desc `設定遊戲模式`, perm GameDirectors, mandatory: Enum `xblockfire:enum.gamemode`). If arg not in GameModeEnum -> `{§7>> §c未知的遊戲模式, 1}`. Else `GameRoomFactory.createRoom(mode, gameroom().gameMapId)` (closes old room: clears old mode tasks; new room's `setupModeTasks`), broadcast `HudDriver.chat("§e遊戲模式 - §a<mode>")`, return `{§7>> §e設定遊戲模式為 §a<mode>, 0}`. Note: does not reset phase explicitly.
2. `xblockfire:setting.gamemap` (desc `設定遊戲地圖`, GameDirectors, mandatory Integer `int.map_id`). Unknown id -> `{§7>> §c未知的地圖編號, 1}`. Else `createRoom(gameroom().gameMode, mapId)`; broadcast chat `"$§e遊戲地圖 - §a<map.name>"` (BUG: stray literal `$` at the start - preserve or fix consciously); return `{§7>> §e設定遊戲地圖為 §a<name>, 0}`.
3. `xblockfire:select_team` (desc `選擇隊伍`, perm Any, mandatory Enum team). Source entity must be a Player else `{§7>> §c請用玩家身分執行指令, 1}`. Invalid team -> `{§7>> §c未知的隊伍名稱, 1}`. Sets team; chat `§e` + L('command.join_team', name, team) (e.g. `§eX 加入了 [Attacker]`) broadcast to all via HudDriver.chat. No return (undefined). Works any time (also mid-round).
4. `xblockfire:admin.select_team` (desc `[管理員] 選擇隊伍`, GameDirectors, mandatory PlayerSelector `selector.player`, Enum team). For each selected player: setPlayerTeam + same chat broadcast per player. Invalid team check -> same error.
5. `xblockfire:forcestart` (desc `強制開始遊戲`, GameDirectors, no params): `PhaseManager.updatePhase(gameroom().activeMode.createForceStartPhase())`; chat `§d遊戲已強制開始`; return `{§7>> §d強制開始, 0}`.
Note `GameRoomFactory.createRoom` and `gameroom()` (lazy default BombPlant/map 0) are in modules/core/GameRoom.ts: `GameRoom{gameMode, gameMapId, activeMode (GameModeRegistry.getMode), modeTaskIds}`; `close()` clears the mode's scheduled tasks once.

---
## 7. HudDriver / Sound semantics used by this scope (defined in ui; summary for dependants)
- `HudDriver.chat(msg|msg[], target?)`: for each target (default all players) `sendMessage("§l§7> " + joined('\n') text)`.
- `HudDriver.pushSubtitle(target, text, durationTicks, category='default')`: per player queue; default category dedups identical text (extends expiry to max), other categories replace same-category entry. Every tick the driver joins active messages with `"\n§r"`, and when title/subtitle text changed calls `setTitle(title||' ', {subtitle: sub||' ', fadeInDuration:0, fadeOutDuration:0, stayDuration:20000000})`; actionbar via `setActionBar`. Expired messages removed lazily. Cleans up on playerLeave.
- `Sound.playTo(id, target?, options)`: target undefined => all players; calls `player.playSound(id, options ?? {})` (PlayerSoundOptions: volume, pitch, location).

## 8. Tricky behaviors to preserve / decide
- Team and alive state default semantics (Spectator default; strict `===` on alive filter, undefined != false).
- Death flow ordering: entityDie -> +5 ticks -> playerDied -> 20-tick dedupe; kills credited via damagingEntity-or-last-hit(10s) but only if it is a Player.
- 10-second delayed settings hint; HUD hide list; first_person camera forced.
- `\uE109` kill glyph in subtitle; `§l` bold on both death subtitles; spectator shown as `[D]`.
- `$` typo in map change chat; Underline/MaterialRedstone both `§m`.
- On leave, leave message is sent one tick later and the leaver is excluded from audience.
- Missing `test.ts`.
