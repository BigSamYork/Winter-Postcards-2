# Changelog

## 2.0.0-r1 (in progress)

### Session 21: whale V-spout & tail dive fix, and biomechanical adult walking gait
- **Arctic Shore whale tail dive, waggle & V-spout fountain (`src/world/whale.cpp`):**
  - Replaced the single-joint `ph[8] -= flukeUp` dorsal kink (which bent the flukes sharply forward toward the head during the dive) with a smooth whole-body seesaw dive roll (`-81 deg`, nose leading peduncle so the tail stays straight or gently arched backward as it rises `~1.9 m` clear of the water) plus a smooth 2-3 stroke swimming tail waggle and subtle axial fluke shimmer as the flukes slip vertically into the sea.
  - Rebuilt the whale's blow & water fountain with authentic paired Bowhead V-spout blowholes (`~18 deg` outward V-divergence), an explosive-chuff exhalation pressure envelope, a pressurized blowhole splash collar, aerodynamic-drag ballistic water jets that atomize at the crown and splash into expanding white foam rings on the sea, and cylindrical/Gaussian billowing condensing Arctic vapor clouds with sunlit rim scattering and cool core self-shadowing.
- **Adult walking motion study & biomechanical leg solver (`studies/r1/s21/adult-walking-motion-study.md`, `cast.hpp`, `walk_style.hpp`, `parcel_visit.hpp`, `village31.hpp`, `hill.hpp`, `village.hpp`, `fair_visit.hpp`, `gait.hpp`, `choreo.cpp`):**
  - Identified that adult walkers inherited six skating/skiing assumptions from the shared `RibbonRink` A-pose rig (wide `±17-22 cm` bind splay, `±10-14 cm` straddle foot marks, outward `±0.08` knee poles, `0.990` leg clamp forcing `>= 16.2 deg` permanent knee bend, flat `Rot{}` stance boots with zero trailing heel-off causing `36-40 deg` double-support lunges, and `3.4-4.5 cm` flat swing glides limiting swing knees to `40.7 deg`), while leaving skating and skiing untouched.
  - Added a dedicated 4-phase adult walking foot & leg solver (`Cast::Rig::walkFoot` + `village_pose::walking`) featuring narrow natural walking step width (`±7.2-8.0 cm`) under the hips, sagittal knee tracking with `3 deg` toe-out, un-splayed standing leg-length compensation (`0.9982` reach), `-15.5 deg` toes-up heel strike around the heel, rock-solid flat mid-stance, `+28.6 deg` forefoot heel-off push-off, and `~66 deg` (p95) swing-phase knee flexion. Across `58,105` adult samples (`wp-tool gait`), median stance knee flexion improved from `17.9 deg` (`37 deg` originally) to `8.6 deg` (`5.2% > 25 deg`, down from `31.1%`), swing knee p95 rose from `40.7 deg` to `66.3 deg`, and planted-sole slip stayed at `1.5-5.7 mm` p99 with `0.0 cm` ground penetration.

### Session 20: animation, lighting, Ultra-High detail & scene rotation fixes
- **Santa's Workshop (`actors.cpp`, `choreo.cpp`):** re-oriented the wooden mallet head (`Cast` `42`) along the wrist swing axis so Elf 0 hammers squarely onto the toy locomotive chassis, boiler, cab roof, and smokestack; routed Elf 2 along a clear front aisle and Santa along the mid-back corridor (`z = -7.12`) eliminating left-side vise/Santa collisions; rebuilt `Cast` `43` in-frame as an open plush velvet Santa toy bag where Elf 2 lowers each finished toy inside.
- **Yeti arm IK & snow footprints (`choreo.cpp`, `characters.cpp`, `sets.cpp`, `world.cpp`):** C2-continuous Yeti arm IK across `Story::Elves`, `Story::Yeti`, and `Guest::Yeti` with anatomical hominid elbow poles (backward-downward while carrying stars, downward-outward when reaching overhead) and smooth clavicle fur bridging; exact `SetData::sampleGround` terrain heightfield and corrected limb bind points (`bones[5]`/`bones[8]` on Yeti, boot centers, bear paws, and horse/ungulate hooves) so Ultra-High snow footprints align across all cast and wildlife.
- **Cameo / pop-up scale (`wildlife.hpp`, `village.hpp`, `choreo.cpp`):** restored true life-size 3D perspective scale for Quiet/crossing polar bears and wildlife, guest cutters and sleds, and guest Nativity/Elves vignettes.
- **Ribbon Rink city plaza & Ultra-High architecture (`rink_layout.hpp`, `props.cpp`, `sets.cpp`, `choreo.cpp`):** added rink-board spectators tracking and cheering the skaters, vendors inside all 7 market stalls selling holiday bags across the counter to customers, and closed-loop street pedestrians; added Ultra-High (`Quality::High`) multi-story city facades (awnings, quoins, mullioned/arched windows, Juliet balconies, mansard dormers, pediments, chimneys) and detailed Christkindlmarkt stalls.
- **Full-deck non-repeating scene rotation (`show.hpp`, `show.cpp`, `player*.cpp`):** `JourneyClock::cue` swaps rather than drops non-matching settings and `Route` optimizes each 41-card round with 2-opt spacing so all 41 scenes play before any scene repeats (with cross-launch unseen-scene persistence).
- **Low-fidelity Banff brightness (`sets.cpp`, `world.cpp`):** boosted Low-fidelity sky/ground ambient, moonlight fill, rim light, exposure, and street-level light priority on Plates 11 & 25 so pedestrians read clearly.
- **Reindeer tails & Christmas collars (`characters.cpp`, `actors.cpp`, `choreo.cpp`):** sculpted visible fluffy caribou tails with lively wagging across meadow, sleigh, and wipe reindeer, plus alternating Christmas-red and holly-green jingle-bell collars on all reindeer.
- **Meteor taper & Ultra-High sparks (`world.cpp`, `shaders/scene.hlsl`):** replaced the chord cutoff with great-circle arc coordinates and feathered teardrop tapers, plus a 2-layer lingering spark trail (`~2.4–4.9 s`) on Ultra-High.
- **Sled tracks, connected rails & Ultra-High sleds (`props.cpp`, `actors.cpp`, `world.cpp`):** connected toboggan side rails to the deck with turned stanchions, brass collars, knees, and cross-cleats; extended cutter stanchions into the hull; added Ultra-High cushions, straps, rivets, filigree, lap robes, and carriage lamps; and added `World::SledTrackState` carving snow tracks behind all moving sleds and cutters.
- **Evergreen Express coal car & smoke (`actors.cpp`, `village.hpp`, `world.cpp`):** removed duplicate static black wheels from the coal tender and excursion coaches (keeping only the spinning red spoked `TruckWheel`s), changed locomotive smoke to deep coal black, and extended smoke plume lifetime to `8.4 s`.
- **Clean cast faces (`characters.cpp`, `actors.cpp`):** raised/tilted hat crowns (`Beanie`, `Bobble`, `Santa`, `Elf`, `Turban`), recessed internal hair caps, and disabled `skiGoggles` so dark geometry never protrudes across eyes like a mask.
- **Glacier Elves backlit rippling water, conversing Wise Men & 100% reflective lake ice (`sets.cpp`, `shaders/scene.hlsl`, `choreo.cpp`):** added silvery-blue rear horizon/lake sheen lighting and crisper open-water wind ripples on Plate 22 (and Plate 20 `Quiet`); choreographed the three Wise Men to pivot inward together to converse and gesture before returning to gaze at the infant; and replaced matte `M_SNOW` islands on Plate 20 `ShoreSkate` with continuous reflective `M_ICE`.

