*Note: the links and images in this document may point to external sources. Please review them before opening.*

# Winter Postcards 2 — Christmas Transition Specification

This document defines the visual design, timing, style-adaptation rules, and Direct3D 11 implementation plan for the Christmas-themed postcard transitions in **Winter Postcards 2**. It covers pure post-processing shader transitions, camera match-cut zooms, and full-screen 3D actor wipes built on top of the project's existing procedural actors and animations.

---

## 1. Architectural Foundation

Winter Postcards 2 renders two 1280×600 postcard slots (`src0` and `src1`) and blends them inside `PS_Blend` in `shaders/post.hlsl` over a **3.2-second** card-to-card crossfade, alongside a **0.8-second** live art-style switch (`S` key) between **Storybook 3D** and **Stop-Motion Miniature**.

### Core Design Rules

- **Preserve the Style Switch:** Keep the 0.8-second `S`-key style switch as the existing clean dissolve so live A/B comparisons between **Storybook 3D** and **Stop-Motion Miniature** remain crisp and unobstructed. Apply the festive transition catalog exclusively to the 3.2-second card-to-card transitions.
- **Dual-Style Adaptation:** `cbuffer Post` already exposes `style` (`grade1.z`) and `time` (`grade1.w`). Every transition must adapt automatically to the active style:

- **Storybook 3D:** Smooth 60 fps interpolation, soft volumetric edges, warm optical bloom, and cinematic motion blur.
- **Stop-Motion Miniature:** Quantize transition progress $t$ to 12 fps "on twos" (`floor(t * 38.4) / 38.4` across the 3.2-second window) with tactile paper, felt, cotton-wool, and glitter edge treatments.
- **Aspect-Ratio Correctness:** Because the postcard canvas is wide ($1280 \times 600$, aspect ratio $\approx 2.133:1$), all radial distances, flakes, frost crystals, and bokeh shapes in `PS_Blend` must scale UV coordinates by `float2(aspect, 1.0)` so circular forms do not stretch into ovals.
- **Deterministic Playback:** Transition selection must be driven by the route `seed` in `JourneyClock` (`show/show.cpp`) so `/seed <n>` runs remain 100% reproducible.

---

## 2. Shader-Based Atmospheric Transitions

These transitions execute entirely inside `PS_Blend` in `shaders/post.hlsl` with zero extra geometry passes and negligible GPU overhead.

### 2.1 Whiteout Snowfall Surge

**Concept:** Snowfall steadily intensifies across `src0` until a dense, swirling blizzard whites out the screen; at peak whiteout, the scene swaps to `src1`, and the snowfall subsides to reveal the new postcard.

Phase | Progress ($t$) | Visual Behavior

**1. Flurry Build** | `0.00 – 0.38` | Multi-layered procedural snow (3 parallax depth layers: distant fine drift, mid-ground flakes, large near-lens flakes) ramps up in density, fall speed, and diagonal wind shear. A cool blue-white atmospheric veil gently lifts scene blacks.

**2. Peak Whiteout** | `0.38 – 0.62` | Snow density and soft haze reach ~95–100% opacity across the 1280×600 frame. Underneath the peak whiteout (`t = 0.45 – 0.55`), `src0` crossfades cleanly to `src1`.

**3. Clearing Reveal** | `0.62 – 1.00` | Wind slackens and snow density tapers back to zero, leaving `src1` crisp and clear while a few lingering foreground flakes drift out of frame.

- **Shader Implementation Notes:**

- Generate 3 tiled hash-grid snow layers with different UV scales and wind velocities, modulated by a bell-curve intensity envelope $I(t) = \sin(\pi t)^{1.4}$.
- Tint the whiteout haze slightly toward the average sky luminance of `src0` and `src1` (e.g., warm cream-white for daylight cards, cool moonlight-blue for night cards) so the peak whiteout never feels harshly blown out.
- **Style Adaptation:**

- *Storybook 3D:* Soft radial-gradient flakes with diagonal motion stretch and subtle volumetric fog bloom.
- *Stop-Motion Miniature:* Chunkier, softly dithered cotton-wool flakes stepped at 12 fps with a slight paper-grain texture over the whiteout haze.

---

### 2.2 Frost Wipe (Crystallize & Defrost)

