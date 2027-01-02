<div align='center'>
  <a href="https://github.com/xigma0512/XBlockFire-LeviLamina">
    <img src="images/logo.png" alt="logo" width="250" height="250">
  </a>
</div>

<br />
<div align="center">
<h1 align="center">XBlockFire</h1>

  <p align="center">
    一款基於 Minecraft Bedrock Edition 所打造的第一人稱射擊（FPS）遊戲 —— LeviLamina 原生插件版。
    <br />
    <a href="https://github.com/xigma0512/XBlockFire-LeviLamina/issues/new?labels=bug&template=bug-report---.md">回報錯誤</a>
    &middot;
    <a href="https://github.com/xigma0512/XBlockFire-LeviLamina/issues/new?labels=enhancement&template=feature-request---.md">功能請求</a>
    &middot;
    <a href="docs/DEVELOPMENT.md">開發文件</a>
  </p>
</div>

## 專案簡介

**XBlockFire** 是在 Minecraft 基岩版裡玩的 CS 類射擊遊戲。兩隊玩家拿著槍和投擲物對戰，一隊想辦法安裝 C4，另一隊負責阻止。

遊戲有兩種模式：

* **爆破模式**：進攻方要在包點安裝 C4 並守到爆炸，防守方要阻止安裝或把 C4 拆掉。每回合開始前用點數買裝備，陣亡後要等下一回合。先贏 5 回合的隊伍獲勝，4:4 時進入加時賽（管理員可以調整）。
* **團隊死鬥**：陣亡 5 秒後重生，換槍免費。先拿到 50 殺的隊伍獲勝。

目前有 14 把槍、4 種投擲物（煙霧彈、閃光彈、破片手雷、燃燒手雷）和 5 張地圖：

| 地圖 | 作者 |
|---|---|
| Melon Map | xigma0512 |
| [Dust II v0.6.2](https://www.planetminecraft.com/project/dust-ii-new-5111316/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |
| [Inferno CS2](https://www.planetminecraft.com/project/inferno-cs2/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |
| [Mirage CS2](https://www.planetminecraft.com/project/de-mirage-cs-go/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |
| [Cache CS2](https://www.planetminecraft.com/project/cache-cs2-6949480/) | [\_Codre\_](https://www.planetminecraft.com/member/_codre_/) |

\_Codre\_ 的地圖由 Java 版轉為基岩版。

遊戲以 [LeviLamina](https://github.com/LiteLDev/LeviLamina) 的 C++ 插件製作，在伺服器上執行。玩家用一般的 Minecraft 加入即可，不用另外安裝東西。

## 如何遊玩

1. 加入伺服器，進入時同意下載資源包。
2. 在大廳拿著指南針按右鍵，選擇隊伍。
3. 人數足夠後（預設 10 人）自動開始倒數，管理員也可以直接開始。管理員用大廳裡的時鐘調整比賽規則。

常用的操作：

| 操作 | 動作 |
|---|---|
| 按住右鍵 | 開火、丟投擲物、安裝或拆除 C4 |
| 蹲下 | 瞄準，子彈更集中 |
| Q | 換彈 |
| 左鍵點地上的槍 | 撿起；沒有主武器時碰到主武器也會撿起 |
| 拿羽毛按右鍵 | 開啟商店 |

狙擊槍要按住右鍵開鏡，放開才會開火。勝負規則、全部操作與指令見[玩法說明](docs/GUIDE.md)。

## 如何架設伺服器

需要 Bedrock Dedicated Server 26.60 與 LeviLamina 26.60.14。

1. 依照 [LeviLamina 文件](https://lamina.levimc.org/)架好伺服器，並先關閉伺服器。
2. 到 [Releases](https://github.com/xigma0512/XBlockFire-LeviLamina/releases) 下載最新的 zip，裡面已包含插件、地圖、行為包與資源包。
3. 解壓後把 `mods` 和 `worlds` 複製到伺服器目錄。
4. 修改 `server.properties`：

    ```properties
    level-name=xblockfire
    texturepack-required=true
    transport=nethernet
    view-distance=12
    tick-distance=6
    ```

5. 啟動伺服器。

### 升級舊版

地圖存在世界裡，所以世界也要換成新版附的。

1. 關閉伺服器。
2. 把舊世界 `worlds/xblockfire` 改名當作備份，例如 `worlds/xblockfire.backup`。不要直接覆蓋，新舊世界的檔案混在一起可能會損壞。
3. 下載最新的 zip，把 `mods` 和 `worlds` 複製到伺服器目錄，同名的檔案選擇取代。`mods/xblockfire/config` 裡的設定會保留。
4. 對照上面的步驟 4 檢查 `server.properties`，再看[更新紀錄](CHANGELOG.md)有沒有要自己調整的設定。
5. 啟動伺服器，確認正常後再刪除備份。

舊世界裡自己加的東西不會帶到新世界。

想自己從原始碼建置，見[開發文件](docs/DEVELOPMENT.md)。

## 其他文件

| 文件 | 內容 |
|---|---|
| [玩法說明](docs/GUIDE.md) | 比賽規則、操作、指令 |
| [設定說明](docs/CONFIGURATION.md) | 設定檔、武器數值、商店價格 |
| [開發文件](docs/DEVELOPMENT.md) | 建置、部署、專案結構、測試 |
| [技術說明](docs/TECHNICAL.md) | 各項功能的實作原理 |
| [效能紀錄](docs/PERFORMANCE.md) | 效能測量結果 |
| [更新紀錄](CHANGELOG.md) | 各版本的變更 |

## 貢獻

* **回報問題或建議功能**：到 [Issue](https://github.com/xigma0512/XBlockFire-LeviLamina/issues/new) 頁面提出。
* **提供素材**：歡迎提供槍械模型、動畫與音效。
* **參與開發**：請先閱讀[開發文件](docs/DEVELOPMENT.md)。

聯繫方式：[Discord 社群](https://discord.gg/6d98pFWhgY)，或 Discord `@xigma0512`。

## 授權

本專案的程式碼採用 [Apache-2.0](LICENSE) 授權條款。這項授權不適用於地圖，地圖的權利屬於各自的作者（見[專案簡介](#專案簡介)）；模型與音效有各自的授權，見 [Licenses.md](packs/resource_pack/Licenses.md)。