### Session 19: Christmas postcard icon & 24 fps Low-fidelity cutoff
- **Christmas winter postcard icon (`tools/make_icon.py`, `src/icon.ico`, `textures/icon.png`, `src/player.rc`):**
  - Multi-resolution Windows `.ico` (`16, 24, 32, 48, 64, 128` 32-bit BGRA DIB + `256` RGBA PNG) embedded as resource
    ID `1` and loaded via `WNDCLASSEXW` (`hIcon` + `hIconSm` at system DPI metrics), plus a `512 × 512` `textures/icon.png`
    bundled into macOS `AppIcon.icns` and Linux `icon.png`. Features a candy-striped cream & gold-framed holiday
    postcard with an aurora night sky, snow-draped hills, warm-lit timber cabin, star-topped decorated Christmas fir,
    and corner holly sprig (size-adapted so `16 × 16`–`24 × 24` taskbar/list icons stay crisp).
- **24 fps Low-fidelity threshold (`player_main.cpp`, `tool_main.cpp`):** the startup Ribbon Rink hardware benchmark
  only switches to **Low** fidelity when hardware cannot sustain at least **24 fps** (`> 41.67 ms`, or on software WARP),
  keeping `24–90 fps` systems on **Medium** fidelity and `>= 90 fps` (`<= 11.0 ms`) systems on **High** fidelity.