**Concept:** An icy, crystalline frost edge sweeps across `src0`—refracting and fogging the glass like a frozen winter windowpane—and then defrosts across the frame to reveal `src1`.

Phase | Progress ($t$) | Visual Behavior

**1. Frost Advance** | `0.00 – 0.50` | A sweeping directional or inward-creeping wavefront advances across the canvas. Ahead of the solid frost band, branching ice ferns (layered Voronoi + ridged FBM noise) spiderweb across `src0`, refracting UVs slightly and desaturating colors into icy blues.

**2. Frosted Band** | Sweeping edge | Within the active frost band, `src0` is blurred and replaced by a semi-opaque frosted-glass layer with subtle specular ice glints along crystal ridges.

**3. Defrost Reveal** | `0.50 – 1.00` | A warm trailing defrost edge follows behind the frost band, melting the ice crystals away to uncover `src1`, accented by a faint warm condensation sheen along the melt line.

- **Shader Implementation Notes:**

- Use a directional sweep coordinate $w(u, v) = u \cdot \cos\theta + v \cdot \sin\theta$ (seeded per transition so wipes can travel left-to-right, right-to-left, or diagonally) perturbed by multi-octave frost noise $n(u, v)$.
- Apply a small normal-map-style UV offset derived from the gradient of $n(u, v)$ inside the frosted zone to simulate real glass refraction.
- Swap from `src0` to `src1` at the opaque midpoint of the frosted band so no hard seam is ever visible.
- **Style Adaptation:**

- *Storybook 3D:* Smooth crystalline refraction with delicate sparkling highlights along the defrost rim.
- *Stop-Motion Miniature:* Stepped 12 fps frost growth with a frosted-acetate / mica-glitter shimmer aesthetic.

---

## 3. Camera & Match-Cut Transition

### 3.1 Match-Cut Object Zoom (Zoom-In / Zoom-Out)

**Concept:** The view smoothly zooms into a recognizable focal object in `src0`—such as a **wrapped present**, **evergreen/Christmas tree**, **woodland animal**, or **water surface**—until the object fills the frame, seamlessly cuts/blends to a matching object in `src1`, and zooms back out to reveal the new postcard.

Phase | Progress ($t$) | Visual Behavior

**1. Push-In** | `0.00 – 0.45` | Exponential ease-in zoom centered on the screen-space anchor $(u_0, v_0)$ of the focal object in `src0`, paired with subtle radial motion blur and shallow depth-of-field softening at the frame edges.

**2. Match-Cut Midpoint** | `0.45 – 0.55` | At peak magnification (where texture/color of the shared object fills the screen), execute a fast, luma-matched crossfade from `src0` to `src1`. Optionally apply a brief color-harmony tint bridge if the two objects differ in lighting temperature.

**3. Pull-Back** | `0.55 – 1.00` | Exponential ease-out zoom pulling back from the matching anchor $(u_1, v_1)$ in `src1` until the full 1280×600 composition settles into place.

#### Supported Match-Cut Object Categories

1. **Present / Gift Box:** Zoom into wrapping paper or ribbon bow on one card; pull out from a gift under a tree or in a sleigh on the next.
2. **Tree / Evergreen:** Zoom into snow-laden pine boughs or twinkling ornaments; pull out from a forest fir or the Glacier Christmas tree.
3. **Animal:** Zoom into the silhouette or fur/plumage of a deer, fox, bear, or bird; pull out from the corresponding animal in the next scene.
4. **Water / Ice:** Zoom into shimmering pond ripples, a winter creek, or glassy lake ice; pull out from another waterfront or frozen-lake postcard.

#### Technical Implementation Strategy

There are two ways to implement this transition depending on desired fidelity:

- **Tier 1 — Screen-Space Anchor Zoom (Fastest, `PS_Blend` Only):**

- Tag each postcard with a lightweight list of focal anchors: `{ AnchorCategory category; float2 uv; float maxZoom; }`.
- During `JourneyClock` route evaluation, if card $N$ and card $N+1$ share an `AnchorCategory`, enable the Match-Cut Zoom and pass `uv0` and `uv1` to `PS_Blend`.
- *Limitation:* High zoom factors ($> 3\times$) on a 1280×600 render target will soften pixel detail, so pair the peak zoom with intentional radial motion blur and optical bloom to mask upscaling.
- **Tier 2 — True 3D Camera Dolly (Crispest Visuals):**

