# Horse Photorealism & Equine/Caribou Locomotion Study (Item 5.2)

**Date:** Session 14  
**Scope:** `src/art/actors.cpp` (`Village` model `9` Horse & `30` HorseLimbs), `src/motion/choreo.cpp` (biomechanical equine & caribou gait refinement)  
**Plates:** Plate 26 (`Story::Cutter`), Plate 4 (`Story::Deer`), Woodland Guests (`Guest::Deer`)

---

## Part A — Photorealistic Equine Head, Neck, Throatlatch & Full Mane Study

### 1. Diagnosis of Previous Horse Model (`WP_Revisions/image3.png` & `actors.cpp:745-875`)

Inspecting the reference screenshot (`WP_Revisions/image3.png`) alongside `src/art/actors.cpp` reveals four clear anatomical flaws:
1. **Backward neck-base kink:** In `HorseBind`, `h[15] = {0.47, 1.48}` (withers/neck root) sits *ahead* of `h[2] = {0.365, 1.77}` (`0.365 < 0.47`), causing the lower neck capsule to lean **backward** out of the chest before snapping forward toward `h[3]` and `h[4]` — creating an awkward goose-neck kink instead of a powerful sweeping carriage-horse crest!
2. **Disconnected jowl & narrow tubular snout:** On head bone `13`, `jowl` (`h[13] + {-0.06, -0.09, ±0.042}`) hung loosely beneath the cheek line with a deep crease separating it from the throatlatch and nasal bridge, while `brow -> midNose -> muzzle` collapsed into a skinny downward tube.
3. **Flat forehead-to-muzzle transition:** Real horses have a broad, gently triangular planar forehead narrowing cleanly into flat-sided nasal bones, a defined cheekbone crest (facial crest), an integrated rounded masseter cheek sweeping smoothly into the jawline (mandible), and a square-rounded, velvety mobile muzzle with crescent nostrils and distinct upper/lower lip cleft + chin.
4. **Sparse, thin mane:** Only 20 narrow locks (`w0 = 0.028 m`, `thick = 0.016 m`) mostly falling to `+z`, leaving visible bald gaps along the crest line and an almost bare profile when viewed from the camera-facing side.

### 2. Reference Proportions (Winter Carriage / Draft-Cross Horse)

Modeled on winter Morgan / Percheron-warmblood carriage horses (15.3–16.1 hands, heavy winter coat):
- **Neck & Crest Arch:** Smooth convex dorsal crest (nuchal ligament / splenius) rising cleanly upward-and-forward from the withers (`x ≈ 0.34, y ≈ 1.62`) through a muscular mid-neck (`x ≈ 0.56, y ≈ 1.88`) to a high arched poll (`x ≈ 0.78, y ≈ 2.12`), while the ventral trachea/windpipe line sweeps gracefully up from the deep brisket/chest (`x ≈ 0.58, y ≈ 1.38`) into a clean, well-defined **throatlatch** right behind the jowl!
- **Head Wedge & Planes (Bone 13):**
  - Head length (poll to muzzle tip): `~0.60 m` angled at `~50–54°` from horizontal (alert carriage-horse flexion at the poll).
  - Broad cranium/forehead between the eyes (`width ≈ 0.21 m`), gently tapering straight-to-subconvex nasal bridge (`width ≈ 0.12 m` at mid-nose, flat cheek sides).
  - Deeply integrated **masseter cheek / jowl** blending seamlessly from the lower ear base through the rounded jaw angle (`mandible`) forward along the lower jawbone right into the chin groove — zero floating ball!
  - **Sculpted velvety muzzle:** Rounded soft upper lip projecting slightly over the lower lip, distinct chin prominence, laterally flared crescent nostrils (`alæ`), dark satin almond eyes set beneath subtle supraorbital arches, and sculpted forward-tilted tulip ears with recessed inner conchae.