### Session 18: automatic performance switch & fidelity tiers
- **Automatic startup performance benchmark & Low / Medium / High fidelity switch (`WP_Auto_Performance_Adjustment`):**
  - **Startup hardware test (`player_main.cpp`, `wp-tool auto-bench`):** on normal startup, runs a bounded offscreen
    benchmark on Ribbon Rink (`15/13` at `1280 × 600` Medium settings; instant `Low` fast-path on software WARP /
    Basic Render Driver) and selects **High** (`<= 11.0 ms` / `>= 90 fps`), **Medium** (`11.0–41.67 ms` / `24–90 fps`),
    or **Low** (`> 41.67 ms` / `< 24 fps`). Live manual override keys **L**, **M**, **U** (Ultra/High) and **Q** (cycle)
    switch fidelity without stalling the render thread; `/low`, `/medium`, `/high` and `/auto` override from the CLI.
  - **Medium fidelity (baseline):** preserves Session 17's exact visuals, `4×` MSAA, `2 × 2048²` 8-tap shadows, half-res
    scissored planar reflections, `48` point lights, and dynamic render scale ladder (`0.0` pixel MAE vs baseline).
    D3D11 mesh shading is compile-time specialized (`PS_MeshLow`, `PS_Mesh`, `PS_MeshHigh`) so High's extra shader work
    adds zero register pressure to Medium or Low.
  - **Low fidelity (older mini PC without discrete GPU + `1280 × 800` projector):** sub-native render scale ladder
    (`0.68–0.35`) paired with an embedded FSR 1.0–style 12-tap Edge-Adaptive Spatial Upsampling (`sampleEasu`) +
    Contrast-Adaptive Sharpening (`applyRcas`) pass in `shaders/post.hlsl`, `1×` AA (no MSAA resolve), single `1024²`
    1-tap shadow cascade, analytic reflection fallback (skipping the planar reflection pass), `12` max point lights,
    all-coarse actor LOD, distant bulb & sub-2 px prop culling, 3-mip bloom, reduced snow/particles/aurora slices, and
    `IDXGISwapChain2::SetMaximumFrameLatency(1)`. Ribbon Rink (`15/13`): `18.81 -> 9.24 ms` (`107 fps` at `870 × 408`);
    Banff Avenue (`5/11`): `27.93 -> 10.06 ms` (`97 fps`, prep `4.03 -> 1.14 s`).
  - **High fidelity (desktop / RTX 2080 SUPER):**
    - **Real-time 3D footsteps in the snow (`World::FootprintState`):** deterministic anatomical boot soles, 5-toe Yeti
      tracks, padded polar-bear/cub paw prints, and cloven reindeer/sheep/donkey hoofprints with recessed cool-blue
      cavities and sunlit snow lips stamped at exact planted limb contacts on snow-covered ground, gently filling in
      under falling snow over time.
    - **New reflections:** full-resolution (`W × H`) mipmapped planar reflections (`GenerateMips`, mirror-plane self-clip
      guard in `VS_Mesh`) enabled on Santa's Workshop polished honey-pine floor (Plate 33), Peppermint Market (Plate 25),
      and Downtown Trempealeau Main Street (Plate 21), plus roughness-filtered Fresnel reflections on glass windows,
      ornaments, sleigh lacquer, polished metals, and wet paving.
    - **New light sources & shadow/AA upgrades:** up to `80` point lights per card (`kMaxLights = 80`), adding warm
      boutique/cottage window-spill snow pools, mantel candlesticks & hearth floor bounce, and dynamic actor-carried
      lights (carried lanterns, Santa's sleigh, horse cutter brass lamps, locomotive headlamp/firebox, excursion coaches),
      plus `8×` MSAA (where supported), `2 × 4096²` 16-tap soft shadows, `16×` anisotropic filtering, and native RCAS.

### Session 18: help and the quit question
- **H (or F1) opens the help:** the version (`src/version.h`, also stamped into the executables' version resource),
  build date, every key, and the upcoming transitions; H again shows a one-line-per-session revision history, H a
  third time closes it. The content lives in one header, `src/show/help.hpp`, shared by the three players and the `/c`
  box.
- **Esc asks "Are you sure you want to quit?"** over the same help card: Y or Enter quits, N or Esc keeps watching, H
  turns the page. Alt+F4 and the window's close button still quit at once, and screen-saver mode still ends on any key.
  The help and the question close by themselves after a minute without a key.
- macOS shows the help and the question in its caption (and gains F11 for full screen). Linux shows them in message
  boxes: the show waits while one is open, and it doesn't close by itself (the GL port has no text overlay yet).
- `tools/build.ps1` stops if `src/version.h` and `VERSION` disagree.

### Session 17
- **The worst card, Santa's walk (plate 11), is ~23 % faster at the median and ~32 % at p95 in Storybook**
  (`docs/PERFORMANCE-IMPROVEMENT-PLAN.md`, "Session 17"):
  - Static sets, their bulbs and their water are cut into spatial chunks (`SetData::statChunks`, `lampChunks`,
    `waterChunks`), each culled per pass on its own.
  - Direct3D shades each draw only with the point lights that reach it (`Renderer::setDrawLights`, cbuffer
    `DrawLights`); lights per shaded triangle on plate 11 fell from 38 to 17.
  - Skinned actors get real bounding spheres from their bones, so they are culled from shadows and the reflection.
  - Actors under 100 picture pixels tall use a coarser build of their mesh (`actorLod`, `buildActorMesh(..., lod)`,
    `gSdfCellScale`): Claudia's ~290 k-triangle hero mesh no longer draws at full detail far down the street.
  - Lit spruces' bulbs no longer cast shadows.
  - `bench` reports point lights per shaded triangle and the largest meshes.

### Session 16
- **Performance (`docs/PERFORMANCE-IMPROVEMENT-PLAN.md`, results in its "Session 16 results" section):**
  - **Benchmark tooling first:** `bench` now reports the draws and triangles each pass submits (with the emissive-bulb
    share), p95/p99 and an optional per-frame CSV; `bench-wipe` times outgoing card, incoming card, wipe and blend
    apart with per-card GPU passes before/after 60 % and p95/p99. Both sleep on a D3D11 fence instead of spinning on
    a query (the spin starved the integrated GPU of power), and read GPU timestamps after the wait.
  - **Sky after the opaque meshes:** the sky shader runs only where no mesh covers a sample (main and reflection
    passes): the sky pass fell from ~1.3 ms to ~0.07 ms on Ribbon Rink and from ~2.0 to ~0.5 ms on Santa's walk.
  - **Bulbs cast no shadows:** a set's emissive bulbs (`M_LAMP` / `M_BLINKLAMP`, ~21 % of Ribbon Rink's triangles)
    are split out of the static mesh into one drawn without shadow casting (`SetData::statLamps`).
  - **Spheres without zero-area pole triangles** (`MeshData::sphere`): a fairy-light bulb is 20 triangles instead of
    30, with identical pixels.
  - **Reflection scissor:** the half-resolution planar reflection is drawn only inside the screen rectangle of the
    visible ice and water (`GpuMesh::reflective`), exact because only those pixels sample it.
  - **Frustum planes normalized once per pass** in the culling loop.
  - **Backdrop builds no longer block the playing card** (`src/render/backdrop.cpp`): one slot per photo, built outside
    the map lock (`call_once`). `wp-tool backdrop-wait`: a ready backdrop used to wait up to 2.2-5.0 s while the
    preparer built others; now at most 1.5 ms.
  - **Retired Santa's sled sweep** from the transition rotation: its wipe and blend cost ~15 ms per fade frame,
    ~4 ms more than any other actor wipe (still available to `wp-tool`).
  - Tried and dropped after interleaved A/B runs: screen-tile point-light culling (12 % slower on Santa's walk) and a
    cached far shadow cascade (the 16 MiB depth copy cost ~2.8 ms, more than redrawing the casters).
- **Glacier Elves lake without waves (Plate 22):** the Lake McDonald water is still again (no Gerstner swell, chop or
  whitecaps), a calm mirror under the aurora; its bed lies deeper so no snow pokes through, and its grid is a quarter
  of the triangles.
- **Snowflake crystals near the lens:** whenever it snows, a few large six-armed stellar dendrites (side branches,
  hexagonal centre plate, varied per flake) drift, flutter, spin and tumble 0.75-2.4 m in front of the camera, more of
  them in heavier snow (`VS_Snow` / `PS_Snow`, all three backends).
- **Upright adult walking (`studies/r1/s16/gait-study.md`, new `wp-tool gait`):** adults no longer walk in a crouch.
  The original rigs carried them 5 cm low with the stance knee bent 37 deg; `Cast::Rig::begin` and `Village::walking`
  now give adults back three quarters of that carriage crouch (deliberate dips, sitting and crouching unchanged) and
  keep ~16 deg of knee bend in reserve. Stance knee median 37 -> 16.5 deg, pelvis 0.950 -> 0.984 of standing height,
  extra trunk lean halved; held lanterns, parcels and cords follow the hands. `wp-tool study` is unchanged.
### Session 15
- **Character Anatomy & Glacier Lake (`docs/SESSION-15-PLAN.md` Items 1.1–1.3):**
  - **Realistic Elf & Adult Butts/Hips ("Full Diaper" Fix):** Implemented flat-capped truncated cones (`SdfPrim::Cone` / `cappedCone`) in `src/art/sdf.hpp` & `src/art/sdf.cpp`; replaced hemispherical-bottom `capsule` hems with flat-bottomed `cone` (+ open-underside hollow cones) for Elf tunics, knit sweater overhangs, and long coats/robes/dresses/skirts, and tightened adult abdomen/pelvis/gluteal contours in `src/art/characters.cpp` to match the natural proportions of the children.
  - **Smaller Glacier Elves Lake Waves (Plate 22):** Reduced Lake McDonald swell weight (`0.44 -> 0.24`) in `src/world/sets.cpp` and wired `lakeScale` directly to `v.bw.z` / `i.flow.z` with gentler chop/whitecap thresholds in `shaders/scene.hlsl`.
  - **Yeti Arm Over-the-Top Tree Clearance (Plates 22, 4, 29):** Upgraded `polishYetiStarPlacement()` (`src/motion/choreo.cpp`, `studies/r1/s14/yeti-arm-motion-study.md`) with standing radial clearance, natural overhead torso stretch (`+0.20 m`), high upward-and-outward crane elbow pole, multi-point segment verification on upper arm & forearm, and over-the-top placement/withdrawal arcs.
- **Nativity Scale & Banff Pedestrian Motion Study (Items 2.1–2.2):**
  - **Larger Plate 4 Nativity:** Uniformly rescaled the Plate 4 Nativity tableau (`1.28x`, `+0.88 m` forward) around its shelter anchor (`src/motion/choreo.cpp`) so the stable, Holy Family, Magi, sheep, and walking donkey fill the foreground snow clearing cleanly.
  - **Banff Avenue Street Walkers (`studies/r1/s15/banff-pedestrian-motion-study.md`):** Rewrote `addTownShoppers()` (`src/motion/choreo.cpp`) with strictly $C^1$-continuous closed-loop trajectories (stationary hidden-vestibule wrap buffers, zero-endpoint weave, smooth semicircular U-turns, and eased doorway pivots), eliminating all teleports and yaw snaps on Plates 11 & 25.
- **Unified Elf-Decorated Hero Trees (Items 3.1–3.2):**
  - Built reusable `elfDecoratedTree()` in `src/world/glacier.cpp` / `glacier.hpp` (fishbone needle-spray fir, slim crimson ribbon swags, 3D red & gold velvet bows, striped candy canes, glass baubles, golden bells, twinkling/blinking fairy lights, and glowing 5-point star) and applied it to **Grand Canyon (Plate 16)** and **Santa's Sleigh (Plate 5)** in `src/world/sets.cpp`.
- **Sled Hill, Evergreen Station, Workshop & Yellowstone (Items 4.1, 5.1, 6.1, 7.1):**
  - **Sled Hill Slope Pitch (Plate 26):** Fixed `Group::Village` / `village_art::Toboggan` identification in `src/motion/choreo.cpp`, pitched both toboggans flush along `sledSlopeY` (`rz(atan(dy))`), and aligned seated riders and tow cords to the sloped deck.
  - **Evergreen Express Train Station Decorating (Plate 24):** Added `performExpressDepot()` (`src/motion/choreo.cpp`) and `addDepotDecor()` (`src/world/glacier.cpp`, `src/world/world.cpp`): elves climb and reposition the wooden ladder across 3 stations to string festive garland, velvet bows, and twinkling lights along the full front roof eave and the full 4-sided perimeters of both front windows and doorway.
  - **Santa's Workshop Physical Toy Handoffs (Plate 33):** Replaced instant toy teleports in `performWorkshop()` with continuous physical two-elf handoffs (lift, reach, shared-contact transfer, smooth pull-in and turn-in-place) for both the Wooden Train and Rocking Horse.
  - **Yellowstone Waterfall & S-Bend River (Plate 1):** Tightened the `falls` mask strictly below the narrow active whitewater brink and tightened the `river` mask to the dark open-water channel (`tools/make_backdrops.py`, `textures/backdrops/yellowstone_m.jpg`), and added a piecewise-cubic S-bend centerline spline (`ysRiverCenterX`) with curved RK2 advection and curvilinear currents in `shaders/scene.hlsl`.
- **Snowy Owl Flight Motion Study & Anatomy (Item 8.1):**
  - Completed `studies/r1/s15/owl-flight-motion-study.md`; placed prominent golden-amber eyes (dark eye-rings, glossy pupils, catchlights) and a sculpted curved hooked dark beak proud of the Owl head ellipsoid (`src/art/characters.cpp`).
  - Overhauled Owl flight on Plate 14, sky crossings, and `WipeKind::Owl` (`src/motion/choreo.cpp`) with slow `1.25 Hz` asymmetric rowing wingbeat bursts alternating with `65%` silent outstretched shallow-dihedral glides, carpal wrist tuck on recovery upstroke, torso heave, gyro-stabilized level head, and realistic forward cruise speed.

### Session 14
- **Critical Visual Bugs, Masking & Yellowstone (`docs/REMAINING-FIXES.md` Items 2.1–2.5):**
  - **Plate 2 Campfire & Global Audit:** Relocated Plate 2's visiting campfire from `(716, 581)` under `photoTree(731, 556)` into the open snowy clearing at `(455, 495)` (`src/show/show.cpp`, `src/motion/choreo.cpp`); audited all other campfires.
  - **Split Rock Lighthouse Lantern Mask (Plate 14):** Restored solid alpha coverage across the lantern parapet and cupola finial in `textures/backdrops/lighthouse_wp1_m.jpg` (reproducible via `tools/make_backdrops.py repair_lighthouse`) so aurora no longer bleeds beneath the light.
  - **Photo-Tree Treetop Lines & Robson Skyline:** Switched `photoTreeAt()` (`shaders/scene.hlsl`) to `linearClamp` with a top-margin alpha taper, zeroed top-border mask pixels in `pine_yosemite_l_m.jpg`, `tools/make_trees.py`, `src/render/backdrop.cpp`, `src/macos/gpu_metal.mm`, and `src/linux/gpu_gl.cpp`, and repaired the overhang snow-face cutout in `robson_ridge_m.jpg`.
  - **Yellowstone Falls (Plate 1):** Removed the artificial foreground `grandTree` (`src/world/sets.cpp`), tightened `yellowstone_m.jpg` falls/river polygons (`tools/make_backdrops.py`), and overhauled `PS_Sky` (`shaders/scene.hlsl`) for unmistakable continuous waterfall cascade, plunge-pool mist, and flowing gorge river animation.
  - **Yellowstone Frequency Study & Deck Rebalancing (`studies/r1/s14/yellowstone-frequency-study.md`):** Removed the hard-coded Round-0 Polar Bear opening lock and redundant `{Story::Bears, 29}` duplicate card, balanced `Guest::Bears` cadence, and promoted Yellowstone Falls to signature dwell time (`46–64 s`), lifting Yellowstone from 1.09% to 2.46% screen share (matching peer stories at 2.59%).
- **Aurora Borealis, Meteors & Water Photorealism (Items 3.1–3.4):**
  - **Aurora Borealis Study & Overhaul (`studies/r1/s14/aurora-study.md`):** Replaced horizontal noise smears in `shaders/scene.hlsl` with a 24-step perspective-projected volumetric curtain shader featuring folded magnetic draperies, shimmering vertical picket-fence rays, sharp ~100 km lower borders (with subtle N₂ rose-magenta rim), 557.7 nm emerald cores, and 630.0 nm violet-crimson upper tips.
  - **Meteors / Shooting Stars:** Made meteors rarer (`40 s` window, 28% chance) and slower (`1.45–2.10 s`) with a 2× longer ionization trail and lingering afterglow wake (`src/world/world.cpp`, `shaders/scene.hlsl`).
  - **Zion Canyon River (Plates 6–9, 15):** Finely subdivided river meshes (`184×152`) and overhauled `wkind == 1` (`shaders/scene.hlsl`) with subtle 3D standing wavelets, crisp directional advected ripples, refracted cobbled shallows, vivid reflections, and boulder/shore foam.
  - **Glacier Elves Lake Water (Plate 22):** Replaced static `M_ICE` on Lake McDonald with a finely subdivided `M_WATER` mesh reusing the Polar Bear Gerstner wave + wind-chop + shore-lap foam system (`src/world/sets.cpp`, `shaders/scene.hlsl`).
- **Glacier Elves & Yeti Overhaul (Items 4.1–4.6):**
  - Clamped all Glacier tree ornaments, garlands, and light strands onto `coneR(y)` (zero floating right-side decorations), scaled up hero striped candy canes, added sculpted 3D velvet ribbon bows, filled bare spots progressively, and fixed elf-leg/light depth clearance (`src/world/glacier.cpp`, `src/motion/choreo.cpp`).
  - Decoupled Glacier Elf timelines for playful independent choreography and sculpted flared open-hem decorative elf tunic coats with scalloped trim, brass jingle bells, fur cuffs, and scalloped collars (`src/art/characters.cpp`, `src/art/actors.cpp`, `src/motion/choreo.cpp`).
  - Added a friendly sculpted Yeti nose, curved smile, brow tufts, and bone-15 blinking upper eyelids (`src/art/characters.cpp`); added smooth ignition and breathing glow/fade + dynamic warm point lights to seated `CrownStar`s (`src/world/world.cpp`); documented and implemented conical tree-clearance arm IK (`studies/r1/s14/yeti-arm-motion-study.md`, `polishYetiStarPlacement()` in `src/motion/choreo.cpp`).
- **Characters, Animals & Story Choreography (Items 5.1–5.3, 6.1–6.3):**
  - Replaced the bulbous rear pelvis sphere with anatomical hip/gluteal shaping ("full diaper" fix) and added physically overhanging relaxed knit sweaters with ribbed waist/wrist cuffs (`src/art/characters.cpp`).
  - Completed `studies/r1/s14/horse-anatomy-and-gait-study.md`; rebuilt the Horse (`Village 9`) with a smooth S-arch neck, integrated cheek/throatlatch/muzzle anatomy, continuous under-crest mane volume, and 56 overlapping `M_ANIMALHAIR` mane locks + forelock (`src/art/actors.cpp`); added `polishEquineWalk()` and `enrichReindeerBehavior()` (head turns/tilts, grazing with ground safety & hoof pawing, playful calf hops & antler flicks) in `src/motion/choreo.cpp`.
  - Updated Santa's Workshop (`performWorkshop()`): train assembly starts with Golden Wheels first, Elf 2 walks exclusively along open floor aisles (zero table clipping), and Elf 2 collects both completed toys to Santa's sack before fresh parts replenish.
  - Updated Lantern Village Snowman (`Cast 30`, `polishVillageSnowmanBuild()`): kids step close and hand-place every decoration (no throwing), place the Magic Top Hat LAST, and awaken the snowman with a curved smile, blinking eyes, and joyful head motion.
  - Rescaled Plate 26 `Story::Cutter` snowball cameo fighters from `0.51` to `0.88` to match true perspective.
- **Hero Scenes, Vehicles & Props Polish (Items 7.1–7.5):**
  - **Grand Canyon (Plate 16):** Upgraded to `heroChristmasTree` with blinking/sparkling `M_BLINKLAMP` lights, textured `M_GIFTWRAP` linen/tartan/foil presents with 4-loop bows, rustic hand-hewn split-rail cedar rim fence, sandstone rim outcrops, and wind-carved rim snowdrifts (`src/world/sets.cpp`, `src/world/props.cpp`).
  - **Evergreen Express (Plate 24) & Log Cabins:** Opened the locomotive cab side windows with warm interior lighting exposing the WP1-style engineer (`src/art/actors.cpp`), and split horizontal log courses cleanly around doors & windows with recessed timber casings in `building()` (`src/world/props.cpp`).
  - **Downhill Skiing (Plate 32):** Added animated 7-bone fluttering knitted skier scarves (`Cast 55..58`) and 6-bone wind-flapping striped slalom flags (`Cast 59..60`).
  - **Sledding Hill (Plate 26):** Added `src/motion/sled_hill.hpp` (`sledSlopeY`), split `setVariant(26, Story::Sled)`, and conformed terrain, snow tracks, campfires, sleds, and riders to a true downhill sledding slope without affecting `Story::Cutter`.
  - **Santa's Sleigh (Plate 5 & Wipes):** Generated seamless PBR `sleigh_lacquer` and `gift_wrap` textures (layers 34 & 35, wired across DX11/Metal/GL) and upgraded `santaSleigh()` with Victorian lacquered filigree panels, gilded swan-neck runners, tufted velvet seat, glowing carriage lanterns, and overflowing wrapped gifts.

### Session 12
- **Photorealistic Sheep & Motion Study (`Beast::Lamb`, `Cast` 13, `studies/r1/s12/sheep-study.md`):**
  - Fixed the `cast_bind.inc` bone-0 pivot mismatch (`j[0] = (0, 0.34, 0)`) in `src/art/actors.cpp` that previously
    placed the sheep's wool torso on the ground detached from its legs and neck.
  - Built a seamless 512×512 crimped winter wool texture (`sheep_wool`, layer 28, `M_SHEEPWOOL = 50`) in GIMP 3
    (`tools/gimp/make_textures.py`) with warped multi-scale wool staples, crimped fibre strokes, lanolin crevice AO,
    and plush tuft normals.
  - Rebuilt `Beast::Lamb` in `src/art/characters.cpp` as a winter-fleeced Suffolk/Blackface sheep (5.5 mm SDF grid)
    with a plump wool barrel, brisket, rump, upper-leg wool breeches, convex Roman dark nasal profile (`M_HORSECOAT`),
    woolly poll topknot, articulated cupped leaf ears (bone 15), amber eyes with horizontal rectangular pupils,
    slender dark cannon bones, cloven black hooves with rear dewclaws, and an articulated woolly tail (bone 16).
  - Implemented `animateLifelikeSheep` in `src/motion/choreo.cpp` (four-beat lateral-sequence walk with zero-slip
    world-locked stance hooves and 2× stride head-bob, exploratory right-foreleg snow-pawing, natural forward grazing
    with 2.4 Hz nibble-pluck tugs and lateral sweeps, alert panoramic vigilance scans with ear perks, standing
    rumination/cud-chewing, and woolly tail flicks) while positioning all four hooves comfortably inside Plate 4's
    frame (`+0.35 m` clearance, `-124 cm` trunk / `-12 cm` boughs, 0.0 cm ground contact).
- **Photorealistic Santa's Workshop Interior & Real Winter Wonderland Window (Plate 33, `Story::Workshop`):**
  - Added three CC0 ambientCG scans processed in GIMP 3 (`tools/gimp/make_textures.py`): wide-plank honey-pine
    floorboards (`workshop_floor` / `WoodFloor040`, layer 29, `M_FLOORWOOD = 51`), hand-troweled rustic cottage
    plaster (`workshop_wall` / `Plaster003`, layer 30, `M_WORKSHOPWALL = 52`), and seasoned oak workbench & wainscot
    planks (`bench_wood` / `Planks023A`, layer 31, `M_BENCHWOOD = 53`).
  - Added a real CC0 winter wonderland photograph (`winter_wonderland`, backdrop 15, RCDATA 515/615, from Wikimedia
    Commons `File:Frozen winter forest (Unsplash).jpg`) framed cleanly through the widened 3×2 recessed oak picture
    window with outer snowbank and organic icicle clusters, replacing the procedural exterior cone trees.
  - Overhauled Plate 33 (`src/world/sets.cpp`) with paneled oak wainscoting, exposed post-and-beam timber framing
    with 45° knee-braces, a dressed-fieldstone masonry fireplace with split firewood logs, glowing ember bed,
    wrought-iron andirons, pine mantel garland, brass candlesticks, stockings, and a woven oval hearth rug, plus
    bracket-supported toy shelves, a brass wall clock, detailed oak carpenter workbenches with front vises, slatted
    lower shelves, brush jars, hand plane & wood shavings, and balanced warm-vs-cool cinema lighting.
- **Removed Plate 12 (downtown scene with bare tree protruding from building roof):** removed `{Story::Quiet, 12}`
  from `deckCards()` and `visits()` (`src/show/show.cpp`), `cardAnchors()` (`src/show/transitions.cpp`), `kDeck[]`
  (`src/app/tool_main.cpp`), and `case 12:` (`src/world/sets.cpp`). Deck is now **42 cards** (`wp-tool route` 0
  violations, Plate 12 never dealt).

### Session 11
- **Polar Bear scene (Plate 23):** live 3D Gerstner ocean waves extending all the way to the horizon (`z = -3000 m`),
  conformal curved ice-shelf edge with blue-green undercut face, low pancake/slush ice rafts and animated wave-lap foam,
  plus playful cub motions (springy snow-pounce hops, play-bows, sibling/Mom glances and wagging tails).
- **Smooth Yellowstone waterfall & mist (Plate 1):** replaced the jumpy 2-phase photo shift in `PS_Sky` with smooth
  3-phase Hann-windowed multi-octave advection driven by unstepped `fluidTime`, monotonic scrolling `T_FALLS` /
  `T_WATER` filaments, curved river flow, and a wispy translucent plunge-pool mist cloud masking the falls-to-river seam.
- **Random realistic shooting stars across ALL nighttime scenes:** probabilistic recurring meteors with varied lens-framed
  trajectories, incandescent bolide head, ionization trail and terminal flare across every night plate.
- **Blinking & flashing Christmas lights (`M_BLINKLAMP = 48`):** shader-driven sparkling twinkles, alternating festive
  flashes and vertical chase waves across holiday trees and garlands.
- **Claudia's realistic skirt & warm mittens (all instances):** replaced Claudia's solid capsule skirt (`Cast` 28) with a
  hollow, softly pleated A-line winter cloth skirt with smooth 4-bone thigh/pelvis skinning (`buildClaudia`), and
  equipped every instance of Claudia with sculpted warm winter knit mittens (`realMittens`) with festive red/green cuffs.
- **Realistic Horse & Reindeer + Coat Textures (`horse_coat`, `reindeer_fur`, `M_ANIMALHAIR`):** rebuilt the horse
  (`Village` 9/30) with an anatomical equine head, curved tulip ears, bridle/bit rings, layered flowing real-hair mane
  locks & cascading tail (`setStrand`), and seamless dappled bay coat texture (layer 26). Completed a reindeer anatomy
  study (`studies/r1/s11/reindeer-study.md`) and rebuilt `Beast::Hind`/`Calf` with a velvety furred pale muzzle, shaggy
  creamy winter ruff, broad cleft snowshoe hooves + dewclaws, sweeping palmated antlers with brow shovel, and coarse
  winter pelage texture (layer 27).
- **Nativity scene (Plate 4 & guests):** relocated the lamb clear of Plate 4's foreground tree (`-124 cm` trunk /
  `-12 cm` boughs clearance, 0 tree hits) and added a realistic background **Donkey** (`Beast::Donkey`, `Cast` 31) with
  dorsal cross, long upright ears, and calm breathing/nodding/tail-swish idle motion.
- **Human walking gait study & distinct gaits:** documented biomechanical walking study (`studies/r1/s11/gait-study.md`)
  and added `src/motion/gait.hpp` (`applyBiomechanicalGait`) giving children distinct energetic gaits vs. adult gait
  archetypes (brisk, leisurely, trudger, loaded, Santa, elf) with heel-strike/toe-off ankle rocker on lifted feet and
  pelvic-thoracic counter-rotation while keeping 0.0 cm ground contact.
- **Snowman building & facial expressions:** separated Lantern Village snowman decorations (`Cast` 30) onto bones `6–12`
  so snowballs roll 100% plain and the kids actively attach the green garland, 3 coal buttons, eyes, carrot nose, and
  9-piece coal smile after stacking. Rebuilt Plate 4's animated snowman (`Cast` 14) with an articulated head (bone 3)
  for slow left/right turn & tilt, 9 small coal mouth pieces smiling randomly from a flat face (`bones 4–10`), and
  natural randomized blinking eyelids (`bones 11–12`).
- **Town shoppers entering stores (Plate 11):** added randomized sidewalk shoppers who stroll, window-shop, step into
  glowing shop doorways, and emerge carrying festive red/green holiday shopping bags (`Cast` 32/33) and stacked wrapped
  packages (`Cast` 34) while keeping positive clearance (`+4.31 m` on Stories 5/17, `+0.14 m` on Story 19).
- **More ugly Christmas sweaters, festive coats & snowball fighters:** added procedural ugly Christmas sweater patterns
  (Fair-Isle, Trees & Snowflakes, Candy Cane, Holly & Bells, Argyle) and textured winter coats (fur-trimmed parkas,
  quilted puffers, tartan plaid wool, duffel toggles) across the cast, including natural holly-red and spruce-green
  winter parkas and livelier playful motions for the snowball fighters.
- **Scene overhauls:**
  - **Superior Shore (Plate 20):** added snow-laden decorated foreground Christmas trees, blinking/flashing shore lights,
    and Glacier Elves decorating the background shore tree.
  - **Candle & Clove (Plate 25):** removed the Solstice Mill windmill and placed a 5.5 m photorealistic decorated
    Christmas tree (`heroChristmasTree`) with sparkling blinking lights and gift piles in its place.
  - **Wreath Cabin (Plates 28/10):** rebuilt the cabin with cobblestone foundation, varied saddle-notched logs with
    recessed mortar chinking, overhanging snow eaves with rafter tails and icicles, wrought-iron porch lantern, lintel
    garland, and paneled red door; dressed the Wreath Hanger (`Village` 35) in a racing-red snowmobile coat, baggy black
    snow pants, and amber ski goggles.
  - **Lighthouse (Plate 14):** integrated Winter Postcards 1's Split Rock Lighthouse & cliff cutout (`lighthouse_wp1`,
    backdrop 14) with a 1-pixel conformal live 3D reflective Lake Superior ocean, pulsing beacon, aurora, shooting stars,
    and a much larger, closer snowy owl.
