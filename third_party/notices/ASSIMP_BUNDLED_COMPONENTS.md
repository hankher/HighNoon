# Assimp 6.0.6-1 內嵌元件查核

`libassimp-6.dll` 保留原件，公開狀態仍為**待確認**。DLL 和 MSYS2 UCRT64 套件內的檔案逐位元相同。遊戲使用其中的 GLB 載入介面，散布範圍仍是整顆 DLL。以 PE 匯入／匯出、二進位字串、MSYS2 建置腳本和 Assimp v6.0.6 對照。新增的上游通知來自 v6.0.6 Git tree 對應的 blob，逐一核對 Git blob 雜湊。[MSYS2 套件](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-assimp) · [套件配方](https://raw.githubusercontent.com/msys2/MINGW-packages/master/mingw-w64-assimp/PKGBUILD) · [Assimp 的建置清單](https://github.com/assimp/assimp/blob/v6.0.6/code/CMakeLists.txt)

| 元件 | 本次證據 | 授權通知 |
| --- | --- | --- |
| Assimp、Poly2Tri | Assimp API 匯出。Poly2Tri 在成品的網格三角化訊息及上游 target 中可見 | 已附 Assimp 主 LICENSE，含 Poly2Tri 條款 |
| pugixml | PE 匯出表含 `pugi::xml_document` 等符號 | 已補上游 `pugixml/LICENSE.md` |
| OpenDDLParser | 成品含 OpenDDLParser 日誌及 `ODDLParser` 型別資訊 | 已補上游 `openddlparser/LICENSE` |
| RapidJSON | 成品含 `rapidjson::GenericSchemaValidator` 等型別資訊 | 已補 `rapidjson/license.txt`，含其上游列出的附帶通知 |
| Open3DGC | 成品含壓縮讀寫與解碼路徑訊息。上游 Win32 target 列出 Open3DGC 來源 | 已補 `o3dgcCommon.h` 的原始授權段 |
| Clipper | 成品含 `ClipperLib` 型別及多邊形裁切錯誤訊息 | 已補 `clipper/License.txt` |
| stb_image、utf8cpp、earcut.hpp | 上游建置或專案有對應檔案。現有匯出表不足以逐一證實內部程式碼進入此成品 | 已附版本相符的上游文本作為參考 |
| `kuba--/zip` 及其 `miniz.h` | 上游在 3MF 匯出條件成立時將它們納入；成品目前缺少可核實的完整建置物件清單 | 已附 `zip/UNLICENSE` 及同版 `miniz.h` 各獨立授權段，含 Unlicense 與個別 MIT 版權。DLL 可找到 D3MF 匯入器型別資訊，仍須核對匯出器與靜態元件的建置清單 |
| TinyUSDZ／Meshlab 相關程式 | 上游有條件加入這些路徑；目前未核實是否在 MSYS2 此成品中 | 若編入，需取得已編入檔案對應的版權、條款及附帶元件通知 |
| Draco、系統 MiniZip、zlib | DLL 內有 Draco 不支援的訊息，無 Draco 動態依賴。PE 表有 `libminizip-1.dll` 和 `libz-1.dll` | 不把 Draco 列為已編入。MiniZip 的通知已補，zlib 由 UCRT64 套件提供 |

已保存 [Assimp 主授權](../licenses/assimp/LICENSE)、[上游元件通知](../licenses/assimp/CONTRIB-NOTICES.txt) 及 [MiniZip 通知](../licenses/minizip/MINIZIP-NOTICES.txt)。另保存上游原版 [CREDITS](../licenses/assimp/CREDITS) 與 [Miniz 通知](../licenses/assimp/MINIZ-NOTICES.txt)。剩餘缺口是套件成品中實際納入的條件元件清單。公開此 DLL 前，可向套件維護者取得對應建置清單，或依相同配方重建並核對 CMake 設定、編譯清單與連結紀錄，再補齊被確認的通知。

協作者由 MSYS2 安裝 `mingw-w64-ucrt-x86_64-assimp`，UCRT64 終端機從 `/ucrt64/bin` 載入套件的 DLL，專案倉庫繼續保留標頭與匯入庫。官方 `6.0.6-1` 套件封存與原本 DLL 已核對 SHA-256 及位元組一致。 [套件安裝](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-assimp)
