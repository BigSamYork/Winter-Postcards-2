# Changelog

## 2.0.0-r1 (in progress)

### Session 6
- **On GitHub:** <https://github.com/BigSamYork/Winter-Postcards-2> (public). `.gitignore` keeps out the build output,
  earlier sessions' study images, and every study image that shows the original's park photographs. Those photos
  are licensed only inside the finished show.
- **Nobody walks through a tree any more.** The study measures every nearby actor's own skinned mesh against each
  spruce's real trunk and needles; no tree is reached deeper than 5 cm (it was 67 cm). Evidence: `studies/r1/s6`.
  - The young firs on plates 2, 4 and 29 now spread as wide as the original's tree cards (0.33-0.71 of their
    height) and are 75 % as deep toward the lens. The cards were flat, so the picture's silhouette is unchanged.
  - Their tips sit exactly where the Yeti seats his stars: the random height jitter of set spruces no longer applies to
    them.
  - Staging, marked `Winter Postcards 2 (3D)` in the code:
    - The bears' crossing on plate 4 bends in front of the east fir and turns wide of the west fir.
    - The bear crossing on plate 2 bends in front of the cabin fir, next to the original's own stump detour.
    - On plate 4 the Nativity stands 0.8 m nearer the lens. That puts it on the Yeti's star-placing route, so, like the
      deer and bears already in the original, the Yeti no longer visits the plate-4 Nativity: no random visit, and
      Y is held for a later card.
- The avenue (11, 25) leaves its cross street open, so walkers no longer leave the picture through a shop wall. The
  carved shop is beyond the frame edge, so the facades you can see are unchanged.
- Santa's coat ends at mid-thigh, like the classic coat, so his knees show when he walks in profile.
- **`wp-tool study`:**
  - Spacing and slip now count only people and walking animals. The large "rider slips" were the horse's legs and
    locomotive parts read as feet: the Express now slips 0.6 mm (p99), the Cutter 4.7 mm.
  - The closest pair, the worst slip and the lowest sole each name the actors and the moment.
  - Pairs that are both beyond the picture's edges are skipped.
  - `study <out> spacing|obstacles` runs one section (with ground contact) for quick work.
- **Motion contact sheets** in both styles: walking, snowball, deer, bears and skating
  (`studies/r1/s6/contact_*.jpg`).
- Tools:
  - `shots` takes `bears` / `yeti` tokens to call a guest, and seeds above 2³¹.
  - `montage --crop x y w h`.
  - `actors` takes an optional call and prints people's hip, knee and sole heights.
- Our own GIMP-made textures are now allowed where they look better than the procedural materials (`PLAN.md` §0).

### Session 5
- **The Glacier elves now decorate their fir** (evidence: `studies/r1/s5`, sheets `studies/r1/sheet5-s0|s1`):
  - A new fir shaped to the original's needle cone: whorls of drooping, snow-laden fishbone boughs.
  - Everything the elves hang, from the original build tables:
    - 10 glass balls.
    - 14 strands of 9 lamps.
    - 18 garlands, each with a red ribbon, gold bells, candy canes and its share of the other 76 lamps (202 in all).
  - Each piece travels in an elf's hand and then stays on the tree. The study measures the swap as 0.0 mm.
  - The lamps twinkle as the original's. When the Yeti seats the star (309.65 s) they run the red-and-green light
    show for the card's last 30 s.
  - A warm glow on the boughs and the elves grows as the lamps go up.
- The visiting elf crew on plates 4, 26 and 29 now brings its fir; it used to lean its ladder on thin air.
- Fixed:
  - Whenever an elf hung a lamp strand or garland, it was holding a stretched glass ornament instead.
  - The light show froze 9 s in.
  - The Cast skaters' blades floated 2 mm above the ice (they now touch it: median 0.0 mm).
  - Plate 5's distant canyon walls showed a plaid pattern.
  - Plate 22's shoreline was stair-stepped.
- Sets shared by several stories are now shaped for all of their walkers:
  - The avenue's sidewalk spruces stand clear of the parcel courier's doorsteps.
  - Plate 2's snag stands clear of the bears.
  - Plate 29's snow mound stands clear of the visiting elves' stage.
- **`wp-tool study`** now also reports:
  - The glacier decorations (swaps and lamps lit).
  - The skate blades on the ice, skinned from each skater's own mesh.
  - Actors against the set's trees and solid pieces.