- **Two new postcard scenes (deck expanded 41 → 43 cards):**
  - **Plate 32 (`Story::SkiHill`, "Downhill skiing"):** continuous sloped alpine terrain (`skiSlopeY`), 4 skiers with
    alpine skis, poles, goggles, and baggy snow pants carving parallel S-turns with snow-spray powder bursts, slalom
    gates, and an alpine warming lodge.
  - **Plate 33 (`Story::Workshop`, "Santa's Workshop"):** cozy timber North Pole toy workshop with fireplace & stockings,
    frosted winter picture window, decorated indoor tree, 3 elves hammering a toy train, painting a rocking horse &
    nutcracker, and carrying presents to Santa's toy sack, plus an occasional jolly Santa cameo.

### Session 10
- **Painted sign lettering (Agent A):** all signs carry Winter Postcards 1's wording (`tools/make_signs.py`, 20 RGBA
  textures embedded as RCDATA 900–919, `M_SIGN` material 45 on `t8`, gleaming painted gold in Storybook and warm
  hand-painted wood in Miniature):
  - Plate 21 storefront sign: all 12 Driftless Region town names (`TREMPEALEAU`, `STRUM`, `OSSEO`, `WHITEHALL`,
    `PIGEON FALLS`, `WINONA`, `ARCADIA`, `BLAIR`, `ETTRICK`, `GALESVILLE`, `ALMA`, `PRAIRIE DU CHIEN`), chosen per
    visit via `H(0xc39d5a17) % 12`.
  - Plate 24 `EVERGREEN` station sign (`NORTH FORK LINE / WINTER HALT • FLAG STOP`), plus `No. 24`, `EVERGREEN
    VALLEY RAILWAY` and `PARLOUR` railway boards on the locomotive, tender and coach.
  - Plate 26 `CUTTER LANE` and `SLED HILL` signboards (board geometry re-centred to `j[17].z`, hanging icicles on
    bones 1–12 and corner frost/berries on 13–16 matching upstream `signboard()`).
  - Plate 25 `CANDLE & CLOVE` market stall headboard and `SOLSTICE MILL` windmill board.
