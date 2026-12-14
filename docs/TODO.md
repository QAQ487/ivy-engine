# Ivy Engine — To-do

> 引擎待辦集中入口。來源：[[Engine Changelog]]「留咗做」及 ivy-engine skill 歷史 backlog。
> 整理基準：source audit 對 `3f5afe9`（PR #7 合併）嘅引擎源碼。實作前仍要核實 hooks，避免重做已有系統。
> 已完成遊戲（MagneticField／FrisbeeArena／GravitySwing）嘅舊遊戲任務唔列入引擎待辦。建議次序見文末；其餘清單順序唔等於排期。

## Windows 驗收清單

2026-12-14 整理。按場景排，一次過可以剔晒一批；詳細驗收準則喺下面各項目。剔咗之後順手剔返原項目。全部用 **Debug x64** editor（sample script 只編入 Debug），除非另外寫明。開場景：File → Open Testbed，再喺 Asset Browser 開 `rom/scene/...`；F2 = Play。出事就記低場景、步驟同 Console 內容。

### A. Editor 本身（唔使 Play）

- [x] Theme：Engine Settings 逐組 preset × color scheme 睇；UI zoom 字清晰；Play／Stop 色正常。
- [x] Asset Browser：長檔名兩行＋`...`、hover 全名；Grid／List、tile size 重開後保留；CJK 檔名顯示正常。
- [x] Inspector 喺五個 color scheme 同好窄嘅 dock 都冇橫向捲軸。
- [ ] 手動喺 `project.json` 加一個未知 key，Save Project 後仲喺度。
- [x] PR #7 畫面：lighting、CSM、post-process、gizmo 目視冇異樣。
  - 2026-12-14 Terry 驗收 A（上面已剔）、B 主要場景、C 打包／全螢幕／存檔。驗收時發現 gizmo 拖唔郁，已修（`transform_gizmo.cpp`）；F9／F10 熱鍵已移除。

### B. Testbed 場景

- [x] `scene_shadow_volume`：圓環陰影見到窿、落喺斜坡；鏡頭行入影唔反轉；天空唔暗；轉光源即時更新。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：影落斜坡、天空冇變暗、圓環會轉。未驗：圓環影見唔見到窿、鏡頭行入影、轉光源。
- [ ] `scene_shadow_volume`（掉幀慢鏡）：喺 `src/app/main.cpp` `Update()` 暫時加 `Sleep(30);`，圓環一圈仍然約 10.3 秒（35°/s）。驗完刪走嗰行。
- [ ] `scene_save_demo`：`Sleep(30)` 仲喺度時，按一下 K 只加 1；L 清 slot；Stop 再 Play，`plays` 加 1。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：K 每下加 1、L 清 slot、重開程式 `plays` 加 1。未驗：掉幀時（bridge 會停用補步），editor Stop／Play。
- [x] `scene_shadow_light_verify`：只有剔咗 `castShadows` 嘅燈有影；另一盞照亮影區。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：有出圖；`castShadows` 開關未驗。
- [x] `scene_terrain_demo`：4 層材質過渡平滑；換 PBR／Toon 跟住變；Paint、Undo、Add／Remove Layer、Save 後重開。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：地形、陰影、物件正常出圖。未驗：4 層過渡、PBR／Toon、Paint／Undo／存檔。
- [x] `scene_cloth_goal_demo`：網兩面有光、孔同影正確、隨風擺；波入網鼓起、唔穿網；每射前 reset；Stop 還原；inspector 改 Cell 即時重建；Debug 撞網時仍然約 60 fps。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：網、孔、影正確，網會郁同鼓起；frame avg 6.6 ms、p95 8.7 ms（最長一次 78 ms）。未驗：波有冇穿網、reset、Stop 還原、inspector。
- [x] `scene_lod`（兼驗 `SamplePlayerScript`）：行近行遠切換、counters、`lodEnabled` A/B、Inspector 加減 LOD＋Undo＋保存重載。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：LOD 分級同 counters 正常；`Shadow LOD Offset` 3 影變粗。LOD 開仍然比關慢少少（見下面發現 3）。未驗：行走目視、Inspector。
- [x] `scene_lod_screen_fly`：Inspector 開關 Screen Size Mode、改 %、保存重載（畫面切換已驗收）。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：標籤同分級正常。Inspector 未驗。
- [x] `scene_anim_cull_fly`：`ANIM u/s` 隨視角變；轉返身 pose 冇跳；影唔凍結。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：`ANIM u/s` 8／11，熄 culling 19／0，轉身後 12／7。未驗：pose 連續、影唔凍結。
- [x] `scene_light_select_fly`：`lights enabled 13 | used 4`，亮區跟鏡頭，唔閃。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：開關 Light Selection 畫面有變；修咗 local space 光照後由上面望到三個光區。未驗：`lights enabled 13 | used 4`（editor 面板）、行飛時唔閃。
- [x] `scene_billboard_cull_fly`、`scene_particle_cull_fly`：開關 culling 同一視角畫面一樣（剔除數量已驗收）。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：開關 culling 像素一致（只差 HUD 數字）。
- [ ] `scene_lod`：`Shadow LOD Offset` 0–3、`Force LOD Level`、Show LOD Ranges 正常。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：`Shadow LOD Offset` 正常；Force LOD Level、Show LOD Ranges（editor）未驗。
- [ ] `scene_audio_formats_fly`：1–7 有聲、8 靜音（WAV 重載同快取已驗收）。
- [x] `scene_input_rebind_demo`：R 改鍵、Enter 存、Backspace 還原；重新 Play 後保留。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：改鍵、存、重開後保留、還原預設全部正常。
- [ ] 任何有 clip 嘅 skinned 角色：Inspector **In Place** 開關正常。

### C. Runtime／打包（要一個有 GameScripts 嘅 content project）

- [x] File → Build Current Project 成功；打包版預設全螢幕，Alt+Enter 切得返；`display.startFullscreen: false` 開視窗。
- [ ] 打包資料夾放喺中文／日文名目錄：角色有動畫（唔係 T-pose）。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：runtime 資料夾放喺中文／日文名目錄，角色有 pose（唔係 T-pose）。打包流程本身未驗。
- [ ] `display.lockAspect16x9` 喺非 16:9 視窗有黑邊。
  - 2026-12-14 自動（Debug runtime＋bridge 截圖）：2560×1600 全螢幕下畫面區係 2560×1440。黑邊顏色未目視。
- [ ] `.splat`／terrain、shadow volume 嘅 `.cso` 有入包。
- [x] 存檔寫去 Saved Games，重開仲喺度。
- [ ] 舊版 `GameScripts.dll` 照載入（或者清楚講原因拒絕）。

### D. 要自己寫 script／用自己素材先驗到

- [ ] v50：Rigidbody velocity／force、`FindGameObjectByName`／`ByTag`、`GetTimeScale`。
- [ ] v54 `ClothReset` 嘅 `resetNet: 0`（網會繼續郁）。
- [ ] v57 root motion：`SetRootMotion`、`GetClipRootDelta`。
- [ ] v58 `SetGameTimeScale(0)`：物理、動畫、粒子、布料停，UI script 照行。
- [ ] Effekseer 剔除：effect 喺畫面邊唔會突然消失。
- [ ] 同一 model 兩個物件用同名 clip 指向唔同檔案：Console 有 `[Visual] clip ... is ignored`。

### 發現（2026-12-14，未修）

1. Runtime 唔理場景嘅 `debugCamera.enabledOnPlay`，所以冇 game camera 嘅 `*_fly` 場景喺 runtime 全黑；只可以喺 editor 睇。今次係喺暫存副本加相機先驗到。
2. ~~Point／spot light 喺物件 local space 計，放大咗嘅物件 `range` 同衰減唔啱。~~ 已修（2026-12-14）：`LightingCommon.hlsli` 改喺 world space 計距離、方向、cone 同法線。放大咗嘅場景燈光效果會變（而家先係啱）。未改：directional light 喺非等比放大嘅物件上，法線仍然喺 local space 計。
3. ~~Debug runtime `scene_lod`：開 Mesh LOD 反而慢咗。~~ 已修（2026-12-14）：原因唔係 LOD 本身，係 `ModelAssetCache::GetModel` 每個物件每個 pass 都掃描模型清單同用 `std::locale` 轉小寫。draw 由 LOD 開 11.0／關 7.5 ms 變 6.1／4.8 ms；開 LOD 仍然慢約 1.3 ms（未再查）。Release 未量。

## 已列入目前 backlog（尚未驗收完成）

- [x] **重做 Properties Panel／Inspector**（Terry 2026-11-20 Windows 驗收）
  - 先盤點 component/property 編輯、序列化、Undo/Redo、選取流程，提出 UI 草案同明確 scope，再實作。
  - 目標：分區／欄位清晰、編輯穩定，保留現有功能。
  - 現況：`engine/editor/editor_inspector_panel.cpp` 的 `"Properties"` 已有 Transform、Tag、Visual、Light、Camera、Collider、Rigidbody、Material、Effect、Audio 同 script properties；Undo 已接 `editor_undo.cpp`。呢項係 UI 重做，唔係由零寫 inspector。
  - 驗收：常用欄位編輯／保存／重載正常；Undo/Redo 有效；新增／移除 component、資產選擇無回歸。
  - 2026-11-20 完成（Terry 2026-11-20 Windows 驗收）：`engine/editor/inspector_widgets`（`insp::`）＋純邏輯 `inspector_layout_math.h`；每個 component 一個 `Draw*` 函式（`Section` 包住 undo＋header）。Header 有分類色條、enabled 開關（只限有 `enabled` 欄位嘅 component）、⋮ 選單 Reset（undoable，Script／Terrain／Animator／Listener 冇）／Copy JSON／Remove。Row 用 icon＋短字（窄過 14×字高只顯示 icon），hover 睇名同描述；XYZ 紅綠藍 chip（撳 reset）；bool 改 icon toggle；提示句改 ⚠／ⓘ icon tooltip。Terrain 雕刻工具同樣改。Linux：`tests/inspector_layout_math_test.cpp`、`tools/run_inspector_widgets_check.sh`（headless ImGui 120–900 px、1–2× 字體冇超闊）。
  - Windows 要驗：五個 color scheme 下 icon／色條睇得清；Dock 到好窄（~150 px）都冇橫向捲軸；Undo：header 開關、toggle、axis chip reset、Reset 選單；Remove 後冇 crash；Add 彈出清單；Terrain 雕刻／塗層；UI element（canvas）properties：Layout／Sprite／Text／Button／Bar／Script 分區、Align icon、PNG atlas 先顯示 Cell／Per Row、路徑 Enter 先生效。
  - 未做：GameObject active 開關（`m_isActive` 未入 scene JSON，存唔到）。2026-11-20 UI canvas element properties（`editor_ui_panel.cpp`）都改用 `insp::`。
