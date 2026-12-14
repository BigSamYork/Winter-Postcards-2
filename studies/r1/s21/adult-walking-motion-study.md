# Motion Study: Adult Human Walking & Leg Position vs. Skating/Skiing Rigs (Session 21)

## 1. Objective & Hypothesis

**Observation:** Even after raising adult pelvis heights in Session 16, adult walkers still exhibited unnatural leg positions that looked suited to ice skating or skiing rather than human walking. The user hypothesized that the skating/skiing leg configuration was being reused for walking.

**Goal:** Audit the human skeleton bind tables, inverse-kinematics leg solvers, and stride generators across `Cast` (`src/motion/upstream/WinterJourney/Cast/`), `Village` (`src/motion/upstream/WinterJourney/Village/`), and `gait.hpp`, compare them quantitatively against textbook human gait biomechanics (Perry & Burnfield, *Gait Analysis*; Winter, *Biomechanics and Motor Control of Human Movement*), and implement a dedicated biomechanical adult walking leg solver while leaving skating and skiing untouched.

---

## 2. Root-Cause Findings: Why Walking Reused Skating/Skiing Leg Positions

Inspecting `src/motion/binds.hpp`, `Cast/Build/cast_bind.inc`, `Village/Build/models.inc`, `Cast/cast.hpp`, `Village/village.hpp`, and `Cast/walk_style.hpp` confirmed the hypothesis directly — **every human character shares the wide A-stance ice-skating bind rig from `RibbonRink` (`rink::Bind`)**, and six skating/skiing-style assumptions were carried into the walking solvers:

### Finding 1 — Wide Skating A-Pose Bind + Outward Knee Pole (`±0.08`) + Straddle Step Width (`±10–14 cm`)
- **Bind skeleton (`binds.hpp` / `cast_bind.inc` / `models.inc`):**
  - `AdultM`: `LHIP.x = +0.114 m`, `LKNEE.x = +0.157 m` (`+6.0°` abducted outward), `LANKLE.x = +0.216 m` (`43.2 cm` wide skating A-pose).
  - `Woman`: `LHIP.x = +0.101 m`, `LKNEE.x = +0.143 m` (`+6.1°` abducted outward), `LANKLE.x = +0.173 m` (`34.7 cm` wide A-pose).
- **Wide step marks:** `Cast` walkers placed boots at `±0.098–0.105 m` (`20 cm` center-to-center), while `Village` walkers (`fair_visit.hpp`, `doorScene`, `flatSled`) placed boots at **`±0.135–0.139 m` (`27–28 cm` wide straddle — wider than the hips!)**.
- **Outward knee pole:** `Cast::Rig::begin` (`cast.hpp:39`) and `village_pose::sole` (`village.hpp:51`) used `pole = {±0.08, 0, 1}`, pushing knees outward over wide edges as in ice skating and alpine skiing rather than tracking sagittally over the second toe.

### Finding 2 — Un-Splayed A-Pose Limb-Length Geometry Forced `>= 16.2°` Permanent Stance Knee Bend
- For `AdultM`, thigh + shin length is `la + lb = 0.4225 + 0.4774 = 0.8999 m`, whereas vertical bind height `LHIP.y - LANKLE.y` is only `0.8923 m` because `10.2 cm` of horizontal splay (`0.2159 - 0.1135`) is foreshortened in the A-pose.
- When ankles move inward under the hips during walking, the true straight-leg hip height increases by `+6.8 mm` (`0.9659 m` vs. `0.9591 m`). Keeping `root.y <= hip.y - j[17].y` **plus** clamping `leg = 0.990 * (la + lb)` forced a hard geometric floor of **`16.2°` knee flexion** (`p10 = 16.2°` on every card in `gait-before.md`) so the supporting leg could never straighten at heel strike or mid-stance.

### Finding 3 — Zero Trailing Heel-Off / Push-Off (`Rot{}` Flat Ski-Boot Stance) Caused `36°–40°` Double-Support Lunges
- Throughout the entire stance phase (`56–60%` of the stride), both `Cast::Rig` (`bones[f+2] = Rot{}`) and `gait.hpp` (`if (lift <= 0.004f) continue;`) kept the planted boot **100% flat on `y = 0`** like a ski locked in a binding.
- In real human walking, during terminal stance and pre-swing (`32–60%` of cycle), the **heel rises `6–8 cm` off the ground (`25°–30°` plantarflexion)** pivoting around the ball of the foot (`j[17+k] + {0, 0, +0.034*hs}`). Because the trailing heel was glued to `y = 0`, the trailing ankle stayed low (`y = 0.076 m`) at `-0.32 m` aft, dragging the pelvis down by `5–8 cm` and forcing **`36.0°–39.9°` (`p90`) speed-skating knee lunges** on `31.1%` of all adult stance frames.

