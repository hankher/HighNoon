# 公開散布待確認清單

這份清單逐檔對應 GitHub 稽核的 36 項。涵蓋 35 個遊戲素材及 1 個執行 DLL。所有檔案保留在完整本機工作副本。個人備份可沿用這份完整結構；備份的用途不延伸為向第三人散布的許可。

**公開 GitHub 提交先排除下面 36 項。** 公開儲存庫中的 Actions 產物、Release ZIP 與二進位也適用相同條件。若將這 36 項暫留本機，公開的程式碼快照缺少完整執行資料，不能用此次完整本機版的測試結果代替公開版驗收。每項取得授權後，把能核對的作者、來源、版本、授權內容或許可證據記入對應來源檔，並重新核對發布包。

## 輪盤動畫圖像（8）

確認角色、道具及衍生圖像的公開散布許可。

- `assets/animation/finale/draw.png`
- `assets/animation/finale/hat.png`
- `assets/animation/finale/holster.png`
- `assets/animation/finale/idle.png`
- `assets/animation/finale/pouch.png`
- `assets/animation/finale/ready.png`
- `assets/animation/finale/victory.png`
- `assets/animation/finale/weapon.png`

## ImageGen 關卡背景（8）

確認圖像產生時適用的帳戶條款、輸入素材權利和課程公開規範。

- `assets/arenas/round-2.jpg`
- `assets/arenas/round-3.jpg`
- `assets/arenas/round-4.jpg`
- `assets/arenas/round-5.jpg`
- `assets/arenas/round-6.jpg`
- `assets/arenas/round-7.jpg`
- `assets/arenas/round-8.jpg`
- `assets/arenas/round-9.jpg`

## 既有錄音（3）

確認原錄音作者、出處及可再散布的權利。

- `assets/audio/gunshot.wav`
- `assets/audio/heartbeat.wav`
- `assets/audio/ready.wav`

## 角色與道具 GLB（14）

底模及動捕來源已部分記錄。確認每個成品內的衣物、皮膚、髮型、材質與道具。

- `assets/models/realtime/cast/assistant-apple.glb`
- `assets/models/realtime/cast/assistant-balance.glb`
- `assets/models/realtime/cast/enemy1.glb`
- `assets/models/realtime/cast/enemy2.glb`
- `assets/models/realtime/cast/enemy3.glb`
- `assets/models/realtime/cast/enemy4.glb`
- `assets/models/realtime/cast/enemy5.glb`
- `assets/models/realtime/cast/enemy6.glb`
- `assets/models/realtime/cast/enemy7.glb`
- `assets/models/realtime/cast/enemy8.glb`
- `assets/models/realtime/cast/enemy9.glb`
- `assets/models/realtime/cast/holster.glb`
- `assets/models/realtime/cast/player.glb`
- `assets/models/realtime/revolver.glb`

## 首關背景及道具圖集（2）

確認原創或外部來源，以及公開散布許可。

- `assets/town.png`
- `assets/western_props.png`

## 執行階段二進位（1）

補齊並確認實際編入元件的散布通知。[Assimp 查核](ASSIMP_BUNDLED_COMPONENTS.md)

- `libassimp-6.dll`

## 建議提交範圍

| 用途 | 建議納入 |
| --- | --- |
| 遊戲原始碼 | `src/`、`include/`、`tests/`、`Makefile`、`.gitignore`。公開自有原始碼前，確認團隊有發布權並決定適用的專案授權 |
| 建置和授權 | `third_party/include/`、五個 `third_party/lib/*.dll.a`、`third_party/licenses/`、`third_party/notices/` 和 `third_party/runtime-dlls.txt` |
| 可提交的套件 DLL | `glew32.dll`、`libBulletCollision.dll`、`libBulletDynamics.dll`、`libLinearMath.dll`、`libminizip-1.dll`，與附帶通知一起散布 |
| 有來源紀錄的素材及設定 | `assets/gamefeel.cfg`、`assets/dynamic-physics.cfg`、`assets/animation/finale/sheriff.anim`、`assets/arenas/SOURCES.md`、`assets/audio/SOURCES.md`、`assets/fonts/NotoSansTC-UI.ttf`，以及 `assets/audio/` 下的 `body_land.wav`、`defeat.wav`、`fabric.wav`、`impact.wav`、`victory.wav`、`wind.ogg`。保留音訊署名及 OFL |
| 文件 | `README.md`、`DEPENDENCIES.md`、`GITHUB_UPLOAD_AUDIT.md` 與 `docs/` |
| 本地產物 | `build/`、EXE、分數、執行日誌及暫存檔交給 `.gitignore`。不納入公開提交 |

用明確路徑選擇要暫存的檔案，並先核對 `git diff --cached --name-only`。這 36 項已逐檔加入根目錄 `.gitignore` 並移出暫存區，原檔仍在本機。取得公開權利後，更新來源紀錄，再移除該檔案的忽略規則。
