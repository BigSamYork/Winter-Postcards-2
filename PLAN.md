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
* No third-party code or runtime dependencies. Assets: only the GIMP-made textures below (committed, embedded).
* Our own textures made in GIMP are allowed (user approval, session 6), including ones made from public-domain (CC0)
  scans (session 7, at the user's request; `textures/SOURCES.md`).  For each surface, use whichever looks better, texture or procedural, judged on rendered
  comparisons.
* Every visual claim is backed by a rendered PNG that has been inspected.
* Every motion claim is backed by a numeric study report produced by the program itself.

## 1. Technology decision

| Choice | Reason |
|---|---|
| **C++17** | Same language as upstream, so motion formulas port directly. Deterministic, fast. |
| **Direct3D 11 + HLSL (runtime `D3DCompile`)** | Same API family as upstream. It ships with Windows, so there's nothing to install. The **WARP** software device allows headless rendering for studies and CI. |
| **Win32 + WIC** | Window, keyboard, and PNG/JPEG writing with no dependencies. |
| Procedural or textured, whichever looks better | Meshes, skies, snow, and motion are generated in code. Materials are shader code plus our own GIMP-made textures (session 7: 26 layers, from CC0 scans and GIMP's own noise), triplanar-mapped. |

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
- [x] Verified by: `--study` numeric report + motion contact sheets (session 6: `studies/r1/s6/contact_*.jpg`, walking, snowball, deer, bears and skating, both styles)

### Phase E — Sets and stories (all 41 postcards)
- [x] All plates modelled as 3D sets (session 3: reworked to match the original photographs)
- [x] All 23 stories staged
- [x] Verified by: `--sheet` renders every postcard in both styles; each image inspected (`studies/r1/sheet3-s0|s1`, session 4: `sheet4-s0|s1`)

### Phase F — Show and player
- [x] Route (41 cards per round, no adjacent setting), journey clock, 3.2 s crossfade
- [x] Keys: Right/Space, N/PgDn, P/Pause, A, 0–9, B, Y, G, **S (style)**, F (fullscreen), H/F1 help and revision history, F2 stats, F12 picture, Esc (asks first)
- [x] `/w`, `/garage`, `/s` (screensaver), `/c`, `/p hwnd` command line
- [x] Verified by: interactive run (windowed, full screen, keys, labels, F12 file) — route study still to add

### Phase G — Motion studies and iteration
- [x] Spacing: no two characters' bodies overlap (pairwise capsule clearance > 0) in any story (aside from the
      Glacier elves standing side by side, elbows touching at −0.14 m, intended). Session 10 (Agent B): Story 19 /
      Plate 11 (`Gifts`, formerly noted as Lantern walk) fixed in `choreo.cpp` (−0.40 m → +0.14 m, 0.0 mm added slip,
      0 obstacle hits). No actor reaches into a tree (> 5 cm: none).
- [x] Skating: blade on ice (gap ≤ 1.3 mm when grounded), min centre separation ≥ upstream values (session 5: median 0.0 mm, p99 0.0–0.1 mm; separations 2.42 / 1.94 / 5.19 m against 2.31 / 1.85 / 5.10)
- [ ] Walking: planted-foot slip ≤ 2 mm, never both feet airborne, head bounce < 14 mm (adults). Session 6: p99
      0–18 mm, with the worst being the original's own motion (the Wreath visitor and the Market driver). The old
      52–189 mm "rider" figures were non-person rigs.
- [x] Contact sheets for skating, walking, snowball, and wildlife in both styles (session 6)
- [x] At least three review → fix → re-render iterations on visuals

### Phase H — Delivery
- [x] README (build, controls, styles), CHANGELOG, docs updated (`README.md`, `docs/ARCHITECTURE.md`, `docs/STYLES.md`)
- [x] Clean build from scratch, run every check, on git (session 6: clean rebuild 0 warnings, full study, player
      run, bench; published to GitHub `BigSamYork/Winter-Postcards-2` at the user's request)

### Phase I — Graphics polish (session 7 on)
- [x] Texture path: texture arrays, triplanar in world and object space, embedded, `WP_NO_TEXTURES` A/B (session 7)
- [x] Textures made in GIMP from CC0 scans and GIMP's own noise; sources recorded (`textures/SOURCES.md`)
- [x] A/B of textured against procedural, both styles; keep whichever looks better (`studies/r1/s7/ab`)
- [x] Flowing river water and an animated waterfall (plates 1, 6–9, 15)
- [x] Plate 1's river and shoreline rebuilt from photographs of the Lower Falls
- [ ] Performance re-checked on the desktop with textures (the laptop's numbers were too noisy in session 7;
      session 8 on the laptop: plate 1 45 ms, textures +2–3 ms)
- [x] The Lower Falls' notch, spray cloud and far rapids (session 8, `studies/r1/s8/falls`)
- [x] Unused textures (`roof`, `plaster`) in use; lakes and the sea textured (session 8)
- [x] Start-up: shaders precompiled at build time (44 s → 2–4 s, session 8)
- [x] Claudia: realistic face and hair in both styles, red/green streak per visit, "AI" sweater (session 8)
- [x] First release on GitHub: the Windows player .exe (session 8)
- [ ] Remaining weak spots: ~~plate 12's elm, 11/25's mountain slopes, depot decorations (Village 36–38), snow
      tracks~~ (done, session 10 Agent A); ~~Claudia's hands~~ (done, session 10 Agent B); still open: other
      characters' faces and hands
- [x] Photographic backdrops from public-domain photographs (session 9): 1 (photo-first, animated falls and river),
      6–9/15 (Zion), 21 (Trempealeau hybrid: the river and taller bluffs), 22 (Lake McDonald), 23 (Chukchi Sea)
- [x] Background trees are real trees cut out of CC0 photographs (session 9; expanded to 11 cards from 5 PD/CC0
      photographs with soft terrain blob shadows in session 10)
- [x] Backdrops still to do (session 10, Agent A): 5 (Zion overlook), 16 (Grand Canyon winter sunset), 18 (Joshua Tree
      dusk), 19 (Death Valley range), 11/25 (Mount Rainier), 2/17/24/29 (Mount Robson), 14/20 (Lake Superior Pictured
      Rocks headland), 4/10/26/28/30/31 (alpine crest); plate 12 bare American elm crown rebuilt; plate 21's shop
      fronts rebuilt after the 1888 Hankey Building, 1895 Masonic Building, and Trempealeau Hotel
- [x] **Signs need text** (session 10, Agent A): `tools/make_signs.py` renders 20 RGBA sign textures (RCDATA 900–919,
      `M_SIGN` on `t8`, no font files committed) reusing Winter Postcards 1's wording — plate 21's 12 Driftless town
      names picked per visit (`H(0xc39d5a17) % 12`), plate 24 `EVERGREEN` station & Evergreen Express train boards,
      plate 26 `CUTTER LANE` and `SLED HILL` boards (with icicles on bones 1–12), and plate 25 `CANDLE & CLOVE` and
      `SOLSTICE MILL` boards. Evidence: `studies/r1/s10/signs/_signs_v3.jpg`.

### Phase J — Christmas scene transitions (session 9: requested; spec `docs/spec/transitions.md`)
The user's specification, kept verbatim in `docs/spec/transitions.md`, is the design. It applies only to the 3.2 s
card-to-card fades. The 0.8 s **S** style switch stays a plain dissolve. Each transition adapts to the style: smooth
in Storybook; on twos in Miniature (progress stepped to 12 fps), with felt, cotton-wool, paper and glitter edges.
Shapes are aspect-corrected (1280:600), and the choice is deterministic from the route seed (`/seed <n>`).

How the code stands today, where the spec assumes something else (checked in session 9):
- The fade is drawn by `Renderer::present(..., t)` → `PS_Blend`. Its progress is passed in `dof.w`, not `frame.x`.
  `present()` builds its own `PostCB`, so `frame.xyzw` and `grade1.zw` are free there, and the style and time must
  be filled in.
- The player (`player_main.cpp` ~283) eases the progress (`ease(phase / fadeSeconds)`) before `present()`. The
  transitions want the raw progress and must shape it themselves.
- Slot 1 (`src1`) is the incoming card, rendered live every frame of the fade. That is good for actor wipes and
  match-cut dollies: both cards keep moving.
- Actors available for wipes: Claudia, the horse (Village rig 9 and 30), Santa's sleigh (cast prop 15) with
  reindeer (Wildlife 6), deer, polar bears, the owl and the yeti. There is no fox, wolf, moose or flock of birds;
  those need new models or are left out.

- [x] **J1 — Selection and plumbing:** a `Transition` id and a seed per fade, chosen in `JourneyClock` (weighted
      ~50 % atmospheric, ~25 % actor wipes, ~25 % match-cut and postcard; no two actor wipes or match-cuts in a row;
      no id repeated within 5 cards). `present()` passes the id, seed, aspect, style, time, raw progress and the
      extras (`transitionExtra`). F1 or the study can list the route's transitions. The S dissolve is unchanged.
- [x] **J2 — Shader transitions in `PS_Blend`:** Whiteout Snowfall Surge (§2.1), Frost Wipe (§2.2), Christmas Bokeh,
      Postcard Slide-In, then Golden Starburst, Candlelight Ember, Page Turn, Ribbon Unwrap and Snow Globe (§5), plus
      the classic crossfade. Each is checked by a `wp-tool` contact sheet of frames through the fade, in both styles.
- [x] **J3 — Foreground actor wipes (§4):** a `wipeTex` RGBA target, the actor staged close to the lens with its own
      walk, trot or flight cycle, a soft trailing wipe edge and snow spray. Claudia walk-past, horse and sleigh,
      Santa's sleigh with reindeer, a deer or bear crossing, the owl swooping. In Miniature the actor and the edge are
      stepped on twos. Cost is measured with `bench`.
- [x] **J4 — Match-cut zoom (§3):** anchors per card (present, tree, animal, water) with screen positions. Tier 1
      is the screen-space zoom in `PS_Blend`, used only when the next card shares a category. Tier 2 (a 3D camera
      dolly) for hero pairs, if the lens rules allow: the cards' cameras otherwise never move.
- [x] **J5 — Verification:** contact sheets of every transition in both styles, a seeded route listing that checks
      the anti-repetition rules, the player run windowed and full screen, and a frame-time check during actor wipes.

Notes from the user's Gemini review (`docs/WinterPostcards2_GeminiCodeReview.md`, checked against this code in
session 9). The "Step 1 transition plumbing" it reviews (`TransitionPicker`, `quantizeProgress`, `WP_TRANSITION`)
is not in this repository yet; its advice is kept for J1-J3:
- Quantised progress must land exactly on 1.0 at the end (use an integer step count, or return 1 at t >= .9999).
- The no-repeat window must shrink to the number of eligible transitions, or early rollouts fall back to the
  crossfade every few cards.
- Composite `wipeTex` premultiplied (`scene * (1 - a) + wipe.rgb`); clamp any `WP_TRANSITION` override to [0, 1].
- Already handled (checked): `Present` device-removed exits with a message; `ResizeBuffers` unbinds the back buffer and
  guards 0 x 0 (minimised windows wait); environment variables use `GetEnvironmentVariableA`; every `fxc`/`cl`/`rc`/
  `link` call checks its exit code; the shader clock is the card's own (it resets each card), so no long-run drift.
- Worth doing with J3: GPU timestamps around the two fading slots (`bench` already times passes per card).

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
- **Session 6:**
  - Published to GitHub: `BigSamYork/Winter-Postcards-2` (public). Images showing the original's photographs are
    never committed.
  - Photo firs sized to the original's tree cards. Staging changes (marked in the code) so that bears and the Nativity
    clear the firs. The study tests skinned meshes against the real spruce outline: no tree is reached deeper than
    5 cm.
  - Avenue cross street opened. Santa's coat shortened.
  - The study now counts only bodies, names pairs, and skips both-off-screen pairs. The big "rider slips" were
    non-person rigs.
  - Motion contact sheets in both styles. GIMP textures allowed.
  - Evidence: `studies/r1/s6`, `studies/r1/sheet6-s0|s1`.
  - **See `docs/HANDOFF.md` §0000 for the exact state and next steps.**
- **Session 7 (graphics):**
  - Material textures: 26 GIMP-made layers (19 from CC0 ambientCG scans, 7 from GIMP's own noise and strokes),
    triplanar in world or object space, per style, embedded in the executables. A/B against the procedural look in
    `studies/r1/s7/ab`.
  - Running water with a flow field (rivers 1, 6–9, 15), the Lower Falls animated, the Yellowstone river channel
    and shoreline rebuilt from photographs of the falls.
  - Six water sheets fixed (their paint read y as z: plate 30's pond was snow).
  - Evidence: `studies/r1/s7`, `studies/r1/sheet7-s0|s1`.
  - **See `docs/HANDOFF.md` §00000 for the exact state and next steps.**
- **Session 8:**
  - The Lower Falls in their notch with a spray cloud and whiter rapids; plaster and roof textures in use; lakes and
    the sea textured; shaders precompiled (start-up 44 s → 2–4 s).
  - Claudia's face and hair realistic in both styles (from claudia.gallery's face sheets), her streak Christmas red
    or green per visit, "AI" on her sweater.
  - Merged through a pull request on GitHub and published the Windows .exe as a release.
  - Evidence: `studies/r1/s8`, `studies/r1/sheet8-s0|s1`.
  - **See `docs/HANDOFF.md` §000000 for the exact state and next steps.**
- **Session 9 (backdrops, trees, water, Defender, and Christmas transitions):**
  - Defender false-positive signals reduced (manifest, version info, CFG, no `bcrypt`).
  - The snowman's extra arms removed; ugly Christmas vests on the cubs; the whale bends through a rolling dive, rides
    lower and splashes with its flukes.
  - Water: lakes and the sea glassy and reflective like the original's photographs; silky rivers.
  - Photographic backdrops (public domain) on plates 1, 6–9, 15, 21, 22, 23; background trees cut out of CC0 photos.
  - Phase J (J1–J5) implemented and merged from `session-9-transitions` per `docs/spec/transitions.md`: deterministic
    seeded picker (`src/show/transitions.hpp|cpp`) with ~50/25/25 category weights and zero anti-repetition violations
    across 841 checked fades; raw progress and `transitionExtra` plumbed to `PS_Blend` while keeping the 0.8 s **S**
    style switch a plain unstepped dissolve.
  - All 10 shader transitions (Crossfade, Whiteout Snowfall, Frost Wipe, Christmas Bokeh, Candlelight Ember, Postcard
    Slide-In, Golden Starburst, Storybook Page Turn, Gift-Wrap Ribbon, Snow Globe Shake), Tier 1 Match-Cut Object Zoom
    across all 4 anchor categories (Tree, Present, Water, Animal), and all 6 foreground 3D actor wipes (`wipeTex` 4×
    MSAA premultiplied matte pass: Claudia walk-past, Horse & Sleigh, Santa's Sled + 4 Reindeer, Deer, Polar Bear +
    Cub, Snowy Owl) with Storybook motion blur and Stop-Motion Miniature 12 fps on-twos stepping + tactile edges; `fxc`
    now builds with `/WX`.
  - Evidence: `studies/r1/s9`, `studies/r1/s9/transitions/` (42 dual-style contact sheets plus `route-check.txt`),
    `studies/r1/sheet9-s0|s1`.
  - **See `docs/HANDOFF.md` "Session 9" for the exact state and next steps.**
- **Session 10 (Agent A — places, signs, Trempealeau, backdrops, depot, tracks, tree cards; Agent B — transitions merge, follow-ups, Claudia's hands, Story 19 staging; merged into `session-10`):**
  - **Agent A (`session-10-sets`):**
    - Painted sign lettering (`tools/make_signs.py`, 20 RGBA textures embedded as RCDATA 900–919, `M_SIGN` on `t8`):
      plate 21's 12 Driftless town names picked per visit (`H(0xc39d5a17) % 12`), plate 24 `EVERGREEN` station and
      train boards, plate 26 `CUTTER LANE` and `SLED HILL` boards, and plate 25 `CANDLE & CLOVE` / `SOLSTICE MILL`.
    - Rebuilt downtown Trempealeau (plate 21) after the 1888 Hankey Building, 1895 Masonic Building (with Peek on the
      low annex parapet), and white clapboard Trempealeau Hotel.
    - Added 8 new public-domain / CC0 photographic backdrops (`zion_overlook`, `grand_canyon`, `joshua_tree`,
      `death_valley`, `rainier_peak`, `robson_ridge`, `superior_shore`, `alpine_crest`), rebuilt plate 12's bare
      American elm crown, implemented depot decorations (Village 36–38), added plate 26 Cutter and Sled snow tracks,
      and expanded photo tree cards to 11 (from 5 photographs) with soft terrain contact blob shadows.
  - **Agent B (`session-10-polish`):**
    - Merged `session-9-transitions` into `session-9` (`261a3c6`) and removed the transitions worktree and branch.
    - Balanced foreground wipe lighting across daylight and moonlit photographic backdrops; verified Polar Bear wipe
      frequency (3.8 % over 5,000 fades); froze the outgoing card's shadow cascades and planar reflection after
      `t > 0.6` (`RenderReuse`).
    - Sculpted realistic five-fingered hands for Claudia (`realHands`, `M_SKINFINE`) in both styles and verified on
      portrait, macro close-ups, Sled Hill, Superior, Parcel Visit and the Claudia wipe.
    - Fixed Story 19 / Plate 11 walker and `ParcelVisit` collisions in `choreo.cpp` (−0.40 m → +0.14 m clearance,
      slip unchanged, 0 obstacle/tree hits).
  - **Combined verification (`session-10`):** clean rebuild (0 warnings under `fxc /WX`), both 41-card sheets
    (`studies/r1/sheet10-s0|s1`), full motion study (`studies/r1/motion-study.md`), `transition-batch all` (42
    sheets), `route` checks, player `/w` + `/c`, benchmarks, and Defender scan.
  - Evidence: `studies/r1/s10/` (`signs/`, `trempealeau/`, `backdrops/`, `matchcut/`, `polish/`),
    `studies/r1/sheet10-s0|s1`, `studies/r1/motion-study.md`.