- **Downtown Trempealeau's buildings rebuilt (plate 21, Agent A):** the foreground shopfront is now the 1888 Hankey
  Building (red brick, aged limestone belt courses, mullioned storefront, round-arched upper window under a stone
  pediment, and the octagonal corner turret with conical roof and finial), followed by the 1895 Masonic Building
  (red brick, dark hunter-green storefront and bracketed cornice, maroon awnings, with Peek looking over the low
  one-story annex parapet) and the white clapboard Trempealeau Hotel with green trim and peaked false-front gable.
- **Photographic backdrops for all remaining landscape plates (Agent A):** 8 new public-domain / CC0 backdrops
  (`textures/backdrops/SOURCES.md`): Zion snow walls on plate 5 (overlook), Grand Canyon winter-solstice sunset on
  plate 16, Joshua Tree twilight hills on plate 18, Death Valley low desert range under the Milky Way on plate 19,
  Mount Rainier closing Mountain Avenue / Lantern Market on plates 11 & 25, Mount Robson on plates 2, 17, 24 & 29,
  Lake Superior's Pictured Rocks headland on plates 14 & 20, and a snow-dusted alpine crest on plates 4, 10, 26, 28,
  30 & 31. Plate 12's bare American elm rebuilt with a full arching vase crown and fine weeping twigs.
