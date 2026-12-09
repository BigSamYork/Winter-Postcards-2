# Changelog

## 2.0.0-r1 (in progress)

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
