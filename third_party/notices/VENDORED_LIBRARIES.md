# 隨附函式庫來源與授權

以下保留原有 UCRT64 預編譯檔案。稽核以套件封存內的位元組對照根目錄六個 DLL 及 `third_party/lib/` 內五個匯入庫。表列 SHA-256 對應官方套件封存，可從套件頁取回版本和來源包。

| 套件 | MSYS2 版本 | 套件封存 SHA-256 | 來源 |
| --- | --- | --- | --- |
| bullet | 3.25-11 | `f55b15b6015b3262a88bcb44e28195135072c8e18499cb4043c85f5ff853b3ac` | [MSYS2 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-bullet) |
| glew | 2.3.1-4 | `69cf8d2d95edc36f481d44e2a926520bd43d3aa098246e46b57abe5d11364065` | [MSYS2 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-glew) |
| assimp | 6.0.6-1 | `0a30b9d5e59a205a4545ee3305d007d69b99d3d9af015fc8f428f4fab6a177a1` | [MSYS2 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-assimp) |
| minizip | 1.4-2 | `9aef17ddc743bdd44a3413f36cbdb945271a0f20cae228b15203ef83374fd62a` | [MSYS2 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-minizip) |
| glm | 1.0.3-1 | `8f7fbf07967af63ddaa1ea93899e041b2322a3ff1c03c3b08c71f59eb0d7a3c3` | [MSYS2 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-glm) |

| 函式庫 | 隨附項目 | 應保留的通知 |
| --- | --- | --- |
| Bullet | `include/bullet/`、BulletDynamics、BulletCollision、LinearMath 的 DLL／匯入庫 | zlib 條款與原始檔版權。附 [Bullet 3.25 授權](../licenses/Bullet-LICENSE.txt)。[上游原文](https://github.com/bulletphysics/bullet3/blob/3.25/LICENSE.txt) |
| GLEW | `include/GL/`、`glew32.dll` 及匯入庫 | 保留隨套件附的 GLEW、Mesa、Khronos 完整通知與免責聲明。[套件原文](../licenses/glew/LICENSE) |
| Assimp | `include/assimp/`、`libassimp-6.dll` 及匯入庫 | BSD-3-Clause 及主授權隨附的 Poly2Tri 通知。若發布 DLL，原件所編入的其他通知一併提供，待核對事項見獨立記錄。[主授權](../licenses/assimp/LICENSE) · [已收錄的元件通知](../licenses/assimp/CONTRIB-NOTICES.txt) · [驗證狀態](ASSIMP_BUNDLED_COMPONENTS.md) |
| MiniZip | `libminizip-1.dll`，由 Assimp 載入 | 保留套件提供的 zlib 授權和 MiniZip 自身通知。補附 Gilles Vollant、Even Rouault、Mathias Svensson 的原始聲明。[套件原文](../licenses/minizip/LICENSE) · [標頭原文摘錄](../licenses/minizip/MINIZIP-NOTICES.txt) |
| GLM | `include/glm/` 及其 inline 實作 | 保留上游雙授權文本和標頭內通知。可採 MIT 條款。[GLM 授權](../licenses/glm/copying.txt) · [上游原文](https://github.com/g-truc/glm/blob/1.0.3/copying.txt) |

Allegro、GCC 執行階段與其他轉接 DLL 維持由 UCRT64 套件安裝。Windows 系統 DLL 和顯示驅動維持由作業系統提供。遊戲的授權與課程的使用許可另行確認。[依賴清單](../../DEPENDENCIES.md)
