# XBlockFire

Minecraft Bedrock 的 CS 類 FPS：LeviLamina C++20 插件（`src/`）加行為包與資源包（`packs/`）。
專案結構、建置、測試見 `docs/DEVELOPMENT.md`；各功能原理見 `docs/TECHNICAL.md`；數值見 `docs/CONFIGURATION.md`；規則、操作、指令見 `docs/GUIDE.md`。

## 指令

```bash
export PATH="<LLVM 22>/bin:$PATH"
xmake f -y -p windows -a x64 -m release       # 新的 clone 要先執行一次，否則 Git Bash 會被當成 mingw
xmake -y                                      # 看到 build ok 才算成功，輸出在 bin/xblockfire/
xmake test                                    # 自動化測試（tests/），不需要伺服器
python scripts/check.py                       # 分層、兩邊重複的數值、包的版本、產生的檔案是不是最新的
python scripts/smoke_test.py <測試目錄>       # 在測試用的伺服器副本上實際跑一遍；第一次先用 --prepare 建立
python tools/rp/gen_rp.py                     # 重新產生 HUD、player.entity.json 等
scripts/deploy.sh <伺服器目錄>                # 省略目錄會部署到預設的正式伺服器；要先關閉伺服器
```

改完至少要建置、通過 `xmake test` 與 `scripts/check.py`，並跑 DEVELOPMENT.md 的「伺服器煙霧測試」；修正 `game/` 的錯誤時，先寫出會失敗的測試。畫面、手感、音效只能進遊戲確認。

## 規則

- 新功能與修正從 `dev/<版本>`（目前是 `dev/1.1.0`）開 `feat/<名稱>`、`fix/<名稱>` 分支，完成後合併回去；`main` 只放正式版，使用者要求發布時才動。
- commit 格式：`type(scope): 中文描述`。玩家感受得到的改動要寫進 `CHANGELOG.md` 的「未發布」：併入同主題的那一條，只寫大概，寫法見 DEVELOPMENT.md「更新紀錄與 release note」。
- 遊戲邏輯（`src/xbf/game/`）透過 `src/xbf/api/` 存取遊戲世界；表單與指令可直接用 LeviLamina。
- `game/` 的引用只能由上往下：ui → command → core → combat → event → player → media → util → settings → api。core、combat、player 不引用 `ui`，要通知畫面就用 `event/GameEvents.h`；改完引用後執行 `python scripts/include_graph.py`。
- 不使用 C++ 例外。跨 tick 保存 `PlayerId`／`ActorId`，不要保存 `Player*`／`Actor*`。

## 容易踩到的地方

- 資源包有許多檔案由 `tools/rp/*.py` 產生，要改腳本，不要改產出的檔案（對照表在 DEVELOPMENT.md）。
- 改了 `packs/` 的內容就要提高 `manifest.json` 的版本（header 與 module），否則客戶端會用快取的舊版。
- 槍、刀的時間同時存在於插件與資源包／行為包，要一起改的地方見 `docs/CONFIGURATION.md`「要一起修改的地方」；新增槍的步驟見 DEVELOPMENT.md。
- 槍的編號順序在 `gen_dropped_gun.py` 的 `ORDER` 與 `GunConfigs.h` 的 `kGunOrder` 必須相同。
- HUD 資料藏在標題文字裡，用大寫 G–S 編碼，通知文字不能含有這些字母（格式見 `TopBar.h`）。
