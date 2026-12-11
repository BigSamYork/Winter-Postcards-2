# Aurora Borealis Physical & Visual Study (Item 3.1)

**Date:** Session 14  
**Scope:** `shaders/scene.hlsl` (`skyColor()`), `src/world/sets.cpp`, `src/world/world.cpp`

---

## 1. Diagnosis of Previous Aurora Shader

In `shaders/scene.hlsl` (lines 1213–1223), the previous aurora evaluated a single 3D value-noise slice (`vnoise(float3(q.x * 1.3 + TIME * 0.02, q.y * 2.5, TIME * 0.05))`) across 18 flat altitude slices with a uniform exponential decay and flat linear green-to-purple gradient (`lerp(skyAurora, (0.8, 0.2, 0.9), k/24)`).

Visually (as seen in `WinterPostcard_Changes2/image7.png`), this produced:
- Blurry, soft horizontal green smudges/clouds rather than vertical magnetic curtains.
- No fine vertical striations ("picket-fence" rays) converging toward the magnetic zenith.
- No crisp, luminous lower border (~100 km altitude cutoff where atmospheric density quenches excited oxygen atoms).
- Uniform color blobs instead of physically stratified emission altitudes.

---

## 2. Real-World Physics & Photographic Reference Analysis

Reviewing high-latitude aurora photography (Fairbanks, Tromsø, Lake Superior / Split Rock Lighthouse, Glacier National Park):

### 2.1 Geometry — Folded Vertical Draperies
- Solar wind electrons spiral down nearly vertical geomagnetic field lines (inclination ~72–82° at northern latitudes).
- Auroras therefore manifest as **tall, ribbon-thin vertical sheets (curtains)** extending from **`~100 km`** up to **`~260–300 km`** altitude.
- Viewed from the ground looking along sky ray $\mathbf{d} = (d_x, d_y, d_z)$ with elevation $d_y > 0$, a horizontal plane at normalized altitude $z$ is intersected at:
  $$\mathbf{q}(z) = \frac{z}{\max(d_y, 0.04)} (d_x, d_z)$$
- Evaluating the **same** meandering 2D curtain curve $C(\mathbf{q}(z))$ across increasing altitude slices $z \in [z_0, z_1]$ automatically reproduces **true 3D perspective foreshortening**: every fold sweeps vertically toward the magnetic zenith, overlapping in bright pleated draperies where the line of sight runs tangent to a fold!

### 2.2 Vertical Ray Striations ("Picket Fence")
- Within each curtain, localized electron precipitation bundles create narrow, bright **vertical magnetic rays** spaced finely along the curtain's arc length.
- These rays shimmer and travel laterally along the meandering ribbon (faster than the slow bulk drift of the curtain itself) and extend higher into the upper sky than the diffuse background veil.

### 2.3 Altitude Emission Spectrum
| Altitude Band | Normalized Height $u$ | Dominant Transition | Perceived Color |
|---|---|---|---|
| **95–105 km** (active lower rim) | $0.00 - 0.14$ | $\text{N}_2$ 1st Positive / $\text{N}_2^+$ | Crisp bright edge with subtle rose-magenta/pink fringe on intense folds |
| **105–150 km** (primary core) | $0.08 - 0.42$ | Atomic Oxygen $[\text{O I}]$ **557.7 nm** | Luminous emerald / yellow-green (sharpest lower boundary) |
| **150–200 km** (mid-veil) | $0.42 - 0.70$ | Transition band | Cool teal / cyan-emerald softening upward |
| **200–300 km** (upper crown) | $0.68 - 1.00$ | Atomic Oxygen $[\text{O I}]$ **630.0 nm** | Ethereal violet-purple fading softly into deep crimson-plum |

### 2.4 Motion Dynamics & Star Transparency
- **Macro drift:** Sinuous curtains meander slowly across the sky ($v \sim 0.015 - 0.035$ rad/s).
- **Travelling ripples:** Faster phase waves ripple along the ribbon arc length, causing individual curtains to brighten, ripple, and flare gracefully.
- **Transparency:** Real aurora is optically thin emission gas; stars remain crisply visible shining straight through the curtains.

---

## 3. Shader Architecture (`shaders/scene.hlsl`)

We replace the `skyColor()` aurora block with a 24-step altitude-integrated volumetric curtain raymarcher:
1. **Perspective altitude intersection:** For `k = 0..23`, compute `u = (k + 0.5) / 24.0`, normalized altitude `z = 1.0 + u * 1.45`, and sky-plane point `q = d.xz * (z / (up + 0.085))`.
2. **Three distinct curved draperies:** Primary foreground arc, secondary mid-sky folded ribbon, and faint distant high arc — each domain-warped by smooth multi-frequency sine folds + low-frequency `fbm2` meandering so no horizontal bands ever repeat mechanically.
3. **High-frequency vertical rays:** Along each curtain's arc-length coordinate, sample a two-scale high-frequency ray profile (`fbm2` + fine harmonic filaments) sliding along the fold with `FTIME` so crisp vertical rays dance naturally across the curtains.
4. **Sharp lower onset + tall upper decay:** `vProfile = smoothstep(0.0, 0.09, u) * exp(-u * 2.15)` (with rays reaching slightly higher via `exp(-u * 1.55)`).
5. **Physically stratified spectrum:** Blend from optional subtle magenta-rose lower edge (`u < 0.13`, only on peak fold intensity) -> luminous 557.7 nm emerald-green (`skyAurora.rgb` harmonized) -> cool teal -> 630.0 nm violet-crimson upper tips.
6. **Cross-platform safety:** Pure HLSL `for` loop with standard trig and `fbm2`/`vnoise` — compiles identically via `fxc /WX` (DX11), SPIRV-Cross -> Metal (macOS), and GLSL 4.5 (Linux).
