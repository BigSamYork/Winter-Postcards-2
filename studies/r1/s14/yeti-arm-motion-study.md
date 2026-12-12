# Yeti Arm-Motion & Tree-Clearance Kinematics Study (Item 4.6)

**Date:** Session 14  
**Scope:** `src/motion/choreo.cpp`, `src/motion/upstream/WinterJourney/Wildlife/wildlife.hpp` (`topper()`), `src/motion/upstream/WinterJourney/Wildlife/forest_stars.inl` (`placeStars()`)  
**Plates:** Plate 22 (`Story::Elves`), Plate 4 (`Story::Yeti` / `Guest::Yeti`), Plate 29 (`Story::Yeti` / `Guest::Yeti`)

---

## 1. Root Cause Analysis of Unnatural Arm Motion & Tree Clipping

Inspecting upstream `wildlife.hpp:510-520` (Plate 22 topper) and `forest_stars.inl:20-42` (Plates 4 & 29 forest stars) identifies three biomechanical and geometric causes for the Yeti's arm clipping through the tree:

1. **Direct diagonal chord through the foliage cone (`wildlife.hpp:514`):**
   - On Plate 22, the reaching hand linearly interpolates `reached = mix(hold, local, raise)` directly from the Yeti's low side carry (`carry = shoulder + {0.135, -0.334, 0.370}`) to `crownSocket` (`y = 2.64 m` at the apex of the fir).
   - The Glacier fir occupies a conical volume $R_{\text{tree}}(y) = \max(0.10,\; 0.84\,(1 - (y - 0.18)/2.46)^{0.82})$ (`glacier.cpp:13`), reaching **`0.84 m`** radius at the lower boughs and **`~0.42 m`** at mid-height.
   - Because the Yeti stands immediately beside the fir skirt, a straight chord from waist/chest carry to the crown cuts **`25–38 cm` deep inside the pine boughs**.
2. **Inward-pointing fixed elbow pole vector:**
   - `chain(p, j, 9, shoulder, end, {.63f, -.19f, .87f}, palm)` uses a constant pole vector pointing forward-and-downward toward the tree trunk. During the mid-lift (`raise ∈ [0.25, 0.80]`), the 2-bone IK elbow bends **forward and inward straight into the fir branches**!
3. **Mechanical linear timing & abrupt withdrawal:**
   - Upstream has no upper-torso scapulohumeral elevation/lean coupling, no wide outward arc to clear the lower boughs before rising, and on Plate 22 releases straight diagonally downward (`mix(reached, rest, release)`) right back through the tree!

---

## 2. Conical Tree Clearance Envelope & Standing Geometry

For any tree with apex at world position $\mathbf{T}_{\text{apex}} = (T_x, H, T_z)$, base radius $R_0$, and height $H$:
- At any world height $y \in [0, H]$, the outer foliage envelope radius is:
  $$R_{\text{cone}}(y) = R_0 \cdot \left(\max\!\left(0,\; 1 - \frac{y - 0.12}{H - 0.12}\right)\right)^{0.82}$$
- Adding the Yeti's forearm/upper-arm radius ($r_{\text{arm}} \approx 0.14\text{ m} \cdot s$) plus needle-tip clearance margin ($0.14\text{ m}$), any wrist or elbow point at height $y < H - 0.12$ must satisfy:
  $$\|\mathbf{p}_{xz} - \mathbf{T}_{xz}\| \ge R_{\text{cone}}(y) + r_{\text{clear}}$$
  unless the wrist is inside the narrow crowning corridor right above the apex ($y \ge H - 0.22$).

---

## 3. Natural Tall-Biped Overhead Placement Kinematics

Studying natural tall-primate / human overhead tree-topper placement yields a clean four-phase arc:

