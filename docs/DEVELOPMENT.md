# 開發文件

[← 回到 README](../README.md)

## 環境需求

| 工具 | 說明 |
|---|---|
| [xmake](https://xmake.io/) | 建置系統，會自動下載 LeviLamina 26.60.14 開發套件 |
| clang-cl（LLVM 22） | 與 LeviLamina 官方 CI 相同；舊版 clang 編不過 LeviLamina 本身 |
| MSVC（Visual Studio Build Tools） | 提供 Windows SDK 與標準函式庫 |
| Python 3 | 執行 `scripts/` 的檢查與測試；[資源包產生工具](#資源包產生工具)與完整的檢查另需 Pillow、numpy |
| Git Bash | 執行 `scripts/deploy.sh` |

## 建置

```bash
export PATH="<LLVM 22 安裝目錄>/bin:$PATH"
xmake f -y -p windows -a x64 -m release   # 新的 clone 要先執行一次
xmake -y
```

第一行 `xmake f` 不能省略：xmake 在 Git Bash 中會把平台判斷成 `mingw`，直接執行 `xmake -y` 會失敗。設定會記在 `.xmake/`，之後只要執行 `xmake -y`。

選項 `target_type` 使用預設的 `server` 即可。看到 `build ok` 即完成，輸出在 `bin/xblockfire/`（`xblockfire.dll`、除錯用的 `xblockfire.pdb` 與 `manifest.json`）。

## 部署

先建置並關閉伺服器，再執行：

```bash
# 第一次：伺服器還沒有世界
WORLD_SRC=<Release 的 zip 解壓後的 worlds/xblockfire> scripts/deploy.sh <伺服器目錄>
# 之後：只更新插件與包，不動地圖
scripts/deploy.sh <伺服器目錄>
# 換成新版的地圖
WORLD_SRC=<新版的 worlds/xblockfire> scripts/deploy.sh --update-world <伺服器目錄>
```

省略 `<伺服器目錄>` 時使用腳本內的預設路徑。地圖不在儲存庫中，請從 [Releases](https://github.com/xigma0512/XBlockFire-LeviLamina/releases) 的 zip 取得。腳本會更新：

- **世界**：不存在時由 `WORLD_SRC` 複製。已存在時預設不動；加上 `--update-world` 才會換掉，舊世界改名為 `worlds/xblockfire.backup-<時間>` 保留。
- **插件**：把 `bin/xblockfire/` 的檔案複製到 `mods/xblockfire`（舊版 LeviLamina 為 `plugins/xblockfire`），`config/` 不受影響。
- **行為包與資源包**：安裝到世界內，並覆寫 `world_behavior_packs.json`／`world_resource_packs.json`（世界原本啟用的其他包會被取代）。版本號從各包的 `manifest.json` 讀取。
- **`server.properties`**：設定 `level-name=xblockfire`、`texturepack-required=true`、`transport=nethernet`、`view-distance=12`、`tick-distance=6`、`content-log-console-output-enabled=true`，沒有的欄位會加上。

腳本先檢查建置產物、兩個 `manifest.json`、世界與伺服器是否已關閉，任何一項不符就停止，不改任何東西。接著把新檔案以 `*.deploy-new` 複製到目標旁邊，全部完成才替換；中途失敗或按 Ctrl+C 會還原成原本的樣子。

### 更新行為包或資源包時

客戶端會快取資源包，**內容有改動就必須提高版本號**，否則玩家看到的還是舊版。修改 `packs/<pack>/manifest.json` 的 `header.version` 與 `modules[].version` 即可，部署腳本會自己讀取。

## 專案結構

```
src/xbf/XBlockFire.*        插件進入點（load / enable / disable）
src/xbf/api/                平台抽象層：排程、事件 hook、封包、物品、實體、射線、側邊欄、模擬玩家、效能量測
src/xbf/xray/               隊伍透視
src/xbf/game/              遊戲邏輯（Game.cpp：各模組的初始化與關閉順序）
  combat/                   武器、爆炸、燃燒與煙霧區域、隊伍裝甲、無敵時間（CombatRules.h：需要由 core 提供的比賽規則）
    weapon/config/gun/      槍械數值（GunConfigs.cpp）
    weapon/systems/         gun（開火、換彈、舉槍、狙擊鏡）、bullet（命中、彈道、延遲補償）、grenade、knife
  core/                     遊戲房間、模式（bombplant / deathmatch）、階段、C4、裝備、快捷欄、死亡掉落、地圖輪替、比賽紀錄
    bots/                   讓機器人參與比賽：導航圖、行走、開槍、目標
    players/                進出房間、選隊、死亡處理、測試機器人、奔跑與方塊互動限制
    shop/                   商店目錄（購買規則在各模式的 *ShopRules）
  player/                   隊伍成員、戰績統計、聊天、大廳物品
  ui/                       HUD、頂部計分列、小地圖、擊殺訊息、暫停頁面的戰績、表單（商店、比賽結算、大廳選單、管理員設定）
  command/                  指令
  event/                    遊戲事件（GameEvents.h：死亡、回合與比賽結果、公告、玩家提示等）
  media/                    音效、聊天公告
  world/                    地圖註冊、玩家加入時的 HUD／鏡頭設定
  settings/                 遊戲常數、物品與實體 ID（Ids.h）、地圖、語言
  util/                     格式、語言、屬性等共用工具
packs/behavior_pack/        行為包（原附加包的行為包，已移除腳本模組）
packs/resource_pack/        資源包
tools/rp/                   資源包產生工具
tools/world/                把 Java 地圖搬進遊戲世界的工具
tests/                      自動化測試（fake/：假的 xbf/api）
scripts/deploy.sh           部署到本機 BDS
scripts/check.py            檢查分層、兩邊重複的數值、包的版本與產生的檔案
scripts/smoke_test.py       伺服器煙霧測試
scripts/match_summary.py    比賽紀錄的摘要
scripts/include_graph.py    量測資料夾之間的引用與循環
docs/                       文件
```

`src/xbf/api/` 把 LeviLamina／BDS 的 API 包裝成接近 Script API 的介面（例如 `events::itemUse()`、`scheduler().runInterval()`），`game/` 裡的遊戲規則透過這一層操作遊戲世界；表單、指令與記錄直接使用 LeviLamina。各功能的運作方式見[技術說明](TECHNICAL.md)，可調整的數值見[設定說明](CONFIGURATION.md)。

### 分層

`game/` 內的引用只能由上往下，資料夾之間不可以有循環：

```
ui → command → core → combat → event → player → media → util → settings → api
```

- `core`、`combat`、`player` 不引用 `ui`。要讓畫面知道的事用 `event/GameEvents.h` 的事件送出，`ui/hud/Hud.cpp` 等處訂閱。事件是同步的：`emit()` 回來時，訂閱者都已經執行完。
- `combat` 不引用 `core`。武器要問的比賽規則放在 `combat/CombatRules.h`，由 `core/MatchCombatRules.cpp` 提供。
- `world` 只引用 `settings`、`util` 與 `api`；`Game.cpp` 引用所有模組，`Hud::init()` 必須最先、`Hud::shutdown()` 必須在 `Combat::shutdown()` 之後（原因見 `Hud.h`）。

移動檔案或新增引用後執行 `python scripts/include_graph.py`，引用 `ui` 或出現資料夾循環時結束碼為 1；加上 `-v` 會列出檔案。

### 新增槍械

1. `GunConfigs.cpp` 加一筆數值，`ShopCatalog.cpp` 加一筆商品（商品 id 就是槍的 id）。
2. 行為包 `entities/player.json` 的 `player:predict_gun` 加上槍的 id（只有全自動與霰彈槍這類由客戶端預測第一發的槍需要）。
3. `DebugWeapons.cpp` 的 `DebugWeaponParam` 與 `kNames` 各加一項，順序要相同。
4. 行為包 `items/guns/` 加物品；資源包加圖示、`textures/item_texture.json`、`sounds/sound_definitions.json` 的開槍、換彈、掏槍音效。
5. 模型與動畫：`gen_guns.py`（模型）、`gen_gun_anim.py` 的 `GUNS` 與 `FIRST_PERSON`（第一人稱的大小）、`muzzle_flash.py` 的 `SIZES`（槍口火光的大小，滅音槍不加）、`gen_rp.py` 的 `GUNS`、`gen_sounds.py`，以及 `gen_glyphs.py` 的 `WEAPON_ICONS` 與 `KillFeed.cpp` 的 `kFeedIcons`（擊殺訊息的圖示），再依序執行。
6. 槍的編號：`gen_dropped_gun.py` 的 `ORDER` 與 `GunConfigs.h` 的 `kGunOrder` 各加在最後，順序必須相同（地上的槍與掏槍動畫都依它認槍，加完要執行 `gen_gun_anim.py`）；行為包 `entities/weapons/dropped_gun.json` 的 `gun_index` 上限加 1，`player.json` 的 `player:raise_seq` 上限加 16。`ORDER` 的值是乘以 `LYING` 之前的大小（Glock 不乘）。執行 `gen_dropped_gun.py`（要在 `gen_guns.py` 之後）會一併產生外框與可見範圍。
7. 提高行為包與資源包的版本，更新[設定說明](CONFIGURATION.md)的價格表與定位表。

## 資源包產生工具

資源包中有一部分檔案是由 `tools/rp/` 的腳本產生的，**請修改腳本後重新產生，不要直接手改產出的檔案**：

| 腳本 | 產生的檔案 |
|---|---|
| `gen_rp.py` | `ui/hud_screen.json`（頂部計分列、小地圖、擊殺訊息、準星與命中標記、SSG 08 的狙擊鏡、C4 的進度、陣亡畫面與觀戰提示）、`entity/player.entity.json`、透視／描邊的材質、幾何與渲染控制器、C4 外框、頭頂的血條與 C4 圖示（圖示取自 `gen_glyphs.py` 產生的字型圖）、客戶端預測開火、第三人稱持槍、持刀與丟投擲物的動畫與控制器、被閃光彈閃到的發光外殼 |
| `gen_guns.py` | 新槍、Deagle 與 P90 的模型（手持與地上）、貼圖、圖示、手持姿勢與 attachable，以及刀的模型、貼圖與圖示；原始模型與授權見 `tools/rp/source/README.md`。之後要再執行 `gen_gun_anim.py` |
| `gen_gun_anim.py` | 第一人稱的掏槍、開槍、換彈、檢視動畫，投擲物的舉起、拉保險、丟出動畫，刀的手持姿勢與拿出、揮砍、檢視動畫（平滑曲線在 `spline.py`，`gen_rp.py` 也使用），以及所有手持物品的晃動（包括 C4 與拆彈器）：`animations/xbf_{gun,grenade,knife,sway}.animation.json`、`animation_controllers/xbf_{gun,grenade,knife}_fpp…`、`attachables/{gun,grenade,knife,c4,defuser}/*.json`，並在 `models/entity/{gun,grenade,knife}/*.geo.json` 加上外層骨架。槍口火光（`muzzle_flash.py`）也由它產生：槍口的骨架、`textures/models/gun_held/*.png`（槍的貼圖加上火光；修改 `textures/models/gun/` 的貼圖後要重新執行）、`render_controllers/xbf_gun.render_controllers.json` |
| `gen_item_models.py` | 拆彈器、破片手雷與燃燒手雷的模型、貼圖、圖示與手持設定（模型為本專案原創，沒有使用外部素材；圖示是模型的透視截圖）。之後要再執行 `gen_gun_anim.py` |
| `gen_shop_form.py` | `ui/server_form.json` 中的單頁商店、大廳選單、管理員設定、比賽結算頁面（`xbf_shop_*`） |
| `gen_pause.py` | `ui/pause_screen.json`（暫停頁面：比分、兩隊的戰績與按鈕） |
| `gen_grenade_particles.py` | `textures/particles/xbf_smoke.png`（煙霧彈的煙團）、`xbf_flash_burst.png`（閃光彈爆炸的光） |
| `gen_glyphs.py` | `font/glyph_E2.png`（擊殺訊息的圖示與武器圖示、商店提示的羽毛）；武器圖示取自 `textures/items/`，要在 `gen_guns.py`、`gen_item_models.py` 之後執行 |
| `gen_minimap.py` | `textures/ui/xbf_minimap/`（小地圖與標記的圖片，見下方） |
| `gen_dropped_gun.py` | `models/entity/dropped_gun/*.geo.json`（地上的槍，由手持槍械模型轉換；`gen_guns.py` 的槍除外）、全部槍的可見範圍與白色外框（`*_outline.geo.json`、`textures/entity/xbf_gun_outline/`、渲染控制器），以及地上槍枝實體的模型清單與大小 |
| `gen_health_pack.py` | 死鬥回血包的模型與貼圖（本專案原創，沒有使用外部素材）；旋轉與閃爍在 `xbf_health_pack` 的動畫與渲染控制器，直接修改 |
| `gen_sounds.py` | 資源包的所有音效 `sounds/{gun,grenade,impact,c4,game}/**/*.ogg`，由免費錄音剪輯與合成；需要 numpy 與 ffmpeg，錄音不在儲存庫中，來源與授權見 `tools/rp/source/README.md` |

```bash
# 在專案根目錄執行
python tools/rp/gen_rp.py
python tools/rp/gen_guns.py
python tools/rp/gen_item_models.py
python tools/rp/gen_gun_anim.py
python tools/rp/gen_shop_form.py
python tools/rp/gen_pause.py
python tools/rp/gen_glyphs.py
python tools/rp/gen_grenade_particles.py
python tools/rp/gen_dropped_gun.py packs/resource_pack
python tools/rp/gen_health_pack.py
python tools/rp/gen_sounds.py <錄音資料夾>            # 只在修改音效時需要；可再加上名稱篩選，例如 gun/fire
```

`tools/rp/base/` 是產生時使用的原版檔案：

- `vp2660.json`：原版 26.60 的 `player.entity.json`。
- `hud_resolved.json`：原版 26.60 的 `hud_screen.json`，已合併原附加包的自訂內容。

升級 Minecraft 版本時，先把這兩個檔案換成新版原版內容再重新產生。

### 重新產生小地圖

`gen_minimap.py` 直接讀取世界存檔（`bedrock_world.py`），從出生點找出走得到的範圍並畫成圖片，地下有紅石塊的包點標成紅色。地圖的地形或包點改變後要重新產生。

1. 關閉伺服器，複製一份 `worlds/xblockfire/db`（開啟資料庫會改動檔案，不要直接用原本的）。
2. 執行：

    ```bash
    pip install amulet-leveldb numpy pillow
    python tools/rp/gen_minimap.py <複製的 db 目錄>
    python tools/rp/gen_rp.py
    ```

3. 把腳本印出的 `MinimapArea`（顯示的正方形：西北角與邊長）填進 `GameMaps.cpp`，走得到的範圍變了就一起改 `tests/test_maps.cpp`。

## 從 Java 地圖匯入

`tools/world/` 把 _Codre_ 的 Java 地圖（Inferno CS2、Cache CS2）搬進遊戲世界。原圖、轉檔程式 Chunker 與轉出的世界都不放在儲存庫。需要 `amulet-leveldb` 與 `numpy`，以及 Java 版儲存庫的 `java_world.py`、`bedrock_world.py`（`<root>/java/tools/world`，匯入與檢查都會用到）；完整參數寫在各腳本開頭。

每次都從原本世界 `db` 的複本開始，依序執行：

1. `import_java_maps.py convert`：用 Chunker 轉檔。
2. `import_java_maps.py import --layout <layout.json> --hide-words <檔案>`：放進世界（含屏障與包點紅石），並套用 `java_maps_changes.tsv` 的方塊修改。`--hide-words` 每行一個玩家名稱，含有它的告示牌會清空；這個檔案不放進儲存庫，沒有名稱就給空檔案。清空的告示牌列在 `removed-signs.txt`，改之前的 `db` 會留成 `<db>.old`。所有地圖（含大廳）有字的告示牌列在 `map_signs.tsv`，匯入時拿掉（店面的三塊招牌板只清掉字），只留地圖作者的簽名。
3. `place_models.py place --layout`：Java 的展示實體搬不過來，用完整方塊取代它們的隱形屏障，碰撞不變。
4. `import_java_maps.py edit`：套用 `map_edits.tsv`，也就是直接在基岩版世界裡手動改過的方塊（只影響基岩版）。原本的方塊和清單不符就停下來。
5. `check_java_maps.py --layout --models --signs <removed-signs.txt>`：和原圖逐格比對，有差異時結束代碼是 1。可用的模型方塊、該清空的告示牌、方塊實體可有的欄位都寫在檢查程式裡，有意更改時要一起改。

`java_maps_changes.tsv` 裡的單格修改，是地圖在伺服器載入後遊戲自己改掉的方塊。換了 Chunker 或 Minecraft 版本，要重新載入地圖、比對前後，再更新這份清單。

伺服器比對抓不到踩了才會動的壓力板：會供電給門、活板門、音符盒等的壓力板也要列進清單換成地毯。

`place_models.py` 的 `WALLS` 列出會和模型方塊相連的牆（目前沒有），狀態是在伺服器上量到的。layout 或模型改了要重新測量，並同時更新 `check_java_maps.py` 的 `WALLS`。

## 各房間的地圖複本

每間房在同一個世界裡有自己的一份地圖：第 n 間（從 0 起）比原本的位置往 z 方向多 n × 2048 格（`MapRegister::kRoomSpacing`）。世界不放在儲存庫，開超過一間房之前要對世界跑一次複製腳本；在原本位置改過地圖後也要再跑一次。需要 `amulet-leveldb`。

1. 關閉伺服器，把 `worlds/xblockfire/db` 複製到伺服器資料夾以外的地方（腳本拒絕直接改伺服器資料夾裡的世界）。
2. `python tools/world/copy_rooms.py <複製的 db>`：把原本的區塊、方塊實體與畫複製到另外 4 個位置，改之前的 `db` 留成 `<db>.old`。複本裡有原本沒有的方塊時會停下來（可能有人在複本上改過地圖），確定要覆蓋再加 `--replace`。
3. 用改好的 `db` 換掉伺服器的 `db`。

## 測試

三種檢查，由快到慢：

| 指令 | 檢查什麼 | 需要 |
|---|---|---|
| `python scripts/check.py` | 不用建置就看得出來的錯誤，見[一致性檢查](#一致性檢查) | Python；完整檢查另需 Pillow 與 numpy |
| `xmake test` | 遊戲規則，見[自動化測試](#自動化測試) | 建置環境 |
| `python scripts/smoke_test.py <測試目錄>` | 插件在真正的伺服器上能不能運作，見[伺服器煙霧測試](#伺服器煙霧測試) | 測試用的伺服器副本 |

### 自動化測試

```bash
xmake test                                  # 建置並執行全部測試
xmake build tests && build/windows/x64/release/tests.exe "bomb plant"   # 只執行名稱包含這段文字的
```

不需要伺服器。`tests/` 編譯 `game/` 真正的程式碼，只在連結時把 `xbf/api` 換成 `tests/fake/` 的假版本，所以測試可以建立玩家、推進時間、開槍、按住 C4，然後檢查結果。範例見 `tests/test_match.cpp`：

```cpp
TEST("deathmatch: a kill counts and the dead come back") {
    Game  game;                          // game::init()，離開時 game::shutdown()
    auto& ann = game.attacker("Ann");
    auto& cid = game.defender("Cid");
    game.setMode(GameModeEnum::Deathmatch);
    game.start();
    CHECK(runUntil("deathmatch.action", 15 * SECOND));
    ...
}
```

| 檔案 | 內容 |
|---|---|
| `test_match`、`test_bombplant`、`test_deathmatch` | 比賽流程、分隊與重連、換邊、勝負條件、重生、助攻與擊殺歸屬 |
| `test_weapons`、`test_damage`、`test_space` | 舉槍、換彈、射速、部位與護甲傷害、延遲補償、牆壁、掉落物的位置 |
| `test_grenades` | 投擲物的飛行、跳投、何時爆開、閃光彈的距離與角度 |
| `test_firing` | 逐發擴散、連點、空中的準度、鏡頭晃動、按住扳機時按 Q |
| `test_c4_pickup`、`test_gun_pickup` | 走過去碰到就撿起 C4 與主武器 |
| `test_c4_progress` | 安裝與拆除的進度：誰看得到、何時消失、送出的次數 |
| `test_c4`、`test_shop`、`test_chat`、`test_hud` | 安裝與拆除、購買規則、聊天過濾、計分列、側邊欄、暫停頁面、擊殺訊息與準星 |
| `test_bots` | 機器人的尋路、視線、聽覺、蹲下、投擲物、避火、購買、安裝與拆除、掩護、選點、支援隊友、不重疊 |
| `test_push` | 玩家互相推擠 |
| `test_health_packs` | 死鬥的回血包：誰會掉、誰撿得到、位置、消失與清除 |
| `test_watch` | 陣亡畫面、陣亡後看隊友視角 |
| `test_kill_feedback` | 命中與擊殺的標記、粒子與音效：誰收得到 |
| `test_xray` | 透視與頭頂資訊：誰看得到誰 |
| `test_results` | 結算頁面的文字：列出所有人、標示自己 |
| `test_lobby`、`test_maps`、`test_records`、`test_pure` | 自動開始、地圖輪替、比賽紀錄、不需要世界的計算 |
| `test_admin_menu` | 管理員選單的每個按鈕與表單、權限、頁面開著時情況改變；大廳選單 |
| `test_settings` | 管理員的設定：權限、修正不合理的值、存檔、時鐘；不同規則的比賽在 `test_bombplant`、`test_deathmatch` |

新增測試：在對應的檔案加一個 `TEST("...")`，`GameTest.h` 有推進到某個階段、擊殺等共用工具；`tests/` 的新檔案會自動編譯。修正錯誤時先讓測試失敗，再修正。

- 假的世界只有地面與測試放進去的方塊，沒有重力、原版行為與行為包，完整的差異寫在 `tests/fake/FakeApi.h` 開頭。
- `xbf/api` 新增函式時，`tests/fake/FakeApi.cpp` 也要加上，否則連結失敗。`game/` 直接呼叫引擎的函式也會連結失敗：請移到 `xbf/api`。
- 商店與結算頁面的表單、指令的註冊不在測試範圍內（結算頁面的文字除外）。大廳選單與管理員選單的表單會留在 `fake::Actor::form`，由測試點擊或填寫（`tests/fake/FakeForm.h`）；畫面的排版要在遊戲裡看。透視只測試誰看得到誰，不測試視線、距離與畫面。

### 一致性檢查

```bash
python scripts/check.py      # 約 20 秒，不會改到儲存庫
```

- 分層、地上槍枝的順序、行為包與資源包的版本（包含「改了內容卻沒有提高版本」）、更新紀錄的長度。
- 插件與包兩邊都有的舉槍、換彈、射速、按住扳機時的減速與 C4 時間，以及頭頂資訊的標記，見[要一起修改的地方](CONFIGURATION.md#要一起修改的地方)。
- 擊殺訊息的武器圖示表（`KillFeed.cpp` 與 `gen_glyphs.py`）一致，每把槍與每種投擲物都有圖示。
- 圖示字元（`glyph_E2.png`）只用在 `font_type` 是 `default` 的文字裡；新的原始碼用到時，要加進 `check.py` 的 `GLYPH_TEXTS`（語言檔的文字是 `GLYPH_LINES`）。
- 側邊欄延遲列的顏色代碼，插件與 `scoreboards.json` 相同。
- 包的內容：每個 JSON 都讀得懂，用到的圖示、貼圖、模型、材質、動畫、渲染控制器、粒子與音效都存在，也沒有留下用不到的舊檔案。用到新的原版資源時，要把名稱加進 `check.py` 的 `VANILLA`。
- `tools/rp/` 產生的檔案是最新的：在暫存目錄重新產生後比對。

最後一行會列出沒檢查的項目。小地圖需要世界存檔、音效需要錄音，所以固定不檢查；沒有 numpy 時還會略過 `gen_guns` 與 `gen_grenade_particles`。

推送與開 pull request 時，GitHub Actions（`.github/workflows/check.yml`）會自動執行 `check.py` 與 `scripts/` 的測試，不包含建置。

### 測試機器人

`/xblockfire:bot.add attacker|defender [數量]` 會加入 LeviLamina 的 `SimulatedPlayer`。對遊戲來說它們就是一般玩家：會加入隊伍、顯示在暫停頁面的戰績、可以被傷害與擊殺、隊友透視看得到。預設會自己玩（見[技術說明](TECHNICAL.md#會參與比賽的機器人)），一個人就能跑完整場比賽；`/xblockfire:bot.active false` 或管理員設定的「隊伍」頁可以讓它們站著不動，方便測試傷害。自動化測試與煙霧測試都先關掉。死亡 1 秒後自動重生（比賽中和玩家一樣：爆破模式看隊友視角到下一回合，死鬥 5 秒後重生）。插件停用或伺服器關閉時會自動移除。

一次最多新增 16 個，名稱依序為 `Bot1`、`Bot2`…；`bot.list` 列出、`bot.remove <名稱>` 移除、`bot.clear` 全部移除。完整指令見 [玩法說明 · 指令](GUIDE.md#指令)。

### 在比賽外測試武器

管理員可以不開始比賽就拿到武器：管理員設定的「測試」頁（比賽中不顯示），或 `/xblockfire:debug.weapon <武器> [玩家]`。

- 武器名稱：`glock17`、`deagle`、`ak47`、`m4a4`、`p90`、`sg200`、`awp`、`smoke_grenade`、`flashbang`、`fragmentation`、`incendiary_grenade`、`ump45`、`mdr`、`m249`、`ssg08`、`sawed_off`、`skorpion`、`usp_s`；`clear` 收回所有測試武器。
- 武器放在比賽中的固定格子，所以主武器與手槍各只能帶一把，再拿一把會取代原本的。
- 換彈不消耗備彈，投擲物丟不完。大廳中沒有人是「存活」狀態，因此不會造成傷害，傷害請在比賽中用機器人測試。
- 只能在沒有比賽時使用；比賽開始時裝備會被重設。

### 伺服器煙霧測試

不進遊戲也能確認插件在真正的伺服器上能載入、比賽能進行：

```bash
python scripts/smoke_test.py --prepare <來源伺服器> build/smoke-server   # 第一次：建立測試用的副本（約 450 MB）
python scripts/smoke_test.py build/smoke-server                          # 部署 bin/ 與 packs/ 後測試，約 1 分半
```

腳本檢查插件與行為包的版本，用機器人把兩種模式各跑到戰鬥階段（陣亡、掉槍、死鬥重生、重新開始、強制停止），確認比賽結束後會換地圖，在比賽中關閉伺服器，最後檢查寫出的比賽紀錄；記錄出現任何錯誤也算沒通過。結束碼 0 是通過，1 是沒通過，2 是沒有開始。完整輸出在測試目錄的 `smoke_test.log`。

副本使用別的埠，也不會出現在區域網路上。腳本只接受 `--prepare` 建立的目錄，不會碰到正式伺服器。

玩家斷線時，記錄會寫出 `Disconnect: reason <代碼>, stage ...`，代碼對應 LeviLamina 的 `Connection::DisconnectFailReason`，回報斷線問題時請附上這一行。

手感、畫面、音效相關的改動仍需要進遊戲確認。

### 比賽紀錄

伺服器會記下每場比賽的擊殺與回合結果（欄位見[技術說明](TECHNICAL.md#比賽紀錄)），調整武器與地圖的平衡時可以看摘要：

```bash
python scripts/match_summary.py <伺服器目錄>/mods/xblockfire/data/matches --version 1.0.3
python -m unittest discover scripts      # 腳本的測試
```

列出每把武器的擊殺數、爆頭率與距離，以及每張地圖的攻守勝率、獲勝原因與安裝率。可以用 `--mode`、`--map`、`--version`、`--since`、`--until` 篩選。有機器人的回合預設不計。

### 效能

最佳化前後的測量數字與試過的做法記錄在[效能紀錄](PERFORMANCE.md)。把 `Config.h` 的 `DEBUG` 改為 `true` 後，側邊欄的 MSPT 是伺服器每個 tick 實際花的時間（上限 50 ms），改動每 tick 執行的程式碼後請留意它。

## 分支與發布

| 分支 | 用途 | 從哪裡建立 | 合併到 |
|---|---|---|---|
| `main` | 只放最新的正式版，不直接在上面開發 | | |
| `dev/<版本>` | 下一個版本的內容，例如 `dev/1.0.4`；從這裡建置與測試 | `main` | `main`（發布時） |
| `feat/<名稱>`、`fix/<名稱>` 等 | 一個新功能或一項修正，例如 `feat/spectator-camera` | 目標版本的 `dev/<版本>` | 同一個 `dev/<版本>` |

名稱開頭與 commit 的 `type` 相同，後面用英文小寫與連字號。開發一項功能：

```bash
git switch dev/<版本> && git switch -c feat/<名稱>
# 開發、建置、測試、提交
git switch dev/<版本> && git merge --no-ff feat/<名稱> -m "merge: <功能說明>"
git branch -d feat/<名稱>
```

來不及放進這一版的功能不要合併，等下一個 `dev/<版本>` 建立後，把那個版本合併進功能分支再繼續。

版本號採用[語意化版本](https://semver.org/lang/zh-TW/)，寫在 `xmake.lua` 的 `modVersion`，建立 `dev/<版本>` 時就改成那個版本，才分得出開發中的建置；行為包與資源包有各自的版本號（見[更新行為包或資源包時](#更新行為包或資源包時)）。發布步驟：

1. 在 `dev/<版本>` 確認 `modVersion` 正確，把 [`CHANGELOG.md`](../CHANGELOG.md) 的「未發布」改成版本號與日期，建置並通過[三種檢查](#測試)後提交。
2. 合併到 `main` 並加上標籤，再建立下一版的分支：

    ```bash
    git switch main && git merge --no-ff dev/<版本> -m "chore(release): v<版本>"
    git tag -a v<版本> -m "XBlockFire v<版本>"
    git branch -d dev/<版本> && git switch -c dev/<下一版>
    ```

    在新分支把 `modVersion` 改成下一版並提交。

3. 推送 `main`、`dev/<下一版>` 與標籤，並刪除遠端的 `dev/<版本>`。
4. 在 GitHub 建立 Release，內容照 [Release note 的範本](#release-note)。

## 更新紀錄與 release note

寫給玩家與架設伺服器的人看：看一眼就知道大概改了哪些內容，細節讓玩家自己摸索。

### 更新紀錄

每個版本依序是一句重點、「需求」那一行、一份不分組的清單。

1. 每條是「**主題**：一兩句話」。同一個主題只有一條，新的改動併進去，不要另外加一條。
2. 不寫數值、外觀細節、做法與例外情況。
3. 東西變弱、操作改變、預設值改變，以及更新時要做的事，一定要寫。
4. 小修正合成最後一條，點名是哪些地方，不寫「修正若干問題」。
5. 只寫和上一個正式版的差別，開發途中改來改去的過程不寫。

| | 例子 |
|---|---|
| 好 | **平衡**：手槍打遠變弱；霰彈槍、M4A4、P90 與 Skorpion 變強。 |
| 不好 | **手槍**：射速提高到跟得上連點，但點得比彈道恢復還快就會越來越散，Deagle 尤其明顯。距離越遠，手槍的傷害越低。 |

`scripts/check.py` 會檢查最新的版本：最多 12 條，每條最多 70 字（不算粗體與反引號的符號）。超過時先合併或刪減，不要調高上限。

### Release note

改動清單直接貼上更新紀錄的同一份，不另外寫。安裝步驟在 README，這裡只放連結。沒有內容的項目整行刪掉；只有新增或更換地圖的版本才寫地圖作者。

```markdown
<更新紀錄的那一句重點>

## 改動

<更新紀錄的清單>

## 更新方式

- **需要**：Bedrock Dedicated Server <版本>、LeviLamina <版本>。
- **從舊版更新**：關閉伺服器，把舊世界改名備份，再放入 zip 裡的 `mods` 和 `worlds`；原本的設定會保留。[詳細步驟](https://github.com/xigma0512/XBlockFire-LeviLamina/blob/v<版本>/README.md#升級舊版)
- **第一次安裝**：見 [README](https://github.com/xigma0512/XBlockFire-LeviLamina/blob/v<版本>/README.md#如何架設伺服器)。
- **預設值有變**：<哪些預設值不同，能不能改回來>
- **玩家**：進入伺服器時同意下載資源包即可。
```

## Commit 格式

```
type(scope): 中文描述

- 選填的條列說明
```

`type` 使用 `feat`、`fix`、`refactor`、`perf`、`docs` 等。
