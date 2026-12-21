# 設定說明

[← 回到 README](../README.md)

XBlockFire 的設定分成兩種：

- **設定檔**：放在 `<伺服器目錄>/mods/xblockfire/config/`，修改後重新啟動伺服器即可生效。
- **原始碼常數**：地圖、回合時間、武器數值等，修改後需要[重新建置](DEVELOPMENT.md#建置)。

## 設定檔

設定檔在第一次啟動時自動產生。欄位缺少或版本較舊時，插件會補上預設值並寫回檔案。

### `xray.json`：隊伍透視

| 欄位 | 預設 | 說明 |
|---|---|---|
| `enabled` | `true` | 是否啟用隊伍透視 |
| `mode` | `"los"` | `los`：伺服器判斷視線遮擋，被擋住顯示輪廓、看得到時顯示描邊（建議）。`always`：一律疊畫輪廓 |
| `outline` | `true` | `los` 模式下，是否替看得到的隊友顯示描邊 |
| `updateInterval` | `2` | 遮擋檢測的間隔（tick） |
| `refreshInterval` | `20` | 重送標記的間隔（tick），處理隊友重新進入視距時標記被重置的情形 |
| `maxDistance` | `160` | 超過這個距離的隊友不標記（格） |

運作原理見[技術說明 · 隊伍透視](TECHNICAL.md#隊伍透視與描邊)。

### `weapon.json`：武器

| 欄位 | 預設 | 說明 |
|---|---|---|
| `clientPredictedFire` | `true` | 自動武器與霰彈槍的第一發槍聲由客戶端立即播放。`false` 時所有槍聲都由伺服器送出 |
| `knife.damage` | `13` | 刀每一下的傷害（套用護甲前；玩家血量 40） |
| `knife.range` | `1.5` | 刀的攻擊距離（從眼睛到對方碰撞箱，格），可設定 0.5–4 |
| `knife.attacksPerSecond` | `3.0` | 按住右鍵時每秒攻擊次數，可設定 0.5–20 |
| `knife.moveSpeed` | `0.13` | 拿刀時的移動速度（原版預設 0.1；槍為 0.09–0.12） |

刀預設 13 傷害：無甲或輕甲 4 刀、重甲 5 刀擊殺。

## 地圖

地圖定義在 `src/xbf/game/settings/GameMaps.cpp`，每張地圖有編號、名稱、說明與出生點：

```cpp
{0, {
    0,                // 地圖編號（不可重複）
    "Melon Map",      // 名稱
    "A Good Map",     // 說明
    {
        {   // 爆破模式出生點
            {{130.5, 86, 28.5}, ...},   // Attacker
            {{178.5, 86, -15.5}, ...},  // Defender
            {{178.5, 86, -15.5}},       // Spectator
        },
        {   // 死鬥模式出生點
            {{130.5, 86, 28.5}, ...},   // Attacker
            {{178.5, 86, -15.5}, ...},  // Defender
        },
    },
}},
```

- **新增地圖**：照現有格式加一筆，地圖編號不可重複。
- **C4 包點**：不在設定中定義，而是在地圖裡放**紅石塊**（`minecraft:redstone_block`）。玩家站在紅石塊上方（或紅石塊在地面下的對應位置）時才能安裝 C4。

## 遊戲常數

| 檔案 | 內容 |
|---|---|
| `src/xbf/game/settings/Config.h` | 自動開始的最少人數（`AUTO_START_MIN_PLAYER`）、語言、除錯模式、特殊物品（隊伍盔甲）存放箱的位置與格子 |
| `src/xbf/game/core/mode/bombplant/BombPlantConfig.h` | 爆破模式各階段時間（等待 20 秒、購買 20 秒、回合 120 秒、C4 爆炸 50 秒、回合結束 10 秒）、勝利回合數（5）與換邊回合（第 4 回合後） |
| `src/xbf/game/core/mode/bombplant/EquipmentPointManager.cpp` | 爆破模式每回合的裝備點數上限：上下半場各自從頭計算，依序為 6、8、10、12；4:4 決勝局為 16 |
| `src/xbf/game/core/mode/deathmatch/DeathmatchConfig.h` | 死鬥時間（10 分鐘）、勝利擊殺數（50）、重生等待（5 秒）、投擲物補充間隔（30 秒）、護甲等級 |
| `src/xbf/game/ui/form/shop/ShopCatalog.cpp` | 商店商品：點數價格、放置格子、投擲物攜帶上限 |
| `src/xbf/game/combat/weapon/config/gun/GunConfigs.cpp` | 槍械數值：重量（移動速度）、舉槍時間、彈匣、射擊模式與射速、後座力、各距離各部位傷害、換彈時間、擴散 |

時間單位都是 tick（1 秒 = 20 tick）。

### 商店價格（點數）

| 商品 | 點數 | 備註 |
|---|---|---|
| Glock17 | 0 | 副武器 |
| Deagle | 4 | 副武器 |
| P90 | 5 | 主武器 |
| SG200 | 6 | 主武器 |
| AK47 / M4A4 | 8 | 主武器 |
| AWP | 12 | 主武器 |
| 閃光彈 | 1 | 最多 2 個 |
| 煙霧彈／破片手雷 | 2 | 最多 1 個 |
| 燃燒手雷 | 3 | 最多 1 個 |
| 輕型護甲 | 4 | 減傷 30% |
| 重型護甲 | 8 | 減傷 45% |
