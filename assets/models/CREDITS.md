# High Noon 3D 模型署名與來源

查核以 `experiment/five-draw-roulette` 的 `705da54` 所使用原檔為基準。逐檔對照原專案 Blender 角色清單、匯出腳本、原始 GLB 署名、現行 GLB 內嵌材質名稱與貼圖 SHA-256。Blender 重新匯出的 GLB 未保留原作者欄位，這份署名須隨成品保留。

`vinish.dev` 為下列九個對手和兩個助手所用原始角色的作者。原始資產採 CC BY 4.0。High Noon 的改作包含調整模型、移除舊道具與替換動作，動捕與專案新增內容另有來源。 [原作《Cowboys and Outlaws》](https://vinish.dev/free-3d-models/cowboys-and-outlaws) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)

| 遊戲檔案 | 原作／原檔 | 作者與授權 | 改作與檢查結果 |
| --- | --- | --- | --- |
| `realtime/cast/enemy1.glb` | Gunslinger（`gunslinger.glb`） | vinish.dev，CC BY 4.0 | 7/7 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作，另移除腰部舊槍網格 |
| `realtime/cast/enemy2.glb` | Deputy Sheriff（`deputy-sheriff.glb`） | vinish.dev，CC BY 4.0 | 9/9 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作，另移除腰部舊槍網格 |
| `realtime/cast/enemy3.glb` | Outlaw（`outlaw.glb`） | vinish.dev，CC BY 4.0 | 7/7 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作，另移除腰部舊槍網格 |
| `realtime/cast/enemy4.glb` | Outlaw Woman（`outlaw-woman.glb`） | vinish.dev，CC BY 4.0 | 7/7 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作，另移除腰部舊槍網格 |
| `realtime/cast/enemy5.glb` | Gold Prospector（`gold-prospector.glb`） | vinish.dev，CC BY 4.0 | 11/11 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作，另移除淘金盤 |
| `realtime/cast/enemy6.glb` | Bounty Hunter（`bounty-hunter.glb`） | vinish.dev，CC BY 4.0 | 9/9 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作，另移除腰部舊槍網格 |
| `realtime/cast/enemy7.glb` | Sheriff（`sheriff.glb`） | vinish.dev，CC BY 4.0 | 7/7 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作，另移除腰部舊槍網格 |
| `realtime/cast/enemy8.glb` | Rancher（`rancher.glb`） | vinish.dev，CC BY 4.0 | 12/12 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作 |
| `realtime/cast/enemy9.glb` | Stagecoach Guard（`stagecoach-guard.glb`） | vinish.dev，CC BY 4.0 | 7/7 張貼圖同位元組。修整網格、移除舊手持道具、拆帽、烘焙決鬥動作 |
| `realtime/cast/assistant-apple.glb` | Cowgirl（`cowgirl.glb`） | vinish.dev，CC BY 4.0 | 10/10 張貼圖同位元組。移除套索、拆出帽子、修整網格、重製兩幀助手姿勢 |
| `realtime/cast/assistant-balance.glb` | Cowgirl（`cowgirl.glb`） | vinish.dev，CC BY 4.0 | 10/10 張貼圖同位元組。移除套索、拆出帽子、修整網格、重製兩幀助手姿勢 |
| `realtime/cast/player.glb` | MPFB Core Human Base Mesh、MakeHuman 系統配件、Moustache Viking、既有 `model.glb` 服裝 | MakeHuman Community、RehmanPolanski（已記錄 CC0 部件）；`model.glb` 服裝作者和條款待確認 | MPFB 人體重建、換材質、重蒙皮、耳部與後頸頭髮修整、烘焙動作。現有 GLB 有 11 張貼圖與 `model.glb` 位元組相同，成品隨私人協作分支提供，公開散布待查 |
| `realtime/cast/holster.glb` | High Noon 皮革槍套（`bake_holsters.py`） | High Noon 專案團隊 | Blender 程式生成的網格與材質，調整座標後獨立匯出。沒有貼圖、骨架或動畫 |
| `realtime/revolver.glb` | High Noon 虛構左輪道具（`render_duel.py` 的 `Prop`） | High Noon 專案團隊 | Blender 程式生成的網格與材質，獨立匯出並附 `RT_Muzzle` 位置。沒有貼圖、骨架或動畫 |

## 動捕、材質、衣物與道具

- 九個對手及兩個助手的內嵌貼圖逐張比對對應的來源 GLB。現有貼圖的雜湊全部相符，材質名稱均來自對應原檔。助手動作由 `bake_bonus_assistant.py` 直接擺姿。
- 九個對手與主角的 `export_realtime.py` 使用既有程序關鍵幀，另以 `mocap_v20.json` 將 CMU Graphics Lab 動作 140_07、139_02、139_05、139_19 經 Bruce Hahne BVH 轉檔後混合並烘焙。成品隨遊戲分享的是重定向後的動作，來源 BVH 不隨專案發行。原資料庫由 NSF EIA-0196217 資助。MPFB 的 Mixamo 52 骨權重是骨架配置，現有匯出流程未見 Adobe Mixamo 動作檔。 [CMU 與 BVH 來源紀錄](../../third_party/notices/CMU-Mocap.md)
- 主角的 MakeHuman／MPFB 人體與已確認的臉部配件可追溯到 CC0。既有 `model.glb` 原檔只記錄 THREE.GLTFExporter，沒有原作名稱、作者或授權欄位，也未能對應到本次提供的 vinish.dev 套件。襯衫、背心、徽章、褲子、靴子、腰帶及帽子等來源仍需核對。 [MPFB 來源紀錄](../../third_party/notices/MPFB.md)
- 原角色網格自帶的武器或其他配件依匯出腳本修整。遊戲另載入獨立的程式生成槍與槍套。輪盤 PNG、首關背景與三段舊錄音另有發行清單。 [公開散布待確認清單](../../third_party/notices/PUBLIC_DISTRIBUTION_PENDING.md)