| Phase | Normalized Timeline | Wrist Trajectory | Elbow Pole Orientation | Torso & Gaze Coupling |
|---|---|---|---|---|
| **1. Outward Sweep & Lift** | Lift $u \in [0.0, 0.72]$ | Sweeps **laterally outward** away from the tree trunk (`+0.32–0.44 m` radial clearance outside $R_{\text{cone}}(y)$), rising smoothly in a generous circular arc (`sin(π·u)` lateral bell) until reaching crown elevation | Elbow tracks **outward and downward-back** (`awayFromTree * 0.75 + side * 0.55 - up * 0.25`), guaranteeing both upper arm and elbow stay completely outside the boughs | Subtle chest lean away-then-toward the tree (`±5°`), right/left shoulder elevation (+4–6 cm scapulohumeral lift) |
| **2. Crown Alignment** | Lift $u \in [0.72, 1.0]$ | Curves gently **over the top** of the upper needles (above $H + 0.08\text{ m}$) to hover directly above the leader socket | Elbow rises naturally to shoulder level pointing outward/sideways (classic overhead placement posture) | Gentle upper-spine lean toward crown; eyes locked intently on the star & leader tip |
| **3. Delicate Seating** | Seat $s \in [0.0, 1.0]$ | Pure vertical downward stroke (`~8–10 cm`) easing into soft contact with the leader tip (`smoothstep` deceleration) | Steady outward elbow with slight wrist flexion as the fingers seat the star | Brief proud hold (`0.22 s`) watching the star catch light |
| **4. Outward Withdrawal & Relaxed Drop** | Release $w \in [0.0, 1.0]$ | First retracts **horizontally outward** clear of the upper needles ($w \in [0, 0.40]$), then arcs cleanly downward **outside** the foliage cone ($w \in [0.40, 1.0]$) back to relaxed side posture | Elbow drops outward cleanly along the Yeti's flank — never swinging back inward through the boughs | Torso returns upright, gaze lingers briefly on the newly lit star before looking forward |

---

## 4. Implementation Design (`src/motion/choreo.cpp`)

Keeping `src/motion/upstream/` untouched, we implement `polishYetiStarPlacement()` in `src/motion/choreo.cpp`:
1. Identifies active Yeti (`Wildlife` model `4`) + `CrownStar` (`Wildlife` model `8`) pairs on Plate 22 (`Story::Elves`) and Plates 4/29 (`Story::Yeti` / `Guest::Yeti`).
2. Computes the exact tree axis $\mathbf{T}_{xz}$, crown height $H$, and outward radial vector $\hat{\mathbf{n}}_{\text{out}} = \text{unit}((\mathbf{P}_{\text{yeti}} - \mathbf{T})_{xz})$ plus lateral side tangent $\hat{\mathbf{t}}_{\text{side}}$.
3. Re-solves the reaching arm (`bones[9..11]` on Plate 22; `bones[9..11]` for star 0 and `bones[12..14]` for star 1 on Plates 4/29) with:
   - Radial cone-clearance enforcement on **both** the wrist target and the intermediate elbow position (explicitly checking `elbowXZ` against $R_{\text{cone}}(y_{\text{elbow}}) + r_{\text{clear}}$ and rotating the elbow pole outward if needed!).
   - Smooth 4-phase sweep -> crown-align -> vertical seat -> horizontal withdraw -> outside drop curve.
   - Re-attached `CrownStar` world position locked cleanly to the Yeti's solved palm grip while carried (`t < seatedTime`), ensuring zero hand-to-star detachment!

---

## 5. Session 15 Addendum — Over-the-Top Crane Arch & Multi-Point Segment Clearance (Item 1.3)

Visual review of Plate 22 (`Story::Elves`) showed that point-only clearance on wrist and elbow still permitted the **forearm segment (`elbow -> wrist`)** to graze the upper pine boughs when `raise -> 1.0` straightened the arm along the diagonal chord from the shoulder (`y ≈ 1.75 m`) to `crownSocket` (`y = 2.64 m`).

In Session 15, `polishYetiStarPlacement()` was upgraded with three geometric guarantees across Plates 22, 4, and 29:
1. **Standing radial clearance (`minStandR = 1.24 m`)** smoothly gated across the approach and placement window so the Yeti never crowds the wide lower fir skirt (`R0 = 0.96 m`).
2. **Natural overhead spine/torso stretch (`+0.20 m` vertical reach)** paired with a **high upward-and-outward crane elbow pole** (`upBias -> 0.92`) so the elbow arches cleanly **above** the upper boughs.
3. **Multi-point segment verification** (`u ∈ {0.25, 0.50, 0.75, 1.0}` along both `shoulder -> elbow` and `elbow -> wrist`) + an explicit over-the-top waypoint (`y = H + 0.10..0.22 m` outside the cone) before moving radially inward onto the leader tip, and straight UP-and-OUT withdrawal on release.

