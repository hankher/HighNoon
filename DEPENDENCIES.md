# 第三方依賴與課程規範

課程條件是 C++、Allegro 與 OOP。目前即時 3D 版另外使用 OpenGL、Bullet、GLM、Assimp 和 GLEW，請在繳交前將這張表交給老師或助教確認。獨立版保留了這些依賴與其名稱，因為它們參與目前實際遊戲流程。

| 依賴 | 階段與用途 | 授權與移除影響 |
| --- | --- | --- |
| Allegro 5（驗證 5.2.11.3-1）與 Main、Image、Font、TTF、Primitives、Audio、Acodec、Memfile | UCRT64 建置及執行。視窗、計時與輸入、2D UI、圖像、音訊 | zlib。移除後遊戲無法啟動。[授權](third_party/licenses/allegro/) |
| OpenGL 3.3／Windows opengl32 | 建置及執行。即時 3D、GLSL、GPU 蒙皮 | Windows 系統函式庫與顯示驅動。移除後即時角色無法繪製。[Khronos 規格](https://registry.khronos.org/OpenGL/) |
| GLEW 2.3.1 | 建置及執行。載入當前 OpenGL context 的函式 | Modified BSD、Mesa、Khronos 授權。移除後須改用其他 OpenGL 載入方式。[授權](third_party/licenses/glew/) |
| Bullet Physics 3.25 | 建置及執行。約束、剛體、接觸、倒地與道具 | zlib。移除後進階人物物理、倒地與道具物理失效。[授權](third_party/licenses/Bullet-LICENSE.txt) |
| GLM 1.0.3 | 建置。向量、矩陣與四元數，編入執行檔 | MIT／Happy Bunny。移除需替換骨架、物理映射與攝影機的數學運算。[授權](third_party/licenses/glm/) |
| Assimp 6.0.6 | 建置及執行。載入 GLB 模型、骨架、權重和動作 | BSD 3-Clause。移除後須替換模型載入器。[授權](third_party/licenses/assimp/) |
| MiniZip 1.4-2 | Assimp 的動態連結依賴 | zlib。缺少 DLL 時 Assimp 無法載入。[zlib 條款](third_party/licenses/minizip/LICENSE) · [MiniZip 原始通知](third_party/licenses/minizip/MINIZIP-NOTICES.txt) |
| MSYS2 UCRT64、GNU Make、GCC | 建置工具。GCC 的 `libstdc++`、`libgcc`、`libwinpthread` 屬執行階段 | GNU Make 為 GPLv3+。C++ 執行階段授權由 MSYS2 套件附帶，主要為 GPL 搭配 GCC Runtime Library Exception、以及 winpthreads 的 MIT 授權。[MSYS2 套件庫](https://packages.msys2.org/) |
| Blender、MPFB、Python | 開發期間匯出模型或整理資產。交付所附 GLB 已匯出 | Blender 為 GPL，MPFB 程式與素材授權分開，Python 為 PSF 授權。移除相關工具會影響原始美術的再匯出，正常建置及遊戲仍可運作。[素材記錄](third_party/notices/MPFB.md) |

Allegro 的 UCRT64 套件再依賴 PNG、WebP／SharpYUV、FreeType、Brotli、HarfBuzz、GLib、gettext、iconv、PCRE2、Graphite2、FLAC、Ogg、Vorbis、Opus、opusfile、DUMB、OpenAL Soft、zlib、bzip2 等圖像、字型及音訊套件。它們由 `pacman` 安裝。依套件分別適用 libpng、BSD、MIT、FreeType／GPL、LGPL、zlib、bzip2 等授權，實際版本與完整授權隨安裝套件可查。缺少載入鏈上的 DLL 會造成視窗或音訊初始化失敗，甚至在進入 `main()` 前停止。完整本機版的六個根目錄 DLL 另見 [執行階段清單](third_party/runtime-dlls.txt)。

備用字型是依目前介面文字裁切的 Noto Sans TC。其 OFL 授權隨附。Windows 系統中文字型若可使用，遊戲以它呈現原有介面。[OFL](third_party/licenses/NotoSansTC-OFL.txt)

各套件的版本及封存 SHA-256 見 [隨附函式庫來源與授權](third_party/notices/VENDORED_LIBRARIES.md)。公開散布 Assimp DLL 前須完成 [內嵌元件查核](third_party/notices/ASSIMP_BUNDLED_COMPONENTS.md)。


Git 保留 GLEW、Bullet 的三個動態庫、MiniZip，以及五個建置用匯入庫。Assimp 執行 DLL 由 `pacman -S --needed mingw-w64-ucrt-x86_64-assimp` 取得。從 UCRT64 開啟遊戲時由套件路徑載入。私人協作分支包含完整原版素材，公開散布狀態另記於待確認清單。 [協作者安裝](docs/COLLABORATOR_SETUP.md) · [公開散布待確認清單](third_party/notices/PUBLIC_DISTRIBUTION_PENDING.md)