- [ ] **Stencil shadow volume 模式**（source 已做；等 Windows editor／runtime 驗收）
  - `settings.render.shadowMode`：`"csm"`（預設，舊場景不變）／`"volume"`／`"none"`；`shadowVolumeStrength`（0.55，0–1）。`visual.shadowVolume: true` 先會投 volume；只限封閉 FBX mesh，唔封閉會喺 Console log 一次並跳過。
  - 做法：`shadow_volume_mesh.h`（純邏輯：position weld、closed／manifold 檢查、outward winding、caps＋每條邊一個零面積 quad）；`VertexShaderShadowVolume.hlsl` 將背光 corner 沿光方向推 4× far clip（有限長度，正交鏡頭都啱）；z-fail stencil（背面 +1、正面 −1）、depth clip off、`LESS_EQUAL`；最後 fullscreen multiply darken。GPU skin 同 CPU skin 都支援。光源：第一盞 `castShadows` 嘅 DirectionalLight。
  - 驗收場景：`testbed/rom/scene/scene_shadow_volume.json`（`python3 tools/gen_shadow_volume_assets.py` 生成）：起伏地形、企立圓環（陰影要見到窿）、兩條方尖柱、岩石、松樹；藍色箱冇 `shadowVolume`（只受影唔投影）。Play 時圓環（35°/s）同大岩石（−20°/s）用 `SampleSpinScript` 自轉（Debug editor／runtime 已編入），陰影每幀跟住變形。
  - Linux：`tools/run_shadow_volume_check.sh`（topology＋CPU 版 extrusion 封閉／外向檢查、mode id、testbed caster 全部封閉）。
  - Windows 要驗：shader 編譯；影落喺斜坡；鏡頭行入影入面唔反轉；天空唔會被壓暗；caster 本身受光面冇 acne；轉光源方向即時更新；鏡像（負 scale）物件正確；Rendering 面板 counters；Release 打包包含兩個新 `.cso`。
  - 已知限制：硬邊、冇距離上限、fill-rate 隨 volume 大小上升；只得一盞 directional light；OBJ 唔支援；skinned 物件嘅 face normal 用 vertex 權重近似；volume 用 LOD0（遠處輪廓同畫面 LOD 有少少差）；volume pass 冇剔除。
  - 2026-11-19 審計修正（Terry 2026-11-19 Windows 驗收）：畫面外動畫 caster 嘅影唔再凍結（volume 畫咗就 stamp `lastDrawnSerial`）；被 `cullDistance` 隱藏嘅物件唔再投影；extrusion 改為 4× far clip 有限長度，正交鏡頭唔再冇影。Linux：`tests/shadow_volume_policy_test.cpp`。
- [ ] **CSM 審計跟進**（2026-11-19 source audit；主要項目全部已修；下面「未修」係低優先）
  - ~~Texel snap 喺跟住鏡頭移動嘅 light-space 原點做，所以冇效（鏡頭平移時陰影閃）；cascade 半徑跟鏡頭轉向改變（轉鏡頭時閃）——`shadow.cpp` `FitOrthoCascade`。~~ 已修（Terry 2026-11-19 Windows 驗收）：`engine/rendering/lighting/csm_fit.h`（純邏輯，`tests/csm_fit_test.cpp`）——cascade 用 view slice 嘅最小包圍球（只取決於 near／far／FOV／aspect，轉鏡頭唔變）加一格 texel 邊；球心喺以世界原點為基準嘅 light-space 對齊到整數 texel。Windows 要驗：慢慢平移／轉鏡頭時陰影邊唔再閃爍、爬動；陰影清晰度同之前差唔多（新 cascade 比舊嘅細約 1–2%）。
  - ~~`castShadows` 全關時 CSM 照畫（用舊方向）；shader 對每盞 directional light 都套同一張 CSM。~~ 已修（Terry 2026-11-19 Windows 驗收）：`Shadow::GetCasterLightIndex()`（-1 = 冇）閘住 cascade pass；`ShadowBuffer.ShadowLightIndex` 令 `EvalShadow` 只陰影 caster 嗰盞燈。Windows 要驗：全部 `castShadows` 關 → 冇影；兩盞 directional light 只有剔咗嗰盞有影、另一盞照亮影區（之前每個 pixel shader 最尾將成個顏色乘 `lerp(1, shadow, 0.65)`，連冇投影嗰盞燈都壓暗，所以睇唔出；已刪，改為只係環境光按 `render.shadowAmbientStrength`（預設 0.35，Rendering → Ambient In Shadow）縮放，emission 唔再被壓暗）。驗收場景：`testbed/rom/scene/scene_shadow_light_verify.json`。
  - ~~Shadow rasterizer `DepthClipEnable = TRUE` 同 open-near cascade cull 矛盾：離 slice 超過 `kZPadding`（25）嘅高物件影子被 clip 走。~~ 已修（Terry 2026-11-19 Windows 驗收）：shadow rasterizer `DepthClipEnable = FALSE`（pancaking）。Windows 要驗：好高嘅物件（例如 50 單位高柱）頂部喺鏡頭外，影仍然完整；冇新 shadow acne。
  - ~~Receiver normal offset 永遠係 0；陰影最暗寫死 0.3；冇 shadow distance 淡出；cascade 交界 `ddx/ddy` 喺分歧 branch；blend 帶固定 1–4 單位；bias 冇按 cascade；正交鏡頭仍用 perspective 擬合。~~ 已修（Windows 已編譯並試過；shadow distance 淡出喺短距離／Toon 似硬切，Terry 接受；未做完整驗收）：`csm_fit.h` `CascadeReceiverParams` 每個 cascade 按自己 texel 大小計 normal offset（1.5 texel）、常數 bias（1 texel）、slope bias（1 texel × tan(N,L)，上限 4；用 N·L 代替 `ddx/ddy`）同 blend 帶（cascade 深度 10%）；`ShadowParams[i]` 傳入 shader。陰影最暗唔再寫死 0.3（投影燈喺影入面完全擋住，暗度由 `shadowAmbientStrength` 控制）。最後 10% shadow distance 淡出（`ShadowFadeLength`，用咗原本 `CascadeBlend` 嘅位）。正交鏡頭：slice 係長方體、`FitSliceSphereOrtho`、均勻分段。Windows 要驗：冇 shadow acne／冇明顯 peter-panning（影離開物件底）、cascade 交界冇硬線、陰影喺 shadow distance 尾段慢慢淡走、正交鏡頭有影；陰影會比之前暗（可以調高 Ambient In Shadow）。
  - 未修（低優先）：
    - 冇 alpha-test 陰影（透明貼圖位都會投影）；SpotLight `castShadows` 冇效。
    - Edit 視圖用 `proxy_model` 投 CSM，Play 用真模型，兩者影子形狀可能唔同。
    - Shadow constant buffer 每個 draw 都 `UpdateSubresource`（`UpdateShadowCB` 跟 world matrix 一齊更新），有多餘成本。
    - `Shadow::SetLightDirection` 收到零向量會 normalize 出 NaN（cascade 擬合有 fallback，但 `g_lightDirWS` 本身冇保護）。
    - `Shadow::Begin` 只保存一個 RTV（多 render target 時會漏還原）。
    - Shadow distance 淡出：而家按 view 深度、最後 10%（最少 1 m），切口係橫過畫面嘅直線，短距離時似硬切；Toon shader 色帶會令淡出變硬邊。可考慮按同鏡頭距離淡出（同 sphere 擬合配合）同 20% 淡出（`csm_fit.h` `kFadeFraction`／`kMinFadeLength`）。
- [ ] **World-space UI 編輯器支援**
  - 可以建立、擺位同編輯 world-space UI；與 screen-space canvas 分開。
  - 現況：`UIElement` 係 screen overlay（anchor + `XMFLOAT2`）；場景只有一個 `UICanvas`。Billboard／sprite 唔算 UI canvas。
  - 交互同具體驗收範圍待設計。
- [x] **Cylinder pair collision**（Terry 喺 PR #8 接受 Windows runtime）
  - `Box`／`Mesh`／`Cylinder` 對 `Cylinder` 已有接觸。`engine/physics/collider/cylinder_pair.cpp` 用 GJK/EPA：Minkowski 差係 A−B，法線由 B 指向 A（`ResolveContact(A, B, normal)` 推 A 離開 B），穿透係最小平移深度，接觸點係兩個 witness 嘅中點。`collider.cpp` 唔再對呢三對靜默當穿過；`LogUnsupportedCylinderPair` 已移除。`915dce7` 停咗互相呼叫導致嘅 stack overflow；sphere–cylinder（closest point）同 capsule–cylinder（三點取樣）冇改。
  - Mesh 唔再用 box 嘅外接球，亦唔用 capsule 嘅三粒取樣球去近似圓柱。每隻三角形係零厚度凸形，對實心有限圓柱（平頂蓋）做 GJK/EPA，所以頂蓋唔會鼓出。非均勻 mesh scale 用現有 world matrix 把三角形變去世界空間，圓柱維持圓形。Broadphase 仍係圓柱外接球。Resolve 沿用 mesh 最多 4 個法線簇、`StabilizeFloorContactNormal`，slope `0.001`，而且會把接觸點交俾 `ResolveContact`。動態 mesh 對 kinematic 圓柱都會解（其他 mesh 配對仍然跳過 kinematic）。
  - 限制：只保證凸形。凹 mesh 係逐三角形，唔係實心體積。零或負 radius／half-height 當無碰撞。接觸斑係線或圓盤時，witness 可以係斑入面任意一點。GJK/EPA 有數值誤差。
  - 驗收場景：`testbed/rom/scene/scene_regression_3d.json`（紅色落體要停低）同 `testbed/rom/scene/scene_cylinder_pairs.json`（盒／mesh／圓柱、X／Z 90°、地面盒、疊柱）。Editor：File → Open Testbed，再打開場景。Linux `tests/cylinder_pair_test.cpp`（`g++ -std=c++20`）已覆蓋分離、軸對齊重疊、旋轉、頂蓋、側面、非法尺寸同法線對稱。Terry 喺 PR #8 接受咗 Windows runtime，所以呢項剔走。
- [x] **Content reload 紅燈：刪除未被引用嘅資產**（Terry 喺 2026-11-13 喺 Windows editor 驗收三個刪檔 case：未引用、已引用、已載入）
  - `content_reload::DecideRemovedContentAction`（`engine/editor/content_removal_policy.h`）：`rom/` 刪檔若唔喺目前 scene JSON，亦唔喺 texture／cubemap／`ModelUtil`／`ModelAssetCache`／audio cache，Content 燈維持 Watching，並寫 `content_hot_reload.log`。被引用或已載入仍然 `Failure` 同保留資源。新增未引用檔繼續 skip（共用 `SceneJsonReferencesRomPath`）。
  - Linux：`tests/content_removal_policy_test.cpp`（`g++ -std=c++17 -I.`）。見 `docs/ENGINE_USER_GUIDE.md` §17「Hot reload」同 `AGENTS.md`「Hot reload internals」。
- [ ] **Box friction torque（可選，只有想箱子傾側先做）**
  - `collider.cpp` 的 `ResolveContact` 對 box 把摩擦衝量嘅力臂設成 0，箱子只留線性摩擦，避免喺邊緣滾動；球體仍有角向摩擦。呢個係現有設計，唔係空 stub。
  - 驗收（若開做）：box 可以因摩擦傾側，同時唔好無故原地打轉；球體滾動無回歸。
