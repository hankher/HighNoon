# High Noon

原創西部決鬥遊戲的獨立版本。基準為 `46e7da2`（`v0.29-checkpoint`）與交付時原始專案工作目錄中的最新版修改。收錄九場即時 3D 決鬥、四個獎勵關、三次平手觸發的俄羅斯輪盤，以及第九關後的「最後一發」。即時角色使用同一套進階人物物理。

## 下載原始碼

Windows 使用 Git Bash，macOS 使用終端機。以下指令會下載 `main` 的原始碼與完整遊戲素材。

~~~sh
git clone --branch main https://github.com/hankher/HighNoon.git
cd HighNoon
~~~

## Windows x64 編譯與啟動

安裝 MSYS2，從開始功能表開啟 **MSYS2 UCRT64**，並依官方步驟更新套件。遊戲需要支援 OpenGL 3.3 的顯示驅動。[MSYS2 安裝](https://www.msys2.org/) · [更新步驟](https://www.msys2.org/docs/updating/) · [完整安裝指南](docs/COLLABORATOR_SETUP.md)

在 UCRT64 終端機執行以下指令，將 `/c/Projects/HighNoon` 換成實際的專案路徑。

~~~sh
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-allegro mingw-w64-ucrt-x86_64-assimp
cd /c/Projects/HighNoon
make clean
make release
make test
make run
~~~

`make release` 會在根目錄產生 `HighNoon.exe`，`make test` 會執行核心與人物物理測試。也可在同一個 UCRT64 終端機執行 `./HighNoon.exe`。遊戲載入隨附的素材及 DLL，並透過 UCRT64 的 PATH 找到 Assimp、Allegro 與 C++ 執行階段。

## macOS 編譯與啟動

Apple Silicon 和 Intel Mac 都可原生建置。請在專案根目錄執行依賴安裝腳本。首次設定 Xcode Command Line Tools 或 Homebrew 時，依終端機提示完成。 [macOS 安裝指南](MAC_SETUP.md)

~~~sh
bash setup-mac.sh
~~~

在已載入 Homebrew 環境設定的終端機執行以下指令。

~~~sh
make release
make test
make run
~~~

`make release` 會在根目錄產生 `HighNoon`。也可執行 `./run-mac.sh`，由腳本載入 Homebrew 環境並編譯、啟動遊戲。

## 下載遊戲（Windows x64）

`v0.29.1` 是可直接遊玩的發行版。課程提交的原始碼請依上方指令從 `main` 編譯。單檔 EXE 第一次啟動會自動解開遊戲素材和 DLL。[下載 HighNoon-Windows-x64.exe](https://github.com/hankher/HighNoon/releases/download/v0.29.1/HighNoon-Windows-x64.exe) · [High Noon v0.29.1 版本頁](https://github.com/hankher/HighNoon/releases/tag/v0.29.1)

## 下載遊戲（macOS 15 以上）

- Apple Silicon（M 系列）[下載 macOS arm64 版](https://github.com/hankher/HighNoon/releases/download/v0.29.1/HighNoon-macOS-arm64.zip)
- Intel Mac [下載 macOS x86_64 版](https://github.com/hankher/HighNoon/releases/download/v0.29.1/HighNoon-macOS-x86_64.zip)

解壓縮後雙擊 `High Noon.app`。遊戲素材與所需函式庫已包在 App 裡，無須安裝 Homebrew。此版本尚未經 Apple 公證，首次啟動可能需要到「系統設定 → 隱私權與安全性」允許開啟。[Apple 說明](https://support.apple.com/en-us/102445)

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
| `assets/` | 執行時載入的模型、圖像、音效、字型及設定 |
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

- [課程提交的素材權限與來源查核紀錄](third_party/notices/PUBLIC_DISTRIBUTION_PENDING.md)
- [第三方套件版本及授權追溯](third_party/notices/VENDORED_LIBRARIES.md)
