# Winter Postcards 2 — Session 11 Implementation Plan

This plan covers all **19 requested enhancements and fixes** (Part 1 items `1, 2, 3, 3.5, 4` and Part 2 items `1–14`), grounded in the post-Session 10 codebase (`cb17f1e`).

---

## 0. Architectural Guardrails & Pre-Implementation Gates

All implementation work must preserve the project's established invariants:
- **`src/motion/upstream` stays untouched.** All 3D staging fixes, enhanced gaits, playful animal/character animations, and new choreography live in `src/motion/choreo.cpp` (marked `Winter Postcards 2 (3D)`) or new headers outside `src/motion/upstream/`.
- **Both art styles supported.** Every new mesh, texture, shader effect, and scene must look cohesive in both **Storybook 3D** and **Stop-Motion Miniature** (including twos timing where appropriate, while keeping continuous fluid motion smooth).
- **Zero-warning builds.** Clean MSVC C++17 build and `fxc /WX` shader compilation; keep `Mat` (`src/render/mesh.hpp`), `kTextureLayers` (`src/render/textures.cpp`), `shaders/scene.hlsl`, `src/render/backdrop.cpp`, and `src/player.rc` strictly synchronized.
- **No third-party dependencies.** Only Win32, Direct3D 11, WIC, and embedded assets.
- **Public-domain / CC0 textures recorded in `SOURCES.md`.**
- **Verification before sign-off.** Every visual item is verified via `out\wp-tool.exe` renders (`shot`, `shots`, `WP_ZOOM`, contact strips) in both styles; every motion/collision item is verified numerically via `wp-tool study`.

