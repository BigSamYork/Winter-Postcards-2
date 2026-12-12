# Banff Avenue Pedestrian Motion Study (Session 15 — Item 2.2)

**Date:** Session 15  
**Scope:** `src/motion/choreo.cpp` (`addTownShoppers`), Plates 11 (`Story::Santa`, `Story::Gifts`, `Story::Lantern`) & 25 (`Story::Market`)  
**Reported Symptom:** *"Sometimes the motion of the people walking on the street in Banff are jerky, and abruptly move in position along the street. Please do a motion study here, and correct their motion."*

---

## 1. Quantitative Discontinuity Audit of Previous Implementation

Inspecting `addTownShoppers()` (`src/motion/choreo.cpp:730-915`) reveals **five distinct kinematic discontinuities** that directly produce visible jerks, snaps, and abrupt position jumps along Banff Avenue:

| # | Fault | Exact Code Location | Magnitude & Visual Effect |
|---|---|---|---|
| **F1** | **Full-span end-of-period teleport** | `choreo.cpp:785, 833-860` (`entersShop == true`) | At `u = period - ε`, the shopper is at `z = zEnd` in full view on the sidewalk (`opacity = 1.0`). When `fmod(t + phaseOff, period)` wraps to `u = 0`, `z` instantaneously jumps **`5.6–6.5 m`** back to `zStart`! Every entering shopper teleports mid-sidewalk once every `34–44 s`. |
| **F2** | **Lateral `±16–18 cm` X step at doorway transitions** | `choreo.cpp:839, 847, 858` | On the approach leg (`u < tDoorArr`), `x = sidewalkX(z) + 0.16 * sin(2πf + hash)`. Because `hash != 0`, at `f = 1` (`u = tDoorArr`), `x` does **not** equal `sidewalkX(zDoor)`. Entering the `u >= tDoorArr` segment snaps the shopper instantaneously sideways by up to `±16 cm`. The exact same snap happens at `u = tExitEnd` (`sin(1.3) = +0.964 -> +17.3 cm` instant jump!). |
| **F3** | **Instant `90°` & `180°` yaw snaps** | `choreo.cpp:840, 848, 853, 859, 813` | `yaw` jumps instantaneously by `±90°` at `tDoorArr` (sidewalk -> doorway), `tEnterEnd -> tExitStart`, and `tExitEnd` (doorway -> sidewalk), and jumps by `180°` at `u = period/2` for all 4 sidewalk strollers (`!entersShop`). |
| **F4** | **Foot-IK (`walkSole`) explosion across discontinuities** | `choreo.cpp:878-880` (`town::walkSole(routeAt, t, ...)`) | `town::walkSole` queries `routeAt(strike.mark)` and `routeAt(strike.mark + gait.period)` spanning **`~1.1 s` around `t`**. Whenever a footstep straddles **F1**, **F2**, or **F3**, the stance foot anchors on one side of the discontinuity while the swing target leaps up to `6.5 m` across the street, producing violent leg splits, sliding boots, and pelvis jerks for an entire second! |
| **F5** | **Piecewise velocity kink & non-smooth pause** | `choreo.cpp:810, 835` | `moveU` / `moveT` switches instantaneously from non-zero walking speed to `0` at window-shopping pause boundaries (`lu = 0.36`, `lu = 0.52`), causing a sudden hard stop and start rather than human deceleration/acceleration. |

---

## 2. Requirements for Strictly Smooth, Lifelike Sidewalk Locomotion

For `town::walkSole(routeAt, t, ...)` and `applyBiomechanicalGait()` to produce silky-smooth, zero-slip, natural human walking on Banff Avenue at every timestamp `t ∈ [0, ∞)`, every shopper's `routeAt(t)` must satisfy four strict mathematical invariants:

1. **$C^1$ Position Continuity Across Period Wrap:**
   $$\lim_{u \to P^-} \mathbf{p}(u) = \lim_{u \to 0^+} \mathbf{p}(u), \qquad \lim_{u \to P^-} \dot{\mathbf{p}}(u) = \lim_{u \to 0^+} \dot{\mathbf{p}}(u) = \mathbf{0}$$
   Every shopper traverses a **closed loop** whose wrap point is either deep inside the hidden doorway vestibule (`opacity == 0` with `≥ 2.0 s` stationary buffer on both sides of `u = 0`, longer than `gait.period`!) or at a smooth stationary turnaround point.
2. **Zero Endpoint Lateral-Sway Offset:**
   Any organic sidewalk weave must use a double-zero envelope $\sin^2(\pi f) \cdot \sin(2\pi f + \phi)$ (zero value **and** zero derivative at $f = 0$ and $f = 1$), guaranteeing exact meeting at every doorway & turnaround node (`|Δx| = 0.000 m`).
3. **Continuous Smooth Heading (No Instant Yaw Snaps):**
   - Doorway entry and exit include explicit **smooth turning phases** (`~0.85 s` eased yaw pivot while decelerating/accelerating along a curved fillet arc between `sidewalkX(zDoor)` and `vestX(zDoor)`).
   - Sidewalk turnarounds use a **gentle U-turn pause & smooth `1.6 s` continuous 180° arc** (`radius = 0.34 m`) rather than an instantaneous flip, keeping $|\dot{\psi}| \le 2.2\text{ rad/s}$ at all times.
   - Window-shopping pauses use $C^1$ `ease` deceleration into a `1.8 s` relaxed stop, smoothly turning torso/head toward the glowing boutique window (`±45°–75°`) and smoothly turning back along the avenue before resuming stride.