### Finding 4 — Flat `3.4–4.5 cm` Swing Glide Prevented Human Swing-Phase Knee Flexion (`40.7°` vs. `58°–66°`)
- `walk_style.hpp` set adult `lift = 0.034..0.045 m` (`3.4–4.5 cm`) with a symmetric `sin(pi * swing)` arc, and `Rig::begin` applied the `leg` clamp to swinging legs as well as supporting legs.
- As a result, the swinging boot skimmed nearly flat `3.8 cm` above the snow like a gliding skate (`Swing knee p95 = 40.7°`) instead of lifting the heel `~11–15 cm` beneath the advancing hip (`58°–66°` swing knee flexion) before extending straight into heel strike.

### Finding 5 — Over-Fast Stride Speed on City Rink Plaza (`1.84 m/s`) & Uncompensated `Village` Crouches (`7.1–9.1 cm`)
- `performRinkPlaza` strollers covered `35.6 m` in `19.4 s` (`1.84 m/s`), stretching steps to `~1.75 m` (`p90 = 53.8°` lunge knees).
- `Village` walkers in `Peppermint market` (`hips.y = -0.071 m`) and `flatSled` (`hips.y = -0.091 m`) exceeded Session 16's `0.06 m` fade-out threshold, leaving `50.5%` of Market adult stance samples bent past `25°`.

---

## 3. Biomechanical Adult Walking Model Implemented

Skating (`RibbonRink/skating.hpp`, `Superior/shore.hpp`, `Cast::pond`), downhill skiing (`performSkiHill`), seated sleigh/cutter/train riders, and children/elves (`headY < 1.30 m`) are preserved unchanged. All adult walkers (`headY >= 1.30 m`) in both `Cast::Rig::walkFoot` (`cast.hpp`) and `village_pose::walking` (`village.hpp`) now execute a 4-phase human gait cycle (`u = fract(clock)`, stance `su = u / duty` for `u < duty`, swing `sw = (u - duty) / (1 - duty)`):

| Gait Phase | Cycle Share | Foot / Ankle Rocker | Knee & Hip Biomechanics |
|---|---|---|---|
| **1. Heel Strike & Loading** | `su in [0.00, 0.18)` | `-19.5 deg` dorsiflexion (toes up) rolling smoothly onto flat sole around planted heel (`sole - 9.2 cm`) | Knee lands crisp & straight (`~5.6 deg`), yielding softly (`~12 deg`) during weight acceptance (`su < 0.32`) |
| **2. Mid-Stance Vault** | `su in [0.18, 0.42)` | `0 deg` flat boot locked at exact stance mark (`0.0 mm` slip) | Un-splayed `trueStandY` + `0.9988 * (la + lb)` reach straightens supporting knee to **`5.6-9.8 deg`** |
| **3. Terminal Stance & Heel-Off** | `su in [0.42, 1.00)` | Smooth plantarflexion up to **`+32.1 deg`** pivoting around planted ball of foot (`sole + 4.2 cm`), lifting heel `~8.5 cm` | Forefoot push-off elevates trailing ankle `+4.5 cm`, keeping pelvis level (`>= 0.980`) without skating lunges; support constraint hands off smoothly over `su in [0.68, 1.0]` |
| **4. Swing Phase** | `sw in [0.00, 1.00)` | Smooth transition `+32.1 deg` -> `-20.1 deg` mid-swing toe clearance -> `-19.5 deg` heel strike | Early hip flexion (`sw^0.82`) + `13.8 cm` heel arc flexes swing knee to **`72.7-76.2 deg` (p95)** before extending straight (`~5.6 deg`) for heel strike |

Additional frontal-plane & cadence refinements:
- **Separated natural walking tracks:** `0.88x` width (`±0.085–0.088 m` from centerline — inside hip joints `±0.101–0.114 m` to eliminate wide skating straddle while keeping clean daylight separation between winter trouser legs in oblique views) with `3.2 deg` natural toe-out (`ry(±0.055f)`) and sagittal knee tracking (`pole = {±0.015f, 0, 1}`).
- **Zero stationary fidget:** Rocker pitch and swing lift scale by `moveAmt = sat((stepDist / scale - 0.015) / 0.14)`, smoothly settling to `0 deg` flat-footed stance whenever a walker pauses.
- **Natural winter strolling cadence:** Adult stride periods tuned to `0.96–1.19 s` (`walk_style.hpp`), and City Rink street strollers calmed from `1.84 m/s` to `~1.03 m/s`.

---

## 4. Quantitative Verification (`wp-tool gait` & `wp-tool study`)

Measured over 90 s at 30 Hz across every deck card (`seed = 12345`, `58,109` adult walking samples; full tables in [gait-before.md](./gait-before.md), [gait-after.md](./gait-after.md), and [study-spacing.md](./study-spacing.md)):