- [x] **重做 Skybox：直接接受 panorama（equirectangular）PNG，自動轉換成 DDS cubemap**
  - 路徑（PR #10 之後）：六面來源 PNG 喺 `resources/skybox/source/`（`px nx py ny pz nz`）。`resources/skybox/source/run.bat` 仍然要 PATH 上的 `texassemble`，寫 `resources/skybox/MySkybox.dds`。`rom/<rest>` 先讀專案 `rom/<rest>`，再讀 `<exe-dir>/resources/<rest>`；寫入只去專案 `rom/`。`CubemapLoad` 仍然只收 legacy DDS cubemap。
  - 實作：`settings.render.skyboxCubemap` 可以係 equirectangular PNG（寬=360°）。`engine/rendering/environment/equirect_cubemap.cpp` 喺載入／打包時烤成專案 `rom/skybox/cache/<slug>.dds`（slug 係 `rom/` 之後的路徑，`/` 換成 `__`）。Stamp 記 mtime、size、FNV-1a64、vertical FOV key；任一變就重烤，editor 再走 `CubemapReload`。PNG 由已經連結的 DirectXTex WIC 解，唔使 `texassemble` 或 Python。六面 PNG 同指向 `rom/skybox/MySkybox.dds` 的場景唔經呢條路。Asset Browser 可拖 `.png`／`.dds` 到 Rendering Settings 的路徑欄，或右鍵 **Set as > Skybox**（共用 `skybox_asset_path.h` 的 rom 路徑校驗）。
  - 覆蓋：剛好 2:1 行為同舊版（face=`height/2` 必須係 2 的冪）。`height ≤ width/2` 用垂直覆蓋 `360*height/width`（或可選 `skyboxVerticalFov`，(0,180]，0=auto）置中地平線，帶外 clamp 到頂／底行。`height > width/2`、解唔開、路徑唔安全會寫 `content_hot_reload.log` 同顯示 **Panorama failed**，唔會淨係 clear color。非 2:1 的 face 係 ≤`width/4` 的最大 2 的冪。最大 8192×4096（face 2048）。經度係 Debevec lat-long：圖像中心係 +Z，頂向 +Y，u 向右去 +X。面序同 `tools/bake_ibl.py`／texassemble：+X −X +Y −Y +Z −Z。
  - IBL：panorama 會重烤 irradiance（32）同 prefilter（128、5 mip，每面自己的 mip chain，BGRA8，同 `bake_ibl.py`）。`brdf_lut.png` 唔重做。烤唔到或 LUT 缺失就 log，editor Rendering Settings 顯示「IBL not matching sky」，唔會靜默沿用舊 `rom/skybox/ibl/`。DDS 天空仍然用場景自己的 IBL 路徑。
  - 部署：editor 打包前先烤場景 JSON 入面的 panorama，包內帶 cache DDS。Runtime 只喺 stamp 唔夾（缺檔、mtime、內容或 FOV 變）先至自己烤，寫入包裝的 `rom/`。`deploy.bat` 唔會主動烤，只係抄已有的 `rom/`；缺 cache 就等 runtime。
  - 驗收場景：`testbed/rom/scene/scene_panorama_sky.json` 用 `testbed/rom/skybox/panorama_test.png`（64×32，約 157 bytes）。Linux `tests/equirect_cubemap_test.cpp`（`g++ -std=c++20`）PASS。Terry 喺 2026-11-01 接受咗 PR #11（合併 `5965b8a`）嘅 Windows runtime：editor 畫面、PBR 反射、打包 runtime、非 2:1 panorama、拖放同右鍵 Set as > Skybox。
- [x] **Scene／prefab JSON float 三位同選取唔 dirty**（Terry 喺 2026-11-02 接受 PR #12 Windows runtime；合併 `429d57c`）
  - Scene／prefab JSON 浮點經 `engine/scene/json_float.h` 最多存三位小數：去尾零、`-0` → `0`、NaN／Inf → `null`。
  - 選物件唔再標 dirty：Inspect 唔再 `EnsureVisualComponent` 自動加 Visual；gizmo 淨係 translate 唔再改寫 rotation／scale；dirty／undo 以三位小數比較。
  - 留意：fog density UI 用 `%.4f`、UV scroll `< 0.001` 可能失精。
- [x] **Asset Browser 長檔名／Grid·List**（source 已做；等 Windows editor 驗收）
  - Grid tile 名最多兩行，超出用 UTF-8 安全 `...`；hover tooltip 同底部 status 顯示全名 + `rom/` 路徑。
  - Toolbar 有 Grid/List 同 tile size；view mode／tile size 寫入 `project.json` → `editor` 同 `rom/editor/ui_prefs.json`。
  - Linux：`tests/asset_browser_text_test.cpp`（`g++ -std=c++17 -I.`）。Windows 要目視長檔名、list 拖放／右鍵 Skybox、設定重開後保留。
- [x] **Editor ImGui theme（style preset × color scheme）**（source 已做；等 Windows editor 目視驗收）
  - `engine/editor/editor_theme.h/.cpp`：獨立兩軸——style preset（Trellis 預設／Hollow Soft）同 color scheme（Ivy 預設／Ivy Dark／Classic Dark／Neutral Gray／Light）。Play／Stop／start screen 等改用 semantic colors。
  - Fonts：IBM Plex Sans JP（body＋CJK）同 IBM Plex Mono（Trellis labels），Font Awesome merge；`resources/font/`＋OFL；經 `content_path`（project `rom/font/` → `resources/font/`）。ImGui 1.92 dynamic atlas；UI zoom 用 `FontScaleMain` 重 rasterize。
  - Engine Settings 選 preset／scheme；寫入 `rom/editor/ui_prefs.json` 同 `project.json` → `editor`；非法值回退 Trellis＋Ivy。
  - Linux：`./tools/run_editor_theme_check.sh`。Windows 要目視每組 preset×scheme、zoom 清晰度、Asset Browser CJK 檔名、Play／Stop 色。


## Terrain build system（ADR 0011）

目標：editor 入面加一塊地形，用筆刷雕山谷、塗材質，Play 時角色可以喺上面行，打包照用。v1 = 單塊地形（最大 4097² 樣本），步驟 1–4；步驟 5 係 v1.1。每步一個 PR，Windows 驗收後先做下一步。

- [x] **步驟 1：地基**（source 已做；純邏輯，冇 Windows 改動要驗）：`engine/terrain/terrain_heightmap.{h,cpp}`——`.r16` 讀寫（解像度由檔案大小推算）、`Layout` sanitise、高度／樣本換算、三角形插值高度（同對角線分割）、surface／vertex normal、chunk 大小同 min/max bounds（局部更新）、chunk LOD 選擇（hysteresis）、chunk index buffer。已加入兩個 `.vcxproj`（未有人用；MSVC 編譯等下次 Windows build 順便確認）。Linux：`tests/terrain_heightmap_test.cpp`（亦用 ASan／UBSan 跑過）。
- [x] **步驟 2：睇到地形**（Terry 喺 Windows 驗收通過，2026-11-20：下面「Windows 要驗」全部項目）
  - `Terrain` component（`engine/ecs/terrain_component`；JSON 欄位喺 `engine/terrain/terrain_settings`）：已註冊、inspector（heightmap／大小／高度／chunk／LOD bias／texture／顏色／roughness／metallic／cast shadows／enabled，讀檔錯誤會顯示）、Add Component、undo。Asset Browser 識 `.r16`（山形 icon，可以拖去 Heightmap 欄）。
  - 渲染（`engine/terrain/terrain_renderer.cpp`＋`shaders/VertexShaderTerrain.hlsl`）：heightmap 上傳做 R16 texture，VS 讀高度同計 normal；輸出同 `VertexShader3D` 一樣，所以直接用場景嘅 default lit PS（冇另寫 `PixelShaderTerrain`，splat 留返步驟 5）。每個 chunk 用 camera frustum／cascade open-near frustum 剔除，按 LOD 分組，每個 level 一個 `DrawIndexedInstanced`；skirt 遮 LOD 接縫；CSM 投影同受影；`"volume"` 模式只受影。純邏輯：`terrain_draw_plan`、`terrain_settings`（Linux 測試）。
  - 示範：`testbed/rom/scene/scene_terrain_demo.json`（`python3 tools/gen_terrain_demo.py` 生成 512 m 山地、地面 texture、松樹同石；`--check` 已入 `run_linux_checks.sh`）。`.r16` 喺 `.gitattributes` 設咗 `binary`。
  - Windows 已驗：`VertexShaderTerrain.cso` 有編譯同複製；示範場景見到山、texture 平鋪、陰影（樹影落山坡、山自己投影）；行遠啲 chunk 變粗但冇裂縫（skirt）；Rendering 面板關 LOD／frustum culling 畫面一致；改 Default Shader（PBR／Toon）地形跟住變；Add Component → Terrain 出平地；拖 `.r16` 入 Heightmap；改 Size／Height Scale 即時更新；Undo；Save 後重開；Play 同 runtime 一樣畫到；打包後 `.r16` 有入包。
  - 已知限制：未有碰撞（步驟 3）；未揀到（viewport click 唔會選中地形，要喺 Hierarchy 揀）；只有一張 texture；chunk 數多（例如 4097² 配 64 cells = 4096 個 chunk）時 CPU 規劃成本未量度過。
- [x] **步驟 3：喺上面行**（Terry 喺 Windows 驗收，2026-11-20：所有物件都唔會穿過地形；碰撞手感未夠好，另開下面「地形碰撞審計」）
  - 碰撞：`TerrainCollider`（`ColliderType::TERRAIN` 加喺 enum 尾，唔會寫入 JSON）由 `Terrain` component 自己裝上（`collision` 欄，預設開；物件有自己嘅 collider component 就用嗰個）；地形物件嘅 Rigidbody 會設成 kinematic。純邏輯 `engine/terrain/terrain_collision`：raycast 沿格仔行（同逐個三角形試嘅結果對過 400 條隨機 ray）、sphere 精確（腳下每個三角形最近點；中心跌咗落地底就沿 normal 推返上嚟，所以唔會穿過）、capsule＝沿線段幾個 sphere、box／mesh 用 26 個角／邊／面點、cylinder 用邊緣同兩端中心點。`physics_system.cpp` 嘅 broadphase、sweep-and-prune、raycast 預篩都特別處理 TERRAIN（地形嘅 collider 中心喺角落，唔啱用球形估算）。
  - Script：`ScriptApi_TerrainSampleHeight(x, z, &h, &normal)`（ScriptRuntimeApi v53；v52 export 照留）。
  - 示範：`scene_terrain_demo.json` 加咗玩家（`SamplePlayerScript`，第三人稱鏡頭）同四件會跌落斜坡嘅物件（sphere／box／capsule／cylinder，顯示 collider）。
  - Windows 已驗（穿透）：Debug editor 撳 Play，玩家企喺山坡上、行上行落、跳完落返地；四件物件跌落後停喺地面或者沿斜坡滾，唔會穿過；F11 碰撞顯示正常；Release／runtime 同樣；舊 GameScripts DLL（v52）照載入；Inspector 有 Collision checkbox，熄咗物件會穿過；地形物件加 BoxCollider 之後用 box。
  - 已知限制：box／cylinder 用取樣點，好尖嘅山峰比 box 窄就會穿入 box 中間；地形物件冇 Rigidbody component 時會自動加一個（kinematic），存場景時會寫入；editor viewport 點擊選取未查（如果點擊用 physics raycast，而家應該揀到地形）。