- Drive the actual 3D camera FOV/position for `src0` (dolly toward the object's 3D world position during the final 1.6 s of card $N$) and `src1` (dolly back from the matching object's 3D world position during the first 1.6 s of card $N+1$).
- Keep `PS_Blend` responsible only for the fast 0.35 s midpoint crossfade and subtle edge blur.
- *Recommendation:* Start with **Tier 1** to validate pacing and anchor pairings across all 41 postcards, then upgrade hero pairings to **Tier 2** where 3D world-space camera paths are unobstructed.
- **Fallback Rule:** If two consecutive cards in a seeded route do not share an `AnchorCategory`, `JourneyClock` automatically skips the Match-Cut Zoom and picks another eligible transition from the pool.

---

## 4. Full-Screen 3D Actor & Animation Wipes

These signature transitions reuse the project's existing 3D procedural actors and animation cycles by staging them **large and close to the camera** so they pass directly across the 1280×600 lens, acting as a physical "wipe curtain" that uncovers `src1` behind them.

### 4.1 Shared Technical Pipeline for 3D Actor Wipes

To keep actor wipes crisp, reliable, and free of awkward "peek-through" gaps (such as space between a horse's legs or beneath sleigh runners), use a dedicated **Foreground Wipe Pass**:

1. **Wipe Render Target (`wipeTex`):** Render the chosen animated actor into a dedicated 1280×600 RGBA render target with a clear alpha of `0.0`, using a standardized near-camera staging rig (orthographic or narrow-FOV perspective camera) so the actor fills 85–110% of the vertical frame height.
2. **Soft Trailing Wipe Boundary ($x_{\text{wipe}}(t)$):** Track the horizontal center of the actor's bounding box in normalized screen space as it traverses from off-screen left (`-0.25`) to off-screen right (`+1.25`) (or reversed).

- In `PS_Blend`, compose the background scene using a soft vertical mask aligned to the actor's trailing edge: pixels *ahead* of the actor show `src0`, while pixels *behind* the actor reveal `src1`.
- Composite `wipeTex` directly over the boundary using premultiplied alpha (`lerp(sceneColor, wipe.rgb, wipe.a)`).
- *Why this works:* Even if the actor has open gaps (legs, antlers, sleigh runners, reins), the soft wipe line sits right behind the densest mass of the actor's body, making the reveal feel completely natural without requiring a solid wall of geometry.
3. **Atmospheric Integration:**

- Add a subtle **kick-up snow spray / dust trail** (procedural particles or shader noise in `PS_Blend`) along the wipe boundary to soften the transition seam and ground the foreground pass.
- Apply a mild **near-lens depth-of-field blur** and warm rim-lighting to the foreground actor so it feels physically close to the camera rather than pasted on top.
4. **Style Adaptation:**

- *Storybook 3D:* Smooth 60 fps actor animation with subtle horizontal motion blur and soft backlit snow spray.
- *Stop-Motion Miniature:* Step both the actor animation clock and traversal position $x_{\text{wipe}}(t)$ at 12 fps, matching the miniature set's stop-motion cadence (resembling a physical figurine moved across the camera lens).

---

### 4.2 Horse and Sleigh Cover Wipe

- **Visual Choreography:** A screen-sized horse pulling a festive sleigh trots across the foreground from one side of the 1280×600 frame to the other. The horse enters first (creating anticipation while `src0` is still visible), the broad body of the sleigh provides the main visual cover for the scene swap, and as the back of the sleigh exits, `src1` is fully revealed.
- **Timing (3.2 s):**

- `0.00 – 0.25`: Horse's head and forelegs enter frame; snow spray kicks up.
- `0.25 – 0.75`: Horse body and sleigh cabin sweep across the center, driving the wipe boundary from `src0` to `src1`.
- `0.75 – 1.00`: Sleigh runners and trailing snow mist clear the far edge of the frame.
- **Best Card Pairings:** Village streets, country lanes, bridge crossings, and snowy forest road postcards.

---

### 4.3 Santa's Sled Sweep Reveal

> **Retired from the show's rotation in session 16** (`pickTransition`, `src/show/transitions.cpp`): measured on
> Intel Iris Xe at 1920 x 900, its wipe pass and blend cost about 15 ms per fade frame, about 4 ms more than any
> other actor wipe. It still renders in `wp-tool bench-wipe santa`, `transition` and `transition-batch wipes`.

- **Visual Choreography:** Santa's sleigh—loaded with toys and pulled by reindeer—glides across the frame on a slight upward or sweeping diagonal arc (high-energy holiday showpiece). A sparkling golden stardust and snow-ribbon trail streams off the runners, acting as the feathered reveal edge for `src1`.
- **Timing (3.2 s):**

- `0.00 – 0.30`: Lead reindeer sweep into frame across the upper/mid canvas.
- `0.30 – 0.75`: Santa's sleigh crosses the center while the golden sparkle trail widens into a soft curtain that uncovers `src1`.
- `0.75 – 1.00`: Sleigh exits the far side; lingering golden embers and snowflakes twinkle and fade over `src1`.
- **Best Card Pairings:** Nighttime rooftops, moonlit villages, aurora/starry-sky cards, and transitions into or out of the Glacier Christmas tree postcard.

---

### 4.4 Claudia Walk-Past Wipe

- **Visual Choreography:** Claudia walks briskly right past the camera lens in close-up silhouette/three-quarter profile—like a bystander stepping directly across a camcorder or diorama lens. Her winter coat, scarf, and hat fill the vertical height of the frame, cleanly wiping `src0` into `src1` as she passes.
- **Timing (3.2 s):**

- `0.00 – 0.28`: Claudia steps into frame from the left or right edge with natural walk-cycle bobbing.
- `0.28 – 0.68`: Her coat and flowing scarf sweep across the center of the lens, driving the wipe line; her star hair clip catches a brief glint of rim light.
- `0.68 – 1.00`: She exits the opposite edge, leaving `src1` completely uncovered.
- **Best Card Pairings:** Intimate village scenes, skating ponds, hearth/cabin cards, and narrative transitions between postcards where Claudia appears.

---

### 4.5 Screen-Sized Animal Wipes

- **Visual Choreography:** Existing woodland and winter animals cross close to the lens using their native locomotion cycles to wipe the frame. Varying the animal species keeps the wipe fresh across a 41-card show:

- **Galloping Deer / Reindeer:** Sweeps cleanly across mid-frame; antlers and snow spray frame the reveal.
- **Lumbering Bear or Moose:** Wide, dark silhouette provides generous natural cover for a slower, cozy wipe.
- **Bounding Fox or Wolf:** Fast, low-to-mid-frame pass paired with a taller burst of kicked-up powder snow to cover the upper frame.
- **Swooping Owl / Flock of Winter Birds:** A close-up bird with outstretched wings (or a staggered flock of 3–5 birds) sweeps diagonally across the lens, with feathered wing-tips driving a soft diagonal reveal.
- **Timing (3.2 s):** Standardized entrance (`0.00 – 0.25`), full-frame sweep (`0.25 – 0.75`), and exit/snow settle (`0.75 – 1.00`), with optional travel-direction reversal (`left→right` vs. `right→left`) chosen from the transition seed.
- **Best Card Pairings:** Forest, mountain, lake, glacier, and wilderness postcards.

---

## 5. Complementary Holiday & Postcard Transitions

To balance high-motion wipes and prevent screen-saver fatigue over a 41-postcard run, round out the rotation with these lightweight `PS_Blend` transitions:

- **Classic Crossfade (Baseline):** The existing smooth dissolve—still ideal as a calm breather between busier wipes.
- **Christmas Bokeh Defocus Bloom:** Both scenes bloom into warm, out-of-focus hexagonal or circular fairy-light bokeh discs (red, gold, warm white, pine green) at $t = 0.5$, then rack-focus into `src1`. Pairs especially well with night cards, campfires, and the Glacier fir's twinkling lamps.
- **Golden Starburst / Bethlehem Iris:** A soft eight-pointed star mask expands from the center with a warm golden flare that dissolves into `src1`.
- **Candlelight Ember Dissolve:** A luma-weighted dissolve where dark areas fade first while bright practical lights linger momentarily like floating embers before `src1` rises underneath.
- **Postcard Slide-In / Deck Shuffle:** `src1` glides in from the side with a subtle 2–3 px cream cardstock border, soft drop shadow onto `src0`, and a slight 1–2° tilt that settles square.
- **Storybook Page Turn:** A gentle 2.5D cylindrical page-curl across the 1280×600 frame with warm crease shading and a cream paper back-face.
- **Gift-Wrap Ribbon Unwrap:** A subtle festive red-and-gold ribbon band parts from the center to unwrap `src1`.
- **Snow Globe Shake:** A brief circular swirl and radial snow flurry with subtle glass-dome barrel refraction at the edges, clearing into the next miniature diorama.

---

## 6. Implementation Blueprint & Integration

### 6.1 Shader Constant Buffer (`cbuffer Post`)

`cbuffer Post` in `shaders/post.hlsl` already contains three unused floats in `frame.yzw`. Use them to drive the transition system without changing existing constant buffer alignment:

Field | Purpose | Notes

`frame.x` | Existing blend progress `t` | Normalized `[0.0, 1.0]` over 3.2 s (or 0.8 s for style switch)

`frame.y` | `transitionId` | Integer ID cast to float (`0` = Classic Crossfade, `1` = Whiteout Snowfall, `2` = Frost Wipe, etc.)

`frame.z` | `transitionSeed` | Deterministic per-card seed from `JourneyClock` (controls wind angle, wipe direction, frost pattern)

`frame.w` | `aspect` | `1280.0 / 600.0` (`2.13333`) for aspect-corrected procedural shapes

For transitions requiring extra data (**Match-Cut Object Zoom** anchors `uv0`/`uv1`, or **3D Actor Wipe** `wipeTex` binding and `wipeEdgeX`), add one optional `float4 transitionExtra` to `cbuffer Post` and bind `wipeTex` to the next available SRV slot (`t2`) during `PS_Blend`.

### 6.2 Recommended Selection Weights (`JourneyClock`)

Over a long run of 41 postcards, heavy foreground wipes can feel repetitive if triggered back-to-back. Use a weighted, non-repeating deterministic picker seeded from `/seed <n>`:

Category | Target Share | Transitions Included

**Gentle Atmospheric & Light** | ~50% | Whiteout Snowfall Surge, Frost Wipe, Christmas Bokeh Defocus, Candlelight Ember Dissolve, Classic Crossfade

**3D Actor Wipes** | ~25% | Horse & Sleigh, Claudia Walk-Past, Screen-Sized Animals (Santa's Sled retired in session 16, §4.3)

**Match-Cut & Tactile Postcard** | ~25% | Match-Cut Object Zoom (when anchors match), Postcard Slide-In, Storybook Page Turn, Golden Starburst, Snow Globe Shake, Gift-Wrap Ribbon

- **Anti-Repetition Rule:** Never play two **3D Actor Wipes** or two **Match-Cut Zooms** consecutively, and never repeat the exact same `transitionId` within a rolling window of 5 postcards.

### 6.3 Phased Rollout Plan

1. **Phase 1 — Pure `PS_Blend` Shader Transitions:** Wire `frame.yzw` and `JourneyClock` selection; implement **Whiteout Snowfall Surge**, **Frost Wipe**, **Christmas Bokeh**, and **Postcard Slide-In** directly inside `PS_Blend` (no new shader entry points required in `tools/build.ps1`).
2. **Phase 2 — Foreground 3D Actor Wipe Pass:** Add the `wipeTex` render target and near-camera staging rig; hook up **Claudia**, **Horse & Sleigh**, **Santa's Sled**, and **Woodland Animals** with the trailing wipe boundary and snow spray.
3. **Phase 3 — Match-Cut Object Zoom:** Annotate postcards with `AnchorCategory` metadata (Present, Tree, Animal, Water), implement Tier 1 screen-space anchor zoom in `PS_Blend`, and optionally upgrade showcase card pairs to Tier 2 3D camera dollies.

---

## Sources

- [GitHub - BigSamYork/Winter-Postcards-2: 3D re-creation of Winter Postcards: 41 animated winter postcards on procedural Direct3D 11 sets, in two live-switchable art styles (Storybook 3D and Stop-Motion](https://github.com/BigSamYork/Winter-Postcards-2)
- [raw.githubusercontent.com](../ARCHITECTURE.md)
- [raw.githubusercontent.com](../../shaders/post.hlsl)