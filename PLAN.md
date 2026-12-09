# Winter Postcards 2 — Master Execution Plan

This is the working document the build is executed from. Each phase has concrete
exit criteria. Checkboxes are ticked only after the criterion has been **verified**
(compiled, rendered, or measured). Rendered evidence goes under `studies/<revision>/`.

## 0. Honest status reset (r1 start)

The first attempt (`archive/r0-scaffold/`) was planning documents plus C++ that had
**never been compiled**. It depended on GLFW/GLM/CMake, and none of those are installed on the
build machine. Its "50 % complete" status reports were wrong. Revision r1
restarts the code with these constraints:

* Has to compile with the tools that are actually present: MSVC 14.51 and Windows SDK 10.0.26100.
* No third-party dependencies, assets, or downloads.
* Every visual claim is backed by a rendered PNG that has been inspected.
* Every motion claim is backed by a numeric study report produced by the program itself.

## 1. Technology decision

| Choice | Reason |
|---|---|
| **C++17** | Same language as upstream, so motion formulas port directly. Deterministic, fast. |
| **Direct3D 11 + HLSL (runtime `D3DCompile`)** | Same API family as upstream. It ships with Windows, so there's nothing to install. The **WARP** software device allows headless rendering for studies and CI. |
| **Win32 + WIC** | Window, keyboard, and PNG/JPEG writing with no dependencies. |
| Procedural everything | All meshes, materials, skies, snow, and motion are generated in code. No photos or models. |

The engine layers above `render/` (motion, show, world, art) are API-agnostic, so a
later revision can add a Metal or Vulkan backend without touching choreography.

## 2. The two styles (live toggle: **S**)

| | **Style A — "Storybook 3D"** (stylised, DreamWorks-feature look) | **Style B — "Stop-Motion Miniature"** (Laika / classic Christmas-special look) |
|---|---|---|
| Proportions | Exaggerated: larger heads, hands, and eyes; chunky silhouettes; tapered limbs | Puppet-realistic: slightly oversized heads, real-world limb ratios, felt and clay construction |
| Surfaces | Smooth subsurface skin, soft fur sheen, saturated cloth | Clay with fingerprint micro-normal, felt fuzz, cotton-wool snow, glitter, painted wood |
| Light | Warm key + cool fill + strong rim, soft shadows, bloom | Practical "set" lights: tighter warm key, bulb flicker, crisper shadows |
| Camera / post | Deep focus, cinematic grade, gentle vignette | Tilt-shift depth of field, film grain, slight gate weave |
| Timing | Smooth 60 Hz motion | **Animated on twos** (12 poses/s) with tiny per-frame "boil", the way stop-motion handles motion |
| Why Christmas | Feature-animation holiday special | Rankin/Bass and Laika: the classic Christmas TV-special look |

Motion, timing, routes, and choreography are **identical** in both styles because
they come from the same deterministic motion engine. Only the rendering differs.

## 3. Source layout (designed for multiple revisions)

```
WinterPostcards/
  PLAN.md  README.md  CHANGELOG.md  VERSION  build.cmd
  src/
    core/     math, hashing/noise, image writing (WIC)
    render/   D3D11 device, meshes, renderer, post-processing
    art/      styles, materials, procedural mesh library, character "dressers"
    motion/   skeletons, gaits, skating, snowball, wildlife, work (elves, builders, sleds)
    world/    sets (one builder per plate) and stories (cast per story)
    show/     route shuffle, journey clock, visits/guests (upstream semantics)
    app/      Win32 player, offline shot/sheet/study modes
  shaders/    HLSL, embedded into the exe as resources
  docs/       spec/ (upstream motion specs), ARCHITECTURE.md, STYLES.md
  studies/<revision>/   rendered evidence + motion-study reports per revision
  archive/    previous revisions kept for reference
```

Revision management: `VERSION` holds the revision (`2.0.0-r1`). Each revision adds a
`CHANGELOG.md` entry and a `studies/<rev>/` folder. Builds go to `out/`, which is not tracked.

## 4. Phases and exit criteria

### Phase A — Specification (parallel agents)
- [x] `docs/spec/skating.md`
- [x] `docs/spec/walking-cast.md`
- [x] `docs/spec/snowball-snowman.md`
- [x] `docs/spec/wildlife.md`
- [x] `docs/spec/elves-sled-depot.md`
- [x] `docs/spec/scenes.md`

### Phase B — Engine foundation
- [x] `build.cmd` compiles a warning-clean exe with MSVC (session 5: clean rebuild from scratch, 0 warnings)
- [x] D3D11 device (hardware, with WARP fallback); offscreen render to PNG
- [x] Camera that reproduces upstream lens model (horizon px, focal px, eye m)
- [x] Mesh builder: ellipsoid, capsule, tapered limb, cone, box (rounded), torus, lathe, terrain grid
- [x] Instanced renderer + shadow map + HDR + bloom + tonemap
- [x] Sky (gradient, sun/moon, stars, aurora), fog, snowfall particles
- [x] Planar reflection for ice/water
- [x] Verified by: test-scene PNG, inspected

### Phase C — Characters (both styles)
- [x] Human skeleton + FK; adult/child/elf/Santa/Claudia proportions
- [x] Outfits: coats, scarves, hats, mittens, boots, skates, sweaters
- [x] Animals: polar bear (adult/cub), reindeer, horse, owl, yeti, lamb
- [x] Verified by: character line-up sheet in both styles

