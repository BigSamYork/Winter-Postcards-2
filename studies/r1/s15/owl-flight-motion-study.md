# Snowy Owl (*Bubo scandiacus*) Flight & Anatomy Study (Session 15 — Item 8.1)

**Date:** Session 15  
**Scope:** `src/art/characters.cpp` (`Beast::Owl`), `src/motion/choreo.cpp` (`polishOwlFlight`, `WipeKind::Owl`), Plate 14 (`Story::Owl`), sky-crossing visits  
**Reported Symptom:** *"The owl does not fly correctly. He flaps too much for how much he moves forward. Do a motion study on the flight of owls . Also give him eyes and a beak."*

---

## 1. Real Snowy Owl Flight Biomechanics

The Snowy Owl (*Bubo scandiacus*) is one of the largest, heaviest-winged North American owls, adapted for effortless, energy-conserving cruising across open Arctic tundra and frozen lakeshores:

| Parameter | Real Snowy Owl (*Bubo scandiacus*) | Previous Code (`wildlife.hpp:622`, `choreo.cpp:2228`) | Diagnosis |
|---|---|---|---|
| **Wingspan** | `1.35 – 1.55 m` (broad, rounded, low wing loading `~3.2 kg/m²`) | `~1.05 m` scaled `0.79–0.98x` | Proportions reasonable, feathers need subtle primary tips |
| **Cruising Wingbeat Frequency** | **`1.15 – 1.40 Hz`** (slow, deep, measured, silent rowing strokes — much slower than gulls or pigeons) | **`2.18 Hz`** (`sin(2π * 2.18 * t)`) | **~75% too fast!** Reads like a panicked pigeon rather than a silent raptor |
| **Flap-to-Glide Duty Cycle** | **Flap-glide intermittent flight:** `2 – 4` deep power wingbeats (`2.2 – 3.0 s`) followed by **`3.5 – 6.0 s` effortless outstretched glides** (`~65–72%` glide time!) | `50–55%` continuous flapping (`100%` flapping in `WipeKind::Owl`!) | Far too much flapping; almost no majestic gliding |
| **Forward Airspeed & Advance Ratio** | `7 – 12 m/s` real cruise (`~4.5 – 7.0 m` traveled per wingbeat; visually `~3.0 – 4.5` body-lengths per beat) | Orbit `v ≈ 1.0–1.5 m/s`; Plate 14 `ray * 0.42` cuts visual speed to **`~0.6 m/s`** (`0.28 m/beat`!) | **12× too few meters per flap!** Owl practically hovers in place while flapping furiously |
| **Downstroke vs. Upstroke Asymmetry** | **Asymmetric rowing stroke:** broad, fully extended wing sweeps deeply down-and-slightly-forward (`-38°` below horizontal) on power downstroke; during recovery upstroke (`+32°`), the **carpal/wrist joint flexes/tucks** (`-28°` relative droop) and sweeps slightly aft to shed air with zero negative lift | Pure symmetric sine wave (`sin(ωt)` on humerus, `sin(ωt - 0.27)` on primaries) | Mechanical flapping toy look instead of aerodynamic rowing |
| **Torso Heave & Pitch** | Subtle upward heave (`+3–5 cm`) & slight nose-down pitch during power downstroke; smooth steady gentle descent during long glide with slight shallow dihedral (`+6°..+9°`) and fanned tail | Static vertical sine decoupled from wingbeat phase | Wingbeats feel disconnected from lift |
| **Head Stabilization** | **Vestibular gyro-stabilization:** the owl's head stays remarkably **level and steady** in pitch & roll while the torso banks and heaves, turning smoothly to scan the shoreline/snow below | Head inherits full torso `bank` roll (`bank * ry(...)`) | Head tilts awkwardly with every bank |

---

## 2. Facial Anatomy Audit (Why Eyes & Beak Were Invisible)

Inspecting `src/art/characters.cpp:1844-1869`:
```cpp
m.ellipsoid(j[2] + V3{0, .01f, -.02f}, V3{.085f, .08f, .08f} * (K.story ? 1.15f : 1.f), 2, w, .04f * bl);
...
V3 c = hc + V3{sd * .032f, .01f, .07f}; float r = .015f;
eyes.cone(M4::trs(hc + V3{0, -.01f, .075f}, Q::rx(1.9f)), .01f, .02f, ...);
```
- In **Storybook** style (`K.story == true`), the head ellipsoid's forward Z radius is **`0.08 * 1.15 = 0.092 m`** (plus SDF surface-net blend margin reaching `~0.095 m`).
- Both eyes (`z = 0.070`, `r_z = 0.009 -> max z = 0.079`) and the beak (`z = 0.075`) were placed **completely INSIDE the white head ellipsoid** — making the owl literally faceless!
- **Anatomical Fix (`src/art/characters.cpp`, `Beast::Owl`):**
  1. Compute exact scaled head radii `hr = V3{.088f, .082f, .084f} * headK` (`headK = K.story ? 1.14f : 1.04f`).
  2. Sculpt a subtle owl **facial disc** (paired shallow feathered brow/cheek contours + faint dark-charcoal orbital rim framing the eyes).
  3. Place **large, vivid golden-amber owl eyes** (`r = .021f * headK`) **proud of the front face surface** (`z = hr.z * 0.96f`), with dark feathered eyelids/eye-rings, bold glossy black pupils (`z + r * 0.55f`), and crisp white catchlight highlights so the eyes read unmistakably even at mid-sky distance!
  4. Sculpt a **prominent curved dark hooked raptor beak** emerging cleanly from `z = hr.z * 0.90f` out to `z = hr.z * 1.38f`, curving gracefully downward between and just below the eyes (`y = -0.014f * headK`), with a subtle dark cere bridge!