- New `wp-tool actors` command (every actor at a moment) and an optional start time for `wp-tool bench`.
- Docs: `README.md`, `docs/ARCHITECTURE.md` and `docs/STYLES.md`.
- **Performance:** the Glacier card runs at 62 fps with the fir fully decorated (Storybook) and 57 fps (Miniature)
  on the laptop (1920×900, 4× MSAA). The 202 lamps are one instanced draw.

### Session 4
- Rebuilt the four weakest plates against their photographs (evidence: `studies/r1/s4`, sheets `studies/r1/sheet4-s0|s1`):
  - **1 Yellowstone:** a V gorge from a snowy spur. It has spired golden walls, snow on the ledges, a teal river winding
    to the Lower Falls (a new animated curtain with spray), forested rims and a forested ridge behind.
  - **3 Lantern Court:** the photograph's aerial view. The lens rises to 45 m and pitches 30° down, which is safe because
    only Quiet cards use this plate. Log cabins with decks and steps and the red lodge are placed by tracing the photo.
    The court has a lit tree, and frosted spruces fill the rest.
  - **12 Town tree:** a dense multicolour town tree under a white star, a big bare elm lit from the street, and a low
    white clapboard and brick block. The sky is navy.
  - **22 Glacier:** the range's crest traced from the photograph's skyline, the moonlit faces carved into spurs, and a
    diagonal shore. The elves, the fire and the Yeti's lane stay on level snow.
- `mountainRange` brings its near edge down to the ground, so the avenue's mountain (11, 25) no longer floats.
- Rebuilt plate 14 (the lighthouse on a sheer jointed cliff, the house in coloured lights, the lake meeting the sky at the
  photo's line) and reshaped the canyon (6–9, 15): walls right behind the far bank, a V with sky above it, moonlit
  grey-brown rock.
- **Ground contact:** the terrain under every card's walkers is flattened to the choreography's floor. The worst sinking
  was 43 cm before and is 0 cm after.
- **`wp-tool study`** writes `studies/r1/motion-study.md`: ground contact, clearance, planted-foot slip and lowest sole,
  all measured.
- Brick fades its mortar pattern at distance (no moiré).
- New materials: canyon rock (`M_TUFF`), falling water (`M_FALLS`) and distant forest canopy (`M_FORESTFAR`).
- New props and options:
  - `townTree` and `plungeFalls`.
  - `bareTree(..., generations)` for dense crowns.
  - Duplex cabins (`units`) with entry decks (`decks`) and bare flat roofs (`roofSnow`).
- **Performance:**
  - Three levels of detail for spruces, chosen by on-screen size.
  - Per-pass frustum culling for the main view, the reflection and each shadow cascade.
  - Results on the laptop (1920×900, 4× MSAA):

    | Card | Before | After |
    |---|---|---|
    | Deer on plate 4 | ~20 fps | ~38 fps |
    | Plate 1 | 9.5 fps | ~25 fps |
    | Plate 3 | 8.9 fps | ~21 fps |
    | Plate 29 | 41 fps | ~50 fps |

### Session 3
- Rebuilt the sets to match the 30 original plates. Most are now night scenes lit by Christmas lights; the evidence is in
  `studies/r1/sheet3-s0|s1`.
- New props:
  - Grand decorated tree (warm-white or multicolour) with presents.
  - Lit spruces and bulb-wrapped bare trees.
  - Lighthouse and Joshua trees.
  - Outlined, garlanded and flat-roofed buildings.
- New materials: sandstone strata, snow-scrub slopes and salt crust. New sky feature: the Milky Way.
- The renderer now takes 48 point lights, ordered by importance near the action. Night bloom and self-lit water were added.
- `tools/devshot.ps1` is a build-and-render helper for set work.

### Session 2
- Player app:
  - Modes: show, `/w`, `/garage`, `/s`, `/c` and `/p`.
  - Keys, including **S** for the style dissolve.
  - Background card preparation and dynamic resolution.
- Renderer made 3–13× faster with a depth pre-pass and cheaper shading. The snow "dash" artefact is fixed.
- Polar-night whale (surfacing, fountain, sprays, dive).

### Session 1
- Specifications, D3D11 engine, characters in both styles, and the verbatim upstream choreography for all stories.
- First-pass sets.
