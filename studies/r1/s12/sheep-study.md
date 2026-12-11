# Sheep (*Ovis aries*) Visual, Anatomical & Biomechanical Motion Study — Session 12

This study documents the root cause of the previous Nativity sheep visual defect, analyzes real winter-fleeced hill sheep (*Ovis aries*, Suffolk / Blackface type) anatomy and biomechanics, and defines the Session 12 model, texture, and motion upgrades (`Cast` model `13`, `Beast::Lamb`).

---

## 1. Root-Cause Diagnosis of Previous Sheep Defects

Inspecting `studies/r1/s11/m3/nativity_zoom.png` alongside `src/art/actors.cpp`, `src/art/characters.cpp`, and `src/motion/upstream/WinterJourney/Cast/Build/cast_bind.inc` revealed two compounding issues:

1. **Bone-0 bind pivot mismatch (broken/detached torso):**
   - `cast_bind.inc` leaves `joints[13][0]` at `{0, 0, 0}` while `sheep.hpp` explicitly pivots bone 0 at `{0, 0.34, 0}` (`b[0] = attach({0, .34f, 0}, V{0, .34f, 0} + chest, ...)`).
   - `actors.cpp` passed `bindFor(ActorGroup::Cast, 13)` directly into `buildBeast(Beast::Lamb, ...)`, which centered the wool torso at `j[0] + (0, 0.03, 0) = (0, 0.03, 0)` — **34 cm below the spine**, lying flat on the snow while the four leg capsules hung detached at `y = 0.05..0.343 m` and the neck floated above.
2. **Low-detail silhouette, cotton material, and mechanical looping motion:**
   - The previous body was a single thin ellipsoid (`0.12 × 0.12 × 0.21 m`) using miniature `M_COTTON` rather than dense winter fleece, with bare stick legs, no upper-leg wool breeches, no tail, no sculpted muzzle/Roman nose, and stick ears.
   - `sheep.hpp` clamped locomotion at `t = 14 s` (stopping all walking permanently after 11 s) and repeated an identical mechanical 11.7 s head-up/head-down sine wave without grazing nibbles, lateral muzzle sweeps, vigilance pauses, ear/tail articulation, or rumination.

---

## 2. Visual & Anatomical Reference (Winter-Fleeced Suffolk / Blackface Sheep)

| Feature | Real Winter Sheep (*Ovis aries*) | Session 12 Implementation (`Beast::Lamb` + `M_SHEEPWOOL`) |
|---|---|---|
| **Winter Fleece Barrel** | Deep, wide, rounded wool coat (`~0.37 m` wide × `~0.50 m` long on a `~0.62 m` tall sheep) with plush brisket, broad loin, and rounded woolly rump | Multi-primitive 5.5 mm SDF barrel (ribcage, brisket cushion, woolly rump, neck ruff) with organic lock displacement + GIMP 3 `sheep_wool` crimped staple texture (Layer 28, `M_SHEEPWOOL`) |
| **Upper-Leg Breeches** | Thick fleece drapes down the shoulders and upper thighs to just above the carpus (knee) and tarsus (hock) | Wool fleece sleeves blended smoothly onto upper-leg bones (`3, 6, 9, 12`), transitioning naturally into sleek dark lower legs |
| **Head & Roman Profile** | Gently convex ("Roman") dark nasal bridge, tapered velvety muzzle with cleft upper lip and slit nostrils, woolly poll topknot between the ears | Sculpted convex nasal bridge, lower jaw, slit nostrils, philtrum cleft, plush woolly poll topknot & jowl fringe, sleek short `M_HORSECOAT` dark facial hair |
| **Ears** | Broad, horizontally cupped leaf-shaped ears (`~11 cm`) set laterally and slightly angled forward/downward; perk and swivel toward sounds | Articulated cupped leaf ears on **bone 15** with velvety dark outer hair and pale grey-pink inner hollow; perk up during vigilance scans and relax during grazing |
| **Eyes** | Wide-set lateral golden-amber/hazel eyes with iconic **horizontal rectangular pupils** and protective bony brow ridges | Sculpted brow ridges, golden-amber irises, horizontal rectangular dark pupils, crisp specular catchlights |
| **Legs & Hooves** | Slender dark cannon bones, slightly thickened carpus/hock/fetlock joints, broad **cloven black hooves** with rear **dewclaws** | Anatomically tapered dark legs (`M_HORSECOAT`), sculpted knee/hock/fetlock bulbs, cleft dark glossy hooves (`M_GLOSSY`) planted cleanly at `y = 0`, rear dewclaws |
| **Tail** | Plump wool-covered hanging sheep tail (`~18 cm`) hanging cleanly over the rump | Articulated woolly tail on **bone 16** that sways softly with stride and flicks playfully while grazing/standing |

