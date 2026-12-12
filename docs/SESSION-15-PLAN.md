# Winter Postcards 2 — Session 15 Revisions & Motion Studies Plan

**Source Reviewed:** `WP_Revisions.docx` (12 revision items, 6 embedded screenshots, including 2 formal motion studies)  
**Repository Baseline:** `BigSamYork/Winter-Postcards-2` (`main` at `a5afdc7`, post-Session 14, Windows DX11 + macOS Metal + Linux OpenGL 4.5)

> **Engineering Conventions**
> - Keep `src/motion/upstream/` untouched where possible; layer 3D choreography overrides, timing re-mapping, and IK/flight/pedestrian refinements in `src/motion/choreo.cpp` (or dedicated headers under `src/motion/`).
> - Keep any shader edits in `shaders/scene.hlsl` compatible across Windows DX11 (`fxc /WX`), macOS Metal (`tools/macos/build_shaders.py` via SPIRV-Cross), and Linux OpenGL 4.5 (`src/linux/renderer_gl.cpp`).
> - Validate every single visual fix with rendered `wp-tool.exe` frames / multi-frame motion strips in both **Storybook (0)** and **Miniature (1)** styles before marking it done.

---

## 1. Master Checklist (12 Items Across 8 Workstreams)

| ID | Workstream / Item | Screenshot | Scope / Plate(s) | Formal Study? | Status |
|---|---|---|---|---|---|
| **1.1** | Realistic Elf & Adult butts/hips ("full diaper" fix; children already look right) | `image1.png`, `image3.png` | `sdf.hpp/cpp`, `characters.cpp` (all Elves & Adults) | No | **Completed & Verified** |
| **1.2** | Smaller alpine lake waves in Glacier Elves decoration scene | `image1.png` | Plate 22 (`sets.cpp`, `scene.hlsl`) | No | **Completed & Verified** |
| **1.3** | Yeti's arm still clips through the tree when hanging the star | `image1.png` | Plates 22, 4, 29 (`choreo.cpp`) | Updated S14 study | **Completed & Verified** |
| **2.1** | Larger Nativity scene on Plate 4 | `image2.png` | Plate 4 (`choreo.cpp`) | No | **Completed & Verified** |
| **2.2** | Banff Avenue street walkers: motion study & fix jerky/abrupt jumps | `image3.png` | Plates 11 & 25 (`choreo.cpp`) | **Yes** (`s15/banff-pedestrian-motion-study.md`) | **Completed & Verified** |
| **3.1** | Grand Canyon Christmas tree matches Elf-decorated tree | `image4.png` | Plate 16 (`glacier.cpp`, `props.cpp`, `sets.cpp`) | No | **Completed & Verified** |
| **3.2** | Santa's Sleigh Christmas tree matches Elf-decorated tree | `image6.png` | Plate 5 (`glacier.cpp`, `props.cpp`, `sets.cpp`) | No | **Completed & Verified** |
| **4.1** | Sled Hill sleds & riders pitched to match downhill slope angle | `image5.png` | Plate 26 (`choreo.cpp`) | No | **Completed & Verified** |
| **5.1** | Evergreen Express Train Station: Elves use ladder to decorate full window perimeters & roof eaves | — | Plate 24 (`choreo.cpp`, `glacier.cpp`, `world.cpp`) | No | **Completed & Verified** |
| **6.1** | Santa's Workshop: Builder elf physically hands finished toy to blue helper elf (no teleport) | — | Plate 33 (`choreo.cpp`) | No | **Completed & Verified** |
| **7.1** | Yellowstone Waterfall & River: tighter top brink mask & river flow following every S-bend | — | Plate 1 (`make_backdrops.py`, `scene.hlsl`, `yellowstone_m.jpg`) | No | **Completed & Verified** |
| **8.1** | Owl flight motion study & realistic flight + visible eyes and beak | — | Plate 14, crossing owls, `WipeKind::Owl` (`characters.cpp`, `choreo.cpp`) | **Yes** (`s15/owl-flight-motion-study.md`) | **Completed & Verified** |

---

## 2. Detailed Engineering Specifications

### Workstream 1 — Character Anatomy, Glacier Lake & Yeti Tree Clearance

#### Item 1.1 — Realistic Elf & Adult Butts / Hips ("Full Diaper" Fix)
- **Feedback:**
  - *"The Elf butts don’t look right. Looks like they have full diapers. Make their buts look more realistic."* (`image1.png`)
  - *"Also, fix their butts."* (`image3.png`, Banff shoppers)
  - *"Overall, most of the adults need a butt/hip adjustment. The childern butts look correct."*
