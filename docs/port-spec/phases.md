# Port Spec: core/gamephase (PhaseManager, phases)

Source: `scripts_addon/scripts/modules/core/gamephase/**`. All times are ticks (20/s). Phase `on_running` is invoked once per game tick (`system.runInterval(fn)` with default interval 1).

## 1. IPhaseHandler (IPhaseHandler.d.ts)
```
phaseId: string        // readonly
currentTick: number    // readonly getter (remaining ticks; -1 when not timed)
hud?: any              // view object with update()
on_entry(); on_running(); on_exit();
```
Phase id strings: bombplant.idle, bombplant.preroundstart, bombplant.buying, bombplant.action, bombplant.roundend, bombplant.gameover, bombplant.c4planted; deathmatch.idle, deathmatch.pre_start, deathmatch.action, deathmatch.gameover; blank. External code compares `phaseId` (C4 Planting/Planted, UiState, ActionView, DeathmatchMode), and casts `getPhase()` to DeathmatchActionPhase to call `queueRespawn`.

## 2. PhaseManager (singleton)
State: `phaseHandler` (initially `BlankPhase`, `on_entry()` called in ctor), `taskId` (interval handle), `isTransitioning=false`.
- Ctor: create BlankPhase, call on_entry, start `runInterval` each tick: `if (isTransitioning) return; phaseHandler.on_running()`.
- `updatePhase(newPhase)`: if already transitioning -> IGNORE (drop request, no queue). Else set isTransitioning=true, then `system.run` (next tick): `old.on_exit()`; cancel interval; `HudDriver.clearSidebar()` (clear sidebar so game lines don't leak); then wait 5 ticks (`system.waitTicks(5)`); then `phaseHandler = newPhase; newPhase.on_entry(); start new interval; isTransitioning=false`.
  So: on_running stops immediately when requested; on_exit runs next tick; 5-tick gap with no phase running (old handler still returned by getPhase() until swap); then on_entry and running resumes. Total ~6 ticks dead time.
- `getPhase()`, `isPhaseTransitioning` getter.
- Note: the new phase object is constructed by the caller BEFORE updatePhase (its ctor side effects, e.g. `hud = new View()`, run immediately, even if the request is dropped).
- Callers: BlankPhase, all phases, command Rooms.ts (`updatePhase(activeMode.createForceStartPhase())`), c4state Planted.ts (Action -> `new C4PlantedPhase()` if current phaseId == bombplant.action; on defuse while phaseId == bombplant.c4planted -> `new RoundEndPhase()`).

## 3. BlankPhase (phaseId 'blank', currentTick -1, no hud)
on_running: if `gameroom()` is falsy return; else `PhaseManager.updatePhase(gameroom().activeMode.createIdlePhase())`. (Called every tick until transition; further calls ignored via isTransitioning guard.) on_entry/on_exit empty.

## 4. Shared helpers/dependencies (owned by other specs)
- `MemberManager.getPlayers(opts{team?, is_alive?})`: = `world.getAllPlayers()` filtered by team (map in MemberManager; unknown players default Spectator) and by dynamic property `player:is_alive` (strict `=== opts.is_alive`; unset property (undefined) matches neither true nor false). `getPlayerTeam`, `setPlayerTeam`, `includePlayer(player)` (in team map).
- `Sound.playTo(soundId, players?, {pitch?, volume?})`: players omitted (deathmatch sudden death) = everyone. Default pitch/volume when options omitted = whatever Sound defaults (treat as 1/1).
- `Config.game.AUTO_START_MIN_PLAYER = 10`.
- Dynamic property `player:is_alive` (boolean, on player); native property `player:can_use_item` (entity property via `set_entity_native_property`, boolean; lets client/bp block item use); `Variable` store: `variable(key)`, `set_variable(key,val)`, `reset_variables()` (global string-keyed game variables).
- Tags: `attacker`, `defender`.
- HotbarManager: `sendHotbar(player, hotbar)`, `getPlayerHotbar(player)`, `resetItems(hotbar)`, `HotbarTemplate.initSpawn()`; hotbar.items is an array of slots (0-8), `items[3]` = special slot (C4 / defuser), `items[8]` = shop feather.
- ItemStackFactory.new({typeId, lockMode: ItemLockMode.slot}) creates slot-locked item.
- UiStateManager.setRoundEndMessage(winnerTeam, isGameOver), setNotifyMessage(text, ticks).
- Views: WaitingView (idle), ActionView (bombplant), DeathmatchActionView; each has `update()` and reads `PhaseManager.getPhase().currentTick`.

## 5. Config constants
BombPlantConfig: IDLE_TIME 400 (20*20), BUYING_TIME 400, ACTION_TIME 2400 (120*20), C4_PLANTED_TIME 1000 (50*20), ROUND_END_TIME 200, GAMEOVER_TIME 200, WINNING_SCORE 7.
DeathmatchConfig: ACTION_TIME 12000 (10*60*20), WINNING_SCORE 50, RESPAWN_DELAY 100 (5*20), THROWABLE_RESTOCK_INTERVAL 600 (30*20), GAMEOVER_TIME 200, SHOP_ITEM_ID minecraft:feather, MELEE_ITEM_ID minecraft:netherite_sword, SHOP_POINT_LIMIT 99999, ARMOR_TIER 'light'.
Deathmatch Idle COUNTDOWN_TIME = 400 (local const), PreStart = 200 (local, 10*20).

## 6. BombPlant phases
Flow: Idle -> Buying -> Action -> (C4Planted ->) RoundEnd -> PreRoundStart -> Buying ... -> Gameover -> Idle. (Idle goes straight to Buying, NOT PreRoundStart, on first round; the teleport/reset step of PreRoundStart is therefore skipped for round 1 - Idle.on_exit does the init instead. Preserve.)

### 6.1 Idle (bombplant.idle, hud WaitingView)
State: `_currentTick = IDLE_TIME` (400). on_entry resets to 400.
on_running each tick:
1. members = MemberManager.getPlayers() (all online); n = count; `wasIdle = (currentTick == 400)`.
2. if n >= 10: if wasIdle play `random.toast` to members (pitch 1.2, vol 1); `_currentTick--`.
3. if currentTick != 400 && n < 10: reset to 400, play `block.false_permissions` to members (pitch 0.8, vol 1).
4. hud.update(); if currentTick <= 0 -> updatePhase(new BuyingPhase()).
on_exit (runs on transition tick, once): `randomTeam()`, `initializePlayers()`, `initializeVariable()`.
- randomTeam: shuffle players with `sort(()=>0.5-Math.random())` (any uniform shuffle OK); iterate: if attackerCount <= defenderCount -> Attacker, attackerCount++, message `FC.Gold + L('game.assigned.attacker')`; else Defender, defenderCount++, `FC.Gold + L('game.assigned.defender')`. (First player attacker; odd count gives attackers +1.)
- initializePlayers: for all players: `LoadoutManager.initializePlayer(p)`; `HotbarManager.sendHotbar(p, HotbarTemplate.initSpawn())`. Then for each Defender: get hotbar, `items[3] = xblockfire:defuser (lockMode slot)`, sendHotbar.
- initializeVariable: `reset_variables()`; set `attacker_score`=0, `defender_score`=0; for each player set `${name}.kills`=0, `${name}.deaths`=0.
Quirk: players joining mid-game after this have no kills/deaths variables (undefined shows in scoreboard text).

### 6.2 PreRoundStart (bombplant.preroundstart, no hud, currentTick -1)
on_entry (in this order): `resetC4State()` = `C4Manager.updateState(new C4IdleState())`; `teleportPlayers()`; `resetPlayerInventory()`; `initializePlayers()`.
on_running: immediately `updatePhase(new BuyingPhase())`. on_exit empty.
- teleportPlayers: map = `MapRegister.getMap(gameroom().gameMapId)`; per-team counters {Attacker:0, Defender:0, Spectator:0}; for each player (getPlayers order): spawns = `map.positions.spawns[team]`; `idx = counter[team]++ % spawns.length`; `player.teleport(spawns[idx])` (position only; no rotation/dimension args). (Crashes if a team's spawn list is empty - spectator included.)
- resetPlayerInventory:
  - each player: `runCommand('clear @s xblockfire:c4')`. If `player:is_alive` falsy -> sendHotbar(initSpawn template); else hotbar = getPlayerHotbar; `HotbarManager.resetItems(hotbar)`; sendHotbar.
  - each Defender: items[3] = defuser (slot lock); sendHotbar.
  - attackers = team Attacker list; if non-empty pick random one: items[3] = `new ItemStack('xblockfire:c4')` (NOT slot-locked); sendHotbar.
  - Armor via `equippable` component: Attackers get `UnCommonItems.getItem('attacker_helmet'|'attacker_chestplate'|'attacker_leggings'|'attacker_boots')` into Head/Chest/Legs/Feet; Defenders same with `defender_*` ids. Spectators none.
- initializePlayers: per player: if team == Spectator -> `setGameMode(Spectator)`; continue. Else: `inputPermissions.setPermissionCategory(LateralMovement, false)` (freeze); dynamic prop `player:is_alive`=true; native prop `player:can_use_item`=false; `setGameMode(Adventure)`; `addEffect('regeneration', 400, {amplifier:255})` (particles default shown); `addEffect('hunger', 100, {amplifier:255, showParticles:false})`; `system.runTimeout(()=>addEffect('saturation',1,{amplifier:5,showParticles:false}), 120)` (no validity check of player in callback - port should check); tags: remove `attacker`,`defender`, add the one matching team; `pointLimit = EquipmentPointManager.getPointLimit(variable('attacker_score'), variable('defender_score'))`; `reset = EconomyManager.sanitizeForCurrentRound(player, pointLimit)`; if reset -> `sendMessage(L('shop.loadout.reset'))`.

### 6.3 Buying (bombplant.buying, hud ActionView)
Consts: START `mob.villager.idle`, ACTION_START `mob.blaze.shoot`, COUNTDOWN tick `random.click`.
State `_currentTick=BUYING_TIME` (400); NOT reset in on_entry (constructed fresh each time).
on_entry: if currentTick == 400 (always true): play `mob.villager.idle` to all players (vol 1, default pitch); `sendShopItem()`: for each player hotbar.items[8] = `minecraft:feather` (slot lock); sendHotbar.
on_running: `playBuyingCountdown(currentTick)` (BEFORE decrement): if tick <= 100 && tick > 0 && tick % 20 == 0 play `random.click` to all (pitch 1.5, vol 1); then `_currentTick--`; hud.update(); if currentTick <= 0 -> updatePhase(new ActionPhase()).
on_exit: play `mob.blaze.shoot` to all (pitch 1.2, vol 1); `restorePlayerDefaults()`: per player: LateralMovement permission true; native `player:can_use_item`=true; hotbar.items[8]=undefined (remove feather) + sendHotbar; `uiManager.closeAllForms(player)` (server-ui).
Note: freeze via LateralMovement=false only for team players set in PreRoundStart; for round 1 (from Idle) players are NOT frozen/teleported/alive-flagged/tagged/armored by PreRoundStart - round-1 setup comes from LoadoutManager.initializePlayer and whatever else; verify in the other specs (tags/is_alive/teleport for round 1 are NOT done in bombplant Idle path - preserve or flag as likely upstream bug; the TS gets away with it only if something else sets them).

### 6.4 Action (bombplant.action, hud ActionView)
State `_currentTick=ACTION_TIME` (2400). on_entry resets it. No side effects.
on_running: `_currentTick--`; `voiceBroadcast`: if currentTick == 600 (30*20) play `xblockfire.30_sec_left` to all players (no options); hud.update(); transitions().
transitions: return if `PhaseManager.isPhaseTransitioning`. Compute lists attackers, defenders (by team), attackersAlive, defendersAlive (team + is_alive===true). `endReason` evaluated with LATER ASSIGNMENTS OVERRIDING EARLIER (priority low->high, last wins): 
  1. attackersAlive==0 -> Attacker-Eliminated
  2. defendersAlive==0 -> Defender-Eliminated
  3. attackers.length==0 -> Attacker-Disconnect
  4. defenders.length==0 -> Defender-Disconnect
  5. currentTick <= 0 -> Time-up (highest priority)
Table (winner, isGameOver, next):
  - Time-up: Defender, false, RoundEndPhase
  - Attacker-Eliminated: Defender, false, RoundEnd
  - Attacker-Disconnect: Defender, true, GameOverPhase
  - Defender-Eliminated: Attacker, false, RoundEnd
  - Defender-Disconnect: Attacker, true, GameOver
On reason: `UiStateManager.setRoundEndMessage(winner, isGameOver)`; `set_variable('round_winner', winner)`; if isGameOver `set_variable('winner', winner)`; `updatePhase(next)`.
Quirks: if both sides eliminated simultaneously Defender-Eliminated wins (attacker win). Plant of C4 switches phase via C4 state (Section 2), not here. If the C4 is planted while Action, Action phase ends via updatePhase (guard is isTransitioning). `on_exit` empty.

### 6.5 C4Planted (bombplant.c4planted, hud ActionView)
ctor sets `_currentTick = C4_PLANTED_TIME` (1000); on_entry does NOT reset it. on_entry: `UiStateManager.setNotifyMessage(FC.Bold + FC.Red + L('c4.planted.title'), 120)` (6*20).
on_running: `_currentTick--`; hud.update(); checkGameover().
checkGameover: return if transitioning. defenders (team), defendersAlive. Priority (last wins): defendersAlive==0 -> Defender-Eliminated; defenders.length==0 -> Defender-Disconnect; currentTick<=0 -> Time-up.
Table: Time-up: Attacker,false,RoundEnd; Defender-Eliminated: Attacker,false,RoundEnd; Defender-Disconnect: Attacker,true,GameOver. Same side effects as Action (setRoundEndMessage, round_winner, winner if gameover).
Attackers-all-dead is intentionally NOT a reason (bomb still counts). Defuse path is handled externally (c4state Planted.ts: sets round winner Defender itself and `updatePhase(new RoundEndPhase())` when phase is c4planted). Time-up = bomb explodes (explosion done by c4state, which also reads `PhaseManager.getPhase().currentTick`).

### 6.6 RoundEnd (bombplant.roundend, hud ActionView)
Consts: ROUND_END `mob.wolf.whine`, SWITCH_SIDE `beacon.activate`, WIN `random.levelup`, LOSE `respawn_anchor.deplete`.
State `_currentTick = ROUND_END_TIME` (200).
on_entry: reset tick; `processWinner()`: read `round_winner` variable; Attacker -> `attacker_score = (attacker_score||0)+1`; Defender -> same for defender_score. `playRoundResultSounds()`: if round_winner not Attacker/Defender return; winners get `random.levelup` (pitch 1.2, vol 1), losers `respawn_anchor.deplete` (pitch 0.8, vol 1) (via getPlayers({team})). Then play `mob.wolf.whine` to all players (pitch 0.8, vol 1).
on_running: `_currentTick--`; hud.update(); transitions():
  - read scores; winner=null; if attackerScore >= 7 winner=Attacker; if defenderScore >= 7 winner=Defender (defender overrides). If winner: `set_variable('winner', winner)`; updatePhase(new GameOverPhase()); return (immediately, doesn't wait for timer).
  - else if currentTick <= 0: if `attackerScore + defenderScore == WINNING_SCORE - 1` (== 6 rounds played) -> `switchSide()`. Then updatePhase(new PreRoundStartPhase()).
  - Quirk: transitions called every tick while transitioning is not guarded; but PhaseManager ignores repeated updatePhase, though the phase's on_running isn't called while transitioning, so fine. Note RoundEnd entered by defuse can also set scores via `processWinner` (relies on `round_winner` set by c4state beforehand).
switchSide: for each player: swap team (Attacker<->Defender; Spectator becomes Attacker as the `else` branch!); set dynamic `player:is_alive`=false (comment "clear players inventory": forces PreRoundStart to use initSpawn hotbar template, resetting loadouts/economy). Swap `attacker_score` and `defender_score` variable values. Play `beacon.activate` to all (pitch 0.8, vol 1). `UiStateManager.setNotifyMessage(Bold+Gold + '<<' + L('game.switch_side.title') + '>>', 400)` (20*20 ticks).
Note: the tag swap happens in PreRoundStart initializePlayers. In winner-check, with scores swapped mid-match first-to-7 total ends match (WINNING_SCORE 7 so first to 7, side switch after 6 rounds).

### 6.7 GameOver (bombplant.gameover, hud ActionView)
State `_currentTick = GAMEOVER_TIME` (200). on_entry: reset; `winner = variable('winner')`; if Attacker/Defender -> `UiStateManager.setRoundEndMessage(winner, true)`; play `mob.wolf.whine` to `world.getAllPlayers()` (pitch 0.8, vol 1).
on_running: tick--, hud.update, if currentTick <= 0 -> updatePhase(new IdlePhase()).
on_exit: `C4Manager.updateState(new C4IdleState())`; for each `world.getAllPlayers()`: `setGameMode(Adventure)`, `teleport(world.getDefaultSpawnLocation())`, `setupLobbyPlayer(player)` (LobbyInventory module); `showScoreboard()`: for each player in getPlayers() append `"{name} | K:{variable(name.kills)} D:{variable(name.deaths)}\n"`, send via `HudDriver.chat(stat)` (chat to all, default recipients; text includes trailing newline).
Quirk: tags/effects/freeze not cleared in on_exit here; Idle.on_exit's randomTeam reassigns teams next game. Players' `player:is_alive` stays as is.

## 7. Deathmatch phases
Flow: Idle -> PreStart -> Action -> Gameover -> Idle. (Mode createIdlePhase/createForceStartPhase live in the mode spec.)

### 7.1 Idle (deathmatch.idle, hud WaitingView)
Identical countdown logic to bombplant Idle with COUNTDOWN_TIME = 400, min players 10 (same sounds toast/false_permissions, pitch 1.2/0.8 vol 1). hud.update(); `if currentTick <= 0 -> updatePhase(new DeathmatchPreStartPhase())` (checked each tick, no transitioning guard).
on_exit: randomTeam (same algorithm, messages WITHOUT the FC.Gold prefix: `L('game.assigned.attacker'|'defender')`); initializePlayers: only `LoadoutManager.initializePlayer(p)` for each (no hotbar template); initializeVariables: `DeathmatchState.reset(MemberManager.getPlayers())` (scores/kills/deaths/winner/suddenDeath reset - see gamemodes spec).

### 7.2 PreStart (deathmatch.pre_start, hud DeathmatchActionView)
State `_currentTick = 200`. on_entry: for each player: team = getPlayerTeam; Spectator -> `setGameMode(Spectator)`, continue. Else: `teleport(DeathmatchSpawn.randomSpawn(team))`; `setGameMode(Adventure)`; LateralMovement=false; dynamic `player:is_alive`=true; native `player:can_use_item`=false; `gameroom().activeMode.applyLoadout?.(player)`; `getComponent('health')?.resetToDefaultValue()`; `addEffect('regeneration', 100, {amplifier:255, showParticles:false})`; `InvincibilitySystem.setInvincible(player, 100)` (100 ticks). After loop: if currentTick == 200 (always) play `mob.villager.idle` to all (vol 1).
on_running: playCountdown(tick) (same rule: tick<=100 && >0 && %20==0 -> `random.click`, pitch 1.5, vol 1, to all); tick--; hud.update(); if currentTick<=0 -> updatePhase(new DeathmatchActionPhase()).
on_exit: play `mob.blaze.shoot` to all (pitch 1.2, vol 1).
Note: unlike bombplant Buying, no shop opening here; shop feather comes from applyLoadout (see loadout spec); movement unfreeze happens in Action.on_entry.

### 7.3 Action (deathmatch.action, hud DeathmatchActionView) - most stateful
State: `_currentTick = DeathmatchConfig.ACTION_TIME` (12000); `respawnTasks: Map<playerName, {countdownTaskId, respawnTaskId}>`; `clearShopItemTasks: Map<name, taskId>`; `throwableRestockTaskId`; `playerLeaveListener`.
on_entry:
- reset tick to 12000.
- subscribe `world.afterEvents.playerLeave` -> `cancelRespawn(ev.playerName)`.
- `throwableRestockTaskId = system.runInterval(cb, 600)`: for each player in getPlayers(): skip if !isValid or `player:is_alive` falsy; `DeathmatchLoadout.restockThrowables(player)`.
- for each player with `player:is_alive` truthy: LateralMovement=true; `player:can_use_item`=true; schedule `runTimeout(200)` storing in clearShopItemTasks[player.name]: delete map entry; find player by name in `world.getPlayers()`; if found & valid -> `DeathmatchLoadout.clearShopItem(p)` (removes shop feather after 10 s).
on_running: `if (!DeathmatchState.isSuddenDeath()) _currentTick--`; hud.update(); transitions().
on_exit: unsubscribe leave listener; for all respawnTasks clear countdown interval and respawn timeout, clear map; clear all clearShopItemTasks timeouts; clear restock interval. (Timers are therefore tied to the phase.)
queueRespawn(player) (called by DeathmatchMode.onPlayerDeath when phase is Action): if already has task for name return. startTick = system.currentTick. Immediately `showRespawnCountdown(player, 100)`. countdown interval every 20 ticks: look up player by name in world.getPlayers(); if missing/invalid return; remaining = 100 - (currentTick - startTick); if <= 0 return; showRespawnCountdown(p, remaining). Respawn timeout at 100 ticks: get task, clear its countdown interval, delete map entry, call `respawn(name)`. Store both ids.
cancelRespawn(name): if task exists clear countdown+respawn timers and delete.
showRespawnCountdown(player, ticks): seconds = `max(1, ceil(ticks/20))`; `HudDriver.pushActionbar(player, L('deathmatch.respawn_in', seconds), 20, 'deathmatch_respawn')` (args: player, text, duration ticks 20, channel key).
respawn(name): abort silently unless ALL: player found by name & valid; `gameroom().gameMode == GameModeEnum.Deathmatch`; `PhaseManager.getPhase() === this`; `MemberManager.includePlayer(player)`; `player:is_alive` falsy; team is Attacker or Defender. Then: `teleport(DeathmatchSpawn.randomSpawn(team))`; `setGameMode(Adventure)`; LateralMovement=true; is_alive=true; can_use_item=true; `addEffect('regeneration', 40, {amplifier:255, showParticles:false})`; `addEffect('saturation', 20, {amplifier:5, showParticles:false})`; `InvincibilitySystem.setInvincible(player, 100)`; health `resetToDefaultValue()`; `activeMode.applyLoadout?.(player)`; schedule clearShopItem after 200 ticks (stored in clearShopItemTasks[name]; note an earlier pending task for same name is overwritten without clearing - leak, harmless).
transitions (each tick, in order):
1. attackerCount = players on Attacker team (online, regardless of alive); defenderCount likewise. `attackerCount==0 -> finish(Defender)`; `defenderCount==0 -> finish(Attacker)`.
2. scores = `DeathmatchState.getScores()` ({attacker, defender}); `attacker >= 50 -> finish(Attacker)`; `defender >= 50 -> finish(Defender)`.
3. if currentTick > 0 return. Else if attacker>defender finish(Attacker); defender>attacker finish(Defender).
4. Tie at time-up: if !isSuddenDeath: `DeathmatchState.startSuddenDeath()`; `Sound.playTo('mob.wither.spawn')` (everyone, no opts); `HudDriver.chat(FC.Red + L('deathmatch.sudden_death'))`. While sudden death the tick is frozen at 0 and the first score lead (checked each tick in step 3) ends the game.
finish(winner): `DeathmatchState.setWinner(winner)`; `updatePhase(new DeathmatchGameOverPhase())`. (No transitioning guard: finish may be called every tick until the swap; updatePhase ignores repeats but note setWinner may be called repeatedly - harmless.)
Gotcha: transitions has no `isPhaseTransitioning` guard but on_running isn't called during transitions anyway.

### 7.4 GameOver (deathmatch.gameover, hud DeathmatchActionView)
State `_currentTick = GAMEOVER_TIME` (200). on_entry: reset; `winner = DeathmatchState.getWinner()`; play `mob.wolf.whine` to all (pitch 0.8, vol 1); if winner !== undefined `UiStateManager.setRoundEndMessage(winner, true)`; winners' team gets `random.levelup` (pitch 1.2, vol 1), losers `respawn_anchor.deplete` (pitch 0.8, vol 1); if no winner nothing more. `showScoreboard()`: for each player `"{name} | K:{DeathmatchState.getKills(name)} D:{getDeaths(name)}\n"` concatenated, `HudDriver.chat(stat)`.
on_running: tick--; hud.update(); if currentTick <= 0 -> updatePhase(new DeathmatchIdlePhase()).
on_exit: for each player in getPlayers(): `setGameMode(Adventure)`; `teleport(world.getDefaultSpawnLocation())`; `setupLobbyPlayer(player)`; `player:is_alive`=false; `player:can_use_item`=false. (LateralMovement not touched here; Action.on_entry already set true for alive players.)

## 8. Events / APIs used (summary)
- `system.runInterval(fn[, interval])`, `runTimeout(fn, ticks)`, `run(fn)`, `waitTicks(n)`, `clearRun(id)`, `system.currentTick`.
- `world.afterEvents.playerLeave` (payload `{playerId, playerName}`) subscribe/unsubscribe (Deathmatch Action only). `world.getAllPlayers()`, `world.getPlayers()`, `world.getDefaultSpawnLocation()`.
- Player: `teleport(Vector3)`, `setGameMode(Adventure|Spectator)`, `inputPermissions.setPermissionCategory(InputPermissionCategory.LateralMovement, bool)`, `addEffect(id, durationTicks, {amplifier, showParticles})`, `addTag/removeTag`, `sendMessage(string)`, `runCommand('clear @s xblockfire:c4')`, `getComponent('health').resetToDefaultValue()`, `getComponent('equippable').setEquipment(slot, item)`, `isValid`, `setDynamicProperty/getDynamicProperty('player:is_alive')`, entity native property `player:can_use_item`.
- server-ui: `uiManager.closeAllForms(player)` (Buying.on_exit).
- No scoreboard objectives, no title/subtitle, no camera, no particle APIs in this scope. HUD output goes through HudDriver (`chat`, `pushActionbar`, `clearSidebar`) and UiStateManager.
- Lang keys used: game.assigned.attacker, game.assigned.defender, shop.loadout.reset, c4.planted.title, game.switch_side.title, deathmatch.respawn_in (param seconds), deathmatch.sudden_death.
- Format codes: FC.Gold, FC.Bold, FC.Red.
- Sound ids: random.toast, block.false_permissions, mob.villager.idle, mob.blaze.shoot, random.click, mob.wolf.whine, beacon.activate, random.levelup, respawn_anchor.deplete, mob.wither.spawn, xblockfire.30_sec_left (custom, resource pack).
- Variables (string-keyed global store): attacker_score, defender_score, round_winner, winner, `{playerName}.kills`, `{playerName}.deaths`. Team enum values are stored as-is (compared with TeamEnum.Attacker/Defender).

## 9. Cross-module interfaces for the C++ port
- Phase interface: phaseId, currentTick, hud, on_entry/on_running/on_exit; PhaseManager::updatePhase with 1-tick-deferred exit + 5-tick gap + isTransitioning guard + sidebar clear; getPhase/isPhaseTransitioning.
- Mode factory: `IGameMode::createIdlePhase()`, `createForceStartPhase()`.
- Deathmatch: `DeathmatchActionPhase::queueRespawn(player)` called from `DeathmatchMode::onPlayerDeath` only if current phase is deathmatch.action; `DeathmatchState` (reset/getScores/isSuddenDeath/startSuddenDeath/setWinner/getWinner/getKills/getDeaths), `DeathmatchSpawn::randomSpawn(team)`, `DeathmatchLoadout::{restockThrowables, clearShopItem}`, `InvincibilitySystem::setInvincible(player, ticks)`.
- BombPlant: C4Manager.updateState(C4IdleState); c4state Planted.ts triggers C4PlantedPhase/RoundEndPhase transitions and relies on `round_winner` variable.

## 10. Tricky behaviors to preserve (or consciously fix)
- Priority via last-assignment-wins in end-reason evaluation (timeout > disconnect > elimination).
- Buying/PreStart countdown sounds are played before decrement, at tick values 100,80,...,20 (5 sounds).
- Phase transitions are lossy: concurrent updatePhase requests are dropped; the 5-tick gap has no running phase; getPhase() still returns old phase during on_exit and the gap.
- Round 1 skips PreRoundStart (no teleport / is_alive / tags / freeze / armor for first round as written - check in-game and probably add by calling the same init in the C++ Idle exit; flagged as likely TS behavior mismatch to verify against original gameplay before "fixing").
- switchSide turns Spectators into Attackers and sets is_alive=false so inventories are rebuilt; scores swapped.
- RoundEnd winner check happens before the timer, so GameOver starts immediately on reaching 7.
- Deathmatch respawn is guarded by phase identity (`getPhase() === this`) and room mode; leave event cancels pending respawn by name; names (not UUIDs) are the keys.
- Sudden death freezes the clock at 0 and uses Sound.playTo with no recipient list.
- setupLobbyPlayer + default-spawn teleport happen in on_exit of Gameover phases (runs during the transition tick).
