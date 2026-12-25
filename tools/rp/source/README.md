# 模型與音效來源

`gen_guns.py` 使用的原始模型，沒有修改過。

## quaternius/

- 名稱：Low Poly Guns Pack（Ultimate Gun Pack，2019 年 7 月）
- 作者：Quaternius（由作者本人上傳）
- 來源：https://opengameart.org/content/low-poly-guns-pack
- 授權：CC0 1.0（公眾領域），https://creativecommons.org/publicdomain/zero/1.0/

| 檔案 | 用於 |
|---|---|
| `SubmachineGun_2` | UMP45 |
| `SubmachineGun_4` | Skorpion |
| `Bullpup_3` | MDR |
| `SniperRifle_4` | SSG 08 |
| `Shotgun_SawedOff` | Sawed-off |
| `Revolver_1` | Deagle |
| `Pistol_5` | USP-S（滅音器為本專案自製） |

## puresaltt/

- 名稱：fn p90，用於 P90
- 作者：puresaltt（https://sketchfab.com/PureSaltt）
- 來源：https://sketchfab.com/3d-models/fn-p90-b31ab8d0fd744b7d8263902ac1fe0e5e （glTF 格式，下載需登入）
- 授權：CC BY 4.0，http://creativecommons.org/licenses/by/4.0/ ；作者標示見同資料夾的 `license.txt`
- `gen_guns.py` 的 `load_gltf()` 把共平面的三角形併成四邊形（3,091 → 1,712 面），外形不變

M249 與刀是本專案自製的模型，直接寫在 `gen_guns.py`。所有貼圖與圖示也由該腳本產生。

## 音效（`gen_sounds.py`）

資源包的所有音效都由這個腳本從下列免費素材剪輯、混合或直接合成（C4 的嗶聲、擊殺與勝負音效、火焰、掏槍的布料聲）。素材沒有放進儲存庫，重新產生時請依下列檔名放在同一個資料夾：

```
<資料夾>/snake/      槍聲與換彈      <資料夾>/kenney/  金屬與按鍵聲
<資料夾>/firearms/   爆炸的衝擊聲    <資料夾>/voice/   語音
<資料夾>/sse/        機械、爆炸、氣體      <資料夾>/rpg/     衣料、金屬扣
```

### `snake/`：所有槍的開槍、換彈、掏槍與空槍聲

- 名稱：Snake's Authentic Gun Sounds（第一包）、Snake's SECOND Authentic Gun Sounds Pack（第二包）
- 作者：SnakeF8（F8 Studios）
- 來源：https://f8studios.itch.io/snakes-authentic-gun-sounds 、https://f8studios.itch.io/snakes-second-authentic-gun-sounds-pack （免費，需手動下載）
- 授權：兩個頁面都寫明可用於商業用途、不需署名、可直接使用或修改；作者另在第二包的留言中表示是公眾領域
- 把兩個 zip 裡 `WAV` 資料夾的檔案複製到 `snake/`，檔名不變。使用的檔案見腳本中的 `FIRE`、`silenced()`、`PARTS` 與 `empty()`

| 槍聲錄音 | 用於 |
|---|---|
| `9mm Single` | Glock17、USP-S、Skorpion、UMP45、P90、Deagle |
| `22LR Single WAV` | USP-S、Skorpion、P90 |
| `556 Single WAV` | M4A4、M249、MDR |
| `762x39 Single WAV` | AK47 |
| `762x54r Single WAV` | AWP |
| `308 Single` | SSG 08、MDR、Deagle、AWP |
| `20 Gauge Single` | SG200、Sawed-off |

### `firearms/`：爆炸的衝擊聲

- 名稱：The Free Firearm Sound Library（Prepared SFX Library，2014 年）
- 作者：Ben Jaszczak、Brian Nelson、Kevin Heras、Matthew Nanney（Still North Media）
- 來源：https://opengameart.org/content/the-free-firearm-sound-library ；下載自作者的 [MediaFire 資料夾](https://www.mediafire.com/folder/p3uh49jhsrm8e)
- 授權：CC0 1.0（公眾領域），https://creativecommons.org/publicdomain/zero/1.0/

檔名是錄音編號加 `.wav`：破片手雷使用 `O_21P`（Benelli Nova），C4 爆炸使用 `N_30P`（Mossberg），閃光彈使用 `D_32P`（AR-15）。

### `sse/`：爆炸、煙霧、拆除 C4

- 名稱：SSE Library（電影音效錄音帶的數位化，錄音來自 Sunset Editorial／USC，由 Craig Smith 提供）
- 來源：`https://archive.org/details/SSE_Library_<分類>`，例如 https://archive.org/details/SSE_Library_EXPLOSIONS（上傳者 Jason Scott）
- 授權：各頁面標示 CC0 1.0（公眾領域）。這是上傳者的標示，不是原錄音者本人上傳。

| 檔名（`.wav`） | 分類 | 原始檔案 |
|---|---|---|
| `exp-hand` | EXPLOSIONS | `REAL/EXPLReal_Hand grenade; 3 explosions_CHS_USC.wav` |
| `exp-sharp` | EXPLOSIONS | `REAL/EXPLReal_Heavy sharp explosion with reverb_CS_USC.wav` |
| `exp-debris` | EXPLOSIONS | `REAL/EXPLReal_Large explosion with debris_CS_USC.wav` |
| `exp-violent` | EXPLOSIONS | `REAL/EXPLReal_Violent explosion and debris; 2 takes_CHS_USC.wav` |
| `co2-long` | AIR | `BURST/AIRBrst_Carbon dioxide fire extinguisher; long blast_CS_USC.wav` |
| `lock` | MECHANICAL | `LOCK/MECHLock_Lock opens; could be door; gun or other small_CS_USC.wav` |

### `kenney/`：金屬撞擊、玻璃、按鍵

- 名稱：Impact Sounds、Interface Sounds
- 作者：Kenney（https://kenney.nl/assets/impact-sounds 、https://kenney.nl/assets/interface-sounds ）；下載自 GitHub 上的鏡像 `Boyquotes/kenney-impact-sounds-for-godot` 與 `Calinou/kenney-interface-sounds`
- 授權：CC0 1.0（公眾領域）
- 檔名與原始檔案相同，改成小寫加底線（例如 `impactMetal_medium_004` → `impact_metal_medium_004`）。使用 `impact_{glass,generic,mining,plate}_*` 與 `click_001`。

### `rpg/`：投擲物的拉保險與丟出聲

- 名稱：50 RPG sound effects
- 作者：Kenney（由作者本人上傳）
- 來源：https://opengameart.org/content/50-rpg-sound-effects
- 授權：CC0 1.0（公眾領域）
- 檔名不變。使用 `cloth2`、`cloth4`、`clothBelt2`、`metalClick`、`metalLatch`

### `voice/`：語音

- 由 [Piper](https://github.com/OHF-Voice/piper1-gpl) 產生，聲音為 `en_US-norman-medium`；模型說明標示訓練資料來自 LibriVox，授權為公眾領域
- `planted.wav`：The bomb has been planted. ／ `defused.wav`：The bomb has been defused. ／ `thirty.wav`：Thirty seconds remaining.
