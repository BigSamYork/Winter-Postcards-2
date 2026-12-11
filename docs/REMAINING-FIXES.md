# Winter Postcards 2 — Master Revision & Remaining Fixes Plan

**Sources Reviewed:**
1. `WP_Revisions.docx` (22 revision items, 4 embedded screenshots)
2. `WinterPostcard_Changes2.docx` (9 revision items, 8 embedded screenshots)
3. Previous build notes & commit `a33ed09` (*"WP_Revisions: Lighthouse horizon, Workshop toy assembly, Banff stores/doors/crowd, Snowman fire, Trempealeau masonry, walking Donkey"*)

**Repository Baseline:** `BigSamYork/Winter-Postcards-2` (`HEAD` at `17aea61`, Windows DX11 + macOS Metal + Linux OpenGL 4.5).

> **Engineering Conventions to Preserve During Implementation**
> - Keep `src/motion/upstream/` untouched where possible; layer 3D overrides, timing re-mapping, and motion enrichments in `src/motion/choreo.cpp` (or dedicated headers under `src/motion/`).
> - Any shader changes in `shaders/scene.hlsl` / `shaders/post.hlsl` or new GIMP textures in `tools/gimp/make_textures.py` must stay compatible with Windows DX11 (`fxc /WX`), macOS Metal (`tools/macos/build_shaders.py` via SPIRV-Cross), and Linux OpenGL 4.5 (`src/linux/renderer_gl.cpp`).
> - Validate every visual fix in both **Storybook** and **Miniature** styles with contact sheets (`wp-tool.exe`).

---

## 1. Status Summary — Already Completed vs. Open / Follow-up

### 1.1 Completed in Previous Build (`a33ed09`)

| ID | Source | Summary | Status | Follow-up Needed? |
|---|---|---|---|---|
| **DONE-1** | `WP_Revisions` #1 | **Split Rock Lighthouse perspective & lake horizon (Plate 14):** Horizon raised from `190` to `472`; Lake Superior water starts at `472.6`. | Completed | **Yes -> Item 2.2** (masking hole right under lantern glass lets aurora bleed through support). |
| **DONE-2** | `WP_Revisions` #2 | **Santa's Workshop toy assembly (Plate 33):** Added 10 discrete parts (`Cast 44–53`) and IK part pickup/assembly/hammering/painting. | Partially Completed | **Yes -> Item 6.1** (package elf walks through right table; add finished-toy pickup elf; assemble train wheels first). |
| **DONE-3** | `WP_Revisions` #3 | **Banff shopping scene (Plates 11 & 25):** GIMP Rundle stone, `banff_layout.hpp`, 4 Banff chalet/heritage archetypes, recessed vestibules, hinged doors (`Cast 54`), 10 shoppers on Plate 11 + 4 on Plate 25. | Completed | None reported. |
| **DONE-4** | `WP_Revisions` #4 | **Snowman scene campfire moved into background (Plate 4, `Story::Snowman`):** Moved from `(555, 546)` under `photoTree(518, 545)` to `(578, 482, 0.28)`. | Completed (Plate 4 only) | **Yes -> Item 2.1** (Plate 2 night cabin clearing still has campfire at `(716, 581)` directly under `photoTree(731, 556)`). |
| **DONE-5** | `WP_Revisions` #5 | **Trempealeau historic buildings (Plate 21):** GIMP dressed cut-limestone ashlar, aged kiln brick, angled pediments, 24-segment copper turret, recessed sash windows, 3D clapboard + shutters. | Completed | None reported. |
| **DONE-6** | `WP_Revisions` #6 | **Nativity walking donkey (Plate 4, `Story::Nativity`):** Replaced static pose with 4-beat lateral-sequence equine walk, zero-slip IK hooves, grazing & manger-gazing pauses. | Completed | None reported. |

---

### 1.2 Open Items Overview (23 Actionable Items Across 7 Workstreams)

