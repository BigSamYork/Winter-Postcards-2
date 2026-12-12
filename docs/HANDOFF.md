# HANDOFF: Winter Postcards 2 (session 19)

Read this first, then `PLAN.md` and `CHANGELOG.md`. Everything listed as done below was compiled (0 warnings under
MSVC and `fxc /WX`), rendered and visually inspected, measured by `wp-tool auto-bench` / `bench` / `route`, and scanned
clean by Windows Defender.

## Session 19 (`session-19`, forked from `main` at `0257060`)
- **Christmas postcard application icon (`tools/make_icon.py`, `src/icon.ico`, `textures/icon.png`):** embedded as ID `1`
  in `src/player.rc` and bound via `WNDCLASSEXW` (`hIcon` + `hIconSm`) in `src/app/player_main.cpp`, plus macOS
  `AppIcon.icns` (`tools/macos/build_macos.sh`) and Linux `icon.png` (`tools/linux/build_linux.sh`).
- **24 fps Low-fidelity threshold (`player_main.cpp`, `tool_main.cpp`):** startup auto-benchmark now only switches to
  `Low` fidelity when the hardware cannot sustain at least `24 fps` (`> 41.67 ms` per frame, or software WARP);
  `24-90 fps` (`11.0-41.67 ms`) stays on `Medium`, and `>= 90 fps` (`<= 11.0 ms`) selects `High`.

## Session 18 (`session-18`, forked from `session-17` at `61a6379`)
- **Automatic startup performance switch & Low / Medium / High fidelity tiers (`WP_Auto_Performance_Adjustment.docx`):**
  - **Startup benchmark (`player_main.cpp`, `wp-tool auto-bench`):** runs a bounded offscreen hardware test on Ribbon Rink
    (`15/13` at `1280 x 600` Medium settings; instant `Low` fast-path on software WARP / Basic Render Driver) and selects
    `High` (`<= 11.0 ms` / `>= 90 fps`), `Medium` (`11.0-41.67 ms` / `24-90 fps`), or `Low` (`> 41.67 ms` / `< 24 fps`).
    Manual live keys **L**, **M**, **U** (Ultra/High) and **Q** (cycle) switch non-blockingly via `targetQuality`; `/low`,
    `/medium`, `/high`, `/auto` override on the command line (keeping **H** for Help from `session-18-help`).
  - **Compile-time specialized D3D11 mesh shaders (`PS_MeshLow`, `PS_Mesh`, `PS_MeshHigh`):** avoids Intel Iris Xe
    SIMD16->SIMD8 register pressure on Medium (`0.0000` MAE pixel parity, `18.81 ms` median on `15/13` @ `1280 x 600`)
    while dead-code-eliminating unused branches on Low.
  - **Low fidelity (mini PC + `1280 x 800` projector):** sub-native scale ladder (`0.68..0.35`) upscaled with 12-tap
    FSR-style `sampleEasu` + `applyRcas` (`shaders/post.hlsl`), `1x` AA, `1 x 1024^2` 1-tap shadow cascade, skipped live
    planar reflection pass, `12` max point lights, all-coarse actor LOD, distant bulb & `< 2.2 px` prop culling, 3-mip
    bloom, reduced snow/particles/aurora slices, and `SetMaximumFrameLatency(1)`. On Iris Xe: Ribbon Rink `15/13`
    `18.81 -> 9.24 ms` (`107 fps` at `870 x 408`); Banff `5/11` `27.93 -> 10.06 ms` (`97 fps`, prep `4.03 -> 1.14 s`).
  - **High fidelity (64 GB RAM + RTX 2080 SUPER desktop):**
    - **Real-time 3D snow footsteps (`World::FootprintState`):** anatomical left/right boot soles, 5-toe Yeti prints,
      polar-bear/cub paw prints, and cloven reindeer/sheep/donkey hoofprints with sunlit snow lips and snowfall aging.
    - **New reflections:** full-res (`W x H`) mipmapped planar reflections (with `VS_Mesh` mirror-plane self-clip guard)
      on Santa's Workshop hardwood floor (`Plate 33`), Peppermint Market (`Plate 25`), and Trempealeau (`Plate 21`), plus
      Fresnel environment/light reflections on windows, glass ornaments, sleigh lacquer, polished metals, and wet paving.
    - **New lights & crispness:** `kMaxLights = 80`, storefront/cottage window-spill snow pools, mantel candlesticks &
      hearth floor bounce, dynamic actor-carried lights (lanterns, sleigh, cutter, locomotive headlamp/firebox, coaches),
      `8x` MSAA (when supported), `2 x 4096^2` 16-tap soft shadows, `16x` anisotropic filtering, and native RCAS.

## Session 18: help and the quit question (`session-18-help`, forked from `session-17` at `61a6379`)
- **H / F1** opens the help card (version, build date, keys, upcoming transitions), then the revision history, then
  closes. **Esc** asks "Are you sure you want to quit?" over the same card (Y/Enter quit, N/Esc stay, H page). Content:
  `src/show/help.hpp` (shared, ASCII only because MSVC builds without `/utf-8`); version: `src/version.h` (also used by
  `src/player.rc`; `tools/build.ps1` checks it against `VERSION`). Windows draws it with `Overlay::drawCard`, which
  shrinks the card to fit the picture; macOS uses its caption; Linux uses SDL message boxes (modal: the show waits and
  there is no one-minute close until the GL port gets a text overlay).
  - **When a session ends, add its line to `help::kHistory`** (and bump `src/version.h` with `VERSION`).
  - Verified on Windows by posting keys to a `/w` window and capturing it (help pages, quit card, cancel, Y quits,
    `/s` still exits on Esc). The macOS and Linux changes are not built here; CI builds Linux.

## Session 17 (`session-17`, forked from `main` at `d73c619`)
- **Worst card (plate 11) performance:** spatial chunks for set, bulbs and water; per-draw point-light lists
  (D3D11 only, `#ifndef __spirv__` in `scene.hlsl`); bone-derived bounding spheres for skinned actors; actor level of
  detail (`World::actorLod`, 100 px threshold, 2.2x SDF cells); lit-spruce bulbs out of the shadows. Plate 11:
  56.9 -> 43.7 ms median, 72.5 -> 49.4 ms p95 (Storybook, Iris Xe, 1920 x 900). Details and the remaining ideas in
  `docs/PERFORMANCE-IMPROVEMENT-PLAN.md` ("Session 17").
  - Actor meshes now come in two builds per key (`actorKey(..., lod)`); `World::prepare` pre-warms exactly the
    builds compose will ask for, and preparation time did not grow measurably.
  - The level of detail changes far figures by a pixel or so of silhouette at 3x zoom; every other change is exact
    (regression shots of 15 cards x 2 styles; `wp-tool study` identical).

