# High Noon macOS 安裝指南

想直接遊玩時，請在 GitHub Release 下載對應的 macOS ZIP，解壓縮後開啟 `High Noon.app`。[免安裝版下載說明](README.md#下載遊戲macos-15-以上)

支援 Apple Silicon 和 Intel 的原生建置，沿用 Windows 版的 Git 分支、程式碼、模型、背景、動畫與音效。需要能安裝 Homebrew 依賴的 macOS，以及支援 OpenGL 3.3 或以上的顯示環境。Apple Silicon 請使用原生 VS Code 與終端機。 [Homebrew 系統需求](https://docs.brew.sh/Installation) · [Apple Silicon 圖形 API](https://developer.apple.com/videos/play/wwdc2020/10631/)

## 1. 在 VS Code 下載私人專案

1. 用組員的 GitHub 帳號接受私人儲存庫邀請。進入 GitHub 專案頁，從 **Code → HTTPS** 複製網址。
2. 打開 VS Code，按 `⌘⇧P`，選擇 **Git: Clone**，貼上網址並選擇存放位置。若要求登入 GitHub，使用接受邀請的帳號。
3. 點 **Open** 開啟下載好的專案，再選 **Terminal → New Terminal**。如果第一次使用 Git 時 macOS 要求安裝 Command Line Tools，先完成安裝，再重試 Clone。
4. 如果這版仍在開發分支，在 VS Code 終端機切換。已合併到 `main` 時，可跳過這步。

~~~bash
git fetch origin
git switch feature/macos-support
~~~

注意 GitHub 需要先收到這條分支。第一次切換時 Git 會追蹤同名遠端分支。日後在相同分支更新可用 `git pull --ff-only`。

## 2. 安裝依賴

在專案根目錄執行：

~~~bash
bash setup-mac.sh
~~~

腳本會使用或安裝官方 Homebrew，並安裝 Allegro、Bullet、Assimp、GLEW、pkgconf。若看到 Xcode Command Line Tools 安裝視窗，完成後重跑同一行。Apple Silicon 使用原生 arm64 Homebrew，Intel 使用原生 x86_64 Homebrew。原版遊戲素材包含在私人 Git 分支內。 [Homebrew](https://brew.sh/) · [MSYS2 Windows 安裝指南](docs/COLLABORATOR_SETUP.md)

## 3. 編譯與啟動

~~~bash
./run-mac.sh
~~~

啟動腳本會從專案根目錄執行 `make run`。若要分開執行：

~~~bash
make release
make test
make run
~~~

如果 Homebrew 剛安裝且 `make` 找不到套件，重新開啟終端機，依安裝程式提示執行 `brew shellenv` 的設定，或使用 `./run-mac.sh`。Mac 的執行檔是根目錄的 `HighNoon`，在包含 `assets/` 的原位置也能直接執行。移動時請一起保留素材目錄。Windows 的執行檔仍是 `HighNoon.exe`。

## 4. 試玩驗收

- 用滑鼠移到準備區再開始對決，按 Esc 開啟暫停選單。筆電若把 F1、F2、F3 當作亮度或音量，可用 Fn 搭配對應功能鍵。
- 測試三次平手輪盤與最後一關後的結尾。關閉上一個遊戲視窗後再跑下一個指令。

~~~bash
HIGHNOON_PREVIEW_TIE_BREAK=1 ./run-mac.sh
HIGHNOON_PREVIEW_TRAIL_FINALE=1 ./run-mac.sh
~~~

- 有問題時，查看專案根目錄的 `asset_log.txt`。若卡在 OpenGL 初始化，請保留 OpenGL／GLEW 版本訊息。也可執行 `uname -m` 與 `file ./HighNoon` 核對原生架構。
- 本次已在 Windows 乾淨副本完成 clean、release、test、run 與九場決鬥載入測試。另以暫存副本要求 OpenGL 3.3 Core Profile，確認同一套 GLSL 能初始化、載入角色並顯示首幀。
- GitHub Actions 在 arm64 與 x86_64 分別建置、執行核心與物理測試，核對 Mach-O 架構及素材校驗碼，並使用 Assimp 命令列匯入現有 GLB。Mac 實機的 Cocoa 視窗、OpenGL 著色器與 GPU 畫面、音訊輸出、滑鼠與鍵盤手感、全關卡遊玩仍需組員在實機驗收。CI 的建置測試不涵蓋這些項目。

## 視窗與渲染診斷

預設視窗採可用螢幕約 90% 內能容納的 16:9 最大矩形。可拖曳視窗邊緣調整尺寸，按 `F11` 切換全螢幕。若功能鍵由 macOS 攔截，請按 `Fn + F11`。不同長寬比的視窗會保留黑邊。滑鼠、瞄準、準備區與按鈕共用同一套 1280×720 座標，黑邊不接受點擊。

若要回報畫面問題，在專案根目錄執行：

~~~bash
HIGHNOON_RENDER_DIAGNOSTICS=1 ./run-mac.sh
~~~

請附上 `asset_log.txt` 中的 `Render GL`、`Render window` 和 `GL error`，以及對應截圖。記錄包含 OpenGL 版本、GPU、Profile、視窗及 framebuffer 尺寸、viewport、Retina backing scale、取樣數與錯誤總數。

本次以 Windows 強制 OpenGL 3.3 Core Profile 重現舊版圖形消失。新版 Core Profile 將 UI 圖形頂點寫入 VBO、繫結 VAO，再交由 Allegro 繪製。保留原有字型、材質、動畫、3D 模型與效果。Mac 的 Core Profile、Retina、外接螢幕與原生全螢幕仍須用 MacBook 確認。

實機建議依序看主選單按鈕、決鬥的彈巢與血量、暫停、勝負結算及獎勵關，再拖曳成寬視窗與高視窗，切換全螢幕並瞄準。也可使用上方兩個預覽指令分別檢查輪盤與結尾。

視窗的自動測試會切換寬、高兩種視窗，測試黑邊與按鈕輸入、決鬥準備區，並進出全螢幕。測試完成後會自動關閉。

~~~bash
HIGHNOON_RENDER_DIAGNOSTICS=1 HIGHNOON_QA_WINDOW_CHECK=1 ./run-mac.sh
~~~

Windows 已在一般 Context 與強制 Core Profile 通過九場對手載入與射擊。Core Profile 另通過暫停、四個獎勵關、決鬥結算、輪盤與故事結尾。視窗測試從 1100×540 換到 950×730，切到 1920×1080 全螢幕後恢復原尺寸，驗證黑邊拒絕點擊且準備區正常。上述執行的 GL 錯誤為 0。測試未涵蓋 MacBook 實機顯示。

## 滑鼠延遲診斷

預設使用系統呈現的自訂西部準星。若系統無法設定該圖案，遊戲會嘗試隱藏系統游標，並在每幀最後用最新滑鼠座標畫準星。按鈕、槍套和射擊仍按原始事件順序處理，射擊使用按下扳機當下的座標。

~~~bash
HIGHNOON_INPUT_DIAGNOSTICS=1 ./run-mac.sh
HIGHNOON_INPUT_DIAGNOSTICS=1 HIGHNOON_CURSOR=software ./run-mac.sh
HIGHNOON_INPUT_DIAGNOSTICS=1 HIGHNOON_VSYNC=on ./run-mac.sh
HIGHNOON_INPUT_DIAGNOSTICS=1 HIGHNOON_VSYNC=off ./run-mac.sh
~~~

每次結束後先另存 `asset_log.txt` 再開始下一輪。看 `Input cursor` 是否實際啟用原生準星，`Input VSync` 會記錄請求及 Allegro 回報值。`Input queue` 記錄滑鼠移動、按鈕及計時事件等待多久、最多積壓幾個計時步，以及合併多少次移動。`Input frames` 記錄幀間隔、CPU 繪製、交換緩衝區耗時及最後取樣到交換返回的時間。後兩項為程式量測時間。測量螢幕實際顯示延遲時，需用高速錄影同時拍到滑鼠與畫面。

在主選單、決鬥和粒子密集期間快速左右移動滑鼠後停住，確認游標當下停住且畫面只有一個游標。拖曳縮放視窗並用 F11 測試全螢幕，確認黑邊不接收點擊，槍套倒數能取消、快速移動中按下仍命中按下當時瞄準的位置。Apple Silicon、Intel、Retina 及外接螢幕的實際輸入與顯示延遲需在對應 Mac 上測試。
