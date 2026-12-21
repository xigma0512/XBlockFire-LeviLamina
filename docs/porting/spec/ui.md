# Port Spec: UI layer (scripts/ui/** + RP ui/*.json)

Source: `scripts_addon/scripts/ui/**`, RP `scripts_addon/resource_packs/xblockfire/ui/{hud_screen,scoreboards,server_form}.json`.
All strings below are VERBATIM. `§` is U+00A7 (format code lead). Tick = 1/20 s. Language = zh_TW dictionary (`L.translate(key, ...args)` replaces `%1`,`%2`... sequentially with global regex; array values are joined with `\n`).

## 0. Format codes (utils/FormatCode.ts)
Black §0, DarkBlue §1, DarkGreen §2, DarkAqua §3, DarkRed §4, DarkPurple §5, Gold §6, Gray §7, DarkGray §8, Blue §9, Green §a, Aqua §b, Red §c, LightPurple §d, Yellow §e, White §f, MinecoinGold §g, MaterialQuartz §h, MaterialIron §i, MaterialNetherite §j, **MaterialRedstone §m**, MaterialCopper §n, MaterialGold §p, **MaterialEmerald §q**, MaterialDiamond §s, MaterialLapis §t, MaterialAmethyst §u, Obfuscated §k, Bold §l, **Underline §m (same code as MaterialRedstone)**, Italic §o, Reset §r.
Team colors used in HUD: "left/own side" = §q (emerald, green), "right/enemy side" = §m (redstone, red).

## 1. Language keys used by the UI (settings/lang/zh_TW.ts)
```
system.name            = XBlockFire
game.wait_players      = 玩家人數不足，正在等待更多玩家...
game.switch_side.title = >> 攻守互換 <<
round.end.win          = [ 回合勝利 ]
round.end.loss         = [ 回合失敗 ]
game.over.attacker_win = <進攻方獲勝>
game.over.defender_win = <防守方獲勝>
hud.waiting            = 等待更多玩家加入遊戲
hud.start_in           = 遊戲將在 %1 秒後開始。
hud.buying.subtitle    = <手持羽毛右鍵來打開商店>
hud.sidebar.map        = 地圖: %1
hud.sidebar.mode       = 模式: %1
hud.sidebar.players    = 房間人數: %1
shop.title             = 商店
shop.body              = array joined by "\n":
    "---"
    "§e本回合裝備點數上限 §7- %1"
    "§c剩餘裝備點數 §7- %2"
    "---"
    "§f主武器 §7- %3"
    "§f副武器 §7- %4"
    "§f投擲物 §7- %5"
    "§f護甲 §7- %6"
    "---"
shop.remaining_points  = 剩餘 %1P
shop.primary.clear     = 清空
shop.throwable.clear   = 清空 (%1/%2)
shop.error.prefix      = %1
shop.error.no_points   = 裝備點數不足
shop.error.item_limit_reached = 已達到該裝備上限
shop.error.throwable_total_limit_reached = 已達到投擲物總上限
shop.error.product_not_found = 找不到該商品
shop.error.not_buying  = 只能在購買階段開啟商店
shop.loadout.reset     = 上一回合配置超出本回合點數上限，已重置部分裝備。
```
Missing key => the key string itself is returned.