- **Full, Lush Multi-Layered Winter Mane & Forelock:**
  - **Under-crest mane base:** Continuous sculpted thick dark hair crest running along the dorsal ridge from withers to poll (eliminating any bald gaps from every camera angle!).
  - **56 multi-layered overlapping `M_ANIMALHAIR` tresses:** Built in two depth tiers (full-bodied under-layer + longer wind-rippled cascading outer tresses) flowing richly along the neck with natural gravity drape, thicker through the mid-neck (`len = 0.28–0.38 m`), and a balanced subset of windswept locks draping on the camera-facing side so both sides look abundant and photorealistic!
  - **Layered Forelock:** 7 tapered strands sweeping from behind the poll between the ears over the white forehead star.

---

## Part B — 4-Beat Equine Walk Motion Study & Caribou/Reindeer Carry-Forward

### 1. Equine 4-Beat Lateral-Sequence Walk Biomechanics

The natural horse walk is a **four-beat, lateral-sequence, symmetrical gait** with no aerial suspension phase:
- **Footfall order & phase offsets:** Left Hind (`0.00`) -> Left Fore (`0.25`) -> Right Hind (`0.50`) -> Right Fore (`0.75`).
- **Duty factor:** `0.62–0.64` (alternating 2-leg lateral/diagonal support and 3-leg tripod support).
- **Key biomechanical signatures missing or muted in previous solver (`village.hpp:302-356`):**
  1. **Stance-phase fetlock dorsiflexion (load sink):** Upon hoof landing, the horse's weight loads the suspensory apparatus and flexor tendons, flexing the fetlock joint cleanly downward (`~18–24°` peak at `u ≈ 0.30` of stance) before elastic recoil drives heel-lift and toe breakover (`u ∈ [0.50, 0.63]`).
  2. **Distinct swing-phase joint flexion:**
     - **Forelimb:** Rapid early-swing carpal (knee) folding (`~52–62°`) as the hoof breaks over the toe, lifting cleanly to clear winter snow, followed by smooth forward protraction and brief pre-landing extension so the hoof lands flat/heel-first with **zero ground slip**.
     - **Hindlimb:** Coordinated hip-stifle-hock flexion pulling the hind hoof forward in a low sweeping arc, tracking cleanly into the forehoof's footprint ("tracking up").
  3. **Scapular/croup & 2×-stride head-neck balance nod:**
     - As each forelimb accepts weight, the withers drop slightly (`~1.5 cm`) and the head/neck **nods downward and forward** (`2×` per stride cycle, phase-lagged from neck base `h[15]` through `h[2..4]` to poll `h[13]`) to shift the center of mass smoothly over the support column.
     - Simultaneously, the croup rolls subtly (`±2.2°`) and rises over the loaded hindlimb, while the tail sways rhythmically in counter-phase.

### 2. Carry-Forward to Arctic Caribou / Reindeer (`Story::Deer` & `Guest::Deer`)

Arctic caribou (*Rangifer tarandus*) share the exact same 4-beat lateral-sequence walk (`LH -> LF -> RH -> RF`) and zero-slip hoof-loading mechanics, with three species-specific adaptations carried directly into `src/motion/choreo.cpp`:
1. **Carriage & Neck Mechanics:** Caribou hold their neck longer and more horizontal than a carriage horse, with a smooth horizontal-elliptical head nod (`2×` stride) that stabilizes their sweeping antler rack as they walk.
2. **Snow-Clearing High-Knee Breakover:** In winter snow, caribou exhibit crisp carpal/hock flexion during early swing and elastic fetlock sink on their wide splayed snowshoe hooves during mid-stance — keeping stance hooves locked firmly to the snow with zero sliding.
3. **Expressive Behavioral Layer (Item 5.3):** Layered directly atop the walking and standing phases without disturbing planted hooves:
   - Curious left/right head yaw scans (`±22–38°`) and endearing lateral head tilts (`rz ±10–18°`).
   - Periodic smooth **grazing cycles** for both adult hinds and calves (lowering neck + muzzle cleanly to snow surface `y ≈ 0.06 m`, never clipping underground, with gentle snow-nosing micro-tugs and front-hoof snow-pawing!).
   - Playful calf prancing hops, antler/head-shake flicks, and joyful sibling play-bows!
