# XBlockFire：Script API → LeviLamina 移植約定

本文件是移植工作的共同約定。所有移植程式碼都必須遵守。

## 來源與規格

- 原始 TypeScript：`D:/MELON/Projects/MCBE/XBlockFire/scripts_addon/scripts/**`（唯讀，**禁止修改**）
- 行為規格（逐模組整理，含常數、字串、流程、quirks）：`docs/port-spec/*.md`
  - `core-modes.md`、`phases.md`、`c4.md`、`guns.md`、`grenades-effects.md`、`player-world-cmd-utils.md`、`ui.md`
  - LL API 筆記：`ll-api-framework.md`（指令、表單、事件、排程）、`ll-api-packets.md`、`ll-api-world.md`
- 規格與原始碼衝突時，以**原始碼**為準。
- 行為包／資源包已在 `packs/` 內（腳本模組已移除，其餘 JSON 不變）。C++ 端依賴的資料驅動行為（item JSON、player.json 屬性、動畫控制器）都還在。

## 原則

1. **忠實移植**：每個功能、常數、字串（含 § 色碼與中文）、音效 id、時序（tick 數）、順序都要和原版一致。
   規格標示的 quirks 預設保留；只有在原版行為會造成崩潰、無限洩漏或懸空指標時才修正，並在程式碼註解 `// PORT-FIX:` 說明。
2. **不移植**：`AlliesMarker` 的隊友綠色粒子（改由新的隊伍透視 `xbf::xray` 取代）、`PlayerGhostManager`、`scripts/test*`。
   但 `AlliesMarker.getMarkerTransform` / `getVarMap` 仍需保留成 helper（`game/player/MarkerUtils.*`），因為 BombPlant 的「掉落 C4 藍色標記（只有攻擊方看得到）」要用；
   原本呼叫 `AlliesMarker.updateMark()` 的地方改成：對每個 viewer 只呼叫 `activeMode.onAlliesMarkerUpdate(viewer, groupPlayers)`（不再畫隊友粒子）。
3. 只透過平台層 `src/xbf/api/*`（命名空間 `xbf`）呼叫遊戲世界；需要平台層沒有的功能時，可以在 `src/xbf/api/` 新增小型 helper，但不得破壞既有簽名。
   LL 的表單（`ll/api/form/*`）與指令（`ll/api/command/*`）可以直接使用，用法見 `docs/port-spec/ll-api-framework.md`。
4. 所有程式碼都在 server thread 上執行，不需要鎖。

## 目錄與命名

```
src/xbf/api/            平台層（已完成）
src/xbf/game/           遊戲邏輯，命名空間 xbf::game
  Game.cpp              init()/shutdown()：依序呼叫各模組的 init
  util/                 FormatCode、Format、Lang、Variable、Common、ItemStackFactory 對應
  settings/             Config、GameMaps、lang zh_TW
  event/                GameEvents（playerDied、gunFired）
  player/               TeamEnum、MemberManager、PlayerDeathHandler、LobbyInventory、MarkerUtils
  world/                MapRegister、WorldSetup
  core/                 GameRoom、GameModeEnum、IGameMode、GameModeRegistry、LoadoutManager
  core/phase/           IPhaseHandler、PhaseManager、BlankPhaseHandler
  core/phase/bombplant/ Idle、PreRoundStart、Buying、Action、C4Planted、RoundEnd、Gameover
  core/phase/deathmatch/ Idle、PreStart、Action、Gameover
  core/mode/bombplant/  BombPlantMode、BombPlantConfig、EconomyManager、EquipmentPointManager
  core/mode/deathmatch/ DeathmatchMode、Config、Loadout、Spawn、State、ThrowableRestock
  core/c4/              C4Manager、C4StateEnum、IC4StateHandler、states/{Idle,Planting,Planted,Dropped}
  combat/               InvincibilitySystem、ItemManager、explosion/、area_effect/
  combat/weapon/        WeaponEnum、WeaponTypes、actors/、components/、config/、systems/{gun,bullet,grenade}
  ui/                   hud/{drivers,state,views,components}、hotbar/、media/Sound、form/{common,lobby,shop}
  command/              CommandRegistry、handlers/Rooms
src/xbf/xray/           隊伍透視（另行實作，遊戲模組只需呼叫其公開 API）
```