### Phase D — Motion engine (from specs)
The upstream choreography is ported verbatim (`src/motion/upstream`), so these are the original's motions.
- [x] Walking gaits (adult, child, loaded, elf) with planted feet
- [x] Skating repertoire (all figures) for Ribbon, Pond, and Superior
- [x] Snowball game (5 courts) + snowman build
- [x] Wildlife: bear play, reindeer crossing, yeti + stars, owl, sleigh flight
- [x] Elves tree decorating + light show; sled hill; cutter; express (session 5: the decorations and the light show are drawn)
- [ ] Verified by: `--study` numeric report (done) + motion contact sheets (still to make)

### Phase E — Sets and stories (all 41 postcards)
- [x] All plates modelled as 3D sets (session 3: reworked to match the original photographs)
- [x] All 23 stories staged
- [x] Verified by: `--sheet` renders every postcard in both styles; each image inspected (`studies/r1/sheet3-s0|s1`, session 4: `sheet4-s0|s1`)

### Phase F — Show and player
- [x] Route (41 cards per round, no adjacent setting), journey clock, 3.2 s crossfade
- [x] Keys: Right/Space, N/PgDn, P/Pause, A, 0–9, B, Y, G, **S (style)**, F (fullscreen), F1 keys, F2 stats, F12 picture, Esc
- [x] `/w`, `/garage`, `/s` (screensaver), `/c`, `/p hwnd` command line
- [x] Verified by: interactive run (windowed, full screen, keys, labels, F12 file) — route study still to add

### Phase G — Motion studies and iteration
- [ ] Spacing: no two characters' bodies overlap (pairwise capsule clearance > 0) in any story (measured: footprints still overlap by up to 0.42 m on 9 stories; see `studies/r1/motion-study.md`)
- [x] Skating: blade on ice (gap ≤ 1.3 mm when grounded), min centre separation ≥ upstream values (session 5: median 0.0 mm, p99 0.0–0.1 mm; separations 2.42 / 1.94 / 5.19 m against 2.31 / 1.85 / 5.10)
- [ ] Walking: planted-foot slip ≤ 2 mm, never both feet airborne, head bounce < 14 mm (adults) (measured p99 slip 0–11 mm on walking cards)
- [ ] Contact sheets for skating, walking, snowball, and wildlife in both styles
- [x] At least three review → fix → re-render iterations on visuals

### Phase H — Delivery
- [x] README (build, controls, styles), CHANGELOG, docs updated (`README.md`, `docs/ARCHITECTURE.md`, `docs/STYLES.md`)
- [ ] Clean build from scratch, run every check, git-ready (no push) (clean build and study done in session 5; `git init` not done yet)

## 5. Work log
- **Session 1:**
  - Specs extracted (`docs/spec/*`, Phase A done).
  - Engine foundation done and verified (Phase B).
  - Characters for every actor id done in both styles (Phase C first pass), including Claudia to the gallery canon
    with her AI sweater.
  - Original choreography ported verbatim and running for all stories (Phase D, via `src/motion/choreo.cpp`).
  - All plates have a first-pass set (Phase E first pass).
  - Not started: player app (Phase F), studies (G), polish, docs.
- **Session 2:**
  - Player app finished and verified (Phase F): modes, keys, background card preparation, dynamic resolution, overlay.
  - Renderer made 3–13× faster (depth pre-pass, cheaper shading).
  - Snow-dash artefact fixed.
  - The 41-card sheet was rendered and compared with the extracted original plates. **Most sets need a rework to match the
    photos (night, Christmas lights).** See HANDOFF §2.
  - Added on request: a whale that surfaces, blows a fountain and then sprays, and dives in Polar night (both styles).
- **Session 3:**
  - Set rework: all 30 plates rebuilt or regraded toward the original photographs (night scenes, Christmas lights).
  - New props: grand decorated tree, presents, lit spruces and bare trees, lighthouse, Joshua trees, outlined facades.
  - New materials: sandstone, snow-scrub, salt crust. Milky Way sky. 48 point lights.
  - Evidence: `studies/r1/sheet3-s0|s1`.
- **Session 4:**
  - The weak plates were rebuilt against their photographs:
    - 1: the Yellowstone gorge and falls.
    - 3: an aerial village, with a raised and pitched lens because no actors use the plate.
    - 12: the town tree, the elm and the block.
    - 22: the traced skyline and a diagonal shore that keeps the elves' ground level.
  - The avenue's floating mountain was fixed.
  - Spruce levels of detail and per-pass frustum culling roughly double the fps of forest cards on the laptop.
  - Lighthouse (14) and canyon (6–9, 15) reworked.
  - Ground contact: terrain flattened under every card's walkers (measured 43 cm → 0 cm).
  - First motion study: `studies/r1/motion-study.md`.
  - Evidence: `studies/r1/s4`, `studies/r1/sheet4-s0|s1`.
- **Session 5:**
  - The Glacier fir rebuilt to the spec's needle cone. The elves' decorations are drawn as they hang them: 10 glass
    balls, 14 lamp strands and 18 garlands, 202 lamps in all, with the twinkle and the red/green light show.
  - The visiting elf crews bring their fir.
  - Fixes: the ornament mesh drawn in place of strands and garlands, the light show freezing, the Cast skate blades,
    plate 5's plaid rock, plate 22's stepped shore.
  - Sets shared by several stories are cleared and flattened for all of their walkers.
  - The study gained the glacier, skate-blade and set-obstacle sections.
  - README, ARCHITECTURE and STYLES written. Clean rebuild: 0 warnings.
  - Evidence: `studies/r1/s5`, `studies/r1/sheet5-s0|s1`.
  - **See `docs/HANDOFF.md` §000 for the exact state and next steps.**
