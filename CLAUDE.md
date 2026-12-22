# XBlockFire

Minecraft Bedrock 的 CS 類 FPS：LeviLamina C++20 插件（`src/`）加行為包與資源包（`packs/`）。
專案結構、建置、測試見 `docs/DEVELOPMENT.md`；各功能原理見 `docs/TECHNICAL.md`；數值見 `docs/CONFIGURATION.md`。

## 指令

```bash
export PATH="<LLVM 22>/bin:$PATH"; xmake -y   # 看到 build ok 才算成功，輸出在 bin/xblockfire/
python tools/rp/gen_rp.py                     # 重新產生 HUD、player.entity.json 等
scripts/deploy.sh <伺服器目錄>                # 省略目錄會部署到預設的正式伺服器；要先關閉伺服器
```

沒有自動化測試。改完至少要建置，並跑 DEVELOPMENT.md 的「伺服器煙霧測試」；畫面、手感、音效只能進遊戲確認。

## 規則

- 在 `develop` 開發；`main` 只放正式版，使用者要求發布時才動。
- commit 格式：`type(scope): 中文描述`。玩家感受得到的改動要寫進 `CHANGELOG.md` 的「未發布」。
- 遊戲邏輯（`src/xbf/game/`）透過 `src/xbf/api/` 存取遊戲世界；表單與指令可直接用 LeviLamina。
- 不使用 C++ 例外。跨 tick 保存 `PlayerId`／`ActorId`，不要保存 `Player*`／`Actor*`。

## 容易踩到的地方

- 資源包有許多檔案由 `tools/rp/*.py` 產生，要改腳本，不要改產出的檔案（對照表在 DEVELOPMENT.md）。
- 改了 `packs/` 的內容就要提高版本：`manifest.json` 的 header 與 module，以及 `scripts/deploy.sh`。否則客戶端會用快取的舊版。
- 改 `GunConfigs.cpp` 的舉槍或換彈時間後，要同步 `gen_gun_anim.py` 的時間並重新產生動畫。
- 地上槍枝的順序在 `gen_dropped_gun.py` 與 `DroppedWeapons.cpp` 必須相同。
- HUD 資料藏在標題文字裡，用大寫 G–S 編碼，通知文字不能含有這些字母（格式見 `TopBar.h`）。
- 工作目錄的檔案混用 CRLF 與 LF，用腳本取代多行文字前要先統一換行。