- **Depot decorations, snow tracks, and tree cards (Agent A):** Village models 36–38 implemented in `actors.cpp`
  (depot light cable, 12 red/gold/green bulbs, 4 ruby/honey/teal/ivory blown-glass ornaments); plate 26 Cutter
  (runner ruts + horse hoof prints) and Sled (dual toboggan slat beds, skeg grooves, snow lips and flanking boot
  prints) snow tracks added; 6 new public-domain / CC0 winter tree cards (11 total across 5 photographs) plus soft
  terrain contact blob shadows beneath photo-tree cards.
- **Claudia has realistic five-fingered hands (Agent B)** in both styles (`realHands` in `src/art/characters.cpp`),
  matching her realistic face (`M_SKINFINE`), with slender curved fingers, opposable thumb, subtle knuckle/fingertip
  warmth, natural fingernails and tailored sweater cuffs (`wp-tool portrait <out> [style] hands`; evidence in
  `studies/r1/s10/polish/`).
- **Parcel / Avenue staging (Story 19, Plate 11, Agent B):** gave each background `roadWalker` (and its carried
  lantern) a distinct rigid lane across the avenue and the 4 m cross-street gap, and paused Claudia's departure in
  `ParcelVisit` by 2.0 s after her wave so she clears the courier's exit (`choreo.cpp`, `Winter Postcards 2 (3D)`).
  Pairwise clearance improved from −0.40 m to +0.14 m with unchanged foot slip (3.6 mm p99) and 0 obstacle hits.
- **Transitions follow-ups (Agent B):** balanced foreground actor-wipe lighting so close-up faces and white
  polar-bear fur hold shading detail across both daylight and moonlit photographic backdrops; froze the outgoing
  postcard's shadow map and planar reflection after `t > 0.6` during fades (`RenderReuse` in `Renderer`), keeping
  the card live while skipping those two passes late in the fade.

### Session 9 (photographic backdrops, real trees, water, the whale, the cubs' vests)
- **Photographic backgrounds** from public-domain photographs (`textures/backdrops/SOURCES.md`), seen through each
  card's lens behind the 3D set, mirrored by water and graded to the plate's light:
  - **1 Yellowstone:** the Lower Falls from Lookout Point in winter (NPS); the falls pour and the river runs, as the
    original moved its plates' water.
  - **6–9, 15 the canyon river:** the Towers of the Virgin in snow (Zion NPS), by moonlight.
  - **21 downtown Trempealeau:** past the end of Main Street the frozen Mississippi and the Minnesota bluffs (USFWS,
    from the Trempealeau refuge), made about three times taller, with a towering Queen's Bluff prow.
  - **22 Glacier:** the range across Lake McDonald (Glacier NPS) under the aurora.
  - **23 Arctic shore:** clouds and pack ice on the Chukchi Sea (USFWS) with the low sun.
- **Background trees are real trees**, cut out of CC0 photographs (`textures/trees`, `tools/make_trees.py`).
- **Water** looks like the original's photographs: lakes and the sea glassy and mirror-like, rivers silky.
- **The whale** bends through its dive (head under first, back rolling over, flukes up), rides lower in the water and
  throws a crown of spray as its flukes slip under.
- **The snowman has two arms** (it also drew a static pair). **The polar bear cubs wear ugly Christmas vests.**
- **Defender:** fewer false-positive signals in the executables (an application manifest, full version information,
  Control Flow Guard, no cryptographic import).
