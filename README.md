# High Noon

原創西部決鬥遊戲的獨立版本。基準為 `46e7da2`（`v0.29-checkpoint`）與交付時原始專案工作目錄中的最新版修改。收錄九場即時 3D 決鬥、四個獎勵關、三次平手觸發的俄羅斯輪盤，以及第九關後的「最後一發」。即時角色使用同一套進階人物物理。

## 下載遊戲（Windows x64）

下載單檔 EXE 後直接雙擊。第一次啟動會自動解開遊戲素材和 DLL。[下載 HighNoon-Windows-x64.exe](https://github.com/hankher/HighNoon/releases/download/v0.29.1/HighNoon-Windows-x64.exe)

也可以從 GitHub 首頁右側的 **Releases** 進入版本頁，在 **Assets** 找到 EXE。請登入有此儲存庫存取權的 GitHub 帳號。[High Noon v0.29.1 版本頁](https://github.com/hankher/HighNoon/releases/tag/v0.29.1)

## 下載遊戲（macOS 15 以上）

- Apple Silicon（M 系列）[下載 macOS arm64 版](https://github.com/hankher/HighNoon/releases/download/v0.29.1/HighNoon-macOS-arm64.zip)
- Intel Mac [下載 macOS x86_64 版](https://github.com/hankher/HighNoon/releases/download/v0.29.1/HighNoon-macOS-x86_64.zip)

解壓縮後雙擊 `High Noon.app`。遊戲素材與所需函式庫已包在 App 裡，無須安裝 Homebrew。此版本尚未經 Apple 公證，首次啟動可能需要到「系統設定 → 隱私權與安全性」允許開啟。[Apple 說明](https://support.apple.com/en-us/102445)

## macOS 建置與啟動

Apple Silicon 與 Intel Mac 請依 [MAC_SETUP.md](MAC_SETUP.md) 在 VS Code clone 私人分支，再執行 `bash setup-mac.sh` 與 `./run-mac.sh`。Mac 使用 Homebrew 原生套件，Windows 繼續使用下方的 UCRT64 流程。

## 私人協作與 Windows 建置

本分支供課程組員在私人 GitHub 儲存庫共同開發。接受邀請後，用 Git Bash clone `experiment/five-draw-roulette`，即可取得原版模型、背景、動畫和音效。 [從零安裝與下載步驟](docs/COLLABORATOR_SETUP.md)

安裝 MSYS2，從開始功能表開啟 **MSYS2 UCRT64**，並依官方步驟更新套件。完整遊戲需要 Windows x64 與支援 OpenGL 3.3 的顯示驅動。[MSYS2 安裝](https://www.msys2.org/) · [更新步驟](https://www.msys2.org/docs/updating/)

請將 `/c/HighNoon_Clean` 換成實際專案位置。

~~~sh
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-allegro mingw-w64-ucrt-x86_64-assimp
cd /c/HighNoon_Clean
make clean
make release
make test
~~~

`make release` 會在根目錄產生 `HighNoon.exe`。建置使用 `third_party/lib/` 中的五個匯入庫與隨附標頭，GLB 則在執行階段載入。

## 完整遊戲執行

遊戲素材隨分支一併取得。根目錄保留五個隨附 DLL，Assimp 由 MSYS2 UCRT64 套件安裝。請在 UCRT64 終端機啟動遊戲。n
~~~

也可在同一個 UCRT64 終端機執行 `./HighNoon.exe`。從檔案總管啟動時，Windows 的 PATH 也需包含 UCRT64 的 `bin`，讓執行檔找到 Assimp、Allegro 與 C++ 執行階段。[公開散布待確認清單](third_party/notices/PUBLIC_DISTRIBUTION_PENDING.md)

## 操作和設定

- 滑鼠移動決定瞄準位置，左鍵依當前畫面執行開始、射擊或繼續。決鬥前將滑鼠移到畫面左下角的準備區，再依畫面提示操作。
- Esc 暫停或繼續，暫停選單上方顯示分數。F1、F2、F3 保留原有音效測試，F4 切換命中判定顯示，M 切換靜音。
- `assets/gamefeel.cfg` 控制停格、慢動作與演出，`assets/dynamic-physics.cfg` 保存進階人物物理設定。
- 啟動後的 `asset_log.txt` 記錄執行檔、素材根目錄及音效來源。`highscore.txt` 在成功寫入新紀錄時建立。遊戲資料夾如需保存紀錄，請放在可寫入的位置。

## 實驗玩法：三次平手決勝

- 同一關前兩次平手可點擊或按 Enter 再戰。第三次平手結算後會自動進入俄羅斯輪盤說明。
- 第九關的驛站護衛擅長回擊。玩家一開槍，護衛只要能開槍就會朝玩家軀幹還擊；玩家等太久，他也會主動開火。
- 輪盤從空盤開始。按 ＋／－ 或左右鍵選擇裝彈數，最多五格。至少裝入一格並等動畫完成後，按「開始挑戰」或 Enter 轉盤。
- 轉盤只旋轉一次。玩家從第一個彈格開始，用「扣下扳機」或 Enter 確認。每人都向自己開槍，抽中空格就換另一人接著進行。對手回合自動進行，一方倒下才結算。
- 對手倒下時玩家加 500 分，依原路線進入下一關或獎勵關。第九關的延長賽獲勝後進入「最後一發」。玩家倒下時分數歸零，從第一關重來。
- 轉盤停下後進入上下黑邊的剪影畫面，玩家固定在左、對手在右。按鈕、空擊、換人與倒地都在同一個畫面進行。每次換人都會加強心跳，結算前短暫壓低背景聲。
- 第九關獲勝後進入「最後一發」。用滑鼠瞄準驛站的鎮鐘，點一下開槍。子彈碰到鐘身加 500 分，打偏也能通關。接著主角收槍、上馬，沿著山路離開驛站，最後顯示總分。
- 在 MSYS2 UCRT64 執行 `HIGHNOON_PREVIEW_TRAIL_FINALE=1 make run` 可直接試玩結尾。預覽使用獨立的測試分數紀錄。

## 檔案用途

| 路徑 | 用途 |
| --- | --- |
| `HighNoon.exe`、五個隨附 DLL、`assets/`、MSYS2 Assimp | 執行所需。另需 UCRT64 的 Allegro 與其執行階段 |
| `src/`、`include/`、`Makefile`、`third_party/include/`、`third_party/lib/` | 重新編譯所需 |
| `tests/` | 兩組可由 `make test` 執行的回歸測試 |
| `third_party/licenses/`、`third_party/notices/` | 函式庫授權與素材來源 |
| `docs/` | 程式架構及驗證紀錄 |

素材以執行檔位置解析。搬移時須保留資料夾結構。若初始化失敗，可從 `asset_log.txt` 檢查素材載入結果。

- [程式導讀](docs/CODE_GUIDE.md)
- [第三方依賴與課程規範](DEPENDENCIES.md)
- [素材來源與授權記錄](third_party/notices/PROJECT_ASSETS.md)
- [3D 模型逐檔署名](assets/models/CREDITS.md)
- [編譯與執行驗證](docs/VERIFICATION.md)

## 提交前

這條分支已包含完整課程協作素材。13 個素材的公開散布權利仍待確認。日後公開儲存庫、轉移分支歷史或發布成品前，請先核對授權清單。

- [公開散布待確認清單](third_party/notices/PUBLIC_DISTRIBUTION_PENDING.md)
- [第三方套件版本及授權追溯](third_party/notices/VENDORED_LIBRARIES.md)