| # | Workstream / Item | Source(s) | Plate(s) / Scope | Study Required? | Priority |
|---|---|---|---|---|---|
| **2.1** | Campfire under foreground tree on Plate 2 (+ global campfire audit) | `Changes2` #1 (`image1.png`) | Plate 2 (+ Plates 16, 22, 26, 29, 31 audit) | No | High |
| **2.2** | Split Rock Lighthouse lantern-base masking leak | `Changes2` #5 (`image5.png`) | Plate 14 (`lighthouse_wp1_m.jpg`) | No | High |
| **2.3** | Horizontal line artifacts at tops of photo-trees | `WP_Revisions` #18 | Global (`M_PHOTOTREE` / `treeTex`) | No | High |
| **2.4** | Yellowstone Falls: restore flowing water & remove fake Christmas tree | `Changes2` #4 (`image4.png`) | Plate 1 | No | High |
| **2.5** | Yellowstone Falls slideshow frequency study & deck rebalancing | `WP_Revisions` #25 | Show deck (`show.cpp`) | **Yes** | High |
| **3.1** | Aurora Borealis (Northern Lights) study & shader overhaul | `WP_Revisions` #13, `Changes2` #8 | All aurora night scenes | **Yes** | High |
| **3.2** | Meteor / shooting star tuning (slower, longer trail, less frequent) | `WP_Revisions` #15 | All night scenes | No | Medium |
| **3.3** | Zion canyon "Christmas tree by the river" — photorealistic flowing water | `WP_Revisions` #8 | Plates 6, 7, 8, 9, 15 | No | High |
| **3.4** | Glacier Elves lake water — reuse Polar Bear ocean-wave system | `WP_Revisions` #16d, `Changes2` #7 (`image7.png`) | Plate 22 (Lake McDonald) | No | High |
| **4.1** | Glacier Elves tree: fix floating right-side ornaments/lights | `WP_Revisions` #14 (`image2.png`) | Plate 22 (`Story::Elves`) | No | High |
| **4.2** | Glacier Elves tree: add candy canes & ribbons, fill bare spots, fix elf-leg/light depth interference | `WP_Revisions` #16a, #16b (`image2.png`) | Plate 22 (`Story::Elves`) | No | High |
| **4.3** | Glacier Elves: break synchronized motion, add playful independent motion & hanging decorative coats | `WP_Revisions` #10 | Plate 22 (`Story::Elves`) & elf meshes | No | High |
| **4.4** | Yeti: friendly mouth & nose + blinking eyes | `WP_Revisions` #20 | All Yeti scenes (Plates 4, 22, 29, guests) | No | High |
| **4.5** | Yeti: seated tree stars light up and slowly glow/fade | `WP_Revisions` #9 | Plates 4, 22, 29 (`Story::Yeti` / `Elves`) | No | Medium |
| **4.6** | Yeti: arm-motion study & fix arm clipping through tree when hanging star | `WP_Revisions` #16c | Plates 4, 22, 29 (`forest_stars.inl` / `topper`) | **Yes** | High |
| **5.1** | Human clothing & silhouette: naturally draping sweaters & realistic rear pelvis/butt ("full diaper" fix) | `WP_Revisions` #7, `Changes2` #3 (`image3.png`) | All human characters (`characters.cpp`) | No | High |
| **5.2** | Horse photorealism study (head, neck, fuller mane) & walk motion study (+ carry forward to caribou/reindeer) | `WP_Revisions` #17 (`image3.png`) | Plate 26 (`Story::Cutter`), Plate 4 (`Story::Deer`), guests | **Yes (2 studies)** | High |
| **5.3** | Reindeer expressive head tilts, grazing & playful movements | `WP_Revisions` #24 | Plate 4 (`Story::Deer`) & `Guest::Deer` | No | Medium |
| **6.1** | Santa's Workshop follow-ups: fix elf walking through right table, add toy-pickup elf, assemble train wheels first | `Changes2` #9 (`image8.png`) | Plate 33 (`Story::Workshop`) | No | High |
| **6.2** | Snowman building: Magic Hat placed LAST (triggers life/smile/motion) & place (don't throw) decorations | `WP_Revisions` #26 | Plate 31 (`Story::Village`), Plate 4 (`Story::Snowman`) | No | High |
| **6.3** | Snowball fighters too small on Plate 26 (`Story::Cutter` cameo) | `Changes2` #2 (`image2.png`) | Plate 26 (`Story::Cutter`) | No | Medium |
| **7.1** | Grand Canyon scene: photorealistic fence, Christmas tree (sparkling/blinking lights), presents & snow | `WP_Revisions` #11, `Changes2` #6 (`image6.png`) | Plate 16 | No | High |
| **7.2** | Evergreen Express: visible WP1-style cab engineer & realistic log station windows (no logs across glass) | `WP_Revisions` #19 (`image4.png`) | Plate 24 (`Story::Express`) & all log `building()`s | No | High |
| **7.3** | Downhill Skiing: fluttering/flowing scarves & wind-flapping ski flags | `WP_Revisions` #12, #23 | Plate 32 (`Story::SkiHill`) | No | Medium |
| **7.4** | Sledding Hill: add real downhill slope matching skiing hill | `WP_Revisions` #21 | Plate 26 (`Story::Sled`) | No | High |
| **7.5** | Santa's Sleigh: photorealistic texture maps & surface detail | `WP_Revisions` #22 | Plate 5 (`Story::Sleigh`) & wipe transitions | No | Medium |

---

## 2. Workstream A — Critical Visual Bugs, Masking & Yellowstone

### Item 2.1 — Campfire Under Foreground Tree on Plate 2 (+ Global Campfire Audit)
- **Source:** `WinterPostcard_Changes2.docx` #1 (`image1.png`): *"The Fire is under the tree here."*
- **Root Cause (Verified):**
  - `src/show/show.cpp:55` places Plate 2's visiting campfire at `v.fire = {716, 581, .23f}`.
  - `src/world/sets.cpp:825` places a foreground `photoTree` at `(731, 556, 1.28f, ...)` in `case 29: case 2:` (`night = plate == 2`).
  - Pixel `(716, 581)` sits only 15 px left and 25 px forward of the tree base, putting the burning fire ring right underneath the tree's lower snow-laden branches (as seen in `image1.png`).
- **Required Fix:**
  1. Relocate Plate 2's campfire in `src/show/show.cpp` and `src/motion/choreo.cpp` into the wide-open snowy clearing to the left/midground (clear of `photoTree(731, 556)`, the cabin, the 4 cabin trees, and the snag at `(449, 589)` — e.g. around `px ≈ 460–540, py ≈ 475–510`, verified against camera projection and guest walk lanes).
  2. Audit **every** other visiting/permanent campfire coordinate in `src/show/show.cpp` (`plates 2, 4, 16, 22, 26, 29, 31`) and `src/world/sets.cpp` (`plates 6, 8, 9, 15`) against nearby `photoTree`, `tree()`, and `litSpruce()` footprints so no fire can overlap a tree on any seed.
- **Verification:** Render Plate 2 (`Story::Quiet` with fire-triggering seed) in Storybook & Miniature and confirm clear snow separation between campfire and all trees.

---

### Item 2.2 — Split Rock Lighthouse Lantern-Base Masking Leak
- **Source:** `WinterPostcard_Changes2.docx` #5 (`image5.png`): *"The masking at the base of the lighthouse light isn’t right. There is too much removed from just below the light. You can see the northern lights through the light support."*
- **Root Cause (Verified):**
  - Plate 14 uses photographic cutout backdrop #14: `textures/backdrops/lighthouse_wp1_c.jpg` and `textures/backdrops/lighthouse_wp1_m.jpg` (`1280x600`, embedded via `src/player.rc:102-103`).
  - In `image5.png`, the sky-keying mask punched out the bright snow/white metal parapet and lantern-room gallery directly beneath the glowing Fresnel lantern glass, causing the teal procedural aurora sky to shine straight through the solid structure supporting the light.
- **Required Fix:**
  1. Inspect `textures/backdrops/lighthouse_wp1_c.jpg` and `lighthouse_wp1_m.jpg` pixel-by-pixel around the lantern room, catwalk gallery, and support pedestal.
  2. Restore solid `255` alpha coverage in `lighthouse_wp1_m.jpg` across the entire lantern pedestal, metal gallery base, snow ledge, and structural struts (keeping clean anti-aliased edges only along the true exterior skyline contour of the lantern dome/railing).
  3. Add the generation/mask-repair recipe into `tools/make_backdrops.py` (or a dedicated reproducible repair step) so it cannot regress, and rebuild `WinterPostcards.exe` so RCDATA `614` embeds the updated mask.
- **Verification:** Render Plate 14 with bright aurora enabled (`Story::Quiet` and `Story::Owl`) and crop-zoom the lantern room to confirm zero aurora/sky bleed-through below the light.

---

### Item 2.3 — Horizontal Line Artifacts at the Tops of Photo-Trees
- **Source:** `WP_Revisions.docx` #18: *"There are some weird horizontal lines at the tops of these trees. I’m guessing this was a masking error. Please remove these horizontal lines that don’t belong."*
- **Root Cause (Verified — Dual Cause):**
  1. **Texture UV wrap bug (`shaders/scene.hlsl:50`):**
     ```hlsl
     float4 photoTreeAt(float3 op) { return treeTex.Sample(wrapAniso, float3(saturate(op.x + .5), 1 - saturate(op.y), round(op.z))); }
     ```
     `treeTex` is sampled with **`wrapAniso` (WRAP address mode)**! Near the top edge of every tree quad (`op.y -> 1.0`, so `v = 1 - op.y -> 0.0`), linear/anisotropic/mip filtering wraps across `v = 0` to `v = 1` (the bottom row of the tree card, which is 100% opaque wide tree base/foliage). Because `PS_Mesh` and `PS_Shadow` alpha-test `clip(ph.a - 0.5)`, that wrapped alpha produces sharp horizontal bar/line artifacts floating right above the treetops!
  2. **Non-zero top-row mask pixels & mip alpha boost (`textures/trees/pine_yosemite_l_m.jpg`, `tools/make_trees.py`, `src/render/backdrop.cpp`):**
     - `pine_yosemite_l_m.jpg` has 15 opaque pixels (`alpha = 250–251`) right at `row 0` (`y = 0`).
     - `src/render/backdrop.cpp:179` boosts mipmap alpha by `1.12f` without zeroing a clean 2–4 px top/side border margin, worsening edge bleed on distant cards.
     - Also inspect `robson_ridge_m.jpg` and `alpine_crest_m.jpg` (noticeable stair-stepped mask edges in the upper background of `WinterPostcard_Changes2/image1.png`) and smooth/feather them if needed.
- **Required Fix:**
  1. Switch `photoTreeAt()` in `shaders/scene.hlsl` to use a **CLAMP** sampler (e.g. `linearClamp`, or add a `clampAniso` sampler across DX11 `renderer.cpp`, Metal `renderer_metal.mm`, and GL `renderer_gl.cpp`) AND clamp UV slightly inside `[0.5/H, 1 - 0.5/H]` or fade alpha to `0` across the top 2% of `op.y`.
  2. In `tools/make_trees.py`, enforce a clean transparent top margin (`y < 4 px -> alpha = 0`) on all 11 tree cards (especially `pine_yosemite_l_m.jpg`) and regenerate/re-embed affected masks.
  3. Also inspect `robson_ridge_m.jpg` / `alpine_crest_m.jpg` flood-fill masks for blocky skyline steps and refine feathering.
- **Verification:** Render Plates 2, 4, 26, 29 and crop-zoom the sky right above all tree tips at 1x and 2x zoom to confirm zero horizontal lines or floating mask bars.

---

### Item 2.4 — Yellowstone Falls: Restore Clearly Flowing Waterfall & River Animation + Remove Fake Christmas Tree
- **Source:** `WinterPostcard_Changes2.docx` #4 (`image4.png`): *"The water is NOT flowing in Yellowstone falls. The water should be flowing over the falls, and down the river. Please add this animation back in. also, please remove the fake looking Christmas tree. It does not fit into the scene."*
- **Root Cause (Verified):**
  1. **Fake Christmas Tree (`src/world/sets.cpp:2090`):**
     ```cpp
     // The decorated tree at the left edge of the picture, rooted on the spur by the snow edge (5-9 m out);
     { M4 t = M4::trs({-5.2f, 0, -7}, Q{}, {.7f, 1, .7f}); k.add(grandTree(s, 101, 6.5f, &k.lights, &t), t); }
     ```
     This 6.5 m decorated `grandTree` sits right on the foreground spur in Yellowstone (Plate 1) and looks completely out of place against the real winter NPS Lower Falls photograph.
  2. **Water Animation Appears Static (`shaders/scene.hlsl:1301-1345`, `textures/backdrops/yellowstone_m.jpg`):**
     - `yellowstone_m.jpg` (`2560x1200`) has valid river (`G`, 38,827 px) and falls (`B`, 64,095 px) masks, and `backdropAnim` is bound to `t7`.
     - However, `backdropFlow3` only advects the smooth, low-contrast still photograph by `8.5` texels (~4 screen px on the river) and `12` texels (~6 screen px on the falls), averaging 3 shifted copies (blurring away contrast). Meanwhile, the lower river in `yellowstone_c.jpg` is very dark (`rgb` near black in the water channel) with static bright ice patches, and the additive `shimmer` (`0.18 * (0.35 + river)`) and `strand` (`0.22`) terms are far too faint to register as active water flow!
     - Additionally, check that the upper brink tongue above the falls (`y ≈ 540–580`) and the full lower gorge river channel are accurately covered by `yellowstone_m.jpg` without bleeding onto stationary snow/ice banks.
- **Required Fix:**
  1. Remove the `grandTree(s, 101, 6.5f, ...)` call (and any associated tree lights) from `case 1:` in `src/world/sets.cpp:2090`.
  2. Overhaul the Yellowstone backdrop water animation in `shaders/scene.hlsl` (`PS_Sky`) and `tools/make_backdrops.py` (`yellowstone` river/falls polygons):
     - **Waterfall (`an.y`):** Increase advection travel length and gravity-accelerated vertical velocity gradient (slower curving over the brink, fast surging chutes mid-drop, billowing aerated foam entering the plunge pool). Layer high-contrast, crisp, multi-scale monotonic falling white-water filaments (`T_FALLS`), subtle specular highlights, and dynamic plunging mist/spray pulses so the waterfall is unmistakably alive at real-time playback speed without any periodic jump or strobing.
     - **River (`an.x`):** Tighten `yellowstone` river mask polygon to the dark open-water channel (avoiding warping stationary snowbanks/rocks), follow the exact gorge curve tangent, and layer clear downstream-advecting current ripples, sunlit surface glints, and soft aerated whitewater foam trails emerging from the plunge pool and flowing smoothly downstream to the bottom edge of the frame.
     - Verify identical behavior in both Storybook and Miniature styles (`FTIME` continuous unstepped clock) and across DX11 / Metal / GL.
- **Verification:** Capture a multi-frame strip (`t = 0, 0.5, 1.0, 1.5, 2.0 s`) and short animated WebP/GIF of Plate 1 to confirm unmistakable continuous waterfall + river flow and complete absence of the decorated tree.

---

### Item 2.5 — Yellowstone Falls Slideshow Frequency Study & Deck Rebalancing
- **Source:** `WP_Revisions.docx` #25: *"Do a study of how often the Yellowstone falls scene shows up. I viewed the slideshow for a long time, and never saw it. I did see the polar bears 3 times in the same session. I would like the Yellowstone scene to show up as frequently as the other scenes."*
- **Initial Diagnosis (Verified in `src/show/show.cpp`):**
  - `deckCards()` (`show.cpp:85-95`) has **42 cards** total: 25 story cards + 17 `Story::Quiet` cards.
  - **Why Polar Bears dominate:**
    1. `{Story::Bears, 23}` is **hard-coded to ALWAYS be Card #1 of Round 0** (`Route::deal()`, line 104)!
    2. Polar Bears have a **2nd full story card** `{Story::Bears, 29}` in the same 42-card round (2× frequency, each holding `48–79 s`).
    3. Polar Bears ALSO appear as **`Guest::Bears` visits** across Plates 2, 4, 26, and 29 (54% guest roll -> easily seen 3+ times per session!).
  - **Why Yellowstone Falls almost never shows up:**
    1. Yellowstone (`plate 1`) appears only **ONCE** in the entire 42-card deck as `{Story::Quiet, 1}`.
    2. A full 42-card round lasts **~35–42 minutes** (`Elves` alone holds ~340 s, `Rink` ~85 s, `Village` ~75 s, 22 other stories ~64 s each, 17 quiet cards ~28 s each).
    3. Because Yellowstone is a `Story::Quiet` card, its hold time is only `19–37 s` (avg `28 s`), representing **~1.1% of total screen time**, and if dealt near the end of the shuffled deck it won't appear for 30–40 minutes!
- **Required Study & Fix:**
  1. Write a formal quantitative study (`studies/r1/s14/yellowstone-frequency-study.md`) simulating 1,000 slideshow sessions (15 min, 30 min, 60 min) measuring per-scene appearance rate, time-to-first-appearance, and total screen-time share across all 25 stories & 17 quiet plates.
  2. Propose and implement fair deck balancing in `src/show/show.cpp` (e.g., giving iconic landscape cards like Yellowstone Falls comparable dwell time and/or promoting/duplicating or weighting Yellowstone so its screen-time share and appearance cadence match peer scenes, reducing duplicate Polar Bear dominance or early-round skew, while preserving non-adjacent `setting(plate)` rules).
  3. Re-run the Monte Carlo simulation to verify Yellowstone appears reliably and comparably to other scenes within typical viewing sessions.

---

## 3. Workstream B — Atmosphere, Sky & Water Photorealism

### Item 3.1 — Aurora Borealis (Northern Lights) Study & Visual Overhaul
- **Source:** `WP_Revisions.docx` #13 + `WinterPostcard_Changes2.docx` #8: *"Do a study on how northern lights look. The current northern lights do not look correct to me. Please modify the northern light effect to look more natural."* / *"The optional aurora borealis (northern lights) in the night scenes don’t look correct to me. Please do a study of the aurora borealis, and update the look."*
- **Root Cause (Verified in `shaders/scene.hlsl:1213-1223`):**
  - Current aurora is a simple 18-step horizontal raymarch evaluating a single smooth 3D value noise (`vnoise(float3(q.x * 1.3 + TIME * 0.02, q.y * 2.5, TIME * 0.05))`), producing blurry horizontal green smears/blobs (clearly visible in `WinterPostcard_Changes2/image7.png`) with a flat linear purple shift (`lerp(skyAurora, (.8,.2,.9), k/24)`).
  - Real aurora borealis consists of **tall, sinuous, folded magnetic-field-aligned vertical curtains (draperies)** with:
    - Sharp, luminous **lower borders** (~100 km altitude, crisp bright yellow-green oxygen 557.7 nm emission, occasionally subtle pink/magenta N₂ lower fringe on intense substorms).
    - Distinct **vertical magnetic rays / striations** ("picket-fence" fine vertical filaments converging gently toward the magnetic zenith, shimmering and rippling laterally along the ribbon).
    - Soft exponential upward fade (~150–300 km altitude) transitioning gradually from intense emerald/teal-green into subtle violet/crimson oxygen 630.0 nm upper tips.
    - Multiple sweeping curved arcs at varying depths/elevations across the sky dome, never uniform horizontal blobs, and subtle sky-reflection tint on water/snow below.
- **Required Study & Fix:**
  1. Conduct and document a visual & physical study (`studies/r1/s14/aurora-study.md`) analyzing real Arctic/Alaskan/Lake Superior aurora photography: curtain geometry, perspective foreshortening, vertical ray frequency, emission-altitude color spectra, motion dynamics (slow ribbon drift + faster travelling curtain ripples), and star visibility through aurora.
  2. Replace the aurora block in `shaders/scene.hlsl` (`skyColor()`) with a physically-inspired multi-curtain volumetric ribbon shader:
     - 2–3 curved ribbon paths in altitude-projected sky coordinates with domain-warped meandering folds.
     - High-frequency vertical ray striations sliding along each ribbon's arc-length.
     - Crisp bright bottom edge + soft tall upward altitude falloff with authentic altitude-graded colors (emerald-green 557.7 nm core -> faint teal/violet/crimson 630.0 nm top, optional rare faint magenta N₂ bottom edge).
     - Stars remain crisply visible through the transparent glowing curtains.
  3. Tune per-plate aurora intensity/elevation in `src/world/sets.cpp` and `src/world/world.cpp` (Plates 2, 14, 22, and optional aurora setting) so curtains frame mountains/lighthouses naturally without washing out the sky.
- **Verification:** Render night scenes (Plates 14, 22, 2) across multiple timestamps (`t = 0, 5, 10, 15 s`) in Storybook & Miniature and verify crisp vertical curtain rays, realistic folds, and natural color gradient.

---

### Item 3.2 — Meteor / Shooting Star Tuning (Slower, Longer Trail, Less Frequent)
- **Source:** `WP_Revisions.docx` #15: *"I like the meteor effect that you added, but make it slower, and allow the trail to stay on screen a bit longer. Make it occur less frequently."*
- **Root Cause (Verified in `src/world/world.cpp:173-204` and `shaders/scene.hlsl:1242-1263`):**
  - **Frequency (`world.cpp:176-179`):** `kMeteorWindow = 18.0 s` with `44%` probability -> averages a meteor every **~41 seconds** (too frequent!).
  - **Speed (`world.cpp:181`):** `dur = 0.55..1.00 s` across `220..440 px` (very fast blink-and-miss-it streak).
  - **Trail persistence (`scene.hlsl:1252-1256`):** `tailLen = 0.17` and `env` burns out the entire streak together by `t = 1.0`, leaving no lingering glowing afterglow/ionization wake after the head passes.
- **Required Fix:**
  1. **Less frequent (`world.cpp`):** Increase `kMeteorWindow` (e.g. `36.0–45.0 s`) and/or lower trigger chance (e.g. `25–30%`) so shooting stars feel like a rare, special sight (~1 every 2–2.5 minutes of night viewing).
  2. **Slower (`world.cpp`):** Increase flight duration `dur` to `~1.35–2.10 s` (keeping realistic angular speed across a moderate sky arc).
  3. **Longer trail & lingering afterglow (`scene.hlsl`):** Separate the moving bolide head timeline (`uHead = saturate(t / 0.62)`) from the trailing persistent ionization train (`0.62..1.0`), extending `tailLen` (~`0.28–0.36`) with a softer, slowly fading warm/emerald afterglow filament that lingers visibly for `~0.6–0.9 s` after the head burns out.
- **Verification:** Capture sequential frames at `t = onset + {0.2, 0.6, 1.0, 1.4, 1.8} s` on a night plate to confirm graceful speed and lingering fading trail.

---

### Item 3.3 — Christmas Tree by the River (Zion Canyon) — Photorealistic Flowing Water
- **Source:** `WP_Revisions.docx` #8: *"In the Christmas tree scene by the river, the water flow does not look photorealistic enough. I like what you did with the water in the polar bear scene. I know you can do better with flowing water. Please make it look as photo realistic as you can."*
- **Root Cause (Verified in `src/world/sets.cpp:2094-2265` and `shaders/scene.hlsl:650-699`):**
  - Plates 6, 7, 8, 9, and 15 are the Zion Canyon night scenes featuring a grand decorated Christmas tree, presents, and campfire on a sandy riverbank beside a flowing river (`M_WATER`, `wkind == 1`).
  - In `scene.hlsl:650-699`, `wkind == 1` currently applies a **"long-exposure milky silk" wash** (`lerp(s.albedo, (.62,.74,.76), silk * 0.55)`) with low normal amplitude (`0.07 + 0.12 * rough`) and zero 3D vertex wave relief — making the river look like soft, painted grey-cyan streaks rather than crisp, physically moving night water.
  - By contrast, the Polar Bear ocean (`wkind == 3`, `scene.hlsl:98-120, 700-745`) achieves photorealism through physical Gerstner vertex displacement, crisp multi-octave directional wave slopes, deep subsurface scattering, Fresnel reflections, and animated foam/lapping shorelines.
- **Required Fix:**
  1. Upgrade the river water geometry in `sets.cpp` (`cases 6, 7, 8, 9, 15`) with fine mesh subdivision along the river channel so real directional wavelets/standing rapids can displace vertices gently around boulders and eddies.
  2. Overhaul `wkind == 1` in `shaders/scene.hlsl` (removing the flat milky long-exposure wash) to deliver real-time photorealistic flowing mountain-river water:
     - Multi-scale directional wavelets & ripples flowing strictly along the local flow vector `vel` with crisp normal slopes (catching vivid shimmering reflections of the Christmas tree fairy lights, campfire flames, moonlit sandstone canyon walls, and starry sky!).
     - Realistic clear-water depth absorption & refracted wet cobblestone/sand riverbed in the shallows near the sandy bank.
     - Physical standing-wave pillows upstream of river boulders, aerated swirling foam wakes trailing downstream, and gentle animated lapping waterline foam along both banks.
- **Verification:** Render Plates 6, 7, 8, 9, and 15 in Storybook & Miniature (including a multi-frame flow strip) and verify realistic sparkling reflections, clear rapids, boulder wakes, and lively continuous flow.

---

### Item 3.4 — Glacier Elves Scene Water — Reuse Polar Bear Ocean-Style Waves
- **Source:** `WP_Revisions.docx` #16d + `WinterPostcard_Changes2.docx` #7 (`image7.png`): *"Add the ocean like waves to the Elf decorating scene. You did a GREAT job with the ocean like waves on the polar bear scene. Please re-use the waves type from the polar bear scene."* / *"Make the water flow like the polar bear ocean water in the elf decorating scene: i.e. the water between the snow, and the mountains should move like the water in the polar bear scene."*
- **Root Cause (Verified in `src/world/sets.cpp:1265-1272`):**
  - On Plate 22 (`case 22:`, Lake McDonald / Glacier Elves), the water strip between the snow bank (`z ≈ -7..-11.5`) and the distant mountain shoreline (`z = -18.8`) is currently a static flat `60x36` grid shaded with **`M_ICE`** (flat glossy blue ice, zero wave displacement, zero animated swell normals, zero shore lap foam — clearly visible in `WinterPostcard_Changes2/image7.png`).
  - Comment at line 1265 notes why `M_ICE` was originally used: the planar reflection drops off at `z = -18.8`, so `M_WATER` must properly blend moonlight/aurora sky + backdrop mountain reflections rather than going black.
- **Required Fix:**
  1. In `src/world/sets.cpp` (`case 22:`), replace the flat `M_ICE` lake sheet with a finely subdivided conformal `M_WATER` wave grid using `setOceanWave(v, shoreD, 0)` (reusing the exact `wkind == 3` Gerstner wave + wind-chop + shore-lap-foam pipeline from Plate 23 Polar Bears!).
  2. Calibrate shore distance `shoreD` against Plate 22's exact diagonal `shore(x, d)` contour so animated lapping foam kisses the snowy shoreline organically with zero stair-stepping.
  3. Scale wave amplitude gently for a wide alpine lake (lively rolling wind swells & crisp moon/aurora/tree-light reflections without looking like 3 m open-sea breakers) and verify planar reflection / sky reflection (`reflectionTex` + aurora + backdrop mountains) renders richly across the whole water band down to the far mountain shore.
- **Verification:** Render Plate 22 at multiple timestamps in Storybook & Miniature and compare directly against Plate 23 Polar Bear water quality.

---

## 4. Workstream C — Glacier Elves & Yeti Overhaul

### Item 4.1 — Glacier Elves Tree: Fix Floating Right-Side Ornaments & Lights
- **Source:** `WP_Revisions.docx` #14 (`image2.png`): *"In the Elf tree decorating scene, the ornaments and lights on the right side of the tree are floating in space."*
- **Root Cause (Verified in `src/world/glacier.cpp`, `src/motion/upstream/GlacierElves/Build/festoons.inc`, `anchors.inc`, `stations.inc`):**
  - `glacier.cpp:13` defines the fir needle-cone radius as `coneR(y) = max(0.10, 0.84 * pow(1 - (y - 0.18)/2.46, 0.82))` (`bough` tips end around `coneR(y) + 0.02 m`, tapering further near the top).
  - Several right-side (`+x`, Elf 1) festoons, strand anchors, and glass stations exceed `coneR(y)` significantly — e.g.:
    - `festoons.inc` line 16: `{0.329, 1.608, 0.360}` has radial distance `0.488 m` vs `coneR(1.608) ≈ 0.41 m`, PLUS `along()` (`glacier.cpp:170`) adds an outward `bow = +0.052 m`, pushing garlands, bulbs, and hanging ornaments **10–15 cm out into empty air** on the right side!
    - `stations.inc` lines 12–14 (`y = 1.467..2.067`) similarly project beyond the tapered bough tips.
- **Required Fix:**
  1. In `src/world/glacier.cpp` (and/or `choreo.cpp` where `ElfPiece` frames are constructed from upstream anchors/festoons/stations), project and clamp every ornament, glass bauble, light-strand endpoint, and garland control point onto the true radial surface envelope `coneR(y)` (within `coneR(y) * 0.94..1.02`, accounting for `along()` bow) so **every single ornament, bulb, and garland rests tangibly on real fir boughs**.
  2. Simultaneously widen/fill `elfFir()` bough density slightly where needed so the fir's silhouette matches the decoration envelope symmetrically on left and right sides.
- **Verification:** Render Plate 22 from front + angled inspection views at `t = 120 s`, `220 s`, and `315 s` (finished tree) confirming zero floating lights or ornaments on either side.

---

### Item 4.2 — Glacier Elves Tree: Add Candy Canes & Ribbons, Fill Bare Spots & Fix Elf Leg / Light Interference
- **Source:** `WP_Revisions.docx` #16a, #16b (`image2.png`): *"Please add more decorations to the tree. Add candy canes, and ribbons along with what is there. There are several bare spots when they are done decorating. Please fill in the bare spots. Check for interference with the elf legs and the lights. Sometimes it looks like the lights are behind the elfs when they are hanging them."*
- **Root Cause (Verified in `src/world/glacier.cpp` & `src/motion/choreo.cpp`):**
  1. **Bare spots & insufficient ornaments (`glacier.cpp:123-145, 224-235`):**
     - `caneMesh()` exists in `glacier.cpp:123`, but its dimensions are microscopic (`R = 6.5 mm`, tube radius `2.7 mm`, height `4 cm`!) — completely invisible at camera distance (`8.2 m`)!
     - `ribbonMesh()` is a plain 9.5 mm straight red cylinder — no visible festive ribbon bows, draped velvet/satin ribbon swags, or rich multi-color ornament coverage.
     - Upstream `festoons.inc` & `anchors.inc` leave large bare patches across the mid-upper crown and lower-center front of the tree even after all 18 festoons + 14 strands are committed.
  2. **Elf leg / light depth interference (`glacier.cpp:253`, `work.hpp`):**
     - While an elf is kneeling/crouching or standing near the lower boughs hanging a light strand or garland, the active/moving piece or neighboring committed strand intersects or passes in front of/behind the elf's shins/knees (`z` depth conflict), making lights appear behind the elf's legs or clipping through them.
- **Required Fix:**
  1. **Hero-scale candy canes & festive ribbons (`glacier.cpp`):**
     - Scale up `caneMesh()` to clearly readable Christmas candy canes (~`14–18 cm` tall, crisp red-and-white spiral/striped glossy candy hook) hung prominently across the tree boughs.
     - Add sculpted 3D **festive ribbon bows & cascading satin ribbon tails** (red/gold velvet/satin ribbons) plus denser multicolored glass baubles and warm/jewel twinkle bulbs.
  2. **Fill bare spots progressively:** Add supplementary decoration tiers/clusters (candy canes, ribbon bows, baubles, additional warm/multicolor fairy light strands) committed cleanly as the elves work through each height zone so the finished tree (`t ≥ 310 s`) is lush, balanced, and richly decorated from base skirt to crown with zero bare gaps.
  3. **Eliminate elf-leg / light interference (`choreo.cpp` / `glacier.cpp`):**
     - Ensure active working strands held by an elf attach cleanly to the elf's working hand on the camera-facing side of the tree and stay radially outside the bough envelope without passing behind the elf's legs.
     - Offset elf ground/kneeling standing marks slightly outward (`+10–15 cm` along radial vector away from the lower bough skirt) so elf legs never clip into lower garland/light strands.
- **Verification:** Render Plate 22 at early (`t = 15 s`, `60 s`), mid (`t = 140 s`), and finished (`t = 315 s`) timestamps in Storybook & Miniature; verify clearly visible candy canes, bows/ribbons, zero bare spots, and zero leg-vs-light clipping.

---

### Item 4.3 — Glacier Elves: Break Synchronized Motion, Add Playful Personality & Hanging Decorative Coats
- **Source:** `WP_Revisions.docx` #10: *"The elves decorating the Christmas tree – their movements are synchronized. They should move more independently. Make them look more playful and fun. Make their elf coats more decorative, and make them hang off their frame."*
- **Root Cause (Verified):**
  1. **Synchronized movements (`src/motion/upstream/GlacierElves/work.hpp:15` & `festoons.inc`):**
     - Ground strand schedule: Elf 0 starts at `{1, 7, 13, 19}` and Elf 1 starts at `{1.46, 7.46, 13.46, 19.46}` — only `0.46 s` apart!
     - Festoon schedule (`festoons.inc`): Elf 0 and Elf 1 start at **identical exact timestamps**: `{50.0, 54.5, 59.0, 63.5, 68.0, 72.5}`! Both elves crouch, reach, and stand in eerie mirrored lockstep (seen in `WinterPostcard_Changes2/image7.png`).
  2. **Plain form-fitting elf coats (`src/art/actors.cpp:989-997`, `src/art/characters.cpp:842-865`):**
     - `workshopMesh()` sets `o.coatLong = false`, `o.coatStyle = Plain` — so the elves wear tight solid-green/solid-red shirts painted onto the pelvis ellipsoid with zero flared tunic skirt hanging off their frame and no festive trim/piping/jagged elf collar/hem/gold buttons/pompoms!
- **Required Fix:**
  1. **Independent, playful choreography (`src/motion/choreo.cpp`):**
     - Decouple the two elves' timelines (stagger Elf 1's phase/schedule by ~2.5–4.5 s relative to Elf 0 during ground work and festoons while preserving synchronized ladder handoffs/carries) OR layer independent playful behaviors in `choreo.cpp`: bouncy tip-toe reaches, excited hop-step transitions, playful head bobs/glances toward each other and the tree, occasional joyful clap/admire beat after hanging a bauble, and distinct asymmetric idle poses when waiting/bracing.
  2. **Decorative hanging elf coats (`src/art/actors.cpp`, `src/art/characters.cpp`):**
     - Add an authentic **flared/draped elf tunic coat skirt** (open-bottom multi-bone skinned flared hem like Claudia's skirt or sculpted draped coat skirt with scalloped/zig-zag festive elf hem) that visibly **hangs off their frame** cleanly over their striped/festive leggings/trousers!
     - Decorate the coats richly: scalloped festive collar with tiny brass jingle bells, cream/gold fur trim along cuffs and flared hem, candy-striped/fair-isle accents, ornate brass belt buckle, and contrasting decorative stitching/buttons.
- **Verification:** Compare side-by-side frames of Plate 22 (`t = 3, 10, 52, 65 s`) verifying completely unsynchronized, playful elf poses and rich, freely hanging decorative elf coats.

---

### Item 4.4 — Yeti: Friendly Mouth, Nose & Blinking Eyes
- **Source:** `WP_Revisions.docx` #20: *"Please add a friendly mouth and nose to the yeti. Allow him to blink his eyes."*
- **Root Cause (Verified in `src/art/characters.cpp:1720-1748` and `wildlife.hpp:529`):**
  - `Beast::Yeti` in `characters.cpp` currently renders only a smooth featureless blue-grey face ellipsoid (`rgb(0x8fa3b8)`) and two static dark eye spheres on `rigidParts[2]` — **no nose, no mouth, and no eyelids**.
  - Crucially, upstream `wildlife.hpp:529` and `forest_stars.inl:52` **already animate `bones[15]`** downward via `blink(s.time, s.seed, 0)`! There is simply no geometry skinned to bone 15 yet!
- **Required Fix:**
  1. In `src/art/characters.cpp` (`case Beast::Yeti`):
     - Sculpt a **warm, friendly rounded Yeti nose** (soft frost-blue/rosy-slate bridge + gentle nostrils) on head bone `2`.
     - Sculpt a **warm, friendly gentle smile** (curved mouth line with slight happy corner dimples + subtle friendly brow tufts) on head bone `2`.
     - Add **upper eyelid hoods** matching the Yeti's face skin/fur tone skinned directly to **bone `15`** (positioned just above the eyeballs so when bone `15` drops `-0.038 * blink(...)`, the lids smoothly sweep down over the eyes to blink!).
  2. In `src/motion/choreo.cpp`, verify `bones[15]` blinking runs smoothly across all Yeti appearances (both `Story::Yeti`, `Guest::Yeti`, and `Story::Elves` topper) with natural blink timing and full eye closure.
- **Verification:** Render close-up portraits of the Yeti (eyes open and mid-blink) in Storybook & Miniature on Plates 4, 22, and 29.

---

### Item 4.5 — Yeti: Seated Tree Stars Light Up and Slowly Glow & Fade
- **Source:** `WP_Revisions.docx` #9: *"After the Yeti hangs the stars on the trees, make them light up and slowly glow and fade."*
- **Root Cause (Verified in `src/art/actors.cpp:978-982` & `src/world/world.cpp`):**
  - `Wildlife` model `8` (`CrownStar`) is currently built with plain non-emissive `M_GOLD` (`star(s, .13f)`).
  - Neither `actors.cpp` nor `world.cpp` detects when a `CrownStar` has been seated (`t >= forestSeated[k]` on Plates 4/29, or `t >= 176.65` on Plate 22) to trigger a glowing emissive pulse + dynamic warm point light!
- **Required Fix:**
  1. Give `CrownStar` (`actors.cpp` `case 8`) an emissive star core / shader-responsive `Instance::emissive` support (or use `M_LAMP`/emissive `M_GOLD` driven by `Instance::emissive` in `scene.hlsl`).
  2. In `src/world/world.cpp` (`compose()`), track when each `CrownStar` is seated on its tree leader (after `forestSeated[0]=10.7s`, `forestSeated[1]=24.8s` for forest stars, and `t >= 176.65s` on Plate 22):
     - Smoothly ignite the star right after the Yeti seats and releases it (`smoothstep(0, 1.8, age)`).
     - Modulate it with a slow, magical breathing glow-and-fade cycle (e.g., period `~5.5–7.0 s`, smoothly pulsing between soft warm golden ember glow and radiant starlight bloom, staggered between the two trees).
     - Push a matching pulsing warm golden point light (`f.lights.push_back(...)`) at the star position so the glowing star softly illuminates the upper pine needles around it!
- **Verification:** Capture a time-series across 1 full glow-and-fade cycle after the Yeti seats each star on Plates 4, 22, and 29.

---

### Item 4.6 — Yeti: Arm-Motion Study & Fix Arm Clipping Through Tree When Hanging Star
- **Source:** `WP_Revisions.docx` #16c: *"When the yeti hangs the star, his arm runs through the tree. Please do a study on the Yeti’s arm movements. They do not look natural."*
- **Root Cause (Verified in `src/motion/upstream/WinterJourney/Wildlife/wildlife.hpp:510-520` and `forest_stars.inl:20-42`):**
  - In `wildlife.hpp` (`topper()` on Plate 22) and `forest_stars.inl` (`placeStars()` on Plates 4/29), the Yeti's reaching hand interpolates linearly (`mix(hold, local, raise)`) from his low hip/chest carry position straight diagonally upward to `crownSocket` at the tree apex.
  - Because the fir tree is a **conical volume** (`coneR(y)` widens downward to `~0.84 m` at the base), a straight line from the Yeti's side/hip to the crown apex cuts **directly through the middle of the pine boughs**, and the fixed elbow pole vector `{.63, -.19, .87}` twists the upper arm/elbow awkwardly inward through the foliage!
  - Furthermore, the linear speed + abrupt elbow flip during lift/seat/withdraw reads mechanical rather than having natural shoulder abduction, wide sweeping clearance arc around the tree cone, delicate wrist placement, and relaxed arm drop.
- **Required Study & Fix:**
  1. Conduct and write a dedicated biomechanical motion study (`studies/r1/s14/yeti-arm-motion-study.md`) modeling:
     - Tree-cone collision envelope (`coneR(y) + armRadius + margin`) relative to the Yeti's standing position on Plates 4, 22, and 29.
     - Natural tall-biped overhead reach kinematics: shoulder elevation/scapulohumeral rhythm, wide outward-and-upward sweeping arc clearing the bough envelope, slight upper-torso lean & chest turn toward the tree, smooth deceleration into delicate two-step crowning placement on the leader tip, and clean horizontal/outward withdrawal before lowering the arm.
  2. Implement a clean post-pass arm-IK solver override for the Yeti's star-placing arm (and torso/shoulder follow-through) in `src/motion/choreo.cpp` (leaving `src/motion/upstream/` untouched) that enforces a guaranteed bough-clearance spline around the tree cone and natural elbow pole orientation throughout lift, placement, and withdrawal.
- **Verification:** Render close-up 6-frame motion strips of Yeti star placement on Plate 22 (`t = 172..179 s`) and Plate 4 (`t = 8..13 s`, `22..27 s`) verifying zero arm/tree intersection and natural, graceful shoulder-to-wrist kinematics.

---

## 5. Workstream D — Character Anatomy, Clothing & Animal Studies

### Item 5.1 — Naturally Draping Sweaters & Realistic Pelvis/Rear Silhouette ("Full Diaper" Fix)
- **Sources:**
  - `WP_Revisions.docx` #7: *"Peoples sweaters should drape naturally over their frames. All of the sweaters are currently form fitting, and should drape over their frames."*
  - `WinterPostcard_Changes2.docx` #3 (`image3.png`): *"This person’s butt doesn’t look right. It looks like they have a full diaper. Please make their butt look more realistic."*
- **Root Cause (Verified in `src/art/characters.cpp:835-865` and `998-1008`):**
  1. **Form-fitting sweaters (`characters.cpp:842-850`):**
     - Sweaters (`o.sweater == true`) reuse the exact same tight torso SDF (`chestR` ellipsoid + `bellyR` capsule) with `PELVIS` painted `trousers`, creating a zero-thickness color seam right on the body skin! There is no physical overhang, loose knit drape, ribbed waist band stepping outward over the trousers, or relaxed knit sleeve volume/blousing at the cuffs.
  2. **"Full diaper" rear pelvis silhouette (`characters.cpp:848-850`, `998-1004`):**
     - Line 848 places a single oversized, low-hanging round ellipsoid centered at `j[PELVIS] + {0, -0.01 * hs, +0.025 * hs}` with radii `{hipW * g * (female ? 1.06 : 1), 0.105 * hs, 0.118 * hs * g}`, smooth-blended (`0.05 * hs`) into the two upper thigh capsules (`j[hp] + {0, 0.02 * hs, 0}`).
     - That single bulbous sphere spans completely across the lower crotch and sticks out rounded and puffy behind the hips — from behind (especially in walking/leaning poses or tight trousers/leggings), it creates a saggy, bulbous "full diaper" bulge instead of an anatomically contoured hip/gluteal transition into two distinct upper thighs!
- **Required Fix:**
  1. **Realistic pelvis & rear anatomy (`src/art/characters.cpp`):**
     - Replace the single oversized low-hanging `PELVIS` blob with anatomically proportioned hip/pelvis shaping: raise the lower crotch cutoff cleanly, taper the front-to-back thickness cleanly into the waist, sculpt subtle left/right anatomical gluteal contours aligned with `LHIP`/`RHIP` rather than a single low-hanging central sphere, and tighten the thigh-to-pelvis blend radius (`0.028–0.035 * hs`) so the legs separate naturally with realistic trouser/legging drape.
  2. **Naturally draping sweaters (`src/art/characters.cpp`):**
     - For `o.sweater == true` (including Claudia's AI sweater, Ribbon Rink skaters, shoppers, carolers, etc.), build a **true physical overhanging knit sweater silhouette** that stands slightly proud of the waist and hips (`+1.5–2.5 cm` relaxed drape) and hangs past the hip crest with a sculpted ribbed knit hem cuff (`torus`/flared bottom skirt lip with subtle gravity-drape folds), relaxed dropped-shoulder knit volume, and slightly bloused sleeves gathering into ribbed wrist cuffs.
     - Ensure multi-bone pelvis/hip/chest skinning keeps the draping sweater hem moving naturally during strides and skating lunges without clipping into the trousers underneath.
- **Verification:** Render 360° turntable / front-side-rear contact sheets of adult male, adult female (including Candle & Clove market shoppers and Claudia), child, and elf models in Storybook & Miniature confirming natural sweater drape and clean, realistic rear hip/butt contours.

---

### Item 5.2 — Horse Photorealism Study (Head, Neck, Full Mane) & Equine Walk Motion Study (+ Caribou/Reindeer Carry-Forward)
- **Source:** `WP_Revisions.docx` #17 (`image3.png`): *"The horse neck and head do not look correct. The Mane is not full enough. Please do a study of how to better draw a photo-realistic horse, and implement what you learn. Please do a motion study on how horses walk, and implement what you learn. This may be able to be carried forward to the Caribou too."*
- **Root Cause (Verified in `src/art/actors.cpp:745-905` and `src/motion/upstream/WinterJourney/Village/village.hpp:301-356`):**
  1. **Horse head & neck anatomy (`actors.cpp:756-795`):**
     - `HorseBind` neck joints (`h[15]={.47,1.48}`, `h[2]={.365,1.77}`, `h[3]={.58,1.94}`, `h[4]={.80,2.10}`, `h[13]={.92,1.98}`) have `h[2]` **behind** `h[15]` (`0.365 < 0.47`), causing an awkward backward kink at the base of the neck before bending sharply forward!
     - On bone `13`, `poll`, `brow`, `jowl`, `midNose`, and `muzzle` are built from weakly blended separate ellipsoids (`jowl` sits disconnected below the cheek line, nasal bridge narrows too abruptly like a cone, throatlatch lacks smooth muscular blending into the cheek/neck).
  2. **Sparse mane (`actors.cpp:846-864`):**
     - Only 20 thin individual locks (`w0 = 0.028 m`, `thick = 0.016 m`), 80% falling to one side (`+z`), leaving visible bald gaps along the neck crest — especially from the left/camera-facing side or three-quarter angles!
  3. **Equine walk gait (`village.hpp:302-356`):**
     - Look at `walkingHorse()`: the multi-segment `knuckle()` solver shares shortening heuristically across shoulder/knee/fetlock, lacks authentic equine **fetlock dorsiflexion/sink under weight-bearing mid-stance**, over-stiffens the shoulder/elbow swing, and has minimal scapular/croup pitch-roll coupling and neck counter-balance bob.
- **Required Studies & Implementation:**
  1. **Anatomical Horse Visual Study (`studies/r1/s14/horse-anatomy-study.md`):** Study winter carriage/draft-cross horses (Percheron/Clydesdale/warmblood winter coat) — exact cranial proportions (head length vs neck length, straight/gently concave dish profile, flat cheek planes, jaw-to-throatlatch junction, smooth muscular S-arch crest from withers to poll, chest/brisket depth, dense layered mane volume & forelock).
  2. **Equine & Caribou Locomotion Motion Study (`studies/r1/s14/equine-caribou-gait-study.md`):** Study true 4-beat lateral-sequence walk (`LH -> LF -> RH -> RF`) biomechanics: exact phase timing, hoof breakover & swing clearance arc, **stance-phase fetlock sink** (`~15–22°` under load), knee/carpus vs hind hock/stifle flexion curves, 2x-stride neck-and-head nod mechanics, and how those same biomechanical principles carry forward to Arctic caribou/reindeer (`Story::Deer` / `Guest::Deer`, accounting for caribou's lower head carriage, swaying rack, and broad snowshoe hoof breakover).
  3. **Model & Animation Implementation:**
     - Rebuild `Village` model `9` (Horse body/neck/head/mane) and `30` (Horse legs) in `src/art/actors.cpp`: fix neck curve continuity from withers through crest to throatlatch, seamlessly sculpt the equine skull/cheek/muzzle/nostrils/ears/eyes, and build a **lush, thick, multi-layered full mane** (dense under-crest base volume + 45–60 overlapping sculpted/flowing `M_ANIMALHAIR` tresses cascading generously along the crest + fuller forelock).
     - Implement an improved biomechanical equine walk controller in `src/motion/choreo.cpp` (overriding/polishing the `Horse` and `HorseLimbs` poses emitted by `village.hpp`) with zero-slip hooves, realistic knee/hock/fetlock articulation, natural neck nod, and apply the shared gait refinements to caribou/reindeer locomotion.
- **Verification:** Render close-up side/front/3-quarter turnarounds of the horse (head, neck, mane) + 8-frame gait contact strips of both Horse (`Plate 26 Story::Cutter`) and Reindeer (`Plate 4 Story::Deer`) in Storybook & Miniature.

---

### Item 5.3 — Reindeer: Head Left/Right Movement & Tilts, Grazing & Playful Movements
- **Source:** `WP_Revisions.docx` #24: *"Allow the reindeer to move and tilt their heads left and right. Allow them to bend their head down and graze. Give them more playful movements."*
- **Root Cause (Verified in `src/motion/upstream/WinterJourney/Wildlife/meadow.inl:129-170` & `wildlife.hpp`):**
  - In `meadow.inl`, only the mother hind (`k == 0`) grazes, and only for a single brief `~4.5 s` window out of every `40 s` (`u ∈ [28.5, 33.05]`). Calves never graze, guest reindeer on Plates 2/26/29 never graze at all, and head animation has **zero roll/tilt (`rz`)** and very small yaw (`±0.105 rad` = `±6°`), making them look stiff!
- **Required Fix:**
  1. Add a rich reindeer behavior enrichment pass in `src/motion/choreo.cpp` (similar to `enrichPolarCubPlay()` and `animateLifelikeSheep()`) for both `Story::Deer` (Plate 4) and `Guest::Deer` (Plates 2, 26, 29):
     - **Expressive head turns & tilts:** Natural curious left/right head yaw scans (`±22–38°`), endearing lateral head tilts (`rz ±10–18°`), ear perks, and antler-aware glances toward each other and the viewer.
     - **Natural grazing cycles:** Periodic smooth neck-and-head lowering to snow level (both adult and calves, with ground-clamped nose height so muzzles never clip below `y = 0`), gentle snow-nosing/nibble micro-tugs, occasional front-hoof snow-pawing to uncover lichen, and alert head-up scans afterward.
     - **Playful movements:** Lively calf prancing hops, playful head-toss/antler-shake flicks, affectionate sibling chases/play-bows, and happy tail flicks (preserving zero-slip stance hooves!).
- **Verification:** Render multi-frame motion strips of Plate 4 (`Story::Deer`) and a `Guest::Deer` visit capturing grazing, head tilts, and calf play in Storybook & Miniature.

---

## 6. Workstream E — Interactive Story & Choreography Polish

### Item 6.1 — Santa's Workshop Follow-ups (Pathing Collision, Finished-Toy Pickup Elf, Train Wheels First)
- **Source:** `WinterPostcard_Changes2.docx` #9 (`image8.png`): *"In the Christmas workshop, the elf carrying the package walks through the table on the right. Please fix this motion. Also, when the elves are done making the toys, another elf should come in and take them away. Then the elf builder can start on the next set of toys. The Train toy assembly should start with the wheels first."*
- **Root Cause (Verified in `src/motion/choreo.cpp:1029-1335`):**
  1. **Elf 2 walks straight through the right workbench (`choreo.cpp:1318-1324`):**
     - Right workbench sits at `{2.00, 0, -6.10}` (~`2.2 m` wide).
     - Elf 2 interpolates in a straight line from `benchP = {0.15, 0, -7.60}` to `sackP = {2.75, 0, -4.95}` -> midpoint `{1.63, 0, -6.09}` passes **dead-center through the right workbench**!
  2. **Train assembly order (`choreo.cpp:1029-1140`):**
     - Currently Stage 0 = Chassis, Stage 1 = Red Boiler, Stage 2 = Green Cab, Stage 3 = Smokestack, **Stage 4 = Golden Wheel Set LAST**!
  3. **No toy pickup / handoff before cycle reset (`choreo.cpp:1141-1155`, `1290-1296`):**
     - At the end of each bench's assembly cycle, the completed toy simply teleports back into unassembled tray parts on the next loop instead of being collected by another elf.
- **Required Fix (`src/motion/choreo.cpp` `performWorkshop`):**
  1. **Collision-free waypoint pathing for runner elf(s):** Route Elf 2 (and any courier elf) through the **open floor corridors** (e.g. from back bench `{0.15, 0, -7.60}` -> center aisle `{0.15, 0, -4.90}` -> smoothly around the front of the right workbench to Santa's sack `{2.75, 0, -4.70}`, maintaining `≥ 0.45 m` clearance from all three workbenches and the tree).
  2. **Train assembly starts with wheels first:** Reorder Elf 0's assembly stages so **Stage 0 = Golden Wheel Set** (placed onto the assembly jig first), followed by **Stage 1 = Chassis** fitted onto the wheels, **Stage 2 = Red Boiler** (+ mallet tap), **Stage 3 = Green Cab** (+ mallet tap), **Stage 4 = Smokestack & Bell**.
  3. **Finished-toy collection handoff:** Coordinate a runner/collector elf (either Elf 2 on a multi-stop route or a dedicated collector elf) to walk cleanly up to the **left bench** when the train is finished and to the **right bench** when the rocking horse is finished:
     - The builder elf pauses/hands off or steps back proudly as the collector elf reaches onto the bench, lifts the **assembled toy** (all sub-parts moving rigidly in the collector's hands!), and carries it along the open aisle to the back wrapping bench / Santa's toy sack!
     - Only **after** the collector carries the finished toy away do fresh unassembled parts appear (or get replenished from the parts bin) so the builder smoothly starts the next toy.
- **Verification:** Render full-cycle frame strips of Plate 33 (`t = 0..30 s`) verifying (a) wheels placed first on the train, (b) zero table-clipping by any elf at any timestamp, and (c) smooth visible pickup and carry-away of both completed toys.

---

### Item 6.2 — Snowman Building Sequence: Magic Hat Last (Brings Him to Life) & Placing (Not Throwing) Decorations
- **Source:** `WP_Revisions.docx` #26: *"When the children are building the snowman, the Magic hat is the last thing they should put on the snowman (the magic hat is what brings him to life, and allows him to smile, and move). Also, it currently just looks like the children just throw the decorations on the snowman. Please make it look more like they place the decorations on the snowman."*
- **Root Cause (Verified in `src/motion/upstream/WinterJourney/NorthVillage/build_snowman.hpp:21-33` and `src/motion/choreo.cpp:543-605`):**
  1. **Hat placed too early (`build_snowman.hpp:21-33`):** Upstream places the top hat (`k = 3`) at `t = 25.2..31.2 s` — BEFORE the stick arms (`k = 4, 5` at `t = 36.1..40.5 s`) and BEFORE all decorations (`polishVillageSnowmanBuild` at `t = 41.2..53.5 s`)!
  2. **"Throwing" decorations (`choreo.cpp:575-604`):** In `polishVillageSnowmanBuild()`, kids stand far away (`origin + {±0.56, 0, 0.64}`) and each decoration interpolates through open air (`mix(fromPin, decPin[idx], smoothstep(0.15, 0.92, u))`) detached from the child's hand, making it look like the kids are tossing buttons/eyes/carrot/garland at the snowman!
  3. **No magical awakening after hat placement (`actors.cpp` `case 30`, `choreo.cpp`):** Unlike Plate 4's `Cast 14` snowman (`animateSnowmanFace()`), Plate 31's built snowman (`Cast 30`) stays completely static/lifeless even after the hat goes on.
- **Required Fix:**
  1. **Reorder build timeline cleanly in `choreo.cpp` (`polishVillageSnowmanBuild`):**
     - Hide the Magic Hat (`bone 3`) on the snow/sled beside the snowman (not on his head!) during `t = 25..51 s` while the kids finish rolling/stacking the 3 snowballs, inserting the stick arms (`k = 4, 5`), and placing **all** decorations (garland, 3 coal buttons, coal eyes, carrot nose, flat resting coal mouth).
     - **True hand-to-snowman placement (no throwing!):** Have each child step **right up close** to the snowman (`~0.34–0.40 m` out), lean in, hold the decoration **strictly locked inside their palm/hand** all the way from pickup pouch/ground until the hand physically touches `decPin[idx]`, press it gently onto the snow surface (`0.25 s` press-and-seat hold), and then withdraw their empty hand!
  2. **Magic Hat as the grand finale:**
     - As the **very last step** (before the kids step back to admire/play), one child steps up, reaches high (tip-toeing if needed!) holding the **Magic Top Hat** in both hands, and gently lowers and seats it onto the snowman's head!
  3. **Magical awakening moment:**
     - Add animated head/mouth/eyelid bones (or share `animateSnowmanFace()` mechanics on `Cast 30` in `actors.cpp` & `choreo.cpp`): **before** the Magic Hat touches his head, the snowman's mouth is straight/neutral and head/eyes are completely still; **the moment the Magic Hat seats**, add a subtle golden sparkle puff, his coal mouth curves into a warm joyful smile, his eyes blink open happily, and his head turns/tilts to look fondly at the children!
- **Verification:** Render a complete chronological storyboard strip of Plate 31 (`t = 25..62 s`) verifying: plain snowballs -> arms -> close-up hand-placed decorations -> Magic Hat placed LAST -> snowman awakens with smile, blinks, and head motion.

---

### Item 6.3 — Snowball Fighters Too Small on Plate 26 (`Story::Cutter` Cameo)
- **Source:** `WinterPostcard_Changes2.docx` #2 (`image2.png`): *"The snowball fighters are too small in this scene. They either need to be bigger, or further back."*
- **Root Cause (Verified in `src/motion/upstream/WinterJourney/Cast/snowball_game.hpp:12`):**
  - The cameo table defines Plate 26 (`Story::Cutter`) as:
    `{Story::Cutter, 26, 272, 420, .51f}`
  - At screen row `420` (fairly close to the foreground cutter tracks!), scaling the two children down to **`0.51f` (half-size)** breaks perspective and makes them look like tiny figurines compared to the cutter/trees right beside them (`image2.png`).
- **Required Fix:**
  - In `src/motion/choreo.cpp` (without editing `src/motion/upstream/`), rescale/reposition the Plate 26 `Story::Cutter` snowball cameo actors (Cast models `0`, `1`, and flying snowballs) to true perspective scale (`scale ≈ 0.85–1.0` at their current depth, OR push their court center further back toward the lit spruces at `py ≈ 355–375` where their apparent size matches perspective naturally — ensuring zero overlap with the cutter track or trees).
- **Verification:** Render Plate 26 (`Story::Cutter` with a cameo-triggering seed where `hash(seed ^ (26 * 0x9e3779b9u)) % 4 == 0`) in Storybook & Miniature and verify natural human scale relative to the cutter and trees.

---

## 7. Workstream F — Scene, Architecture, Vehicle & Prop Upgrades

### Item 7.1 — Grand Canyon Scene: Photorealistic Fence, Christmas Tree (Sparkling/Blinking Lights), Presents & Snow
- **Sources:**
  - `WP_Revisions.docx` #11: *"In the grand canyon scene, make the fence, Christmas tree and snow all look more photo realistic. Also make the presents look more photo realistic."*
  - `WinterPostcard_Changes2.docx` #6 (`image6.png`): *"Make the Christmas tree and presents in the grand canyon scene more photo realistic. Make the lights sparkle and blink."*
- **Root Cause (Verified in `src/world/sets.cpp:2500-2538`, `src/world/props.cpp:414-427, 527-533, 560-683`):**
  - Look at `WinterPostcard_Changes2/image6.png`:
    - **Christmas tree (`sets.cpp:2533`):** Uses basic `grandTree()` with smooth glossy cone-tiers, thick uniform rope garlands, static non-blinking `M_LAMP` dots, and a blocky faceted star — instead of a lush, organic pine-bough hero tree with sparkling/blinking `M_BLINKLAMP` lights!
    - **Presents (`props.cpp:527-533`, `presentPile()`):** Plain flat-colored `roundBox` cubes (`M_PAINT`) with simple flat cross-strips and two ellipsoids for a bow — no wrapping-paper texture/patterns, no foil sheen, no sculpted multi-loop ribbon bows or gift tags!
    - **Fence (`props.cpp:414-427`):** Simple smooth vertical boxes and 2 uniform horizontal rails with round snowball caps — lacks authentic weathered Grand Canyon National Park rough-hewn split-rail / stone-pillar rim railing detail, wood knots, hardware, and wind-drifted snow ledges!
    - **Snow (`sets.cpp:2515`):** Smooth low-relief foreground grid without crisp wind-carved rim drifts, snow sparkle/sastrugi micro-relief, or foot-path/rim rock outcrops peeking through near the canyon edge.
- **Required Fix:**
  1. **Photorealistic Christmas tree with sparkling & blinking lights (`sets.cpp` / `props.cpp`):**
     - Build a lush, high-detail conifer tree (multi-layered organic drooping pine boughs/sprays like `elfFir()` combined with rich decorations, or significantly upgraded `heroChristmasTree()`) with varied dark spruce/fir needle clusters, delicate sunset-warm rim-light snow dusting, delicate fine metallic tinsel/beaded garlands (not thick plastic ropes), reflective glass ornaments, a refined glowing sculpted star topper, and abundant **sparkling & blinking `M_BLINKLAMP` fairy lights** (warm white + subtle holiday twinkle).
  2. **Photorealistic presents (`props.cpp` `giftBox()` / `presentPile()`):**
     - Upgrade gift boxes with crisp folded edges, rich festive wrapping-paper patterns/materials (matte kraft/linen, plaid/striped/foil metallic shimmer via shader or procedural vertex/material detail), layered satin/velvet ribbon wraps with realistic multi-loop curled bows + trailing ribbon tails, varied box shapes (tall, wide, cylindrical hatbox, gift bag), and light snow dust on top of outdoor presents!
  3. **Photorealistic Grand Canyon rim fence (`sets.cpp` `case 16:`):**
     - Replace the generic `fence()` with an authentic Grand Canyon South Rim split-rail timber / weathered cedar post-and-rail (or rustic NPS stone-and-timber) guardrail with irregular hand-hewn rails, mortised post joints, weathered bark/grain (`M_BARK`/`M_WOOD`), iron tie bolts, and organic wind-sculpted snow caps & drifts piled against the post bases.
  4. **Photorealistic foreground snow (`sets.cpp` `case 16:`):**
     - Increase foreground rim snow mesh detail with wind-carved drifts around the tree base, presents, and fence posts, subtle red-sandstone rim rocks peeking out along the cliff lip, and crisp sunlit sunset snow glints.
- **Verification:** Render Plate 16 at 3 timestamps (`t = 0, 1.5, 3.0 s`) in Storybook & Miniature confirming sparkling/blinking lights, photorealistic tree needles, realistic wrapped presents, authentic weathered rim fence, and organic snow drifts.

---

### Item 7.2 — Evergreen Express: Visible WP1-Style Cab Engineer & Realistic Train Station Windows
- **Source:** `WP_Revisions.docx` #19 (`image4.png`): *"Add an engineer to the Train. Like the Engineer that was in Winter Postcards 1. The windows in the train station don’t look right. They have logs that go over the windows. Please make the windows look realistic."*
- **Root Causes (Both Verified!):**
  1. **Train Engineer is hidden inside a solid green box (`src/art/actors.cpp:618` vs `village.hpp:203-207`):**
     - Upstream `village.hpp:203-207` **already spawns and animates `DriverActor` (`engineer`)** seated inside the locomotive cab operating the animated brass regulator lever (`loco.pose.bones[1]`), exactly as in Winter Postcards 1!
     - However, `actors.cpp:618` builds the locomotive cab as a **100% solid opaque green `roundBox`** (`{-1.9, 1.85, 0}`, half-extents `{0.75, 0.95, 0.85}`) with NO side window openings — completely sealing the engineer inside solid geometry so the camera cannot see him!
     - Additionally, `DriverActor` (`actors.cpp:153`) wears a navy duffel coat/beanie; for authentic WP1 engineer character, check whether `DriverActor` (or a dedicated engineer outfit on Plate 24) should wear a classic striped railroad engineer cap, bandana/scarf, and warm cab lighting illuminating him clearly!
  2. **Logs cut right across train station windows (`src/world/props.cpp:257-266, 342-349`):**
     - In `building()` (`o.logs = true`, used by Plate 24's Evergreen Station at `sets.cpp:1294`), horizontal wall log cylinders have radius `0.14 m` centered at `z = +d/2`, protruding out to **`z = d/2 + 0.14`**.
     - Window frames (`d/2 + 0.06`), glowing window panes (`d/2 + 0.07`), and muntins (`d/2 + 0.095`) are recessed *behind* `d/2 + 0.14`, so **every horizontal log cylinder runs straight through the middle of every window and door**!
- **Required Fix:**
  1. **Open-windowed Locomotive Cab + Warm Interior Light + WP1 Engineer (`src/art/actors.cpp` `case 0:`):**
     - Rebuild the locomotive cab in `actors.cpp` with **open side cab windows** (lower wainscoting panels below sill height `y ≈ 1.65 m`, sturdy corner & window-frame pillars, brass grab rails, curved cab roof with snow cap, warm glowing firebox/cab interior backdrop) so the seated engineer (`DriverActor`) is clearly visible leaning by the window, pulling the brass regulator lever, and waving/looking ahead!
     - Ensure the engineer wears an unmistakable classic railroad engineer cap & scarf/overalls-jacket look (or check WP1 reference in `C:\temp\ChristmasLantern` if helpful while keeping `Cutter` driver appropriate).
  2. **Realistic recessed windows on log buildings (`src/world/props.cpp` `building()`):**
     - For `o.logs == true`, either split front/side horizontal log segments around every door and window opening (leaving clean architectural rough openings, just like `sets.cpp` does for the Wreath log cabin on Plate 28!) OR frame protruding deep timber window casings (`z = d/2 + 0.15..0.22`) with solid recessed sill, header lintel, vertical jamb trim, multi-pane wooden muntins, warm interior glow, and snow-dusted sills — ensuring **zero log geometry ever intersects any window or door** across Plate 24 Evergreen Station and all other log cabins!
- **Verification:** Render Plate 24 (`Story::Express`) with the locomotive passing center-frame in Storybook & Miniature, plus a close-up of the locomotive cab (verifying the clearly visible engineer) and the log train station windows (verifying zero logs across the glass).

---

### Item 7.3 — Downhill Skiing: Fluttering Scarves & Wind-Flapping Ski Flags
- **Sources:**
  - `WP_Revisions.docx` #12: *"In the skiing scene, add photorealistic scarfs that flutter and flow as they are skiing down the hill"*
  - `WP_Revisions.docx` #23: *"Let the Ski flags realistically flap in the wind."*
- **Root Cause (Verified):**
  1. **Skiers have no animated flowing scarves (`src/art/actors.cpp`, `src/motion/choreo.cpp:890-955`):**
     - Skiers (`Cast 36, 37, 38`) only have static neck-collar wraps (no streaming cloth scarf tails trailing behind them in the downhill slipstream). Note that Ribbon Rink / Shore Skate already supports scarf bones/props (`kShoreScarf` / animated multi-segment cloth), or we can add a dedicated multi-bone skinned trailing scarf prop (`Cast` prop model) attached to each skier's neck (`CHEST`/`HEAD` collar)!
  2. **Static box ski flags (`src/world/sets.cpp:2607-2615`):**
     - All 14 slalom gate flags are baked as rigid static `pole.box(...)` geometry inside the static set mesh — zero wind movement!
- **Required Fix:**
  1. **Photorealistic fluttering skier scarves (`actors.cpp` + `choreo.cpp`):**
     - Build a high-detail woven-knit striped scarf tail mesh (`M_KNIT`, with fringed ends and subtle fabric thickness) skinned across a 6–8 bone chain (or animated cloth prop per skier color).
     - Drive each scarf tail in `performSkiHill()` (`choreo.cpp`) with physically plausible downhill slipstream + turn-inertia wave physics: streaming back opposite the skier's velocity vector, whipping outward on hard carved S-turns, and rippling continuously with multi-frequency travelling cloth waves (`sin(k*s - w*t)`).
  2. **Wind-flapping slalom ski flags (`sets.cpp` + `actors.cpp` + `choreo.cpp`, OR vertex-shader cloth wave in `scene.hlsl`):**
     - Replace the static `pole.box(...)` flags on Plate 32 with subdivided cloth pennant/gate-panel meshes animated dynamically (either via animated multi-bone `Cast` flag actors emitted in `performSkiHill()`, or a clean travelling wind-wave vertex displacement in `scene.hlsl` pinned at the pole edge `u = 0` and flapping freely to `u = 1` with per-gate phase variation and wind gusts).
     - Using animated subdivided cloth flag meshes (e.g., 10×5 grid with hem trim and subtle creases) ensures realistic cloth silhouette, fluttering shadows, and crisp lighting folds in both Storybook & Miniature.
- **Verification:** Render a 4-frame motion sequence of Plate 32 (`Story::SkiHill`) confirming visible trailing/rippling scarves on all 4 skiers and lively asynchronous wind-flapping across all slalom flags.

---

### Item 7.4 — Sledding Hill: Add Real Downhill Slope (Similar to Skiing Hill)
- **Source:** `WP_Revisions.docx` #21: *"Add more slope to the sledding hill, similar to what you did for the skiing hill"*
- **Root Cause (Verified in `src/world/sets.cpp:1304-1334`, `src/motion/upstream/WinterJourney/SledHill/hill.hpp`, `src/world/world.cpp:328-360`):**
  - On Plate 26 (`case 26:`), `H26` keeps the entire foreground sledding area completely **flat (`y ≈ 0`)** (`// The sled lanes and the cutter run on flat snow`), whereas Plate 32 (`Story::SkiHill`) uses a dedicated continuous `skiSlopeY(x, z)` function so both the terrain and skiers visibly pitch and race downhill!
  - Note: Plate 26 is shared by `Story::Sled` and `Story::Cutter`! `setVariant(plate, story)` in `sets.cpp` allows `Story::Sled` to have its own sloped hill set variant without breaking `Story::Cutter`'s level horse-drawn cutter road (or we can check `setVariant(26, story)` right now so `Story::Sled` gets a true scenic downhill slope!).
- **Required Fix:**
  1. Ensure `setVariant(26, story)` distinguishes `Story::Sled` from `Story::Cutter` so the horse cutter still runs on a gentle/level lane while `Story::Sled` gets a true, dramatic downhill sledding hill!
  2. Create a shared `sledSlopeY(x, z)` height function (parallel to `src/motion/ski_hill.hpp`'s `skiSlopeY(x, z)`), tilting the sledding hill cleanly downward along the sleds' travel direction (upper-left high crest -> lower-right snowy runout, with smooth banking and natural hilltop evergreens).
  3. Update `sets.cpp` (`case 26:` when `story == Story::Sled`) to build terrain, lit spruces, and `SledSign` on `sledSlopeY(x, z)`.
  4. Update `choreo.cpp` (post-pass over `sled_hill::perform()` actors — riders, toboggans, towlines, and snow puffs) to elevate every actor onto `sledSlopeY(x, z)` and pitch sleds & riders flush along the exact local slope normal/tangent (matching `performSkiHill`), and update Plate 26's sled track grooves in `world.cpp` to conform directly to `sledSlopeY(x, z)`!
- **Verification:** Render Plate 26 (`Story::Sled`) at multiple points in the sledding run + haul-back (and verify `Story::Cutter` remains unaffected) in Storybook & Miniature, confirming unmistakable downhill slope with flush sled runners and grounded walking boots.

---

### Item 7.5 — Santa's Sleigh: Photorealistic Texture Maps & Detail Upgrade
- **Source:** `WP_Revisions.docx` #22: *"Make santa’s sleigh more photo realistic. It needs some texture maps added to it."*
- **Root Cause (Verified in `src/world/props.cpp:823-850` & `src/art/actors.cpp:278`):**
  - `santaSleigh()` simply calls `cutter(s, rgb(0xa3121b), rgb(0xe0b84a))` (built from basic `roundBox`es with flat solid-red `M_PAINT`, plain `M_GOLD` tubes, and a spherical brown `M_CLOTH` sack) — zero dedicated textures, no carved scrollwork, no quilted leather/velvet seat, no wood-grain panels, no painted gold filigree trim, and no festive brass sleigh bells or lanterns!
- **Required Fix:**
  1. **Generate GIMP 3 photorealistic sleigh texture maps (`tools/gimp/make_textures.py`):**
     - Create at least a rich **lacquered crimson wood & gold-filigree scrollwork sleigh panel** texture (albedo + surface roughness/metallic/bump map, e.g. `sleigh_lacquer_a.jpg` / `_s.jpg`) and optionally **tufted velvet/leather upholstery** or **woven burlap toy-sack** detail, wired through `src/render/textures.cpp`, `src/render/mesh.hpp`, `shaders/scene.hlsl`, `src/player.rc`, and `textures/SOURCES.md` (and verified on macOS/Linux loaders).
  2. **Upgrade `santaSleigh()` geometry (`src/world/props.cpp`):**
     - Sculpt authentic Victorian/classic curved swan-neck sleigh side panels, flared scrolled dashboard, ornate gilded brass runners with decorative scroll struts, tufted burgundy velvet seat & backrest, brass side carriage lanterns (`M_LAMP`), garland trim along the rails, and a rich pleated burlap toy sack overflowing with upgraded wrapped gifts (`giftBox`) and wooden toys!
- **Verification:** Render close-ups of Santa's Sleigh (Plate 5 `Story::Sleigh` and sleigh wipe transition) in Storybook & Miniature confirming crisp visible texture detail, gold filigree highlights, and rich material contrast.

---

## 8. Required Studies Checklist

The user explicitly requested **4 formal studies** before/alongside implementation. Save each under `studies/r1/s14/` (matching the existing `studies/r1/s11/` and `studies/r1/s12/` format):

1. **`studies/r1/s14/yellowstone-frequency-study.md`** (Item 2.5) — Statistical simulation of the 42-card deck, per-scene screen time, time-to-first-appearance, Polar Bear over-representation vs. Yellowstone under-representation, and before/after balancing verification.
2. **`studies/r1/s14/aurora-study.md`** (Item 3.1) — Physical & photographic study of real aurora borealis (magnetic-field-aligned vertical rays, folded curtain draperies, altitude emission spectrum 557.7 nm / 630.0 nm / N₂ pink edge, motion dynamics) -> shader design.
3. **`studies/r1/s14/yeti-arm-motion-study.md`** (Item 4.6) — Kinematic & collision-avoidance study of Yeti star placement around conical fir trees (clearance splines, shoulder/elbow pole vectors, gaze coupling, withdrawal arc).
4. **`studies/r1/s14/horse-anatomy-and-gait-study.md`** (Item 5.2) — Two-part study: (a) photorealistic equine head/neck/throatlatch/mane proportions & hair-layering; (b) 4-beat lateral-sequence equine walk biomechanics (fetlock stance sink, knee/hock flexion, 2x-stride head nod) + adaptation to Arctic caribou/reindeer.

---

## 9. Recommended Implementation Milestones

To keep builds clean, testable, and reviewable, implement in **5 focused milestones**:

- **Milestone 1 — Fast Visual Bug Fixes, Masking & Yellowstone (Items 2.1–2.5):**
  Fix Plate 2 campfire placement + global fire audit, fix Plate 14 lighthouse lantern mask, fix `photoTreeAt` UV wrap + `pine_yosemite_l_m.jpg` horizontal treetop lines, remove Yellowstone tree + restore rich flowing Yellowstone falls & river, run Yellowstone frequency study & rebalance deck.
- **Milestone 2 — Sky, Aurora, Meteors & Water Photorealism (Items 3.1–3.4):**
  Aurora borealis study + volumetric ray-curtain shader overhaul, meteor speed/trail/frequency tuning, Polar Bear ocean-wave reuse on Plate 22 Lake McDonald, and photorealistic flowing river overhaul on Zion Canyon Plates 6–9 & 15.
- **Milestone 3 — Glacier Elves & Yeti Overhaul (Items 4.1–4.6):**
  Fix floating right-side decorations, add readable candy canes & ribbons, fill bare spots, fix elf-leg/light depth interference, decouple elf choreography & add decorative hanging elf coats; add Yeti nose/mouth/blinking eyelids, glowing/fading seated stars, and Yeti arm-motion study + tree-clearance IK fix.
- **Milestone 4 — Character Silhouette, Animals & Story Choreography (Items 5.1–5.3, 6.1–6.3):**
  Fix human sweater drape & rear pelvis ("full diaper") silhouette; Horse anatomy & gait study + implementation (carried forward to caribou/reindeer); Reindeer head tilts/grazing/play; Workshop courier pathing, toy-pickup elf & wheels-first train assembly; Snowman Magic Hat last + hand-placed decorations + awakening; Plate 26 snowball fighters scale fix.
- **Milestone 5 — Hero Scenes, Vehicles & Props Polish (Items 7.1–7.5):**
  Grand Canyon photorealistic fence/tree/blinking lights/presents/snow; Evergreen Express open cab exposing WP1 engineer + recessed log-station windows; Downhill Skiing fluttering scarves & flapping flags; Sledding Hill downhill slope; Santa's Sleigh GIMP texture maps & Victorian geometry upgrade.
- **Final Cross-Platform Gate:**
  Verify `build.cmd Release` (0 warnings, 0 errors), full visual contact sheets in both **Storybook** and **Miniature** modes, and check shader/texture parity for macOS Metal (`tools/macos/build_shaders.py`) and Linux OpenGL 4.5 (`src/linux/`).
