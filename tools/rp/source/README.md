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

M249 是本專案自製的模型，直接寫在 `gen_guns.py`。所有貼圖與圖示也由該腳本產生。

## 音效（`gen_sounds.py`）

資源包的所有音效都由這個腳本從下列免費素材剪輯、混合或直接合成（C4 的嗶聲、火焰、布料與揮動聲）。素材沒有放進儲存庫，重新產生時請依下列檔名放在同一個資料夾：

```
<資料夾>/firearms/  槍聲            <資料夾>/kenney/  金屬與按鍵聲
<資料夾>/sse/       機械、爆炸、氣體  <資料夾>/voice/   語音
```

### `firearms/`：槍聲與爆炸的衝擊聲

- 名稱：The Free Firearm Sound Library（Prepared SFX Library，2014 年）
- 作者：Ben Jaszczak、Brian Nelson、Kevin Heras、Matthew Nanney（Still North Media）
- 來源：https://opengameart.org/content/the-free-firearm-sound-library ；下載自作者的 [MediaFire 資料夾](https://www.mediafire.com/folder/p3uh49jhsrm8e)
- 授權：CC0 1.0（公眾領域），https://creativecommons.org/publicdomain/zero/1.0/

檔名是錄音編號加 `.wav`：

| 槍 | 近距離錄音 | 遠距離錄音（回音） | 錄音的槍 |
|---|---|---|---|
| Glock17 | `X_39P` | `X_31P` | Walther PPQ（9 mm） |
| USP-S | `R_35P` | `X_31P` | Ruger Mark III（.22）、Walther PPQ（9 mm） |
| Skorpion | `F_47P` | `F_41P` | Bersa（.380） |
| Deagle | `A_42P` | `I_17P` | M1911（.45）、Marlin 336（.30-30） |
| AK47 | `C_28P` | `C_31P` | AK-47 |
| M4A4 | `D_32P` | `D_24P` | AR-15（5.56 mm） |
| MDR | `T_27P` | `T_17P` | Savage Model 10（.300 AAC Blackout） |
| M249 | `C_28P` | `D_24P` | AK-47、AR-15（5.56 mm） |
| UMP45 | `A_42P` | `A_34P` | M1911（.45） |
| P90 | `P_30P` | `G_20P` | PPSh、Carl Gustav M45（衝鋒槍） |
| SG200 | `N_30P` | `N_26P` | Mossberg（12 gauge） |
| Sawed-off | `O_21P` | `O_17P` | Benelli Nova（12 gauge） |
| SSG 08 | `W_29P` | `W_24P` | Tikka T3（.30-06） |
| AWP | `M_21P` | `M_26P` | Mosin-Nagant |

破片手雷另外使用 `O_21P`，C4 爆炸使用 `N_30P`，閃光彈使用 `D_32P`。

### `sse/`：換彈、掏槍、爆炸、煙霧

- 名稱：SSE Library（電影音效錄音帶的數位化，錄音來自 Sunset Editorial／USC，由 Craig Smith 提供）
- 來源：`https://archive.org/details/SSE_Library_<分類>`，例如 https://archive.org/details/SSE_Library_GUNS（上傳者 Jason Scott）
- 授權：各頁面標示 CC0 1.0（公眾領域）。這是上傳者的標示，不是原錄音者本人上傳。

| 檔名（`.wav`） | 分類 | 原始檔案 |
|---|---|---|
| `exp-hand` | EXPLOSIONS | `REAL/EXPLReal_Hand grenade; 3 explosions_CHS_USC.wav` |
| `exp-sharp` | EXPLOSIONS | `REAL/EXPLReal_Heavy sharp explosion with reverb_CS_USC.wav` |
| `exp-debris` | EXPLOSIONS | `REAL/EXPLReal_Large explosion with debris_CS_USC.wav` |
| `exp-violent` | EXPLOSIONS | `REAL/EXPLReal_Violent explosion and debris; 2 takes_CHS_USC.wav` |
| `co2-long` | AIR | `BURST/AIRBrst_Carbon dioxide fire extinguisher; long blast_CS_USC.wav` |
| `lock` | MECHANICAL | `LOCK/MECHLock_Lock opens; could be door; gun or other small_CS_USC.wav` |
| `armor` | WEAPONS | `ARMOR/WEAPArmr_metal armor helmet open & close; hinges and_CS_USC.wav` |
| `chain` | CHAINS | `MOVEMENT/CHAINMvmt_Rattling chains or spurs; high metal clinks_CS_USC.wav` |
| `g-hammer` | GUNS | `MECHANISM/GUNMech_38 colt; pistol pulling back hammer; open_CS_USC.wav` |
| `g-cock` | GUNS | `MECHANISM/GUNMech_Cocking a rifle; indoors_CS_USC.wav` |
| `g-bolt` | GUNS | `MECHANISM/GUNMech_Cocking bolt action rifle; indoors_CS_USC.wav` |
| `g-shotgun` | GUNS | `MECHANISM/GUNMech_Loading shotgun; indoors_CS_USC.wav` |
| `g-revolver` | GUNS | `MECHANISM/GUNMech_Pistol revolvers spins and fires without_CS_USC.wav` |
| `g-slide` | GUNS | `MECHANISM/GUNMech_Slide breech pistol; indoors_CS_USC.wav` |

### `kenney/`：金屬撞擊、玻璃、按鍵

- 名稱：Impact Sounds、Interface Sounds
- 作者：Kenney（https://kenney.nl/assets/impact-sounds 、https://kenney.nl/assets/interface-sounds ）；下載自 GitHub 上的鏡像 `Boyquotes/kenney-impact-sounds-for-godot` 與 `Calinou/kenney-interface-sounds`
- 授權：CC0 1.0（公眾領域）
- 檔名與原始檔案相同，改成小寫加底線（例如 `impactMetal_medium_004` → `impact_metal_medium_004`）。使用 `impact_{metal,tin,glass,generic}_*` 與 `click_001`。

### `voice/`：語音

- 由 [Piper](https://github.com/OHF-Voice/piper1-gpl) 產生，聲音為 `en_US-norman-medium`；模型說明標示訓練資料來自 LibriVox，授權為公眾領域
- `planted.wav`：The bomb has been planted. ／ `defused.wav`：The bomb has been defused. ／ `thirty.wav`：Thirty seconds remaining.
