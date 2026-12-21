# 移植對照表（TS → C++）

[← 回到移植資料](README.md)

`scripts_addon/scripts/**` 每個 .ts 檔對應的 `leviLamina/src/xbf/**` C++ 檔案（`test*` 不移植）。

| TS 檔案 | C++ 檔案 |
|---|---|
| `command/CommandRegistry.ts` | `game/command/CommandRegistry.h/cpp` |
| `command/handlers/Rooms.ts` | `game/command/handlers/Rooms.h/cpp` |
| `event/EventEmitter.ts` | `game/event/GameEvents.h`<br>`game/event/GameEvents.cpp`<br>`api/Signal.h` |
| `event/GameEvent.ts` | `game/event/GameEvents.h` |
| `main.ts` | `XBlockFire.cpp`<br>game/Game.cpp (init order) |
| `modules/combat/InvincibilitySystem.ts` | `game/combat/InvincibilitySystem.h/cpp` |
| `modules/combat/ItemManager.ts` | 已移除：由 `game/combat/TeamArmor.h/cpp` 取代（直接產生染色皮革甲，不再需要存放裝甲的箱子） |
| `modules/combat/area_effect/AreaEffectSystem.ts` | `game/combat/area_effect/AreaEffectSystem.h/cpp` |
| `modules/combat/explosion/ExplosionDamage.ts` | `game/combat/explosion/ExplosionDamage.h` |
| `modules/combat/explosion/ExplosionSystem.ts` | `game/combat/explosion/ExplosionSystem.h/cpp` |
| `modules/combat/index.ts` | game/combat/Combat.cpp (init)<br>`game/Game.cpp` |
| `modules/combat/weapon/BulletCombat.d.ts` | `game/combat/weapon/WeaponTypes.h` |
| `modules/combat/weapon/WeaponEnum.ts` | `game/combat/weapon/WeaponEnum.h` |
| `modules/combat/weapon/WeaponTypes.d.ts` | `game/combat/weapon/WeaponTypes.h` |
| `modules/combat/weapon/actors/Actor.ts` | `game/combat/weapon/actors/Actor.h/cpp` |
| `modules/combat/weapon/actors/ActorTypeTables.ts` | `game/combat/weapon/actors/ActorTypeTables.h/cpp` |
| `modules/combat/weapon/actors/entity/grenade/Flashbang.ts` | `game/combat/weapon/systems/grenade/handlers/Flashbang.h/cpp` |
| `modules/combat/weapon/actors/entity/grenade/Fragmentation.ts` | `game/combat/weapon/systems/grenade/handlers/Fragmentation.h/cpp` |
| `modules/combat/weapon/actors/entity/grenade/IncendiaryGrenade.ts` | `game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h/cpp` |
| `modules/combat/weapon/actors/entity/grenade/SmokeGrenade.ts` | `game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h/cpp` |
| `modules/combat/weapon/actors/item/AK47.ts` | `game/combat/weapon/actors/item/GunActors.h/.cpp` |
| `modules/combat/weapon/actors/item/AWP.ts` | `game/combat/weapon/actors/item/GunActors.h/.cpp` |
| `modules/combat/weapon/actors/item/Deagle.ts` | `game/combat/weapon/actors/item/GunActors.h/.cpp` |
| `modules/combat/weapon/actors/item/Glock17.ts` | `game/combat/weapon/actors/item/GunActors.h/.cpp` |
| `modules/combat/weapon/actors/item/GunActor.ts` | `game/combat/weapon/actors/item/GunActor.h/cpp` |
| `modules/combat/weapon/actors/item/M4A4.ts` | `game/combat/weapon/actors/item/GunActors.h/.cpp` |
| `modules/combat/weapon/actors/item/P90.ts` | `game/combat/weapon/actors/item/GunActors.h/.cpp` |
| `modules/combat/weapon/actors/item/SG200.ts` | `game/combat/weapon/actors/item/GunActors.h/.cpp` |
| `modules/combat/weapon/components/Component.ts` | `game/combat/weapon/components/Component.h` |
| `modules/combat/weapon/components/EntityComponent.ts` | `game/combat/weapon/components/EntityComponent.h` |
| `modules/combat/weapon/components/GrenadeComponent.ts` | `game/combat/weapon/components/GrenadeComponent.h` |
| `modules/combat/weapon/components/ItemComponent.ts` | `game/combat/weapon/components/ItemComponent.h` |
| `modules/combat/weapon/components/ItemWeightComponent.ts` | `game/combat/weapon/components/ItemWeightComponent.h` |
| `modules/combat/weapon/components/ProjectileReboundComponent.ts` | `game/combat/weapon/components/ProjectileReboundComponent.h` |
| `modules/combat/weapon/components/gun/GunComponent.ts` | `game/combat/weapon/components/gun/GunComponent.h` |
| `modules/combat/weapon/components/gun/GunDamageComponent.ts` | `game/combat/weapon/components/gun/GunDamageComponent.h` |
| `modules/combat/weapon/components/gun/GunFireComponent.ts` | `game/combat/weapon/components/gun/GunFireComponent.h` |
| `modules/combat/weapon/components/gun/GunMagazineComponent.ts` | `game/combat/weapon/components/gun/GunMagazineComponent.h` |
| `modules/combat/weapon/components/gun/GunOffsetComponent.ts` | `game/combat/weapon/components/gun/GunOffsetComponent.h` |
| `modules/combat/weapon/components/gun/GunRaiseComponent.ts` | `game/combat/weapon/components/gun/GunRaiseComponent.h` |
| `modules/combat/weapon/components/gun/GunRecoilComponent.ts` | `game/combat/weapon/components/gun/GunRecoilComponent.h` |
| `modules/combat/weapon/components/gun/GunReloadComponent.ts` | `game/combat/weapon/components/gun/GunReloadComponent.h` |
| `modules/combat/weapon/config/gun/GunConfigType.ts` | `game/combat/weapon/config/gun/GunConfigType.h` |
| `modules/combat/weapon/config/gun/GunConfigs.ts` | `game/combat/weapon/config/gun/GunConfigs.h/cpp` |
| `modules/combat/weapon/systems/ActorManager.ts` | `game/combat/weapon/systems/ActorManager.h/cpp` |
| `modules/combat/weapon/systems/bullet/BulletAnimation.ts` | `game/combat/weapon/systems/bullet/BulletAnimation.h/cpp` |
| `modules/combat/weapon/systems/bullet/BulletDamage.ts` | `game/combat/weapon/systems/bullet/BulletDamage.h/cpp` |
| `modules/combat/weapon/systems/bullet/BulletSystem.ts` | `game/combat/weapon/systems/bullet/BulletSystem.h/cpp` |
| `modules/combat/weapon/systems/bullet/OffsetCaculator.ts` | `game/combat/weapon/systems/bullet/OffsetCaculator.h` |
| `modules/combat/weapon/systems/grenade/FlashbangBlind.ts` | `game/combat/weapon/systems/grenade/FlashbangBlind.h` |
| `modules/combat/weapon/systems/grenade/GrenadeBounce.ts` | `game/combat/weapon/systems/grenade/GrenadeBounce.h/cpp` |
| `modules/combat/weapon/systems/grenade/GrenadeRegistry.ts` | `game/combat/weapon/systems/grenade/GrenadeRegistry.h/cpp` |
| `modules/combat/weapon/systems/grenade/GrenadeSystem.ts` | `game/combat/weapon/systems/grenade/GrenadeSystem.h/cpp` |
| `modules/combat/weapon/systems/grenade/handlers/Flashbang.ts` | `game/combat/weapon/systems/grenade/handlers/Flashbang.h/cpp` |
| `modules/combat/weapon/systems/grenade/handlers/Fragmentation.ts` | `game/combat/weapon/systems/grenade/handlers/Fragmentation.h/cpp` |
| `modules/combat/weapon/systems/grenade/handlers/GrenadeHandler.ts` | `game/combat/weapon/systems/grenade/handlers/GrenadeHandler.h/cpp` |
| `modules/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.ts` | `game/combat/weapon/systems/grenade/handlers/IncendiaryGrenade.h/cpp` |
| `modules/combat/weapon/systems/grenade/handlers/SmokeGrenade.ts` | `game/combat/weapon/systems/grenade/handlers/SmokeGrenade.h/cpp` |
| `modules/combat/weapon/systems/gun/GunAnimations.ts` | `game/combat/weapon/systems/gun/GunAnimations.h/cpp` |
| `modules/combat/weapon/systems/gun/GunFireSystem.ts` | `game/combat/weapon/systems/gun/GunFireSystem.h/cpp` |
| `modules/combat/weapon/systems/gun/GunOffsetSystem.ts` | `game/combat/weapon/systems/gun/GunOffsetSystem.h/cpp` |
| `modules/combat/weapon/systems/gun/GunRaiseSystem.ts` | `game/combat/weapon/systems/gun/GunRaiseSystem.h/cpp` |
| `modules/combat/weapon/systems/gun/GunReloadSystem.ts` | `game/combat/weapon/systems/gun/GunReloadSystem.h/cpp` |
| `modules/combat/weapon/systems/gun/GunRuntimeState.ts` | `game/combat/weapon/systems/gun/GunRuntimeState.h/cpp` |
| `modules/combat/weapon/systems/gun/GunWeight.ts` | `game/combat/weapon/systems/gun/GunWeight.h/cpp` |
| `modules/core/GameModeEnum.ts` | `game/core/GameModeEnum.h` |
| `modules/core/GameRoom.ts` | `game/core/GameRoom.h/cpp` |
| `modules/core/LoadoutManager.ts` | `game/core/LoadoutManager.h/cpp` |
| `modules/core/c4state/C4Manager.ts` | `game/core/c4/C4Manager.h/cpp` |
| `modules/core/c4state/C4StateEnum.ts` | `game/core/c4/C4StateEnum.h` |
| `modules/core/c4state/IC4StateHandler.d.ts` | `game/core/c4/IC4StateHandler.h` |
| `modules/core/c4state/states/Dropped.ts` | `game/core/c4/states/Dropped.h/cpp` |
| `modules/core/c4state/states/Idle.ts` | `game/core/c4/states/Idle.h/cpp` |
| `modules/core/c4state/states/Planted.ts` | `game/core/c4/states/Planted.h/cpp` |
| `modules/core/c4state/states/Planting.ts` | `game/core/c4/states/Planting.h/cpp` |
| `modules/core/gamemodes/BombPlant/BombPlantConfig.ts` | `game/core/mode/bombplant/BombPlantConfig.h` |
| `modules/core/gamemodes/BombPlant/BombPlantMode.ts` | `game/core/mode/bombplant/BombPlantMode.h/cpp` |
| `modules/core/gamemodes/BombPlant/EconomyManager.ts` | `game/core/mode/bombplant/EconomyManager.h/cpp` |
| `modules/core/gamemodes/BombPlant/EquipmentPointManager.ts` | `game/core/mode/bombplant/EquipmentPointManager.h/cpp` |
| `modules/core/gamemodes/Deathmatch/DeathmatchConfig.ts` | `game/core/mode/deathmatch/DeathmatchConfig.h` |
| `modules/core/gamemodes/Deathmatch/DeathmatchLoadout.ts` | `game/core/mode/deathmatch/DeathmatchLoadout.h/cpp` |
| `modules/core/gamemodes/Deathmatch/DeathmatchMode.ts` | `game/core/mode/deathmatch/DeathmatchMode.h/cpp` |
| `modules/core/gamemodes/Deathmatch/DeathmatchSpawn.ts` | `game/core/mode/deathmatch/DeathmatchSpawn.h/cpp` |
| `modules/core/gamemodes/Deathmatch/DeathmatchState.ts` | `game/core/mode/deathmatch/DeathmatchState.h/cpp` |
| `modules/core/gamemodes/Deathmatch/DeathmatchThrowableRestock.ts` | `game/core/mode/deathmatch/DeathmatchThrowableRestock.h/cpp` |
| `modules/core/gamemodes/GameModeRegistry.ts` | `game/core/GameModeRegistry.h/.cpp`<br>registration in game/Game.cpp |
| `modules/core/gamemodes/IGameMode.d.ts` | `game/core/IGameMode.h` |
| `modules/core/gamephase/BlankPhaseHandler.ts` | `game/core/phase/BlankPhaseHandler.h/.cpp` |
| `modules/core/gamephase/IPhaseHandler.d.ts` | `game/core/phase/IPhaseHandler.h` |
| `modules/core/gamephase/PhaseManager.ts` | `game/core/phase/PhaseManager.h/cpp` |
| `modules/core/gamephase/bombplant/Action.ts` | `game/core/phase/bombplant/Action.h/cpp` |
| `modules/core/gamephase/bombplant/BombPlantPhaseEnum.ts` | `game/core/phase/bombplant/BombPlantPhaseEnum.h` |
| `modules/core/gamephase/bombplant/Buying.ts` | `game/core/phase/bombplant/Buying.h/cpp` |
| `modules/core/gamephase/bombplant/C4Planted.ts` | `game/core/phase/bombplant/C4Planted.h/cpp` |
| `modules/core/gamephase/bombplant/Gameover.ts` | `game/core/phase/bombplant/Gameover.h/cpp` |
| `modules/core/gamephase/bombplant/Idle.ts` | `game/core/phase/bombplant/Idle.h/cpp` |
| `modules/core/gamephase/bombplant/PreRoundStart.ts` | `game/core/phase/bombplant/PreRoundStart.h/cpp` |
| `modules/core/gamephase/bombplant/RoundEnd.ts` | `game/core/phase/bombplant/RoundEnd.h/cpp` |
| `modules/core/gamephase/deathmatch/Action.ts` | `game/core/phase/deathmatch/Action.h/cpp` |
| `modules/core/gamephase/deathmatch/DeathmatchPhaseEnum.ts` | `game/core/phase/deathmatch/DeathmatchPhaseEnum.h` |
| `modules/core/gamephase/deathmatch/Gameover.ts` | `game/core/phase/deathmatch/Gameover.h/cpp` |
| `modules/core/gamephase/deathmatch/Idle.ts` | `game/core/phase/deathmatch/Idle.h/cpp` |
| `modules/core/gamephase/deathmatch/PreStart.ts` | `game/core/phase/deathmatch/PreStart.h/cpp` |
| `modules/core/index.ts` | (empty file) game/Game.cpp registers modes + core inits |
| `modules/player/AlliesMarker.ts` | 已移除：隊友粒子與掉落 C4 上方的箭頭皆由 `src/xbf/xray`（隊友描邊／透視、進攻方 C4 透視）取代 |
| `modules/player/LobbyInventory.ts` | `game/player/LobbyInventory.h/cpp` |
| `modules/player/MemberManager.ts` | `game/player/MemberManager.h/cpp` |
| `modules/player/PlayerDeathHandler.ts` | `game/player/PlayerDeathHandler.h/cpp` |
| `modules/player/TeamEnum.ts` | `game/player/TeamEnum.h` |
| `modules/player/index.ts` | game/Game.cpp (PlayerDeathHandler::init) |
| `modules/world/MapRegister.ts` | `game/world/MapRegister.h/cpp` |
| `modules/world/WorldSetup.ts` | `game/world/WorldSetup.h/cpp` |
| `modules/world/index.ts` | game/Game.cpp (WorldSetup::init) |
| `settings/config.ts` | `game/settings/Config.h` |
| `settings/game_maps.ts` | `game/settings/GameMaps.h/.cpp` |
| `settings/lang/zh_TW.ts` | `game/settings/lang/zh_TW.h/cpp` |
| `types/GameMap.d.ts` | `game/settings/GameMaps.h` |
| `types/Language.d.ts` | game/util/Lang.h (plain string key) |
| `ui/InGameHud.d.ts` | `game/ui/InGameHud.h` |
| `ui/form/common/TabbedActionForm.ts` | `game/ui/form/common/TabbedActionForm.h` |
| `ui/form/lobby/LobbyMenu.ts` | `game/ui/form/lobby/LobbyMenu.h/cpp` |
| `ui/form/lobby/LobbyMenuListener.ts` | `game/ui/form/lobby/LobbyMenuListener.h/cpp` |
| `ui/form/shop/BombPlantShop.ts` | `game/ui/form/shop/BombPlantShop.h/cpp` |
| `ui/form/shop/DeathmatchShop.ts` | `game/ui/form/shop/DeathmatchShop.h/cpp` |
| `ui/form/shop/ShopCatalog.ts` | `game/ui/form/shop/ShopCatalog.h/cpp` |
| `ui/form/shop/ShopListener.ts` | `game/ui/form/shop/ShopListener.h/cpp` |
| `ui/form/shop/ShopTypes.d.ts` | `game/ui/form/shop/ShopTypes.h` |
| `ui/hotbar/Hotbar.ts` | `game/ui/hotbar/Hotbar.h/cpp` |
| `ui/hud/components/DebugInfo.ts` | `game/ui/hud/components/DebugInfo.h/cpp` |
| `ui/hud/components/MatchScore.ts` | 已移除：由 `game/ui/hud/components/TopBar.h/cpp`（頂部計分列）取代 |
| `ui/hud/components/PlayerList.ts` | `game/ui/hud/components/PlayerList.h/cpp` |
| `ui/hud/components/RoomInfo.ts` | `game/ui/hud/components/RoomInfo.h/cpp` |
| `ui/hud/components/SurvivalIcons.ts` | 已移除：存活人數改由頂部計分列（`TopBar`）顯示 |
| `ui/hud/drivers/HudDriver.ts` | `game/ui/hud/drivers/HudDriver.h/cpp` |
| `ui/hud/state/UiState.ts` | `game/ui/hud/state/UiState.h/cpp` |
| `ui/hud/views/ActionView.ts` | `game/ui/hud/views/ActionView.h/cpp` |
| `ui/hud/views/DeathmatchActionView.ts` | `game/ui/hud/views/DeathmatchActionView.h/cpp` |
| `ui/hud/views/GunFireCooldownView.ts` | `game/ui/hud/views/GunFireCooldownView.h/cpp` |
| `ui/hud/views/WaitingView.ts` | `game/ui/hud/views/WaitingView.h/cpp` |
| `ui/hud/views/WeaponView.ts` | `game/ui/hud/views/WeaponView.h/cpp` |
| `ui/index.ts` | `game/ui/Ui.h/.cpp` |
| `ui/media/Sound.ts` | `game/ui/media/Sound.h/cpp` |
| `utils/FormatCode.ts` | `game/util/FormatCode.h` |
| `utils/ItemStackFactory.ts` | `game/util/ItemStackFactory.h` |
| `utils/Language.ts` | `game/util/Lang.h/.cpp` |
| `utils/Property.ts` | `game/util/Property.h/cpp` |
| `utils/Variable.ts` | `game/util/Variable.h/cpp` |
| `utils/others/Common.ts` | `game/util/Common.h/.cpp` |
| `utils/others/Entity.ts` | `game/util/Entity.h/.cpp` |
| `utils/others/Format.ts` | `game/util/Format.h/.cpp` |
| `utils/others/Performance.ts` | `game/util/Performance.h/.cpp` |

