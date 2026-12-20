# 協作者安裝與驗收

## 1. 下載同一個版本

先安裝 Git for Windows。在 Git Bash 切到要放專案的位置，再下載公開的課程提交分支 `main`。[Git for Windows](https://gitforwindows.org/)

~~~bash
git clone --branch main https://github.com/hankher/HighNoon.git
cd HighNoon
git rev-parse --short HEAD
~~~

如果收到指定 commit 的提交連結，可用 `git rev-parse --short HEAD` 的輸出核對版本。

## 2. 安裝 Windows 依賴

安裝 MSYS2 後先執行 `pacman -Syu`。若套件管理員要求關閉終端機，重新開啟並再跑一次，直到更新完成。從開始功能表開啟 **MSYS2 UCRT64**。Windows 需為 x64，顯示驅動需支援 OpenGL 3.3。 [MSYS2 安裝](https://www.msys2.org/) · [MSYS2 更新](https://www.msys2.org/docs/updating/)

~~~bash
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-allegro mingw-w64-ucrt-x86_64-assimp
cd /c/實際路徑/HighNoon
~~~

如需確認終端機，可執行 `echo "$MSYSTEM"`，應顯示 `UCRT64`。已核對 Assimp 6.0.6-1 的官方套件與原本 DLL 相同。使用 UCRT64 的 PATH，讓程式從 `/ucrt64/bin` 取得 Assimp 與 Allegro 的 DLL。 [Assimp 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-assimp)

## 3. 建置與啟動

`main` 已包含完整遊戲素材。完成 clone 與套件安裝後，在 UCRT64 終端機依序執行以下指令。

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

如需確認 13 個原始素材與整合版本相同，可在 UCRT64 執行 `sha256sum -c docs/LOCAL_ASSETS.sha256`。 [素材權限與來源查核紀錄](../third_party/notices/PUBLIC_DISTRIBUTION_PENDING.md)

用根目錄 `asset_log.txt` 查模型、背景、音效載入或備援。確認 3D 決鬥與獎勵關、輪盤的對手稱號及空擊音，最後確認敲鐘、騎馬離場與結算。設定和舊素材須維持相對路徑，遊戲從執行檔位置尋找素材。 [臨時副本驗證](VERIFICATION.md)
