# 驗證紀錄

驗證環境為 Windows x64、MSYS2 UCRT64、Allegro OpenGL 視窗 1600×900。OpenGL 執行時回報 4.6 相容模式。未修改原始專案，對照測試將原版執行檔與它所需的素材複製到暫存目錄。

| 驗證 | 結果 |
| --- | --- |
| 根目錄建置 | 執行 make clean、make release 與 make test，兩組測試通過，編譯沒有警告 |
| 啟動 | make run 與直接啟動 HighNoon.exe 均建立視窗。從其他工作目錄啟動時，以執行檔所在位置載入素材，且可正常關閉 |
| 獨立性 | 複製到含空格的暫存資料夾，重新 clean、release、test。新編譯的 HighNoon.exe 從另一個工作目錄啟動，完成與原版同輸入的決鬥，兩組測試通過 |
| 九場即時決鬥 | 所有關卡都成功建立主角及對手的進階物理骨架，實際射擊皆命中 |
| 四個獎勵關 | 第一、二、四關命中目標。第三關命中助手並按規則判定失敗。第一關另確認手肘跟隨高低瞄準 |
| 暫停 | 進入時保留分數。繼續、重來後回復本回合起始分及血量、返回主選單均通過 |
| 頸部命中 | 站立、瞄準、躺地三種姿勢各以三條穿越頸部膠囊的線段驗證 |
| 俄羅斯輪盤 | 獨立測試勝利後總分乘三，以及失敗歸零後回到第一場並保留最高分。終局動畫圖集成功載入，已目視核對輪盤及暫停畫面 |
| 音訊 | 音訊裝置、解碼器及混音器正常。F1、F2、F3 從遊戲的按鍵處理函式觸發，槍聲、準備音和心跳均成功排入播放。槍聲、命中、落地、心跳等錄音成功排入播放。缺少的七個錄音沿用原有合成音，分別為 countdown、fire、empty、glass、part_land、ground_impact 與 music |
| 同輸入測試 | 原版及搬移後的精簡版均勝利，射擊 3 次、命中 3 次、1596 分。457 個取樣區間約為 60.26 與 60.30 FPS，平均繪圖時間約為 3.00 與 2.48 ms |

自動通關演練曾正常推進到第七場後戰敗。各關卡與輪盤使用獨立測試驗證，尚無全關卡人工通關紀錄。效能數字只代表同一台電腦的同輸入測試。音訊確認來自 Allegro 混音與播放紀錄，未進行人工聽音驗收。

若需重測，使用 UCRT64 執行下列指令。測試模式將最高分寫至獨立的 qa-highscore.txt，正常遊戲讀寫 highscore.txt。

    make release
    make test
    HIGHNOON_STRESS_SECONDS=75 HIGHNOON_QA_CAST_CHECK=1 make run
    HIGHNOON_STRESS_SECONDS=25 HIGHNOON_QA_DUEL_COMPARE=1 make run

## GitHub 上傳前驗證

2026-12-06 在 Windows x64／MSYS2 UCRT64 從修正後 Git 可納入的檔案建立本機暫存副本。建立前沒有 EXE、`build/`、舊快取、分數或日誌。測試保留完整本機素材及六個必要 DLL。九場決鬥的 QA 使用原有輸入流程與實際渲染視窗。

| 指令 | 結果 |
| --- | --- |
| `make clean` | 通過，僅針對暫存副本 |
| `make -j4 release` | 通過，建立根目錄 `HighNoon.exe`，無編譯警告 |
| `make test` | 核心及人物物理測試通過 |
| `make run` | 呈現 1600×900 畫面。主角及九場對手可用，九場各有一次有效命中；第一場城鎮背景與第 2 至第 9 場不同背景成功載入。音訊裝置、codec、mixer 正常，F1／F2／F3 的槍聲、準備聲與心跳成功進入播放佇列，遊戲正常關閉 |

QA 模式以 `HIGHNOON_STRESS_SECONDS=75 HIGHNOON_QA_CAST_CHECK=1 make run` 及 `HIGHNOON_STRESS_SECONDS=14 HIGHNOON_QA_AUDIO_CYCLE=1 make run` 重現。這次是既有 UCRT64 工具鏈上的乾淨專案建置，聲音以播放紀錄確認。

## 公開候選與完整副本驗證

2026-12-06 以 Windows x64 的 MSYS2 UCRT64，分別使用公開候選暫存區及同一份檔案加回 36 個本機原檔，建立兩個乾淨暫存副本。公開候選副本中的 35 個待確認素材與一個 Assimp DLL 均未複製。

| 驗證 | 公開候選副本 | 完整本機副本 |
| --- | --- | --- |
| `make clean`、`make -j4 release` | 通過 | 通過 |
| `make test` | 核心與人物物理均通過 | 核心與人物物理均通過 |
| `make run` | 保留給具備執行資料的完整副本 | 通過。OpenGL 視窗 1600×900，九場皆命中，城鎮及八張差異化背景載入，音訊三項測試成功排入播放 |

啟動測試使用既有 Cast 和 Audio Cycle QA，音效驗證以播放紀錄為準。工具鏈沿用已安裝的 MSYS2；本次驗證從乾淨專案開始。原始碼、素材、第三方標頭、匯入庫、DLL、現有 EXE 和 Makefile 共 876 個檔案的 SHA-256 與整理前一致。
