# Architecture

Winter Postcards 2 is a C++17 / Direct3D 11 program with no third-party code. The motion of every character comes
from the original show's choreography, kept verbatim except for a few staging changes the solid 3D sets need. Those
are marked `Winter Postcards 2 (3D)` in `motion/upstream` and `motion/choreo.cpp`: the bears bend around the photo
firs on plates 2 and 4, the plate-4 Nativity stands 0.8 m nearer the lens (so, like the deer and bears, the Yeti
does not visit it there), and in `Gifts` on plate 11 the background `roadWalker`s take distinct rigid lanes while
Claudia pauses 2 s before exiting so she clears the courier. Everything that is drawn (sets, characters, skies) is generated in code; the materials
are shader code plus GIMP-made textures from public-domain scans (`textures/`), and the photographs of the
original are not used. This page explains how one postcard frame is made and where each piece lives.

## Layers

```
app/      player (WinterPostcards.exe) and wp-tool              Win32, D2D overlay, WIC
show/     deck, route shuffle, journey clock, visits, calls     (port of the original's route/visits)
world/    sets, props, glacier fir, whale, World::compose       -> FrameDesc
art/      characters and actor meshes for both styles           -> MeshData
motion/   upstream choreography + adapter (choreo.cpp)          -> ChoreoOut
render/   D3D11 device, GPU meshes, Renderer                    FrameDesc -> pixels
core/     math, noise, hashing, image writing
```

Only `render/` and `app/` touch the graphics API. `motion/`, `show/`, `world/` and `art/` produce plain data
(`ChoreoOut`, `MeshData`, `FrameDesc`).

## One frame