- TS 檔案 `a/b/Foo.ts` 對應 `src/xbf/game/a/b/Foo.h/.cpp`（目錄依上表）。類別名稱保持一致；TS 的 static class 可改為 namespace + 自由函式或保持 static class。
- 以 `PlayerId`（`xbf::idOf(player)`）為 key 存玩家狀態，**不要**長期保存 `Player*`；需要時用 `xbf::findPlayer(id)` 取回（可能為 nullptr）。實體同理用 `ActorId` / `findActor`。
- Script 用 `player.name` 當 key 的地方（Variable store、lastDamage 等），C++ 用 `xbf::nameOf(player)`。
- 標頭使用 `#pragma once`，引用路徑用 `"xbf/..."`。C++20，不使用例外（`set_exceptions("none")`），不要 `throw`/`try`。原版 `try/catch` 吞錯的地方，改成事前檢查（例如 `isValid`）。

## Script API → 平台層對照

| Script API | C++ |
|---|---|
| `system.run/runTimeout/runInterval/clearRun/currentTick` | `xbf::scheduler().run/runTimeout/runInterval/clearRun/currentTick()`（語意相同：run = 下一 tick；runInterval 第一次在 period 後） |
| `system.waitTicks(n)`（async） | 用 `runTimeout` 改寫成回呼 |
| `world.beforeEvents.itemUse`（可取消） | `xbf::events::itemUse()`，設定 `ev.cancel = true` |
| `afterEvents.itemReleaseUse / itemStopUse / itemCompleteUse` | `events::itemReleaseUse() / itemStopUse() / itemCompleteUse()` |
| `afterEvents.playerSpawn`（initialSpawn） / 非 initial | `events::playerJoin()` / `events::playerRespawn()` |
| `beforeEvents.playerLeave` / `afterEvents.playerLeave` | `events::playerLeave()`（player 仍有效；after 語意用 `scheduler().run` 延後並只用 id/name） |
| `afterEvents.entityDie`（玩家） | `events::playerDie()`（killer 可能為 nullptr） |
| `afterEvents.entityHurt` | `events::actorHurt()` |
| `afterEvents.entityHitEntity`（玩家近戰） | `events::playerAttack()` |
| `afterEvents.entitySpawn` / `beforeEvents.entityRemove` | `events::actorSpawn()` / `events::actorRemoved()`（每 tick 末輪詢偵測） |
| `afterEvents.playerHotbarSelectedSlotChange` | `events::hotbarSlotChange()` |
| `afterEvents.dataDrivenEntityTrigger`（`property:state.reload.*`） | `events::watchPlayerProperty("player:state.reload")` + `events::playerPropertyChange()`（偵測屬性值變為 `pre_reload` / `fail`） |
| `afterEvents.projectileHitBlock` | `events::setProjectileHitBlockHandler(fn)`（回傳 true = 已處理、跳過原版 stick） |
| `afterEvents.worldLoad` | `events::worldLoad()` |
| `world.getAllPlayers()` | `xbf::allPlayers()` |
| `entity.getProperty/setProperty`（原生屬性） | `xbf::getProperty*/setProperty` |
| `entity/ItemStack.get/setDynamicProperty` | 實體：`xbf::getDynamic/setDynamic(ActorId, key)`；ItemStack：`xbf::getItemData/setItemData` |
| `player.onScreenDisplay.setActionBar/setTitle` | `xbf::setActionBar` / `xbf::setTitle` |
| `player.sendMessage` / `world.sendMessage` | `xbf::sendMessage`（world = 對 `allPlayers()` 逐一發送） |
| `player.playSound/stopSound`、`dimension.playSound` | `xbf::playSound/stopSound/playSoundAt` |
| `dimension.spawnParticle`、`player.spawnParticle` | `xbf::spawnParticle/spawnParticleFor`（MolangVariableMap → `MolangFloats`；RGBA 變數展開為 `.r/.g/.b/.a`） |
| `dimension.getBlockFromRay / getEntitiesFromRay` | `xbf::getBlockFromRay / getEntitiesFromRay` |
| `dimension.getEntities({type/location/maxDistance})` | `xbf::actorsOfType / actorsNear` |
| `dimension.spawnEntity`、`entity.remove()` | `xbf::spawnEntity`、`xbf::removeEntity` |
| `entity.teleport / setRotation / getRotation / location / getHeadLocation / getViewDirection` | `xbf::teleport / setRotation / rotation / location / headLocation / viewDirection` |
| `getComponent('health')` | `xbf::currentHealth / setHealth / resetHealthToMax / maxHealth` |
| `getComponent('movement')` | `xbf::movementSpeed / defaultMovementSpeed / setMovementSpeed` |
| `player.applyDamage` / `kill` | `xbf::applyDamage` / `xbf::kill` |
| `addEffect('name', ticks, {amplifier, showParticles})` | `xbf::addEffect(actor, "name", ticks, amp, showParticles)` |
| `setGameMode` | `xbf::setGameMode` |
| `resetLevel / addLevels / addExperience / getTotalXp / level` | `xbf::resetLevel / addLevels / addExperience / totalXp / levelOf` |
| `inputPermissions.setPermissionCategory(LateralMovement, v)` | `xbf::setInputPermission(player, "lateral_movement", v)` |
| `camera.fade / setCamera`、`onScreenDisplay.setHudVisibility(hide, [...])` | `xbf::cameraFade / setCameraPreset / hideHudElements` |
| `camerashake add` | `xbf::cameraShake` |
| `getComponent('inventory').container` | `xbf::getSlot/setSlot/clearSlot/clearInventory/findItem/inventorySize` |
| `getComponent('equippable').setEquipment(Head...)` | `xbf::setArmor` |
| `new ItemStack(id, n)` + `nameTag/setLore/keepOnDeath/lockMode` | `xbf::makeItem(ItemSpec{...})` |
| `runCommand('...')` | `xbf::runCommand("...")`（以主控台身分；`@s` 要換成 `xbf::target(player)`） |
| `world.scoreboard` sidebar | `xbf::setSidebar(title, lines) / clearSidebar()` |
| `world.getDefaultSpawnLocation()` | `xbf::defaultSpawnLocation()` |
| `player.addTag/hasTag/removeTag` | `xbf::addTag/hasTag/removeTag` |
| `player.isSneaking` | `xbf::isSneaking` |
| Forms `ActionFormData` | `ll::form::SimpleForm`（見 ll-api-framework.md） |
| `@minecraft/math` Vector3Utils | `xbf::math::*`（`src/xbf/api/Math.h`） |
| `Math.random()` / `Math.round` | `xbf::math::random()` / `xbf::math::jsRound()` |

`player.getItemCooldown/startItemCooldown`：如原版有使用，自行以 tick 時間戳在 C++ 端模擬，或用 `runCommand`；在註解說明。

## 建置與提交

```bash
cd D:/MELON/Projects/MCBE/XBlockFire/leviLamina
export PATH="/c/Users/xigma0512/llvm22/bin:$PATH"
xmake -y            # 必須輸出 build ok
```

- 每個階段完成且建置通過後提交一次。提交訊息格式（參考原專案 git log）：`type(scope): 中文描述`，可附條列 body，最後一行必須是
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`。type 用 feat/fix/refactor/docs/chore。
- 不要提交 `build/`、`bin/`、`.xmake/`（已在 .gitignore）。
- `/W4` 警告可接受，但不要有錯誤；新增 `.cpp` 會被 `src/**.cpp` 自動納入。
