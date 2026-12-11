# Material textures

Every texture here was made in GIMP 3 by `tools/gimp/make_textures.py` (run it with `tools/make-textures.ps1`).
They are 512 × 512, tile seamlessly, and are embedded into both executables (`src/player.rc`). The renderer
loads them into two texture arrays (`src/render/textures.cpp`) and samples them triplanar (`shaders/scene.hlsl`,
`T_*`). Two kinds of layer:

- **Scanned:** made from public-domain scans. Every scan comes from [ambientCG](https://ambientcg.com), whose assets
  are all released under the [Creative Commons CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/)
  public-domain dedication. `tools/fetch-textures.ps1` downloads the 1K PNG sets into `textures/source/` (not
  tracked).
- **Hand-made:** generated entirely in GIMP from its noise, blur and path-stroke operations. No source image.

No texture is derived from the original show's photographs.

## Files

| File | Channels |
|---|---|
| `<name>_a.jpg` | Albedo (sRGB), with 60 % of the ambient occlusion baked in |
| `<name>_s.jpg` | Normal x, normal y (OpenGL convention, +y up the image), roughness. For `water` the third channel is foam, for `falls` it is strand density |

The renderer divides each albedo by its own average colour and multiplies by the set's paint, so a texture carries
a material's detail and local colour shifts. The set keeps its overall colour.

## Layers

| # | Layer | Source | Used for | GIMP processing |
|---|---|---|---|---|
| 0 | `rock_strata` | ambientCG Rock061 | Canyon sandstone (plates 5–9, 15, 16) | Seamless LoHalo resample, mean-curvature blur, large-scale light removed (divided by a wrapped Gaussian blur), part desaturated, contrast raised |
| 1 | `rock_ledge` | ambientCG Rock030 | Yellowstone gorge, sea cliffs, mountain faces, boulders | Same as above |
| 2 | `rock_boulder` | ambientCG Rock062 | Stonework (`M_STONE`), river beds, the bed seen through river water | Same as above |
| 3 | `bark_scaly` | ambientCG Bark004 | Conifer bark, all Miniature bark | Same as above |
| 4 | `bark_furrow` | ambientCG Bark001 | Broadleaf bark (Storybook) | Same as above. The normal map is rebuilt from the height map (the scan's own is nearly flat) |
| 5 | `wood_grain` | ambientCG Wood049 | Logs, posts, sleds, tools | Same as above. Normals from height |
| 6 | `wood_paint` | ambientCG PaintedWood009C | Painted boards: doors, signs, facades | Same as above, strongly desaturated so the set's paint colour shows |
| 7 | `snow_fine` | ambientCG Snow006 | Fresh-snow grain (Storybook) | Same as above |
| 8 | `snow_drift` | ambientCG Snow008A | Wind ripples on snow (both styles) | Same as above |
| 9 | `ice_natural` | ambientCG Ice003 | Faint frozen cracks under rink and pond ice | Same as above. Normals from height |
| 10 | `ice_rink` | Hand-made | Skate scratches on rinks and ponds | 190 GIMP-stroked bezier arcs of random width and opacity, plus 14 short gouges, over a faint solid-noise frost |
| 11 | `cloth` | ambientCG Fabric030 | Woven wool coats and trousers (Storybook) | Same as the scans above |
| 12 | `felt` | ambientCG Fabric034 + hand-made fuzz | All Miniature cloth, Storybook felt | Scan, plus short fibres in three directions (GIMP Hurl and motion blur) and solid-noise fuzz |
| 13 | `knit` | ambientCG Fabric018 | Sweaters, scarves, hats | Same as the scans above |
| 14 | `leather` | ambientCG Leather030 | Boots, belts, harness | Same as the scans above. Normals from height |
| 15 | `brick` | ambientCG Bricks085 | Brick walls | Same as above (the 2:1 sheet is repeated to a square first) |
| 16 | `roof` | ambientCG RoofingTiles013A | Roof tiles on the top faces of `M_ROOF` (most roofs are under snow; their undersides take `wood_grain`) | Same as above |
| 17 | `plaster` | ambientCG Plaster001 | Rendered, painted masonry (`M_PLASTER`): the avenue's shopfronts (plates 11, 25) | Same as above |
| 18 | `asphalt` | ambientCG Asphalt031 | Streets, sidewalks, the plaza (`M_PAVING`) | Same as above |
| 19 | `sand` | ambientCG Ground049A | River sand, desert soil (`M_SAND`) | Same as above |
| 20 | `dune` | ambientCG Ground097 | Wind ripples over the sand | Same as above |
| 21 | `needles` | Hand-made | Conifer boughs | Crossing sprays of short strokes (Hurl specks and motion blur at ±38° and 90°), clumped by solid noise into twigs |
| 22 | `clay` | Hand-made | Miniature skin (modelling clay) | Fingerprint whorls (contour lines of a solid noise), tool smudges (motion-blurred specks), fine grain |
| 23 | `cotton` | Hand-made | Miniature snow and cotton-wool trims | Long soft fibres in six directions (motion blur), gathered into tufts by solid noise |
| 24 | `water` | Hand-made | Running water (rivers); lakes and the sea, drifting with the wind | Normals from three octaves of solid noise (swells, chop, ripples). Foam: bubble clusters (Hurl, blurred round), lacy rims (their high-pass), gathered into rafts |
| 25 | `falls` | Hand-made | Falling water (the Lower Falls) | Long vertical strands and finer threads (solid noise stretched along y), clumped where the curtain breaks up |
| 26 | `horse_coat` | Hand-made (Python/NumPy procedural) | Horse coat (`M_HORSECOAT`) | Seamless FFT-filtered directional short hair shafts, subtle organic flow warp, delicate dappling, satin coat normal & roughness |
| 27 | `reindeer_fur` | Hand-made (Python/NumPy procedural) | Reindeer & Donkey winter pelage (`M_REINDEERFUR`) | Seamless FFT-filtered coarse Arctic hollow-hair winter tufts, guard hairs with frosted peaks, clumped fur normal & matte-velvet roughness |
| 28 | `sheep_wool` | Hand-made (GIMP 3) | Sheep winter fleece (`M_SHEEPWOOL`) | Two-scale warped Voronoi wool locks bridged by 8-angle GIMP crimped fibre strokes, lanolin crevice AO, plush tuft normals |
| 29 | `workshop_floor` | ambientCG WoodFloor040 | Santa's Workshop wide-plank floor (`M_FLOORWOOD`) | Seamless LoHalo resample, preserved plank variation & knots, height-derived plank-groove normals, satin-varnish roughness |
| 30 | `workshop_wall` | ambientCG Plaster003 | Santa's Workshop hand-troweled walls (`M_WORKSHOPWALL`) | Seamless LoHalo resample, height-derived trowel-swirl normals, matte limewash plaster roughness |
| 31 | `bench_wood` | ambientCG Planks023A | Santa's Workshop oak benches & wainscot (`M_BENCHWOOD`) | Seamless LoHalo resample, rich dark oak plank seams & grain, height-derived normals, hand-rubbed linseed-oil sheen |
| 32 | `limestone_ashlar` | Hand-made (GIMP 3) | Dressed cut-limestone ashlar masonry (`M_LIMESTONE`) | 8 staggered running-bond courses, correlated warm-buff block variation, recessed lime-mortar joints, sedimentary bedding grain & chisel normals |
| 33 | `rundle_stone` | Hand-made (GIMP 3) | Coursed alpine Rundle stone masonry (`M_RUNDLESTONE`) | 12 irregular charcoal-slate/pewter ledger courses, split-face fracture relief normals, recessed mortar cavity AO |
| 34 | `sleigh_lacquer` | Hand-made (Python/PIL procedural) | Victorian Santa's Sleigh crimson lacquer & gold filigree (`M_SLEIGH`) | Mahogany woodgrain under glossy crimson lacquer, beveled panel molding, embossed 24k gold-leaf Victorian scrollwork & corner medallions, dual lacquer/gold roughness |
| 35 | `gift_wrap` | Hand-made (Python/PIL procedural) | Holiday gift boxes (`M_GIFTWRAP`) | Woven linen paper grain, seamless tartan holiday plaid bands, metallic gold-foil pinstripes & stamped 6-point snowflakes with foil/paper roughness contrast |

## Rebuilding

```
powershell -ExecutionPolicy Bypass -File tools\fetch-textures.ps1      (downloads the CC0 scans, about 300 MB)
powershell -ExecutionPolicy Bypass -File tools\make-textures.ps1       (GIMP 3, 4 instances in parallel, about 20 minutes)
powershell -ExecutionPolicy Bypass -File tools\make-textures.ps1 -Only water,falls
```

The full-precision layers (albedo with occlusion, normal with height and roughness) are kept as PNGs in
`textures/source/_png`, and previews (the albedo tiled 2 × 2, with the normal, height, occlusion and roughness) in
`textures/source/_preview`. Set `WP_TEXTURE_DIR=<path to textures>` to load the JPEGs from disk without
rebuilding, and `WP_NO_TEXTURES=1` to render the procedural-only look for comparisons
(`tools/texture-ab.ps1`).