1. **Show clock** (`show/show.cpp`, `JourneyClock`): which card is playing, its clock, its seed, the crossfade and
   any bear or yeti call. The rules (41 cards a round, no two adjacent cards in the same setting, 3.2 s fades,
   holds, the Glacier card's bookmark and light show) are the original's.
2. **Choreography** (`motion/choreo.cpp`, `choreograph()`): calls the upstream code in `motion/upstream` for the
   story, plate, time and seed. It returns every actor as 17 bone transforms plus a root (`ActorDraw`), the
   campfire, the owl, and the elves' firs (`ElfTree`: position, scale, work clock, lamp clock, and the pieces in
   the elves' hands). This is the only file that includes upstream headers.
3. **Compose** (`world/world.cpp`, `World::compose`):
   - The **set** for the plate (built once per plate, variant and style by `buildSet` in `world/sets.cpp`). Its
     merged static geometry, its emissive bulbs (no shadow casting) and its water are cut into spatial chunks (10 m
     cells near the lens, 30 m and 120 m cells further off), so each chunk is culled per pass and lit on its own.
   - The environment and weather (sky, fog, aurora, snowfall).
   - The campfires and particles.
   - The actors: each `ActorDraw` becomes a skinned draw item whose bones go into the frame's palette, with the
     mesh from the `Library`. Actors under 100 picture pixels tall use the coarse build of their mesh
     (`actorLod`: every SDF part polygonised with 2.2x cells).
   - The elf trees (`world/glacier.cpp`), the whale, and on `High` quality real-time 3D snow footsteps
     (`World::FootprintState`) and dynamic actor-carried lights (lanterns, sleighs, cutter, locomotive & coaches).
   - The point lights, trimmed to the active quality tier's cap (`12` Low, `48` Medium, `80` High) near the action.
   - The per-style grade (on the Miniature side the clock is stepped to twos first).
   The result is a `FrameDesc`: draw items, bones, lights, particles, sky, fog and post settings.
4. **Render** (`render/renderer.cpp`): sorts the draw items by mesh so each mesh is one instanced draw, gives every
   draw a world bounding sphere (a skinned actor's from its mesh box carried by each of its 17 bones) for culling,
   and on Direct3D gives each shaded draw the list of point lights that reach that sphere (`setDrawLights`,
   cbuffer `DrawLights`; the SPIR-V builds loop over every light) using compile-time specialized pixel shaders per
   quality tier (`PS_MeshLow`, `PS_Mesh`, `PS_MeshHigh`). Then it runs these passes:
   1. Shadow cascades (`1 × 1024²` on Low, `2 × 2048²` on Medium, `2 × 4096²` on High), each with frustum culling.
   2. The planar reflection (skipped on Low; half-res on Medium for ice/water; full-res mipmapped on High including
      Santa's Workshop floorboards and damp winter streets), scissored to the visible reflective geometry.
   3. The meshes (a depth pre-pass, then one shading pass), then the sky where no mesh covers it.
   4. Snowfall and particles.
   5. The MSAA resolve (`1×` on Low, `4×` on Medium, up to `8×` on High).
   6. Bloom, depth of field and tilt-shift (Miniature).
   7. The composite: ACES tonemap, grade, vignette, grain and gate weave, into an LDR postcard slot.

   For foreground actor-wipe fades, `renderWipe()` draws the near-lens wipe actor into a premultiplied MSAA
   `wipeTex` target (one tight shadow cascade, no sky or fog, `counts.y = 1` for coverage alpha). During any
   card-to-card fade, once progress passes `t > 0.6`, the outgoing card captures and reuses a frozen copy of its
   shadow cascades and planar reflection (`RenderReuse::Capture` / `Frozen`) while keeping its main pass live.
   `present()` takes a `TransitionParams` struct (`frame.hpp`) and runs `PS_Blend` across the two LDR slots (and
   optional `wipeTex`) for all 17 card-to-card transitions (id ≥ 0, chosen per fade by `show/transitions.cpp`) and
   the plain unstepped **S** style dissolve (id −1), applying FSR 1.0–style edge-adaptive spatial upsampling + RCAS
   (`sampleEasu` / `applyRcas`) when upscaling on Low and gentle native RCAS crispness on High.
5. **Player** (`app/player_main.cpp`, `app/player.cpp`):
   - On startup (unless overridden by `/low`, `/medium`, `/high`), runs a fast offscreen benchmark on Ribbon Rink
     (`15/13`) to select `Low`, `Medium` or `High` fidelity automatically; **L** / **M** / **U** and **Q** switch live.
   - It letterboxes the 1280:600 picture and sets `IDXGISwapChain2::SetMaximumFrameLatency(1)`.
   - It picks a per-tier dynamic render scale that keeps one postcard inside 85 % of a 60 Hz frame.
   - It draws the text overlay with Direct2D.
   - The `Preparer` builds the next card's set and meshes on a background thread (`World::prepare`). The journey
     clock waits to cue the next card until they are ready, so there are no hitches.

## The camera never moves

The original composited its characters onto photographs. Each card's camera is the original **lens**: the
horizon row, the focal length in pixels and the eye height (`Lens` in `render/frame.hpp`). The choreography was
staged against pixels of those photographs, so the lens is never changed, and the sets are built around it
instead:
- `Kit::G(px, py)` (= `lens.ground`) puts a landmark where the photograph has it.
- Trees, fires, lanes and stage marks are placed by photograph pixel.

The one exception is plate 3, the aerial village: nothing walks there, so `SetData::camPitch/camPos` raise and
pitch its camera.

## Sets (`world/sets.cpp`)

`buildSet(plate, story, style)` builds one plate as merged static geometry (`stat`), an optional water or ice
surface, instanced pieces (trees, brush), lights, fires, chimneys and an environment (`SetEnv`). The `Kit` helpers
cover the common jobs:
- Terrain grids.
- Forests with levels of detail (`Kit::lod` chooses by on-screen height).
- Lit spruces sized from photograph pixels.
- Buildings and props (`world/props.cpp`).

**Ground contact.** The choreography stands everyone on y = 0. `treadField` samples the choreography of every
story the show plays on that set, over 12 seeds and 200 s, with the visiting guests and the bear and yeti calls.
It marks where people and animals walk, and `Kit::flat` draws the terrain down to 0 there. Sets also place their
props clear of those cells (the avenue's sidewalk spruces, plate 2's snag, plate 29's snow mound).

**Set variants.** Plate 20 freezes for ShoreSkate, and plate 29 gets its snowball court for Snowballs
(`setVariant`). Every other plate has one set shared by all the stories played on it.

## Characters (`art/`)

Every body is an SDF model polygonised on the shared 19-joint bind (`art/sdf.*`, `art/characters.*`), so its
skinning matches the upstream skeleton exactly (`bindOf`). `art/actors.cpp` maps each actor id the choreography
emits to an outfit or a beast. Some ids are rigid props instead (signs, sleds, the ladder, the hook ornaments).
The `Library` caches meshes by key and style and builds them on a worker pool (D3D11 buffer creation is
free-threaded).

**Claudia** (cast 7, `Outfit::realHead`) keeps her stylised body but has a realistic head, the same in both styles,
sculpted to the claudia.gallery face sheets (`realHead` in `characters.cpp`):
- The skin and the hair are separate SDF models at a 3–4 mm grid, built in a fixed face frame (`kFaceO`,
  `kFaceK`: centimetres of a real head, eye level at the origin). Her eyeballs, lashes, headset mic and eight-pointed
  star clip are rigid geometry on the head bone. The bob uses `SdfModel::column`: an ellipsoid with a straight,
  slightly tapering run below its equator.
- `M_SKINFINE`: the shader paints her face per pixel in the same frame (`claudiaFace`: freckles, brows, the lash
  line, lips with a cupid's bow, a flush), so features stay crisp at any distance and fade to their average below a
  pixel. The frame constants live in both `characters.cpp` and `scene.hlsl` and must match.
- `M_HAIRFINE`: each hair vertex carries its strand direction in its spare bone indices (`setStrand`; the head's
  vertices are rigid, so those weights are zero). The shader draws strands and clumps along the azimuth round her
  crown and lights them with a Kajiya-Kay highlight, shifted per clump.
- Her streak is Christmas red or green, chosen per visit (`claudiaStreak(seed)`, the mesh variant in
  `World::compose`/`prepare`); the clip stays clay. Her sweater's microchip reads "AI"; its back has two snowflakes
  and a green A and a red I (`aiSweaterPainter`).
- Her realistic five-fingered hands (`realHands` in `characters.cpp`) use `M_SKINFINE` in both styles, polygonised
  once in canonical local centimetres and mapped symmetrically onto `LWRIST` and `RWRIST` from a relaxed hanging-arm
  basis, with curved glossy fingernails and tailored knitted sweater cuffs.

## The Glacier fir (`world/glacier.cpp`)

The elves' fir follows the spec's needle cone (`docs/spec/elves-sled-depot.md` §1.3), built from whorls of drooping
fishbone boughs. Everything the elves hang on it comes from the upstream build tables (stations, festoons, pause
table):
- 10 glass balls.
- 14 strands of 9 lamps.
- 18 garlands, each with a ribbon, bells, candy canes and its share of the other 76 lamps (by length).

`elfPieces()` in `choreo.cpp` gives each piece's frame on the tree and the instant it is committed.

While a piece is in an elf's hands, the choreography reports its live frame (`ElfTree::moving`) and parks the prop
bone that would otherwise draw an ornament there. The study measures the jump at the swap from the hand copy to
the tree copy as 0.0 mm.

All 202 lamps share one mesh and are a single instanced draw, with each lamp's colour in its instance tint:
- Before the star is seated they twinkle with the upstream `glint`.
- From 309.65 s they run the red/green chase.

A warm point light at the tree grows with the number of lamps lit. The visiting crew on plates 4, 26 and 29
brings its own fir, scaled to the stage mark.

## Shaders (`shaders/`)

`scene.hlsl` does the mesh shading (one ubershader keyed by material id), the sky, the snowfall and the particles.
`post.hlsl` does bloom, depth of field and the composite. Material ids are shared between `render/mesh.hpp` (`Mat`)
and `scene.hlsl` and must be kept in sync. So must `kMaxLights` (48), in `render/frame.hpp` and the shader's light
arrays.

`tools/build.ps1` compiles every entry point with the SDK's `fxc` (`/O3`, in parallel, only when its source
changed) and embeds the bytecode as an RCDATA resource named after the entry (`out/obj/shaders.rc`, included by
`src/player.rc`). `Gpu::vs`/`Gpu::ps` use it, so the executables start in about 2 s; compiling `PS_Mesh` at run time
took about 40 s on the laptop and made every start (and the session-6 "slow exit" in the first seconds, which was
the window not yet existing) that slow. With `WP_SHADER_DIR`, or without the bytecode, the sources are compiled at
run time as before. A new entry point must be added to the list in `build.ps1`, or it is compiled at run time.

## Material textures (`render/textures.*`, `textures/`)

26 tileable 512 × 512 layers in two `Texture2DArray`s (t3 albedo, sRGB; t4 normal xy + roughness), with full mip
chains and an 8× anisotropic wrap sampler (s2). `MaterialTextures::load` decodes the JPEGs with WIC from the
executable's resources (ids 300 + layer and 400 + layer), or from `WP_TEXTURE_DIR`. The layer order must match in
three places: `kTextureLayers` (`textures.cpp`), the `T_*` defines (`scene.hlsl`) and `src/player.rc`.

Meshes have no UVs, so every texture is projected triplanar (`triTex`):
- **World space** (`texWorld`, `texDist`) for static sets. `texDist` blends a near tiling into a second tiling 8×
  larger, turned a quarter, so cliff faces never show a repeat.
- **Object space** (`texObject`) for anything that moves or is instanced: actors (through their bones), trees,
  props. The texture travels with the object.
- `applyTex` multiplies the paint by the texture's detail around its own mean (`texMean`, its last mip), so sets
  keep their colours. The normals blend with the whiteout method; gradients are taken once at the top of
  `material()` and every fetch is a `SampleGrad`, so branches are safe.

Each material decides how strong each layer is per style (Storybook is smoother; Miniature uses felt, clay and
cotton). `WP_NO_TEXTURES=1` (or `Renderer::textures = false`) falls back to the procedural materials, which are kept
for A/B comparisons. Where a procedural material reads better it stays: skin and fur in Storybook, metal, glass,
lamps, the sky.

## Water

Static water meshes carry per-vertex data in their (otherwise unused) bone bytes, written by `setWaterFlow` and
`setFallsCurtain` (`render/mesh.hpp`). The vertex shader passes it on for rigid meshes only.
- **Rivers** (kind 1: velocity, foam, depth). The sets compute a flow field: downstream along the traced
  centreline, fastest mid-channel and in the narrows, parting round each stone (potential flow round a cylinder)
  with a foam pillow upstream and a wake downstream (canyon plates 6–9, 15), and on plate 1 pushed out across the
  plunge pool from the foot of the falls. The shader carries the GIMP-made `water` layer (ripples, and foam in its
  third channel) along the flow in three octaves (`flowLayer`: two phases half a cycle apart, each reset while
  invisible). Through the shallows the bed shows, offset by refraction and dimmed by absorption over the light's
  path; the foam does not mirror. Rivers without a planar reflection mirror the gorge walls rather than the sky.
- **Waterfall curtain** (kind 2: across, drop, aeration; `plungeFalls`). `fallsLayer` maps texture rows to flight
  time from the brink (v² = v₀² + 2gs), so strands stretch as they accelerate: a bottle-green tongue over the lip,
  streaked white from the brink, breaks into white, clumped strands; the edges fray and the rock behind shows where
  the veil thins.
- **Spray** (`SetData::spray`, `World::compose`): a cloud of particle kind 4 at the falls' foot (lumpy billows with
  brighter crowns), billows rising and drifting down the gorge, and a low veil over the pool. Each puff is drawn a
  little toward the lens so the big soft cards never cut into the rock or the pool behind them.
- **Wet rock** (`setRockWet`): static `M_TUFF` vertices can carry a wetness in the same bytes (kind 0); the shader
  holds no snow there and makes the rock darker and glossier. Plate 1's notch round the falls uses it.
- Kind 0 is still water (lakes, the sea): as the original's photographs, almost all reflection over a dark body lit by
  the sky (a Fresnel nearer the physical curve), with long swells running in to the shore and fine ripples stretched
  across the view, each faded out once finer than a few pixels; the reflection is bent mostly vertically, so lights
  stretch into streaks. Rivers (kind 1) also carry long-exposure streaks smeared along the current.

The water data is interpolated with `centroid`: far water is seen almost edge-on, and a sample outside a thin
triangle would extrapolate it. `PS_Mesh` also clears Inf/NaN and clamps the HDR output, so one hot pixel can never
spread through the bloom.

## Photographic backdrops and tree cards (`render/backdrop.*`)

Some plates show a public-domain photograph behind the 3D set (`SetEnv::backdrop`, `BackdropDesc`): `PS_Sky` maps
each view direction through the card's own lens to a photo pixel, inverse-tonemaps it (`invAces`) and blends it over
the procedural sky by the mask's red channel, so stars, aurora and the night sky show above the skyline and the
planar reflection mirrors the photograph too. The mask's green and blue mark a river and a falls, which the shader
flows (`backdropFlow`: two copies half a cycle apart, as the original moved its plates' water). Per plate: placement
(card pixels), exposure, tint and saturation (day for night), and an optional sun drawn over the photo.
- Sources and licences: `textures/backdrops/SOURCES.md`. Only public domain or CC0 (they are committed and embedded).
- `tools\fetch-backdrops.ps1` downloads the sources (untracked); `python tools\make_backdrops.py` (Pillow, NumPy) crops,
  cuts the skyline and draws the water masks; `trempealeau()` builds plate 21's hybrid (bluffs made taller).
- RCDATA 500 + id (colour) and 600 + id (mask); `kBackdrops` in `backdrop.cpp` lists the names.
- Plate 1 is photo-first (the 3D gorge is kept behind `kGorge3D`); the river plates 6–9/15 flatten their 3D walls.

**Tree cards.** Unlit trees (`Kit::tree`) are real trees cut out of public-domain / CC0 photographs
(`python tools\make_trees.py`: the sky grown from the top edge through smooth sky-coloured pixels, only the tree
attached to the crown kept), drawn as `M_PHOTOTREE` cards turned to the fixed lens (11 cards from 5 photographs:
9 rimed winter conifers and 3 snow-dusted dark spruces). The cards' layer is the quad's object z; they are
alpha-tested in the depth pre-pass too (`GpuMesh::cutout`). Because the cards cast no 3D shadow, `buildSet` softly
darkens snow terrain vertices beneath each card's foot (shifted opposite the sun) as a contact blob shadow. Lit
Christmas trees and the photo firs (the Yeti seats stars on them, the bears bend round them) stay 3D. RCDATA 700 +
layer and 800 + layer; `kTreeCards` (tip height, width) in `backdrop.cpp` must match what `make_trees.py` prints.

**Painted signboards (`M_SIGN`, `signTex` on `t8`).** `tools/make_signs.py` renders 20 768 × 256 RGBA PNGs
(`textures/signs/*.png`, RCDATA 900–919) using Windows' Georgia font (no font files committed): RGB holds the painted
board, double gold border, corner studs and lettering, while alpha holds the gold-leaf mask so `PS_Mesh` gives
Storybook a gleaming painted-gold finish and Miniature a warmer hand-painted wood finish. `MeshData::signFace`
packs `(u, v, layer)` into `b[1..3]` (skinned actor meshes) or `w[0..2]` (rigid static meshes). Layers 0–11 are
plate 21's 12 Driftless Region town names, chosen per visit (`H(0xc39d5a17) % 12`) in `World::compose`; layers 12–19
are the Station, Cutter, Sled, Market Stall, Solstice Mill, and Evergreen Express train boards.

**Snow tracks (plate 26).** `World::compose` overlays non-shadowing, low-relief snow-track ribbons flush on `y = 0`
for plate 26 (`tracks26_cutter`: twin steel-runner ruts with raised snow lips and rhythmic horse hoof prints along
`ground(640, 494)`; `tracks26_sled`: both diagonal toboggan lanes from `SledHill/hill.hpp` with packed slat beds,
skeg grooves, snow lips and flanking boot prints), leaving `TreadField` ground height at 0.

## Studies (`app/tool_main.cpp`)

`wp-tool study studies/r1/motion-study.md` measures, rather than eyeballs, these things:
- Ground contact under every walker.
- Footprint clearance between bodies (people and walking animals, `isBody`), naming the closest pair.
- Planted-foot slip (bodies moved as one, such as riders, are counted apart as *carried*).
- The lowest soles.
- The glacier decorations' swaps and the lamp count.
- The skate blades on the ice (skinned from each skater's own mesh).
- Actors against the set's trees and solid pieces. For trees, every vertex of the actor's own skinned mesh is tested
  against the spruce's real outline (`SpruceShell`: the largest radius of its needles and bark per 10 cm slice and
  10° sector). The tree's placement matrix is kept on its `SetObstacle`, so flattened photo firs are measured exactly.

Set pieces record their footprints only while `gSetStudy` is on, so the player pays nothing for this.

## Conventions and pitfalls

- **Units:** metres, seconds, radians.
- **Axes:** y up. The camera looks down −z. Characters face +z, and +x is the character's left.
- Never modify `src/motion/upstream`.
- Object files are named by the source's base name, so two `.cpp` files must never share a name.
- Windows macros: never name variables `near` or `far`.
- `SV_IsFrontFace` is unreliable for these meshes. Flip a normal only when it is back-facing *and* faces away from
  the view.
- Meshes built by the `Library` and the sets live for the whole process. The player exits with `ExitProcess`.