### Confirmation Gates Before Coding
1. **Winter Postcards 1 Lighthouse & Cliff (Part 2 #6):** Confirm provenance/licensing for reusing `plate14.png` (Split Rock Lighthouse & cliff) directly as a cutout layer vs. rebuilding it procedurally/from PD photography. (Since `BigSamYork` authored Winter Postcards 1 under MIT, the plan defaults to extracting the lighthouse + cliff cutout from `plate14.png` if user-owned, paired with live 3D ocean, stars, aurora, shooting stars, and twinkling lights; a 3D-rebuild fallback is noted if needed.)
2. **Deck Size Expansion (Part 2 #9 & #10):** Adding Downhill Skiing (Plate 32) and Santa's Workshop (Plate 33) expands the round deck from **41 cards → 43 cards** (`deckCards()` in `src/show/show.cpp`). Confirm that expanding the deck and adding both scenes to the default rotation is desired.

---

## 1. Shared Resource & Enum Allocation Table

Reserving IDs up front prevents collisions if workstreams are implemented incrementally or in parallel:

| Resource | Existing Range | New Reservations | Files to Keep in Sync |
|---|---|---|---|
| **Material IDs (`Mat`)** | `0–45` (`M_SIGN = 45`) | `46` `M_HORSECOAT`<br>`47` `M_REINDEERFUR`<br>`48` `M_BLINKLAMP`<br>`49` `M_ANIMALHAIR` | `src/render/mesh.hpp`, `shaders/scene.hlsl` |
| **Texture Layers (`kTextureLayers`)** | `0–25` (RCDATA `300–325`, `400–425`) | `26` `horse_coat` (`326`/`426`)<br>`27` `reindeer_fur` (`327`/`427`)<br>`28` `chinking_log` (`328`/`428`, optional) | `src/render/textures.cpp`, `shaders/scene.hlsl`, `src/player.rc`, `textures/SOURCES.md` |
| **Backdrops (`kBackdrops`)** | `1–13` (RCDATA `501–513`, `601–613`) | `14` `lighthouse_wp1` (`514`/`614`) — WP1 Split Rock lighthouse+cliff cutout<br>*(update `2` `arctic` mask so horizon opens to 3D ocean)* | `src/render/backdrop.cpp`, `src/player.rc`, `tools/make_backdrops.py`, `textures/backdrops/SOURCES.md` |
| **Stories (`Story` enum)** | `0–22` (`Quiet`..`ShoreSkate`) | `23` `SkiHill` (*"Downhill skiing"*)<br>`24` `Workshop` (*"Santa's Workshop"*) | `src/show/show.hpp`, `src/show/show.cpp`, `src/show/transitions.cpp`, `src/motion/choreo.cpp`, `src/world/world.cpp` |
| **Plates** | `1–26, 28–31` | `32` Alpine Ski Slope<br>`33` Santa's Workshop Interior | `src/world/sets.cpp`, `src/show/show.cpp`, `src/show/transitions.cpp` |
| **Beasts (`Beast` enum)** | `Sow, Cub, Hind, Calf, Yeti, Owl, Lamb` | `Donkey` (Nativity background) | `src/motion/binds.hpp`, `src/art/characters.hpp`, `src/art/characters.cpp`, `src/art/actors.cpp` |
| **New Actor Model IDs** | Cast `0–30, 200–201`; Village `0–38` | Cast `31` `Donkey`, `32–34` shopping bags/packages, `35–36` skis & ski poles<br>Workshop `3–7` workshop elves (extra variants) & handcrafted toy props (train, rocking horse, nutcracker, mallet, paintbrush, gift sack) | `src/art/actors.cpp`, `src/motion/binds.hpp`, `src/motion/choreo.cpp` |
| **Constant Buffer (`SceneCB`)** | `skyMisc` has `.zw` free | Add `float4 skyMeteorA, skyMeteorB` (start/end direction, timing, brightness/color) for realistic randomized shooting stars | `src/render/frame.hpp`, `src/render/renderer.cpp`, `shaders/scene.hlsl` |

---

## 2. Detailed Plan by Workstream

### Workstream A — Water, Sky & Lighting Systems

#### A1. Polar Bear Scene: Horizon Ocean Waves & Ice Interface *(Part 1 #1 — set & shader half)*
- **Current gap:** In `src/world/sets.cpp` (`case 23`), `water.grid(-400, -60, 400, -8, 40, 26, ...)` ends abruptly at `z = -60 m`, where backdrop 2 (`arctic`) paints static flat ice. `M_WATER` (kind 0 in `shaders/scene.hlsl`) uses tiny normal-only ripples (`0.02–0.03`) with no vertex wave height, no whitecaps, and no shoreline wave-lap/ice-edge transition.
- **Changes:**
  1. **Ocean to the horizon (`src/world/sets.cpp` `case 23`):**
     - Replace the short water grid with a multi-band / non-linearly spaced ocean mesh running from `z = -8 m` out to `z = -3000 m` (dense near-field vertices from `-8` to `-140 m` for real 3D wave geometry; coarser distance bands out to the horizon).
     - Update backdrop 2 (`arctic`) via `tools/make_backdrops.py` so only the Arctic sky/clouds and faint distant horizon haze show above the waterline, letting the live 3D ocean run all the way to the horizon.
     - Keep the whale dive corridor (`z = -18..-24 m`, `|x| < 18 m`) clear and position drifting sea-ice floes further out or flanking the lead so they bob subtly with wave height.
  2. **3D Gerstner / multi-directional ocean swells (`shaders/scene.hlsl` `VS_Mesh` & `M_WATER`):**
     - Add an ocean wave mode (e.g., water kind `3` via `setOceanWave(v, shoreDist, floeProximity)` packed into static water vertex bone/weight bytes, keeping kind `0` still lakes untouched).
     - Displace ocean vertices in `VS_Mesh` using 4 directional Gerstner swells (attenuated near `shoreDist → 0` and faded smoothly past `400 m` to prevent horizon aliasing).
     - In `PS_Mesh`, combine analytic Gerstner normals with multi-octave `T_WATER` wind ripples, deep cold Arctic teal-indigo subsurface scattering on wave crests, physical Fresnel reflecting the peach-lilac Arctic sky, and windblown whitecap foam on steeper crests.
  3. **Realistic ice-to-ocean interface (`sets.cpp` `case 23` + `scene.hlsl`):**
     - Sculpt `bankEdge(x)` with a fractured snow shelf overhang, a blue-green undercut vertical ice ledge (`M_ICE`), dark wave-wetted rim glaze, and clusters of smaller **brash-ice chunks & slush cakes** tucked along the waterline.
     - In the ocean shader, use `shoreDist` (and proximity to floating floes) to generate an animated **shore-lap surge & foamy brash band** where swells meet the ice shelf so there is never a harsh razor-straight polygon intersection.
- **Verification:** `wp-tool shots` on `(1, 23)` at `t = 5, 10, 15, 20 s` + `WP_ZOOM` close-ups of the ice shelf edge and horizon waves in both styles.

#### A2. Yellowstone Waterfall Fix: Smooth Motion, Realistic River & Plunge-Pool Mist *(Part 2 #4)*
- **Current gap:** On Plate 1 (`sets.cpp` `case 1`, `kGorge3D = false`), `PS_Sky` animates the photograph with `backdropFlow(uv, float2(0,1)*texel, 30, 1.1)` — a 2-phase linear triangle blend jumping 30 texels at 1.1 Hz. This looks visibly jumpy/looping (especially in Miniature's 12 fps mode), the river uses a single rigid direction vector `(-0.45, 1)`, and `S.spray` is disabled on the photo-first path so there is no mist masking the vertical-falls → horizontal-river seam.
- **Changes:**
  1. **Smooth continuous waterfall & river advection (`shaders/scene.hlsl` `PS_Sky`):**
     - Pass unstepped continuous water time (or high-rate fluid time) for Yellowstone's waterfall so even in Miniature mode the falls don't stutter at 12 fps while actors still step on twos, OR ensure fluid phase advances smoothly without visible resets.
     - Replace 2-phase linear `backdropFlow` with a **3-phase Hann-windowed (`0.5 - 0.5*cos(2πp)`) multi-octave advection** with shorter per-phase travel (`len = 10–14 px` for fine detail, `20 px` for broad surges) plus **gravitational stretch** down the falls mask (`speed` increases smoothly from brink row to plunge row).
     - Layer seamlessly scrolling procedural/textured **falling water filaments (`T_FALLS`)** and **river ripple/foam streaks (`T_WATER`)** modulated by the photograph's luminance so fine white-water strands pour continuously without any jump or ghosting.
     - Upgrade the Yellowstone backdrop mask (`tools/make_backdrops.py`) to smooth the river polygon and feather the transition zone at the plunge pool, and derive a curved river flow tangent along the Yellowstone River's bend instead of a single fixed diagonal vector.
  2. **Animated mist & spray cloud at the waterfall base (`sets.cpp` `case 1`, `world.cpp`, `shaders/scene.hlsl`):**
     - Re-enable a carefully calibrated `SetData::spray` cloud anchored at the photo's plunge pool (`rows 287–398`, projected through Plate 1's lens), using **soft, translucent, atmospherically tinted mist layers** (`Particle kind 4` with softer edge falloff, lower alpha `0.18–0.34`, and Lookout-Point haze lighting rather than opaque white cotton-ball puffs).
     - Emit two mist layers: (a) a churning boiling cloud right over the falls-to-river seam to completely mask the direction change, and (b) delicate sunlit spray wisps drifting slowly downstream over the river headwaters.
- **Verification:** Render a **24-frame sequential strip** (`0.08 s` step = ~2 s of continuous motion) via `wp-tool` on `(0, 1)` in both styles and inspect frame-to-frame smoothness and mist masking.

#### A3. Random Realistic Shooting Stars in All Nighttime Scenes *(Part 2 #7)*
- **Current gap:** `world.cpp` line 179 restricts meteors to only 5 plates (`5, 14, 17, 19, 21`), fires only on `seed % 3 == 0` at `t = 9..16 s`, and `scene.hlsl` draws one hardcoded diagonal line.
- **Changes:**
  1. **All nighttime scenes eligible (`src/world/sets.cpp`, `src/world/world.cpp`):**
     - Audit `SetEnv::night` (and dark-twilight star skies) across every plate (`2, 4, 5, 10, 11, 13, 14, 17, 19, 20, 21, 22, 25, 26, 28, 30, 31`). Enable shooting stars whenever `E.night || E.sky.stars >= 0.12f` (excluding sunlit daytime plates `1, 16, 23, 24, 29, 32` and indoor `33`).
  2. **Probabilistic, varied trajectories (`world.cpp`, `frame.hpp`, `renderer.cpp`):**
     - Partition card time into seeded windows (`14–26 s` each); each window has a ~40% probability of spawning a shooting star with deterministic seeded parameters: random start azimuth/elevation in the upper sky (`up ∈ [0.16, 0.58]`), varied grazing/steep diagonal angle (left-to-right or right-to-left), realistic duration (`0.45–0.95 s`), brightness scale, and subtle color temperature (blue-white / warm-white / faint greenish-gold ionization).
     - Pass via `skyMeteorA` / `skyMeteorB` in `SceneCB`.
  3. **Photorealistic meteor shader (`shaders/scene.hlsl` `skyColor`):**
     - Render an incandescent pinpoint head with tight HDR bloom halo, an exponentially tapering plasma tail with subtle color shift (hot white-blue head → golden-amber trail), mid-flight brightness flare (`t ≈ 0.55–0.70`), and clean fade-out. Because `skyColor` composites behind `backdropTex` (`ph.a`) and renders into planar reflections, shooting stars automatically pass behind mountains/buildings and reflect in night lakes/oceans.
- **Verification:** Render peak-meteor frames (`t` forced to meteor midpoint) across Plates `2, 4, 14, 20, 22, 31` in both styles.

#### A4. Blinking, Twinkling & Flashing Christmas Lights Shader *(supports Part 1 #4 & Part 2 #12)*
- **Current gap:** `M_LAMP` (`m == 16` in `shaders/scene.hlsl`) has static emissive intensity — lights on trees and garlands never blink or flash unless driven per-bulb on the CPU.
- **Changes:**
  1. Add `M_BLINKLAMP = 48` (`src/render/mesh.hpp` & `shaders/scene.hlsl`).
  2. Hash each bulb's approximate world/object center (`floor(op * 18)` or per-bulb vertex tint phase) to assign varied holiday lighting patterns:
     - Twinkling sparkle pulses (smooth shimmer + occasional crisp HDR star-glint peak).
     - Alternating multi-color blink/flash groups (2-phase and 3-phase festive rhythms, red/gold/green/blue).
     - Chase waves along vertical tree height (`op.y`) and around tree azimuth.
  3. Respect Miniature's quantized `TIME` while keeping Storybook silky-smooth; allow optional gentle synchronous modulation on nearby point lights so snow and water reflections shimmer with the bulbs.
- **Verification:** 6-frame animation contact strips on Plate 20 (Superior Shore) and Plate 25 (Candle & Clove tree) confirming visible blinking, flashing, and water/snow glow variation.

---

### Workstream B — Characters, Wardrobe & Hero Polish

#### B1. Claudia's Realistic Skirt & Motion + Warm Mittens on ALL Instances *(Part 2 #14 + Image 2)*
- **Current gap:**
  - `src/art/characters.cpp` `buildClaudia(..., garment = 1)` creates the black skirt as a thick, closed SDF `m.capsule` rigidly exclusive to `PELVIS`. When Claudia leans forward skating (Image 2), this solid pill shape bulges backward off her hips instead of draping naturally over her thighs.
  - `claudiaOutfit()` sets `o.mittensOn = false` and `buildHuman()` attaches bare 5-fingered `realHands()`, leaving her hands bare in winter scenes.
- **Changes:**
  1. **True hollow, softly pleated A-line winter skirt (`src/art/characters.cpp` `buildClaudia(garment == 1)`):**
     - Replace the SDF capsule with a direct parametric double-sided cloth mesh (`MeshData` skirt surface, open at the bottom hem, fitted waist tucking cleanly under her AI sweater hem):
       - Flared A-line profile descending from waist (`PELVIS.y + 0.03*hs`) to mid-thigh (`mix(LKNEE.y, LHIP.y, 0.45f)`), with **14 soft radial pleats/drape waves** whose amplitude grows gently from waist to hem, plus a finished folded hem trim.
     - **Multi-bone smooth skinning:** Compute per-vertex blend weights across `PELVIS`, `LHIP`, `RHIP` (and subtle `LKNEE`/`RKNEE` influence near the lower hem depending on vertex azimuth and height) so as her legs stride or lunge on skates, the front/side/back skirt panels follow her thighs organically without clipping or sticking rigidly behind her.
     - **Dynamic cloth sway & skating flare (`src/motion/choreo.cpp` & `shaders/scene.hlsl`):**
       - Drive subtle velocity-proportional flare and gentle trailing flutter (e.g., via skirt secondary motion or subtle `VS_Mesh` hem-sway driven by actor motion/time) so the skirt swings naturally when she glides, spins on Lake Superior, or walks past the camera.
  2. **Mittens on ALL instances of Claudia (`src/art/characters.cpp`):**
     - Set `o.mittensOn = true` in `claudiaOutfit(streak)` with warm winter knit mittens matching her palette (deep charcoal/plum knit body with a festive ribbed cuff accented in her visit's red/green streak color!).
     - Replace bare `realHands()` when `o.realHead && o.mittensOn` with a high-detail sculpted **`realMittens(o, j, hs)`** mesh (matching `realHead`'s craftsmanship: cozy curved mitten pouch, articulated thumb gusset, ribbed knit wrist cuff sealing seamlessly into her AI sweater sleeve, textured with `M_KNIT`).
     - Because every appearance of Claudia (`Cast` model 7 in `Gifts`, `Village`, `Sled`, `ShoreSkate`, and `WipeClaudia`) builds from `buildClaudia(s, 0, ...)`, **all instances** automatically wear warm mittens.
     - Keep `wp-tool portrait <out> [style] hands` updated (and add `skirt` view) to inspect both mittens and skating skirt up close.
- **Verification:** Close-up `WP_ZOOM` shots of Claudia on Plate 20 (`ShoreSkate`, matching Image 2's exact angle), Plate 11 (`Gifts`), Plate 26 (`Sled`), and `WipeClaudia` in both styles; verify zero leg-through-skirt clipping across a 12-frame skating sequence.

#### B2. Wreath Hanger Outfit Overhaul: Red Snowmobile Coat, Baggy Snow Pants & Ski Goggles *(Part 2 #11 — character half)*
- **Current gap:** `villagePerson` case 35 (`TrailHanger` in `src/art/actors.cpp`) has a generic flat red torso, slightly thickened (`1.15×`) legs, and a plain beanie with no goggles.
- **Changes (`src/art/characters.hpp`, `src/art/characters.cpp`, `src/art/actors.cpp`):**
  1. **Red Snowmobile Coat (`CoatStyle::Snowmobile`):**
     - Rich crimson/racing-red insulated winter shell (`0xc81818`) with high storm collar, reinforced matte-black shoulder & elbow yokes, crisp silver-white reflective chevron/piping bands across chest & sleeves, center waterproof zipper placket with pull tab, zippered chest & hip pockets, and articulated black gauntlet cuffs over insulated winter gloves/mittens.
  2. **Baggy Snow Pants (`baggySnowPants = true` on `Lower::SnowPants`):**
     - Sculpt genuinely relaxed, wide-cut insulated snow pants (`1.38–1.44×` thigh/knee volume with soft horizontal drape folds around the knees and wide snow-gaiter cuffs flaring naturally over rugged winter boots).
  3. **Ski Goggles (`bool skiGoggles = true`, reusable by Downhill Skiers in Item 14):**
     - Sculpted curved matte-black goggle frame with foam brow seal, glossy reflective amber/mirror-tinted panoramic visor lens (`M_GLASSORN`) fitted over his eyes, and a textured elastic strap wrapping cleanly around his beanie.
- **Verification:** `WP_ZOOM` front/side/3-quarter shots of `TrailHanger` on Plate 28 (`Story::Wreath`) in both styles.

#### B3. More Ugly Christmas Sweaters & Festive Winter Coats Across the Cast *(Part 2 #8 & Part 2 #13 — wardrobe half)*
- **Current gap:** Only Claudia and the polar bear cubs have patterned ugly Christmas sweaters; all other humans wear flat single-color sweaters or plain coats. The snowball-fighting kids (`castPerson` 0 & 1) wear flat sweaters with no coats.
- **Changes (`src/art/characters.hpp`, `src/art/characters.cpp`, `src/art/actors.cpp`):**
  1. **Procedural Ugly Christmas Sweater & Coat Pattern System (`characters.cpp`):**
     - Add `SweaterPattern` (`FairIsleReindeer`, `SnowflakesTrees`, `CandyCaneNordic`, `HollyBells`, `GingerbreadArgyle`) and `CoatStyle` (`ParkaFurTrim`, `QuiltedPuffer`, `PlaidWool`, `DuffelToggle`, `Snowmobile`) to `Outfit`.
     - Implement cylindrical torso+sleeve SDF `painter` functions producing crisp knitted fair-isle zigzags, reindeer silhouettes, baubled pine trees, snowflakes, holly sprigs, and wool plaid patterns on `M_KNIT` / `M_CLOTH`, plus 3D sculpted coat details (faux-fur hood/cuff trim, wooden toggle buttons + rope loops, subtle horizontal quilted puffer baffles, knitted collars).
  2. **Snowball Fighters (`castPerson` 0 & 1, *Part 2 #13*):**
     - Upgrade both kids from plain jumpers to **natural, realistic Christmas-colored winter coats**:
       - Girl (`id 0`): rich holly/cranberry-red wool-blend/quilted parka with cream shearling hood trim, cozy winter scarf, toggle/zipper front, warm mittens.
       - Boy (`id 1`): deep spruce/pine-green quilted parka with burgundy/cream plaid scarf accents, fur-trimmed hood, realistic fabric roughness (`M_CLOTH` + `T_CLOTH`), warm mittens.
  3. **Town, Village, Sled & Rink People (*Part 2 #8*):**
     - Equip `castPerson` 5, 6, 8, `villagePerson` 26, 27, 28, 29, 34, `rinkSkater` 0, 1, 2, and randomized town shoppers (`variant`-keyed) with a vibrant mix of ugly Christmas sweaters (visible on indoor/milder-activity figures and open-front layers) and textured festive winter coats (burgundy duffel coats, evergreen parkas, tartan wool overcoats, snowy navy/gold puffers), while preserving canonical hero outfits (Santa, Mary, Joseph, Magi, Claudia).
- **Verification:** Full character lineup sheet in both styles + Plate 11, Plate 29, Plate 13, and Plate 31 spot checks.

---

### Workstream C — Realistic Animals & Wildlife Motion

#### C1. Realistic Horse: Anatomical Head, Real-Hair Mane & Tail, Textured Coat *(Part 1 #3)*
- **Current gap:** `src/art/actors.cpp` `villageProp` case 9 builds the horse's head from a single crude capsule + round nose ball, uses lumpy solid capsules (`M_HAIR`) for mane and tail, and applies untextured procedural `M_FUR` to the coat.
- **Changes:**
  1. **Anatomical Head & Body Sculpt (`src/art/actors.cpp` case 9 & case 30):**
     - Sculpt the horse's head at fine resolution (`cell = .009f`, attached cleanly to bone 13) with proper equine anatomy: broad forehead/poll, distinct cheek/jowl (masseter) swell, straight-to-slightly-dished nasal bridge, tapered soft muzzle with sculpted nostril openings and lip cleft, defined chin groove, curved concave tulip-shaped ears, recessed glossy dark eyes with eyelids, and a fitted leather bridle (headstall, browband, noseband, cheekpieces, brass bit rings).
     - Refine withers, arched muscular neck crest, chest, croup, leg tendons, and subtle fetlock feathering above well-proportioned angled hooves.
  2. **Real-Hair Mane & Tail (`M_ANIMALHAIR = 49`):**
     - Replace the solid mane/tail capsules with **multi-layered flowing hair-ribbon/lock meshes**: a forelock falling between the ears, overlapping wind-swept mane locks draping down the neck crest (skinned smoothly across neck bones `15, 2, 3, 4`), and a lush multi-strand cascading tail (skinned across `14, 6` with natural splayed tip locks).
     - Tag vertices with `setStrand()` tangent vectors and shade with generalized anisotropic Kajiya-Kay hair strand lighting + fine strand breakup in `shaders/scene.hlsl` (`M_ANIMALHAIR`), independent of Claudia's face-frame coordinates.
  3. **Horse Coat Texture Map (`horse_coat_a/s.jpg`, Layer 26, `M_HORSECOAT = 46`):**
     - Create a tileable 512×512 short glossy equine-coat albedo + normal/roughness texture pair (GIMP directional hair-grain + subtle sheen variation, logged in `textures/SOURCES.md`, embedded as RCDATA `326`/`426`).
     - Add an SDF coat `painter` for realistic bay coloration: rich chestnut-bay sheen across barrel/neck, subtle flank dapples, dark brown-black points on lower legs/ear tips, velvety dark muzzle, and a crisp white forehead star/blaze.
- **Verification:** Close-up `WP_ZOOM` shots of the horse's head, mane, tail, and coat on Plate 26 (`Story::Cutter`) and `WipeHorseSleigh` in both styles.

#### C2. Realistic Reindeer: Visual Study, Anatomical Rebuild & Fur Texture Maps *(Part 1 #3.5)*
- **Current gap:** `src/art/characters.cpp` (`Beast::Hind`, `Beast::Calf`) models reindeer like generic slender whitetail deer with shiny bare noses, pointed ears, thin stick antlers, and untextured `M_FUR`.
- **Changes:**
  1. **Reindeer Look & Anatomy Study (`studies/r1/s11/reindeer-study.md`):**
     - Review public-domain USFWS/NPS caribou & reindeer winter photography (reference only) and document target proportions/markings:
       - **Head & Muzzle:** Broad, blunt, **fully furred velvety pale muzzle** (no shiny bare black nose!), slight Roman nasal bridge, shorter broad rounded furry ears.
       - **Neck & Winter Ruff:** Muscular lower-carried neck with a prominent shaggy **creamy-white winter neck mane/ruff** along the throat and brisket.
       - **Body & Markings:** Stockier deep-chested Arctic silhouette; realistic winter pelage zoning (dark grey-brown saddle/face mask/legs, pale silver-cream neck/flank/belly/rump patch, pale sock rings above hooves).
       - **Snowshoe Hooves:** Broad, cleft crescent hooves with visible dewclaws.
       - **Authentic Antlers:** Sweeping backward-then-forward C-curve beams, forward-projecting **palmated brow tine ("shovel")**, bez tine, and multi-point palmated crown tines (both bulls and cows carry antlers in winter).
  2. **Model & Antler Rebuild (`src/art/characters.cpp` `Beast::Hind` / `Beast::Calf`):**
     - Rebuild SDF body, shaggy throat ruff, anatomical reindeer head/velvet muzzle/rounded ears, cloven snowshoe hooves + dewclaws, and authentic palmated sweeping antlers (plus upgraded leather/brass harness with jingle bells for Santa's team `wildlifeMesh` case 6).
     - Add SDF `painter` for winter coat color zoning.
  3. **Reindeer Fur Texture Maps (`reindeer_fur_a/s.jpg`, Layer 27, `M_REINDEERFUR = 47`):**
     - Create a tileable 512×512 coarse Arctic hollow-hair winter coat albedo + surface texture pair (clumped directional fur normals + velvety rim-lit roughness, logged in `textures/SOURCES.md`, RCDATA `327`/`427`) and wire into `shaders/scene.hlsl`.
- **Verification:** Study notes in `studies/r1/s11/reindeer-study.md` + close-up `WP_ZOOM` renders on Plate 4 (`Story::Deer`), Plate 5 (`Story::Sleigh`), and `WipeDeer` / `WipeSantaSleigh` in both styles.

#### C3. Polar Bear Cubs: More Playful Motions with Mom & Siblings *(Part 1 #1 — motion half)*
- **Current gap:** In `upstream/Wildlife/wildlife.hpp`, polar bear cubs walk mostly sedately with only a brief chin tap and mom brow-rub.
- **Changes (`src/motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`):**
  - Layer playful cub behavior episodes onto `Wildlife` model `1` (the two cubs) on Plate 23 (`Story::Bears`) and Plate 29/guest visits, smoothly blended over the upstream track so transitions are seamless:
    - **Sibling play-chase & pounce:** periodic playful low play-bow crouch (forequarters down, rump high, tail wagging), tiny springy snow-pounce hops, brief playful circling/tag bursts between the two cubs, and gentle paw-bat tussles.
    - **Playful interaction with Mom (`Sow`, model `0`):** cub bounding ahead to look back curiously, weaving playfully beside Mom's shoulder/flank, nuzzling up toward Mom's muzzle while Mom dips her head gently in response, and playful snow-snout dives.
    - Enforce `y = 0` paw grounding during stance and pairwise capsule clearance (`> 0`) so cubs never clip into Mom, each other, or the water edge.
- **Verification:** Multi-timestamp play sequence sheet on `(1, 23)` + `wp-tool study` confirming 0.0 cm ground contact and positive clearance.

#### C4. Nativity Lamb Fix & Background Realistic Donkey *(Part 2 #2)*
- **Current gap:** On Plate 4 (`Story::Nativity`), the lamb (`Cast` model `13`, `upstream/Cast/sheep.hpp`) runs along `yaw = -2.82` right into a nearby tree; there is no donkey in the Nativity.
- **Changes:**
  1. **Lamb collision fix (`src/motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`):**
     - Measure the lamb's world path against every `SetObstacle` (all `litSpruce` / `photoTree` shells, Nativity shelter posts, manger, Mary, Joseph, Magi) on Plate 4 AND guest Nativity plates (`2, 26, 29`).
     - Re-anchor/rotate/bound the lamb's amble & grazing pasture inside the clear open snow space near the manger (`≥ 0.5 m` margin from every tree and actor), keeping planted hooves at `y = 0` with zero slip.
  2. **Realistic Donkey model (`Beast::Donkey` in `src/art/characters.hpp|cpp`, `src/art/actors.cpp` `Cast` model `31`, `src/motion/binds.hpp`):**
     - Sculpt authentic donkey anatomy: sturdy compact body, soft warm grey-dun winter coat (using textured fur `M_REINDEERFUR` / `M_HORSECOAT`) with dark **dorsal stripe & shoulder cross**, pale muzzle & belly, **long expressive upright ears** with dark rims, short upright brush mane, tufted tail with dark switch, dark hooves, and gentle dark eyes.
  3. **Donkey background staging (`src/motion/choreo.cpp`):**
     - Place the donkey calmly in the background of the Nativity scene behind/beside the shelter (verified clear of shelter posts, Magi, and trees on Plate 4 and guest Nativity plates), animated with natural idle life: slow breathing, independent ear twitches/swivels, gentle head nod toward the manger, periodic tail swish, and planted hooves.
- **Verification:** `wp-tool study` confirming **0** lamb/tree or obstacle hits and positive clearance on Plate 4 & guest plates + close-up renders of the Nativity showing the clear lamb and background donkey in both styles.

#### C5. Bigger, Closer Snowy Owl in Lighthouse Scene *(Part 2 #6 — owl half)*
- **Current gap:** In `upstream/Wildlife/wildlife.hpp`, `bird()` flies the owl at `mid = 26 m`, `scale = 0.79f`, making it small in the Plate 14 sky.
- **Changes (`src/motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`):**
  - On Plate 14 (`Story::Owl` and visiting owl), pull the owl's flight trajectory substantially closer to the lens (`z ≈ -11` to `-15 m` instead of `-26 m`, with proportional `x`/`y` arc recomputed through Plate 14's lens so it sweeps majestically across the dark starry sky to the right of the lighthouse beacon without clipping the tower or frame edges) and adjust scale (`~1.05–1.20×`) so its feather bars, golden eyes, and graceful wingbeats are clearly prominent.
- **Verification:** Multi-frame Plate 14 `Story::Owl` sequence in both styles comparing owl screen coverage before/after.

---

### Workstream D — Human Motion, Gait Study & Interactive Choreography

#### D1. Biomechanical Human Walking Study & Distinct Gaits *(Part 2 #3)*
- **Current gap:** `upstream/Cast/walk_style.hpp` & `cast.hpp` produce nearly uniform flat-footed sine walks with no heel-strike/toe-off ankle rocker, limited pelvic-thoracic counter-rotation, children walking like scaled-down adults, and `PLAN.md` Phase G walking slip still at `0–18 mm` p99.
- **Changes:**
  1. **Motion Study Document (`studies/r1/s11/gait-study.md`):**
     - Analyze real human gait biomechanics and encode quantitative targets for:
       - **Ankle rocker:** dorsiflexed heel-strike (`+15–18°`), flat mid-stance, plantarflexed toe-off (`-22–28°`).
       - **Knee kinematics:** post-heel-strike shock-absorption bend (`~12°`), mid-stance extension, crisp swing clearance bend (`~55–62°`).
       - **Pelvis & spine:** inverted-pendulum vertical CoM rise at mid-stance (adult head bounce `< 14 mm`), lateral weight shift over stance leg, slight swing-side hip drop, and counter-rotating hips vs. shoulders.
       - **Arms:** naturally bent elbows (`15–25°` forward, relaxing on backswing) with forearm phase lag.
     - **Adult vs. Child differentiation:**
       - *Children:* faster cadence, shorter relative stride, wider stance stability, higher knee lift & bouncier vertical CoM, lively asymmetric arm swing, curious head looks, and occasional playful little skip/hop accents on open paths.
       - *Adult gait archetypes (seeded per actor ID):* Brisk Strider, Leisurely Window-Shopper, Bundled Snow-Trudger, Loaded Parcel-Carrier, Jolly Heavy Stride (Santa), Nimble Springy Elf.
  2. **Enhanced Gait Solver (`src/motion/gait.hpp` + `src/motion/choreo.cpp`, outside `upstream`):**
     - Implement a clean biomechanical post-solver / gait rig applied in `choreo.cpp` across town walkers, shoppers, sled pullers, wreath hanger, and wipes (preserving exact world trajectories, strict planted-foot lock `≤ 2 mm` slip, zero double-airborne frames, and `0.0 cm` ground contact).
- **Verification:** `wp-tool study` verifying planted-foot slip `≤ 2 mm`, 0 double-airborne frames, adult head bounce `< 14 mm`, 0.0 cm ground contact + side-profile & 3/4 gait contact strips comparing Adult archetypes vs. Children in both styles.

#### D2. Kids Building the Snowman: Plain Snowballs Rolled, Decorations Added After Stacking *(Part 1 #2)*
- **Current gap:** `src/art/actors.cpp` `castProp` case 30 bakes the 3 coal buttons and green garland/scarf onto bone 1 (middle snowball) and the eyes, carrot nose, and coal smile onto bone 2 (head snowball), so decorations visibly spin inside/on the snowballs while the kids roll them!
- **Changes:**
  1. **Decouple decorations onto free bones `6–13` (`src/art/actors.cpp` `castProp` case 30):**
     - Bones `0, 1, 2`: strictly **plain, clean snowballs** (zero buttons, garland, or facial features).
     - Bone `6`: green knit garland/scarf wrap.
     - Bones `7, 8, 9`: 3 coal buttons.
     - Bone `10`: carrot nose.
     - Bones `11, 12`: coal eyes.
     - Bone `13`: coal smile pieces (expanded count matching Item 10).
  2. **Post-stacking decoration choreography (`src/motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`):**
     - Park bones `6–13` hidden (`y = -30`) throughout snowball rolling (`t = 0..26.8 s`).
     - After the torso, head, hat, and twig arms are placed (utilizing the window `t = 31.5..53.5 s` before `gameStart = 55.0 s`, or interweaving right after each ball seats), choreograph the two builder kids stepping up to the snowman and reaching with their hands to place each decoration in order:
       1. Wrap the green garland around the neck (`bone 6`).
       2. Press the three coal buttons onto the middle snowball (`bones 7, 8, 9`).
       3. Place the eyes (`11, 12`), carrot nose (`10`), and coal mouth (`13`) on the head.
     - Smoothly hand off each decoration bone from the placing child's hand frame to its final snowman pin (zero pop/jump).
- **Verification:** Multi-timestamp Plate 31 contact sheet (`t = 5, 12, 22, 33, 42, 49, 54 s`) proving plain snowballs while rolling and kids actively attaching every decoration after stacking; `wp-tool study` passes with 0 overlap.

#### D3. Snowman Facial Animation & Head Motion *(Part 2 #5)*
- **Current gap:** `props.cpp` `snowman()` has only 5 static coal mouth spheres baked rigidly onto bone 0, no animated head bone, and `actors.cpp` `castProp` case 14 never attaches geometry to smile bones `4–10`.
- **Changes (`src/art/actors.cpp` case 14, `src/world/props.cpp`, `src/motion/choreo.cpp`):**
  1. **Richer facial geometry & hierarchical bones (`actors.cpp` case 14):**
     - Bone `0`: bottom + middle snowballs, scarf, buttons.
     - Bone `3`: **articulated head** (head snowball, top hat, textured carrot nose, recessed glossy coal eyes with subtle brow snow-dimples) pivoting cleanly at the neck seam.
     - Bones `1, 2`: twig arms.
     - Bones `4..10` (plus multi-pebble clusters so **9–11 small faceted coal pieces** form the mouth line!): positioned in a **flat horizontal mouth** in bind pose so animating their vertical offsets curves the mouth cleanly from flat to a warm smile!
     - Bones `11, 12`: sculpted **blinking snow eyelids** that close smoothly over the coal eyes without z-fighting.
  2. **Organic randomized facial & head choreography (`choreo.cpp`):**
     - **Random smile from flat face:** default resting flat mouth; seeded stochastic smile episodes (every `6–13 s`, smooth ease-in, hold `3–5 s`, occasional playful slight asymmetry, smooth ease-out back to flat).
     - **Natural eye blinks:** randomized single & occasional double blinks (`3–7 s` interval, `~0.22 s` crisp close/open) parented under bone 3's head transform.
     - **Slow head turn & tilt:** gentle continuous yaw (`±20°`) and curious left/right tilt (`±10°` roll, `±5°` pitch) around the neck pivot, hierarchically carrying the hat, nose, eyes, eyelids, and all coal mouth pieces.
     - Apply the same subtle head-turn/blink/smile life to Plate 31's snowman once the kids finish decorating it (`t > 53 s`)!
- **Verification:** Close-up `WP_ZOOM` expression sheet on Plate 4 (`Story::Snowman`) showing flat face, mid-smile, full smile, eyes blinked shut, head turned/tilted left, and head turned/tilted right in both styles.

#### D4. Town Scene Shoppers: Entering Stores, Emerging with Packages & Bags, Random Motions *(Part 2 #1)*
- **Current gap:** Plate 11 (`Mountain Avenue`: `Santa`, `Gifts`, `Lantern`) walkers strictly oscillate on straight avenue lanes (`roadWalker`) and never enter shops or carry bags/packages out.
- **Changes (`src/world/sets.cpp` case 11, `src/art/actors.cpp`, `src/motion/choreo.cpp`):**
  1. **Shop doorway table:** Record exact world coordinates and inward normals of visible shopfront doors along both sides of Plate 11's Mountain Avenue (and optionally Plate 21's Trempealeau shops).
  2. **Shopping bag & package prop meshes (`src/art/actors.cpp`):**
     - Add festive shopping bag props (red/green/gold kraft bags with twisted rope handles & tissue paper, carried swinging in one hand) and wrapped stacked gift packages (held in arms/hands).
  3. **Randomized shopper state machine (`src/motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`):**
     - Give town shoppers seeded, varied, non-periodic itineraries:
       - Organic strolling with varied speeds, slight lateral meander, and spontaneous window-shopping pauses (turning head & torso toward lit displays).
       - Turning into a shop doorway, stepping across the threshold, smoothly fading inside the warm doorway for `4–12 s`.
       - Emerging back onto the sidewalk holding 1–3 shopping bags/wrapped packages (switching hand-carry pose & loaded gait from Workstream D1), then strolling down the avenue or turning off at the cross street.
     - Guarantee zero collisions with sidewalk spruces, lampposts, `Santa`, and `ParcelVisit` (keeping Story 19's `+0.14 m` clearance intact!).
- **Verification:** Multi-timestamp Plate 11 sequence (`t = 4, 10, 16, 22, 28, 36 s`) showing shoppers entering stores and emerging with bags/packages + `wp-tool study` clearance & obstacle check.

#### D5. More Playful Snowball-Fighter Motions *(Part 2 #13 — motion half)*
- **Current gap:** `upstream/Cast/snowball_game.hpp` rally actions are structurally solid, but idle/gather/celebrate upper-body and head motions are restrained.
- **Changes (`src/motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`):**
  - Layer expressive upper-body, head, and timing flourishes onto `Cast` models `0` & `1` during `Story::Snowballs` (and Plate 31/cameo fights) while preserving exact planted boots and snowball release hand positions:
    - Enthusiastic crouch-and-pack patting motion while shaping snowballs, with cheeky peeking glances.
    - Bigger wind-up torso twist, follow-through lean, and occasional playful pump-fake feint.
    - Joyful celebration jump/fist-pump/arm-wave after a catch or direct hit, lively duck-and-giggle bob after dodging, and a playful snow-shake-off shimmy after a tumble.
- **Verification:** 12-frame snowball rally contact strip on Plate 29 (`Story::Snowballs`) + `wp-tool study` ground/clearance check.

---

### Workstream E — Existing Scene Overhauls

#### E1. Superior Shore Scene (Plate 20): Foreground Christmas Trees, Blinking Lights & Background Elves *(Part 1 #4 + Image 1)*
- **Current gap:** Confirmed from Image 1 (`sets.cpp` case 20, open water `Quiet` variant): the large snowy evergreen trees in the left foreground are unlit photo-tree cards with no Christmas decorations, the shoreline lights don't blink/flash, and no elves decorate the lit background tree.
- **Changes:**
  1. **Foreground decorated 3D Christmas trees (`src/world/sets.cpp` `case 20`):**
     - Replace/augment the left-foreground unlit shore conifers (`z = -12..-28`, left of `shoreX(z)`) with lush 3D snow-laden spruces richly decorated with glass baubles, draped gold/red tinsel garlands, glowing topper stars, and dense multicolor & warm-white Christmas lights using `M_BLINKLAMP` (from A4).
     - Upgrade the curving shoreline string lights along the snowy bank to also use `M_BLINKLAMP` with gentle pulsing point-light glow on the snow and shimmering reflection in Lake Superior.
  2. **Elves decorating the background tree (`src/motion/choreo.cpp`, `src/world/world.cpp`, `src/world/sets.cpp`):**
     - Stage the visiting Glacier Elves crew (`workshop::poses`, ladder, hand-carried ornaments, and `ElfTree` via `addElfTree`) on the snow bank in the background right where the lit cluster of trees sits along the curving shore (`z ≈ -28..-34`, leveled cleanly onto `H(x, z)` so the elves' boots and ladder foot plant cleanly on the snow).
     - Prewarm `prewarmElfTree` and workshop elf meshes in `World::prepare` for Plate 20.
- **Verification:** Plate 20 (`Story::Quiet`) renders across 6 timestamps in both styles confirming decorated foreground trees, visibly blinking/flashing lights reflected in the lake, and clearly visible elves decorating the background tree.

#### E2. Lighthouse Scene (Plate 14): Lighthouse & Cliff from Winter Postcards 1 *(Part 2 #6 — set half)*
- **Current gap:** `sets.cpp` `case 14` uses a procedural faceted cliff and simple cylinder lighthouse that lack the dramatic character of Winter Postcards 1's `plate14.png` (Split Rock Lighthouse on its sheer basalt cliff with Christmas lights).
- **Changes (subject to Gate 1 confirmation):**
  1. **Lighthouse & Cliff cutout asset (`tools/make_backdrops.py`, `src/render/backdrop.cpp`, `src/player.rc`):**
     - Extract a crisp, cleanly alpha-masked cutout of the **Split Rock Lighthouse, brick keeper's house, bare birch/spruce trees, Christmas-lit railings, and sheer rocky cliff** from Winter Postcards 1's `plate14.png` (strictly excluding its static sky & water so our live 3D ocean, stars, aurora, shooting stars, and reflections shine cleanly around it!), stored as backdrop `14` (`lighthouse_wp1_c.jpg` / `lighthouse_wp1_m.jpg`, RCDATA `514`/`614`) and logged in `textures/backdrops/SOURCES.md`.
     - *(Fallback if Gate 1 prefers 100% procedural/PD-only: rebuild `sets.cpp` case 14's 3D lighthouse, octagonal buff-brick tower, keeper's house, railings, and sheer columnar basalt cliff to match Split Rock Lighthouse's exact proportions and festive lighting from PD/NPS references.)*
  2. **Seamless 3D integration (`sets.cpp` `case 14` & `world.cpp`):**
     - Disable the old procedural cliff/tower/house meshes so there is no double silhouette.
     - Keep Plate 14's live 3D Lake Superior night sea (`water.grid` to `-3000 m`, `e.reflections = true` reflecting the lighthouse, pulsing beacon, Christmas lights, aurora, and shooting stars!).
     - Overlay a live animated warm **pulsing Fresnel beacon flare** at `(308, 106)` and subtle twinkling `M_BLINKLAMP` accent bulbs along the lantern gallery and keeper's house eaves so the lighthouse feels alive in 3D space.
     - Pair with Workstream C5's bigger, closer snowy owl sweeping across the dark right-hand sky.
- **Verification:** Plate 14 (`Story::Owl` and `Story::Quiet`) renders in both styles checking cliff-to-water seam, water reflection, beacon pulse, stars/aurora/shooting star, and close-up owl framing.

#### E3. Photorealistic Log Cabin in Wreath Hanging Scene *(Part 2 #11 — cabin half)*
- **Current gap:** `sets.cpp` `cases 28 & 10` build the cabin from 14 uniform smooth cylinders and a flat box door with yellow rectangle panes, reading as simplistic geometry at close range on Plate 28.
- **Changes (`src/world/sets.cpp` `cases 28 & 10`, `src/world/props.cpp`):**
  1. **Authentic log & chinking construction:** Vary log diameters/organic taper slightly, add recessed **textured pale mortar chinking strips** between every log course, sculpted **saddle-notched projecting log corners** with end-grain rings, and a rugged mortared **cobblestone foundation plinth** below the lowest log.
  2. **Detailed architectural entry door & porch:** Recessed timber doorframe/casing, raised paneled red door with bevelled muntin bars over recessed warm-lit frosted glass panes (with subtle depth/curtain glow behind), brass kickplate, latch handle, snowy timber/stone threshold step, and a warm **wrought-iron porch sconce lantern** mounted beside the door.
  3. **Snow-laden porch eaves, icicles & festive trim:** Overhanging snow-blanketed timber eaves with exposed rafter tails, translucent **hanging icicles (`M_ICE`)**, snow-dusted pine garland draped over the door lintel, and a detailed slatted cedar planter box with frosted evergreens and winterberries.
  4. Preserve exact sill (`k.G(934, 538)`), door hook (`(934, 132)`), and `TreadField` ground clearance so the wreath hanger's choreography lands with millimeter precision.
- **Verification:** Plate 28 (`Story::Wreath`) and Plate 10 (`Story::Quiet`) full & `WP_ZOOM` renders in both styles.

#### E4. Candle & Clove Scene (Plate 25): Remove Windmill & Add Large Photorealistic Christmas Tree *(Part 2 #12)*
- **Current gap:** `upstream/Village/village.hpp` `marketScene()` spawns the `SOLSTICE MILL` windmill (`QuernHouse` 20, `Sails` 21, `Millstone` 22) at `ground(488, 456)` next to the `CANDLE & CLOVE` stall (`693, 478`).
- **Changes:**
  1. **Remove the windmill (`src/motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`):**
     - Suppress `ActorGroup::Village` models `20, 21, 22` on Plate 25 (`Story::Market`) without modifying `upstream`.
  2. **Build & place a hero photorealistic Christmas tree (`src/world/props.cpp` & `src/world/sets.cpp` `case 25`):**
     - At `k.G(488, 456)`, place a lush **~5.8 m photorealistic hero Christmas tree** (upgraded `heroChristmasTree()` builder in `props.cpp`):
       - Dense, multi-layered irregular drooping needle boughs with inner shadow depth, subtle fresh-snow dusting on outer tips, rustic timber tree-skirt box, and colorful wrapped gift piles nestled around the base.
       - Rich decorations: twisted gold/crimson/silver tinsel swags, glossy metallic & glass baubles (ruby, emerald, sapphire, gold, silver) with brass caps, satin ribbon bows, candy canes, and a glowing multi-point star topper.
       - Hundreds of **sparkling, blinking & flashing lights** (`M_BLINKLAMP` from A4) plus warm practical point lights illuminating the packed-snow market street and nearby shoppers.
     - Verify tree outer skirt clears `k.tread` (all `fairVisit` shoppers and `CANDLE & CLOVE` stall) with zero clipping.
     - Update `transitions.cpp` `cardAnchors()` for Plate 25 (`Tree` anchor at `(488, 360)`).
- **Verification:** Plate 25 multi-frame sequence (`t = 5, 10, 15, 25 s`) in both styles verifying windmill removal, photorealistic tree detail, visibly sparkling/blinking lights, and zero shopper clipping (`wp-tool study`).

---

### Workstream F — Two Brand-New Postcard Scenes

#### F1. New Scene: Downhill Skiing on Sloped Terrain *(Part 2 #9)*
- **New identifiers:** `Story::SkiHill` (`"Downhill skiing"`), **Plate 32**, dedicated alpine lens (`horizon = 215, focal = 960, eye = 2.40f`).
- **Set (`src/world/sets.cpp` `case 32`):**
  - Build a continuous **visibly sloped alpine ski hill** (`H_ski(x, z)` shared between `sets.cpp` and choreography), descending gently from upper-left to lower-right (`~13°` grade) so skiers unmistakably descend downhill across the frame.
  - Groomed corduroy snow run with carved sinusoidal S-turn ski tracks, festive wooden snow fencing & red/green slalom flags, a cozy timber ski warming hut with glowing windows & chimney smoke on the upper/side edge, framing photo-tree conifers & lit holiday spruces, and `alpine_crest` / `robson_ridge` snowy mountain backdrop under crisp winter sunlight (or golden alpine dusk).
- **Skier gear (`src/art/characters.cpp`, `src/art/actors.cpp`):**
  - Add carving **skis** (pair attached to boot/ankle bones, pitched dynamically to terrain slope), **ski boots**, **ski poles** with snow baskets in both hands, colorful winter ski parkas/snow pants, and **ski goggles** (reusing B2's goggle geometry).
- **Choreography (`src/motion/ski_hill.hpp`, wired in `src/motion/choreo.cpp`):**
  - Stage 3–5 staggered skiers (adults & children) carving fluid **parallel S-turns** down the sloped piste:
    - Authentic downhill skiing stance: flexed knees/ankles, hip angulation into turns, upper torso facing down the fall-line, timed pole plants before edge changes, outer-ski weight shift, occasional tucked speed-skier and cute snow-plow child skier.
    - Sample `H_ski(x, z)` and its gradient every frame so skis ride 100% flush on the sloped snow (zero floating or burying).
    - Emit crisp **carving snow-spray particles** (`Particle kind 0`) kicking off the outside ski edge on each carve!
- **Show & Transition Integration:** Register `{Story::SkiHill, 32}` in `deckCards()`, `lensFor()`, `hold()` (`48 + seed % 32`), `visits()` (optional campfire/owl), `transitions.cpp` (`Tree` anchor), and `World::prepare`.
- **Verification:** Multi-frame Plate 32 sequence strip in both styles + slope contact & clearance checks.

#### F2. New Scene: Santa's Workshop with Toy-Making Elves & Santa Cameo *(Part 2 #10)*
- **New identifiers:** `Story::Workshop` (`"Santa's Workshop"`), **Plate 33**, cozy indoor lens (`horizon = 250, focal = 920, eye = 1.95f`).
- **Interior Set (`src/world/sets.cpp` `case 33`, `src/world/props.cpp`):**
  - Warm timber-beam & log/wainscot workshop room with pegged plank wood floor (`M_WOOD`), stone hearth with crackling fire (`addFire`) & festive stockings, large frosted multi-pane winter windows looking out at twilight snowy pines & falling snow, ceiling beams draped with evergreen garlands & warm glowing bulbs (`M_BLINKLAMP`), a decorated indoor workshop tree, wall shelves packed with toys & wrapped gifts, and **2–3 stout carpenter workbenches** with scattered tools, paint pots, and wood shavings.
  - Balanced interior lighting: warm hearth & brass overhead pendant lamps contrasting with cool moonlit blue coming through the frosted windows.
- **Toys & Elf Choreography (`src/motion/workshop_scene.hpp`, `src/art/actors.cpp`, `src/motion/choreo.cpp`):**
  - Handcrafted toy props: wooden locomotive/train, rocking horse, painted nutcracker, teddy bear, wrapped presents, wooden mallet, paintbrush, and overflowing red toy sack.
  - **3–4 Distinct Elves** (green, crimson, navy, gold tunics; pointed hats/aprons) working lively, staggered loops:
    - *Carpenter Elf:* rhythmic mallet hammering on a wooden train/rocking horse, pausing to inspect and rotate it.
    - *Painter Elf:* dipping brush and carefully painting details on a nutcracker/toy horse with expressive head tilts.
    - *Wrapper / Runner Elf:* tying gift ribbons and carrying finished wrapped toys over to Santa's sleigh sack using the nimble elf gait (Workstream D1).
- **Occasional Santa Cameo:**
  - Seed-driven occurrence (~45% of visits, plus deterministic cameo test seed for verification): around `t = 16–24 s`, Santa enters from the workshop doorway carrying his nice-list scroll or checking in, pauses behind the carpenter/painter bench to admire a finished toy with a warm nod and jolly belly laugh, gives a cheerful wave, checks the growing present sack, and exits back out.
- **Show & Transition Integration:** Register `{Story::Workshop, 33}` in `deckCards()`, `lensFor()`, `hold()` (`52 + seed % 28`), `visits()` (no outdoor weather/wildlife; indoor snow climate `0` inside room, exterior snow visible outside windows only), `transitions.cpp` (`Present` & `Tree` anchors), and `World::prepare`.
- **Verification:** Plate 33 contact sheets covering both standard elves-building-toys frames and a Santa-cameo visit in both styles + clearance/ground study.

---

## 3. Traceability Matrix (All 19 User Items)

| # | User Request | Workstream | Primary Files | Verification Check |
|---|---|---|---|---|
| **P1-1** | Polar bear ocean waves to horizon, realistic ice interface, playful baby bear motions | **A1, C3** | `sets.cpp` (23), `scene.hlsl`, `make_backdrops.py`, `choreo.cpp` | `(1, 23)` sequence + `WP_ZOOM` ice edge + `wp-tool study` |
| **P1-2** | Snowman-building kids roll plain snowballs; add buttons, green garland & face after stacking | **D2** | `actors.cpp` (Cast 30), `choreo.cpp` | `(21, 31)` strip `t=5..54s` + `wp-tool study` |
| **P1-3** | Realistic horse: proper head shape, real-hair mane & tail, horse coat texture | **C1** | `actors.cpp` (Village 9/30), `textures.cpp`, `player.rc`, `scene.hlsl` | `WP_ZOOM` horse head/mane/tail on `(10, 26)` & `WipeHorseSleigh` |
| **P1-3.5** | Realistic reindeer: look study, anatomy rebuild, fur texture maps | **C2** | `characters.cpp` (Hind/Calf), `textures.cpp`, `player.rc`, `scene.hlsl`, `reindeer-study.md` | `WP_ZOOM` reindeer on `(2, 4)`, `(6, 5)`, `WipeDeer` |
| **P1-4** | Superior Shore (Image 1): foreground tree Christmas decorations, blinking/flashing lights, elves decorating background tree | **A4, E1** | `sets.cpp` (20), `scene.hlsl`, `choreo.cpp`, `world.cpp` | `(0, 20)` 6-frame strip verifying foreground decor, blinks & background elves |
| **P2-1** | Town scene shoppers go into stores, emerge with packages & bags, more random motions | **D4** | `sets.cpp` (11), `actors.cpp`, `choreo.cpp` | `(19, 11)` & `(5, 11)` sequence + `wp-tool study` |
| **P2-2** | Nativity lamb stops interfering with tree + add realistic Donkey in background | **C4** | `characters.hpp\|cpp`, `actors.cpp`, `binds.hpp`, `choreo.cpp` | `(12, 4)` + guest plates + `wp-tool study` (0 tree hits) |
| **P2-3** | Realistic human walking motions, distinct per-person gaits, motion study, kids walk differently from adults | **D1** | `gait.hpp`, `choreo.cpp`, `gait-study.md` | `wp-tool study` (`≤ 2 mm` slip, 0 double-air) + Adult vs Child strips |
| **P2-4** | Fix jumpy Yellowstone waterfall, realistic falls & river water, mist at bottom masking transition | **A2** | `scene.hlsl`, `make_backdrops.py`, `sets.cpp` (1), `world.cpp` | `(0, 1)` 24-frame sequential motion strip (both styles) |
| **P2-5** | Snowman: more small coal mouth pieces, random smile from flat face, blinking eyes, slow head turn & tilt | **D3** | `actors.cpp` (Cast 14/30), `props.cpp`, `choreo.cpp` | `WP_ZOOM` expression & head-tilt sheet on `(14, 4)` |
| **P2-6** | Lighthouse scene: lighthouse & cliff from WP1 + bigger/closer owl | **E2, C5** | `sets.cpp` (14), `backdrop.cpp`, `make_backdrops.py`, `player.rc`, `choreo.cpp` | `(13, 14)` & `(0, 14)` multi-frame check (both styles) |
| **P2-7** | Random realistic shooting star in sky of ALL nighttime scenes | **A3** | `world.cpp`, `frame.hpp`, `renderer.cpp`, `scene.hlsl`, `sets.cpp` | Peak-meteor renders on Plates `2, 4, 14, 20, 22, 31` |
| **P2-8** | More ugly Christmas sweaters & festive coats on the people | **B3** | `characters.hpp\|cpp`, `actors.cpp` | Character lineup sheet + Plates `11, 13, 29, 31` |
| **P2-9** | New scene: Downhill skiing (like sled hill, with sloped terrain) | **F1** | `show.hpp\|cpp`, `sets.cpp` (32), `ski_hill.hpp`, `choreo.cpp`, `actors.cpp`, `transitions.cpp` | `(23, 32)` multi-frame sequence + slope contact check |
| **P2-10** | New scene: Santa's Workshop with elves building toys + occasional Santa cameo | **F2** | `show.hpp\|cpp`, `sets.cpp` (33), `workshop_scene.hpp`, `props.cpp`, `actors.cpp`, `choreo.cpp`, `transitions.cpp` | `(24, 33)` elf-work + Santa-cameo sheets (both styles) |
| **P2-11** | Wreath hanging scene: photorealistic cabin + red snowmobile coat, baggy snow pants & ski goggles on wreath hanger | **B2, E3** | `sets.cpp` (28/10), `props.cpp`, `characters.hpp\|cpp`, `actors.cpp` (Village 35) | `(8, 28)` & `(0, 10)` full + `WP_ZOOM` cabin & hanger |
| **P2-12** | Candle & Clove scene: remove windmill, add large photorealistic Christmas tree with decorations & sparkling blinking lights | **A4, E4** | `choreo.cpp`, `sets.cpp` (25), `props.cpp`, `transitions.cpp` | `(7, 25)` multi-frame check + `wp-tool study` |
| **P2-13** | Snowball fighters: more playful motions + natural realistic Christmas-colored coats | **B3, D5** | `actors.cpp` (Cast 0/1), `characters.cpp`, `choreo.cpp` | `(3, 29)` 12-frame rally strip + `WP_ZOOM` coats |
| **P2-14** | Claudia (Image 2): realistic skirt & realistic movement + mittens on ALL instances of Claudia | **B1** | `characters.cpp`, `choreo.cpp`, `scene.hlsl` | `(22, 20)` skating strip + `WP_ZOOM` skirt & mittens + `WipeClaudia` |

---

## 4. Suggested Execution Order & Agent Split (Optional)

If executed sequentially, implement in this dependency order:
1. **Milestone 1 (Shared Foundations & Quick Wins):** Material/texture/CB reservations, `M_BLINKLAMP` (A4), Shooting Stars (A3), Yellowstone Waterfall & Mist (A2), Polar Bear Ocean Waves & Ice Interface (A1).
2. **Milestone 2 (Wardrobe & Hero Characters):** Claudia's Skirt & Mittens (B1), Wreath Hanger Outfit (B2), Ugly Christmas Sweaters & Snowball Fighter Coats (B3).
3. **Milestone 3 (Animals):** Horse Overhaul (C1), Reindeer Study & Overhaul (C2), Nativity Donkey & Lamb Fix (C4), Polar Bear Cub Play (C3), Bigger Lighthouse Owl (C5).
4. **Milestone 4 (Motion & Interactive Choreography):** Human Gait Study & Solver (D1), Snowman Rolling & Post-Stacking Decorations (D2), Snowman Facial Animation & Head Tilt (D3), Town Shoppers Entering Stores (D4), Playful Snowball Motions (D5).
5. **Milestone 5 (Scene Overhauls):** Superior Shore Foreground Trees & Elves (E1), Candle & Clove Hero Christmas Tree (E4), Photorealistic Wreath Cabin (E3), WP1 Lighthouse & Cliff Integration (E2).
6. **Milestone 6 (New Scenes & Integration):** Downhill Skiing Plate 32 (F1), Santa's Workshop Plate 33 (F2), full deck/transitions/docs/verification.

If split across two parallel agents (following `docs/WORK-SPLIT.md`):
- **Agent A (Sets, Shaders, Textures & New Sets):** A1, A2, A3, A4, E1, E2, E3, E4, plus the 3D set halves of F1/F2 (`sets.cpp`, `props.cpp`, `scene.hlsl`, `textures/*`, `make_backdrops.py`, `player.rc`).
- **Agent B (Characters, Animals, Motion Studies & Choreography):** B1, B2, B3, C1, C2, C3, C4, C5, D1, D2, D3, D4, D5, plus the choreography & actor halves of F1/F2 (`characters.*`, `actors.cpp`, `choreo.cpp`, `gait.hpp`, `ski_hill.hpp`, `workshop_scene.hpp`, `show.*`, `transitions.cpp`).

---

## 5. Final Verification Checklist

Before declaring Session 11 complete:
- [ ] Clean rebuild (`rmdir /s /q out\obj` + `build.cmd`) with **0 compiler warnings** and **0 `fxc /WX` shader warnings**.
- [ ] All targeted close-ups (`WP_ZOOM`), motion strips (Yellowstone 24-frame, Claudia skating skirt, walking gaits, snowman build, snowman expressions, Plate 20/25 blinking lights, Ski Hill, Santa's Workshop) saved under `studies/r1/s11/` and visually inspected in **both Storybook 3D and Stop-Motion Miniature**.
- [ ] `out\wp-tool.exe study studies\r1\motion-study.md` passes with:
  - `0.0 cm` ground contact on all walkers (including sloped Ski Hill & Workshop).
  - `0` tree/obstacle hits (specifically verifying Nativity lamb & Candle & Clove tree).
  - Positive pairwise body clearance across all scenes (including randomized town shoppers & playful bear cubs).
  - Walking planted-foot slip `≤ 2 mm`, 0 double-airborne frames, adult head bounce `< 14 mm`.
- [ ] Full dual-style postcard sheets (`sheet11-s0`, `sheet11-s1`) covering all **43 cards** montaged and inspected.
- [ ] Transition check (`wp-tool transition-batch` + `wp-tool route 42` & `route 12345 400` → 0 rule violations, including new Plates 32 & 33).
- [ ] Interactive player smoke test (`out\WinterPostcards.exe /w`, `/c`, **S** toggle, fades, clean Esc exit).
- [ ] Windows Defender scan (`MpCmdRun -Scan -ScanType 3 -File out\WinterPostcards.exe -DisableRemediation`) clean.
- [ ] Docs updated: `PLAN.md`, `docs/HANDOFF.md`, `docs/ARCHITECTURE.md`, `CHANGELOG.md`, and `textures/**/SOURCES.md`.
