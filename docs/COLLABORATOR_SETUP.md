# 協作者安裝與驗收

## 1. 下載同一個版本

先安裝 [Git for Windows](https://gitforwindows.org/)，在 GitHub 接受私人儲存庫邀請，再從專案頁的 Code 複製 HTTPS 網址。在 Git Bash 切到要放專案的位置，再輸入以下指令，將 OWNER／REPO 換成實際網址。此輪驗收使用 `experiment/five-draw-roulette`。

~~~bash
git clone --branch experiment/five-draw-roulette https://github.com/OWNER/REPO.git HighNoon
cd HighNoon
git rev-parse --short HEAD
~~~

若 Git 要求登入，請用接受邀請的 GitHub 帳號完成登入。與團隊核對 commit 編號。後續在相同分支更新時可用 `git pull --ff-only`。

## 2. 安裝 Windows 依賴

安裝 MSYS2 後先執行 `pacman -Syu`。若套件管理員要求關閉終端機，重新開啟並再跑一次，直到更新完成。從開始功能表開啟 **MSYS2 UCRT64**。Windows 需為 x64，顯示驅動需支援 OpenGL 3.3。 [MSYS2 安裝](https://www.msys2.org/) · [MSYS2 更新](https://www.msys2.org/docs/updating/)

~~~bash
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-allegro mingw-w64-ucrt-x86_64-assimp
cd /c/實際路徑/HighNoon
~~~

如需確認終端機，可執行 `echo "$MSYSTEM"`，應顯示 `UCRT64`。已核對 Assimp 6.0.6-1 的官方套件與原本 DLL 相同。使用 UCRT64 的 PATH，讓程式從 `/ucrt64/bin` 取得 Assimp 與 Allegro 的 DLL。 [Assimp 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-assimp)

## 3. 建置與啟動

私人協作分支已包含完整遊戲素材。完成 clone 與套件安裝後，初次建置依序執行：

~~~bash
make clean
make release
make test
make run
~~~

`HighNoon.exe` 會出現在根目錄。仍可在同一個 UCRT64 終端機執行 `./HighNoon.exe`。每次關閉遊戲後，可分別直達兩個新流程：

~~~bash
HIGHNOON_PREVIEW_TIE_BREAK=1 make run
HIGHNOON_PREVIEW_TRAIL_FINALE=1 make run
~~~

如需確認 13 個原始素材與整合版本相同，可在 UCRT64 執行 `sha256sum -c docs/LOCAL_ASSETS.sha256`。公開散布狀態仍依原紀錄。 [公開散布待確認清單](../third_party/notices/PUBLIC_DISTRIBUTION_PENDING.md)

用根目錄 `asset_log.txt` 查模型、背景、音效載入或備援。確認 3D 決鬥與獎勵關、輪盤的對手稱號及空擊音，最後確認敲鐘、騎馬離場與結算。設定和舊素材須維持相對路徑，遊戲從執行檔位置尋找素材。 [臨時副本驗證](VERIFICATION.md)
