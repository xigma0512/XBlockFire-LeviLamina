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

## 槍聲與換彈聲（`gen_gun_sounds.py`）

- 名稱：SSE Library: GUNS（電影音效錄音帶的數位化，錄音來自 Sunset Editorial／USC，由 Craig Smith 提供）
- 來源：https://archive.org/details/SSE_Library_GUNS（上傳者 Jason Scott）
- 授權：頁面標示 CC0 1.0（公眾領域）。這是上傳者的標示，不是原錄音者本人上傳。

錄音檔沒有放進儲存庫。要重新產生時，從上面的頁面下載並改成下列檔名：

| 檔名 | 原始檔案 | 用於 |
|---|---|---|
| `pistol-ext.wav` | `PISTOL/GUNPis_Exterior pistol shot_CS_USC.wav` | UMP45 開槍 |
| `pistol-nor.wav` | `PISTOL/GUNPis_Exterior pistol shots with no reverb_CS_USC.wav` | Skorpion 開槍 |
| `rifle-3030.wav` | `RIFLE/GUNRif_30 30 rifle shots_CS_USC.wav` | MDR 開槍 |
| `rifle-shots.wav` | `RIFLE/GUNRif_Rifle shots_CS_USC.wav` | M249 開槍 |
| `rifle-sharp.wav` | `RIFLE/GUNRif_Very sharp small rifle fire_CS_USC.wav` | SSG 08 開槍 |
| `shotg2.wav` | `SHOTGUN/GUNShotg_Shotgun_CS_USC.wav` | Sawed-off 開槍 |
| `supp1.wav` | `SUPPRESSED/GUNSupr_Pistol shots with silencer_CS_USC.wav` | USP-S 開槍 |
| `reload-clip.wav` | `MECHANISM/GUNMech_Loading a clip into a rifle_CS_USC.wav` | UMP45、MDR、M249、SSG 08 換彈 |
| `reload-bolt.wav` | `MECHANISM/GUNMech_Cocking bolt action rifle; indoors_CS_USC.wav` | UMP45、M249、SSG 08 換彈 |
| `reload-shotg.wav` | `MECHANISM/GUNMech_Loading shotgun; indoors_CS_USC.wav` | Sawed-off、M249 換彈 |
| `reload-pistol.wav` | `MECHANISM/GUNMech_Slide breech pistol; indoors_CS_USC.wav` | Skorpion、USP-S 換彈 |