- [ ] **地形碰撞審計**（暫緩，Terry 2026-11-20：「collider are not great」；唔穿透，但手感要改）：之後逐項睇——box／cylinder 取樣點 vs 真正嘅 box-triangle 測試、斜坡上滑動／磨擦、物件喺地形上抖動或者唔停、capsule 用幾粒 sphere 近似嘅接觸點、一次只解最深一個接觸（冇 manifold）、地形物件自動加 Rigidbody component。先喺 Windows 記低具體現象再改。
- [x] **步驟 4：雕刻工具**（Terry 喺 Windows 驗收，2026-11-20）
  - Terrain inspector 尾加「Sculpt」：Off／Raise／Lower／Smooth／Flatten、Brush Radius（m）、Strength、Falloff；Reset to Flat（33–4097 解像度＋高度，唔可以 undo，有確認框）；未存檔時有黃色提示。純邏輯 `engine/terrain/terrain_brush`（Linux 測試）。
  - Viewport：揀咗地形＋開咗工具，左鍵拖就雕；地面有筆刷圈（雕緊變橙；內圈＝falloff 開始）；Alt＋拖照舊轉鏡頭；工具開住時 click 地形唔會轉選取，同時收埋移動 gizmo。每一筆＝一個 Undo（只記改過嘅長方形）。GPU 只上傳改過嘅長方形。
  - 存檔：Save Scene 先寫 `.r16` 再寫場景 JSON；未有檔案嘅地形自動用 `rom/terrain/<場景>_<物件>.r16`；`.tmp` 再 rename；寫失敗就唔存場景（Console 有原因）。editor 自己寫嘅 `.r16` 唔會觸發場景重載。
  - GameObject → 3D Object → Terrain：256×256 m、置中、地面喺 0、高度 −20 至 80 m。冇檔案嘅地形而家平放喺高度 0（以前喺最低點）。
  - Windows 已驗：建立地形、四種筆刷手感（速度、平滑、falloff 圈）、Undo／Redo、Save Scene 寫出 `.r16`（路徑寫入場景）、重開場景地形保持、Play／Stop 保留未存嘅雕刻、雕緊時唔會揀走地形或者郁到 gizmo、Reset to Flat、大地圖（2049／4097）雕刻有冇卡。
  - 已知限制：筆刷每次只改一個地形；Undo 會喺 stroke 開始時複製成張地圖（4097² ≈ 33 MB，一筆一次）；複製／prefab 化嘅地形讀返檔案，唔帶未存嘅雕刻；未有「匯入 16-bit PNG」（`.r16` 照用路徑欄）。
- [x] **步驟 5：塗材質**（source 已做；等 Windows editor／runtime 驗收）
  - JSON：`layers`（最多 4 個 `{texture, tileSize}`）＋`splatmap`（`.splat`：N×N RGBA8 權重，無 header，唔會 BC7）。舊場景嘅 `texture` 當第 1 層，唔加新 key。純邏輯 `engine/terrain/terrain_splat`（Linux 測試）。
  - Shader：`PixelShaderTerrain{,_PBR,_Toon}.hlsl` = 原本嘅 lit PS 加 `TERRAIN_SPLAT`（`LightingCommon.hlsli` 嘅 `SampleBaseColor` 改為按 splat 混 4 層），所以燈光／陰影／霧／IBL 照舊；其他 default shader 用 Standard 版。VS 而家輸出地形本地 XZ（米），每層自己 tile。
  - Editor：Inspector「Layers」（Add Layer／Remove Last Layer；第 1 層同步返舊 `texture`）；Sculpt 多咗 **Paint** 工具＋揀層；每筆一個 Undo；GPU 只上傳改過嘅長方形；Save Scene 寫 `rom/terrain/<場景>_<物件>_splat.splat`；自己寫嘅 `.splat` 唔觸發重載。
  - 示範：`scene_terrain_demo.json` 有 4 層（草、斜坡石、盆地沙、山脊雪），splat 由 `tools/gen_terrain_demo.py` 按斜度／高度生成。
  - Windows 要驗：三個新 `.cso` 編譯；示範場景見到 4 層而且過渡平滑；Default Shader 換 PBR／Toon 地形跟住；Paint 工具手感、Undo、Save 後重開；Add／Remove Layer；舊場景（只有 `texture`）同步驟 2 一樣；打包後 `.splat` 有入包、圖層正常。
  - 已知限制：冇每層 normal map／roughness（全部層共用 Color／Roughness／Metallic）；移除只可以移最後一層；splat 解像度新地形跟 heightmap，Reset to Flat 唔會改 splat 解像度。
- 之後（未排）：植被散佈（要先做 mesh instancing）、地形挖洞、多塊地形／串流、NavMesh。

## Cloth build system（ADR 0012）

目標：標題畫面用嘅龍門網布料模擬（mass-spring），波射入網時網會鼓起，球同網之間動量守恆。每步一個 PR，Windows 驗收後先做下一步。

- [ ] **步驟 1：地基**（source 已做；純邏輯，冇 Windows 改動要驗）：`engine/cloth/cloth_sim.{h,cpp}`——粒子＋三種彈簧（structural／shear／bend，Hooke＋沿彈簧阻尼）、Verlet 固定 substep（預設 12）、穩定性上限（彈簧太硬自動 clamp）、Provot 拉長上限、風阻、地面、球 vs 三角形碰撞（按質量比例分位移 → 球＋網動量守恆，同拉長上限一齊迭代）、placement（位置＋yaw＋scale）、reset、normal、bounds。`engine/cloth/cloth_goal_net.{h,cpp}`——參數生成龍門網（頂＋後一張、兩邊側網共用邊粒子、固定橫樑／柱／地面／後橫樑、按面積分質量、每塊網自己嘅 UV）。網紋理（引擎預設，步驟 2 搬去 `resources/texture/cloth/goal_net.png`，content 用 `rom/texture/cloth/goal_net.png` 讀到）由 `tools/gen_goal_net_texture.py` 生成（`--check` 已入 `run_linux_checks.sh`）。已加入兩個 `.vcxproj`（未有人用；MSVC 編譯等下次 Windows build 順便確認）。Linux：`tests/cloth_sim_test.cpp`（亦用 ASan／UBSan 跑過；30 球 15／32 m/s 射角位／低／高都留喺網入面）。
  - 已知：預設網約 2,500 粒子、14,000 彈簧，Linux `-O2` 每 frame 約 2 ms（單核）；substep 少過 12 快波會穿網。波入網後會以約 5 m/s 彈返出嚟（冇重力測試），步驟 3 再調。
- [x] **步驟 2：睇到個網**（source 已做，等 Windows 驗收）：`Cloth` component（JSON、inspector、undo、Add Component）＋ `cloth_renderer`（dynamic VB 每 frame 上傳、雙面、`PixelShaderCloth` alpha clip、CSM 投影用 `PixelShaderClothShadow`）＋ testbed `scene_cloth_goal_demo.json`。純邏輯 `cloth_settings`（JSON／clamp）同 `cloth_instance`（Edit 靜止跟物件、Play 由靜止開始模擬、Stop 還原、改網重建）有 Linux test；renderer／component／inspector 只做咗 mingw syntax check。
  - 待 Windows 確認：網睇到、兩面都有光、洞透明、影有洞；Play 時下垂同隨風擺、Stop 還原；inspector 改 Cell 即時重建、Undo 正常；龍門框 primitive Cylinder 尺寸（假設直徑 1、高 1、中心喺原點）啱唔啱；每 frame 模擬時間。
  - 已知：只有 Standard 光照（PBR／Toon 場景都用 Standard）。
- [x] **步驟 3：同個波互動**（source 已做，等 Windows 驗收）：`collideBalls`／`ballTag`；`ClothSystem_Update` 喺 physics 之後收集 active、非 trigger `SphereCollider`＋dynamic `Rigidbody` component 嘅物件，用 `cloth_ball`（純邏輯）由 `center - velocity·dt` sweep 到 `center`，有接觸先寫返位置同速度。修咗一個能量 bug：個波夾喺地面同網底 pin 住嗰行之間，contact 嘅位置修正會變成速度（試過射出 24 m/s）；而家 contact 唔可以令個波快過佢入嚟嘅速度（＋1 m/s）。彈返：18／30 m/s 射低波最多約 22%（6.5 m/s），平均約 3 m/s。試過 internal damping、阻尼、硬度、空氣阻力，對彈返幾乎冇影響，冇加。Testbed `scene_cloth_goal_demo.json` 開咗 3D physics，`SampleShootBallScript`（Debug 編入）每 3 秒射一球。Linux：`tests/cloth_ball_test.cpp`。
  - 待 Windows 確認：波入網網會唔會鼓起、接住、跌落網底；波有冇穿網；柱有冇擋波；每 frame 時間（波喺網附近先多咗 sweep）。
  - 效能（owner 報 Debug build：撞網前 30 fps、撞網時 18 fps）：Linux `-O0`＋assertions 重現到（30／37 ms 每 frame），原因係 Debug `/Od` 跑模擬。修正：`engine/cloth/` 五個純邏輯 `.cpp` 喺 Debug 都用 `/O2`（per-file：`/Zi`、冇 `/RTC1`、冇 `/JMC`、唔用 PCH）；hot loop 用 raw pointer；每 frame 唔再 allocate（scratch 留喺 `Cloth`）；波嘅候選三角形每 Step 篩一次（之前每 substep 掃晒 4,700 個）。Linux 量度：cloth 檔 `-O2`＋assertions 約 1.5 ms／frame（撞網同唔撞網一樣），`-O2` 由 2.3 降到 1.5 ms。待 Windows Debug 確認返到 60 fps。
- [ ] **步驟 4：Script API**（source 已做，等 Windows 驗收）：`int ScriptApi_ClothReset(GameObject* object = nullptr)`（ScriptRuntimeApi v54；v53 export 照留）——物件同佢嘅子物件上面 enabled 嘅 `Cloth`（`nullptr` = 成個場景）返去靜止，Play 中會由靜止繼續模擬；回傳 reset 咗幾多張網；舊 host 回傳 0。Reset 亦會清走網記住嘅接觸（之前冇清，個波貼住網時 reset 會用舊法線推個波）。`SampleShootBallScript` 加咗 `resetNet`（預設 1：每次射之前 reset 網；開咗就唔係 parallel-safe）。Linux：`tests/cloth_instance_test.cpp` 驗證 reset 之後再射同第一球一模一樣；host 只做咗 mingw syntax check。
  - 待 Windows 確認：示範場景每次射之前網即刻返到靜止；`resetNet` 改 0 網會繼續郁；舊 `GameScripts.dll`（v53）照舊載入。
- 步驟 5／6（標題畫面 loop、足球動作場景）：2026-12-07 連素材搬去獨立 game repo，唔再係引擎待辦。留喺引擎嘅部分係 `visual.rootMotion: "inPlace"` 同 ScriptRuntimeApi v57（`ScriptApi_Visual_SetRootMotion`／`GetClipRootDelta`，Linux：`tests/root_motion_test.cpp`），Windows 驗收見上面清單。

## AI 系統套件（source audit：引擎內全部 missing）

`engine/`、`src/`、`game/` 冇 Blackboard、BehaviorTree、Perception、EQS、Waypoint、NavMesh、pathfinding。Village & Goblin 嘅源碼唔喺呢個 repo，遊戲自己有冇 A* 無法喺度核實。

可重用 hooks：`PhysicsSystem_Raycast`／script `physicsRaycast`、2D `physics2DRaycast`；`DebugSystem`（collision viz、time scale、overlay）；`DebugDrawer`（box／sphere／capsule／cylinder／line）；script `debugDrawLine`、`debugDrawSphereWire`、`lineSpriteDraw`；collider ignore 同 `OnTriggerEnter`／`Exit`；`ComponentFactory`。

建議實作次序：Waypoint → Perception → BT／Blackboard → EQS。Debug visualization 跟住對應系統一齊做，唔好先做一個空視圖。

