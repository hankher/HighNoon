# 動捕與替代素材來源

本專案使用 Carnegie Mellon University Graphics Lab 的人體動作資料。原始資料庫由美國 National Science Foundation EIA-0196217 資助。此處使用 Bruce Hahne 的 MotionBuilder BVH 轉檔。原資料授權允許研究及商業使用，轉檔版本沿用該使用權。 [CMU 動捕資料庫](https://mocap.cs.cmu.edu/) · [轉檔權利聲明](https://sites.google.com/a/cgspeed.com/cgspeed/motion-capture/the-motionbuilder-friendly-bvh-conversion-release-of-cmus-motion-capture-database/readme-file-for-the-bvh-conversion-release)

| 檔案 | 公開分類 | 遊戲用途 |
| --- | --- | --- |
| `140_07.bvh` | Idle | 待機的軀幹與頭部 |
| `139_02.bvh` | Shifting Weight | 準備階段的重心與胸肩 |
| `139_05.bvh` | Pulling a Gun | 拔槍的胸肩與持槍手軌跡 |
| `139_19.bvh` | Walk Wounded Leg | 踉蹌的足步與軀幹控制 |

公開鏡像提供單檔 ZIP。可重新取得同名 BVH，保持來源與動作設定一一對應。 [139 號受試動作](https://github.com/Shriinivas/cmubvh/tree/main/Sequence-136-140/139) · [140 號受試動作](https://github.com/Shriinivas/cmubvh/tree/main/Sequence-136-140/140)

具體可替換的人體底模為 **MakeHuman／MPFB Core Human Base Mesh**，可由 MPFB 的 New Human 建立成年人體。在 Blender 作為製作工具使用時，核心基底、預設皮膚及核心資產的圖形授權為 CC0。另裝的社群衣物或髮型要依各項素材的授權檢查。這個底模可替換臉與手，西部帽和大衣需分別製作或重新蒙皮。 [MakeHuman 官方資產授權](https://static.makehumancommunity.org/about/license.html) · [MPFB 下載與原始碼](https://github.com/makehumancommunity/mpfb2/releases)

補動作時可在 Mixamo 以動作欄搜尋 Standing Idle、Pistol Idle、Pistol Draw、Pistol Aim、Hit Reaction、Stagger Backward、Kneeling、Fall Forward、Fall Backward、Victory Idle。這些是下載搜尋詞，實際可用名稱由登入後的目錄決定。建議用同一來源骨架下載 `FBX Binary`、`Without Skin`、30 FPS、Keyframe Reduction `None`。有 `In Place` 選項的步態可另留一份完整 Root Motion 供製作時校準，交付遊戲使用烘焙輸出。Adobe 說明 Mixamo 可用於遊戲。 [Adobe Mixamo FAQ](https://helpx.adobe.com/creative-cloud/faq/mixamo-faq.html)