4. **Physiologically Realistic Walking Speed & Stride:**
   - Winter sidewalk stroll speed: **`0.85–1.18 m/s`** (relaxed holiday shopping pace on packed snow — never sprinting, never stalling mid-step).
   - `spd` computed cleanly from smooth velocity magnitude `sat(len(p(t+0.08) - p(t-0.08)) / (0.16 * 1.10))` so arms, sway, and cadence ramp smoothly to zero at stops.

---

## 3. Redesigned Closed-Loop Banff Avenue Trajectories

### 3.1 Shop-Entering Shoppers (`entersShop == true`, 6 on Plate 11, 2 on Plate 25)
Each shopper runs a **strictly closed-loop `42–50 s` cycle** anchored at `u = 0` inside the hidden vestibule (`vestX(zDoor)`, `opacity = 0`):

| Phase | Normalized / Time Window | Motion & Heading | Opacity / Carry |
|---|---|---|---|
| **0. Hidden Inside Shop (Start)** | `[0.0, 2.2 s)` | Stationary at `vestX(zDoor)`, facing out toward avenue (`outYaw`) | `opacity = 0` (`> 1.5 s` stationary wrap margin for `walkSole`!) |
| **1. Emerge Through Swinging Door** | `[2.2, 5.4 s)` | Door swings open ahead of shopper (`1.6..5.8 s`); shopper walks out from `vestX(zDoor)` to `sidewalkX(zDoor)` along smooth `ease` curve; last `0.9 s` smoothly blends yaw from `outYaw` into `dirZ` avenue heading! | Fades `0 -> 1` cleanly inside vestibule (`2.2..3.0 s`), carrying festive bags/parcels (`carrying = true`) |
| **2. Outbound Avenue Stroll + Window Pause** | `[5.4, 18.8 s)` | Walks smoothly from `zDoor` to `zFar` (`±4.8..6.2 m`) with a `C^1` deceleration into a relaxed `2.0 s` window-shopping stop mid-leg (smoothly turning head/body toward boutique window, then back), zero-endpoint weave `0.12 * sin²(πf) * sin(2πf)`. | `opacity = 1`, `carrying = true` |
| **3. Smooth Rounded U-Turn** | `[18.8, 21.4 s)` | Decelerates into a graceful `2.6 s` semicircular sidewalk turnaround (`0.28 m` lateral arc toward curb and back) with continuous tangent yaw rotating smoothly by `180°` (`|dψ/dt| ≤ 1.4 rad/s`). | `opacity = 1`, `carrying = true` |
| **4. Return Stroll to Boutique Doorway** | `[21.4, 33.4 s)` | Walks smoothly from `zFar` back to `zDoor`, slowing gently during the last `1.2 s` while smoothly pivoting yaw from `-dirZ` into `inYaw` (facing directly into the open storefront doorway!). | `opacity = 1`, `carrying = true` |
| **5. Enter Open Doorway into Vestibule** | `[33.4, 36.8 s)` | Door swings open (`32.6..37.2 s`); shopper walks smoothly straight from `sidewalkX(zDoor)` into `vestX(zDoor)` facing `inYaw`, fading `1 -> 0` cleanly ONLY once inside the recessed vestibule (`x > 8.70 m`). | Fades `1 -> 0` inside vestibule (`35.8..36.6 s`) |
| **6. Hidden Inside Shop (End)** | `[36.8, period]` | Stationary at `vestX(zDoor)`, smoothly rotating `inYaw -> outYaw` while invisible (`opacity = 0`), meeting `u = 0` with **exact zero position & velocity discontinuity!** | `opacity = 0` |

### 3.2 Continuous Sidewalk Strollers (`entersShop == false`, 4 on Plate 11, 2 on Plate 25)
Each stroller runs a **strictly closed-loop `36–46 s` oval promenade** along their assigned Banff sidewalk lane (`x_inner = laneX - 0.16`, `x_outer = laneX + 0.18`):
- **Outbound leg (`zMin -> zMax` on `x_outer`)** with a smooth $C^1$ window-shopping pause & gentle gaze turn toward the warm storefront windows.
- **Smooth `2.6 s` semicircular U-turn arc** at `zMax` (`x_outer -> x_inner`, continuous tangent yaw `0 -> π`, zero snap!).
- **Return leg (`zMax -> zMin` on `x_inner`)** at steady strolling speed (`~0.95 m/s`).
- **Smooth `2.6 s` semicircular U-turn arc** at `zMin` (`x_inner -> x_outer`, continuous tangent yaw `π -> 2π ≡ 0`, zero snap across period wrap!).

---

## 4. Verification Criteria
- Numerical probe over `t ∈ [0, 120 s]` at `Δt = 0.05 s` for all 10 shoppers:
  - Maximum frame-to-frame linear speed `|Δp| / Δt ≤ 1.65 m/s` (zero teleports; previously `> 120 m/s`!).
  - Maximum frame-to-frame angular velocity `|Δyaw| / Δt ≤ 2.4 rad/s` (zero snaps; previously `> 60 rad/s`!).
- Visual verification via dense `0.5 s` motion strips of Plate 11 (`Story::Santa`, `Story::Gifts`) and Plate 25 (`Story::Market`) in both Storybook and Miniature styles.