---

## 3. Ovine Biomechanical Motion Study

Grounded in ovine gait studies (*Silva et al., 2024*; *Hildebrand, 1965*) and field observation of winter-grazing hill sheep:

### 3.1 Four-Beat Lateral-Sequence Walk
- **Footfall order:** `LH (0.00) → LF (0.25) → RH (0.50) → RF (0.75)` — classic symmetrical lateral-sequence walk maximizing lateral stability on snow.
- **Stride period & duty factor:** Slow winter stroll at `0.18–0.22 m/s`, stride period `0.92 s`, hind duty factor `0.665`, front duty factor `0.635` (alternating tripedal and diagonal/lateral bipedal support).
- **Zero-slip world-locked stance:** Hoof targets stay anchored in world coordinates throughout the entire stance phase (`u < duty`) using smooth quintic swing interpolation (`6s⁵ − 15s⁴ + 10s³`), gentle parabolic hoof clearance (`~4.5 cm`), and fetlock flexion during swing.
- **Locomotion head-bob & body coupling:** Real sheep exhibit a subtle `2×` stride-frequency vertical/fore-aft head nod in counter-phase to forelimb loading, gentle lateral weight shift (`±6 mm`) toward the supporting side, and slight neck extension while walking.

### 3.2 Natural Winter Grazing, Snow-Pawing, Vigilance & Rumination
Across a 52-second behavioral cycle (seeded per visit so no two visits feel mechanical):
1. **Stroll & Approach (`0.6–3.7 s`):** Calm lateral-sequence walk forward from the snowbank toward the Nativity clearing, gently angling to face the open foreground-right snow.
2. **Exploratory Sniff & Snow-Paw (`4.0–5.4 s`):** Neck lowers partway to sniff the snow crust; right forehoof performs one gentle exploratory paw/scrape across the snow before settling firmly back onto `y = 0`.
3. **Active Grazing & Nibble-Plucking (`5.5–13.5 s`, and recurring episodes):**
   - Neck pitches smoothly downward (`-1.48 rad`) while head pitches to `-0.72 rad` (muzzle hovers organically at `y = 0.04–0.07 m` above the snow/straw — never tucking under the chest).
   - Rapid **ovine nibble-pluck micro-tugs** (`2.4 Hz` small vertical/fore-aft pulls) combined with slow **lateral forage sweeps** (`±16°` neck/head yaw).
   - Ears relax slightly outward/downward; woolly tail gives occasional relaxed flicks.
4. **Alert Vigilance Scan (`13.8–20.5 s`):**
   - Head lifts cleanly to alert posture (`+0.12 rad` neck elevation); **ears perk up and swivel forward** (bone 15).
   - Deliberate wide panoramic scan (`±28°` head yaw, `±12°` neck yaw) looking toward the Nativity crib/manger and out across the meadow, taking advantage of sheep's ~300° monocular field of view.
5. **Calm Standing Rumination / Cud-Chewing (`20.5–28.0 s`) & Second Repositioning Stroll (`28.5–31.8 s`):**
   - Soft breathing ribcage expansion (`~0.32 Hz`), rhythmic subtle cud-chewing head/muzzle micro-motion (`~1.35 Hz`), independent quick ear twitches, and a calm second short stroll along a gentle curve (`~0.50 m`) followed by a second grazing & manger-watch cycle.

---

## 4. Verification Targets
- `wp-tool study`: **0.0 cm** ground contact error, **0 tree hits > 5 cm**, positive clearance from shelter posts, Nativity figures, and Donkey.
- Visual close-up strip (`studies/r1/s12/sheep_strip.jpg` + `sheep_closeup.png` in Storybook & Miniature styles): confirm attached plush fleece barrel, realistic head/muzzle/ears/eyes, grounded cloven hooves across walking, snow-pawing, grazing, and alert vigilance frames.
