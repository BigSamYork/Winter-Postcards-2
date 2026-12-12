# Winter Postcards 2: performance improvement plan

**Start with Ribbon Rink's bulbs and the Deer-to-Rink fade.** Making the rink cheaper helps both ordinary playback and every transition that includes it. Do not start by lowering texture quality, disabling reflections, or simplifying Santa's wipe actor.

Scope: player performance on Windows (D3D11), macOS (Metal), and Linux (OpenGL 4.5). The source baseline is [`main` at `10cb867`](https://github.com/BigSamYork/Winter-Postcards-2/commit/10cb86700eab52d5b00ad41306c468146225db1b) (session 15 merged). Session 15 changed `shaders/scene.hlsl` (including the Yellowstone water in `PS_Sky`), `src/world/sets.cpp`, `src/world/world.cpp`, and `src/world/glacier.cpp`. The figures below are **historical session-10 measurements**, not timings from this revision. All improvement targets are proposed.

## Why start here?

The [session-10 handoff](HANDOFF.md) records these Intel Iris Xe results with textures on, Storybook style, and 4x MSAA:

| Workload | Render size | Recorded time |
|---|---:|---:|
| Yellowstone, story 0 / plate 1 | 1920 x 900 | 4.99 ms median |
| Deer, story 2 / plate 4 | 1920 x 900 | 20.72 ms median |
| Ribbon Rink, story 15 / plate 13 | 1920 x 900 | 33.46 ms median |
| Santa wipe, Deer to Ribbon Rink | 1280 x 600 | 43.60 ms total median; 5.13 ms wipe pass |
| Same wipe | 1920 x 900 | 97.82 ms total median; 8.09 ms wipe pass |

At the larger size the foreground actor accounted for only about 8% of the transition time. Optimizing it alone cannot close the gap to a 33.3 ms fade frame. The old run also found all three single cards *faster* with textures enabled. An earlier session found that the rink's cost was "the thousands of tiny emissive bulb spheres, not the light count (capping lights at 24 changed nothing)". Recheck all three findings on the current revision. Keep Yellowstone as a control, not an assumed cheap card: its `PS_Sky` water animation grew in session 15.

### Code facts that shape the plan (checked at `10cb867`)

- **The rink's static set is one mesh.** [`Kit::add`](../src/world/sets.cpp) appends every plate-13 prop (boards, bare trees, the multicolour tree, catenaries, huts, lamps, facades) into a single `stat` mesh. [`World::compose`](../src/world/world.cpp) submits that mesh as one shadow-casting draw with a single bounding sphere, so no bulb can be culled on its own. The [D3D11 renderer](../src/render/renderer.cpp) draws it six times a frame: two shadow cascades, a reflection depth pre-pass and colour pass at half resolution, then a main depth pre-pass and colour pass.
- **Most bulbs are on the trees, not the catenaries.** In Storybook the multicolour [`grandTreeColour`](../src/world/props.cpp) adds about 2,000 fairy bulbs (9.5 m x 210 per metre). Each of the six lit `bareTree`s wraps a bulb roughly every 1.4% of its height along every limb. The seven catenaries add 427. Each bulb is a 30–48-triangle sphere. With the default 1020 px focal length at 22–38 m, a bulb is roughly 1–4 card pixels across: small, but not subpixel.
- **Shadow maps are fixed** at two 2048² `D32` slices (16 MiB each). Dynamic resolution never reduces shadow cost.
- **The far shadow cascade is static per card.** The sun direction, far-cascade focus, and far-cascade radius are per-set constants, and set geometry does not move. Only the near cascade follows the actors.
- **The outgoing card is already frozen** after 60% fade progress on all three backends (`RenderReuse::Capture`/`Frozen`), so its shadows and reflection are reused.
- **Only Windows has dynamic resolution and profiling.** The macOS and Linux players render at the full picture size (clamped to 640–2560 px wide) with no scale controller, no `bench`, and no per-pass GPU timing.

## 1. Establish a repeatable baseline before changing the renderer

Use a clean Release checkout of the pinned revision and its embedded assets. Run the following in PowerShell from the repository root. They use the existing [benchmark tool](../src/app/tool_main.cpp) (Windows/D3D11 only), not proposed commands.

```powershell
.\build.cmd Release
$tool = '.\out\wp-tool.exe'
foreach ($style in 0,1) {  # Storybook, Miniature
    & $tool bench 0 1   $style 1920 900 4 120 10
    & $tool bench 2 4   $style 1920 900 4 120 10
    & $tool bench 15 13 $style 1920 900 4 120 10
    & $tool bench 16 22 $style 1920 900 4 120 312  # fully decorated Glacier fir
    & $tool bench-wipe crossfade $style 1920 900 4 120
    & $tool bench-wipe santa     $style 1920 900 4 120
    & $tool bench-wipe santa     $style 1280 600 4 120
}
```

- **Hardware and run discipline.** Start on Iris Xe or a named comparable integrated GPU. Confirm on the project's RTX 2080 reference, or name the discrete GPU used instead. Record:
  - commit, GPU, driver, and power mode
  - actual resolution, MSAA, and style
  - start time
  - whether hardware or WARP was used

  Keep shader/texture overrides unset. Interleave five baseline and five candidate runs on the same machine, and report the median of the run results with their range. Keep cold-start measurements separate.
- **What the tools report today.**
  - `bench` reports prepare time, average CPU compose time, mean GPU time per pass (`shadows`, `reflection`, `sky`, `meshes`, and so on), and synchronized frame median/p95. Its printed fade FPS is an *estimate*, and its triangle and draw counts are main-view inputs from frame 0, not what each pass submits after culling.
  - `bench-wipe` draws the fixed Deer (2/4) to Ribbon Rink (15/13) pair and freezes the outgoing card after 60%, as the player does. It waits for the GPU between stages and reports **medians only**: two cards together, wipe, blend, and total.

  Neither tool measures frames reaching the display.
- **First tooling change (its own PR, before any renderer change):**
  - Both tools: export per-frame CSV rows with p95/p99 summaries, and keep these diagnostic waits out of the player.
  - `bench`: add triangles and draws actually submitted per pass, plus the emissive-bulb (`M_LAMP`/`M_BLINKLAMP`) share of triangles.
  - `bench-wipe`: time outgoing card, incoming card, actor, and blend separately, with `Renderer::profiling` on for each card. Tag every row with its progress, before or after 60%, and mark the capture frame.
  - macOS/Linux: add a minimal `--bench` mode to each port, using Metal command-buffer GPU start/end times and `GL_TIME_ELAPSED` queries. The alternative is a written Metal System Trace / RenderDoc procedure. Without one of these, the port results in section 3 cannot be measured.
- **Presented-frame trace.** Capture this separately, on a 60 Hz display, during a seeded route. The route must include a card fade, an `S` style switch, and a first visit to a photo plate. Log actual render size and scale, presented intervals, frames over 50 ms, and process-launch-to-first-postcard time (not time to splash). Use the same route, cue times, and starting style before and after.

**Decision criteria**

| Test | Proposed acceptance target |
|---|---|
| Fixed quality, Iris Xe class, 1920 x 900 | First milestone: reduce Ribbon Rink single-card p95 and Santa-wipe total p95 by **at least 20% each** against the new baseline. Score each style separately. A lower render scale does not count. |
| Live player, 60 Hz | Aim for p95 presented intervals of **16.7 ms on single cards, 33.3 ms during fades**. Windows: report the scale used to get there. macOS/Linux: report the native render size, since there is no scale controller. Count frames over 50 ms; do not infer success from average FPS. |
| Regression control | On the same hardware, investigate any unaffected case slower by more than the larger of **5% or 0.5 ms** at p95. If run-to-run variation obscures the result, repeat rather than declaring a win. |

## 2. Reduce the cost of the two live cards

| Order | Experiment and reason | Evidence needed to keep it |
|---|---|---|
| **A1. Measure the bulbs** | Use the new per-material counts to find the bulbs' share of plate 13's `stat` triangles in each style. As an upper bound on the gain, run a diagnostic-only build that drops bulb triangles from `stat` while leaving point lights unchanged. | If the upper bound is under about 10% of rink p95, skip A2/A3 and go to B. |
| **A2. Bulbs stop casting shadows** | In `buildSet`, route `M_LAMP`/`M_BLINKLAMP` triangles into a second static mesh drawn with `shadow = false`. They stay in the reflection and main view. Emissive bulbs a few pixels across cast no visible shadow, so this removes them from both cascades at no visual cost. It is the cheapest change and applies to every lit plate, not just the rink. | `shadows` pass time and p95 fall. Matched shots show no change in tree, board, or skater contact shadows. |
| **A3. Cheaper bulb geometry** | Replace the 30–48-triangle spheres with a cheaper emissive primitive: either a low-triangle shape oriented at set-build time (the camera never moves within a card, as [`Kit::lod`](../src/world/sets.cpp) already assumes for spruces) or the instanced point-sprite pass an earlier handoff proposed. Keep per-bulb colour, twinkle, bloom, and reflected bulbs. | Triangles submitted per pass, and `reflection`/`meshes` time plus p95. Reject if the rink loses sparkle, or if bulbs flicker or vanish at 50% render scale or in Miniature. |
| **B. Shadows and transitions** | Compare `crossfade` and `santa` on the same pair, with the timing split from section 1. The outgoing freeze already exists; do not count that saving again. Shadow cost does not shrink with render scale, and the far cascade's light transform and static casters are fixed for a card's life. So prototype a per-slot cache of the far cascade's static-caster depth (`S.stat`, `S.inst`): build it once per card and slot, then each frame copy it into the live slice and draw only moving casters. This helps single cards as well as fades. Keep the near cascade fully live. Budget 16 MiB per cached slice. If reflection leads instead, apply A3 to the reflected view first. | Single-card and fade p95, including the capture frame. Check skating reflections, contact shadows, card changes, resize, and style switches for stale depth. Keep the existing path if the copy costs more than redrawing. |
| **C. Follow the measured pass** | If `sky` rather than geometry leads on photo plates, [`PS_Sky`](../shaders/scene.hlsl) computes the procedural sky before blending in the photograph. Test skipping that work only where sampled photo coverage is fully opaque. Keep the current blend at partial coverage, and keep the water animation unstepped. If CPU submission leads instead, [renderer culling](../src/render/renderer.cpp) recomputes each frustum plane's length inside the per-instance loop, and the sort, instance, bound, caster, and mask vectors are reallocated every frame. Normalize once per plane per pass and keep persistent scratch buffers before attempting a larger batching rewrite. | Ship only the branch the pass trace supports. For the shader change, compare photo-mask edges, waterfall motion, and mirrored views. For the culling change, compare visible instance sets and CPU submission p95. |

Keep the [dynamic-resolution controller](../src/app/player_main.cpp) (Windows only) separate from these fixed-quality experiments. It holds one card's GPU time (elapsed time divided by card count) under 85% of the refresh interval, so fades are deliberately allowed to run slower. If fixed-quality gains still miss the *live* fade budget, test budgeting total fade GPU time against 33.3 ms. Retain the single-card budget and the scale hysteresis. Record scale changes and render-target reallocation hitches alongside frame time. Fixed-quality wins matter most on macOS and Linux, which have no controller to fall back on; porting one is a separate decision, outside this plan.

## 3. Remove first-visit stalls without moving them to startup

- **Windows:** The [backdrop cache](../src/render/backdrop.cpp) holds one global mutex while a missing backdrop is decoded, mipmapped, and uploaded. The render thread takes that mutex twice per card render (colour and water mask), so a playing card can wait behind the preparer building the next card's backdrop ([`World::prepare`](../src/world/world.cpp)).
  - Trace lock wait while `A` plays and `B` prepares.
  - If confirmed, publish a per-ID slot under the map lock and build outside it, as `World::set` already does with `call_once`.
  - A ready hit for A must no longer wait for B, and two requests for B must still build it only once.
  - The tree-card and sign-card caches use the same pattern; leave them alone unless the trace shows them.
- **Linux:** [Mesh upload](../src/linux/gpu_gl.cpp) is deferred to first bind. Backdrops are worse: `backdropTexture` returns null on any thread without a GL context, so `World::prepare` never warms them. The first draw decodes, mipmaps, and uploads the photograph on the GL thread.
  - Measure first-visible-frame upload bytes and time.
  - If they cause spikes, decode and mipmap on the preparer, then drain uploads on the GL thread within a measured time budget before cueing the card.
  - Do not trade a shorter first frame for a longer cue delay: record both.
- **macOS:** The [Metal renderer](../src/macos/renderer_metal.mm) has persistent instance and bone buffers with grow-on-demand helpers, but `render()` and `renderWipe()` allocate fresh local buffers on every call. Particles also get a new buffer every frame that has them.
  - If allocation shows up in a Metal System Trace, use a growable upload ring with separate slices per card and wipe.
  - Recycle a slice only after GPU completion.
  - Verify no poses are overwritten during a two-card fade.

For each affected backend, compare five fresh-process launches to the same first card, plus a warm revisit. Aim for **no new frame over 50 ms attributable to preparing the next card**, with no regression in first-postcard or cue latency. Track peak CPU/GPU memory over two repeated route rounds in both styles. A faster result that keeps allocating after the same assets are warm is not a win.

## 4. Release gates

1. **Visual and motion parity:**
   - On Windows, use `wp-tool shots` and `transition-batch` for same-seed, same-time before/after comparisons in both styles. On macOS and Linux, use the players' `--shot` mode.
   - Inspect rink bulbs on and reflected in the ice, Yellowstone water, the Split Rock lighthouse cutout, the Glacier lamp chase, and Santa's wipe silhouette.
   - Also watch motion; a contact sheet cannot reveal shimmering bulbs or a frozen river.
   - Preserve Miniature's 12-pose cadence, continuous water, the 3.2 s card transitions, and the smooth 0.8 s style dissolve.
   - Use the [visual-fixes checklist](REMAINING-FIXES.md) and [transition specification](spec/transitions.md) as guardrails, not as a new art backlog.
2. **Platform parity:** run the existing [Windows, Metal, and OpenGL build/smoke workflow](../.github/workflows/build-release.yml). It does not prove rendering on its own:
   - The Windows job only builds and hashes the executable.
   - The macOS smoke shot passes even when no image is produced.
   - The Linux job renders a single plate-14 frame on Mesa llvmpipe.

   Attach a real rendered image from each affected backend by hand, or tighten the workflow first. Use named physical GPUs for timing; WARP and llvmpipe can catch rendering mistakes but cannot certify hardware speed.
3. **Rollout:**
   - Land the benchmark reporting first, then one optimization per change.
   - Attach before/after frame-time rows, the worst fade frame, the actual render size and scale, and matched visual evidence.
   - Re-rank the remaining work after each accepted change, and drop experiments that miss their target or alter the show.
