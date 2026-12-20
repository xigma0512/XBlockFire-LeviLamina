# XBlockFire（LeviLamina 版）

XBlockFire 槍戰模組的 LeviLamina 原生 C++ 插件版本，從原本的 Script API 附加元件（`../scripts_addon`）完整移植，並新增「隊伍透視」功能。

- 目標版本：LeviLamina 26.60.14 / BDS 26.60
- 遊戲模式：BombPlant（爆破）、Deathmatch（團隊死鬥）
- 移植對照：`docs/port-map.md`；移植約定：`docs/PORTING.md`；行為規格：`docs/port-spec/`

## 目錄

```
src/xbf/XBlockFire.*     插件進入點（load / enable / disable）
src/xbf/api/             平台抽象層：Script API 對應的排程、事件 hook、封包、物品、實體、射線、側邊欄
src/xbf/game/            遊戲邏輯（武器、手榴彈、C4、經濟/裝備、遊戲階段、模式、HUD、表單、指令）
src/xbf/xray/            隊伍透視
packs/behavior_pack/     行為包（已移除腳本模組，其餘與原版相同）
packs/resource_pack/     資源包（新增透視材質、渲染控制器與 player.entity.json）
scripts/deploy.sh        部署到本機 BDS
```

## 隊伍透視

玩家可以隔著方塊看到**自己隊友**的半透明輪廓（防守方藍色、進攻方橘色），敵方完全看不到。

原理：伺服器每 2 tick 從每位觀看者的眼睛對每位存活隊友的頭、胸、腳做射線檢測。若隊友被完全遮擋，就**只對該觀看者**送出 `SetActorDataPacket`，把該隊友的 `MarkVariant` 設成隊伍顏色編號；隊友可見時再設回 0。
伺服器端真正的 `MarkVariant` 永遠是 0，所以敵方客戶端不會收到標記。資源包的 `controller.render.player.xbf_xray` 在 `query.mark_variant > 0` 時，用 `depthFunc: Always`、不寫入深度的材質疊畫一層隊伍色輪廓。

設定檔：`mods/xblockfire/config/xray.json`

| 欄位 | 預設 | 說明 |
|---|---|---|
| `enabled` | `true` | 開關 |
| `mode` | `"los"` | `los`：伺服器判斷遮擋，只在被擋住時顯示（建議）。`greater`：一律標記，由客戶端 `depthFunc: Greater` 只畫被遮住的部分（取決於客戶端是否支援）。`always`：一律疊畫 |
| `updateInterval` | `2` | 遮擋檢測間隔（tick） |
| `refreshInterval` | `20` | 重送標記的間隔（tick），用於處理隊友重新進入視距時被重置的情形 |
| `maxDistance` | `160` | 超過此距離的隊友不標記 |

## 建置

需要 xmake、clang-cl（LLVM 22，與 LeviLamina 官方 CI 相同；舊版 clang 會編不過 LeviLamina 本身）與 MSVC。

```bash
export PATH="/c/Users/xigma0512/llvm22/bin:$PATH"
xmake -y
```

輸出在 `bin/xblockfire/`。

## 部署

```bash
WORLD_SRC=<解壓後的 xblockfire.mcworld 目錄> scripts/deploy.sh [伺服器目錄]
```

這個腳本會做以下事情：

- 把世界複製到 `worlds/xblockfire`（只在世界不存在時複製）。
- 把行為包與資源包安裝到世界內。
- 修改 `server.properties`：`level-name=xblockfire`、`texturepack-required=true`。
- 把插件複製到 `mods/xblockfire`（舊版 LeviLamina 為 `plugins/xblockfire`）。

## 指令

| 指令 | 權限 | 說明 |
|---|---|---|
| `/xblockfire:select_team <team>` | 所有人 | 選擇隊伍 |
| `/xblockfire:admin.select_team <player> <team>` | 管理員 | 指定玩家隊伍 |
| `/xblockfire:setting.gamemode <mode>` | 管理員 | 設定遊戲模式 |
| `/xblockfire:setting.gamemap <map>` | 管理員 | 設定地圖 |
| `/xblockfire:forcestart` | 管理員 | 強制開始 |

大廳指南針（Game Menu）與羽毛（商店）的操作和原版相同。