## 2. ui/index.ts / InGameHud
`index.ts` only side-effect imports: `BombPlantShop`, `ShopListener`, `LobbyMenuListener`, `GunFireCooldownView`, `WeaponView` (registering their event subscriptions). Other classes (ActionView, WaitingView, DeathmatchActionView, HudDriver, UiStateManager, Hotbar) are instantiated/imported by the gamephase modules.
`InGameHud` interface: `update(): void`. Phase handlers (`hud` field) call `this.hud.update()` once per phase tick in `on_running()` (PhaseManager runs `phaseHandler.on_running()` via `system.runInterval` every tick). Mapping: bombplant Idle -> WaitingView; bombplant Buying/Action/C4Planted/RoundEnd/Gameover -> ActionView; deathmatch Action -> DeathmatchActionView (Deathmatch phases' other views: only Action uses a hud).
PhaseManager.updatePhase calls `HudDriver.clearSidebar()` on every phase transition (after on_exit, 5 ticks before next on_entry).

## 3. hud/drivers/HudDriver.ts  (singleton `HudDriver`)
Central output multiplexer. State (all keyed by Player object):
- `titleQueue`, `subtitleQueue`, `actionbarQueue`: `Map<Player, HudMessage[]>`; `HudMessage = {text, expireTick, category}`.
- `lastTitleText`, `lastSubtitleText`, `lastActionbarText`: last text actually sent.
- Constructor: `system.runInterval(update)` (every tick) and subscribes `world.afterEvents.playerLeave` -> `cleanupPlayer(playerName)` (deletes entries of invalid players or with matching name from all 6 maps).
- `getPlayers(target)`: undefined -> all world players; array -> as is; single -> [it].

API:
- `chat(message: string|string[], target?)`: join array with `\n`; each target `sendMessage("§l§7> " + text)` (Bold+Gray+"> ").
- `pushTitle/pushSubtitle(target, text, duration, category='default')`, `pushActionbar(...)` same signature. `expireTick = currentTick + duration`.
  - category == 'default': if a queued message with identical text and category 'default' exists, extend its `expireTick = max(old,new)`; else push.
  - other category: remove the first existing message with the same category (replace), then push (so one entry per category).
  - **pushActionbar additionally empties the player's actionbar queue first** ("last one wins"): only the most recent pushActionbar call survives, regardless of category. Order of pushes within a tick matters (InvincibilitySystem 'invincibility', WeaponView 'weapon_info', C4 states 'c4_status', errors default).
- Per-tick `update()` for every world player:
  - Title/subtitle: `titleText = activeText(titleQueue) || ''`, same for subtitle. If either differs from last-sent: `player.onScreenDisplay.setTitle(titleText || ' ', {subtitle: subtitleText || ' ', fadeInDuration:0, fadeOutDuration:0, stayDuration:20000000})`, then store last texts (errors swallowed, last texts not updated on failure). I.e. title is sent only on change, with zero fade and effectively infinite stay; clearing is done by sending `" "` (single space), not by clearTitle.
  - Actionbar: `text = activeText(actionbarQueue) || ''`; if differs from last-sent: `setActionBar(text)` (empty string when nothing active), store.
  - `activeText`: filter queue to `expireTick > currentTick` (writes the filtered list back), join texts with `"\n" + "§r"` (`\n${FC.Reset}`); undefined if none.
  - Because only changes are sent, queue entries typically have duration 2 and are re-pushed every tick by the view's update(); when the owner stops pushing the text vanishes after 2 ticks.
- `setSidebar(lines: string[])`:
  1. objective id `xblockfire_sidebar`, display name `"§6§l" + L('system.name')` => `§6§lXBlockFire` (created via `scoreboard.addObjective` if missing). `setObjectiveAtDisplaySlot(Sidebar, {objective})` every call (try/ignore). Default sort order not specified (script default).
  2. Blank lines (`line.trim()===''`) are replaced by N spaces where N = running count of blank lines (1st blank -> " ", 2nd -> "  ", ...) so each is a unique participant name. Non-blank duplicate lines are NOT de-duplicated (second one just overwrites the same participant => visually collapsed). Preserve: duplicate text lines collapse into one.
  3. Remove all existing participants whose displayName is not in the new line list (try/ignore).
  4. Scores: first line gets score = lines.length, decreasing by 1 (top of sidebar = highest score). `obj.getScore(line) !== score` -> `setScore(line, score)` (getScore throws for unknown participant -> catch -> setScore). Participants are fake-player strings (the line text itself, color codes included).
- `clearSidebar()` = `setSidebar([])` (removes all participants; objective stays displayed).

JSON UI sidebar (scoreboards.json): `scoreboard_sidebar` panel anchored right_middle; background `textures/ui/Black` alpha 0.4; objective title label centered (`#objective_sidebar_name`, font smooth, color `$objective_title_color`); player-name column label (`#player_name_sidebar`, left aligned, max_size [500,10], font smooth, size height 10 per row); **score column label text is overridden to `""` => numeric scores are hidden**, so the sidebar shows only the line text. So C++ must create fake-player entries whose *name is the full formatted line* and rely on score only for ordering (descending). Also scoreboard list (tab list) layout is vanilla-like (`scoreboard_player_list`, rank panel etc.) — no custom string conventions. hud_screen.json root_panel includes `sidebar@scoreboard.scoreboard_sidebar` with `#scoreboard_sidebar_visible`.

## 4. hud/components (pure string builders)
- **DebugInfo.format()**: if `Config.game.DEBUG` (currently `true`) returns `['', '§7TPS: §a{tps.toFixed(1)} §7MSPT: §e{mspt.toFixed(1)}']` else `[]`. `Performance.tps/mspt` from utils/others/Performance (other scope). The leading `''` becomes a blank spacer line.
- **MatchScore.format(left, timeStr, right)**: `"§q{left} §7|| {timeStr} §7|| §m{right}"` (timeStr carries its own color prefix).
- **RoomInfo.format(mapName, gameMode)**: `["§f地圖: §a{mapName}", "§f模式: §e{gameMode}"]` (L('hud.sidebar.map', '§a'+mapName) prefixed by §f; mode with §e).
- **PlayerList.format(showKD=false)**: lines:
  - `''` (blank spacer), then `"§f房間人數: §e{N}"` where N = attackers+defenders+spectators counts (MemberManager.getPlayers({team})).
  - Sort each team: kills desc (`variable("{name}.kills")||0`), tie: `a.name.localeCompare(b.name)` (ordinal-ish culture compare; use a simple case-insensitive/ordinal compare).
  - Order: all Defenders (color §b Aqua), then Attackers (color §6 Gold), then Spectators.
  - Line for player: `"§7- {color}{name}"` + (if showKD) `"§7[{kills}/{deaths}]"` (`variable("{name}.kills")||0`, `.deaths`). Spectators: `"§7- {name}"` (no color, no KD even if showKD).
  - (ping code is commented out.)
- **SurvivalIcons.format(total, alive, alignRight, maxCount)**: `dead = total-alive`. alignRight: `'  '` (2 spaces) x (maxCount-total), then `"§7X "` x dead, then `"§qO "` x alive. Left-align: `" §mO"` x alive, `" §7X"` x dead, `'  '` x (maxCount-total). (The teamColor param in doc comment doesn't exist.)

## 5. hud/state/UiState.ts (singleton `UiStateManager`)
State: `roundEndMessages: Map<Player,{text,expireTick}>`, `notifyMessages` same.
- `setRoundEndMessage(winner: TeamEnum, isGameOver=false)`: expire = now + 120 ticks (6*20). For each `MemberManager.getPlayers()` (all world players): `isWinner = playerTeam === winner`; color §a if winner else §c. winText: if isGameOver -> winner==Attacker ? `<進攻方獲勝>` : `<防守方獲勝>` (same text for both sides, but color differs); else winner ? `[ 回合勝利 ]` : `[ 回合失敗 ]`. Stored text: `"{color}§l{winText}"`. (Spectators are never "winner" so see red text.)
- `getRoundEndMessage(player)`: if no entry -> undefined. Phase persistent if current phase id is BombPlant `RoundEnd` or `Gameover`, or Deathmatch `Gameover` -> return text regardless of expiry. Else return text if `currentTick <= expireTick`, otherwise delete entry and return undefined.
- `setNotifyMessage(text, duration=100)`: for all `MemberManager.getPlayers()`: `{text, expireTick: now+duration}`. Callers: C4Planted (`setNotifyMessage(text, 6*20)`), RoundEnd (`"§l§6<<" + L('game.switch_side.title') + ">>"` i.e. `§l§6<<>> 攻守互換 <<>>`, 20*20 ticks).
- `getNotifyMessage(player)`: text if `currentTick <= expireTick` else delete + undefined.
- `clearState()` clears both maps (never called outside ui in current code -> stale messages persist across games until expiry/overwrite; round-end msg persists in persistent phases; keep or call on room reset, harmless).

## 6. hud/views
### 6.1 ActionView (BombPlant Buying/Action/C4Planted/RoundEnd/Gameover) `update()` = updateTitle + updateSubtitle + updateSidebar
**updateTitle** (every tick, per player in `MemberManager.getPlayers()`):
- `phase = PhaseManager.getPhase()`; `totalTicks = phase.currentTick` (phase countdown remaining ticks); `seconds = max(0, floor(totalTicks/20))`.
- If `seconds < 15 && phaseId === BombPlant.Action`: `timeStr = "§c" + (seconds + (totalTicks % 20) * 0.05).toFixed(2)` (e.g. `§c12.45`); else `timeStr = "§f" + floor(seconds/60) + ":" + (seconds%60 zero-padded to 2)`.
- Counts: attackerTotal/aliveTotal = `getPlayers({team: Attacker})` and `{team: Attacker, is_alive: true}` (is_alive from dynamic property `player:is_alive` boolean, strict equality; undefined != true/false so players never initialized count in neither), same for defenders. `maxPlayers = max(attTotal, defTotal, 1)`.
- Per player: `aScore = variable('attacker_score')||0`, `dScore = variable('defender_score')||0`. Team Attacker: left=aScore, right=dScore, `leftIcons = "[T] " + SurvivalIcons(attTotal, attAlive, true, maxPlayers)`, `rightIcons = SurvivalIcons(defTotal, defAlive, false, maxPlayers) + "[CT] "`. **Everyone else (Defender AND Spectator)**: left=dScore, right=aScore, `leftIcons = "[T] " + SurvivalIcons(defenders..., true, max)`, `rightIcons = SurvivalIcons(attackers..., false, max) + "[CT] "`. NOTE the left label is literally "[T] " in both branches (preserve; likely bug: defenders see "[T]" for their own side).
- `matchLine = MatchScore.format(left, timeStr, right)`; `finalTitle = "§q" + leftIcons + matchLine + "§m" + rightIcons`.
- Append `"\n" + notify` if `getNotifyMessage(player)`; append `"\n" + roundEnd` if `getRoundEndMessage(player)`.
- `HudDriver.pushTitle(player, finalTitle, 2, 'game_status')`.
**updateSubtitle**: only for phase Buying: text `"§l§e<手持羽毛右鍵來打開商店>"` (Bold+Yellow+`hud.buying.subtitle`); pushSubtitle(player, text, 2) for all members. Other phases push nothing (subtitle clears 2 ticks later).
**updateSidebar**: map = `MapRegister.getMap(gameroom().gameMapId)`; lines = `RoomInfo.format(map.name, room.gameMode)` + `PlayerList.format(true)` + `DebugInfo.format()` -> `HudDriver.setSidebar(lines)`.
Resulting sidebar (top->bottom): `§f地圖: §a<name>`, `§f模式: §e<mode>`, ` `(blank), `§f房間人數: §e<n>`, defenders, attackers, spectators, [blank, TPS line].
(Hmm: blank lines: PlayerList's `''` is the 1st blank -> " ", DebugInfo's `''` 2nd blank -> "  ".)

### 6.2 DeathmatchActionView `update()` = title + sidebar (no subtitle, no survival icons)
Title: same timeStr logic **without phase check** (`seconds<15` -> `§c{x.xx}` else `§f m:ss`). `{attacker: aScore, defender: dScore} = DeathmatchState.getScores()`; `title = MatchScore.format(aScore, timeStr, dScore)` (no leading §q, no icons); per member append notify and round-end lines exactly as ActionView; `pushTitle(player, final, 2, 'game_status')`. Sidebar identical to ActionView (`PlayerList.format(true)`, room map/mode, debug).

### 6.3 WaitingView (BombPlant Idle) `update()` = subtitle + sidebar
Const `COUNTDOWN_TIME = 20*20 = 400`. players = MemberManager.getPlayers(). `text = "§e等待更多玩家加入遊戲"`; if `players.length >= Config.game.AUTO_START_MIN_PLAYER` (10) `text = "§a遊戲將在 {(phase.currentTick/20).toFixed(0)} 秒後開始。"`. If `phase.currentTick !== 400 && players < 10`: `HudDriver.chat("§c玩家人數不足，正在等待更多玩家...", players)` -- **fires every tick whenever the countdown is not at its reset value and players < min** (Idle resets `_currentTick=IDLE_TIME` the same tick in on_running, so effectively triggers about once per drop; preserve by port using the same condition/order: hud.update() is called after the reset logic). Then `pushSubtitle(players, "§l" + text, 2)`. Sidebar: RoomInfo + `PlayerList.format(false)` + DebugInfo. No title is pushed.

### 6.4 WeaponView (actionbar ammo) — registered after `world.afterEvents.worldLoad`: `system.runInterval(() => new WeaponView().update())` each tick
Players selected by entity-property filter: `player:is_holding_gun == true` AND `player:state.reload != 'reloading'` (entity properties on the player entity; BP player.json). For each: `item = mainhand item` (equippable component Mainhand); skip if undefined or not a registered weapon actor (`ActorManager.isActor(item)`); actor = `ActorManager.getActor(item)`; skip if no `gun_magazine` component. `ammoText = "{magazine.ammo}/{storage}"`, storage = `∞` when `gameroom().gameMode === Deathmatch` else `magazine.storageAmmo`. `invText = InvincibilitySystem.getInvincibilityText(player)` (`"無敵時間\n" + progressBar(...)`, may be undefined). `finalText = (invText ? invText + "\n" : "") + ammoText`. `forceUpdateChar = (system.currentTick % 40 === 0) ? "§r" : ''`. `pushActionbar(player, finalText + forceUpdateChar, 2, 'weapon_info')`.
Purpose of forceUpdateChar: HudDriver only resends on text change and the vanilla actionbar auto-fades (JSON `anim_actionbar_text_alpha_out` duration 3 s), so text is toggled every 40 ticks to force a re-send and keep it alive. In C++ either keep this trick or re-send the actionbar every <=40 ticks. While reloading, the weapon view does not push (the reload system pushes its own actionbar elsewhere; the 2-tick expiry then clears this one).

### 6.5 GunFireCooldownView (XP bar as cooldown/raise indicator)
Const `XP_BAR_MAX_AT_LEVEL_ZERO = 7` (xp points needed at level 0 -> full bar). State per `player.id`: `{player, originalTotalXp, taskId}`.
- `start(player, duration)`: progress `1 - elapsed/duration` (bar drains). `startRaise(player, duration)`: progress `elapsed/duration` (bar fills). Called by `GunRaiseSystem` (raise time) and by the `gunFired` handler.
- `startProgress`: if existing state, cancel its interval; `originalTotalXp = existing?.originalTotalXp ?? player.getTotalXp()` (so overlapping cooldowns keep the first original xp); `startTick = currentTick`; `runInterval` (every tick): `elapsed = min(currentTick - startTick, duration)`; `setExperienceBarProgress(getProgress(elapsed))`; when `elapsed >= duration`: `restoreExperience(originalTotalXp)`, clear interval, delete state. Store state. Additionally `system.run` (next tick): if state still ours and player valid, set progress to 1 (**even for startRaise**, so raise bar shows full for first tick then jumps to ~0 and fills; preserve).
- `setExperienceBarProgress(p)`: clamp 0..1, `displayXp = round(p*7)`; `player.resetLevel()` (level 0, xp 0), `if displayXp>0 addExperience(displayXp)`. `restoreExperience(total)`: `resetLevel(); if total>0 addExperience(total)`.
- `cleanupPlayer(player)` (on `world.beforeEvents.playerLeave`): delete state, cancel interval, `system.run` restore xp if player valid.
- Event subscription: `gameEvents.subscribe('gunFired', ({shooter, fireMode, fireRate}))`: only when `fireMode === FireModeEnum['Semi-Auto']` -> `start(shooter, fireRate)` (fireRate in ticks). Full-auto/burst show nothing.
- Side effect: player's real XP/level is clobbered during cooldown; vanilla xp bar (hud_screen `exp_progress_bar_and_hotbar` is vanilla-based) renders it. `hud_screen.json` `progress_text_label` (level number) bound to `#level_number` — level always 0 during this so label hidden by game logic.

## 7. hotbar/Hotbar.ts
- `IHotbar { items: (ItemStack|undefined)[9] }`.
- `HotbarManager.getPlayerHotbar(player)`: copy container slots 0..8 (inventory component container.getItem(i)).
- `sendHotbar(player, hotbar)`: `container.setItem(i, hotbar.items[i])` for 0..8 (undefined => clears slot).
- `resetItems(hotbar)`: for each non-empty slot: if `ActorManager.isActor(item)` -> `actor = getActor(item)`, `clone = actor.clone()`, `hotbar.items[i] = clone.item`, `ActorManager.removeActor(actor.uuid)` (fresh weapon with refilled ammo, old actor unregistered); else rebuild plain stack via `ItemStackFactory.new({typeId, amount, nametag, lore, keepOnDeath, lockMode, canDestroy, canPlaceOn})`.
- `HotbarTemplate.initSpawn()`: new Hotbar with slot1 = `new Glock17().item`, slot2 = `ItemStackFactory.new({typeId:'minecraft:stone_sword', lockMode: ItemLockMode.slot})`; others empty. (slot0 primary empty; slots 4-7 are throwables, 8 is compass/feather? see Loadout spec.)
- `ItemStackFactory.new(info)`: `new ItemStack(typeId, amount ?? 1)`; nameTag, lore, keepOnDeath default false, lockMode default none, canDestroy/canPlaceOn applied (undefined clears).

## 8. media/Sound.ts
- `playTo(soundId, target?, options?)`: targets undefined -> all world players; array/single. `player.playSound(soundId, options ?? {})` (PlayerSoundOptions: volume, pitch, location? — absent location => 2D at player).
- `playAt(soundId, dimension, location, options?)` -> `dimension.playSound(...)`.
- `playPerspective({owner, listeners?, self, world, location, selfOptions?, options?})`: `owner.playSound(self, selfOptions ?? {})` (first-person variant, no location); for every listener (default all players) whose `name !== owner.name`: `player.playSound(world, {...options, location})` (3D world variant at the shooter's location). Two sound ids per perspective sound (e.g. `self` vs `world`).
Known sound ids in UI: shop open `ui.chest_open`, close `ui.chest_close`, success `mob.villager.yes`, failure `mob.villager.no` (default volume/pitch).

## 9. form/common/TabbedActionForm.ts + server_form.json (CRITICAL string convention)
Class: tabs `{id,label,buttons[]}`, `title()`, `body()`, `tab(id,label)` (no duplicate ids), `button(tabId, {text, iconPath?, action, value?})` (throws `Missing tab: <id>` if tab absent), `show(player, selectedTabId = first tab)` async.
`show` builds an `ActionFormData`:
1. `form.title(TITLE_MARKER + titleText)` with `TITLE_MARKER = "§c§u§s§t§o§m§r"`.
2. For each button of the selected tab (in insertion order): `form.button(button.text, button.iconPath)`.
3. For EVERY tab (in insertion order) `form.button("§c§a§t§e§g§o§r§y§8 " + tab.label)` — i.e. `CATEGORY_MARKER = "§c§a§t§e§g§o§r§y§8"` + single space + label. Category buttons come after item buttons in the button list.
4. `form.body(bodyText)`; `await form.show(player)`.
Result: canceled (or selection undefined) -> `{canceled:true, tabId}`. If `selection >= tab.buttons.length`: it's a category button, `tabIndex = selection - tab.buttons.length`, **re-shows the form** (new ActionForm, recursion) with `tabs[tabIndex]` (falls back to current tab) — no result returned until a non-category button or cancel. Otherwise returns `{canceled:false, tabId: tab.id, action, value}` of the clicked button.

JSON UI binding (server_form.json, namespace `server_form`, overrides `third_party_server_screen`):
- Form factory chooses `long_form` (ActionForm) / `custom_form`. `long_form` has TWO alternative panels toggled by `#title_text`:
  - Normal action form: 225x200 panel when `((#title_text - '§c§u§s§t§o§m') = #title_text)` i.e. title does NOT contain the substring `§c§u§s§t§o§m` (marker minus trailing §r; `-` operator removes substring). Child `server_form.long_form_panel` (vanilla).
  - Custom tabbed form: 365x200 panel when title DOES contain `§c§u§s§t§o§m`: child `category_panel_main` = horizontal stack: left scroll pane 30% width (categories) | divider 2% | right scroll pane 68% (items). Panel title text = `#title_text` (title with marker; the marker is a run of colour codes + §r so it renders invisible; visible text is the title after it: 商店 / Game Menu / Deathmatch Shop).
- Left pane: `category_buttons_panel` — factory over `form_buttons` collection using `category_button_main`; a button is shown ONLY IF its text contains `§c§a§t§e§g§o§r§y` (`not (#form_button_text - '§c§a§t§e§g§o§r§y' = #form_button_text)`). Each is a 40px tall row, with optional 32x32 icon and a `light_text_button` (button id `button.form_button_click`) showing the text (so "§8 label" shown with the leading codes invisible; the label is dark-gray `§8`... visually label text with `§8` color).  The form body (`#form_text`) label on the left is `visible:false`.
- Right pane: `items_buttons_panel` = grid [3 columns, 5 rows hint], `grid_item_template item_button`, collection `form_buttons`, `#maximum_grid_items = #form_button_length`. Shows the form body (`#form_text`) as a header label at top (so the shop body "---\n§e本回合..." appears above the grid), then 4px padding, then the grid. An `item_button` is shown ONLY IF its text does NOT contain `§c§a§t§e§g§o§r§y`. Each item cell is a 66x70 panel with a 64x64 `light_text_button` overlay; inside: 32x32 icon at top_middle offset [0,5]; label (`#form_button_text`, white, centered, font smooth, anchored bottom_middle offset [0,-11], layer 32) showing the whole button text including its `\n` second line and colour codes.
  - Icon logic: `#form_button_texture` starting with `textures` (first 8 chars == 'textures') -> `non_renderer_item` plain image with that texture path; otherwise treated as numeric item id via `beacon.item_renderer` (`#item_id_aux = #form_button_texture * 1`). All shop icons are texture paths.
- Cancel: `button.menu_cancel` -> `button.menu_exit`.
=> C++ must send ModalForm (ActionForm JSON) packets with exactly this title/button text strings: title `"§c§u§s§t§o§m§r" + title`, tab-content buttons first (each with `{text, image:{type:'path', data: iconPath}}`), then tab buttons `"§c§a§t§e§g§o§r§y§8 " + label` (no image). Selected-tab re-render requires re-sending a new form on category click (response index mapping as above). Use LeviLamina `ll::form::SimpleForm` (title, content, appendButton(text, imageData, "path")).

## 10. form/lobby
### LobbyMenuListener
`world.beforeEvents.itemUse`: if `itemStack.typeId === LOBBY_MENU_ITEM_ID` (`'minecraft:compass'`; item set in LobbyInventory: `container.clearAll()`, then slot **8** gets compass with `nameTag='Game Menu'`) then `system.run(() => LobbyMenu.open(player))` (next tick, not inside the before-event).
### LobbyMenu.open(player, tabId='team')
TabbedActionForm title `Game Menu`, body `Choose an action.`; tabs in order: `team`/`Team`, `map`/`Map`, `mode`/`Mode`, `admin`/`Admin`.
- team tab buttons: for each `TeamEnum` value in declaration order (`Attacker`, `Defender`, `Spectator`): text = value, action `select_team`, value = team string.
- map tab: for each `MapRegister.availableMaps` entry (key = Number(map id): 0 `'Melon Map'` desc `'A Good Map'`; 1 `'CS:GO DUST II'` desc `''`): text `"{name}\n{description}"`, action `select_map`, value `String(mapId)`.
- mode tab: each `GameModeEnum` value (`BombPlant`, `Deathmatch`): text=value, action `select_mode`, value=mode.
- admin tab: `Force Start` (action `force_start`), `Set Player Team` (action `admin_select_player`). No icons anywhere.
Dispatch (after non-cancel with action): `runPlayerCommand(player, cmd)` which calls `player.runCommand(cmd)`; on exception sends `"§c" + message` to the player. Commands: `xblockfire:select_team <team>`, `xblockfire:setting.gamemap <mapId>`, `xblockfire:setting.gamemode <mode>`, `xblockfire:forcestart`. For `admin_select_player`: `openAdminPlayerMenu`.
- Note: the menu closes after one action (no reopen). Tab clicks re-show the form.
### Admin sub forms (plain ActionFormData, NOT tabbed => normal-size 225x200 panel since no marker)
1. `Set Player Team` / body `Choose a target player.`; buttons = names of `MemberManager.getPlayers()` (snapshot list) in order. On selection -> step 2.
2. title `Set Player Team`, body `Target: {target.name}`; buttons = each TeamEnum value text. On select: `runPlayerCommand(player, 'xblockfire:admin.select_team "{target.name}" {team}')`.
Command handlers live in command/handlers/Rooms.ts (other spec). Commands may be implemented as direct function calls in C++; must keep same user-visible results/messages (e.g. gamemode set => chat `§e遊戲模式 - §a{mode}` etc., owned by command spec).

## 11. form/shop
### ShopTypes
`ShopCategoryId = 'primary'|'secondary'|'throwable'|'armor'`; `ArmorTier = 'none'|'light'|'heavy'`; Product: `{productId, category, name, pointCost, iconPath?}`; ItemShopProduct adds `slot, maxAmount, itemActor? (weapon class), itemStackTypeId?`; ArmorShopProduct adds `armorTier`.
### ShopCatalog (ALL prices verbatim; "P" = equipment points)
`THROWABLE_TOTAL_LIMIT = 4`. Category tab labels (order is tab order and iteration order): `secondary: '副武器'`, `primary: '主武器'`, `throwable: '投擲物'`, `armor: '護甲'`.
| productId | category | name | pointCost | slot | maxAmount | actor / itemTypeId | iconPath |
|---|---|---|---|---|---|---|---|
| glock17 | secondary | Glock17 | 0 | 1 | 1 | Glock17 | textures/items/gun/glock17 |
| deagle | secondary | Deagle | 4 | 1 | 1 | Deagle | textures/items/gun/deagle |
| ak47 | primary | AK47 | 8 | 0 | 1 | AK47 | textures/items/gun/ak47 |
| m4a4 | primary | M4A4 | 8 | 0 | 1 | M4A4 | textures/items/gun/m4a4 |
| sg200 | primary | SG200 | 6 | 0 | 1 | SG200 | textures/items/gun/sg200 |
| p90 | primary | P90 | 5 | 0 | 1 | P90 | textures/items/gun/p90 |
| awp | primary | AWP | 12 | 0 | 1 | AWP | textures/items/gun/awp |
| smoke_grenade | throwable | 煙霧彈 | 2 | 4 | 1 | xblockfire:smoke_grenade_item | textures/items/grenade/smoke_grenade_item |
| flashbang | throwable | 閃光彈 | 1 | 5 | 2 | xblockfire:flashbang_item | textures/items/grenade/flashbang_item |
| fragmentation | throwable | 破片手雷 | 2 | 6 | 1 | xblockfire:fragmentation_item | textures/items/grenade/flashbang_item |
| incendiary_grenade | throwable | 燃燒手雷 | 3 | 7 | 1 | xblockfire:incendiary_grenade_item | textures/items/grenade/flashbang_item |
| armor_none | armor | 無護甲 | 0 | - | - | tier `none` | textures/blocks/barrier |
| armor_light | armor | 輕型護甲(30) | 4 | - | - | tier `light` | textures/items/iron_chestplate |
| armor_heavy | armor | 重型護甲(45) | 8 | - | - | tier `heavy` | textures/items/diamond_chestplate |
(Catalog order = array order above; `getProductsByCategory` keeps it. fragmentation/incendiary reuse the flashbang icon — preserve.) Lookup: `getProduct(id)`, `getProductsByCategory(cat)`, `getArmorProduct(tier)`.
Hotbar slots: primary slot 0, secondary slot 1, throwables slots 4..7.

### ShopListener
`world.beforeEvents.itemUse`: if `itemStack.typeId === 'minecraft:feather'` and `MemberManager.includePlayer(player)`: `gameroom().activeMode.openShop?.(player)` (mode decides; both modes defer with `system.run`). BombPlantMode.openShop: if phase != BombPlant `Buying` -> `system.run` send `"§c只能在購買階段開啟商店"` (L shop.error.not_buying) and return; else `system.run(() => Shop.openShop(player))`. DeathmatchMode.openShop: `canOpen()` = phase in {Deathmatch PreStart, Action}; if not -> sends `"§cDeathmatch shop is only available before and during action."`; else `DeathmatchShop.open(player,'primary',true,canOpen)`.

### BombPlantShop `Shop.openShop(player, tabId='secondary', playOpenSound=true)`
1. If playOpenSound: play `ui.chest_open` to player.
2. `pointLimit = gameroom().activeMode.getShopPointLimit?.(attackerScore, defenderScore) ?? EquipmentPointManager.getPointLimit(attackerScore, defenderScore)` with scores from `variable('attacker_score')||0`, `variable('defender_score')||0`. (Deathmatch mode overrides with `DeathmatchConfig.SHOP_POINT_LIMIT`; BombPlant uses EquipmentPointManager — other spec.)
3. Body = `L('shop.body', pointLimit, "§g" + (pointLimit - EconomyManager.getUsedPoints(player)), "§a" + (loadout.primary ?? '無'), "§a" + loadout.secondary, "§a" + loadout.throwables, "§a" + loadout.armor)` (§g MinecoinGold remaining points; `describeLoadout`: primary name or `'無'`, secondary name (default `Glock17`), armor name (default `無護甲`), throwables `"<name> x<amount>"` joined `", "` or `'None'`). Note `loadout.primary` is already `'無'` when none so `??` rarely triggers.
4. Form title `L('shop.title')` = `商店`; tabs added in ShopCategories order (secondary, primary, throwable, armor).
5. Buttons: first `primary` tab gets a leading clear button `{text: "§c清空", iconPath: 'textures/blocks/barrier', action:'clear_primary'}`; `throwable` tab gets leading clear button `{text: "§c清空 ({totalThrowables}/4)", icon barrier, action:'clear_throwables'}` (`LoadoutManager.getThrowableTotal(player)`, `THROWABLE_TOTAL_LIMIT`). Then for each category in order, each product -> product button:
   - name: for `throwable` category `"{name}({currentAmount}/{maxAmount})"` (`LoadoutManager.getThrowableAmount(player, productId)`, product.maxAmount); other categories `name`.
   - if `LoadoutManager.isProductSelected(player, product)`: name wrapped `"§a>{name}<"`.
   - cost color: `EconomyManager.canAffordProduct(player, product, pointLimit)` ? `§e` : `§c`.
   - text = `"{name}\n{costColor}{pointCost}P"`; icon = product.iconPath; action `select_product`; value productId.
6. Show tabbed form on `tabId`. If canceled or no action: play `ui.chest_close`, return (shop ends).
7. Otherwise `handleAction` in try: `clear_primary` -> `LoadoutManager.clearPrimary`; `clear_throwables` -> `LoadoutManager.clearThrowables`; `select_product`: value missing/unknown -> throw `LoadoutError('shop.error.product_not_found')`; by category: primary -> `EconomyManager.setPrimary(player, id, pointLimit)`; secondary -> `setSecondary`; throwable -> `addThrowable` (one unit per click, up to maxAmount and total 4); armor -> `setArmor(armorTier, pointLimit)`. On success play `mob.villager.yes`; on error: message key = `err.message` if `LoadoutError` else `'shop.error.product_not_found'`; send `"§c" + L(key)` and play `mob.villager.no`.
8. Always (after success or error) `system.run(() => openShop(player, response.tabId, false))` — shop reopens on the same tab without open sound, refreshing body/prices. Only cancel (ESC/close) ends it. Note: also does not check the Buying phase again on reopen (phase may have changed; the form then just shows).
LoadoutError messages are lang keys (`shop.error.no_points`, `item_limit_reached`, `throwable_total_limit_reached`, `product_not_found`) thrown by LoadoutManager/EconomyManager (other spec).

### DeathmatchShop.open(player, tabId='primary', playOpenSound=true, canOpen=()=>true)
Return silently if `!player.isValid` or `!canOpen()` (checked on each reopen). Open sound same. Title `Deathmatch Shop`; tabs `primary`/`Primary`, `secondary`/`Secondary` (primary first). Body: `["---", "§fPrimary: §a{loadout.primary}", "§fSecondary: §a{loadout.secondary}", "§f---"].join("\n")`. Buttons: primary products then secondary (catalog order), each `{text: isSelected ? "§a>{name}<" : name, iconPath, action:'select_product', value: productId}` (no price line, no clear button). On cancel/no value: play `ui.chest_close` and end. Else `handleProduct`: product lookup (not found / not primary|secondary -> `LoadoutError('shop.error.product_not_found')`); `LoadoutManager.setPrimaryFree` / `setSecondaryFree`; then if dynamic property `player:is_alive` falsy return; else `LoadoutManager.applyCurrentHotbar(player)` + `DeathmatchLoadout.restockThrowables(player)` (hot-swaps weapons immediately when alive). Success -> `mob.villager.yes`; failure -> send `"§c" + (LoadoutError ? err.message(raw key text!) : 'Product not found')` (NB: sends the raw lang KEY, not the translation, for LoadoutError) + `mob.villager.no`. Always reopen via `system.run` on `response.tabId`, no open sound, same canOpen.

## 12. Resource-pack hud_screen.json — what the C++ side must feed
The file is a near-copy of vanilla `hud_screen.json` (namespace `hud`) with these relevant behaviors; **there are no title prefix/marker bindings in the HUD** — title, subtitle and actionbar are plain strings with `§` colour codes; the layout does the rest:
- **Title** (`hud_title_text`): factory `hud_title_text_factory`. Title label: large font (`font_size: large`, smooth), centered, anchored top_middle, `title_frame` offset [0,24]; text from `#hud_title_text_string`; `shadow` per `$title_shadow`; has a background image `textures/ui/hud_tip_text_background` (`ignored:false`) sized to the text (`100%sm + 4px`, `+2px`), alpha animated by `$title_fade_in_time/$title_stay_time/$title_fade_out_time`. Multi-line titles: `\n` separated lines (ActionView puts scoreline, then notify line, then round-end line). Title label offset [3,1]. The fixed `" "` title keeps a tiny empty bar; setTitle with stay 20000000 ticks and fade 0/0 is how the script keeps it permanent (these are the title timing values, `setTitleDisplayTimes(0, 20000000, 0)`).
- **Subtitle** (same panel): label, normal-size smooth font, anchored bottom_middle offset [0,-65px] (so it renders just above the hotbar region, not under the title), `shadow:true`, **background ignored** (`ignored:true`), centered; text from `#hud_subtitle_text_string`. So the subtitle is used as the lower-centre message (waiting/countdown/buy hint).
- **Actionbar** (`hud_actionbar_text`): image with tip background, size `100%c+12px` x `100%c+5px`, offset [0,"50%-68px"] (i.e. 68px above the vertical centre... positioned slightly below... just replicate by sending actionbar), label centered, shadow, localize:false; fade-out anim 3 s (`anim_actionbar_text_alpha_out`, `in_expo`) then destroyed => must re-send at least every ~3 s (hence WeaponView's `§r` toggle every 40 ticks). Multi-line actionbar text allowed (ammo: invincibility text + `\n` + `ammo/storage`).
- **Chat** (`chat_panel`): bottom_left, 30% width, max 10 items, offset [2,-40], background alpha 0.3, line lifetime `$chat_item_lifetime`; chat messages from `HudDriver.chat` are `§l§7> ...`.
- **Sidebar** is instantiated in `root_panel` (`sidebar@scoreboard.scoreboard_sidebar`, bound to `#scoreboard_sidebar_visible`).
- **XP bar** (`exp_progress_bar_and_hotbar`): vanilla; `textures/ui/experiencebarempty/full/nub`, `#exp_progress` clip ratio — the gun cooldown indicator relies on the vanilla experience bar rendering the player's xp progress (level 0, xp 0..7 of 7).
- Vanilla hud features retained (hotbar, hearts via `heart_renderer`, armor, hunger, vignette, paper doll, boss health, mob effects, tip text, game tips). Item name popup (`item_name_text`) not customised in a detectable way. `subtitle_container_host` = chat-subtitle (captions) factory, unrelated to title subtitle.
- No custom bindings read dynamic properties or scoreboard values; no `#`-prefix string matching in hud_screen.json. Therefore the C++ side only needs: `setTitle(title, subtitle, times 0/20000000/0)`, `setActionBar`, `sendMessage`/chat, sidebar objective with fake players, XP changes.
- server_form.json bindings (the only place where string matching occurs): title substring `§c§u§s§t§o§m` (with leading TITLE_MARKER `§c§u§s§t§o§m§r`), button substring `§c§a§t§e§g§o§r§y` (CATEGORY_MARKER `§c§a§t§e§g§o§r§y§8` + ' ' + label).

## 13. Cross-module dependencies summary
Calls out: `MemberManager` (getPlayers({team,is_alive}), getPlayerTeam, includePlayer), `PhaseManager.getPhase()` (`phaseId`, `currentTick`), `gameroom()` (`gameMode`, `gameMapId`, `activeMode.openShop/getShopPointLimit`), `MapRegister` (`getMap`, `availableMaps`), `variable()` store keys `attacker_score`, `defender_score`, `{name}.kills`, `{name}.deaths`, `Config.game.DEBUG/AUTO_START_MIN_PLAYER`, `Performance.tps/mspt`, `LoadoutManager`, `EconomyManager`, `EquipmentPointManager`, `DeathmatchLoadout`, `DeathmatchState.getScores()`, `ActorManager`, `InvincibilitySystem.getInvincibilityText`, dynamic property `player:is_alive`, player entity properties `player:is_holding_gun` (bool) and `player:state.reload` (enum, 'reloading').
Called by others: `HudDriver.chat/pushActionbar/pushTitle/setSidebar/clearSidebar` (Rooms commands, MemberManager join/leave, C4 states, Gameover stats, InvincibilitySystem, PhaseManager), `UiStateManager.setRoundEndMessage/setNotifyMessage`, `HotbarManager/HotbarTemplate` (Idle, PreRoundStart, Buying, Deathmatch loadout), `Sound.*` (many), `GunFireCooldownView.startRaise` (GunRaiseSystem), `Shop.openShop`, `DeathmatchShop.open`.
Events subscribed: `world.beforeEvents.itemUse` (compass -> lobby menu; feather -> shop), `world.afterEvents.playerLeave` (HudDriver cleanup), `world.beforeEvents.playerLeave` (cooldown cleanup), `world.afterEvents.worldLoad` (start WeaponView interval), `gameEvents 'gunFired' {shooter, fireMode, fireRate(ticks)}`.

## 14. Quirks worth preserving / watching
1. Actionbar queue is "last push wins" across categories; WeaponView embeds invincibility text itself but 'invincibility' pushes from InvincibilitySystem.update can override depending on interval order.
2. Title/subtitle empty = `" "` not cleared; actionbar empty = `""`.
3. Sidebar blank-line uniqueness trick (N spaces) and hidden scores column; duplicate non-blank lines collapse.
4. `[T]` label hard-coded on the left in ActionView for all teams; Spectators use the defender perspective.
5. Time display red 2-decimal only in the final 15 s of BombPlant Action phase, but in Deathmatch for the final 15 s of every phase that uses the view.
6. Shop reopens after every click (even failed); tab persists; open sound only once.
7. DeathmatchShop failure message prints raw lang key for LoadoutError.
8. Gun cooldown XP: `resetLevel()`+`addExperience` every tick; original XP restored only at end/cleanup; raise bar flashes full first tick.
9. WaitingView spams chat message under the `currentTick !== 400` condition (tied to Idle resetting).
10. MaterialRedstone and Underline share `§m` (right-side team colour is also underline in clients that map §m to strikethrough/underline; leave as is).
11. Lobby `forcestart`/team/map/mode go through player commands -> permission/error messages shown red as `§c{message}`.
