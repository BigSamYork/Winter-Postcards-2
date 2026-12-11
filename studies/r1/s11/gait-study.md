# Human Walking Biomechanics & Distinct Gait Study — Session 11

This motion study informs the Session 11 human walking enhancements (`src/motion/gait.hpp`, wired via `src/motion/choreo.cpp` without modifying `src/motion/upstream`).

## 1. Biomechanical Determinants of Realistic Walking

Prior walking rigs (`upstream/Cast/walk_style.hpp` & `cast.hpp`) used a flat sole throughout the stride (`rx = 0`), a symmetric sine lift arc, uniform knee bend, and minimal pelvic-thoracic counter-rotation. Real winter walking exhibits five distinct biomechanical cues:

1. **Three-Rocker Foot & Ankle Cycle:**
   - *Initial contact (heel strike):* foot pitches dorsiflexed (`+14°..+18°`), heel contacting snow first before rolling flat onto the forefoot.
   - *Mid-stance (planted support):* sole lies completely flat (`0°`) and stationary in world space (`≤ 2 mm` slip).
   - *Terminal stance / pre-swing (toe-off):* heel lifts while toes push off (`-20°..-26°` plantarflexion), propelling the body forward into swing.
2. **Stance-Phase Knee Wave & Swing Clearance:**
   - Brief shock-absorbing knee flexion right after heel strike, extension through mid-stance, and brisk flexion (`~55–62°`) during early swing to clear snow cleanly.
3. **Pelvic Kinematics (Inverted Pendulum & Counter-Rotation):**
   - Center-of-mass rises gently at mid-stance and dips at double support (adult head bounce kept `< 14 mm`).
   - Subtle pelvic obliquity (slight drop toward the swing hip) and **pelvic-thoracic counter-rotation** (pelvis yaws forward with the advancing leg while the ribcage/shoulders rotate in opposite phase to cancel angular momentum).
4. **Natural Arm Pendulum with Elbow Lag:**
   - Arms swing in opposition to legs with soft elbow flexion (`15–25°` forward swing, straightening gently on backswing) rather than stiff straight poles.
5. **Winter-Footwear & Snow Adaptation:**
   - Slightly higher mid-swing boot clearance and firmer double-support stability on packed snow.

## 2. Adult vs. Child Gaits & Individual Archetypes

| Archetype | Cadence & Stride | Vertical Bounce & Posture | Arm & Head Motion | Assigned To |
|---|---|---|---|---|
| **Child (Energetic)** | Higher cadence (`0.58–0.72 s`), shorter relative stride, wider stance base | Livelier springy vertical bob, higher playful knee lift in snow, slight forward eagerness | Asymmetric energetic bent-elbow swing, curious looking-around head scans, occasional joyful mini-skip accent | `Cast` 0, 1, 5, 8; `Village` 29 |
| **Adult — Brisk Strider** | Crisp rhythmic cadence (`0.82–0.92 s`), full heel-toe ankle rocker | Slight forward trunk lean (`+4°`), clean hip-shoulder counter-rotation (`±6°`), head bounce `< 11 mm` | Vigorous opposing arm swing | Claudia (`Cast` 7), brisk shoppers |
| **Adult — Leisurely Stroller** | Unhurried cadence (`0.95–1.08 s`), softer push-off | Upright relaxed torso, gentle lateral sway, head bounce `< 9 mm` | Relaxed soft arm swing, frequent head turns admiring holiday windows & lights | Window shoppers, `Village` 28, 34 |
| **Adult — Loaded / Snow-Trudger** | Careful steady cadence (`0.90–1.02 s`), longer double-support (`> 0.60`), higher boot lift | Firm upright/slightly braced trunk, muted bounce | Arms carrying parcels/bags/lanterns or tucked closer to coat | `Cast` 6, `Village` 27, 35, bag-carrying shoppers |
| **Santa — Jolly Heavy Gait** | Deliberate weighty cadence, slightly wider stance | Proud chest, hearty rhythmic shoulder roll & gentle belly sway | Cheerful expressive waves & head nods | `Cast` 2 (Santa) |
| **Elf — Nimble Springy Gait** | Quick light cadence (`0.60–0.70 s`), brisk toe-off | Springy elastic steps, lively shoulder bob | Energetic purposeful arm movement | `Workshop` elves |

## 3. Implementation & Study Guarantees
- Applied as a biomechanical refinement pass in `src/motion/gait.hpp` + `src/motion/choreo.cpp`.
- Stance feet remain bit-exact locked on `y = 0` during flat support so ground contact remains `0.0 cm` and planted-foot slip stays minimized.
- Verified via `out\wp-tool.exe study studies\r1\motion-study.md` and multi-frame Adult vs. Child gait contact strips.