- **Verified Root Cause (`src/art/characters.cpp` + `src/art/sdf.cpp`):**
  - `SdfModel::capsule(a, b, ra, rb, ...)` evaluates `roundCone()`, which appends a **full hemispherical dome of radius `rb`** extending `rb` meters **below** point `b`.
  - **Children** (`Cast 0, 1, 5`) have `o.coatLong = false`, `o.sweater = false`, `isElf = false`, so they only use the compact anatomical pelvis ellipsoid + paired glutes — hence children look natural.
  - **Elves** (`Body::Elf`, `characters.cpp:873-886`) use a flared `tunic` capsule with `rBot = hipW * 1.48f` (~0.21 m): its hemispherical bottom dome hangs **0.21 m below the white fur hem torus (`hemTrim`)**, creating the giant round "diaper" ball seen in `image1.png`.
  - **Adults in sweaters** (`Cast 7` Claudia, `Village 26` Clerk, `Rink 0/2`, etc., `characters.cpp:860-868`) use a `drape` capsule with `botR ≈ 0.18 m`: its hemispherical bottom dome hangs **0.18 m below the ribbed waist hem torus (`rib`)**, seen clearly on the Banff shopper in `image3.png`.
  - **Adults in long coats / robes / dresses / skirts** (`Cast 2` Santa, `Cast 6` Banff plaid overcoat, `Village 27` DriverActor, `Village 28` Guest, `Village 34` PineBuyer, `characters.cpp:917-929`) use an `sk` capsule with `rBot = 0.22–0.27 m`: its giant hemispherical dome protrudes **0.22 m below `bottom`**, creating the exact same bloated rear bulb.
  - Additionally, the adult `ab` torso capsule (`characters.cpp:846`) extends down to `j[PELVIS].y + .06f * hs` with `bellyR = .145f * hs`, pushing extra round mass below `PELVIS`.