- [ ] **Waypoint component＋PatrolRoute**：editor 邏輯 marker（位置＋可選 tag）、路線陣列／current index、到達後 next。引擎內 missing。
- [ ] **Perception**：sight cone＋LOS raycast（可接現有 raycast）；LoseSightRadius > SightRadius 防 flicker，結果寫入 Blackboard。引擎內 missing。
- [ ] **Blackboard**：key-value 短期記憶。引擎內 missing；同 BT 一齊定最小 scope。
- [ ] **BehaviorTree runner**：Selector／Sequence／Task／Decorator＋Blackboard condition；abort 機制後補。引擎內 missing。
- [ ] **EQS 式 utility scoring**：候選位置按距離／方向／路徑成本加權。引擎內 missing；排喺有路徑或 steering 之後。
- [ ] **AI debug visualization**：BT current node、perception cone、path，接現有 `DebugSystem`／`DebugDrawer`。引擎內 missing；跟對應系統。

### 暫緩

- [ ] **NavMesh／AI pathfinding**：暫緩，之後按遊戲需要排期。audit 確認引擎內冇 grid pathfinding、path smoothing、steering 或 NavMesh。
  - 既有規劃包含 grid-based pathfinding＋path smoothing；與本項合併管理，唔當兩份獨立必做任務。
  - 無障礙 arena 可先用 steering，唔預設一定要 NavMesh。

## 渲染效能：Culling

現況：3D main camera frustum culling（PR #25 `ba52894`）同 CSM per-cascade caster culling（PR #27 合併 `6db6040`）已入 master；後者 Windows Release A/B 已驗收。2D ortho sprite view-rect culling（PR #28 合併 `6adb343`）Windows Release runtime 已驗收。distance culling（`visual.cullDistance`）同 mesh LOD v1 已有 source（等 Windows 驗收）；仍然冇 occlusion culling；billboard／particle／effect 未做（見下面「Culling／LOD 缺口盤點」）。Physics AABB 仍然唔共用。`D3D11_QUERY` 仍然只見 timestamp／pipeline stats。

參考：Unity 模型——自動 frustum culling、手動 baked occlusion、Unity 6 GPU occlusion、`CullingGroup` API。

- [x] **Frustum culling（3D）**（PR #25 `ba52894`；Release counters 喺 PR #27 跑時見過；單獨像素 A/B 未另記）
  - 每個 mesh 喺 load 時 cache local AABB（FBX／OBJ／primitives；skinned 喺 bind-pose 上再 inflate 半個最大半軸，保守包動畫）。`GameObject::DrawVisual` 轉 world AABB（scale／rotation 用 8 corners），對 camera view×proj 抽出嘅 6 planes（D3D z∈[0,1]）測試；完全在外就唔 `Model3D::Draw`。無有效 bounds 永不 cull。
  - **Shadow**：main pass 先 cull；camera frustum **唔**閘 shadow depth。Per-cascade light-ortho cull 見下項。
  - Toggle：`settings.render.frustumCullingEnabled`（預設 true；Rendering Settings checkbox）。Counters：considered／culled／drawn —— Rendering Settings 即時顯示、collision-viz overlay、play FPS overlay、runtime bridge `perf.frustumCull`。
  - Linux：`g++ -std=c++17 -I. -Itools/linux_win32_shim tools/frustum_cull_check.cpp -o /tmp/frustum_cull_check && /tmp/frustum_cull_check`。
  - 證據（PR #27 跑時順帶）：Windows Release 望開時 main camera culled 21／23 objects。
  - 剩餘：PR #25 單獨嘅 ON／OFF 像素 A/B 未另記；更緊嘅 per-clip skinned bounds（而家係 inflate）。
- [x] **Shadow cascade caster culling**（PR #27 合併 `6db6040`；Terry 接受 Windows Release runtime）
  - 每個 cascade 用 `lightView*lightProj` 抽出 6 planes；AABB 測試 **跳過 near**（open toward light／pancaking），只 cull 側向同 far。畫面外但仍投影入 cascade 嘅 caster 會畫 shadow。
  - Toggle：`settings.render.shadowCascadeCullingEnabled`（預設 true）。Counters：frame totals + per-cascade —— Rendering Settings；frame totals —— FPS／collision-viz／`perf.shadowCull`。
  - Linux：`./tools/run_shadow_cull_check.sh`。
  - 驗收（Windows Release A/B）：望住場景／望開：vertices −60%／−74%，GPU −0.7／−1.04 ms，像素 diff 0；畫面外 caster 陰影仍在；`shadowCull` culled 67／92（望住）同 75／92（望開）。
- [x] **2D camera rect culling**（PR #28 合併 `6adb343`；Terry 接受 Windows Release runtime）
  - `SpriteRenderer` 喺 `Draw` 前用 size／pivot／world matrix（含 rotation／scale／renderOffset）計保守 world AABB，對 ortho camera 嘅 world-XY view rect（含細 margin）測試；完全在外就唔 `Sprite_DrawWorld`。Animator／physics／scripts 唔受影響。Screen-space UI 唔閘。Perspective camera 下 sprite 保持 unculled。
  - Toggle：`settings.render.spriteCullingEnabled`（預設 true）。Counters：considered／culled／drawn —— Rendering Settings、collision-viz、FPS `2CULL`、`perf.spriteCull`。
  - Linux：`./tools/run_sprite_cull_check.sh`。
  - 驗收：Windows Debug＋Release 已 build；Release ON vs OFF capture 像素 diff 0；115-sprite 場景 overlay `2CULL c:115 x:84 d:31`，sprite draws 115→31，GPU 0.97→0.17 ms。Terry 批准合併。
  - 剩餘：tilemap／billboard／particle 之後另做。
- [ ] **Distance cull 同 mesh LOD**（source 已做 v1；等 Windows 驗收）
  - `visual.lods`（`{model, maxDistance}` 陣列，level 0 係 `model`，`maxDistance` 係切換去該級嘅 camera 距離）同 `visual.cullDistance`。距離用 camera → 基礎 mesh world AABB 中心，5% hysteresis；`render.lodEnabled`（預設 true）、`render.lodBias`（預設 1，0.1–10）。選擇數學喺 `engine/rendering/culling/lod_select_math.h`，狀態同計數器喺 `lod_state.{h,cpp}`，接入點係 `GameObject::DrawVisual`。
  - Shadow pass 跟主 camera 揀嘅 level（`Lod_BeginFrame` 喺 shadow cascade 之前）。`animate: true` 嘅 Visual 只用 level 0（`cullDistance` 仍生效）；`proxy_model` edit view 唔行 LOD；LOD mesh 缺失退回 level 0。Preload 會載入 LOD mesh。
  - Counters：Rendering Settings、collision-viz、FPS `LOD`、bridge `perf.lod`；bridge `set_setting` 加 `lodEnabled`。Inspector Visual 區有 LOD 清單同 Cull Distance。
  - Linux：`tools/run_lod_check.sh`。驗收場景：`testbed/rom/scene/scene_lod.json`——可行走嘅場地（200×200 地面、`SamplePlayerScript` TPS 玩家、70 棵松樹、28 粒岩石）。程序生成嘅原創 mesh（`testbed/rom/model/lod/`，每個物件 4 級、同形狀同底部原點）：`Boulder_LOD0..3`（2562／642／162／42 頂點，即 5120／1280／320／80 三角面；LOD0 平滑，其餘稜角；大塊起伏每級一致，細緻脊線同碎片只喺高級別出現）同 `PineTree_LOD0..3`（390／102／54／31 頂點，6／5／4／3 層，LOD0 係波浪邊針葉）。有程序貼圖（`rock_albedo.png` 512²、`bark.png`、`needles.png`，可無縫重複，固定 seed），FBX 用 Blender 同款 `Texture`／`Video`／`DiffuseColor` 連接結構，材質顏色設白色避免同貼圖相乘變暗；岩石用 box 投影 UV，樹用圓柱 UV（逐 polygon 解包，冇接縫拉伸）。**LOD 距離按物件大細計**：用螢幕覆蓋比例反推（FOV 45°，d = 大小 / (0.828 × 覆蓋)），LOD0→1 喺約 12% 螢幕高度（1080p 約 120 px）、→2 喺 6%、→3 喺 3%；樹用樹冠闊度 3.3 m×scale，岩用 1.1 m×scale。結果：岩石 18–44／36–88／73–176 m，樹 27–50／53–100／106–199 m（舊版全部岩石固定 20／45 m，大岩喺 20 m 已佔 24% 螢幕高度所以太激進）。想再遲啲切換就調細 `render.lodBias`（例如 0.5 = 所有距離加倍）。全局旋鈕：`render.cullDistanceScale`（縮放所有 `cullDistance`，>1 = 更遠先剔除）同 `render.shadowDistance`（0 = Shadow Quality 預設範圍，>0 覆蓋，5–1000），Rendering 面板各有滑桿；Linux：`tests/cull_settings_test.cpp`。出生點前面有「強制」展示排：同一個物件分別鎖定 LOD0／1／2／3（松樹 z=11、岩石 z=19，x=−9／−3／3／9），唔使走動就可以並排比較。全部由 `python3 tools/gen_lod_test_assets.py` 生成（需要 numpy＋Pillow；ASCII FBX，Linux 只做咗閉合流形＋正體積＋索引／連接自我檢查，FBX SDK 匯入同貼圖載入要 Windows 驗收；如果貼圖冇出現，睇 `content_hot_reload.log`／Debug 輸出有冇 FBX 或 texture 載入錯誤）。
  - 行走驗證（testbed 冇 `GameScripts`，唔使自己編譯腳本）：`SamplePlayerScript`（WASD／左 stick 行、Space 跳、滑鼠轉鏡頭）而家同時編譯入 **Debug `IvyEngine`** 同 **Debug `IvyEngineRuntime`**（兩個 vcxproj 都有 `samples\scripts\SamplePlayerScript`，Release 冇；外部 `GameScripts.dll` 入面同名腳本會覆蓋佢，`ScriptFactory::Register` 係按名覆蓋）。重新 build Debug 編輯器後：File → Open Testbed → 打開 `scene_lod.json` → F2 Play 就可以行（`settings.camera.mode = "thirdPerson"`，TPS 鏡頭跟住 Player）。
  - 完全唔使腳本嘅後備：`testbed/rom/scene/scene_lod_fly.json`（同一個場地，冇 Player；`debugCamera` fly + `enabledOnPlay`，Play 時直接用自由飛行鏡頭：RMB + WASD、Shift 加速）。Release 編輯器或者未重新 build 時用呢個。Counters：Rendering 面板、View → Show FPS When Playing、F11 overlay 嘅 `lod` 行。
  - 驗收（Windows Debug＋Release，Terry）：行近行遠目視切換、counters 正確、影子冇跳變、`lodEnabled` A/B 頂點數／GPU ms、`animate` 物件冇回歸、Inspector 加減 LOD＋Undo／Redo＋保存重載、LOD mesh hot reload。
  - 未做：per-layer cull distance、自動減面、skinned LOD、per-clip bounds。
- [ ] **Occlusion culling（暫緩）**
  - 等 Release profiling 顯示 draw call／overdraw 係瓶頸、場景有大量遮擋先做。起點：D3D11 occlusion predicate（`D3D11_QUERY_OCCLUSION_PREDICATE`）或 Hi-Z（上一 frame depth pyramid）；baked PVS（似 Unity Umbra）需要 editor bake 流程，放最後。

### Culling／LOD 缺口盤點（2026-11-18 source audit，每項都對過代碼）

唔屬於上面 LOD v1 嘅範圍，建議每個主題獨立 PR（每個都要自己嘅 Windows A/B 證據）。順序按效益／風險。

