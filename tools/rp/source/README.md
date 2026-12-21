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

## 槍聲（`gen_gun_sounds.py fire`）

- 名稱：The Free Firearm Sound Library（Prepared SFX Library，2014 年）
- 作者：Ben Jaszczak、Brian Nelson、Kevin Heras、Matthew Nanney（Still North Media）
- 來源：https://opengameart.org/content/the-free-firearm-sound-library ；下載自作者的 [MediaFire 資料夾](https://www.mediafire.com/folder/p3uh49jhsrm8e)
- 授權：CC0 1.0（公眾領域），https://creativecommons.org/publicdomain/zero/1.0/

錄音檔沒有放進儲存庫。要重新產生時，把下列檔案放在同一個資料夾：

| 槍 | 近距離錄音 | 中距離錄音（回音） | 錄音的槍 |
|---|---|---|---|
| UMP45 | `A_42P` | `A_34P` | M1911（.45） |
| Skorpion | `X_39P` | `X_31P` | Walther PPQ（9 mm） |
| MDR | `D_32P` | `D_24P` | AR-15（5.56 mm） |
| M249 | `C_28P` | `D_24P` | AK-47、AR-15 |
| SSG 08 | `W_29P` | `W_24P` | Tikka T3（.30-06） |
| Sawed-off | `O_21P` | `O_17P` | Benelli Nova（12 gauge） |
| USP-S | `R_35P` | `X_31P` | Ruger Mark III（.22）、Walther PPQ |

## 換彈聲（`gen_gun_sounds.py reload`）

- 名稱：SSE Library: GUNS（電影音效錄音帶的數位化，錄音來自 Sunset Editorial／USC，由 Craig Smith 提供）
- 來源：https://archive.org/details/SSE_Library_GUNS（上傳者 Jason Scott）
- 授權：頁面標示 CC0 1.0（公眾領域）。這是上傳者的標示，不是原錄音者本人上傳。

錄音檔沒有放進儲存庫。要重新產生時，從上面的頁面下載並改成下列檔名：

| 檔名 | 原始檔案 | 用於 |
|---|---|---|
| `reload-clip.wav` | `MECHANISM/GUNMech_Loading a clip into a rifle_CS_USC.wav` | UMP45、MDR、M249、SSG 08 換彈 |
| `reload-bolt.wav` | `MECHANISM/GUNMech_Cocking bolt action rifle; indoors_CS_USC.wav` | UMP45、M249、SSG 08 換彈 |
| `reload-shotg.wav` | `MECHANISM/GUNMech_Loading shotgun; indoors_CS_USC.wav` | Sawed-off、M249 換彈 |
| `reload-pistol.wav` | `MECHANISM/GUNMech_Slide breech pistol; indoors_CS_USC.wav` | Skorpion、USP-S 換彈 |