- **Christmas scene transitions** (`docs/spec/transitions.md`, PLAN phase J): deterministic seeded picker
  (`src/show/transitions.*`, ~50/25/25 category weights, anti-repetition rules checked over 841 fades), 10 shader
  transitions in `PS_Blend` (crossfade, whiteout snowfall, frost wipe, Christmas bokeh, candlelight ember, postcard
  slide-in, golden starburst, storybook page turn, gift-wrap ribbon, snow globe shake), Tier 1 match-cut zoom on
  shared tree/present/water/animal anchors, and 6 foreground 3D actor wipes (`wipeTex` 4× MSAA matte pass: Claudia
  walk-past, horse and sleigh, Santa's sled with four reindeer, deer, polar bear and cub, snowy owl). Miniature steps
  transitions on twos (exact 38-step grid) with tactile edges; the 0.8 s **S** style switch stays a plain dissolve.
  `fxc` now builds with `/WX`. New `wp-tool` commands: `transition`, `transition-batch`, `route`, `bench-wipe`.

### Session 8 (the Lower Falls, plaster, still water, a realistic Claudia)
- **Claudia's face and hair are realistic**, sculpted to the official face sheets on claudia.gallery (kept as local
  reference only), the same in both styles while her body keeps the Storybook look:
  - A grown woman's angular face: high flat cheekbones, a slim jaw narrowing to a small pointed chin, a straight narrow
    nose, a small mouth with a fuller lower lip and a cupid's bow, real eyes (blue-grey irises with radial fibres,
    lids, dense lashes), dark brows under the bangs and dense freckles across the nose and cheeks. The face is
    painted per pixel by the shader (`M_SKINFINE`), so it is crisp at any distance.
  - A glossy black blunt bob with heavy bangs to the brows, ends turning in at the jaw (`SdfModel::column`), strands
    and clumps flowing from the crown and a Kajiya-Kay highlight (`M_HAIRFINE`).
  - Her thin skin-tone headset mic along her left cheek, and her eight-pointed clay star clip.
  - **For Christmas her streak is red or green**, chosen at random per visit (`claudiaStreak(seed)`).
  - Her sweater's microchip now carries **"AI"** in large gold knitted letters, readable on the cards. On the back
    the two starbursts became white snowflakes of the same sizes, with a green **A** and a red **I** between them.
  - `wp-tool portrait <out> [style] face|back` renders her face or her sweater's back close up. Evidence:
    `studies/r1/s8/claudia`.
- **The Lower Falls sit in their notch** (plate 1, from the photographs): the 96 m step from the gorge to the upper
  river now runs round the curtain as a slot that opens toward the viewer, with the rim standing forward as
  buttresses on both sides. The west side is dark and wet, the east a pale cream buttress over wet grey streaks.
  Spray-soaked rock holds no snow and glistens (`setRockWet`, a wetness carried in static terrain vertices).
- **The spray cloud.** A dense, lumpy cloud boils out of the plunge pool and hides the curtain's foot, billows roll
  up and drift down the gorge, and a low veil lies over the pool (new particle kind 4, `SetData::spray`). It reads
  at card size as the photographs' white cloud.
- **Whiter water.** The curtain is white water below a bottle-green tongue streaked white from the brink. The river
  below the falls runs white for about 150 m, and its rapids are broader, more frequent and read white from the rim.
  The talus fans pinch the river a little more.
- **Textures now used:** `plaster` on the avenue's shopfronts (new `M_PLASTER`, plates 11 and 25), `roof` on roof
  tops (boards underneath). Lakes and the sea (plates 20, 23, 14) ripple with the GIMP water layer drifting in the
  wind, in place of value noise.
- **Fix:** on plate 1 the top rows of the step under the brink were painted as river bed, and because a triangle's
  material comes from one vertex, pale bed stone showed in two 30 m pillars beside the brink.
- **Tool:** `WP_ZOOM=Z,px,py` magnifies part of a card in `shot`/`shots` for close inspection.
- **Start-up: 44 s to under 2 s.** Compiling the mesh pixel shader at run time took about 43 s on the laptop (13.5 s
  in session 6; session 7's textures tripled it), so the player showed no window for 44 s, and every `wp-tool` run
  paid the same. The build now compiles all 17 entry points with `fxc` and embeds the bytecode; `WP_SHADER_DIR` still
  compiles from source. This was also session 6's open question: the player never exited slowly; in its first
  seconds it simply had no window yet to close. It closes in under 0.2 s.
- Two shader warnings `fxc` reports (a possibly uninitialised return, `pow` of a possibly negative base) fixed.

### Session 7 (graphics: textures, water, the Yellowstone river)
- **Material textures.** 26 tileable layers made in GIMP 3 by a batch script (`tools/gimp/make_textures.py`):
  19 from public-domain (CC0) ambientCG scans (rock, bark, wood, snow, ice, cloth, felt, knit, leather, brick,
  asphalt, sand), and 7 made entirely from GIMP's noise, blur and path strokes (needles, modelling clay, cotton wool,
  skate scratches, running water, falling water). Sources and processing: `textures/SOURCES.md`.
  - Engine: two texture arrays with mips and an anisotropic sampler, loaded with WIC from the executables' resources
    (`src/render/textures.*`). Triplanar mapping in world space for sets and object space for anything that moves
    (`shaders/scene.hlsl`). The texture modulates each surface's own paint, so the sets keep their colours.
  - Per style: Storybook at about 70 % (woven cloth, furrowed bark, snow grain); Miniature at full strength (felt
    everywhere, clay skin with fingerprints, cotton-wool snow, scaly bark).
  - New materials: `M_SAND`, `M_PAVING`, `M_CLIFF`, `M_RIVERBED`. Repainted: the canyon beaches (5–9, 15), the desert
    (18), the avenue and its sidewalks (11, 25), the plaza (13), the brick street (21), the sea cliff (14), the Grand
    Canyon rim rock (16), the mountain faces (22 and every `snowPaint` slope).
  - `WP_NO_TEXTURES=1` renders the old procedural materials; `tools/texture-ab.ps1` makes A/B pairs
    (`studies/r1/s7/ab`). The procedural path is kept where it reads better (Storybook skin, fur, metal, glass).
- **Running water.** Rivers carry a per-vertex flow field (speed, direction, foam, depth) and the shader advects a
  GIMP-made ripple and foam layer along it in three octaves. Water parts round every river stone with a foam pillow
  upstream and a wake downstream; rapids form where the banks pinch; the bed shows through the shallows with
  refraction and absorption; foam does not mirror. Canyon plates 6–9 and 15 and the Yellowstone river (1).
- **The Lower Falls animate** (plate 1): water leaves the brink as a glassy green tongue, breaks into white strands
  that stretch as they accelerate under gravity, frays at the edges and lets the dark rock show where the veil is
  thin. Twice the spray, billowing out of the plunge pool and drifting downstream.
- **Yellowstone river and shoreline rebuilt** from photographs of the Lower Falls (Artist, Lookout and Red Rock
  Points, the brink). The blocky, grid-stepped edge is gone: the river has its own surface stepping down the canyon,
  each bank wanders, talus fans pinch it into rapids, gravel bars open it, a band of wet dark stone lines the water,
  and scree aprons rise to the cliffs. The channel is a 0.75 m mesh along the river. Spruce grow down the talus to
  the water, mostly on the east bank; the west wall by the falls is darker rhyolite, the east wall pale yellow.
- **Fixes:**
  - Six water sheets took their paint callback's arguments in the wrong order (y was read as z). Plate 30's pond was
    painted as snow, plate 20's lake ice ran in stripes, the avenue's wet strip ignored the street's angle, plate 22's
    lake had no far-side gradient, and the rink's back corners were square.
  - `PS_Mesh` clears Inf/NaN and clamps its HDR output, so a single over-bright pixel can no longer bloom into a
    coloured glow.

### Session 6
- **On GitHub:** <https://github.com/BigSamYork/Winter-Postcards-2> (public). `.gitignore` keeps out the build output,
  earlier sessions' study images, and every study image that shows the original's park photographs. Those photos
  are licensed only inside the finished show.