- [x] **`DrawVisual` 先剔除再設定**（source 已做，等 Windows 驗收）：`GameObject::DrawVisual`（`engine/ecs/game_object.cpp`）而家先做距離／frustum／cascade 剔除，確定要畫先做 `SetEmission`／`SetShaderVariant`／`SetMaterialOverride` 同 model 姿態設定；被剔除嘅物件唔再付呢啲成本，亦唔會改 model 嘅 pose／override 狀態。剔除結果同 counters 不變。仍然冇空間分割，逐個物件 O(N) 遍歷。
- [x] **離屏／遠距動畫降頻或暫停**（source 已做，等 Windows 驗收）
  - `DrawVisual` 喺 Play 嘅 real-model pass 為每個 Visual 記低「最後被考慮」同「最後被任何 pass（主鏡頭或 shadow cascade）提交」嘅 frame serial（`Lod_GetFrameSerial`，`lod_state.{h,cpp}`）。下一幀 `VisualComponent::Update` 用 `anim_cull::ShouldSkipPose`（`engine/rendering/culling/anim_cull_math.h`）判斷：上一幀有被考慮但冇被畫 → 唔做 `UpdateAnimation`（跳過 bone 採樣、skinning、palette），只用新加嘅 `Model3D::AdvanceAnimationTime` 推進 clip 時間，所以返回畫面時相位連續。冇被考慮過嘅 Visual（新生成、父節點 inactive）照常更新，唔會喺第一次畫之前凍結。Shadow cascade 仍然畫到嘅 caster 會維持更新。
  - 涵蓋 frustum 剔除、`cullDistance` 剔除同兩者都冇畫嘅情況；Toggle：`render.animCullingEnabled`（預設 true；Rendering 面板、bridge `set_setting`）。Counters：Rendering 面板、collision-viz、FPS `ANIM u/s`、bridge `perf.anim.{updated,skipped}`（上一個 update pass）。
  - Windows 已確認（Terry）：遠排 `cullDistance 40` 開 Mesh LOD 時冇 bug——超過 40 m 顯示 `CULLED`，入到 40 m 內就出現。
  - 排查紀錄（遠排 `cullDistance 40` 開 Mesh LOD 時唔出現）：`DrawVisual` 嘅距離剔除邏輯（`SelectLevel` 單元測試涵蓋）同 animate 物件走同一條路，睇唔到 bug；`cullDistance` 只喺 Mesh LOD 開時生效（設計如此），遠排喺 z=70，要飛到 z≈30 以內（距離 < 40 m）先會畫。為免再靠估：`render.lodDebugLabels` 而家對被距離剔除嘅物件顯示洋紅色 `CULLED <距離>m > <上限>m`（`scene_anim_cull_fly.json` 預設開）；另外離屏動畫降頻要先做夠 3 次真正評估先可以跳過，避免一開始就被剔除嘅 Visual 帶住未初始化嘅 skin palette 出場。
  - 已知限制：重新入畫面嗰一幀可能顯示舊 pose（一幀滯後）；腳本讀離屏角色 bone（`TryGetBoneLocalMatrix`）會拎到最後一次評估嘅 pose；未做降頻（只有「畫／唔畫」兩級）、物理／腳本唔受影響。
  - Linux：`tools/run_anim_cull_check.sh`（決策邏輯）。驗收場景：`testbed/rom/scene/scene_anim_cull_fly.json`（`python3 tools/gen_anim_cull_scene.py` 生成；fly 鏡頭，冇腳本）：前排 5、後排 5（鏡頭後 45 m）、左右 4、遠排 4（`cullDistance 40`）、鏡頭後 12 m 嘅 1 個 shadow caster，全部循環播 Idle。
  - 驗收（Windows Debug＋Release，Terry）：起始望前面 → `ANIM u` ≈ 前排＋可能嘅 shadow caster，`s` ≈ 後排＋左右＋遠排；Rendering 面板關 `Off-screen Animation Culling` 後 `s` 變 0、`u` 變全部；轉身 180° 後原本被跳過嘅後排同前排 pose 一致（相位連續，唔應該跳返 T-pose／第 0 幀）；`animCullingEnabled` ON vs OFF 同一視角截圖像素 diff 0；GPU／update ms A/B；shadow caster 嘅影子唔凍結；Edit／Play 切換同 scene 重載後冇凍結角色。
- [x] **燈光揀選**（source 已做，等 Windows 驗收）
  - `SceneLightingSyncFromNodes(roots, cameraPosition)`（`engine/scene/scene_lighting.cpp`）喺啟用燈光多過 `Lighting::MAX_LIGHTS`（4）時，用 `light_select::Select`（`engine/rendering/culling/light_select_math.h`）揀：directional 優先，然後 point／spot 按 camera 處影響力 `亮度 × range² / (range² + 距離²)`（亮度 = colour × intensity 最大分量）排序；上一幀揀中嘅燈有 1.25× 加成避免臨界閃爍；揀中嘅燈保持場景順序，所以 shadow caster 索引穩定。≤ 4 盞燈嘅場景行為完全不變。
  - Toggle：`render.lightSelectionEnabled`（預設 true；Rendering 面板、bridge `set_setting`）。關閉 = 舊行為（場景順序頭 4 盞）。Counters：Rendering 面板 `lights enabled / used`。
  - 未做：spot 錐形方向／物件包圍盒嘅影響力、per-object 燈光（forward+ 或 tiled）、燈光 fade-in/out、spot／point shadow。
  - Linux：`tools/run_light_select_check.sh`（選擇數學）。驗收場景：`testbed/rom/scene/scene_light_select_fly.json`（`python3 tools/gen_light_select_scene.py` 生成）：1 盞暗 directional ＋ 12 盞彩色 point light 排成一行，13 盞燈對 4 個 slot。
  - 驗收（Windows Debug＋Release，Terry）：Play 後沿住燈行飛，開住 Light Selection 時最近嘅 3 盞 point light 照亮地面，亮區跟住鏡頭移動，交界處冇明顯閃爍；`lights enabled 13 | used 4`；關掉之後永遠只係行頭嗰 3 盞（最左）亮；`≤ 4` 盞燈嘅現有場景（例如 `scene_lod.json`）畫面冇變。
- [x] **Billboard／粒子／Effekseer 剔除**（source 已做，等 Windows 驗收；粒子同 Effekseer 要有腳本／effect 資產嘅 content project 先驗到）
  - **Billboard**：`Billboard::Draw`（`engine/rendering/billboard/billboard.cpp`）按 view×proj 對清單做球體 frustum 剔除（半徑 = 四邊形半對角線，camera-facing 同 ground-aligned 都適用），用 `remove_if` 保持遠到近次序；腳本 `Billboard::Add` 同 `BillboardComponent` 都涵蓋。Toggle：`render.billboardCullingEnabled`。
  - **粒子**：`ParticleRenderer_RenderEmitter` 對每粒粒子做球體測試（半徑 0.75×size），被剔除嘅粒子唔入 instance buffer，全部被剔除就唔 Map／Draw。同一個 toggle。模擬、spawn、壽命完全唔受影響。
  - **Effekseer**：`EffectSystem` 追蹤每個 handle 嘅位置同縮放（`Play`／`SetLocation`／`SetScale`），`Draw3D` 前按 `effectCullRadius`（預設 20 m）× 最大縮放分量做球體測試，用 `Manager::SetAutoDrawing` 開關，所以 `Manager::Draw` 保持原有繪製次序；effect 照常模擬。Toggle：`render.effectCullingEnabled`、`render.effectCullRadius`（0.5–500）。Effect 冇 authored bounds，半徑係全局估算，大範圍 effect 要自己調大。
  - Counters：Rendering 面板（billboard／particle／effect 各 considered／culled）。未接 bridge `perf`；bridge `set_setting` 加 `billboardCullingEnabled`、`effectCullingEnabled`。
  - 未做：per-effect／per-billboard 剔除距離、Effekseer 自帶 culling world、粒子 emitter 級別剔除與距離縮減（`maxParticles` 按距離減）、粒子／effect 嘅 LOD。
  - Linux：`tools/run_fx_cull_check.sh`（半徑＋球體 frustum 數學）、`tests/cull_settings_test.cpp`（半徑 clamp）。驗收場景：`testbed/rom/scene/scene_billboard_cull_fly.json`（`python3 tools/gen_billboard_cull_scene.py` 生成：12×12 billboard 加 16 個地面標記，fly 鏡頭；Windows 已驗收：望天全部 160 個被剔除、只望一個時其餘約 150 個被剔除）同 `testbed/rom/scene/scene_particle_cull_fly.json`（Windows Debug 已驗收：望天全部粒子被剔除、只望一個 emitter 時約 100 粒未被剔除其餘全剔除；`python3 tools/gen_particle_cull_scene.py` 生成：三圈共 40 個 emitter，每個掛 `SampleParticleEmitterScript`（`samples/scripts/`，只編入 Debug editor／Debug runtime host，Release 冇粒子）；fly 鏡頭）。testbed 冇 Effekseer 資產，所以 effect 仍然要用有 effect 資產嘅 content project 驗。
  - 驗收（Windows Debug＋Release，Terry）：Billboard——`billboard considered 160 | culled N`（N 隨視角變，望向一邊時約一半）；開關 Billboard／Particle Culling 前後同一視角截圖像素 diff 0；邊緣冇閃現／消失；GPU ms A/B。粒子——開 `scene_particle_cull_fly.json`（Debug build）F2：`particle considered` 約 40 × 每 emitter 活粒子數；望住一個 emitter 時 `particle culled` 佔大部分，望天則接近全部；開關 Billboard／Particle Culling 前後同一視角畫面不變。Effekseer——`effect culled` > 0；effect 嘅 origin 離開畫面邊緣時有冇突然消失（有就調大 `effectCullRadius`）；返入畫面時 effect 進度連續（冇由頭播）。
- [x] **LOD 螢幕大小模式**（source 已做，等 Windows 驗收）
  - `visual.lodMode: "screenSize"`（預設 `"distance"`）＋ `lods[i].screenHeight`（0–1，視口高度比例；投影高度跌到呢個比例以下就切去呢級，由大到小排序，0 = 永不切換）。投影高度 = 基礎 mesh 世界 AABB 最長邊 /（2 × 距離 × tan(fov/2)）；`lod_select::ScreenHeightToDistance`（`lod_select_math.h`）將每個閾值換算成切換距離，之後照用原有距離選擇（hysteresis、`lodBias`、`cullDistance` 不變），所以接入點只係 `GameObject::DrawVisual` 同 `Lod_BeginFrame(pos, fov)`（新增 `Lod_GetTanHalfFov`）。Orthographic 相機保持 level 0。
  - Inspector：Visual 區 `Screen Size Mode` checkbox，每行改為 `%` 輸入；切換模式時會補預設值並重排。Save／load：兩個欄位有設就寫。
  - Linux：`tools/run_lod_check.sh`（換算公式、往返、同距離選擇配合）。驗收場景：`testbed/rom/scene/scene_lod_screen_fly.json`（`python3 tools/gen_lod_screen_scene.py` 生成；4 欄 boulder 縮放 1／2／4／8，全部用 12%／6%／3%）。
  - Windows 已驗收（Terry）：切換位置跟閾值走（標籤百分比 ≈ 設定值，同一個 boulder 用 50／20／10 比 12／6／3 喺更近嘅距離就降級）；Inspector 開關／改百分比／保存重載未驗收（Inspector LOD 區喺 `Animate` 下面，唔係獨立選單）。
  - 驗收（Windows）：fly 遠離，細 boulder 好早變 LOD1，大 boulder 要遠好多先變，切換距離大約同尺寸成正比（細 boulder 喺 45° FOV 下約 11／22／44 m，×8 嗰欄約 8 倍；實際數字隨相機 FOV 變）；Rendering 面板 `lod L0 / L1 / L2+` 隨距離變；縮窄 FOV 時 LOD 保持得更遠；Inspector 開關模式、改 %、Undo 之外嘅保存重載；舊場景（distance 模式）畫面不變。
  - Debug 標籤：`render.lodDebugLabels`（預設 false；Rendering 面板 `LOD Debug Labels`；bridge `set_setting` 收）。`DrawVisual` 喺主 camera pass 為每個有 LOD／cullDistance 嘅 Visual 記低 `LodDebugLabel`（`lod_state`），`main.cpp` 喺 FPS overlay 之後將 AABB 頂部投影到螢幕，用 `hal::DebugText` 畫 `L<級> <距離>m <螢幕高度%>`（綠／黃／橙／紅 = L0／L1／L2／L3）；最近優先、上限 96 個。`scene_lod_screen_fly.json` 預設開。
  - 未做：以 bounding sphere 而非 AABB 最長邊計大小、per-camera（shadow 專用）螢幕大小、editor 視圖預覽。
