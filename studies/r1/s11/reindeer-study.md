# Reindeer (*Rangifer tarandus*) Visual & Anatomical Study — Session 11

This study guides the Session 11 anatomical rebuild and texture-map upgrade of the reindeer models (`Beast::Hind`, `Beast::Calf`, and Santa's harnessed team `Wildlife` model `6`).

## 1. Key Visual Differences: True Reindeer vs. Generic Deer

Previous models (`src/art/characters.cpp` `Beast::Hind`) had the slender silhouette, shiny bare black nose, narrow pointed ears, and thin stick antlers of a generic whitetail deer. Real Arctic reindeer/caribou differ sharply:

| Feature | Generic Deer (Old Model) | True Reindeer / Caribou (*Rangifer tarandus*) | Implementation Target |
|---|---|---|---|
| **Muzzle & Nose** | Tapered narrow snout with a bare, glossy black button nose | Broad, blunt, **fully furred velvety pale muzzle** (reindeer are the only deer whose entire rhinarium is densely covered in hair to warm Arctic air); subtle Roman/convex nasal profile | Wider blunt muzzle capsule + velvety pale-cream furred nose pad (`M_REINDEERFUR`, no glossy bare nose unless Rudolph), sculpted nostril slits & lower chin |
| **Ears** | Narrow, tall, pointed | **Shorter, broader, rounded, heavily furred** ears set laterally to minimize Arctic heat loss | Sculpted broad rounded oval ears with dense pale inner ear fur |
| **Neck & Mane** | Slender upright neck, thin mane strip | **Thick, muscular, lower-carried neck** with a prominent shaggy **creamy-white winter neck ruff/mane** draping down the throat and brisket | Fuller deep neck + layered shaggy sculpted cream-white throat/brisket ruff |
| **Body & Winter Coat** | Uniform solid brown capsule | **Stocky, deep-chested Arctic barrel** with dense hollow-hair winter pelage and bold seasonal color zoning: dark chocolate/grey-brown saddle, dorsal ridge, face mask & legs; pale silver-cream neck ruff, shoulder blaze, flanks, belly & rump patch; dark flank stripe; pale sock rings above hooves | Stockier SDF torso + SDF `painter` seasonal winter pelage zoning + new seamless 512×512 `reindeer_fur` albedo/normal/roughness texture map (`M_REINDEERFUR`, layer 27) |
| **Hooves & Feet** | Narrow vertical cylinders | **Large, broad, crescent-shaped cloven snowshoe hooves** with prominent rear **dewclaws** for walking on deep snow & ice | Broad splayed cleft hooves + sculpted rear dewclaws on all four legs |
| **Antlers** | Short upright 3-prong sticks | **Sweeping backward-then-forward C-curve main beams**, distinctive forward-projecting **palmated brow tine ("shovel")** overhanging the nose, bez tine, and multi-point palmated crown tines (both bulls and winter cows carry antlers) | Multi-curve main beams + sculpted palmated brow shovel + bez & top-palm crown tines |

## 2. Texture Map & Shading Targets
- **`textures/reindeer_fur_a.jpg` / `_s.jpg`** (Layer 27, RCDATA `327`/`427`): coarse clumped Arctic hollow-hair winter fur with directional guard-hair normals, subtle frosted tip highlights, and soft matte-velvet roughness (`0.72–0.88`).
- Triplanar object-space mapping (`texObject`) travels cleanly across animated limbs and neck without stretching, paired with warm rim-lit sheen (`s.sheen = 1.15`, `s.rim = 0.85`) so backlit winter fur glows naturally on Plate 4 (`Story::Deer`), Plate 5 (`Story::Sleigh`), and foreground actor wipes.