## Session 16 (`session-16`, forked from `main` at `10cb867`)
- **Performance** per `docs/PERFORMANCE-IMPROVEMENT-PLAN.md` (its "Session 16 results" section has the numbers and
  what was tried and dropped). Kept: sky drawn after the opaque meshes, emissive bulbs out of the shadow casters
  (`SetData::statLamps`), zero-area pole triangles removed from `MeshData::sphere`, the planar reflection scissored to
  the visible ice and water, plane normalization once per culling pass, per-id backdrop build slots (a playing card
  no longer stalls for seconds while the next card's photograph builds), and Santa's sled sweep retired from the
  rotation. Dropped after A/B runs: screen-tile light culling and the cached far shadow cascade.
  - **Measuring on the Iris Xe laptop:** run-to-run swings of 30-50 % are normal there, even with the new fence wait.
    Compare only interleaved baseline/candidate runs (session tool `abbench.py` pattern: alternate the two
    executables case by case, 4+ rounds, median of runs). Shaders compiled at run time (`WP_SHADER_DIR`) take ~40 s
    per run and their timing is as noisy.
  - Not done (no hardware here): the Linux backdrop decode on the preparer and the Metal per-frame buffer ring
    (plan §3). The shared code changes (bulb split, sphere triangles, gait, lake, snowflake shader) reach both ports.
- **Glacier Elves lake (Plate 22):** still water, no waves (user request); the lake bed is 0.7 m down beyond the
  shoreline so no snow shows through the flat surface.
- **Snowflake crystals:** the first `ceil(9 x snowfall)` snow instances are large stellar dendrites close to the lens
  (`VS_Snow` / `PS_Snow` `snowCrystal`).
- **Upright adult walking:** `studies/r1/s16/gait-study.md`, `wp-tool gait`. The two upstream rigs carry the marked
  change (`Cast::Rig::begin`, `Village::walking`); children and elves are unchanged.
- **Checks passed:** 0 warnings; regression shots of 15 cards x 2 styles identical to `main` except the intended
  changes (walkers, lake, crystals); `wp-tool study` identical apart from a 1 cm bough-contact height;
  `wp-tool route 42 200` & `12345 400` 0 rule violations; player `/w` starts, plays and exits 0.

# Earlier sessions

## Session 12 (`session-12`, forked from `main` at `196e1b9`)
- **Photorealistic Sheep & Motion Study (`Cast` 13, `Beast::Lamb`, `studies/r1/s12/sheep-study.md`):**
  - Fixed the `cast_bind.inc` bone-0 pivot mismatch (`j[0] = {0, 0.34, 0}` in `src/art/actors.cpp`) that had detached
    the sheep's torso onto the snow 34 cm below its spine.
  - Added GIMP 3 `sheep_wool` crimped winter fleece texture (Layer 28, `M_SHEEPWOOL = 50`, RCDATA 328/428) and rebuilt
    `Beast::Lamb` (`src/art/characters.cpp`) with a plump winter-fleeced barrel, upper-leg wool breeches, convex Roman
    dark face (`M_HORSECOAT`), woolly topknot, articulated cupped leaf ears (bone 15), amber eyes with horizontal
    rectangular pupils, slender dark legs, cloven black hooves with dewclaws, and an articulated woolly tail (bone 16).
  - Implemented `animateLifelikeSheep` (`src/motion/choreo.cpp`): four-beat lateral-sequence walk with world-locked
    zero-slip hooves and 2× stride head-bob, exploratory right-foreleg snow-pawing, natural grazing with 2.4 Hz
    nibble-pluck micro-tugs & lateral forage sweeps, alert panoramic vigilance scans with ear perks, standing
    cud-chewing, and tail flicks.
- **Photorealistic Santa's Workshop Interior & Real Winter Wonderland Window (Plate 33, `Story::Workshop`):**
  - Added three CC0 ambientCG textures processed in GIMP 3 (`tools/gimp/make_textures.py`): `workshop_floor`
    (`WoodFloor040`, Layer 29, `M_FLOORWOOD = 51`), `workshop_wall` (`Plaster003`, Layer 30, `M_WORKSHOPWALL = 52`),
    and `bench_wood` (`Planks023A`, Layer 31, `M_BENCHWOOD = 53`), RCDATA 329–331 / 429–431.
  - Added real CC0 photograph backdrop `winter_wonderland` (Backdrop 15, RCDATA 515/615, `Frozen winter forest
    (Unsplash).jpg`) behind the widened 3×2 recessed dark-oak picture window (removing the exterior low-poly cone trees).
  - Rebuilt Plate 33 (`src/world/sets.cpp`) with wide-plank hardwood flooring, hand-troweled cottage plaster walls,
    oak wainscoting with vertical stiles & timber post-and-beam knee-braces, a dressed-fieldstone masonry fireplace
    with firewood logs/embers/andirons/garland/candlesticks/braided rug, bracket-supported shelves, brass wall clock,
    detailed carpenter workbenches with front wood vises, slatted tool shelves, brush jars, hand plane & wood shavings,
    and balanced warm-vs-cool cinema lighting.
- **Removed Plate 12 (downtown scene with bare tree sticking out of building roof):** removed from `show.cpp`,
  `transitions.cpp`, `tool_main.cpp`, and `sets.cpp`. Deck is now **42 cards**.
- **Checks passed:** 0 MSVC / `fxc /WX` warnings; `wp-tool study` 0.0 cm ground contact, 0 tree hits > 5 cm, `+0.35 m`
  Nativity clearance (`-124 cm` trunk / `-12 cm` boughs); `wp-tool route 42 200` & `12345 400` 0 rule violations (Plate
  12 never dealt); both Release executables scanned clean by Windows Defender (`MpCmdRun`). Evidence in
  `studies/r1/s12/`.

## Session 11 (`session-11`, forked from `main` at `cb17f1e`)
All **19 user-requested items** from `docs/SESSION-11-PLAN.md` are implemented and verified across 6 milestone commits
(not pushed yet; ready for user review, PR/merge, and optional RTX 2080 desktop bench):
- **M1 (`3c3702e`) — Water, Sky & Lighting:** Plate 23 horizon ocean Gerstner waves + conformal ice shelf & pancake ice;
  Plate 1 smooth 3-phase Hann-windowed Yellowstone waterfall/river on unstepped `fluidTime` + wispy plunge-pool mist;
  randomized lens-framed shooting stars across all night scenes; `M_BLINKLAMP` (mat 48) blinking/flashing light shader.
- **M2 (`984f135`) — Claudia & Wardrobe:** Claudia's hollow pleated A-line winter skirt (`Cast` 28) with 4-bone smooth
  thigh/pelvis skinning + sculpted warm winter knit mittens (`realMittens`) on all instances; Wreath Hanger (`Village` 35)
  racing-red snowmobile coat, baggy snow pants, and amber ski goggles; procedural ugly Christmas sweaters & textured
  winter coats across the cast (including natural red & green Christmas parkas on the snowball fighters).
- **M3 (`1473c7b`) — Realistic Animals & Wildlife:** anatomical horse head, bridle, layered real-hair mane & cascading
  tail (`M_ANIMALHAIR`), and seamless dappled bay coat texture (`horse_coat`, layer 26); reindeer study
  (`studies/r1/s11/reindeer-study.md`), anatomical rebuild (velvet furred muzzle, shaggy winter ruff, snowshoe hooves,
  brow-shovel palmated antlers), and coarse fur texture (`reindeer_fur`, layer 27); Nativity lamb relocated clear of trees
  + new realistic background Donkey (`Beast::Donkey`, `Cast` 31); playful polar bear cub pounces/bows; larger, closer
  Plate 14 snowy owl.
- **M4 (`7887e6d`) — Gaits, Snowman & Shoppers:** biomechanical walking study (`studies/r1/s11/gait-study.md`) +
  `src/motion/gait.hpp` adult-vs-child gaits; plain rolling snowballs (`Cast` 30) with kids attaching garland, buttons,
  and face after stacking; articulated Plate 4 snowman (`Cast` 14) with 9-piece coal mouth smiling randomly from a flat
  face, blinking eyelids, and slow head turn/tilt; randomized Plate 11 town shoppers entering stores and emerging with
  holiday bags/packages (`Cast` 32–34); livelier snowball-fighter motions.
- **M5 (`e6348c3`) — Scene Overhauls:** Plate 20 Superior Shore foreground decorated Christmas trees, blinking shore
  lights, and background tree-decorating elves; Plate 25 Candle & Clove windmill removed and replaced with a 5.5 m
  photorealistic blinking Christmas tree (`heroChristmasTree`); photorealistic saddle-notched log cabin on Plates 28/10
  with recessed chinking, snow eaves, icicles, and porch sconce; Plate 14 WP1 Split Rock Lighthouse & cliff cutout
  (`lighthouse_wp1`, backdrop 14) with conformal 3D reflective ocean.
- **M6 — New Scenes & Verification:** Plate 32 (`Story::SkiHill`, "Downhill skiing") on shared sloped alpine terrain
  (`src/motion/ski_hill.hpp`) with 4 carving skiers, skis/poles/goggles, slalom gates, and warming hut; Plate 33
  (`Story::Workshop`, "Santa's Workshop") cozy North Pole interior with toy-making elves (train, rocking horse,
  nutcracker, mallet, gift sack) and occasional Santa cameo. Deck expanded from 41 → 43 cards.
- **Checks passed:** 0 compiler/shader warnings; `wp-tool study` 0.0 cm ground contact, 0 tree hits > 5 cm, `+0.35 m`
  Nativity clearance, `+4.31 m` / `+0.14 m` Plate 11 clearance; `wp-tool route 42 120` & `12345 400` 0 rule violations;
  both executables scanned clean by Windows Defender (`MpCmdRun`). Evidence in `studies/r1/s11/m1..m6/`.

## Session 10, combined (`session-10`, merged `session-10-sets` + `session-10-polish`)
Both agents' branches (`session-10-sets` and `session-10-polish`, forked from merged `session-9` at `261a3c6`) are
merged together on `session-10` (not pushed yet; ready for B4 push / PR / release once you approve, plus the RTX 2080
desktop bench).

### Session 10, Agent A (places, sign text, Trempealeau buildings, backdrops, depot, tracks, tree cards)
- **A1 — Sign lettering:** `tools/make_signs.py` generates 20 crisp 768 × 256 RGBA PNG signboards in `textures/signs/`
  using Windows' built-in Georgia font (no font files committed), embedded as RCDATA 900–919 and bound as `signTex`
  on `t8` (`src/render/backdrop.cpp`, `src/render/renderer.cpp`). New material `M_SIGN = 45` (`mesh.hpp`, `scene.hlsl`)
  uses the alpha gold-leaf mask for gleaming painted gold in Storybook and warm hand-painted wood in Miniature.
  `MeshData::signFace` encodes `(u, v, layer)` in `b[1..3]` (skinned actor meshes) or `w[0..2]` (rigid static meshes).
  - **Plate 21:** all 12 Driftless Region town names (`TREMPEALEAU`, `STRUM`, `OSSEO`, `WHITEHALL`, `PIGEON FALLS`,
    `WINONA`, `ARCADIA`, `BLAIR`, `ETTRICK`, `GALESVILLE`, `ALMA`, `PRAIRIE DU CHIEN`), picked per visit by
    `H(0xc39d5a17) % 12` in `World::compose`.
  - **Plates 24, 25, 26:** `EVERGREEN` station sign, `CUTTER LANE` and `SLED HILL` signboards (board geometry
    re-centred on `j[17].z`, hanging icicles on bones 1–12 and corner frost/berries on 13–16 matching upstream
    `signboard()`), plus `CANDLE & CLOVE` (market stall), `SOLSTICE MILL` (windmill), and `No. 24` / `EVERGREEN
    VALLEY RAILWAY` / `PARLOUR` boards on the Express train. Shifted one plate-26 lit spruce slightly right so
    `CUTTER LANE` is completely unobstructed.
  - Evidence: `studies/r1/s10/signs/_signs_v3.jpg` (close-ups in both styles and multiple plate-21 seeds).
- **A2 — Downtown Trempealeau's buildings (plate 21):** rebuilt `sets.cpp` case 21 from the local reference photos
  (never committed): the **1888 Hankey Building** (deep red brick, aged limestone belt courses, mullioned storefront,
  round-arched upper window with amber fanlight under a stone pediment, and the projecting octagonal corner turret
  with conical shingled roof, finial, and eaves lights), the **1895 Masonic Building** (two-story red brick hall +
  low one-story annex with dark hunter-green storefront/cornice and maroon awnings, its raised front parapet hiding
  Peek's legs as she peeks over at px 902), and the white clapboard **Trempealeau Hotel** with forest-green trim and
  peaked false-front gable. Widened backdrop 5 (`trempealeau`) to `x0 = 0, scale = 0.64` so no vertical backdrop edge
  appears above the lower Hankey cornice. Evidence: `studies/r1/s10/trempealeau/_p21_v2.jpg`.
- **A3 — Photographic backdrops for all remaining landscape plates:** 8 new public-domain / CC0 backdrops added to
  `tools/fetch-backdrops.ps1`, `tools/make_backdrops.py` (added bottom-connected `flood_sky_mask` for cloudy/gradient
  skies), `textures/backdrops/SOURCES.md`, `src/player.rc` (506–513 / 606–613), `backdrop.cpp` and `sets.cpp`:
  `zion_overlook` (plate 5), `grand_canyon` (plate 16), `joshua_tree` (plate 18), `death_valley` (plate 19),
  `rainier_peak` (plates 11 & 25), `robson_ridge` (plates 2, 17, 24 & 29), `superior_shore` (plates 14 & 20), and
  `alpine_crest` (plates 4, 10, 26, 28, 30 & 31). Removed the replaced procedural mountain/canyon grids and rebuilt
  plate 12's bare American elm with an arching 7-limb vase crown and fine weeping twigs.
  Evidence: `studies/r1/s10/backdrops/_s10_places_a.jpg`, `_s10_places_b.jpg`, `_s10_tweaks.jpg`.
- **A4 — Remaining set work:**
  - **Depot decorations (`src/art/actors.cpp`):** implemented Village models 36 (16-segment light cable), 37 (12 sockets
    and red/gold/green teardrop bulbs), and 38 (4 ruby/honey/teal/ivory blown-glass baubles and finials with brass caps
    and bands) matching upstream `Depot/depot.hpp`.
  - **Snow tracks (`src/world/world.cpp`):** plate 26 Cutter (twin steel-runner ruts with raised snow lips and rhythmic
    horse hoof prints along `ground(640, 494)`) and Sled (both diagonal toboggan lanes from `SledHill/hill.hpp` with
    packed slat beds, skeg grooves, snow lips, and flanking uphill boot prints).
  - **Tree cards:** added 6 new CC0 / Yellowstone NPS PD winter tree cards (`pine_yosemite_r/l`, `spruce_norris_a/b`,
    `spruce_dark_l/r`; 11 cards from 5 photographs, `textures/trees/SOURCES.md`, RCDATA 705–710 / 805–810), expanded
    `Kit::cardTree` pick buffer to 16, and added soft Gaussian snow-vertex contact blob shadows under photo-tree cards.

### Session 10, Agent B (transitions merge, wipe follow-ups, Claudia's hands, Story 19 staging)
- **B1 (transitions merge into `session-9`, commit `261a3c6`):** resolved `PLAN.md` keeping both sides, updated
  `CHANGELOG.md`, `ARCHITECTURE.md` and `HANDOFF.md`, clean rebuild 0 warnings under `fxc /WX`, both 41-card sheets
  matched `sheet9-s0|s1` (MAE ≤ 0.0003), motion study identical (0 diffs), `transition-batch all` (42 dual-style
  sheets), `route` (0 violations), player `/w` + `/c` + fades + **S** + fullscreen, `bench-wipe`, and Defender clean.
  Removed the transitions worktree and branch.
- **B2 (transitions follow-ups):**
  - **Wipe lighting over photo backdrops:** inspected Claudia, Santa and Polar Bear wipes into and out of plates 1,
    21 and 22 (`studies/r1/s10/polish/wipe_*`). Softened `World::composeWipe` key/fill (`sunColor` 2.45 → 1.90,
    front light 1.15 → 0.82, cooler ambients) so Claudia's face no longer blows out and the polar bear keeps 3D fur
    shading against dark moonlit plate 22 while reading naturally over daylight plate 1.
  - **Polar bear wipe frequency:** checked across 5,000 fades (`route 7777 5000`): 188 / 5,000 = 3.8 % (against
    Claudia 4.3 %, Horse 4.8 %, Santa 4.3 %, Deer 3.9 %, Owl 3.8 %), matching its 15/100 weight within ~25 %
    ActorWipe share; 0 in `route 42` is normal Poisson variance (21 % per 41-card round). Weights left unchanged.
  - **Outgoing shadow/reflection freeze after `t > 0.6`:** added `RenderReuse` (`None` / `Capture` / `Frozen`) and
    frozen copies (`shadowFrozen`, `reflFrozen`) in `Renderer`, wired in `player_main.cpp` and `tool_main.cpp`.
    At `t > 0.6` the outgoing card copies its shadow cascades and planar reflection once, then skips both passes
    (saving ~4 ms shadows + ~5.8 ms reflection on reflective cards) while keeping actors, snow and water live.
- **B3 (Claudia's realistic hands):** replaced her Storybook mittens with sculpted 5-fingered hands
  (`realHands()` in `src/art/characters.cpp`) using `M_SKINFINE` in both styles to match `realHead`: 2.0 mm SDF
  grid in canonical local cm (slender gently curled fingers, opposable thumb, cupped palm, knuckles, subtle skin
  warmth, curved glossy fingernails), mapped symmetrically onto `LWRIST`/`RWRIST` from a relaxed hanging-arm basis,
  with tailored sweater cuffs. Added `wp-tool portrait <out> [style] hands`. Evidence: `studies/r1/s10/polish/claudia_*`.
- **B3 (Story 19 / Plate 11 staging, formerly noted as Lantern walk):** in `src/motion/choreo.cpp` (marked
  `Winter Postcards 2 (3D)`, `upstream` untouched): assigned distinct rigid Z-lanes inside Plate 11's 4 m cross-street
  gap and rigid X offsets for lanes 2 and 3 clear of `ParcelVisit`, and paused Claudia's departure by 2.0 s at
  `t = 17.85` so she clears the courier's exit. Measured clearance improved from **−0.40 m to +0.14 m** (slip
  unchanged at 3.6 / 6.3 mm, ground contact 0.0 cm, obstacles clear, 0 tree hits).

### Combined verification & remaining before release
- Verified on `session-10`: clean rebuild from scratch (0 warnings under `fxc /WX`), combined 41-card sheets
  (`studies/r1/sheet10-s0|s1`), combined `studies/r1/motion-study.md` (0 non-build-time diffs vs Agent B's baseline;
  0.0 cm ground contact, +0.14 m Story 19 clearance, 0 tree hits), `transition-batch all` (42 dual-style sheets,
  refreshed `studies/r1/s10/matchcut/` and `studies/r1/s10/polish/wipe_*`), `route 42` & `route 12345 400` (0
  violations), player `/w` (1.93 s start, fades + **S** + fullscreen + clean Esc exit 0) & `/c` (About box), and
  Windows Defender scan on both executables (clean).
- **Combined benchmark on Intel Iris Xe laptop** (1920×900, 4× MSAA, Storybook 3D, 120 frames):
  - `2 4` (Deer): **20.72 ms** median (48.2 fps) textured vs 22.77 ms (44.4 fps) `WP_NO_TEXTURES=1`.
  - `0 1` (Yellowstone): **4.99 ms** median (199.2 fps) textured vs 5.11 ms (193.6 fps) `WP_NO_TEXTURES=1`.
  - `15 13` (Ribbon Rink): **33.46 ms** median (29.1 fps) textured vs 36.33 ms (27.5 fps) `WP_NO_TEXTURES=1`.
  - `bench-wipe santa` (60 frames, Storybook): **43.60 ms** total / **5.13 ms** wipe pass (22.9 fps) at 1280×600;
    **97.82 ms** total / **8.09 ms** wipe pass (10.2 fps) at 1920×900.
- **Still for the desktop (RTX 2080):** this machine has Intel Iris Xe graphics, so run `wp-tool bench 2 4 0 1920 900 4 120`,
  `0 1`, `15 13` (each with and without `WP_NO_TEXTURES=1`) and `wp-tool bench-wipe santa` on the RTX 2080 desktop
  when convenient.
- **B4 (when requested):** push `session-10`, open PR, merge to `main`, build release `.exe`, publish GitHub release,
  submit to Microsoft WDSI (`microsoft.com/wdsi/filesubmission`).

## 0000000. Session 9 summary (Defender, characters, the whale, water, photographic backdrops)
Branch `session-9` (not pushed, no PR yet). The user's requests: photorealistic backgrounds compared with the real
places (downtown Trempealeau among them), two arms on the snowman, ugly Christmas vests on the cubs, a better whale
dive, water like Winter Postcards 1's, real-looking background trees; then, mid-session, the Defender warning on the
released .exe (first, before another build), a plan for Christmas scene transitions (their spec), and for plate 21 a
hybrid backdrop with the river and much taller bluffs (Queen's Bluff).
- **Defender** (`f6688e1`): not reproducible here (MpCmdRun with cloud protection: clean). Fewer ML signals: no
  `BCryptGenRandom` (`routeSeed()`), an asInvoker manifest (`src/app.manifest`), full version info per exe, CFG and
  explicit ASLR/DEP (`build.ps1`, objects rebuilt when the flags change). The lasting fixes are the user's: submit the
  next release to Microsoft (wdsi/filesubmission, "Software developer") or sign it (SignPath Foundation). Next lever if
  it is flagged again: textures beside the .exe in a ZIP (the 6.4 MB high-entropy `.rsrc` reads as a packed payload).
- **Snowman** (`c9b10ef`): `snowman(..., arms=false)` for the animated plate-4 snowman (it had the static twigs too).
- **Cub vests** (`c9b10ef`): sleeveless knit painted per vertex (`SdfModel::painter`): fair-isle borders, diamonds,
  a baubled tree (red vest) or a snowflake with a heart (green), tinsel, bobbles, a bell. `studies/r1/s9/chars`.
- **Whale** (`dd16edb`): skinned along a 10-joint spine by z (`kWhaleSpine`, `whaleSkin`); the body follows the dive
  track so the head goes under first and the back rolls; an arch rising under the track lifts the flukes; it rides
  ~0.4 m out (was ~0.9 m); a crown of water, mist and a foam slick where the flukes enter (`flukeEntry()` computed
  from the pose). `studies/r1/s9/whale` (before / after, both styles).
- **Water** (`8975eca`): still water is reflection over a dark sky-lit body; swells and stretched ripples fading
  below a few pixels; vertical reflection bend. Rivers: calmer ripples, long-exposure streaks. Plate 14's sea reaches
  the horizon. `studies/r1/s9/water`.
- **Backdrops** (`d22476f` … `be6cd67`; ARCHITECTURE "Photographic backdrops"): 22 Lake McDonald (moonlit),
  23 Chukchi Sea (with the set's sun drawn over it), 1 the Lower Falls from Lookout Point (photo-first: falls and river
  flow, the 3D gorge behind `kGorge3D`), 6–9/15 the Towers of the Virgin (day for night), 21 Trempealeau hybrid (the
  refuge photograph across the frozen Mississippi, bluffs ~2.6x taller and the right-hand prow, standing in for Queen's
  Bluff, ~3.7x; the ground falls away past the town). `studies/r1/s9/backdrops`.
- **Tree cards** (`985efa3`): five cut-outs from two CC0 Unsplash photographs (`textures/trees`), every unlit tree.
- **Phase J (Christmas scene transitions)** merged from `session-9-transitions` into `session-9`:
  `src/show/transitions.hpp|cpp` (deterministic seeded picker, ~50/25/25 weights, 0 rule violations over 841 fades),
  10 shader transitions in `PS_Blend`, Tier 1 match-cut zoom across 4 anchor categories, 6 foreground 3D actor wipes
  (`Renderer::renderWipe` → premultiplied 4× MSAA `wipeTex`, staging in `choreo.cpp`/`world.cpp`), `TransitionParams`
  and 8-row `PostCB`, Miniature exact 38-step twos, **S** switch unchanged (id −1), CPU shader-time wrap,
  resize/saver guards, and `fxc /WX`. Tools: `transition`, `transition-batch`, `route`, `bench-wipe`. Evidence:
  `studies/r1/s9/transitions/` (42 dual-style contact sheets and `route-check.txt`).
- **Tools:** Python 3.15 with Pillow and NumPy (`pip install --user pillow numpy`) for `make_backdrops.py` and
  `make_trees.py`; `commons-*.ps1` search helpers live in the session folder only.
- **Licences:** only public domain / CC0 photographs are committed (SOURCES.md files). The Trempealeau photographs of
  Main Street (GFDL / CC BY-SA, session folder `files\ref\trempealeau`) are reference only: never commit them.

### Next session: start here
The remaining work is split for two agents in `docs/WORK-SPLIT.md` (A: places, signs; B: transitions merge B1 done, then follow-ups, Claudia's hands, and Lantern-walk staging).
1. **Plate 21's buildings** after the real ones (reference only): the 1888 Hankey Building (red brick, cream stone
   bands, corner turret with a conical roof, round-arched upper windows), the 1895 Masonic Building (dark green
   storefront, maroon awnings), the white clapboard Trempealeau Hotel. The giant window wall on the left reads as a toy.
2. **More backdrops:** 5 (overlook), 2/29, 4/26 (forest plates: the tree cards help most there), 11/25, 12, 14, 16–19,
   24, 31. Plate 20: little sky shows past the shore trees; a far headland would only show at the right edge.
3. **Sign text** (PLAN Phase I, the user's request): the cutter, sled, station and Trempealeau store signs are
   blank; reuse Winter Postcards 1's wording.
4. **Agent B polish** (on `session-10-polish`): transitions follow-ups (wipe lighting over photo backdrops, polar bear
   frequency, outgoing shadow/reflection freeze after t > 0.6), Claudia's hands, Lantern-walk staging.
5. Push, open a PR, build and publish a release when the user asks; submit that .exe to Microsoft.

## 000000. Session 8 summary (the Lower Falls, start-up, a realistic Claudia, the first release)
The user asked to carry on from session 7's list, then to make Claudia as realistic as possible from claudia.gallery,
then for her streak to be Christmas red or green at random, and finally to merge the PR on GitHub, build the Windows
.exe and publish it there. This machine is the laptop (Iris Xe), so the RTX 2080 re-bench is still open.
- **Plate 1** (`sets.cpp` case 1, `world.cpp` spray): the step under the brink follows the notch (`stepAt`,
  `floorX`), with buttresses either side of the curtain; wet notch rock (`setRockWet`, `M_TUFF` reads it); spray cloud
  (`SetData::spray`, particle kind 4); a whiter curtain and rapids. Fixed: riverbed paint on the step face.
  Evidence: `studies/r1/s8/falls` (`base*` before, `v5*` after, `brinkz10` the 10× brink).
- **Textures:** `M_PLASTER` (avenue shopfronts), `roof` on `M_ROOF` tops (boards beneath), still water rippling with
  the GIMP layer (`studies/r1/s8/tex`, `studies/r1/s8/lake`). Joshua trees and the elm already used `bark_furrow`.
- **Start-up:** shaders are compiled by `fxc` in the build and embedded as bytecode (`tools/build.ps1`, `Gpu::vs/ps`).
  The player's window appears in ~2–4 s instead of 44 s. Session 6's "slow exit" question is answered: it was this.
  A new shader entry point must be added to the list in `build.ps1`.
- **Claudia** (ARCHITECTURE "Characters"): realistic head in both styles (`realHead`, `kFaceO`/`kFaceK` mirrored in
  `scene.hlsl`'s `claudiaFace`), `M_SKINFINE`, `M_HAIRFINE` (strand directions in spare bone bytes, Kajiya-Kay), the
  `column` SDF primitive, streak red/green per visit (`claudiaStreak`, mesh variant), "AI" on the sweater chip; on
  the sweater's back, snowflakes (where the starbursts were) and a green A and a red I (`snowflake`, `knitLetter`).
  Body unchanged (the user: keep the Storybook look for both styles). Her mesh builds in ~2.3 s.
  - References: `C:\Users\lakdu\.copilot\session-state\29f05886-f371-40db-86c8-b2e94befbbb3\files\claudia_ref`
    (23 images, `index.md`, `NOTES.md` with the canon). Local reference only: never commit. The canon says one clay
    streak; the red/green streak is the user's seasonal choice, and the clip stays clay.
  - Evidence: `studies/r1/s8/claudia` (`before_*`, `v6_*` final, `cards/` on plates 11 and 31).
- **`wp-tool`:** `WP_ZOOM=Z,px,py` close-ups for `shot`/`shots`; `portrait <out> [style] face`.
- **Checks:** clean rebuild 0 warnings; motion study identical to `studies/r1/motion-study.md` (build times aside);
  both sheets `studies/r1/sheet8-s0|s1`, inspected; the player starts, runs and closes. Laptop bench (1920×900,
  4× MSAA, Storybook): plate 1 45 ms (textures +2–3 ms), Deer/plate 4 24.5 ms (textures ±0).

### Next session: start here
1. **Re-bench on the desktop** (RTX 2080): `wp-tool bench 2 4 0 1920 900 4 120`, `0 1` and `15 13`, each with and
   without `WP_NO_TEXTURES=1`.
2. **Claudia, further:** her hands (still the Storybook mitten-hands), the fly-away hairs and the streak's strands at
   close range; a seated/turned check on the sled hill and Superior cards.
3. **Still open:** the Lantern-walk staging (§0000, Phase G), depot decorations (Village 36–38), snow tracks, other
   faces and hands, plate 12's elm crown, 11/25's mountain lower slopes.

## 00000. Session 7 summary (graphics: textures, water, the Yellowstone river)
The user asked for this session to improve all the graphics, using GIMP liberally and public-domain textures; then
for flowing, photorealistic river water and an animated waterfall; then for a photo-realistic shoreline at the
Lower Falls, researched from photographs of it.
- **Textures** (`textures/SOURCES.md`, ARCHITECTURE "Material textures"):
  - 26 layers, 512², JPEG (5 MB), embedded as RCDATA 300+/400+. 19 from ambientCG CC0 scans, 7 made purely in
    GIMP (needles, clay, cotton, rink scratches drawn as GIMP bezier strokes, water, falls).
  - Pipeline: `tools\fetch-textures.ps1` (scans into `textures\source`, untracked), then `tools\make-textures.ps1`
    (GIMP 3.2.8 batch `python-fu-eval` running `tools\gimp\make_textures.py`, 4 instances, ~20 min; `-Only`,
    `-PackOnly`). Seamless via a 3×3 tiling for every local GIMP filter (GIMP 3 has no wrap edge mode).
  - GIMP gotchas: the first batch start scans plug-ins for minutes; `-b ... --quit` exits cleanly where
    `-b "Gimp.quit()"` hung; PowerShell 5 treats GIMP's stderr greeting as an error under `Stop`; Wikimedia rate
    limits fast API calls.
  - Shader: `triTex` / `texWorld` / `texDist` / `texObject` / `applyTex`. Object-space tiles are in metres
    (`gObjScale` from the instance's x axis); this mattered for scaled unit meshes (spruces).
  - Judgements from the A/B (`studies/r1/s7/ab`, `_a` procedural, `_b` textured): rock, cliffs, boulders, logs,
    wood, bark, brick, asphalt, rink and felt are clearly better textured. Kept procedural or limited: Storybook
    skin, fur; needles keep the procedural bump (dense dark needles) with the texture's brightness only; sand keeps
    little normal relief (a low back-light turned the desert muddy).
- **Water** (ARCHITECTURE "Water"): per-vertex flow data in the bone bytes of static water; flow-mapped ripples and
  foam; stones part the current; refraction and absorption over the bed; the falls curtain (gravity-stretched
  strands); spray. `centroid` water data and an Inf/NaN guard in `PS_Mesh` (a far edge-on water sliver extrapolated
  its data and bloomed into a red glow at the brink).
- **Plate 1 rebuilt round the river** from Wikimedia Commons photographs of the Lower Falls (kept in the session
  folder only; most are CC BY-SA and must never be committed): `waterAt`, `shore`, `bankSlope`, `channel`, the
  smooth-max wall foot, the 0.75 m channel corridor mesh (238–1102 m), two water reaches with their flow, talus
  spruce. Evidence: `studies/r1/s7/water` (two moments 0.5 s apart; `falls_*` four moments of the curtain).
- **Six water sheets fixed:** their paint lambdas took `(x, z, _, n)`, but `MeshData::grid` paints `(x, y, z, n)`.
  The pond on plate 30 was snow; plate 20's ice striped; 11's wet strip, 22's lake gradient and 13's rink corners
  were wrong.
- **Checks at the end of the session:**
  - Clean rebuild from scratch: 0 warnings (129 s). Player `/w /card 0 1`: starts and stays responsive with the
    embedded textures (158 MB working set). Motion study (`studies/r1/motion-study.md`): every measured result
    unchanged (only set build times differ).
  - Both 41-card sheets: `studies/r1/sheet7-s0|s1/_page0..4.jpg`, inspected. A/B montages:
    `studies/r1/s7/ab/_ab_s0|s1_1|2.jpg`. Water: `studies/r1/s7/water/_rivers.jpg`, `_shore.jpg`, `_falls.jpg`.
  - **Performance is unresolved on this laptop:** it ran 40–50 % slower than in session 6 all afternoon, and
    identical runs swung ±25 %. Interleaved medians on Deer/plate 4 (1920×900, 4× MSAA): session-6 build 40–68 ms,
    this build without textures 38–53 ms, with textures 44–54 ms. Plate 1: 60 ms before, 73 ms untextured (the
    0.28 M-triangle channel and water), 80 ms textured. Snow fades its textures by 90 m and needles fetch albedo
    only, to hold the cost down. Re-bench on the desktop (RTX 2080); dynamic resolution covers the player.

### Next session: start here
Everything from session 7 is committed and pushed (`1683b8c`). The sheets were inspected: nothing broke, and the
skaters on plate 30's newly visible pond look right.
1. **Re-bench on the desktop** (RTX 2080) and check the player there: `wp-tool bench 2 4 0 1920 900 4 120`, the same
   for `0 1` and `15 13`, each with and without `WP_NO_TEXTURES=1`. If textures cost too much: fade more materials'
   textures by distance as snow does (`snowNear`), or fetch albedo only (`triTexN(..., false)`) where the normal
   barely shows. Also still open from session 6: does the player exit slowly when closed in its first seconds?
2. **The Lower Falls, closer to the photographs.** The reference photographs are in session 7's folder
   (`C:\Users\lakdu\.copilot\session-state\f65cd5c7-4228-4732-8d94-5256720a1c1c\files\yellowstone_ref`, `ref00`–`ref08`;
   reference only, never commit). What they show and the set still lacks:
   - The curtain is set back in a notch: dark, wet rock on the west, a pale yellow buttress on the east, both
     overhanging it. Our curtain's sides are straight lines against smooth walls.
   - The lower half disappears into a dense, glowing cloud of spray that hides the plunge pool. We have
     particles, but the cloud is thin; a large soft volume (or bigger, slower particles) is needed.
   - Below the falls the river is green-white rapids between grey scree fans. Ours is mostly smooth teal from the
     rim, because foam finer than a pixel averages out. Consider brighter far foam (`cover` in the river shader) and
     more pinch at the fans.
3. **Textures not yet used:** `roof` and `plaster` are loaded but nothing samples them (`M_ROOF`, plastered or painted
   walls). Joshua trees and the elm could use `bark_furrow` (check which material their trunks use).
4. **Water elsewhere:** lakes and the sea (kind 0: plates 14, 20, 23) still use the old two-octave noise; they could
   take the GIMP ripple layer with a slow drift.
5. **Still open from earlier sessions:** the Lantern-walk staging (§0000, Phase G), depot decorations (Village 36–38),
   snow tracks, faces and hands, plate 12's elm crown, 11/25's mountain lower slopes.

## 0000. Session 6 summary (GitHub, firs and staging, study cleanup, contact sheets)
- **Git and GitHub** (the user asked to use their account):
  - <https://github.com/BigSamYork/Winter-Postcards-2>, public, branch `main`. Commits are by
    `BigSamYork <rtdoud@gmail.com>` (the global git identity) with the Copilot co-author trailer.
  - Pushing works through `gh` 2.105, signed in as BigSamYork. It sits in an earlier session's folder
    (`C:\Users\lakdu\.copilot\session-state\b818c7d1-85c2-4bc8-ad74-ad64bd8cdd80\files\gh\bin\gh.exe`) and is the
    global git credential helper for github.com. If that folder goes, reinstall `gh` and run `gh auth login`.
  - **`.gitignore` policy:**
    - `out/` is not tracked.
    - Earlier sessions' study folders (`dev`, `perf`, `whale`, `s3`, `s4`, `sheet1/3/4`) stay local.
    - Every image showing the original's park photographs is listed and never committed: `s4/_c*.jpg` and
      `s4/_final_weak4.jpg`. The original's `ASSET-NOTICES.md` licenses those photos only inside the finished
      show. **Never commit a photo comparison**; keep them in the session folder.
    - `sheet6-*/[0-9]*.jpg` (single cards) and `s6/motion/` (raw frames) stay local. Their pages and contact
      sheets are committed.
  - The `archive/` source snapshots stay. From now on, git history replaces new snapshots.
- **Reference clone of the original** (not in the project): `<session folder>\files\upstream`, shallow, with blobs
  under 512 KB. Useful files are `Code/WinterJourney/Wildlife/forest_check.cpp` (the original's tree-card checks)
  and `journey.hpp` (where the photo trees are dressed in).
- **Trees** (old priority 1), done. The study shows no tree reached deeper than 5 cm on any card (worst was 67 cm):
  - **Finding:**
    - In the original the photo trees are flat cards, present on plates 2, 4 and 29 for the whole card.
    - Its `forest_check.cpp` requires only the deer and the Yeti to stay wholly in front of or behind each card.
    - The bears and the Nativity were never checked. In 3D they walked through the round firs: the plate-4 bear
      cub passed 6 cm from the east fir's trunk.
    - Lifting or slimming the boughs could not fix that.
  - **Set** (`sets.cpp`, `Kit::photoTree`):
    - Each photo fir spreads as wide as its card, using the `left/right` spans in `forest_check.cpp`:

      | Fir | Width ÷ height |
      |---|---|
      | Plate 4 east (model 2) | 94/289 |
      | Plate 4 west (model 3) | 66/106 |
      | Plate 29 974/1114 px and plate 2 cabin (model 1) | 23/56 |
      | Plate 29 584/202 px (model 0) | 91/128 |

    - Each is 75 % as deep toward the lens (`Kit::tree(..., squash)`), so the silhouette is unchanged.
    - The random height jitter is cancelled, so the tips are exactly where the Yeti seats the stars (checked in
      renders `s6/yeti4_*`, `s6/yeti29_*`).
  - **Staging**, approved by the user. Each change is marked `Winter Postcards 2 (3D)`:
    - `photo_trees.hpp`: `firReach`, `firNeed`, `firSpan` and `firBend`, plus the bears' body sizes.
    - `wildlife.hpp` `crossingRoute`:
      - On plate 4, each bear's U-turn pivot keeps clear of the west fir, and the way out bends in front of the
        east fir.
      - On plate 2 the lane bends in front of the cabin fir, as the original already bent it round the stump.
      - Feet stay planted, because the gait samples `route()`.
    - `choreo.cpp` `collection()`: the plate-4 Nativity (home staging only, not the guest) is moved rigidly 0.8 m
      toward the lens (`kNativityForward`).
    - That put the Nativity on the Yeti's star-placing route (through the stable at 26 s, among the kings at the
      west fir). The user chose: **no Yeti on the plate-4 Nativity**. The original already kept deer and bears
      away. The rule is in three places: `visits.hpp`, `show.cpp` (`visits` and `dispatchCalls`, where Y stays
      pending) and `choreo.cpp` (`yeti = -1`).
    - The deer and the Yeti are untouched.
- **Avenue (11, 25):** the shop spanning the cross street (row 591, `crossZ ± 2 m`) keeps only its parts outside the
  gap. Everything carved is beyond the frame edge (`s6/_avenue.jpg`). The Lantern walk went from 22 cm into a wall to
  63 cm clear.
- **Santa's coat** (`characters.cpp`, `coatLong`): the hem is at 45 % from knee to hip, where it was 25 %.
  - **Note:** in profile at the cross street Santa still reads slightly crouched. The original's walk lowers the
    pelvis by `squat` (.034 + .025 × hip height), which bends his short legs about 40° in stance. That is verbatim
    motion. Slimmer trousers might read better.
- **Study** (`tool_main.cpp`):
  - **Trees:** `SpruceShell` (the template's real needle and bark outline). Every vertex of each nearby actor's
    Storybook mesh is skinned and tested. `SetObstacle` now carries `variant`, `sx/sy` and `toWorld/toTree`.
  - **People:** `isBody()` (Cast 0–8, 13 lamb, 22–24; Village 26–29, 34, 35; Workshop 0–1; Wildlife 0–4; Rink) is
    used for spacing, slip and lowest sole.
    - The old 52–189 mm "rider slips" and the Sled card's −23.7 cm sole were the horse's legs (Village 30) and
      locomotive parts.
    - The old Snowballs, Village and Nativity overlaps were props (snowballs, the manger).
  - **Carried:** samples where both soles moved with the root or with each other are counted apart (almost none
    remain).
  - The closest pair, the worst slip and the lowest sole name the actors and the time. Pairs both beyond the
    picture's edges are skipped.
  - `study <out> spacing|obstacles` runs one section. The full study takes about 3 minutes.
  - **Current results:**
    - Clearance: elves on Glacier −0.14 m (side by side, intended); Lantern walk −0.40 m (see next steps); every other
      card ≥ 0.02 m.
    - Slip p99: 0–18 mm. The worst is the Wreath visitor (38 mm) and the Market driver (28 mm), both the original's
      motion.
- **Contact sheets** (Phase D/G, done): `studies/r1/s6/contact_{walking,snowball,deer,bears,skating}.jpg`. Each
  has 8 frames, Storybook above Miniature, with a fixed crop. The raw frames are in `s6/motion/` (local).
- **Tools:**
  - `shots ... bears|yeti t...` calls a guest.
  - `montage --crop x y w h`.
  - `actors ... [bears|yeti]` prints people's hip, knee and sole heights.
  - Seeds are parsed unsigned (the study's seeds exceed 2³¹).
- **Checks at the end of the session:**
  - Clean rebuild from scratch: 0 warnings (416 s, against 85 s in session 5; the machine was busy).
  - Full study: 133 s (`studies/r1/motion-study.md`).
  - Both 41-card sheets: `studies/r1/sheet6-s0|s1/_page0..4.jpg`.
  - Bench, Deer on plate 4: 37.3 fps (session 4: 38).
  - Player `/w /card 12 4` and `/card 16 22`: responsive.
  - **To verify on the desktop:** closing the player 10 s after start took 18.5 s to exit (code 0). Closing after 60 s
    took 0.3 s. This shell has no visible desktop (the window reports `visible=False`), so the delay may come from
    presenting to a hidden window rather than from the player. `main` already calls `ExitProcess(0)` after the
    loop. If it lingers on a real desktop, look for a render-thread wait on a build in progress.
- **Textures:** the user now allows our own GIMP-made textures, used wherever they look better than procedural
  (`PLAN.md` §0, §1). Never derive them from the original's photographs.
  - GIMP 3.2.8 is at `C:\Users\lakdu\AppData\Local\Programs\GIMP 3\bin`. `gimp-console-3.2.exe` runs batch
    scripts, for example
    `-i --batch-interpreter python-fu-eval -b "..."`.
  - Nothing is textured yet. The renderer has no texture path: vertices carry no UVs.

### Next session: start here
1. **Textures** (the user's suggestion, likely the biggest visual gain):
   - **Groundwork:** a texture path in `scene.hlsl`, sampled triplanar in world or object space and keyed by
     material id. Embed the textures as resources like the shaders and load them with WIC (`readImage` exists).
     Give them their own `M_*` ids or a per-material texture slot.
   - **First candidates:** the canyon walls 5–9 and 15 (smooth sheets), plate 1's rock, bark, felt and cloth for
     Miniature, and the snow-crust detail.
   - Author tileable textures in GIMP (batch or by hand). Render A/B against the procedural version and keep
     whichever looks better. Record the comparison in `studies/r1/s7`.
2. **Lantern-walk edge pass:** `AvenueTurn` (`Street/avenue.hpp`) sends entering and leaving walkers along the same
   row 591, so two can meet head-on at the left edge (−0.40 m, less than half of each in view). A staging fix would put
   entry and exit about 0.3 m apart (mark it `Winter Postcards 2 (3D)`).
3. Still open from session 1: depot decorations (Village 36–38), snow tracks, faces and hands polish.
4. Weak plates (from §00):
   - 1: more broken rock; the rim trees read as cut-outs.
   - 12: the elm crown.
   - 11/25: dark forest on the mountain's lower slopes.
   - 5–9/15: the canyon walls are smooth sheets. Textures may solve this.

## 000. Session 5 summary (Glacier decorations, studies, docs)
- **Backup:** the session-4 source is in `archive/r1-s4-end-src/`.
- **Evidence:**
  - Iterations: `studies/r1/s5/` (`z*_*.png` are zoomed crops, `_full.jpg` shows both styles).
  - The 41-card sheets: `studies/r1/sheet5-s0|s1/_page0..4.jpg`.
- **Glacier decorations (old priority 4), done** (`src/world/glacier.cpp`, `glacier.hpp`):
  - `elfPieces()` (`motion/choreo.cpp`) lists the 10 glass balls, 14 strands and 18 garlands with their tree-local
    frames (upstream `garland()`) and commit times:

    | Piece | Commit time |
    |---|---|
    | Glass | visit start + 1.5 |
    | Strand | visit start + 4.75 (fully unrolled) |
    | Garland | start + 3.45 (fully paid out) |

  - The fir (`elfFir`) is built on the spec cone `R(y)`: whorls of fishbone boughs (a main spray plus side sprays,
    with snow loads), a dark core and a leader tuft. The bough tips end about 2 cm beyond the cone, so the hooks,
    strands and garlands (2–12 cm outside it) sit at the tips.
  - `ElfTree` (`ChoreoOut::elfTrees`) carries the position, scale, work clock, live lamp clock, the `lightShow`
    flag and the `moving` pieces.
  - `elfHands()` parks prop bones 2..15 while they carry glass, strands or garlands. The props mesh only has hook
    ornaments, and these bones used to draw a stretched ornament. Instead, it reports their live frames to the world
    layer.
  - Lamps:
    - The 76 garland lamps are split by garland length (2–7 each), for 202 in all.
    - One shared `M_LAMP` sphere; the colour is in `Instance::tint` (× 0.65, because the shader multiplies lamp
      albedo by 4).
    - Colour: `lampColour()` is the spec's §2.11 glint and jewel chase.
    - A warm point light 1.1 m in front of the tree scales with the lamps lit.
  - **Light-show fix:** `elfLampClock` is now the live card clock. It used to freeze at 318.97 s, which stopped the
    chase 9 s in.
  - **Guest crews** (`extras()`): the crew on plates 4, 26 and 29 gets an `ElfTree` at the stage mark, scaled by
    `mark.z`. It is decorated by its work clock, with no light show.
  - The set-22 `glacierFir` instance was removed (the fir is drawn with the choreography).
  - `World::prepare` prewarms the elf meshes on plates 22, 4, 26 and 29.
  - **Measured** (study): the hand-to-tree swap jumps 0.0 mm for all 42 pieces. Lamps lit by show clock: 54 @30,
    94 @60, 137 @100, 162 @150, 171 @200, 202 @260.
  - **Performance** (`wp-tool bench 16 22 s 1920 900 4 120 312`): 62 fps Storybook and 57 fps Miniature, fully
    decorated; 66 fps at 10 s.
- **Other fixes:**
  - Plate 5 sandstone: beyond about 120 m the strata pinch into lenses and the streaks widen (`scene.hlsl` m == 31).
    This removes the plaid.
  - Plate 22: the shore grid is 360 columns, so the diagonal shore no longer stair-steps.
  - Cast skate runners (`art/actors.cpp` case 19/20): the blade bottom is now exactly at the sole point.
- **Sets shared by several stories:** `treadField` takes the union of every deck story on the same set (`deckCards()`
  in `show.hpp`, `setVariant()` in `world.hpp`), since `World::set` shares one set per plate and variant. Props
  placed with it:
  - Avenue sidewalk spruces: the first spot along the kerb whose skirt misses every trodden cell.
  - Plate 2's snag: slid along its row.
  - Plate 29's snow mound: moved from (220, 392) to (150, 392), clear of the elves' stage.
- **Study additions** (`wp-tool study`, about 25 s):
  - **Glacier decorations** (above).
  - **Skate blades:** each skater's own `M_STEEL` vertices are skinned per frame. Median 0.0 mm, p99 0.0–0.1 mm,
    lowest −3.5 to −4.6 mm while carving (upstream allows −7…+4 mm). Separations: 2.42 / 1.94 / 5.19 m.
  - **Set obstacles:** trees are circles (`Kit::tree`: trunk 3.5 %, skirt 30 % of the height). Everything else that
    is `Kit::add`ed rasterises its triangles in the 0.15–1.5 m band into a 10 cm distance field (`SolidField`, only
    when `gSetStudy`).
  - The `Workshop` props actor (model 2) is no longer counted as a person in *Spacing* (its "feet" were ornaments).
- **Tools:** `wp-tool actors <story> <plate> <seed> <time>` lists every actor (world position, picture pixel, scale)
  and the elf trees. `bench` takes an optional start time (9th argument).
- **Docs:** `README.md`, `docs/ARCHITECTURE.md` and `docs/STYLES.md` are new. CHANGELOG and the PLAN checkboxes are
  updated. The clean rebuild from scratch has 0 warnings (85 s).
- **Player:** ran `/w /card 16 22` for 14 s; it stayed responsive and closed cleanly.

### Next session: start here
1. **Set obstacles still hit** (`studies/r1/motion-study.md`, *Set obstacles*):
   - **Plate 4 photo tree (1137, 568) at (3.7, −7.7):**
     - The Nativity sheep (Cast 13) starts inside its bough skirt.
     - The deer, bear and yeti calls pass 24–67 cm into it.
   - **Plate 29 photo tree (584, 545):** the bears pass 20 cm into it.
   - **Plate 2 photo tree (731, 556):** the bears pass 42 cm into it.
   - The photo trees can't move, because the Yeti seats stars at their tips. Options: a narrower `wide` for photo
     trees (young firs with thin lower boughs), or lift the lowest tier so legs pass under it.
   - **Plate 11, Lantern walk (story 19):** 22 cm into a solid near (8.1, −7.9). Check with
     `wp-tool actors 19 11 2654435761 34` against the shop fronts at x = 8.5. It is probably a doorstep or awning
     pole.
2. **Study classification:**
   - The large planted-foot "slips" on Sled 10/26 (187 mm) and Express 9/24 (52 mm) are riders. Skip actors whose
     root moves with a vehicle.
   - Then classify the negative footprint clearances (−0.42 m worst) into intended contacts (dancers holding hands,
     passengers) and real overlaps. The upstream motion is verbatim, so only set or staging fixes are allowed.
3. **Motion contact sheets** (Phase D/G): `shots` + `montage` sequences for skating, walking, snowball and wildlife,
   in both styles.
4. Still open from session 1: depot decorations (Village 36–38), snow tracks, faces and hands polish.
5. Weak plates (from §00): 1 (more broken rock; the rim trees read as cut-outs), 12 (the elm crown), 11/25 (dark
   forest on the mountain's lower slopes), 5–9/15 (the canyon walls are smooth sheets; `M_TUFF`-style ribs).
6. `git init` (no push): planned in Phase H. It was not done, pending the user's go-ahead.

## 00. Session 4 summary (the weak plates, performance)
- **Backup:** the session-3 source is in `archive/r1-s3-end-src/`.
- **Evidence:**
  - Iterations with photo comparisons: `studies/r1/s4/_c*.jpg`.
  - The full 41-card sheets: `studies/r1/sheet4-s0|s1/_page0..4.jpg`.
- **Plate 1 (Yellowstone), rebuilt** (`sets.cpp` case 1):
  - The lens stands on a snowy spur.
  - The river `cx(d)` was traced from the photograph about 127 m below the eye, with the falls at 764 m. The river level
    is `floorAt(d)`.
  - The walls are an asymmetric V: steep and spired on the left, gentler on the right.
  - Ridged noise down the fall line gives ribs, pinnacle crests and partial ribs.
  - The rims are soft, with a plateau rising to a forested ridge.
  - The material is `M_TUFF` (34): vertical streaks and flutes, with snow on the ledges computed in the shader. The
    `M_TUFF` and `M_FORESTFAR` (36) bump detail is not faded with distance (`keepsFarRelief`).
  - `plungeFalls` uses `M_FALLS` (35, animated streaks), with large mist (`SetData::mistScale`).
  - About 4,200 rim spruces, as instances with level of detail.
  - Shadows: `quietShadowRadius` 260 m and a 650 m far cascade.
- **Plate 3 (aerial), rebuilt:**
  - `SetData::camPitch / camPos` raise the lens to 45 m and pitch it −30°. `World::compose` applies this only when a
    set asks.
  - **Safe only because plate 3 has no ground actors, calls or owl.** Never use it on a plate with choreography.
  - Every cabin is placed from the two ends of its front wall in the photo (`A(px,py)` traces a pixel to the ground
    through the pitched camera).
  - Open zones are polygons in photo pixels (`inPoly`). A spruce is dropped if its crown would cover a cabin or the court.
  - The cabins use `BuildingOpts::units = 2` (duplex) and `decks` (entry deck with railings and steps).
- **Plate 12 (town tree), rebuilt:**
  - The street is 18.5 m below the lens, with a ground patch only under the block, so elsewhere "below the horizon"
    shows the navy sky.
  - `townTree` (grand-tree mode 2): dense multicolour bulbs and a white star.
  - The elm is one trunk plus three tilted limb systems from `bareTree(..., generations = 5)`. Five generations add twig
    sprays and a minimum twig thickness.
  - The block is white clapboard (`M_WOOD`) and brick, with `roofSnow = false`.
- **Plate 22 (glacier), rebuilt:**
  - The level snow (the action) ends at a diagonal shore. The shore is 7.6 m out on the left and 11.5 m on the right,
    which keeps it more than 1 m from the Yeti's lane (6.0–6.5 m), the fire (6.1 m) and the elves.
  - The lake is glossy `M_ICE` out to 18.8 m (row 318), then a hidden drop.
  - The range sits 300 m lower:
    - Its crest is traced from the photo's skyline (`crest[]` holds pixel rows).
    - A darker shoulder sits in front on the left.
    - The spurs and gullies catch the moonlight.
  - The aurora episodes are still the upstream behaviour.
- **`mountainRange`** now ramps its near edge to the ground. This fixes the floating band at the end of the avenue
  (11, 25), and the other ranges barely change (checked on 24, 26, 28, 19, 30, 29, 4, 10, 2).
- **Renderer and world:**
  - Shadow focus: a card with no actors now uses `actionCenter` including its y (sets below y = 0 get shadows).
  - Per-set far cascade (`shadowFarFocus/Radius`).
  - **Frustum culling** per pass: bounding spheres against the main view, the reflection and each shadow cascade.
    Skinned actors are never culled.
  - Pitched cameras get a proper DOF focus distance.
- **Spruce level of detail:** `spruce(..., detail)` 2/1/0. `Kit::lod()` picks by on-screen height (>160 px full, >50
  medium) and `Kit::lodScale` biases it (plate 3 uses 0.45). `Kit::eye` must be set when a set raises the camera.
- **Performance** (laptop Iris Xe, 1920×900, 4× MSAA, `wp-tool bench`):

  | Card | fps |
  |---|---|
  | Bears 23 | 67 |
  | Glacier 22 | 52 |
  | Plate 29 | 50 |
  | Deer on plate 4 | 38 (was 20) |
  | Rink 13 | 30 |
  | Plate 1 | 25 |
  | Plate 3 | 21 |
  | Plate 12 | 93 |

  The new plates 1 and 3 are triangle- and overdraw-bound, so dynamic resolution helps them less. The RTX 2080 is fine.
- **Still weak or next:**
  - ~~14 lighthouse~~ and ~~the Zion walls~~ were done in the second half (below).
  - 1: the rock could still be more broken. The rim trees read as a row of cut-outs against the sky.
  - 12: the elm crown is denser than before but still heavier than the photo's fine twigs.
  - 11 and 25: the mountain could use a dark forest colour on its lower slopes (it is grey rock now).
  - 5–9 and 15: the canyon walls are smooth sheets. Plate 1's ribs and spires (`M_TUFF`) would suit them.
- **`tools/devshot.ps1`** now writes to `studies/r1/s4` by default (use `-Dir` to change it).

### Session 4, second half
- **Plate 14 (lighthouse), rebuilt:**
  - The tower's lamp keeps the (308, 106) beacon, now 60 m out.
  - The yellow-brick keeper's house is outlined in coloured bulbs (`BuildingOpts::outlineColour`, `bulbScale` for far
    buildings).
  - The cliff is an extruded wall (vertical joints, a talus foot) with a snowy top and a rock rim. A height field can't
    make a sheer face. The top's drop triangles take their first vertex's paint, which is why the rim is painted as rock.
  - The lake lies 42 m below the eye and ends 152 m out, so it meets the sky at the photo's row 472 (the sky's colour
    continues below the horizon).
- **Canyon 6–9 and 15:**
  - The valley is narrower (`W = 22 + .16 d`) and the walls rise within 30 m, so they stand right behind the far bank
    as in the photos. The far end is low, so sky shows above the V.
  - Moonlight is brighter and the rock a grey-brown rust. The far floor and the low talus are dark brush.
- **Brick** (`M_BRICK`) fades its mortar pattern beyond about 12–34 m, which stops the moiré on distant brick.
- **Ground contact (priority item 2), done:**
  - `treadField(story, plate)` samples the card's choreography (12 seeds, 200 s, guests, bear and Yeti calls) and
    marks the 0.5 m cells under ground-level actors. A chamfer distance field follows.
  - `Kit::flat(h)` draws heights to 0 within 0.6 m, blending out by 2.5 m. Beds deeper than 10 cm (ice, rivers) are
    kept.
  - Applied to plates 23, 30 (the pond bed was lowered to −15 cm under the ice), 20 (frozen), 29/2, 4, 11/25, 31, 24,
    26 and 28/10. The rink, glacier and street sets are level by construction.
  - Measured worst height under a walker: up to 43 cm before (the Wreath door snowbank), 15 cm (avenue sidewalks) and
    10 cm (bear sastrugi). After: **0.0 cm** on every card.
- **Motion study (priority item 3), started:**
  - `wp-tool study studies/r1/motion-study.md` takes about 30 s. It measures ground contact per card, plus clearance,
    planted-foot slip and lowest sole per story/plate (60 s at 30 Hz).
  - Walking feet slip 0–11 mm per frame. The large "slips" are riders carried on vehicles (Express, Cutter, Sled).
  - The Wreath visitor slides up to 29 mm per frame. That is the verbatim upstream motion and is left alone.
  - The low soles are all by design: the Cutter driver's feet in the footwell, the Peek figure ducking behind the
    parapet, and the first frame of Village.
  - Still to add: rink blade gap, and actors against set obstacles.

### Session 4's "next session" plan (Glacier tree decorations): done in session 5, see §000
The notes below were the plan; the implementation differs slightly (the strand commit is at visit start + 4.75, the
lamp tint is × 0.65, the garland lamps are split by length).
Research is done; nothing has been coded yet. The spec is `docs/spec/elves-sled-depot.md` §2.1–2.11.
- **Already drawn:** Workshop model 2's bones 2–16 carry the 14 hook ornaments (and the crown) from the elves' palms to
  their hooks (`art/actors.cpp`, `workshopMesh`). Don't duplicate them.
- **Missing:**
  - The 14 station lamp strands, 9 lamps each (§2.2 `stations`).
  - The 10 station glass balls (stations with `i%7 >= 2`).
  - The 18 festoon garlands (§2.2 `festoons`). Each is a ribbon with bells and candy canes plus the rest of the 202
    lamps, about 4 per garland, bulging outward by `.052 sin(πu)`.
  - The lamp glint and the light show (§2.11).
- **Plan:** add `src/world/glacier.cpp` with `addGlacierDecor(FrameDesc&, Library&, Style, float showClock)`. Call it
  from `World::compose` when `co.glacier`, using `co.elfLampClock`.
  - Everything is tree-local; the world position is `tree (2.11672, 0, -8.23171)` plus the local offset.
  - Each piece becomes visible at its commit time:
    - strand: `visitStart + 5.35`;
    - glass: `visitStart + 1.5`;
    - festoon: `start + 4.48`.
  - `visitStart = {1, 13, 25, 37, 88, 103, 139, 192, 207, 243}` (already worked out from the pause table). Stations 0–6
    use visits 0–6; stations 7–13 use visits 0, 1, 2, 3, 7, 8, 9. Stations 7–10 mirror 0–3 (x → −x), except
    `7.first = (.8009, .605, .0488)`.
  - Lamps: one shared sphere mesh (`M_LAMP`, white vertex colour), one draw item per lamp with the colour in
    `Instance::tint`, so the 202 lamps are one instanced draw.
  - Colour before 309.65: `warm (1.45,.64,.19) * glint`, where
    `glint = .77 + .28 sin(.97T + 2c) + .08 sin(3.03T + c) + .34 pow(sat(cos(1.43T - c)), 9)` and
    `c = floor(4y) + .61 floor(3x)` in tree-local coordinates.
  - From 309.65 the lamps switch to the red/green jewel chase (§2.11).
  - Add a warm point light at the tree that scales with the number of lamps lit.
- Check `tools/build.ps1` picks up a new `.cpp` (object files are named by base file name, and `glacier.cpp` is
  unique). Then verify with `wp-tool shots` on story 16, plate 22 at show clocks 60, 150, 260 and 315.

## 0. Session 3 summary (set rework to match the original plates)
- **All 30 plates were rebuilt or regraded toward their photographs**, most of them as night scenes lit by Christmas lights.
  - Evidence: `studies/r1/sheet3-s0|s1/_page0..4.jpg` (41 cards in each style) and `studies/r1/s3/iter_*.jpg` (the iterations).
  - Compare with the originals in `_orig0..3.jpg` (session folder, see §2).
- **New props** in `src/world/props.*`:
  - `grandTree`: fairy lights, twisted tinsel swags, baubles, crossed star. `grandTreeColour` is the multicolour version.
  - `presentPile`, `brushTuft`, `joshuaTree` and `lighthouse`.
  - `spruce(..., lights)` now takes a mode: 0 none, 1 dense warm white, 2 multicolour.
  - `bareTree(..., lights)` winds bulbs round every limb.
  - `stringLights(..., warmWhite)`.
  - `campfirePit(..., snow)`: the desert fires use `snow = 0`.
  - `building()` options: `outline` (bulbs along the eaves, floor lines and corners), `garland` (+ `garlandY`), and `flatRoof` (cornice and
    parapet). Wide flat fronts get a row of windows.
- **New materials** (`mesh.hpp` + `scene.hlsl`):
  - `M_SANDSTONE` (31): strata from world height.
  - `M_SNOWSCRUB` (32): salt-and-pepper snow over dark scrub.
  - `M_SALT` (33): Voronoi crust.
- **Sky:** `SkyDesc::milkyWay` (plate 19).
- **Engine:**
  - The point-light limit is now **48** (`kMaxLights` in `frame.hpp`; it must match `scene.hlsl`).
  - `World::compose` keeps the lights nearest the action when a card has more.
  - `SetEnv::bloom` (night ×1.6) and `SetEnv::waterGlow` (the milky long-exposure canyon river).
  - The night presets were re-balanced: a dim moon key, dark sky, and practical lights carry the image. There is a new `envCanyonNight`
    and `envFrostDusk` (blue hour over frosted forest: 29, 30, 24, 3, 10, 28).
- **Set helpers in `sets.cpp`:**
  - `Kit::litSpruce(px, basePy, topPy, ...)` sizes a tree from photo pixels.
  - `Kit::clearView(p, nearDepth, lo, hi)` keeps near trees out of the middle of the frame.
  - `Kit::forestSnow` and `forestTint`.
  - `polyDist` (river and valley polylines) and `terrace`.
- **What each plate is now:**
  - 5–9, 15: Zion canyon night (red terraced walls, sand beach, river, grand tree and presents, the fire on the sand). 5 is the overlook,
    with three rock masses over a black void.
  - 4, 26: clearings ringed by golden-lit spruces, with a dark forest slope behind.
  - 11, 25: the night avenue (outlined facades, garlands, lit sidewalk spruces; 11 has wet asphalt that mirrors the lights).
  - 13: the **city rink** (lilac ice, white boards, bulb-wrapped bare trees, multicolour tree, glowing huts, white lamps, facades).
  - 21: brick main street seen from above street level, with the sign and garland. The street is 4.5 m below the eye; the Peek figure
    looks over the third shop's parapet.
  - 14: lighthouse on the cliff (its lamp is the (308,106) beacon).
  - 17: the cabin gable outlined in lights.
  - 19: salt flats with the Milky Way.
  - 12: multicolour town tree with a brick block.
  - 16: Grand Canyon rim at sunset, with the fence and tree.
  - 18: Joshua Tree at dusk with the moon.
  - 20: the shore point with coloured lights (ShoreSkate keeps the frozen version).
  - 29, 30, 2: the cabin glowing beyond the meadow (on 2 the clearing falls away from 9 m).
  - 3: a lodge circle in a forest basin.
  - 1: a gorge with golden walls.
  - 10, 28: the red glazed double door with the open landscape to the left.
  - 22, 24, 31: regraded.
- **Choreography safety:** the action zones keep flat y = 0 ground where the actors walk. Terrain only rises or falls beyond them (2: from 9 m; 4, 26: from
  17–30 m; 29, 30: toward the distant cabin).
- **`tools/devshot.ps1 -Plates a,b -Story n -Style s [-NoBuild]`** builds, then writes `studies/r1/s3/p<plate>_st<story>_s<style>.png`.
- **Performance (Iris Xe, 1920×900, 4×MSAA):**
  - Bears 23: 44 fps.
  - Deer on plate 4: 20 fps.
  - Rink 13: 18 fps.
  - The cost is the thousands of tiny emissive bulb spheres, not the light count (capping lights at 24 changed nothing). Dynamic
    resolution covers the laptop. If the RTX 2080 ever drops below 100 % scale, replace the bulb spheres with an instanced point-sprite
    pass.
- **Still weak or to iterate:**
  - 1 (the gorge reads as blocky): it needs eroded spires and a proper falls.
  - 3 (the basin is mostly forest).
  - 12 (the tree and building need better placement).
  - 22 (the mountains are flat-shaded).
  - The canyon walls could take more strata contrast in Storybook.

## 1. Where things stand (as of session 2; still valid)

**Build:** `build.cmd` (no arguments = Release; fixed this session). Incremental; a full build takes about 2.5 min.
Object files are named by **base filename**, so two `.cpp` files must never share a name (that's why the whale mesh lives
in `art/whale_model.cpp`). Set `$env:WP_SHADER_DIR="C:\temp\WinterPostcards\shaders"` to load shaders from disk at run
time; without it the copies embedded at build time are used.

**`out\WinterPostcards.exe`: the player is DONE and verified interactively** (`src/app/player_main.cpp`, `player.hpp/.cpp`):
- **Modes** (as 1.4.5):
  - Show is borderless and topmost on the cursor's monitor.
  - `/w` opens a window with client area (60,60)–(1060,529).
  - `/garage`.
  - `/s` (or `.scr` with no arguments) is the saver, which exits on input.
  - `/c` shows the about box.
  - `/p <hwnd>` is the preview.
- **Dev options:** `/storybook`, `/miniature`, `/seed n`, `/card story plate`.
- **Keys** (auto-repeat ignored):
  - From the original: Right/Space fade, N/PgDn cut, P/Pause, B/Y calls with the original labels, 1–9/0/A holds, G garage, Esc.
  - New:
    - **S** switches style, with a 0.8 s dissolve.
    - **F/F11/Alt+Enter** toggles full screen and window.
    - **F1** shows the key list.
    - **F2** shows fps, GPU ms per postcard, render resolution and card id.
    - **F12** saves a PNG to `Pictures\Winter Postcards 2`.
- **Preferences:** `HKCU\Software\Winter Postcards 2`, values `SceneHold` (as the original) and `Style`. This is deliberately not the
  original's key, so the two apps don't interfere.
- **Background preparation (`Preparer`):**
  - It builds the set and every actor mesh for the current and next card, in both styles, over each card's whole clock
    range, including bear and yeti call guests. It uses `World::prepare`, which resolves meshes exactly as `compose` does.
  - `JourneyClock::tick(dt, mayCue)` delays a cue until the next card is ready, so there are no hitches.
  - The next card is found by copying the clock and calling `cue()`; the route is deterministic.
- **Rendering:**
  - The picture is 1280:600, letterboxed with garage framing.
  - The internal resolution is the picture size × a dynamic scale (100/85/72/60/50 %). The scale holds one postcard inside 85 % of a
    60 Hz frame, so crossfades may run near 30 fps.
  - An RTX 2080 (the user's show PC) should stay at 100 %. This laptop (Iris Xe) runs at 50–60 %.
- **Thread safety fixes:**
  - `bindOf()` scratch is now `thread_local`.
  - `World::set` builds per set through `call_once`, without holding the global lock.

**Renderer performance (this session):**
- A depth pre-pass, so the material shader runs once per pixel. Dithered instances sort last and use `PS_DepthClip`.
- Analytic-gradient value noise (`vnoiseD`) for bump mapping.
- 8-tap PCF computed once per pixel.
- A cheap reflection pass with no bump, glints or PCF.
- Cached shadow DSVs.
- Result: the mesh pass is 3–13× faster.
- `Renderer::profiling` gives per-pass GPU timestamps; see `wp-tool bench`.

**Snow "dashes" fixed:**
- The cause was the bump normal facing away from the camera at grazing angles.
- `shadeSurface` now fades the bump at grazing angles and with distance, and keeps normals camera-facing.
- **`SV_IsFrontFace` is not reliable for these meshes.** Flip a normal only when `!front && dot(N,V)<0`.

**Whale (user request, this session):**
- A storybook bowhead in the Polar night / Arctic Shore plate (23). It's in `art/whale_model.*` (mesh, 1/5 scale, drawn ×5) and
  `world/whale.*` (performance).
- **Cycle** (every 42 s, the first 7–12 s into the card, alternating direction):
  1. It surfaces head first with white water.
  2. A **fountain of water**: a ballistic jet with crown arcs, splashes, sparkles and mist.
  3. Two smaller **sprays** from the blowhole.
  4. It cruises.
  5. An arching fluke-up dive, with drips and a splash.
- Plate-23 floes now leave the lead clear (z −24…−13 in view), and the sky and water were regraded toward the photo
  (lilac water, blue-grey sky, sun ~9° up).
- Evidence: `studies/r1/whale/whale_sequence_s0/s1.jpg`, `_sprays.jpg`.

**`out\wp-tool.exe` commands:**

| Command | What it does |
|---|---|
| `shot`, `sheet`, `portrait`, `lineup`, `inventory` | As before |
| **`bench <story> <plate> [style w h msaa frames]`** | Prepare time, choreography cost, per-pass GPU ms, fps |
| **`shots <prefix> <story> <plate> <seed> <style> t1 t2 …`** | Many moments from one studio (fast) |
| **`montage <out.jpg> <cols> <thumbW> <dir|files…>`** | Labelled contact sheet (WIC + GDI) |

## 2. KEY FINDING: the sets do not match the original plates (next big job)
- The 30 original plate photos (from the 1.4.4 EXE's `PLATES02` resource) were extracted **for reference only** to the session
  folder `C:\Users\lakdu\.copilot\session-state\15bee6ed-0dcc-41eb-bf7a-4eb30cc49b60\files\plates\` as `plateNN.png` and
  `maskNN.png`, with contact sheets `_orig0..3.jpg`. **Do not copy them into the project.** Look, then model in 3D.
- `studies/r1/sheet1-s0|s1` hold the current 41-card renders and the `_pageN.jpg` contact sheets.

**Most plates are NIGHT scenes lit by warm Christmas lights; the first-pass sets are mostly daytime.** What each plate really is:

| Plate | What the photo shows |
|---|---|
| 1 | Yellowstone Grand Canyon in daylight: golden canyon walls, the falls, a teal river; an ornament tree at the left edge (mine is a whiteout) |
| 2 | Blue night; huge snow-laden spruces frame a glowing cabin with lit trees in the distance; stars |
| 3 | AERIAL view of a snowy cabin village: a red lodge, a lit tree in the centre circle, forest |
| 4 | Night: golden lit spruces (warm string lights) in a snow clearing, dark forest, dark canyon wall |
| 5 | Black night sky, red Zion canyon walls, a giant decorated tree with a star (the sleigh flies over it) |
| 6–9, 15 | Zion canyon river at night: sandy bank, dry brush, a river with rocks, a **big decorated Christmas tree with presents** and a campfire ring on the sand. Mine puts the fire IN the river: wrong. |
| 10 | Red double door with a wreath on a log cabin at dusk; snowbank |
| 11, 25 | Banff-like avenue at night: golden lit facades, lamps, lit trees, a snowy mountain at the end |
| 12 | Blue night: tall multicolour-lit tree, a brick building, a bare tree |
| 13 | **City Christmas rink at night** (also `pak101/img002`): string-lit bare trees, a big decorated tree, market huts, white boards, glossy lilac ice. Mine is a daytime forest pond: rebuild it. |
| 14 | Lighthouse on a rock cliff at night (Split Rock), with lights; deep blue sky and lake |
| 16 | Grand Canyon at sunset; a decorated tree on the rim with a rail fence |
| 17 | Night snowy forest; a cabin roof outlined with lights at the bottom |
| 18 | Joshua Tree desert at dusk: decorated tree, Joshua trees, boulders, moon |
| 19 | Salt flats with a decorated tree under the Milky Way; mountains |
| 20 | Superior shore at blue hour: snowy point with colourful lights reflected in the water |
| 21 | Brick main street at night (sign), lights |
| 22 | Moonlit frozen glacier lake with mountains |
| 23 | Arctic sunset (OK now) |
| 24 | Snowy log cabin with frosted spruces, dusk |
| 26 | Lit Christmas trees in a snow clearing at dusk |
| 28 | Red door at dusk |
| 29 | Daylight frosted meadow, glowing cabin, mountains |
| 30 | Plate 29 plus a fence and a skating pond |
| 31 | Brick cottages at blue hour, lit trees, a log cabin with a wreath |

Reusable assets the rework needs:
- A **grand decorated Christmas tree** (lights, garlands, baubles, star) **with presents**, for plates 5–9, 12, 15, 16, 18, 19 and 3.
- Lit-spruce string lights.
- Red sandstone canyon walls, a lighthouse, Joshua trees, a salt-flat polygon crust.
- Night city facades, a rink with boards and market huts.

Other notes:
- Lighting classes are in `docs/spec/scenes.md` §3 (warm/sun/cool) but the photos set the mood. Use night envs with strong practical
  lights for the night plates.
- Keep the anchors (`k.G(px,py)`, photo trees, fire rigs, lanes): the choreography is staged against these pixels.

## 3. Key decisions and learnings (still valid from session 1)
- **The motion is verbatim upstream** in `src/motion/upstream` (MIT). Never modify it. `choreograph()` is the adapter.
- **Upstream conventions:** characters face +z, and +x is the character's left. The lamb, horse, locomotive, cutter, sleigh and
  toboggan face +x. **The camera equals upstream `Lens`:** never move it; move the set instead.
- Photo trees (the Yeti seats stars at .99·h):
  - Plate 29: (974,488) h1.38 and (584,545) h1.56. For Snowballs they move to (1114,488) and (202,545).
  - Plate 4: (1137,568) h1.78 and (518,545) h1.50.
  - Plate 2: (731,556) h1.28.
- Particle actors: Village 25 (steam) and Cast 18 (snow powder).
- Overlay actors share their owner's pose: Cast 28/29, 19/20 and 200/201 (`lastBody`).
- Windows macros: never name variables `near`/`far`.
- Claudia canon:
  - A glossy black bob with heavy bangs, falling straight from the ears.
  - One streak on her right (−x): clay-orange #D97757 in the canon; Christmas red or green per visit here (session 8,
    the user's choice). A clay star clip on her left (+x).
  - An AI ugly-Christmas sweater, its chip marked "AI", its back a green A and a red I between snowflakes (session 8,
    the user's choice).
  - Realistic face and hair in both styles since session 8 (references in the session folder, never committed).
- Second style: "Stop-Motion Miniature" (Laika / Rankin-Bass). Animated on twos, tilt-shift, felt, clay, cotton. The whale is
  a painted clay puppet with cotton-wool and glass-bead spray in this style.

## 4. Remaining work (priority order)
1. ~~Set rework to match the original plates~~ **First pass done in session 3** (§0). **Weak plates 1, 3, 12 and 22 were
   redone in session 4** (§00). Next: the weak list in §00 (14, the Zion walls, polish on 1 and 12).
2. ~~**Ground contact**~~ **Done in session 4** (§00): `Kit::flat` and the tread field, measured by `wp-tool study`.
3. **Motion study** (`wp-tool study`, started in session 4; it writes `studies/r1/motion-study.md`):
   - Done: ground contact, actor–actor clearance (footprints), planted-foot slip, lowest sole.
   - ~~The rink blade gap~~ and ~~actors against set obstacles~~: **done in session 5** (§000).
   - To do: skip vehicle riders in the slip measure, classify the clearance overlaps, contact sheets made with
     `montage` (§000 "Next session").
4. **Still open from session 1:**
   - ~~Glacier tree decorations~~: **done in session 5** (§000).
   - Depot decorations (Village 36–38).
   - Snow tracks.
   - Faces and hands polish.
5. **Docs:** ~~README, CHANGELOG, `docs/ARCHITECTURE.md`, `docs/STYLES.md`, `PLAN.md` checkboxes~~ **done in session
   5**. Still to do: git init (no push), pending the user's go-ahead.

## 5. Gotchas
- The incremental build follows `#include "..."` only. Delete `out/obj` to force a full rebuild.
- `Library` and set meshes are never freed (process lifetime). The player exits with `ExitProcess` to skip joining busy
  workers.
- The `computer-use` tool reports "user input detected" when the user's mouse-wiggler or F15 sender is active. Re-read the
  state and retry.
- My testing must not leave the user's preferences changed: reset `SceneHold` with A, and `Style` to 0.