| Metric (Adults, All Deck Cards) | Original (Pre-S16) | Before (S20 Baseline) | After (S21 Biomechanical Walk) | Human Reference |
|---|---:|---:|---:|---:|
| **Stance knee median** | `37.0 deg` | `17.9 deg` | **`12.3 deg`** | `8 - 15 deg` |
| **Stance knee p10 / p90** | `~28 / 46 deg` | `16.2 / 39.9 deg` | **`5.6 / 27.5 deg`** | `5 / 26 deg` |
| **Stance samples bent > 25 deg** | `96.0 %` | `31.1 %` | **`15.1 %`** | `10 - 18 %` (pre-swing push-off) |
| **Swing knee p95** | `54.0 deg` | `40.7 deg` | **`74.2 deg`** | `62 - 74 deg` (snow boots) |
| **Stance leg extension** | `0.948` | `0.988` | **`0.994`** | `0.992 - 0.998` |
| **Pelvis height / standing (p10-p90)** | `0.950 (0.933-0.965)` | `0.982 (0.926-0.995)` | **`0.998 (0.980-1.005)`** | `0.98 - 1.00` |
| **Trunk lean vs. bind** | `4.6 deg` | `4.1 deg` | **`1.9 deg`** | `1 - 3 deg` |
| **Planted-sole slip p99 (walking cards)** | `2.5 - 5.7 mm` | `2.5 - 5.7 mm` | **`1.3 - 5.7 mm`** | `< 6 mm` |
| **Lowest sole penetration** | `0.0 cm` | `0.0 cm` | **`0.0 cm`** | `0.0 cm` |

### Per-Card Breakdown (Before -> After)
- **Santa's walk (`5/11`):** Stance knee `16.2 / 36.5 deg` (`23.9% > 25 deg`), swing `39.6 deg` -> **`5.6 / 28.6 deg` (median `13.0 deg`), swing `74.1 deg`**.
- **The parcel courier (`19/11`):** Stance knee `16.2 / 36.0 deg` (`24.0% > 25 deg`), swing `40.2 deg` -> **`5.6 / 28.3 deg` (median `13.0 deg`), swing `74.2 deg`**.
- **Peppermint market (`7/25`):** Stance knee median `25.4 deg` (`50.5% > 25 deg`), swing `49.6 deg` -> **`5.6 / 28.2 deg` (median `12.0 deg`, `19.0% > 25 deg`), swing `74.1 deg`**.
- **Ribbon Rink plaza (`15/13`):** Stance knee `16.2 / 53.8 deg` (`43.7% > 25 deg`), swing `40.1 deg` -> **`5.6 / 23.1 deg` (median `9.8 deg`, `6.8% > 25 deg`), swing `74.0 deg`**.
- **Lantern Village (`21/31`):** Stance knee median `20.9 deg` (`25.8% > 25 deg`), swing `41.1 deg` -> **`5.6 / 28.4 deg` (median `13.6 deg`), swing `74.5 deg`**.
- **A wreath for the door (`8/28`):** Stance knee median `23.9 deg` (`28.6% > 25 deg`), swing `38.7 deg` -> **`5.6 / 25.2 deg` (median `7.9 deg`), swing `72.7 deg`**.
- **Sledding hill (`11/26`):** Stance knee p90 `42.7 deg`, trunk lean `10.6 deg`, swing `47.5 deg` -> **`5.6 / 29.1 deg` (median `13.4 deg`), trunk lean `3.6 deg`, swing `76.2 deg`**.

## 5. Visual Contact Sheets
- [sheet_walk_sideprofile.jpg](./sheet_walk_sideprofile.jpg) — `3.6x` optical lens close-up across an 8-frame stride (`4.00..4.91 s`, `21/31` seed 2) showing heel strike, straight-knee mid-stance, forefoot push-off, and swing knee flexion.
- [claudia_walk_sheet.jpg](./claudia_walk_sheet.jpg) — Close-up 8-frame foreground stride sequence (`z = -3.5 m`).
- [sheet_walk_parcel.jpg](./sheet_walk_parcel.jpg) — Banff Avenue cross-street & courier/Claudia walk (`19/11`).
- [sheet_walk_market.jpg](./sheet_walk_market.jpg) — Peppermint Market Village customers & shoppers (`7/25`).
- [sheet_walk_village.jpg](./sheet_walk_village.jpg) — Lantern Village evening stroll (`21/31`).
- [sheet_whale_blow.jpg](./sheet_whale_blow.jpg) & [sheet_whale_dive.jpg](./sheet_whale_dive.jpg) — Arctic Shore Bowhead twin V-spout fountain, condensing vapor plume, straight/bent-back fluke-up dive, and entry tail waggle (`1/23`).
