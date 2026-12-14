# Ivy Engine α版 — Appeal Point 與影片分鏡（中文草稿）

作品：Ivy Engine（ツタエンジン）— 以 C++20／Direct3D 11 製作的遊戲引擎，附 ImGui 編輯器。
副標題建議：「做了馬上能試，改了馬上看到，快了多少用數字說話。」

## Appeal Point

### 1. 自製布料模擬：接住球的布與球門網
用彈簧質點系統（mass-spring）模擬布料：四角固定的水平布接住掉下來的球（重球與輕球下陷不同），球射入球門網時網會鼓起並接住球。

- 球與網之間按質量比例分配位移，保持動量守恆。
- 修正了球被夾在地面與網底時，位置修正變成速度、令球異常彈飛的問題。
- Debug 版撞網時掉到 18 fps；查出原因後，減少每幀記憶體配置、預先篩選碰撞三角形，並讓模擬部分以最佳化編譯。

### 2. 編輯器內的地形製作工具
在編輯器裡直接雕刻地形、塗 4 層材質，按下 Play 就能在上面行走。

- 四種筆刷（隆起、下陷、平滑、整平），支援 Undo／Redo。
- Undo 記錄與 GPU 上傳只處理改動過的範圍。
- 地形分塊做 LOD，用 skirt 遮住不同 LOD 之間的裂縫。

### 3. 不用重開就能修改（Hot Reload）
場景、素材、C++ 遊戲腳本修改後，編輯器即時套用。

- 場景 JSON 寫錯時保留原場景並亮紅燈，不會弄壞正在編輯的內容。
- 腳本 DLL 與引擎的資料結構不一致時拒絕載入並說明原因，避免直接當掉。
- 引擎與遊戲分離，遊戲邏輯寫在獨立的 DLL。

### 4. 有數據支持的最佳化（Culling／LOD）
每項最佳化都能在面板上開關，即時比較效果。

- Shadow caster culling：頂點數減少 60〜74%，GPU 時間減少 0.7〜1.04 ms，畫面像素差 0。
- 2D sprite culling：draw call 由 115 降至 31，GPU 由 0.97 ms 降至 0.17 ms。
- 依距離或螢幕佔比切換 LOD，並可在畫面上顯示各物件的等級。

（以上數字為 Windows Release 的既有紀錄；提交前建議重新量一次。）

### 5. 兩種陰影技術：CSM 與 Stencil Shadow Volume
可在面板上即時切換，按場景需要選擇。

- 修正鏡頭移動、旋轉時陰影邊緣閃爍的問題（cascade 大小固定、對齊到 texel）。
- Shadow volume 影子邊緣銳利，會跟著旋轉中的物件即時變形。
- 已知限制：shadow volume 只支援封閉模型及一盞平行光。

### 7. 自動測試用的 Runtime Bridge
外部程式透過 named pipe 操作執行中的遊戲，自動輸入、讀取狀態並判定結果。

- 用 JSON 寫測試劇本，跑完輸出 `result.json`。
- 可暫停、逐幀推進、讀取效能數據、擷取畫面。
- 只存在於 Debug 版，Release 版編譯時整個移除。

### 8. 骨骼動畫
FBX 角色的骨骼動畫播放。

- GPU skinning。
- 動畫切換淡入淡出（crossfade）、root motion 控制。
- 不同體型角色之間套用動畫（retarget）。
- 畫面外的角色跳過姿勢計算。

> 示範：`scene_appeal_06a_crossfade` 並排播放硬切與 crossfade（`SampleAutoAnimScript`，`blendSeconds` 0 對 0.5）。root motion 與 retarget 仍沒有示範（retarget 需要其他角色的動畫素材，root motion 未在 Windows 驗收），提交時建議只寫影片看得到的部分。

## 影片分鏡（約 2 分 30 秒）

