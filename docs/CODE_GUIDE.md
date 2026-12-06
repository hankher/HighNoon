# High Noon 程式導讀

## 從入口開始

1. `src/main.cpp` 呼叫 `runGame()`。`Game::run()` 在 `src/Game.cpp` 初始化 Allegro，建立 OpenGL 視窗、計時器及事件佇列，再建立 `RuntimeAssets`、`GameRenderer` 與 `AudioManager`。
2. 主迴圈等候視窗、鍵盤、滑鼠或計時事件。輸入先換算為 1280×720 的邏輯座標。`Game::move()`、`Game::key()` 和 `Game::click()` 將輸入交給目前的畫面與規則。
3. 每個計時事件由 `Game::update()` 推進決鬥、獎勵關或輪盤，再由 `Game::drawFrame()` 繪製場景與暫停選單。暫停期間，場景更新停止，介面仍可操作。

## 主要類別

| 類別 | 職責與閱讀入口 |
| --- | --- |
| `Game` | 管理進度、主選單、暫停、關卡及結算。`Game::newDuel()`、`advanceWonDuel()`、`pauseAction()` |
| `Duel`、`Character` | 決鬥狀態，角色生命、彈藥、投射物及命中。`Duel.cpp`、`include/Duel.h` |
| `Bonus`、`FinalWheel` | 獎勵目標、時間及分數，以及終局裝填、轉盤與結果。`Bonus::reset()`、`Bonus::click()`、`FinalWheel::update()` |
| `GameRenderer` | 背景、HUD、暫停、輪盤與舞台繪圖。分派已建立的 3D 與 2D 顯示器 |
| `RealtimeDuel`、`Actor` | 讀取角色姿勢、銜接動畫與物理、放置道具及武器、將世界坐標投影給命中判定 |
| `LiveModel` | 用 Assimp 載入 GLB、計算階層及蒙皮、上傳 OpenGL 緩衝。GLSL 和著色器建立函式 `buildLiveShader()` 位於同一檔案 |
| `PhysicalCharacter`、`SkeletonPhysicsMapper` | 管理持續存在的人體剛體和關節，轉換骨骼與物理座標。`src/physics/PhysicalAnimation.cpp` |
| `AudioManager`、`RuntimeAssets`、`ScoreRecord` | 發送音效、集中讀取及釋放素材、保存最高分 |

`Game` 持有玩法物件，渲染器讀取同一批角色資料。積分、生命值與子彈生命周期由玩法類別維護。3D 角色的姿勢和碰撞投影由 `RealtimeDuel` 回填，`Duel` 負責採用投影做遊戲規則判定。用組合安排物件生命週期，避免每個對手為相同流程重複一套程式。各對手的素材和難度由關卡資料選擇。

## 一場決鬥

`Duel::reset()` 重建回合狀態。`Duel::move()` 更新準備區與瞄準，`Duel::updateFireState()` 處理等待、倒數與開槍時機。`Duel::updateOpponent()` 位於 `src/OpponentAI.cpp`，從目前的碰撞姿勢讀取頭或軀幹位置，依關卡及難度調整瞄準誤差、追蹤速度與射擊節奏。準備姿勢、冷卻及彈藥都允許後才會呼叫 `shoot()`。

1. 玩家按左鍵時，`Game::click()` 要求 `GameRenderer::refreshRealtimeAim()` 以當前滑鼠位置刷新手腕和槍口。
2. `Duel::click()` 決定操作是否可執行，`Duel::shoot()` 使用即時槍口及目標建立投射物、扣彈藥並送出槍聲事件。
3. `Duel::updateProjectiles()` 把子彈的前後位置連成線段，用 `CharacterHitPose::trace()` 與頭、頸、軀幹和四肢膠囊取首個命中，也判定地面接觸。碰撞資料來自當前姿勢。`Duel::impact()` 更新生命、局部受擊、演出及物理事件；`LiveModel::findSurface()` 另找可見網格，讓傷痕隨表面變形。
4. `Duel::updateSettlement()` 等待最後一發與結算延遲，再決定勝、敗或平手。勝利分由 500 基本分、最多 500 命中率分、隨時間遞減的速度分、剩餘生命乘五組成。`Game::advanceWonDuel()` 在第二、四、六、八場後進入獎勵關，第九場後進入輪盤。
5. `Game::click()` 將完成的獎勵分加到總分。輪盤勝利後，以裝入數量乘總分，失敗歸零。`ScoreRecord::update()` 先寫暫存檔，再替換紀錄。平手可重打一場，敗北用現有規則回第一場。

## 姿勢、動畫與釋放

`Actor::animateTarget()` 混合 GLB 片段；`aimGunArm()` 與 `aimPhysicalWrist()` 分別處理肩肘與瞄準。以每秒 180 子步將動畫相對姿勢轉成 Bullet 關節目標，利用接觸狀態、重心及支撐點決定恢復、補步與跌倒。原有剛體跨狀態保留，渲染讀取插值後的結果。蒙皮先將骨骼世界矩陣乘上逆綁定矩陣，依縮放選用矩陣或雙四元數路徑。武器附件使用臀部槍套與手腕座標，並由物理道具接續落地。

決鬥與獎勵關將聲音事件交給 `Game::update()`，再經 `AudioManager::roundEvent()` 排入 Allegro 播放。錄音和程式生成的替代音可在 `asset_log.txt` 查到。輪盤的規則由 `FinalWheel` 負責，`CharacterRenderer` 讀取 `assets/animation/finale/sheriff.anim` 顯示原有 2D 片段。

`RuntimeAssets` 從執行檔路徑解析素材。OpenGL 緩衝、Bullet 物件、Allegro 物件與檔案各由對應擁有者管理。離開 `Game::run()` 時先釋放音效、畫面與材質，再關閉視窗及 Allegro。
