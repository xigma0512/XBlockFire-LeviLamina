<div align='center'>
  <a href="https://github.com/xigma0512/XBlockFire">
    <img src="images/logo.png" alt="logo" width="250" height="250">
  </a>
</div>

<br />
<div align="center">
<h1 align="center">XBlockFire</h1>

  <p align="center">
    一款基於 Minecraft Bedrock Edition 所打造的第一人稱射擊（FPS）遊戲 —— LeviLamina 原生插件版。
    <br />
    <a href="https://github.com/xigma0512/XBlockFire/issues/new?labels=bug&template=bug-report---.md">回報錯誤</a>
    &middot;
    <a href="https://github.com/xigma0512/XBlockFire/issues/new?labels=enhancement&template=feature-request---.md">功能請求</a>
    &middot;
    <a href="docs/DEVELOPMENT.md">開發文件</a>
  </p>
</div>

## 簡介

**XBlockFire** 是一個開源專案，旨在把第一人稱射擊遊戲帶進 Minecraft Bedrock Edition。

本版本把原本以 Script API 撰寫的附加包，完整移植成 [LeviLamina](https://github.com/LiteLDev/LeviLamina) 的原生 C++ 插件，運行在 Bedrock Dedicated Server（BDS）上。原生插件可以直接處理封包與遊戲內部狀態，因此能做到 Script API 做不到的事，例如**只有隊友看得到的透視輪廓**和**幾乎零延遲的射擊回饋**。

### 特色

**遊戲模式**

* **BombPlant（爆破模式）**：進攻方安裝 C4，防守方阻止或拆除。每回合先用裝備點數在單頁商店購買裝備（再點一次即可退還），先拿下 5 回合的隊伍獲勝；第 4 回合後攻守互換，打到 4:4 時由抽籤決定決勝局的攻守。
* **Deathmatch（團隊死鬥）**：快速重生、免費換槍、投擲物定時補充。先達到 50 殺，或 10 分鐘結束時擊殺較多的隊伍獲勝；平手進入驟死賽，先領先者獲勝。

**武器**

* **14 款槍械，定位分明**：步槍在各種距離都可靠；便宜的槍只擅長一種距離，近距離的贏得過步槍，遠距離的幾乎不衰減，離開擅長的距離就很弱。每把槍都有掏槍、開槍與換彈動作。
  * 均衡：AK47、M4A4、MDR（三連發）、M249（100 發，蹲下才準）、Glock17
  * 近距離：UMP45、P90、SG200、Skorpion（全自動手槍）、Sawed-off（雙管，兩發，副武器）
  * 遠距離：AWP、SSG 08（便宜的輕型狙擊槍）、Deagle、USP-S（滅音，沒有彈道）
* **4 種投擲物**：煙霧彈、閃光彈、破片手雷、燃燒手雷。被閃光彈閃到的玩家頭部會發出白光，其他人看得出來。
* **近戰刀**：按住右鍵連續攻擊面前的敵人。
* **低延遲射擊**：開火判定、傷害與回饋在同一個 tick 完成，自動武器的第一發槍聲由客戶端立即播放。
* **延遲補償**：子彈以射手當時看到的敵人位置判定，瞄準移動中的敵人不用抓提前量。
* **0.01 秒精度的槍械**：射速、舉槍、換彈以每秒 100 次的時鐘計時，不受 Minecraft 每秒 20 tick 的限制。
* **按 Q 換彈**：Bedrock 不會把 R 鍵傳給伺服器，改用丟棄鍵 Q；開鏡或連射中也能立即中斷並換彈。
* **死亡掉落**：爆破模式中，陣亡時掉落一把槍（保留子彈）與身上的投擲物，其他玩家可以撿起來用。

**資訊顯示**

* **隊伍透視**：隊友被牆擋住時顯示綠色輪廓，看得到時顯示綠色描邊，敵方的客戶端完全收不到這些資訊。進攻方也能隔牆看到 C4 的外框；已安裝的 C4 會冒煙並隨倒數閃爍紅光，幫助防守方找到位置。
* **頂部計分列**：雙方比分、存活人數、回合時間與 C4 狀態。
* **小地圖**：畫面左上角顯示目前地圖、自己的位置與方向，以及隊友；進攻方還能看到已安裝或掉落的 C4。敵人不會出現在上面。
* **擊殺訊息**：畫面右上角列出誰用什麼武器擊殺了誰，並標示爆頭；自己的擊殺以綠底標示，自己的死亡以紅底標示。
* **玩家列表**：畫面右側列出所有玩家的隊伍顏色、延遲（ping）與擊殺／死亡／助攻數。
* **聊天隊伍標示**：玩家說話時顯示所屬隊伍，並以隊伍顏色區分。
* **比賽結算**：每位玩家的擊殺、死亡、助攻、傷害、爆頭率，以及裝包與拆包次數。

**管理與測試**

* **大廳選單**：用指南針選擇隊伍、地圖與模式。
* **測試工具**：管理員可以加入機器人，或在比賽外直接取得武器。

## 開始使用

### 需求

| 項目 | 版本 |
|---|---|
| Bedrock Dedicated Server | 26.60 |
| LeviLamina | 26.60.14 |
| 遊戲客戶端 | 能連線到 BDS 26.60 的版本 |

### 安裝

1. 依照 [LeviLamina 文件](https://lamina.levimc.org/) 架好 LeviLamina 伺服器。
2. 建置插件（見[開發文件 · 建置](docs/DEVELOPMENT.md#建置)）。
3. 解壓地圖 `xblockfire.mcworld`，用部署腳本安裝世界、行為包、資源包與插件：

    ```bash
    WORLD_SRC=<解壓後的 xblockfire.mcworld 目錄> scripts/deploy.sh <伺服器目錄>
    ```

4. 啟動伺服器。玩家連線時會被要求下載資源包（`texturepack-required=true`）。

部署腳本做了哪些事，見[開發文件 · 部署](docs/DEVELOPMENT.md#部署)。

## 遊玩方式

### 比賽流程

1. 玩家進入伺服器後在大廳等待。滿 10 人（不含選擇觀戰的玩家）且兩隊都湊得出人時，開始 20 秒倒數，條件不足就取消；管理員也可以隨時強制開始。
2. 比賽開始時，選好隊伍的玩家留在自己選的隊伍，沒選的人隨機分配，讓兩隊人數盡量平均。選擇觀戰的玩家不參賽。
   比賽中全員無法奔跑，也不會自然回血。
3. 爆破模式每回合先有 10 秒的購買階段，接著是 120 秒的戰鬥（開始後 20 秒內還沒移動或開槍的玩家仍可購買）；C4 安裝後 50 秒爆炸。死鬥則是準備 10 秒後開始。
4. 比賽結束後顯示結算頁面，全員回到大廳。

### 操作

| 操作 | 動作 |
|---|---|
| 右鍵（按住） | 開火；自動武器按住連射 |
| 蹲下 | 瞄準，降低擴散與後座力 |
| AWP、SSG 08：按住右鍵 → 放開 | 開鏡 → 開火 |
| MDR：右鍵 | 一次三連發 |
| Q（丟棄鍵） | 換彈 |
| 換到投擲物、刀、C4 | 和槍一樣要先舉起，0.4 秒後才能使用（經驗條顯示進度） |
| 刀：右鍵（按住） | 攻擊面前 1.5 格內的敵人，每 0.5 秒一下 |
| 投擲物：右鍵 | 投出（站著為上手投擲，蹲下為下手拋出） |
| 左鍵點地上的槍或 C4 | 撿起 |
| C4：在包點按住右鍵 | 安裝 C4（3.5 秒；包點以地面下的紅石塊標記） |
| 拆彈器：在 C4 旁按住右鍵 | 拆除 C4（5 秒） |
| 羽毛：右鍵 | 開啟商店（爆破模式的購買階段，以及之後 20 秒內還沒移動或開槍時；死鬥每次重生後 10 秒內） |
| 指南針：右鍵 | 開啟大廳選單（隊伍、地圖、模式） |

### 快捷欄

| 格子 | 內容 |
|---|---|
| 1 | 主武器 |
| 2 | 副武器（預設 Glock17） |
| 3 | 刀 |
| 4 | C4（進攻方其中一人）／拆彈器（防守方） |
| 5–8 | 煙霧彈、閃光彈、破片手雷、燃燒手雷 |
| 9 | 商店（羽毛） |

### 指令

| 指令 | 權限 | 說明 |
|---|---|---|
| `/xblockfire:select_team <team>` | 所有人 | 選擇隊伍（Attacker／Defender／Spectator，`Auto` 為取消選擇、開始時自動分配） |
| `/xblockfire:forcestart` | 管理員 | 強制開始遊戲 |
| `/xblockfire:admin.select_team <player> <team>` | 管理員 | 指定玩家的隊伍 |
| `/xblockfire:setting.gamemode <mode>` | 管理員 | 設定遊戲模式 |
| `/xblockfire:setting.gamemap <map_id>` | 管理員 | 設定地圖：`0` Melon Map、`1` CS:GO DUST II（新增地圖見[設定說明](docs/CONFIGURATION.md#地圖)） |
| `/xblockfire:bot.add <attacker\|defender> [數量]` | 管理員 | 新增測試機器人（一次最多 16 個） |
| `/xblockfire:bot.remove <名稱>` | 管理員 | 移除指定機器人 |
| `/xblockfire:bot.clear` | 管理員 | 移除所有機器人 |
| `/xblockfire:bot.list` | 管理員 | 列出機器人與所屬隊伍 |
| `/xblockfire:lagtest` | 管理員 | 在大廳測量客戶端的移動平滑時間，用來檢查延遲補償的設定；再輸入一次結束 |
| `/xblockfire:aimtest [old\|latest\|wait]` | 管理員 | 顯示自己每一槍的方向誤差（再輸入一次關閉）；加上參數則切換彈道方向的取得方式 |
| `/xblockfire:debug.weapon <武器> [玩家]` | 管理員 | 在大廳取得武器來測試，備彈無限；武器填 `clear` 可收回 |

大部分操作也能直接在大廳選單（指南針）中完成。

## 設定

插件的設定檔在 `<伺服器目錄>/mods/xblockfire/config/`，第一次啟動時會自動產生：

* **`xray.json`**：隊伍透視的開關、顯示模式、更新間隔與最遠距離。
* **`weapon.json`**：客戶端預測開火的開關、移動速度的總倍率、延遲補償，以及刀的傷害、距離、攻速與移動速度。

地圖（出生點）、回合時間、勝利條件等遊戲常數寫在原始碼中，修改後需要重新建置。所有可調整的項目見[設定說明](docs/CONFIGURATION.md)。

## 文件

| 文件 | 內容 |
|---|---|
| [設定說明](docs/CONFIGURATION.md) | 設定檔欄位、地圖、遊戲常數、商店價格與點數上限 |
| [開發文件](docs/DEVELOPMENT.md) | 建置、部署、專案結構、資源包產生工具、測試方式 |
| [技術說明](docs/TECHNICAL.md) | 各項功能的實作原理 |
| [效能紀錄](docs/PERFORMANCE.md) | 效能測量結果與試過的最佳化 |
| [更新紀錄](CHANGELOG.md) | 各正式版的變更 |
| [移植資料](docs/porting/README.md) | 從 Script API 版本移植時的約定、檔案對照與原版規格（歷史資料） |

## 授權

本專案採用 Apache-2.0 授權條款。更多資訊請參閱 [LICENSE](LICENSE)。

## 貢獻

* **回報問題或建議功能**：發現錯誤、有疑問或有新功能的想法，歡迎到 [Issue](https://github.com/xigma0512/XBlockFire/issues/new) 頁面提出。
* **提供資源**：歡迎提供換彈、射擊、切槍等動畫，高品質的 3D 槍械模型，以及射擊、換彈、上膛等音效。如果你知道哪裡有高品質的免費或開源資源，也請[聯繫我們](#聯繫)。
* **參與開發**：請先閱讀[開發文件](docs/DEVELOPMENT.md)。

## 聯繫

**Discord**：@xigma0512

**Discord 社群**：https://discord.gg/6d98pFWhgY

**專案連結**：https://github.com/xigma0512/XBlockFire
