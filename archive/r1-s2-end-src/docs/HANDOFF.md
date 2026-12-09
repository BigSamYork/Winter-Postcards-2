# HANDOFF: Winter Postcards 2 (session 2 → next session)

Read this first, then `PLAN.md`. Everything listed as done below was compiled, run and inspected.

## 1. Where things stand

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
  - One clay-orange #D97757 streak on her right (−x); a clay star clip on her left (+x).
  - An AI ugly-Christmas sweater.
- Second style: "Stop-Motion Miniature" (Laika / Rankin-Bass). Animated on twos, tilt-shift, felt, clay, cotton. The whale is
  a painted clay puppet with cotton-wool and glass-bead spray in this style.

## 4. Remaining work (priority order)
1. **Set rework to match the original plates** (§2), with night lighting first. Re-render `wp-tool sheet` for both styles and
   compare side by side with `_origN.jpg`.
2. **Ground contact:** the choreography assumes flat y = 0 ground; the sets use rolling terrain (up to ±10 cm near the action).
   Flatten the terrain under the trodden area: sample the choreography for every story and guest on the plate when the set is
   built. Measure it in the motion study.
3. **Motion study** (`wp-tool study`):
   - Actor–actor clearance.
   - Rink blade gap; soles are bind points 17/18 on bones LANKLE(5)/RANKLE(11).
   - Planted-foot slip.
   - **Actor vs set obstacles** (add obstacle footprints in `Kit::add` and `Kit::tree`).
   - Foot vs terrain height.
   - Output: `studies/r1/motion-study.md` plus contact sheets made with `montage`.
4. **Still open from session 1:**
   - Glacier tree decorations (202 lamps and garlands; see `docs/spec/elves-sled-depot.md` §2.11).
   - Depot decorations (Village 36–38).
   - Snow tracks.
   - Faces and hands polish.
5. **Docs:** README (build, controls, styles), CHANGELOG, `docs/ARCHITECTURE.md`, `docs/STYLES.md`, `VERSION`, `PLAN.md` checkboxes; git
   init (no push).

## 5. Gotchas
- The incremental build follows `#include "..."` only. Delete `out/obj` to force a full rebuild.
- `Library` and set meshes are never freed (process lifetime). The player exits with `ExitProcess` to skip joining busy
  workers.
- The `computer-use` tool reports "user input detected" when the user's mouse-wiggler or F15 sender is active. Re-read the
  state and retry.
- My testing must not leave the user's preferences changed: reset `SceneHold` with A, and `Style` to 0.