- **Nobody walks through a tree any more.** The study measures every nearby actor's own skinned mesh against each
  spruce's real trunk and needles; no tree is reached deeper than 5 cm (it was 67 cm). Evidence: `studies/r1/s6`.
  - The young firs on plates 2, 4 and 29 now spread as wide as the original's tree cards (0.33-0.71 of their
    height) and are 75 % as deep toward the lens. The cards were flat, so the picture's silhouette is unchanged.
  - Their tips sit exactly where the Yeti seats his stars: the random height jitter of set spruces no longer applies to
    them.
  - Staging, marked `Winter Postcards 2 (3D)` in the code:
    - The bears' crossing on plate 4 bends in front of the east fir and turns wide of the west fir.
    - The bear crossing on plate 2 bends in front of the cabin fir, next to the original's own stump detour.
    - On plate 4 the Nativity stands 0.8 m nearer the lens. That puts it on the Yeti's star-placing route, so, like the
      deer and bears already in the original, the Yeti no longer visits the plate-4 Nativity: no random visit, and
      Y is held for a later card.
- The avenue (11, 25) leaves its cross street open, so walkers no longer leave the picture through a shop wall. The
  carved shop is beyond the frame edge, so the facades you can see are unchanged.
- Santa's coat ends at mid-thigh, like the classic coat, so his knees show when he walks in profile.
- **`wp-tool study`:**
  - Spacing and slip now count only people and walking animals. The large "rider slips" were the horse's legs and
    locomotive parts read as feet: the Express now slips 0.6 mm (p99), the Cutter 4.7 mm.
  - The closest pair, the worst slip and the lowest sole each name the actors and the moment.
  - Pairs that are both beyond the picture's edges are skipped.
  - `study <out> spacing|obstacles` runs one section (with ground contact) for quick work.
- **Motion contact sheets** in both styles: walking, snowball, deer, bears and skating
  (`studies/r1/s6/contact_*.jpg`).
- Tools:
  - `shots` takes `bears` / `yeti` tokens to call a guest, and seeds above 2³¹.
  - `montage --crop x y w h`.
  - `actors` takes an optional call and prints people's hip, knee and sole heights.
- Our own GIMP-made textures are now allowed where they look better than the procedural materials (`PLAN.md` §0).

### Session 5
- **The Glacier elves now decorate their fir** (evidence: `studies/r1/s5`, sheets `studies/r1/sheet5-s0|s1`):
  - A new fir shaped to the original's needle cone: whorls of drooping, snow-laden fishbone boughs.
  - Everything the elves hang, from the original build tables:
    - 10 glass balls.
    - 14 strands of 9 lamps.
    - 18 garlands, each with a red ribbon, gold bells, candy canes and its share of the other 76 lamps (202 in all).
  - Each piece travels in an elf's hand and then stays on the tree. The study measures the swap as 0.0 mm.
  - The lamps twinkle as the original's. When the Yeti seats the star (309.65 s) they run the red-and-green light
    show for the card's last 30 s.
  - A warm glow on the boughs and the elves grows as the lamps go up.
- The visiting elf crew on plates 4, 26 and 29 now brings its fir; it used to lean its ladder on thin air.
- Fixed:
  - Whenever an elf hung a lamp strand or garland, it was holding a stretched glass ornament instead.
  - The light show froze 9 s in.
  - The Cast skaters' blades floated 2 mm above the ice (they now touch it: median 0.0 mm).
  - Plate 5's distant canyon walls showed a plaid pattern.
  - Plate 22's shoreline was stair-stepped.
- Sets shared by several stories are now shaped for all of their walkers:
  - The avenue's sidewalk spruces stand clear of the parcel courier's doorsteps.
  - Plate 2's snag stands clear of the bears.
  - Plate 29's snow mound stands clear of the visiting elves' stage.
- **`wp-tool study`** now also reports:
  - The glacier decorations (swaps and lamps lit).
  - The skate blades on the ice, skinned from each skater's own mesh.
  - Actors against the set's trees and solid pieces.
- New `wp-tool actors` command (every actor at a moment) and an optional start time for `wp-tool bench`.
- Docs: `README.md`, `docs/ARCHITECTURE.md` and `docs/STYLES.md`.
- **Performance:** the Glacier card runs at 62 fps with the fir fully decorated (Storybook) and 57 fps (Miniature)
  on the laptop (1920×900, 4× MSAA). The 202 lamps are one instanced draw.

### Session 4
- Rebuilt the four weakest plates against their photographs (evidence: `studies/r1/s4`, sheets `studies/r1/sheet4-s0|s1`):
  - **1 Yellowstone:** a V gorge from a snowy spur. It has spired golden walls, snow on the ledges, a teal river winding
    to the Lower Falls (a new animated curtain with spray), forested rims and a forested ridge behind.
  - **3 Lantern Court:** the photograph's aerial view. The lens rises to 45 m and pitches 30° down, which is safe because
    only Quiet cards use this plate. Log cabins with decks and steps and the red lodge are placed by tracing the photo.
    The court has a lit tree, and frosted spruces fill the rest.
  - **12 Town tree:** a dense multicolour town tree under a white star, a big bare elm lit from the street, and a low
    white clapboard and brick block. The sky is navy.
  - **22 Glacier:** the range's crest traced from the photograph's skyline, the moonlit faces carved into spurs, and a
    diagonal shore. The elves, the fire and the Yeti's lane stay on level snow.
- `mountainRange` brings its near edge down to the ground, so the avenue's mountain (11, 25) no longer floats.
- Rebuilt plate 14 (the lighthouse on a sheer jointed cliff, the house in coloured lights, the lake meeting the sky at the
  photo's line) and reshaped the canyon (6–9, 15): walls right behind the far bank, a V with sky above it, moonlit
  grey-brown rock.
- **Ground contact:** the terrain under every card's walkers is flattened to the choreography's floor. The worst sinking
  was 43 cm before and is 0 cm after.
- **`wp-tool study`** writes `studies/r1/motion-study.md`: ground contact, clearance, planted-foot slip and lowest sole,
  all measured.
- Brick fades its mortar pattern at distance (no moiré).
- New materials: canyon rock (`M_TUFF`), falling water (`M_FALLS`) and distant forest canopy (`M_FORESTFAR`).
- New props and options:
  - `townTree` and `plungeFalls`.
  - `bareTree(..., generations)` for dense crowns.
  - Duplex cabins (`units`) with entry decks (`decks`) and bare flat roofs (`roofSnow`).
- **Performance:**
  - Three levels of detail for spruces, chosen by on-screen size.
  - Per-pass frustum culling for the main view, the reflection and each shadow cascade.
  - Results on the laptop (1920×900, 4× MSAA):

    | Card | Before | After |
    |---|---|---|
    | Deer on plate 4 | ~20 fps | ~38 fps |
    | Plate 1 | 9.5 fps | ~25 fps |
    | Plate 3 | 8.9 fps | ~21 fps |
    | Plate 29 | 41 fps | ~50 fps |

### Session 3
- Rebuilt the sets to match the 30 original plates. Most are now night scenes lit by Christmas lights; the evidence is in
  `studies/r1/sheet3-s0|s1`.
- New props:
  - Grand decorated tree (warm-white or multicolour) with presents.
  - Lit spruces and bulb-wrapped bare trees.
  - Lighthouse and Joshua trees.
  - Outlined, garlanded and flat-roofed buildings.
- New materials: sandstone strata, snow-scrub slopes and salt crust. New sky feature: the Milky Way.
- The renderer now takes 48 point lights, ordered by importance near the action. Night bloom and self-lit water were added.
- `tools/devshot.ps1` is a build-and-render helper for set work.

### Session 2
- Player app:
  - Modes: show, `/w`, `/garage`, `/s`, `/c` and `/p`.
  - Keys, including **S** for the style dissolve.
  - Background card preparation and dynamic resolution.
- Renderer made 3–13× faster with a depth pre-pass and cheaper shading. The snow "dash" artefact is fixed.
- Polar-night whale (surfacing, fountain, sprays, dive).

### Session 1
- Specifications, D3D11 engine, characters in both styles, and the verbatim upstream choreography for all stories.
- First-pass sets.
