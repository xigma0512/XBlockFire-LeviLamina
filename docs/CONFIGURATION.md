# 設定說明

[← 回到 README](../README.md)

XBlockFire 的設定分成兩種：

- **設定檔**：放在 `<伺服器目錄>/mods/xblockfire/config/`，修改後重新啟動伺服器即可生效。`match.json` 的大部分設定也可以由管理員在遊戲內調整。
- **原始碼常數**：武器數值、商店價格等，修改後需要[重新建置](DEVELOPMENT.md#建置)。

## 設定檔

設定檔在第一次啟動時自動產生。缺少的欄位會補上預設值並寫回檔案，這時自己加在檔案裡的註解會消失。檔案內容有錯（例如 JSON 格式不對）時，檔案保持原樣，這次啟動改用預設值，並在主控台顯示錯誤。

### `match.json`：比賽

標示 ◆ 的欄位可以在遊戲內用時鐘或 `/xblockfire:admin` 調整，儲存時會寫回這個檔案：在大廳立即生效，比賽中從下一場開始生效。伺服器執行中手動修改的內容會被遊戲內的儲存蓋掉，請先關閉伺服器再改。原本的檔案內容有錯時，儲存前會先備份成 `match.json.bak`。遊戲模式不會保存，伺服器重新啟動後是爆破模式。

| 欄位 | 預設 | 說明 |
|---|---|---|
| `autoStart` ◆ | `true` | 人數足夠時自動開始。`false` 時只有管理員能開始 |
| `autoStartPlayers` | `10` | 房裡滿幾個人就改用短倒數。可設定 2–20，不要大於伺服器的 `max-players` |
| `autoStartSeconds` | `20` | 短倒數幾秒，5–120 |
| `rooms.lobby` | `true` | 進服先到小大廳。`false` 時所有人直接進第 1 間房 |
| `rooms.autoRooms` ◆ | `true` | 爆破與死鬥各保持一間可以加入的房（需要[地圖複本](DEVELOPMENT.md#各房間的地圖複本)） |
| `rooms.autoBots` ◆ | `true` | 比賽中用機器人補滿兩隊，開始人數只算真人。`false` 時機器人也算人數，兩隊都要有人 |
| `rooms.teamSize` | `5` | 機器人把每隊補到幾人，1–10 |
| `rooms.maxPlayers` | `10` | 一間房最多幾位真人（觀戰不算），2–20 |
| `rooms.minPlayers` | `6` | 滿幾人開始長倒數，1–20 |
| `rooms.waitSeconds` | `180` | 長倒數幾秒，10–900 |
| `rooms.voteSeconds` | `15` | 賽後地圖投票幾秒，0–60；`0` 依 `mapRotation` 輪替 |
| `rooms.rejoinSeconds` | `120` | 斷線後保留位置幾秒，0–900 |
| `rooms.adminOnlyXray` | `true` | 只有管理員觀戰時能透視 |
| `rooms.midMatchSwitch` | `true` | 比賽中換隊在下一次上場時生效。`false` 時下一場才生效（觀戰者仍可中途加入） |
| `rooms.teamBalance` | `2` | 玩家自己選隊時，一隊最多比另一隊多幾位真人；`0` 不限制，0–20 |
| `mapRotation` ◆ | `[0, 2, 3, 4, 5]` | 每場比賽結束後依序換到下一張[地圖](#地圖)，填地圖編號。空的 `[]` 表示不換 |
| `playerPush` | `0.1` | 玩家重疊時互相推開的強度。`0.1` 與 Java 版相同，`0` 關閉，最大 `0.5` |
| `bombPlant.winningScore` ◆ | `5` | 爆破：先贏幾回合獲勝，2–30。打完 `winningScore` − 1 回合後攻守互換 |
| `bombPlant.overtime` ◆ | `true` | 兩隊都只差一回合獲勝時（預設 4:4）進入加時賽，領先 2 分或先拿到 `winningScore` + 5 分獲勝。`false` 時由下一回合決定勝負 |
| `bombPlant.firstBuyingSeconds` | `20` | 比賽、下半場與加時賽第一回合的購買時間（秒），5–120 |
| `bombPlant.buyingSeconds` | `10` | 其他回合的購買時間（秒），5–120 |
| `bombPlant.roundSeconds` | `120` | 每回合的時間（秒），30–600 |
| `bombPlant.c4Seconds` | `50` | C4 安裝後幾秒爆炸，15–120 |
| `bombPlant.pointLimits` | `[8, 20, 33, 35]` | 半場第 1、2、3… 回合的[裝備點數上限](#每回合的點數上限)，0–60。最後一個用到半場結束，也用於加時賽 |
| `deathmatch.winningScore` ◆ | `50` | 死鬥：先到幾殺獲勝，1–99 |
| `deathmatch.matchSeconds` ◆ | `600` | 比賽時間（秒），60–3600 |
| `deathmatch.respawnSeconds` | `5` | 陣亡後幾秒重生，1–30 |
| `deathmatch.healthPacks` ◆ | `true` | 擊殺敵人時掉落回血包 |
| `deathmatch.healthPackSeconds` ◆ | `15` | 回血包幾秒後消失，5–60 |

多房間加機器人補位時，把伺服器 `server.properties` 的 `max-players` 設成 `60`：機器人也算在線上人數裡，5 間房滿員是 50 人。

`bombPlant.` 與 `deathmatch.` 開頭的欄位在檔案裡是巢狀的，例如 `"bombPlant": { "winningScore": 5 }`。超出範圍的值會改成最接近的可用值，並在主控台警告。

選擇觀戰的人不算。倒數的人數門檻是 `rooms.minPlayers` 與 `autoStartPlayers` 中較小的一個；長倒數結束時不滿員也會開始。管理員強制開始不受人數限制，但房裡要有人。

小大廳的平台在第一次啟動時自動建在世界的空白處，位置記在 `mods/xblockfire/data/lobby.json`（`x`、`y`、`z`、`built`）。平台可以自己改造，不會被重建；要換位置就改座標並把 `built` 設成 `false`。

強制停止或重新開始時不換地圖。管理員選了清單以外的地圖時，下一場回到清單的第一張。伺服器重新啟動後沿用上次的地圖（記在 `mods/xblockfire/data/room.json`）。

### `xray.json`：隊伍透視

| 欄位 | 預設 | 說明 |
|---|---|---|
| `enabled` | `true` | 是否啟用隊伍透視 |
| `mode` | `"los"` | `los`：伺服器判斷視線遮擋，被擋住顯示輪廓、看得到時顯示描邊（建議）。`always`：一律疊畫輪廓。區分大小寫，填其他值會在記錄中警告並使用 `los` |
| `outline` | `true` | `los` 模式下，是否替看得到的玩家顯示描邊 |
| `updateInterval` | `2` | 遮擋檢測的間隔（tick） |
| `refreshInterval` | `20` | 重送標記的間隔（tick），處理玩家重新進入視距時標記被重置的情形 |
| `maxDistance` | `160` | 超過這個距離的玩家不標記（格）。觀戰者也適用。遊戲本身只顯示約 64 格內的玩家，調得更大也看不到更遠 |

運作原理見[技術說明 · 隊伍透視與描邊](TECHNICAL.md#隊伍透視與描邊)。

### `weapon.json`：武器

| 欄位 | 預設 | 說明 |
|---|---|---|
| `clientPredictedFire` | `true` | 自動武器與 SG200 的第一發槍聲由客戶端立即播放。`false` 時所有槍聲都由伺服器送出 |
| `preciseTiming` | `true` | 射速、舉槍、換彈與揮刀以 0.01 秒為單位計時。如果伺服器卡頓可改成 `false`，回到每 tick（0.05 秒）計算一次；數值設定不用改 |
| `moveSpeedScale` | `0.92` | 移動速度的總倍率，不論手上拿什麼都套用。原版走路約每秒 4.3 格，步槍（重量 0.1）乘上 0.92 後約 4 格。可設定 0.1–2 |
| `swiftSneakLevel` | `1` | 蹲下的移動速度，為走路的幾倍：`0` = 0.3（原版）、`1` = 0.45、`2` = 0.6、`3` = 0.75。只在穿著隊伍裝甲時有效，大廳中仍是 0.3 |
| `lagCompensation.enabled` | `true` | 延遲補償：子彈以射手當時看到的敵人位置判定（見[技術說明](TECHNICAL.md#延遲補償)） |
| `lagCompensation.maxRewindMs` | `250` | 最多回溯多久（毫秒）。越高，高 ping 的玩家越好打，但被打的人越容易在躲進掩體後中彈。可設定 0–500 |
| `lagCompensation.interpolationMs` | `140` | 客戶端把移動變平滑所花的時間（毫秒），不含 ping，所有玩家相同。可設定 0–300 |
| `knife.damage` | `13` | 刀每一下的傷害（套用護甲前；玩家血量 40），最小 0 |
| `knife.range` | `1.5` | 刀的攻擊距離（從眼睛到對方碰撞箱，格），可設定 0.5–4 |
| `knife.attacksPerSecond` | `2.0` | 按住右鍵時每秒攻擊次數，可設定 0.5–20 |
| `knife.moveSpeed` | `0.13` | 拿刀時的移動速度（原版預設 0.1；槍為 0.08–0.12），再乘上 `moveSpeedScale`。可設定 0.01–1 |

超出範圍的值會自動修正到範圍內。

## 地圖

遊戲固定使用以下五張地圖，每場比賽結束後自動輪替（`match.json` 的 `mapRotation`），管理員也可以在管理員設定或以[指令](GUIDE.md#指令)切換。不支援加入其他地圖。

| 編號 | 地圖 | 作者 |
|---|---|---|
| `0` | Melon Map | xigma0512 |
| `2` | [Dust II v0.6.2](https://www.planetminecraft.com/project/dust-ii-new-5111316/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |
| `3` | [Inferno CS2](https://www.planetminecraft.com/project/inferno-cs2/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |
| `4` | [Mirage CS2](https://www.planetminecraft.com/project/de-mirage-cs-go/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |
| `5` | [Cache CS2](https://www.planetminecraft.com/project/cache-cs2-6949480/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |

## 遊戲常數

| 檔案 | 內容 |
|---|---|
| `src/xbf/game/settings/Config.h` | 除錯模式（`DEBUG`，預設關閉；開啟後在側邊欄顯示 TPS、MSPT 與槍械時鐘的 Hz，正常為 100） |
| `src/xbf/game/combat/TeamArmor.cpp` | 兩隊皮革裝甲的染色（進攻方 `#FBAC2D`、防守方 `#3AB3DA`） |
| `src/xbf/game/core/mode/bombplant/BombPlantConfig.h` | 爆破模式中不能在 `match.json` 設定的時間：購買階段後商店再開放 20 秒、回合結束 6 秒、結算 10 秒 |
| `src/xbf/game/core/mode/deathmatch/DeathmatchConfig.h` | 死鬥中不能在 `match.json` 設定的部分：準備時間（10 秒）、商店開放時間（10 秒）、結算 10 秒、護甲等級 |
| `src/xbf/game/settings/MatchSettings.h` | `match.json` 各欄位的預設值與範圍 |
| `src/xbf/game/core/shop/ShopCatalog.cpp` | 商店商品：點數價格、放置格子、投擲物攜帶上限 |
| `src/xbf/game/combat/weapon/systems/ItemRaise.cpp` | 投擲物、刀、C4 的舉起時間（`RAISE_MS`，400 毫秒） |
| `src/xbf/game/combat/weapon/systems/grenade/` | 投擲物的引信、範圍與傷害（見[投擲物與 C4](#投擲物與-c4)） |
| `src/xbf/game/combat/weapon/config/gun/GunConfigs.cpp` | 槍械數值：重量（移動速度）、舉槍時間、彈匣、射擊模式與射速、後座力、各距離各部位傷害、換彈時間、擴散（自動武器與手槍是 `SprayFan`，見[逐發擴散](TECHNICAL.md#逐發擴散)） |

時間單位是 tick（1 秒 = 20 tick）；`GunConfigs.cpp` 與 `ItemRaise.cpp` 例外，單位是毫秒，以 10 為一格。

### 要一起修改的地方

有些數值同時存在於插件與資源包（或行為包），只改一邊會對不起來：

| 修改的數值 | 也要修改 |
|---|---|
| 槍的舉槍、換彈時間（`GunConfigs.cpp`） | `gen_gun_anim.py` 的 `GUNS`；換彈還有 `gen_sounds.py` 的 `RELOAD` |
| 槍的射速、射擊模式（`GunConfigs.cpp`） | `gen_gun_anim.py` 的 `GUNS`、`gen_rp.py` 的 `GUNS` |
| 按住扳機時的減速（行為包 `items/guns/*.json` 的 `movement_modifier`） | 自動武器還有 `GunConfigs.cpp` 的 `fire.walkWhenHeld`，機器人照它減速 |
| 安裝 C4 的時間（`c4/states/Planting.h`） | `gen_sounds.py` 的 `planting()`（安裝的聲音） |
| 投擲物與刀的舉起時間（`ItemRaise.cpp`） | `gen_gun_anim.py` 投擲物與刀的 `draw` 長度 |
| 煙霧的持續時間（`SmokeGrenade.cpp`） | `gen_sounds.py` 的 `smoke_explode()`（長度，淡出到煙霧消失前） |
| 刀的預設攻擊頻率（`WeaponSettings.h`） | `gen_gun_anim.py` 的 `KNIFE_PERIOD`（只影響客戶端預測第一刀）。動畫由伺服器的每一刀觸發，揮砍本身約 0.3 秒，之後是收刀，預設的頻率下就會被下一刀打斷；在 `weapon.json` 調到每刀短於 0.3 秒時，揮砍本身也會被打斷 |
| 揮刀從第一種重新開始的時間（`KnifeSystem.cpp` 的 `COMBO_MS`） | `gen_gun_anim.py` 的 `COMBO_SECONDS` |
| 頭頂資訊裡代表 C4 的數值（`OverheadTags.cpp` 的 `WITH_C4`） | `gen_rp.py` 的 `TAG_C4` |
| C4 進度的格式（`C4Progress.h` 的 `LEAD`、`STEP_BITS`、`FILLER`） | `gen_rp.py` 的 `C4_LEAD`、`C4_BITS`、`C4_FILLER` |
| 投擲物上手的 `power`、`gravity`（行為包 `entities/grenades/*.json`） | `GrenadeFlight.h` 的 `SPEED`、`GRAVITY`（機器人用來預測落點） |

`tools/rp/` 的腳本改完要[重新產生](DEVELOPMENT.md#資源包產生工具)，行為包與資源包有改動要[提高版本](DEVELOPMENT.md#更新行為包或資源包時)。

### 商店價格（點數）

只適用爆破模式。死鬥的商店只能換槍而且免費，護甲固定為輕型，投擲物只在重生時補滿。

| 商品 | 點數 | 備註 |
|---|---|---|
| Glock17 | 0 | 副武器 |
| USP-S | 2 | 副武器 |
| Skorpion | 3 | 副武器 |
| Deagle / Sawed-off | 5 | 副武器 |
| UMP45 | 9 | 主武器 |
| SG200 | 10 | 主武器 |
| P90 | 11 | 主武器 |
| SSG 08 | 12 | 主武器 |
| AK47 / M4A4 / MDR | 14 | 主武器 |
| M249 | 17 | 主武器 |
| AWP | 24 | 主武器 |
| 閃光彈 | 2 | 最多 2 個 |
| 煙霧彈 | 3 | 最多 1 個 |
| 破片手雷 | 4 | 最多 1 個 |
| 燃燒手雷 | 5 | 最多 1 個 |
| 輕型護甲 | 4 | 減傷 20% |
| 重型護甲 | 11 | 減傷 35% |

護甲只減少子彈與刀的傷害，對爆炸和火焰沒有作用。

### 投擲物與 C4

| 名稱 | 引信（上手／下手） | 效果 |
|---|---|---|
| 閃光彈 | 1.4／1 秒 | 看得到爆炸的人會致盲，越正對越久（0.1–1.8 秒），越遠越短，85 格外無效 |
| 煙霧彈 | 停在地上時，最早 1.2 秒 | 煙霧半徑 6 格、高 4 格，持續 18 秒，最後 2 秒逐漸變淡，牆擋得住 |
| 破片手雷 | 1.5／1 秒 | 半徑 5.5 格，傷害 30（中心）到 5（邊緣），牆擋得住 |
| 燃燒手雷 | 落地即燃燒 | 沿地面擴散最多 4 格，可以跨過 1 格的高低差，牆與樓板擋得住；持續 7 秒，站在火上每 0.5 秒 5 傷害 |
| C4 爆炸 | 安裝後 50 秒（可設定） | 半徑 20 格，傷害 999 到 40，牆擋不住 |

丟出的力道在行為包 `entities/grenades/*.json` 的 `power`：上手 1.165、下手（蹲下）0.35，重力是 `gravity`（0.0482）。四個檔案要一起改，上手的力道與重力還有 `GrenadeFlight.h` 的 `SPEED`、`GRAVITY`。`GrenadeFlight.cpp` 的 `TILT` 是出手比準星高的角度，`MOVEMENT` 是加上自己移動速度的倍數，`JUMP` 是跳投加上的向上速度，`BOUNCE` 是反彈後剩下的速度比例。閃光彈的最遠距離是 `Flashbang.cpp` 的 `RANGE`。煙霧的大小在 `AreaEffectSystem.cpp` 的 `smokePuffs()`。

破片手雷與燃燒手雷也會傷害自己和隊友。拆除 C4 需要 6 秒，要在 1.5 格以內開始。

### 槍械定位

設計原則：**步槍在每個距離都可靠，便宜的槍只在一種距離強**：在那種場面能和步槍抗衡，離開就輸。手槍的傷害隨距離衰減。調整數值時請維持這個關係。傷害分三段距離：近（7 格內）、中（20 格內）、遠。

護甲讓每發子彈減傷後無條件進位，所以差 1 點傷害就可能多一發或少一發，調整後要重算所需發數。例如 Deagle 的頭部傷害是 29：輕型護甲兩發、重型三發；改成 30 時重型也只要兩發。

擊殺所需秒數（瞄準身體、敵人沒有護甲、滿血 40；「–」表示一個彈匣通常打不死）。自動武器按住不放而且不壓槍，手槍以客戶端的上限每 0.2 秒點一次，MDR 每 0.35 秒點一次；數值是模擬的中位數：

| 槍 | 定位 | 站立 4／12／30 格 | 蹲下 4／12／30 格 |
|---|---|---|---|
| Glock17 | 均衡 | 1.20／2.00／– | 1.20／1.40／– |
| USP-S | 均衡 | 1.00／1.20／– | 1.00／1.20／2.20 |
| Skorpion | 近 | 0.60／2.04／– | 0.60／1.44／– |
| Deagle | 近 | 0.60／–／– | 0.40／–／– |
| AK47 | 均衡 | 0.60／0.60／– | 0.60／0.60／0.60 |
| M4A4 | 均衡 | 0.60／0.60／– | 0.60／0.60／0.60 |
| MDR | 均衡 | 0.47／0.47／– | 0.47／0.47／0.70 |
| M249 | 均衡 | 0.44／0.44／– | 0.44／0.44／– |
| UMP45 | 近 | 0.42／0.84／– | 0.42／0.84／2.52 |
| P90 | 近 | 0.40／0.72／– | 0.40／0.64／2.56 |
| SG200 | 近 | 0／1.60／– | 0／0.80／– |
| Sawed-off | 近 | 0.30／–／– | 0／–／– |
| SSG 08 | 遠 | 0.90／0.90／0.90 | 同左 |
| AWP | 遠 | 0／0／0 | 同左 |

遠距離要放慢，等擴散收回再開下一發。每發都準的最短間隔，以及這樣打 30 格外的身體所需的秒數：

| 槍 | 間隔（秒） | 30 格 |
|---|---|---|
| Glock17 | 0.35 | 3.15 |
| USP-S | 0.33 | 2.31 |
| Deagle | 0.45 | 1.35 |
| AK47 | 0.25 | 1.00 |
| M4A4 | 0.24 | 1.44 |
| MDR（每輪三發，只有第一發完全準確） | 0.60 | 1.20 |
| M249 | 0.25 | 1.25 |
| UMP45 | 0.26 | 2.34 |
| P90 | 0.25 | 3.25 |
| Skorpion | 0.26 | – |

護甲對擊殺時間的影響（命中身體的發數／秒數，7–20 格，每發都命中，手槍每 0.2 秒點一次）。每發子彈減傷後無條件進位，所以傷害越低的子彈，護甲的效果越小：

| 槍 | 無護甲 | 輕型 | 重型 |
|---|---|---|---|
| Glock17 | 8／1.40 | 10／1.80 | 10／1.80 |
| USP-S | 7／1.20 | 8／1.40 | 10／1.80 |
| Deagle | 4／0.60 | 4／0.60 | 5／0.80 |
| AK47 | 5／0.60 | 5／0.60 | 7／0.90 |
| M4A4 | 6／0.60 | 7／0.72 | 8／0.84 |
| MDR | 6／0.47 | 7／0.70 | 8／0.76 |
| M249 | 5／0.44 | 6／0.55 | 7／0.66 |
| UMP45 | 7／0.84 | 8／0.98 | 10／1.26 |
| P90 | 10／0.72 | 10／0.72 | 14／1.04 |
| SSG 08 | 2／0.90 | 2／0.90 | 3／1.80 |
| AWP | 1／0.00 | 1／0.00 | 2／1.00 |

### 每回合的點數上限

半場第 1–4 回合預設依序為 8、20、33、35，加時賽每回合都是 35，可以用 `match.json` 的 `pointLimits` 調整。預設的上限與價格互相搭配，修改其中一邊時請一併檢查；第一回合的上限達到 9 時，手槍局就買得起主武器（UMP45）。各回合預期買得起的組合寫在 `EquipmentPointManager.cpp` 的註解。