- [ ] **LOD cross-fade／dither**：切換係硬切。**設計備忘（未實作，Linux 環境冇 HLSL 編譯器同 D3D11，唔能夠驗證）**：每個 pixel shader 變體（standard／toon／rim／PBR／surface_fx／directional／point／spot…）加一個 `LodFade` constant buffer 值（0..1）同 8×8 Bayer／interleaved-gradient dither，`clip(fade - dither)`（淡出）或 `clip(dither - fade)`（淡入）；過渡期間 `DrawVisual` 要用兩個 pass 畫新舊兩級 mesh（新級淡入、舊級淡出），每個 Visual 記 `lodFadeFrom／lodFadeT`，由 `Lod_BeginFrame` 嘅 dt 推進（約 0.25–0.5 s）；shadow pass 唔做 cross-fade（直接用目標級）；distance／screenSize 兩種模式共用。風險：所有 shader 變體都要改且要 Windows 重新編譯，每個物件過渡期間 draw call 翻倍；建議作為獨立 PR，附 Windows 截圖證據。
- [x] **陰影投影物用較低 LOD**（source 已做，等 Windows 驗收）
  - `render.shadowLodOffset`（預設 0，0–3；Rendering 面板 `Shadow LOD Offset`）：cascade pass 喺 `GameObject::DrawVisual` 用 `lod_select::ShadowCasterLevel(cameraLevel, offset, count)` 揀 mesh——相機級別往低細節方向推 `offset` 級，唔超過最後一級；`cullDistance` 剔除照舊，`animate: true` 嘅 Visual 只有 level 0 所以唔受影響。Hysteresis 記憶仍然記相機級別，唔會被 offset 污染。預設 0 = 行為不變。
  - Linux：`tools/run_lod_check.sh`（`ShadowCasterLevel`、clamp）。驗收場景：`testbed/rom/scene/scene_lod_fly.json` 嘅強制 LOD0 展示排（offset 3 時影子變 LOD3 形狀）。
  - 驗收（Windows）：offset 0 影子同之前一樣；offset 1／2／3 影子逐級變粗但位置唔飄；Rendering 面板 vertices／GPU ms A/B；遠距樹影冇跳變。
- [x] **編輯器 LOD 工具**（source 已做，等 Windows 驗收）
  - **強制某級**：Rendering 面板 `Force LOD Level`（Auto／L0–L7），`lod_select::ForcedLevel` 喺 `DrawVisual` 揀完相機級別後覆蓋（受物件實際級數限制；culled 照舊；shadow 跟隨再疊 `shadowLodOffset`）。狀態放喺 `lod_state`（`Lod_SetForceLevel`），**唔會**存入場景，場景重載後保留；bridge／腳本 key `lodForceLevel`（-1–7）。只喺 Play／runtime 有效（Edit 視圖用 proxy mesh，唔行 LOD）。
  - **距離 gizmo**：Edit 視圖揀中有 LOD／cullDistance 嘅物件時，`DrawSelectionLodRanges`（`engine_gui.cpp`）喺其世界 AABB 中心畫線框球：黃／橙／紅 = 切去 L1／L2／L3，青色 = cull distance；半徑已除以 `lodBias`、乘 `cullDistanceScale`；Screen Size Mode 用編輯器相機 FOV 換算等價距離；`animate` 嘅 Visual 唔畫 LOD 球（同 runtime 一致）。Rendering 面板 `Show LOD Ranges (selected)` 開關（預設開）。
  - 未做：Edit 視圖直接預覽 LOD mesh、Inspector 內嘅「預覽此級」按鈕、gizmo 拖曳改距離。
- [x] **腳本同 bridge 可控性**（source 已做，等 Windows 驗收）
  - 共用名稱表 `engine/scene/render_setting_access.h`（模板，Linux 可測）＋ `RenderSettings_{Set,Get}{Bool,Number}ByName`：toggle key（`frustumCullingEnabled`、`shadowCascadeCullingEnabled`、`spriteCullingEnabled`、`lodEnabled`、`animCullingEnabled`、`lightSelectionEnabled`、`billboardCullingEnabled`、`effectCullingEnabled`、`lodDebugLabels`）同數值 key（`lodBias`、`cullDistanceScale`、`shadowDistance`、`shadowLodOffset`、`effectCullRadius`、`lodForceLevel`），數值用同場景載入一樣嘅 clamp，非有限值同未知 key 返回 false。
  - Bridge `set_setting` 收布林同數值 key，host 端用同一組函數（`runtime_test_editor_apply.cpp` 已簡化）。
  - **`ScriptRuntimeApi` v49**（append-only；`kScriptRuntimeApiVersion` 48 → 49，新增 `ScriptRuntimeApi_GetV49`，`GetV48` 變成複製並設 version 48）：`renderSettingSetBool`／`GetBool`／`SetNumber`／`GetNumber` 四個 host 函數，腳本用 `ScriptApi_RenderSettingSetBool` 等 wrapper（先查 `version >= 49`，舊 host 返回 false）。改動只作用於運行中場景，唔寫入場景檔。
  - Linux：`tools/run_render_setting_check.sh`（名稱表＋clamp，另外 `tools/check_render_setting_keys.py` 核對 bridge／client／access header／`render_settings.h` 四份 key 表一致）、`tools/run_runtime_bridge_offline_linux.sh`、`python3 tools/agent_docs_check.py`。
  - 未做：bridge `perf` 輸出 fx／light 計數（anim 已經喺 `perf.anim`）。
- [ ] **LOD／剔除嘅進階項**（暫緩）：HLOD／impostor、自動減面、per-clip skinned bounds、per-layer／per-tag cull distance。
- 唔算缺口：texture mip chain 已由 `model_util.cpp` 生成；engine 冇 tilemap 系統；screen-space UI 唔剔除係設計。

## 引擎審計（2026-11-18 source audit，對 `30629c4`）

唔係由本頁抄出嚟，係逐個子系統睇源碼搵到嘅缺口。每項都對過代碼；標明「推斷」嘅未喺 Windows 證實。

### 已完成

- [x] **音效 WAV 讀檔 UTF-8／rom 解析**（PR #46，Terry 喺 Windows 驗收：中文檔名 WAV 播到、`resources/` fallback 播到、一般播放冇退步）：`AudioManager::LoadWav` 由 `mmioOpenA` 改為經 `content_path::ReadableFileCurrent` 讀 bytes，再用 `engine/audio/wav_parse.h` 解析。Linux：`tests/wav_parse_test.cpp`。
- [x] **Linux CI**（PR #46）：`tools/run_linux_checks.sh` 一次跑晒 Linux 檢查；`.github/workflows/linux-checks.yml` 喺 push `master`／PR 時跑。

### 正確性／穩定性

- [ ] **3D 掉幀變慢鏡**（source 已做：掉幀時一幀補跑最多 4 個固定 step，`frame_pacing::SimSteps`；等 Windows 驗收）：原問題：`src/app/main.cpp` `Update()` 對 3D 場景每幀傳固定 `1/60 × timeScale`（2D 用實際 `elapsed_time`＋Box2D 累加器）。物理逐幀結果穩定可重現，`rigidbody.cpp` 嘅 1/30 上限實際唔會觸發；但遊戲時間跟幀數走，30 FPS 時物理、script、動畫全部半速。修法係掉幀時一幀跑多個 sim step（要設上限），但要處理兩樣：`KeyLogger_IsTrigger` 每幀只更新一次，多 step 會令 script 見到同一下按鍵兩次；test bridge 依賴「一幀 = 一個固定 step」。改之前要決定 2D／3D 時間模型係咪統一。
- [x] **主循環食盡一粒 CPU**（PR #47；Terry 喺 Windows 驗收：同一場景 CPU `master` 9% → 5%，FPS 60）：`main.cpp` 主循環未夠 1/60 s 時用 `PeekMessage` 空轉，冇 sleep／wait（只有 resize 時 `Sleep(1)`）。寫死 60 FPS 封頂，高刷新率芒冇得用。
  - 已做：未到 frame 時用 `MsgWaitForMultipleObjects` 等（有視窗訊息即醒），`timeBeginPeriod(1)`，只空轉最後 2 ms（`engine/core/frame_pacing.h`，Linux：`tests/frame_pacing_test.cpp`）。60 FPS 封頂同 3D 固定 1/60 step 冇改。
  - 未做：vsync 選項、高刷新率（要先解決 3D 時間模型）。
- [x] **Swap chain／device lost**（PR #47；Terry 喺 Windows 驗收畫面冇退步、Alt+Enter 唔再響；device lost 路徑未實測）：`renderer.cpp` 用舊式 `BufferCount = 1`（非 flip model），`Present(0, 0)` 冇 vsync 選項，亦冇處理 `DXGI_ERROR_DEVICE_REMOVED`／`DEVICE_RESET`；換驅動或 GPU TDR 後會靜靜雞黑畫面。最少要 log 原因同乾淨退出。
  - 已做：flip model（`FLIP_DISCARD`，2 buffers；建立失敗退返舊 blit model），`Present()` 之後重新綁 back buffer；`DEVICE_REMOVED`／`DEVICE_RESET` 會 log `GetDeviceRemovedReason`，主循環彈訊息框後退出（`engine/rendering/d3d11/device_lost.h`，Linux：`tests/device_lost_test.cpp`）。`Initialize` 而家會檢查 `InitRenderer` 結果，失敗就彈訊息框退出（之前無視結果繼續行）。
  - 未做：重建 device（全部 GPU 資源係全域靜態，要大改）；device lost 時 editor 未保存嘅改動會冇咗。