| # | 時間 | 畫面與操作 | 字幕 | 場景／準備 |
|---|---|---|---|---|
| 0 | 0:00–0:08 | 引擎 logo → 場景選單 | Ivy Engine — C++／D3D11 自製引擎 | `scene_sample_menu`（返回：每個場景右下角 `< MENU`） |
| 1 | 0:08–0:35 | 自動播放：左邊重球、輕球每 8 秒掉到布上；右邊每 3 秒射門。一次全景、一次近鏡 | 自製布料模擬：球與布動量守恆 | `scene_appeal_01_cloth`（Debug） |
| 2 | 0:35–1:05 | 波和膠囊由山頂滾下 → 停 Play，雕一條坑 → 再 F2，滾動路線改變 → Undo | 雕刻、塗材質、物理即時跟隨 | `scene_appeal_02_terrain`（Debug） |
| 3a | 1:05–1:18 | 左邊文字編輯器改 JSON（顏色、位置、`clearColor`）、右邊引擎；故意打錯 → 紅燈、場景仍在 | 儲存即反映；寫錯也不會壞 | `scene_appeal_03_hotreload`，編輯模式（Play 中不會套用場景 JSON） |
| 3b | 1:18–1:28 | 改腳本數值 → build → 行為改變 | C++ 腳本不重開就更新 | 需另開有 `GameScripts` 的 content project |
| 4 | 1:28–1:48 | 鏡頭自動在森林中前後移動；Rendering 面板顯示 culled 數；指出 LOD 標籤 | 看不見的不畫，遠的畫少一點 | `scene_appeal_04_culling_lod` |
| 5 | 1:48–2:05 | 低角度長影子跟著旋轉物件變形；面板切換 Volume ↔ CSM，放大邊緣 | 兩種陰影即時切換 | `scene_appeal_05_shadows`（預設 Volume） |
| 6a | 2:05–2:12 | 自動播放（慢動作）：左硬切、右淡入淡出 | 動畫切換淡入淡出：前／後 | `scene_appeal_06a_crossfade`（Debug） |
| 6b | 2:12–2:18 | 54 個角色播放動畫，鏡頭自動左右擺；`ANIM` 計數變化 | 畫面外不計算 | `scene_appeal_06b_anim_culling`（Debug） |
| 7 | 2:18–2:28 | 左邊終端機跑測試劇本、右邊角色沿 1→4 號檢查點走；最後顯示 PASS | 遊戲自己測自己 | 指令見下（Debug runtime） |
| 8 | 2:28–2:35 | 各場景快速拼接 → 作品名、今後預定 | 今後：AI 系統、非同步載入、mesh 事前轉換 | — |

第 7 段指令（在 repo 根目錄；`--out-dir` 每次要用不存在的資料夾；場景是 `scene_appeal_07_bridge`）：

```powershell
py -3 tools\runtime_bridge_scenario_runner.py --exe x64\Debug\IvyEngineRuntime.exe --scenario testbed\scenarios\appeal_demo.json --out-dir x64\scenario-keyboard
```

## 其他功能示範場景（不在上面分鏡內，可作快速拼接或備用）

全部由 `scene_sample_menu` 開啟，需要 Debug 版（示範腳本只編入 Debug）。

| 場景 | 畫面 | 備註 |
|---|---|---|
| `scene_appeal_08_shaders` | 同一角色和圓環套用 6 種 shader | 逐物件指定 |
| `scene_appeal_09_materials` | PBR 球陣（粗糙度×金屬度）、IBL、兩盞移動中的點光源 | |
| `scene_appeal_10_particles` | 三組粒子與飄浮 billboard | 沒有 Effekseer 示範（repo 沒有特效檔） |
| `scene_appeal_11_postfx` | 每 2.5 秒切換一種後製效果 | |
| `scene_appeal_12_physics` | 球、方塊、膠囊、圓柱沿斜板滾落，經過觸發區時變色 | |
| `scene_appeal_13_2d` | Box2D 剛體、kinematic 推桿、精靈動畫 | |
| `scene_appeal_14_ui` | UI 血條、存檔（K／L）、按鍵重新綁定（R／Enter） | 按鍵部分要手動操作 |
| `scene_appeal_15_audio` | 音源左右移動的 3D 音效 | 錄影要錄系統聲音 |

## 錄影前檢查

- [ ] 每段先試跑一次（本草稿依文件與原始碼寫成，未實際開引擎驗證流程）。
- [ ] 第 4 段的效能數字用 Release 重量。
- [ ] 用 Release 錄影（Debug 很卡）：build 時加 `/p:IvySampleScripts=true`，否則示範腳本不會編入，畫面不會動。
- [ ] 確認學校對 AI 輔助開發的規定；上面的「工夫」要能自己解釋原理。