## 移植後新增的模組

沒有對應的 TS 檔案：

| C++ 檔案 | 內容 |
|---|---|
| `xray/TeamXray.h/cpp` | 隊伍透視與 C4 外框 |
| `game/combat/TeamArmor.h/cpp` | 隊伍染色皮革甲 |
| `game/combat/weapon/systems/bullet/LagCompensation.h/cpp`、`LagCalibration.h/cpp` | 延遲補償與平滑時間的測量 |
| `game/combat/weapon/systems/gun/FirePrediction.h/cpp` | 客戶端預測開火 |
| `game/combat/weapon/systems/gun/GunSlotGuard.h/cpp` | 把槍保持在固定格子（Q 換彈） |
| `game/combat/weapon/systems/gun/WeaponSettings.h/cpp` | 設定檔 `weapon.json` |
| `game/combat/weapon/systems/knife/KnifeSystem.h/cpp` | 近戰刀 |
| `game/core/drops/DroppedWeapons.h/cpp` | 死亡掉落 |
| `game/core/stats/MatchStats.h/cpp` | 戰績統計 |
| `game/player/BotManager.h/cpp` | 測試機器人 |
| `game/player/PlayerChat.h/cpp` | 聊天隊伍標示 |
| `game/ui/form/shop/ShopForm.h/cpp` | 單頁商店 |
| `game/ui/form/results/MatchResults.h/cpp` | 比賽結算頁面 |
| `game/ui/hud/components/TopBar.h/cpp` | 頂部計分列 |
| `game/ui/hud/components/KillFeed.h/cpp` | 擊殺訊息 |
| `game/command/handlers/Bots.h/cpp`、`DebugWeapons.h/cpp` | 機器人與測試武器指令 |

## 備註

- 未移植（見[移植原則](README.md#原則)第 2 點）：`AlliesMarker`（由 `src/xbf/xray` 取代）、`PlayerGhostManager`、`scripts/test*`。
- `modules/core/index.ts` 為空檔；模式註冊與 C4 階段 hook 在 `Game.cpp init()`（`registerBombPlantMode()` / `registerDeathmatchMode()`）。
- PORT-FIX：原版第一回合由 Idle 直接進入 Buying，跳過傳送與存活狀態的初始化；現在和其他回合一樣先經過 PreRoundStart。
- PORT-FIX：PreRoundStart 的 `saturation` 延遲效果以 PlayerId 重新取得玩家；空的出生點清單略過傳送；Deathmatch Action 的重生／清除商店物品計時器以 PlayerId 為 key 並於 on_exit／解構時全數清除。
- 平台層新增：`xbf::closeAllForms(Player&)`（`api/Output.h`），對應 `uiManager.closeAllForms`。