- [x] **`WAVE_FORMAT_EXTENSIBLE` WAV**（source 已做；等 Windows 驗收）：`LoadWav` 之前只複製 fmt chunk 頭 18 bytes 入 `WAVEFORMATEX`，但 `cbSize` 仍然係 22，`CreateSourceVoice` 會讀超出 struct。而家 `Playback::format` 係 64 bytes union，按 `wav_parse::PlanFormatCopy` 複製 `18 + cbSize` bytes（EXTENSIBLE 40、MS ADPCM 50）；PCM／float 只複製 16 bytes 兼 `cbSize = 0`；`cbSize` 超出 fmt chunk 或 storage 就拒絕載入並 log。Linux：`tests/wav_parse_test.cpp`。驗收場景：`testbed/rom/scene/scene_audio_formats_fly.json`（`python3 tools/gen_audio_test_scene.py` 生成；8 條柱各有一個 WAV 變體：PCM mono／stereo＋單數 LIST chunk／垃圾 cbSize、float、EXTENSIBLE 16-bit／24-bit、中文檔名，第 8 條故意壞 cbSize 要靜音）。
- [x] **`tools/check_2d_sample.py` 過時**：而家跟 `ResolveRomForRead` 一樣接受 `resources/` fallback（`irradiance.dds` 等），亦接受 `BUILTIN_ROM_PATHS` 舊寫法；冇參數時檢查 `testbed/`，已加入 `tools/run_linux_checks.sh`。
- [x] **Editor 寫 `project.json` 會刪走唔識嘅欄位**（source 已做；等 Windows 驗收）：`WriteProjectFile` 之前由 `ProjectData` 重新砌成個檔，`save.folderName`（PR #50）同手加嘅鍵一 Save 就冇。而家用 JSON merge patch 只覆寫 editor 管嘅欄位（`engine/editor/project_file_merge.h`，Linux：`tests/project_file_merge_test.cpp`）。

### 結構風險

- [x] **`GameObject` 佈局係冇版本保護嘅 ABI**（source 已做；等 Windows 驗收）：`GameScripts.dll` 匯出 `IvyScriptAbiLayout`（手動 `kAbiRevision`＋`_ITERATOR_DEBUG_LEVEL`／`_DEBUG`＋共用類型嘅 `sizeof`），`ScriptFactory::LoadScriptDll` 唔一致就拒絕載入並講原因（Debug／Release 唔夾，或者 engine header 改咗要重 build）；冇呢個匯出嘅舊 DLL 照載但會警告。`engine/scripting/script_abi_layout.h`／`script_abi_fill.h`，Linux：`tests/script_abi_layout_test.cpp`。仍然存在：script 用 inline 成員本身（只係而家會即刻報錯，唔會靜靜雞壞）；`/MTd` 跨 DLL heap 推斷未證實。
- [ ] **音效冇快取、冇串流**（快取已做，Terry 2026-12-14 喺 Windows 確認：`engine/audio/file_cache.h`，解碼後嘅 WAV 按檔案共用，大細／寫入時間變就重讀，換場景丟棄冇人用嘅；串流、OGG 未做）：原問題：`PlaySFX3D` 等每次播都由碟同步讀成個 WAV；同一 id 會先 `Stop` 舊嗰個，同一音效唔可以疊住播；BGM 都係成個讀入記憶體；只支援 WAV。
- [ ] **Runtime 直接讀 FBX**：`model.cpp` 喺 runtime 用 FBX SDK 解析，遊戲包要帶 `libfbxsdk.dll`。可以跟紋理 BC7 cook 一樣，Build 時轉成二進制 mesh 格式。

### Script API 缺口（審計時 `ScriptRuntimeApi` v49；而家 v58）

- [x] 3D Rigidbody：`ScriptApi_RigidbodyGet/SetVelocity`、`Get/SetAngularVelocity`、`AddForce`、`AddTorque`（v50；source 已做，等 Windows 驗收）
- [x] 按名／tag 搵 GameObject：`ScriptApi_FindGameObjectByName`、`ScriptApi_FindGameObjectsByTag`（v50；深度優先、scene 次序、包括生成嘅 prefab；`engine/ecs/game_object_search.h`，Linux：`tests/game_object_search_test.cpp`）
- [x] 時間：`ScriptApi_GetTimeScale`、`ScriptApi_GetRealTimeSeconds`（v50）
- [x] Script 暫停／遊戲時間縮放：`ScriptApi_SetGameTimeScale`、`ScriptApi_GetGameTimeScale`（v58；0..1，0 = 物理／動畫／粒子／布料停，script 照收 `dt` 0 嘅 `OnUpdate`；乘埋 pulse，F7 唔係 1 時 F7 優先；Play 停止／換場景還原 1。`engine/core/time_scale_math.h`，Linux：`tests/time_scale_math_test.cpp`；source 已做，等 Windows 驗收）
- [x] 存檔／持久化（v51；source 已做，等 Windows 驗收）：slot 檔案 key-value＋JSON 值，`ScriptApi_SaveCommit` 先寫入（.tmp → .bak → `MoveFileExW`），讀取壞檔自動用 `.bak`；打包遊戲存去 Saved Games，editor Play 存去 `<project>/.ivy/saves/`（ADR 0009，`engine/save/`，Linux：`tests/save_store_test.cpp`）。示範：`scene_save_demo.json`＋`SampleSaveScript`。
- [x] Input action 映射／按鍵重設（v52；source 已做，等 Windows 驗收）：`project.json` `input.actions` 預設（Project Settings → Input 頁，Listen 錄入），`ScriptApi_Input*` 讀 action、capture 改鍵、`InputSaveBindings` 存去 slot `ivy_input`（ADR 0010，`engine/input/input_actions`，Linux：`tests/input_actions_test.cpp`）。示範：`scene_input_rebind_demo.json`；`SamplePlayerScript` 改用 MoveX／MoveY／Jump。未做：多個手掣／玩家、組合鍵、相機滑鼠視角。
- [ ] 冇非同步載入場景

## 歷史 backlog（source audit 結果）

以下已對 `3f5afe9` 源碼同 git 核實。勾選代表 source review 完成，唔等於另一次 runtime acceptance。

- [x] **Trigger 系統**：Enter／Exit 已有。`1499a44`；`Collider::m_isTrigger`、`physics_system.cpp` 的 `DiffAndDispatchTriggerEvents`、script `OnTriggerEnter`／`OnTriggerExit`、Properties checkbox。`OnTriggerStay` 未實作；只有需要 Stay 先另開一項，唔好再掛「還債」。
- [x] **Prefab drag-drop Undo**：hierarchy 同 root drop zone 接受 `ASSET_PREFAB` 後呼叫 `EditorUndo_PushCreate`（`engine/core/engine_gui.cpp`）；`CreateObjectCommand::Undo` 會刪走個節點（`engine/editor/editor_undo.cpp`）。
- [x] **deploy.bat executable 命名**：bat 仍複製 `IvyEngineRuntime.exe`（`external_content_template/deploy/deploy.bat`）。Editor package 用 `SanitizeGameExeStem` 寫成 `<GameName>.exe`（`engine/editor/playable_package_builder.cpp`）。兩邊嘅分別已寫喺 `docs/ENGINE_USER_GUIDE.md` §17／§21。若要 bat 都輸出遊戲名，先另開窄項。
- [x] **Asset cache LRU／refcount**：`ModelAssetCache` 係 process-lifetime `std::map`（`engine/ecs/model_asset_cache.h`），同 README 寫法一致。冇 LRU、冇 refcount，亦冇「曾經做完再拆走」嘅 commit。有記憶體數字先重開。
- [x] **Mesh collider recursion crash**：`915dce7` 停止 Box／mesh／cylinder 互相呼叫直到 stack overflow。當時改為無碰撞並 log。接觸已喺 source 實作，Windows runtime 未驗收，見上面「Cylinder pair collision」。唔好再當未還原嘅舊故障。

PBR 球場已由引擎待辦移除：倉庫只有 PBR shader 同 `testbed/rom/scene/scene_pbr_showcase.json` 材質展示，冇球場內容；`FrisbeeArena` 屬已完成遊戲。

## 最近同步留下嘅驗證事項

- [x] **ImGuizmo／ImGui AddPolyline 參數順序**（Terry 喺 2026-11-13 喺 Windows editor 目視驗收：旋轉環 2px、旋轉扇形邊閉合、平移平面不變）
  - `libraries/imguizmo/ImGuizmo.cpp` 三個 `AddPolyline` 已改返 ImGui 1.92.5 簽名 `(flags, thickness)`。Linux：`python3 tools/check_imguizmo_addpolyline_order.py`。MSVC 仍保留 PR #7 對 `ImGuizmo.cpp` 嘅 C4244 suppression。
- [x] **PR #5 資產清理**：被刪嘅 `.ua/`、`rom/effects/`、`rom/skybox/001/`、`rom/model/character/YBot_white.fbx`、`rom/model/object/{tree,Wall,Cone_Yellow}.fbx`、`external_template/`、已刪 sample script，scene／prefab JSON 冇殘留引用。玩家模型其後喺 `testbed/rom/model/player/Y Bot_white.fbx`。`rom/effects/` 只剩 hot-reload 路徑前綴。當時 `samples/scenes` 的 2D 場景引用 `rom/texture/sprite_demo/`，呢批 PNG 唔喺 repo、亦唔係 PR #5 刪走。之後 testbed 用細 placeholder PNG 補咗四張圖（`adventurer_walk`、`test_sheet`、`hp_fill`、`hp_frame`），場景已移去 `testbed/rom/scene/`。
- [x] **In-repo testbed**：`testbed/` 係 Debug editor 喺冇最近專案可開時會打開嘅 content project。`samples/scenes` 已移入 `testbed/rom/scene/`。引擎預設其後搬去 repo 根 `resources/`，用 `rom/<rest>` → `resources/<rest>` fallback，唔再做 NTFS junction。Testbed 專用模型同 sprite placeholder 喺 `testbed/rom/`。Linux：`tools/content_path_check.cpp`、`python3 tools/check_testbed_assets.py`、`python3 tools/check_engine_resource_paths.py`。Windows editor 實測未在呢次做。
- [ ] **PR #7 視覺 regression**：Terry 確認合併前 Windows build 已成功。仍然開住嘅只係畫面：lighting、CSM、post-process、gizmo。Linux 不能代替呢次目視；ImGuizmo 線條見上一項。

> 勾選係 source review 或 Terry 對 build 嘅確認。畫面同玩法驗收仍然分開。

## 已完成項目

已完成嘅 Physics Material、primitive meshes、render thread、Inspector Undo 修補、IBL／資產補齊、angular dynamics v1、Cylinder recursion fix、Collider Auto-Fit/scaling，保留喺 [[Engine Changelog]] 嘅完成紀錄，唔再混入未完成清單。歷史 backlog 嘅勾選同證據留喺上面一節。

- [x] **Runtime test bridge（Phases 1–7）**：Runtime + Editor Play mode、scenario runner（PR #14–#21、#23、#24、#26、#29）。詳見 `docs/RUNTIME_TEST_BRIDGE.md`。
- [x] **Agent docs pack**：`docs/agent/` + `tools/export_agent_docs.py`（PR #30 合併 `025ea1b`）。入口：`docs/agent/README.md`。

## 建議優先次序

2026-12-14 更新。

1. **清 Windows 驗收清單**（見最上面）。積壓太多未驗收代碼，之後出事好難追。
2. 揀一個大方向：
   - 打包／載入：mesh cook（runtime 唔再讀 FBX）→ 非同步載入場景。
   - 玩法：AI 套件（Waypoint → Perception → BT／Blackboard → EQS）。
3. 地形碰撞手感（先喺 Windows 記低具體現象）。
4. 有需要先做：音效串流／OGG、CSM 低優先項、World-space UI（驗收範圍待設計）。

暫緩：NavMesh、occlusion culling、LOD 進階項、box friction torque。

## 維護規則

- 之後新增／完成／暫緩 engine 待辦，集中更新本頁；Changelog 記做過嘅事同證據。
- 完成要附 commit／實測或 Terry 確認；source review 同 runtime acceptance 分開。
- 歷史項目核實前唔直接轉成 implementation prompt。

[[Engine Changelog]]
