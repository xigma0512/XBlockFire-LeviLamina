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
packs/resource_pack/     資源包（新增透視/描邊材質、渲染控制器、player.entity.json 與頂部計分列）
scripts/deploy.sh        部署到本機 BDS
```

## 隊伍透視與描邊

不論在哪一隊，**隊友永遠顯示為綠色**，敵方看不到：

- 隊友被方塊完全擋住：綠色半透明輪廓，隔著牆也看得到。
- 隊友沒被擋住：綠色描邊（外框）。
- 進攻方另外可以隔著牆看到 C4（安裝後與掉落在地上都會顯示）。

原理：伺服器每 2 tick 從每位觀看者的眼睛對每位存活隊友的頭、胸、腳做射線檢測，**只對該觀看者**送出 `SetActorDataPacket` 設定隊友的 `MarkVariant`（1 = 被遮擋、2 = 可見）。伺服器端真正的 `MarkVariant` 永遠是 0，所以敵方客戶端不會收到。資源包依標記值選擇渲染方式：

- `controller.render.player.xbf_xray`（標記 1）：`depthFunc: Always`、不寫入深度的材質，疊畫綠色輪廓。
- `controller.render.player.xbf_outline`（標記 2）：`geometry.xbf_outline` 是放大過的玩家骨架（骨頭名稱與原版相同，所以會跟著動作擺動），用 `InvertCulling` 只畫背面，形成外框。
- C4 實體：`controller.render.xbf_c4_xray`（標記 1）以 `depthFunc: Always` 加橘色疊色顯示。

設定檔：`mods/xblockfire/config/xray.json`

| 欄位 | 預設 | 說明 |
|---|---|---|
| `enabled` | `true` | 開關 |
| `mode` | `"los"` | `los`：伺服器判斷遮擋，被擋住顯示輪廓、看得到顯示描邊（建議）。`always`：一律疊畫輪廓 |
| `outline` | `true` | `los` 模式下是否顯示看得到的隊友描邊 |
| `updateInterval` | `2` | 遮擋檢測間隔（tick） |
| `refreshInterval` | `20` | 重送標記的間隔（tick），用於處理隊友重新進入視距時被重置的情形 |
| `maxDistance` | `160` | 超過此距離不標記 |

## 低延遲射擊

- 開火時伺服器在同一個 tick 內完成射線判定、傷害、彈道與鏡頭晃動（原本沿用 Script API 的 `system.run` 會延後 1 tick）。
- 客戶端預測：每次按下扳機（AWP 為放開）的第一發，槍聲與手臂後座由開槍者自己的客戶端立即播放，不等伺服器；全自動的後續槍聲由伺服器依 tick 精準送出。AWP（放開才開火）與手槍（glock17、deagle）不預測，槍聲由伺服器送出：手槍連點每一下都落在射速冷卻的邊界，伺服器無法確定客戶端是否已預測，會造成重複或無聲。伺服器每 tick 同步 `player:predict_gun`（目前按下會開火的槍，否則 `none`；換彈、沒子彈、舉槍中、射速冷卻中都是 `none`），客戶端在按下的那一刻依它決定是否預測，按住扳機等狀態結束不會預測（伺服器也不會開火）。
- 伺服器依每 tick 的紀錄與玩家延遲判斷客戶端按下時看到的狀態，只有確定客戶端已預測時才不把槍聲送給開槍者；狀態剛切換的邊界由伺服器補送，最差是重複一聲，不會無聲。

設定檔：`mods/xblockfire/config/weapon.json`

| 欄位 | 預設 | 說明 |
|---|---|---|
| `clientPredictedFire` | `true` | `false` 時恢復由伺服器送出所有槍聲 |
| `knife.damage` | `13` | 刀每下傷害（套用護甲前；玩家 40 血） |
| `knife.range` | `1.5` | 攻擊距離（從眼睛到對方碰撞箱，格） |
| `knife.attacksPerSecond` | `3.0` | 按住右鍵時每秒攻擊次數 |
| `knife.moveSpeed` | `0.13` | 拿刀時移動速度（槍為 0.09–0.12） |

## 近戰（刀）

- 快捷欄第 3 格（slot 2）固定是刀 `xblockfire:knife`，取代原本的石劍／獄髓劍，兩種模式都有。
- 按右鍵攻擊面前 `knife.range` 內最近的敵人（碰撞箱放寬 0.25 格，隔牆打不到、不傷隊友），按住會以每秒 3 下持續攻擊。預設 13 傷害：無甲或輕甲 4 刀、重甲 5 刀，約 1～1.33 秒擊殺。
- 揮刀動作由每個客戶端依「正在使用刀」立即播放；命中／揮空音效由伺服器送出。左鍵仍是原生攻擊。

## 換彈

- 拿槍按丟棄鍵 Q 換彈（取代原本的蹲下＋攻擊）。伺服器攔截 `Player::drop`，不生成掉落物，在同一個封包處理完後把槍放回格子並開始換彈；換彈中按 Q 不會重新開始換彈。
- Bedrock 不會把 R 鍵等任意按鍵傳給伺服器，所以用 Q 代替。
- 為了讓客戶端送出丟棄，槍枝不鎖定在格子；伺服器每 tick 把被移走的槍放回主武器（0）/副武器（1）格。
- 開鏡或連射中按 Q：立刻停止射擊、取消已上膛的 AWP 射擊並結束使用，接著換彈。

## 死亡掉落

- 槍：只掉一把（主武器優先，否則副武器），顯示為 `xblockfire:dropped_gun`（`xblockfire:gun_index` 選模型），平放不旋轉、朝向死者面向，攻擊它即可拾取，彈匣與備彈保留；同格已有槍時互換。拾取的槍只放在快捷欄，下次套用裝備（下一回合、死鬥重生、商店）時會被裝備取代。
- 投擲物：原生掉落物，靠近時若還帶得下（商店每種上限與總數 4；死鬥每種 1）自動撿到該投擲物的固定格。
- 爆破模式留到下一回合開始；死鬥 30 秒後消失；遊戲結束、換模式或地圖時清除。

## 頂部計分列

比賽中畫面上方顯示：左邊永遠是自己的隊伍（綠色），右邊是敵方（紅色），各自標示進攻方／防守方、比分與存活點數（亮色存活、灰色陣亡），中間是回合時間（最後 15 秒與 C4 安裝後轉紅，C4 安裝後下方顯示 C4 圖示），回合結果等通知顯示在計分列下方。

伺服器把資料以固定格式（`xbfhud:` 開頭）放在標題送出，由資源包 `ui/hud_screen.json` 的 `xbf_top_bar` 解析繪製，格式見 `src/xbf/game/ui/hud/components/TopBar.h`。

`ui/hud_screen.json` 以 26.60 原版為基礎，保留原本的客製化（聊天欄位置、標題樣式等）。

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
| `/xblockfire:bot.add <attacker\|defender> [數量]` | 管理員 | 在執行者位置（主控台則為世界出生點）新增測試機器人，一次最多 16 個 |
| `/xblockfire:bot.remove <名稱>` | 管理員 | 移除指定機器人 |
| `/xblockfire:bot.clear` | 管理員 | 移除所有機器人 |
| `/xblockfire:bot.list` | 管理員 | 列出機器人與所屬隊伍 |

## 大廳選單

手持大廳指南針右鍵開啟，和商店共用同一套分頁版面：

- 分頁：隊伍 / 地圖 / 模式，管理員另有「管理」與「機器人」。
- 每個按鈕都有圖示，目前選擇會標示「目前」，上方說明欄顯示目前狀態（隊伍人數、地圖說明、模式）。
- 操作完會自動回到同一分頁並更新狀態；強制開始則關閉選單。
- 管理分頁可直接點玩家調整隊伍（子頁面有返回鍵）。
- 機器人分頁可新增進攻／防守機器人、點機器人移除、或全部移除。

## 測試機器人

機器人是 LeviLamina 的 `SimulatedPlayer`，對遊戲來說就是一般玩家：會加入隊伍、顯示在計分板、可被傷害與擊殺、隊友透視看得到。它們沒有任何行為，死亡 1 秒後自動重生（比賽中會和玩家一樣維持觀戰直到下一回合；大廳中會恢復成可被擊殺的冒險模式）。模組停用或伺服器關閉時會自動移除。

羽毛（商店）的操作和原版相同。