- **Implementation Plan:**
  1. Implement **`SdfPrim::Cone` (flat-capped truncated cone / frustum, `sdCappedCone` with small bevel rounding `0.008f`)** in `src/art/sdf.hpp` and `src/art/sdf.cpp` (plus `SdfModel::cone(...)` builder & tight `primBounds`).
  2. In `src/art/characters.cpp`:
     - **Elf tunic (`isElf`):** Replace the `tunic` capsule with a flat-bottomed truncated cone (`m.cone`) ending cleanly AT `bottom` + a coaxial inner hollow cone (`subtract = true`, `r * 0.74f`, starting below `bottom - 0.03f` up to `j[PELVIS].y - 0.04f`) so the flared coat visibly hangs free around the thighs with **zero** dome protruding beneath `hemTrim`.
     - **Knit sweater overhang (`o.sweater`):** Replace `drape` capsule with a flat-bottomed truncated cone (`m.cone`) ending cleanly at `hemY + 0.010f * hs` so the ribbed waist hem (`rib` torus) forms the crisp bottom edge with **zero** bulging hemisphere underneath.
     - **Long coat / robe / dress / skirt (`o.coatLong || Lower::Robe/Dress/Skirt`):** Replace `sk` capsule with a flat-bottomed truncated cone (`m.cone`) + coaxial underside hollow cone (`subtract = true`) so every adult overcoat/parka/robe ends cleanly flat at `bottom` with legs emerging naturally underneath.
     - **Adult pelvis & abdomen (`ab`, `pelvis`, glutes):** Raise `ab` lower endpoint slightly (`j[PELVIS].y + .09f * hs`) and refine adult pelvis/gluteal radii (slightly slimmer posterior Z depth & crisp hip-to-thigh transition matching the children's clean silhouette).
- **Verification:** Render `lineup` (Storybook + Miniature), rear/3/4 crops of Plate 22 Elves (`Story::Elves`), Plate 11 Banff adults & children (`Story::Santa`), Plate 33 Workshop elves, and Plate 26 Sled riders.

---

#### Item 1.2 — Smaller Waves in Glacier Elves Decoration Scene (Plate 22)
- **Feedback:** *"You can also make the waves a bit smaller in the elf decoration scene."* (`image1.png`)
- **Verified Root Cause (`src/world/sets.cpp:1274`, `shaders/scene.hlsl:220,734`):**
  - `sets.cpp:1274` encodes `v.w[2] = 0.44f`, but `shaders/scene.hlsl` ignores the numeric value of `v.bw.z` / `i.flow.z` and hardcodes `float lakeScale = isLake ? 0.68 : 1.0;` in both `VS_Mesh` and `PS_Mesh`, making the alpine lake swells too large and choppy.
- **Implementation Plan:**
  1. In `src/world/sets.cpp` (`case 22`), set `v.w[2] = uint8_t(std::lround(0.24f * 255.f));`.
  2. In `shaders/scene.hlsl` (`VS_Mesh` line 220 & `PS_Mesh` line 734), drive `lakeScale` directly from `v.bw.z` / `i.flow.z` (e.g., `float lakeScale = isLake ? i.flow.z : 1.0;`), increase lake spatial frequency slightly (`1.85` instead of `1.55`), and soften lake chop normal perturbation (`0.085` / `0.060`) & whitecap intensity so Lake McDonald displays smaller, gentle alpine waves with crisp moonlit/aurora reflections while Polar Bear Arctic Ocean (`isLake == false`) remains completely unchanged.
- **Verification:** Render Plate 22 (`Story::Elves`) in Storybook & Miniature and verify smaller, calmer lake swells and clean shoreline foam.

---

#### Item 1.3 — Yeti's Arm Still Clips Through the Tree When Hanging the Star
- **Feedback:** *"The yeti’s arm still goes through the tree when he hangs the star."* (`image1.png`)
- **Verified Root Cause (`src/motion/choreo.cpp:1789-1935`):**
  1. `clearConeW` only clamps the isolated **wrist** and **elbow** points, NEVER checking the **upper-arm (`shoulder -> elbow`)** and **forearm (`elbow -> wrist`)** line segments! Furthermore, `clearConeW` disables clearance completely once `pw.y >= H - 0.10f`, so when the wrist moves inward to the apex (`y = 2.64`), the forearm (`y ≈ 2.15..2.55`) slices straight through the upper fir cone (`R(2.2) ≈ 0.25 m + kTipOut`)!
  2. On Plate 22, the Yeti stands very close to the outer bough tips (`workshop::tree` skirt radius `0.86 + 0.045 = 0.905 m`), and his shoulder is at `y ≈ 1.75 m` — below the crown (`2.64 m`). To reach `crownSocket` without the forearm cutting through the upper fir cone, the Yeti's shoulder must be radially clear AND the hand must arc **outside** the full outer bough envelope (`coneR(y) + kTipOut + armRadius`) until **above** the crown (`y ≥ H + 0.18 m`), then descend vertically onto the leader tip, and withdraw **straight UP-and-OUT** before dropping!
  3. On Plates 4 & 29 (`Case B`), `treeR0` was hardcoded to `0.56f`, which underestimates the actual `litSpruce`/`tree()` foliage radius (`~0.85–1.00 m`).
- **Implementation Plan:**
  1. Render baseline frames across `bt = 172..179` on Plate 22 and `t = 8..12, 22..26` on Plates 4/29 to measure exact penetration points.
  2. Upgrade `polishYetiStarPlacement()` in `src/motion/choreo.cpp`:
     - Enforce minimum Yeti standing distance from the tree axis during star placement (smoothly biasing Yeti world XZ radially outward if closer than `treeR0 + 0.42f * scale`, with zero jump by smoothly blending during the approach/leave window).
     - Add **multi-point segment clearance** (`u = 0.25, 0.50, 0.75` along both `shoulder -> elbow` and `elbow -> wrist`) against the true outer needle envelope (`R0 = 0.96f` on Plate 22, `0.85f` on Plates 4/29) plus full Yeti fur arm radius (`0.22f * scale`).
     - Reshape the 4-phase placement curve into an **over-the-top high arc**:
       - Phase 1 (`lift 0..0.68`): swing wide radially outward (`+0.55 m` outside tree skirt) and climb **above** crown elevation (`y = H + 0.22 m`) while still outside the upper cone!
       - Phase 2 (`lift 0.68..1.0`): glide horizontally **above** the needle tips (`y = H + 0.16..0.10 m`) to align directly over the leader socket, with elbow held high and outward (`y_elbow ≥ H - 0.18 m`) so the forearm approaches from above-and-outside!
       - Phase 3 (`seat`): gentle vertical drop onto the leader socket (`0.10 m`), star snaps cleanly into place.
       - Phase 4 (`release`): lift straight UP-and-OUT first (`release 0..0.45`), clearing the crown before swinging downward completely outside the boughs (`release 0.45..1.0`).
     - Update `studies/r1/s14/yeti-arm-motion-study.md` with the segment-clearance & high-arc findings.
- **Verification:** Render 6-frame contact strips of Yeti star placement on Plate 22 (`Story::Elves`), Plate 4 (`Story::Yeti`), and Plate 29 (`Story::Yeti`) in Storybook & Miniature and confirm ZERO arm/hand/elbow penetration into foliage at every frame.

---

### Workstream 2 — Nativity Scale & Banff Pedestrian Motion Study

#### Item 2.1 — Larger Nativity Scene on Plate 4
- **Feedback:** *"The nativity scene can be larger here:"* (`image2.png`)
- **Verified Root Cause (`src/motion/upstream/WinterJourney/Cast/cast.hpp:143`, `src/motion/choreo.cpp:80,1635`):**
  - Upstream places the Nativity at `cam.ground(879, 542)` with `scale = 0.90f`; `choreo.cpp` shifts `world.z += 0.8f`. As seen in `image2.png`, the entire stable, Holy Family, Magi, sheep, and donkey occupy only a tiny patch at the bottom-center of a vast open snowfield.
- **Implementation Plan:**
  1. In `src/motion/choreo.cpp` (where `s.story == Story::Nativity && s.plate == 4`), apply a clean uniform **tableau rescale around the shelter anchor** (before `polishNativityCast()`):
     - Uniform scale multiplier `kNativityScale = 1.48f` (scaling every Nativity draw's `scale *= kNativityScale` AND its offset from the shelter anchor `world = anchor + (world - anchor) * kNativityScale`, keeping all feet/props at exact `y = 0` ground contact and preserving Mary/Joseph/crib/lantern/Magi hand-to-prop locks!).
     - Shift anchor slightly forward (`kNativityForward = 1.35f`, slight X nudge if needed to center cleanly in front of the snow-laden spruce without cropping the bottom edge or Magi on the left!).
     - Because `polishNativityCast()` reads the shelter's live `center` and `scale` (`Cast 12`), the sheep and walking donkey automatically scale and orbit proportionally!
- **Verification:** Render Plate 4 (`Story::Nativity`) at `t = 2, 10, 20 s` in Storybook & Miniature and confirm generous, well-framed scale, grounded feet, zero bottom-edge clipping, and clean separation from the spruce tree behind the shelter.

---

#### Item 2.2 — Banff Avenue Street Walkers: Formal Motion Study & Smooth Choreography
- **Feedback:** *"The sometimes the motion of the people walking on the street in Banff are jerky, and abruptly move in position along the street. Please do a motion study here, and correct their motion. Also, fix their butts."* (`image3.png`)
- **Verified Root Causes (`src/motion/choreo.cpp:730-920`):**
  1. **6-meter end-of-period teleport:** For all 6 `entersShop` shoppers, at `u = period - ε` the shopper is at `z = zEnd`, and at `u = 0` (`fmod` wrap) they instantaneously teleport ~6 m back to `z = zStart` in full view on the sidewalk!
  2. **Instant `±16 cm` lateral X jump at doorways:** At `u = tDoorArr` (and `tExitEnd`), `x = sidewalkX(zDoor) + .16f * sin(2*pi + hash)` does not equal `sidewalkX(zDoor)` (`sin(hash) != 0`), snapping the shopper sideways in 1 frame.
  3. **Instant `90°` and `180°` yaw snaps:** `yaw` jumps discontinuously by `90°` at `tDoorArr` / `tEnterEnd` / `tExitStart` / `tExitEnd`, and by `180°` at `u = half` for non-entering strollers.
  4. **Foot-IK / gait solver explosion across discontinuities:** `town::walkSole(routeAt, t, ...)` samples `routeAt` at `strike.mark` and `strike.mark + gait.period` (up to `±1.1 s` away from `t`!). Whenever a footstep straddles ANY teleport or snap boundary, one sole stays at `zEnd` while the other leaps 6 m to `zStart`, causing violent mid-stride jerks and leg splits!
  5. **Non-periodic gait phase:** `gait.beat(t, spd)` and `walkSole` must see a strictly **$C^1$-continuous, closed-loop** position & yaw curve across ALL `t ∈ (-∞, +∞)` (zero discontinuities even across `period` wraps!).
- **Implementation Plan:**
  1. Write formal study **`studies/r1/s15/banff-pedestrian-motion-study.md`** documenting:
     - Quantitative discontinuity audit of all 10 Banff shoppers (`max |Δp|`, `max |Δyaw|`, `walkSole` span violations across `t ∈ [0, 60 s]` at `Δt = 0.05 s`).
     - Mathematical design of **$C^1$-continuous closed-loop sidewalk & doorway trajectories**:
       - **Closed-loop round-trip for `entersShop` shoppers:** Start INSIDE the hidden vestibule (`opacity = 0`) -> exit through swinging door onto sidewalk -> stroll smoothly along sidewalk (`zDoor -> zFar`) with smooth bell-enveloped lateral sway (`sin(pi * f)` = 0 at both endpoints!) -> gentle window-shopping pause with smooth gaze turn -> smooth U-turn (`1.4 s` continuous curved turnaround arc!) -> stroll back (`zFar -> zDoor`) -> smooth curved `90°` turn-in (`0.9 s` fillet arc) into the open swinging doorway -> enter vestibule & fade cleanly ONLY while hidden inside the vestibule (`x > 8.85 m`)! Because the loop starts and ends at the exact same hidden vestibule point with `v = 0`, **wrapping `u` across `period` has ZERO position jump, ZERO yaw jump, and ZERO `walkSole` artifact!**
       - **Closed-loop figure-8 / rounded-oval stroll for sidewalk strollers (`!entersShop`):** Continuous smooth oval/capsule loop along the sidewalk with rounded U-turn arcs (`radius = 0.35 m`, `1.6 s` turn duration) and smooth tangent-derived yaw (`atan2(dx, dz)` filtered over velocity with smooth hold-yaw during window-shopping pauses)!
       - **Zero overlap with upstream cast:** Check `Story::Santa`, `Story::Gifts`, `Story::Lantern`, `Story::Market` lanes so Banff shoppers never clip into Santa or upstream walkers.
  2. Implement the new $C^1$-continuous Banff shopper engine in `src/motion/choreo.cpp` (`addTownShoppers`).
  3. Run a numerical C1-continuity verifier (check `max |p(t+dt)-p(t)|/dt < 1.8 m/s` and `max |Δyaw|/dt < 2.6 rad/s` across `t ∈ [0, 120 s]` for all 10 shoppers!) AND render dense `0.4 s` visual motion strips of Plate 11 & Plate 25.

---

### Workstream 3 — Unified Elf-Decorated Hero Christmas Trees (Grand Canyon & Santa's Sleigh)

#### Items 3.1 & 3.2 — Grand Canyon (Plate 16) & Santa's Sleigh (Plate 5) Christmas Trees Match the Elf-Decorated Tree
- **Feedback:**
  - *"Have the tree in the grand canyon look like the same tree that the Elf’s decorated."* (`image4.png`, Plate 16)
  - *"Have the tree here look more like one of the ones the elves decorated:"* (`image6.png`, Plate 5)
- **Verified Root Cause (`src/world/sets.cpp:2207,2610`, `src/world/props.cpp:804`, `src/world/glacier.cpp`):**
  - Plate 16 uses `heroChristmasTree()` (`grandTreeImpl` mode 1) and Plate 5 uses `grandTree()` (`grandTreeImpl` mode 0) — both built from chunky stacked pine cones with thick coiled red/yellow/white garland tubes and heavy snow blobs, visually distinct from the iconic Glacier Elves tree (`image1.png`).
  - The Glacier Elves tree (`src/world/glacier.cpp`) has:
    - Lush `elfFir` geometry built from individual drooping **fishbone needle sprays** with dark evergreen needles + subtle silver frost/snow accents over a shadowed inner core,
    - **3D sculpted crimson & gold velvet bows** with hanging ribbon tails (`bowMesh`),
    - **Bold striped red-and-white candy canes** (`caneMesh`),
    - **Slim draped crimson ribbon festoons** (`ribbonMesh`),
    - **Metallic glass baubles** (cobalt, silver, plum, emerald, crimson, gold) & **golden jingle bells** (`bellMesh`),
    - **Delicate warm-gold (and blinking festive jewel) fairy lights** nestled along the outer bough tips,
    - **Glowing 5-point golden crown star** seated atop the leader shoot.
- **Implementation Plan:**
  1. Add a shared builder `MeshData elfDecoratedTree(Style s, uint32_t seed, float H, std::vector<LightOut>* lights, const M4* place, bool blinkLights = true)` in `src/world/glacier.cpp` (declared in `glacier.hpp`), reusing the exact `elfFir`, `bowMesh`, `caneMesh`, `bellMesh`, `glassMesh`, slim draped crimson ribbon swags, delicate twinkling/blinking fairy bulbs (`M_BLINKLAMP` / `M_LAMP`), and sculpted glowing 5-point golden star topper, scaled cleanly to any target height `H` (e.g. `2.95 m` on Plate 16, `3.2 m` on Plate 5)!
  2. Replace `heroChristmasTree` on **Plate 16 (`sets.cpp`, Grand Canyon)** and `grandTree` on **Plate 5 (`sets.cpp`, Santa's Sleigh overlook)** with `elfDecoratedTree(...)` (keeping Plate 16's luxury present pile, weathered split-rail rim fence, snow drifts, and sandstone rim boulders intact, and preserving Plate 5's dramatic night lighting & Sleigh composition!).
- **Verification:** Render Plate 16 (`Story::Quiet`) and Plate 5 (`Story::Sleigh` & `Story::Quiet`) side-by-side with Plate 22 (`Story::Elves`) in Storybook & Miniature to confirm immediate family resemblance.

---

### Workstream 4 — Sledding Hill Slope Alignment (Plate 26)

#### Item 4.1 — Sled & Rider Pitch Matching the Downhill Hill Slope
- **Feedback:** *"The angle of the sleds now need to match the changed angle of the hill. i.e. it looks like the front of the sled is levitating, and the back of the sled is burried under the snow:"* (`image5.png`)
- **Verified Root Cause (`src/motion/choreo.cpp:2208-2222`, `src/motion/upstream/WinterJourney/SledHill/hill.hpp:169`):**
  1. `choreo.cpp:2214` checked `d.group == Group::Cast && d.model == 15`, which is **NEVER TRUE**! Upstream `hill.hpp:169` emits the toboggans as **`Group::Village`, model `11` (`village_art::Toboggan`)**! So sleds were never pitched at all.
  2. `hill.hpp:169` passes `b.yaw - pi * .5f` to `Toboggan`, which means the `Toboggan` mesh in `actors.cpp` has its curled front oriented along **`+x`** (let's confirm exact mesh orientation in `actors.cpp` before coding!), so pitching the toboggan nose-down along the downhill slope requires rotating around its local lateral axis (`rz` or `rx` matching its true mesh forward axis!).
  3. The **seated riders** (`passenger` on the rear sled, and `foreground` while `aboard > 0` on the front sled) plus the **tow cords (`va::Cord`)** must also track the pitched sled deck:
     - When the sled tilts nose-down by `slopePitch` around its center `at`, a rider seated behind center (`seat.z = -0.265 m`) sits slightly **higher** (`-seat.z * sin(slopePitch)`), their boots forward on the deck sit slightly **lower**, and their torso/pelvis tilts naturally with the sled (`slopePitch * aboard`)!
     - Any tow-cord segment connecting hand to bow/cleat must use the exact elevated+pitched world endpoints so ropes never detach or sink into snow.
- **Implementation Plan:**
  1. Verify `Village` model `11` (`Toboggan`) local axes in `src/art/actors.cpp`.
  2. In `src/motion/choreo.cpp` (`s.plate == 26 && s.story == Story::Sled`):
     - Compute exact downhill slope angle `slopePitch = atan2(dy, ds)` along each sled's forward travel direction (`fwd` from `sled_hill::front` / `rear` frame).
     - Apply exact pitch rotation + small `0.015 m` vertical ground-contact calibration to both `Group::Village / va::Toboggan` draws so both front & rear runners rest flush along the snow track from tail to upturned curl!
     - Elevate and gently pitch the seated riders (scaled by `aboard` for the foreground rider so walking/boarding stays upright!) and adjust `va::Cord` endpoints to match the pitched sled bow/cleat & rider mittens.
- **Verification:** Render Plate 26 (`Story::Sled`) at multiple moments (`t = 2, 5, 7.5, 11, 18 s`) with zoomed crops of both foreground and background sleds in Storybook & Miniature.

---

### Workstream 5 — Evergreen Express Train Station Decoration (Plate 24)

#### Item 5.1 — Elves Decorate Full Window Perimeters & Roof Eaves Using a Ladder
- **Feedback:** *"Have the Elves decorate more of the train station. You can have them use the ladder, like they did on the tree. Have them decorate the full perimeter of the windows and the roof eves"*
- **Current State (`src/motion/upstream/WinterJourney/Depot/performance.hpp`, `src/world/sets.cpp:1298`):**
  - Currently on Plate 24 (`Story::Express`), `depot::perform` only hangs one short 1.68 m waist-height light strand (`y = 1.07 m`) across part of the left wall and 4 glass ornaments (`y = 1.08 m`) on the right — leaving the entire log station roof eaves and all front window perimeters completely undecorated, with both elves standing only on the ground.
  - Exact station geometry (`sets.cpp:1302`, `props.cpp:252`):
    - Station transform: `origin = {-0.9f, 0, -22.6f}`, `yaw = -0.52f`, `w = 9.0 m`, `d = 5.0 m`, `h = 3.2 m` (`logs = true`, `porch = true`).
    - Front log wall: local `z = +2.50 m` (casing outer face `z ≈ +2.68 m`).
    - Front windows (`nw = int(9 / 2.6) = 3`): left window at `x = -3.0 m`, right window at `x = +3.0 m` (center `x = 0` skipped due to door), center `y = 1.40 m`, casing perimeter `x ± 0.54 m`, `y ∈ [0.84, 1.98] m`!
    - Roof front eave: `x ∈ [-4.95, +4.95] m`, `y ≈ 3.12 m`, `z ≈ +2.92 m` (plus porch eave if present — verify exact porch coordinates in `props.cpp`!).
- **Implementation Plan:**
  1. Keep `src/motion/upstream/WinterJourney/Depot/performance.hpp` untouched; add a rich `enhanceDepotDecoration(const Scene& s, std::vector<Draw>& out)` choreography layer in `src/motion/choreo.cpp` (or replace the Plate 24 elf crew pass cleanly in `choreo.cpp`) that uses:
     - **Wooden Ladder (`Workshop` model `2`, bone `1` — the exact same ladder mesh from Glacier Elves!):** Positioned leaning cleanly from the snow platform (`z_foot ≈ +3.85 m`) up to the front roof eave (`y ≈ 3.10 m, z_top ≈ +2.92 m`), smoothly carried/repositioned by the elves across 3 roof-eave stations (west eave -> center eave -> east eave) just like on the Glacier tree!
     - **Elf 0 (Ladder Electrician):** Climbs the wooden ladder rung-by-rung with realistic foot-on-rung & hand-on-rail IK, strings a continuous warm-gold + festive red/green **roof eave light strand + evergreen garland swags & bows** across the **ENTIRE 9.9 m front roof eave** (west corner to east corner), then descends and steps over to help finish!
     - **Elf 1 (Window Decorator):** Works across **BOTH front windows** (left window at `x = -3.0 m`, right window at `x = +3.0 m`, plus doorway transom/porch posts!), stringing glowing Christmas lights cleanly around the **FULL 4-sided perimeter (top, right, bottom, left)** of EVERY front window — reaching up with realistic arm IK (and stepping onto a step/ladder reach for the top headers!) while placing festive corner bows & evergreen trim!
     - **Progressive Live Light Strands (`World::compose` / `ChoreoOut`):** Add a lightweight `DepotDecor` descriptor (or emit dynamic lit bulb/wire/garland/bow instances via `World::compose`) driven directly by `s.time` so viewers watch the eave lights and full-perimeter window lights progressively drape and illuminate from the elves' hands as they work!
- **Verification:** Render Plate 24 (`Story::Express`) at `t = 4, 12, 22, 32, 42 s` in Storybook & Miniature showing elves climbing the ladder against the station, full roof-eave lights & garland, and full 4-sided lit window perimeters.

---

### Workstream 6 — Santa's Workshop Physical Toy Handoff (Plate 33)

#### Item 6.1 — Builder Elf Hands Finished Toy to Blue Helper Elf (Zero Teleport)
- **Feedback:** *"In the elf workshop, the elf building the toy needs to hand it to the person (in blue) carrying the toy away. Right now it just teleports to the helper."*
- **Verified Root Cause (`src/motion/choreo.cpp:1185-1365`):**
  - At `ct0 = 6.2f` (Rocking Horse on Right Bench) and `ct0 = 18.0f` (Wooden Train on Left Bench), `elf2CarryKind` flips in 1 frame from `0` to `2`/`3`, hiding the toy on the bench (`asmBase`) and spawning it `0.50 m` away in Elf 2's hands (`elf2CarryPos`), while the Builder Elf never lifts or hands it across the table.
- **Implementation Plan:**
  1. Redesign both bench handoffs in `performWorkshop()` (`src/motion/choreo.cpp`) with a **continuous 3-beat physical pass** (total `~2.4 s` per handoff):
     - **Beat 1 — Builder Grasp & Extend (`0.0..0.9 s`):** As Elf 2 (blue coat) arrives at the exact front-center mark of the bench (`pLeftFront` / `pRightFront`) facing the builder across the table, the Builder Elf grasps the finished toy with both hands, lifts it cleanly off `asmBase` (`+0.24 m` lift), leans forward over the bench, and extends both arms forward to the shared midpoint **`handoffW`** right above the front edge of the bench! Meanwhile Elf 2 leans in and reaches both hands forward toward `handoffW`.
     - **Beat 2 — Shared-Hands Contact & Release (`0.9..1.5 s`):** Both elves' hands meet on the toy at `handoffW` (Builder's hands on the rear/sides, Helper's hands gripping underneath/front); the toy remains stationary at `handoffW` while Builder nods happily and smoothly retracts hands back as Helper takes full weight.
     - **Beat 3 — Helper Pull-In & Walk to Sack (`1.5..2.4 s+`):** Helper smoothly draws the toy from `handoffW` into her chest carry position (`elf2CarryPos`) as she turns away along the open front aisle to Santa's sack, while Builder waves cheerfully!
  2. Apply identically to **BOTH** the Left Bench Wooden Train (`Elf 0 -> Elf 2`, `ct0 ∈ [17.0, 19.6]`) and the Right Bench Rocking Horse (`Elf 1 -> Elf 2`, `ct0 ∈ [5.0, 7.6]`), verifying ZERO position discontinuity (`|Δpos| < 0.01 m/frame`) at every handoff transition!
- **Verification:** Render tight `0.4 s` frame strips of Plate 33 (`Story::Workshop`) across both handoff windows in Storybook & Miniature confirming smooth, unmistakable hand-to-hand toy transfer.

---

### Workstream 7 — Yellowstone Waterfall Brink & Curved River Flow (Plate 1)

#### Item 7.1 — Tighter Waterfall Top Mask & S-Bend Curved River Flow
- **Feedback:** *"The yellowstone waterfall is getting better, but it is still not quite right. Too much area at the top is going over the falls. The water in the river needs to go around the bends of the river."*
- **Verified Root Cause (`tools/make_backdrops.py:35-40`, `shaders/scene.hlsl:1422-1479`, verified on `yellowstone_mask_overlay.png`):**
  1. **Waterfall top mask too large:** Polygon #2 `[(1965, 864), (2125, 858), (2118, 896), (1945, 902)]` covered the stationary cliff snowbank and horizontal upper approach river above the brink (`y = 572..602` in 2560x1200) and polygon #1 spilled onto stationary side rock/ice columns (`x < 1310` and `x > 1372` at the lip), dragging stationary rock/snow straight downward over the falls!
  2. **River ignores the S-bends:** `scene.hlsl:1423` used a near-straight `bendX = lerp(-0.62, -0.24, ...)` that cuts diagonally straight across the river's real 3-bend S-curve (`SW` out of plunge pool -> `W/SW` around snow spit -> `SE` curving through wide lower pool -> `SW` down the bottom rapids!), and the `river` mask polygon spilled onto the stationary bottom-left white snow/ice shelf.
- **Implementation Plan:**
  1. **Mask refinement (`tools/make_backdrops.py`):**
     - Remove falls polygon #2 completely; re-trace falls polygon #1 tightly to the true active falling water curtain starting right at the narrow brink lip (`s1972..2052, s904`) and staying strictly inside the frozen side ice curtains down to the plunge pool (`s1390`).
     - Re-trace the `river` polygon tightly to the dark open-water channel along all 3 S-bends, carving out the stationary snow spit and the bottom-left white shore-ice shelf (`x < 1075, y > 1090`).
     - Regenerate `textures/backdrops/yellowstone_m.jpg` and inspect the new overlay image before building!
  2. **Curvilinear S-Bend River Shader (`shaders/scene.hlsl`, `PS_Sky`):**
     - Define an exact piecewise-smooth river centerline `riverCenterX(y)` in normalized `uv` space (`[0..1]`) fitted directly to the measured channel center coordinates of `yellowstone_c.jpg`:
       - Plunge pool exit `(0.495, 0.775)` -> Bend 1 `(0.472, 0.820)` -> Bend 2 outer left `(0.436, 0.875)` -> Bend 2 right hook `(0.453, 0.928)` -> Lower rapids `(0.422, 0.995)`.
     - Compute exact local centerline tangent `T(uv.y) = normalize(float2(dx_c/dy, 1.0))` and curvilinear channel coordinates `(acrossR, alongR)` where `acrossR = (uv.x - x_c(uv.y)) * T.y` and `alongR` integrates arc length along the curved centerline!
     - Advect `backdropFlow3` along the **curved centerline** (evaluating `T(uv.y)` along a 2-step RK2 curved backtrack so water parcels literally follow the bends rather than cutting across banks!), and drive all `fbm2` / `T_WATER` ripples, foam ribbons, and glints in `(acrossR, alongR - speed * t)`!
     - Gently ramp waterfall advection amplitude from `0.35 -> 1.0` over the first `2%` below the brink lip (`cuv.y = 0.502..0.525`) so the brink transition looks like water naturally accelerating over the rock crest rather than tearing the cliff above it.
- **Verification:** Visually inspect new `yellowstone_mask_overlay_v2.png`, rebuild `WinterPostcards.exe` (re-embedding `yellowstone_m.jpg`), and render a 6-frame `0.35 s` motion strip of Plate 1 (full + zoomed falls/river crops) in Storybook & Miniature.

---

### Workstream 8 — Owl Flight Motion Study & Anatomy (Eyes + Beak)

#### Item 8.1 — Formal Owl Flight Study, Realistic Flight Kinematics & Prominent Eyes + Beak
- **Feedback:** *"The owl does not fly correctly. He flaps too much for how much he moves forward. Do a motion study on the flight of owls . Also give him eyes and a beak."*
- **Verified Root Causes:**
  1. **Buried Eyes & Beak (`src/art/characters.cpp:1844,1861-1868`):**
     - In Storybook mode (`K.story == true`), the owl's head ellipsoid has `z` radius `0.08 * 1.15 = 0.092 m` (plus SDF blend margin!).
     - The eyes were placed at `z = hc.z + 0.070` (`r_z = 0.009` -> max `z = 0.079`) and the beak at `z = hc.z + 0.075` — **completely buried INSIDE the white head mesh (`z = 0.092`)!**
  2. **Frantic, low-advance-ratio flapping (`src/motion/upstream/WinterJourney/Wildlife/wildlife.hpp:570-634`, `src/motion/choreo.cpp:2225,2437`):**
     - Upstream flaps at **`2.18 Hz`** continuously for 50%–55% of the orbit while moving forward at only **`~0.6–1.5 m/s`** (Plate 14's `ray * 0.42f` cuts apparent speed down to `~0.6 m/s`, producing **~3.6 flaps per meter of travel** — frantic hummingbird/pigeon flapping instead of a silent, majestic Snowy Owl!).
     - Wings use symmetric pure-sine flapping (`sin(2*pi*2.18*t)`) with no wrist tuck on the upstroke, no body heave response, and no long silent glides.
     - `WipeKind::Owl` (`choreo.cpp:2437`) also flaps continuously at `2.15 Hz` with zero glide.
- **Implementation Plan:**
  1. Write formal biomechanical study **`studies/r1/s15/owl-flight-motion-study.md`** covering:
     - Snowy Owl (*Bubo scandiacus*) wing morphology (1.45–1.55 m wingspan, low wing loading ~3.2 kg/m², broad slotted primaries).
     - Natural flight parameters: **1.15–1.35 Hz** deep rowing wingbeats, **2–4 measured beats** followed by **long effortless glides (3.0–5.5 s, ~65–72% glide duty)**, high advance ratio (**~3.5–4.5 m forward per wingbeat**).
     - Wing stroke kinematics: broad, fully extended **power downstroke** (sweeping down & slightly forward, slight pronation), compact **recovery upstroke** (wrist flexes/tucks inward & slightly back to minimize negative lift), subtle counter-phased **torso heave**, and **gyro-stabilized level head** looking purposefully along the flight path!
  2. **Owl Anatomy (`src/art/characters.cpp`, `Beast::Owl`):**
     - Compute exact head front surface `hr = V3{.088f, .082f, .084f} * (K.story ? 1.15f : 1.f)` and place facial features cleanly **proud of `hc + {0, 0, hr.z}`**:
       - Sculpted dark-rimmed **facial disc** contour around the eyes (`paintOnly` / subtle feather brow ridge),
       - Large, vivid **golden-amber owl eyes** (`r = .021f * k`, dark eye-ring rim, crisp glossy black pupil + bright white specular catchlight),
       - Prominent, sharply sculpted **hooked dark raptor beak** protruding cleanly forward-and-downward between and just below the eyes (`z = hr.z * 0.96..1.32`), plus dark-tipped primary flight feathers & subtle breast barring.
  3. **Owl Flight Kinematics (`src/motion/choreo.cpp`):**
     - Add `polishOwlFlight()` overriding `Snowy` (`Group::Wildlife`, model `5`) flight across Plate 14 (`Story::Owl`), all sky-crossing owl visits, and `WipeKind::Owl`:
       - Increase visual forward travel speed along a broader, sweeping flight path (reducing Plate 14's speed-shrinking `0.42f` compression or accelerating orbital/crossing ground speed so the owl genuinely **covers 3.5–4.5 m per wingbeat**!).
       - Replace `2.18 Hz` continuous sine flapping with **1.25 Hz** asymmetric rowing bursts (**3 slow, deep beats -> 4.2 s silent outstretched dihedral glide**), wrist-tucked recovery upstroke, counter-phased vertical heave, tail pitch trim, and steady gyro-stabilized head!
       - Update `WipeKind::Owl` (`choreo.cpp:2437`) with 2 slow, powerful wingbeats transitioning into a graceful sweeping glide across the frame.
- **Verification:** Render close-up Owl head/body portrait (Storybook + Miniature) proving bold golden eyes & hooked beak, plus a 10-frame `0.4 s` flight strip on Plate 14 (`Story::Owl`) and `WipeKind::Owl` proving slow, majestic flap-and-glide forward travel.

---

## 3. Execution Order & Verification Strategy

1. **Phase 1 — Formal Studies First (Items 2.2 & 8.1):** Write `studies/r1/s15/banff-pedestrian-motion-study.md` and `studies/r1/s15/owl-flight-motion-study.md` (and update `yeti-arm-motion-study.md` after baseline Yeti render check).
2. **Phase 2 — Character & Anatomy Fixes (Items 1.1 & 8.1 mesh):** Implement `SdfPrim::Cone` (`sdCappedCone`), fix all Elf & Adult butts/hips/hems, and give Owl prominent eyes & hooked beak.
3. **Phase 3 — Trees, Lake Waves & Yellowstone Backdrop (Items 1.2, 3.1, 3.2, 7.1):** Build `elfDecoratedTree()` for Plate 16 & Plate 5, tune Glacier lake wave scale, refine Yellowstone falls/river masks (`make_backdrops.py`) & implement curvilinear S-bend river flow in `shaders/scene.hlsl`.
4. **Phase 4 — Choreography & Motion Overhauls (Items 1.3, 2.1, 2.2, 4.1, 5.1, 6.1, 8.1 flight):**
   - Yeti arm segment-clearance & high-arc star placement (Plates 22, 4, 29),
   - Larger Plate 4 Nativity tableau,
   - $C^1$-continuous Banff Avenue shoppers (Plates 11 & 25),
   - Sled Hill toboggan & rider slope pitch alignment (Plate 26),
   - Evergreen Express ladder + full window perimeter & roof eave elf decorating (Plate 24),
   - Santa's Workshop two-elf physical toy handoff (Plate 33),
   - Realistic Snowy Owl flap-and-glide flight (Plate 14, crossings, `WipeKind::Owl`).
5. **Phase 5 — Full Build, Cross-Platform Shader Check & Visual Validation:**
   - Rebuild `WinterPostcards.exe` + `wp-tool.exe` via `build.cmd Release` (zero warnings/errors on `fxc /WX`).
   - Render verification shots & multi-frame motion strips for EVERY SINGLE ONE of the 12 items in both Storybook (0) and Miniature (1) styles and inspect every rendered image directly.
   - Update this plan's status table and commit cleanly once verified.
