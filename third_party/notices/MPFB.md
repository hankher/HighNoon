# V0.23 主角素材來源

- 人體、52 骨 Mixamo 權重與體型目標取自 MPFB 2.0.18 發行版，核心圖形資產採 CC0。MPFB 擴充套件由專案快取獨立安裝，程式原始碼依其 GPL 授權發布。[發行版](https://github.com/makehumancommunity/mpfb2/releases/tag/v2.0.18) · [官方授權](https://www.makehumancommunity.org/about/license.html)
- CC0 MakeHuman system assets 提供 middleage_caucasian_male 皮膚、high-poly 眼球、brown 眼睛材質、eyebrow002、eyelashes01 及 short02 短髮。[官方資產包](https://download.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html)
- RehmanPolanski 的 moustache_viking 取自 CC0 Bodyparts 05。[官方資產包](https://www.makehumancommunity.org/assets/assetpacks/bodyparts05.html)
- 襯衫、背心、徽章、褲子、靴子、腰帶和帽子沿用專案原有的 `assets/models/model.glb`，重新配合 MPFB 人體及骨架。領巾網格和布料細節由本專案製作。遊戲階段另沿用 V0.22 的槍套。
- CMU 動作來源與檔案對應見 [動捕授權紀錄](../../../tools/blender/mocap/SOURCES.md)。

以 Blender 5.3 開啟 `player.blend` 可編輯本次定稿。可從專案根目錄執行 `tools/blender/Setup-Nextgen.ps1 -Step prepare` 重建人體與配件。使用 `-Step compare` 生成對照，`-Step bake` 更新之後的遊戲圖集。環境與工作檔位於 `.cache/nextgen`。