---

## 3. Redesigned Owl Flight Kinematics (`src/motion/choreo.cpp`)

Keeping `src/motion/upstream/WinterJourney/Wildlife/wildlife.hpp` untouched, we add **`polishOwlFlight()`** in `src/motion/choreo.cpp` (and upgrade **`WipeKind::Owl`**):

### 3.1 Forward Travel Speed & Sweeping Trajectory
- **Plate 14 (`Story::Owl`, Split Rock Lighthouse):** Instead of shrinking the upstream orbit by `ray * 0.42f` (which destroyed forward speed!), evaluate the owl's sweeping orbital/cruising path at **true energetic forward ground speed (`~4.2–5.2 m/s`)** along a generous wide elliptical arc passing prominently in front of the moonlit aurora sky and lighthouse beacon (`depth 11–18 m`, spanning full frame width left-to-right and banking gracefully back across the far lake!). Every single wingbeat visibly propels the owl **`~3.4–4.2 m`** across the sky!
- **Sky-crossing owls (guest visits across Plates 2, 4, 21, 22, 26, 29):** Preserve clean edge-to-edge crossing path while upgrading wingbeat kinematics to the exact slow rowing + long glide cycle.
- **Owl Wipe Transition (`WipeKind::Owl`, `3.2 s` traversal across `5.7 m`):** Two deep, deliberate rowing wingbeats (`t ∈ [0.0, 0.48]`, `1.25 Hz`) generating crisp lift, transitioning seamlessly into a **long, majestic outstretched glide (`t ∈ [0.48, 1.0]`)** sweeping across the frame!

### 3.2 Asymmetric Rowing Wingbeat & Glide Envelope
Define a `7.2 s` intermittent Snowy Owl cruise cycle `u = fmod(t + phase, 7.2)`:
- **Power Flap Burst (`u ∈ [0.0, 2.55 s]`, ~3.2 beats at `f = 1.25 Hz`, `35%` duty):**
  - Smooth burst envelope `env = ease(u / 0.35) * ease((2.55 - u) / 0.45)`.
  - Phase `φ = 2π * 1.25 * u`.
  - **Asymmetric stroke shaping:** power downstroke occupies ~52% of cycle with broad full-span extension (`humAngle = +0.10 + env * (0.58 * sin(φ) - 0.10 * sin(2φ))`), sweeping slightly forward (`ry(-side * 0.14 * env * cos(φ))`).
  - **Carpal/wrist recovery tuck:** on the upstroke (`cos(φ) > 0`), outer wing feathers flex/droop downward (`-0.52 * max(0, cos(φ)) * env`) and trail slightly aft (`ry(+side * 0.16 * env)`), then snap open cleanly at top-dead-center into the next broad downstroke!
  - **Torso heave:** `y += +0.055 * env * (-sin(φ))` (body rises subtly on each power downstroke!).
- **Silent Outstretched Glide (`u ∈ [2.55, 7.20 s]`, `4.65 s`, `65%` duty):**
  - Wings hold wide, still, graceful **shallow dihedral (`+0.11 rad` inner humerus, `-0.06 rad` outer primaries for classic gull-wing raptor glide silhouette)** with tiny organic air-current micro-trim (`±0.025 rad` slow `0.45 Hz` breeze sway).
  - Gentle smooth altitude trade: rises `+0.35 m` during the 3-beat burst, glides slowly down `-0.35 m` over the `4.65 s` silent glide!
- **Gyro-Stabilized Head:** Counter-rotate head bone `2` against `75%` of torso bank/pitch (`headR = ry(scanYaw) * rx(0.04) * rz(bank * 0.25)`) so the owl's golden eyes stay level and locked purposefully ahead along the flight path!

---

## 4. Verification Criteria
1. Close-up Owl portrait render (Storybook + Miniature): vivid golden-amber eyes with pupils/catchlights and prominent hooked dark beak clearly visible in front, 3/4, and side views.
2. 10-frame `0.45 s` flight strip on Plate 14 (`Story::Owl`) and `WipeKind::Owl`: unmistakable slow rowing bursts (~1.25 Hz) alternating with long silent outstretched glides, covering `≥ 3 m` of visible forward travel per wingbeat.
