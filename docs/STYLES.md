# The two art styles

Press **S** in the player to switch styles (a 0.8 s dissolve), or start with `/storybook` or `/miniature`. The
choice is saved. Both styles play the **same** choreography, clock, route and camera. Only the construction of the
models, the materials and the camera grade differ, so any postcard can be compared frame for frame.

## Storybook 3D

A feature-animation holiday special.

- **Proportions** (`art/characters.cpp`, `styleK`):
  - Heads ×1.26, hands ×1.28, feet ×1.12.
  - Softer blends between body parts (×1.35), so silhouettes are chunky and rounded.
- **Surfaces:** smooth cloth (`M_CLOTH`), soft skin, saturated colours, snow with glints.
  - Textures at about 70 % strength: woven wool cloth, furrowed broadleaf bark, fine snow grain with wind ripples,
    skate-scratched rinks, scanned rock on every cliff.
- **Light:** a warm key, a cool fill and a strong rim, with soft shadows and bloom.
- **Grade** (`World::compose`):
  - Saturation 1.14, contrast 1.06.
  - Vignette 0.22, bloom 0.085 × the set's bloom.
  - No depth of field.
- **Timing:** smooth, at the display rate.

## Stop-Motion Miniature

A hand-made model set in the spirit of Rankin/Bass and Laika.

- **Proportions:**
  - Heads ×1.10, hands ×1.06, feet ×1.02.
  - Real-world limb ratios.
- **Surfaces:**
  - Felt cloth (`M_FELT`) and cotton-wool trims and snow (`M_COTTON`).
  - A slight clay lumpiness on every body part (the SDF noise, `clay`).
  - Glass-bead eyes, glitter, painted wood.
  - Textures at full strength: every cloth is felt, skin is modelling clay with fingerprints, the snow is cotton
    wool, and bark is the scaly, carved-looking one. Water ripples are larger, as on a resin-and-gel model river.
- **Props are built differently:**
  - Spruces have more, lumpier tiers.
  - The elves' fir has brighter needles and whiter snow loads.
  - Lamps and garland ribbons are chunkier (felt ribbon instead of glossy).
- **Camera:**
  - Tilt-shift depth of field (7.5 px, focused on the action).
  - Film grain 0.032 and gate weave.
  - Vignette 0.38, contrast 1.1, saturation 1.08.
  - A warmer gain.
- **Light:** practical bulbs flicker slightly (`FrameDesc::flicker`), and exposure is a little brighter.
- **Timing:**
  - The world is animated **on twos**: the clock is stepped to 12 poses a second before the choreography runs.
  - Each object gets a tiny per-step "boil" (a jitter of a quarter of a millimetre in the vertex shader).
  - The light show and the lamps' twinkle use the same stepped clock.

**Claudia is the exception** (at the user's request, session 8): her body follows each style, but her face and hair
are realistic and identical in both (`Outfit::realHead`, `M_SKINFINE`, `M_HAIRFINE`; see ARCHITECTURE "Characters").
Her head is the Storybook size in both styles.

## Where the style is decided

| Piece | Where |
|---|---|
| Body proportions, materials, eyes | `art/characters.cpp` (`styleK`) |
| Props, trees, the glacier fir and decorations | `world/props.cpp`, `world/glacier.cpp` (`mini(s)`) |
| Sets (exposure, fog) | `world/sets.cpp` (end of `buildSet`) |
| Clock on twos, grade, depth of field, grain | `world/world.cpp` (`World::compose`) |
| Boil, felt/cotton/clay shading, glitter | `shaders/scene.hlsl` (`STYLE`) |
| Texture choice and strength per style | `shaders/scene.hlsl` (`material()`, `mini`, `kS`); the layers in `textures/` |
| Tilt-shift, grain, weave | `shaders/post.hlsl` |

Meshes are cached per style (`Library` keys include the style), so switching is instant once both styles of a card
are prepared. The player's `Preparer` builds both styles in the background.
