# Winter Postcards - Motion Studies & Validation

## Overview

This document defines the motion validation checklist and tools for ensuring character movement fidelity against the original Winter Postcards animation.

---

## Motion Study Methodology

### Capture Pipeline
1. **Render at 60 FPS** (double original 30 FPS) for smooth motion capture
2. **Export frame sequence** as PNG (1280×600 per frame)
3. **Composite multi-exposure strips** (12 frames per row, 8 rows = 96 frames ≈ 1.6 sec)
4. **Annotate key contact points**:
   - Blade/ice contact (green circles)
   - Sole plant (blue circles)
   - Center of mass (red dot)
   - Joint angles (angle measurements)

### Validation Criteria

| Category | Metric | Tolerance |
|----------|--------|-----------|
| **Blade Contact** | Ice gap | ≤ 1.3 mm |
| **Sole Plant** | Ground penetration | 0 mm (surface) |
| **Spacing** | Between actors | ≥ 0.3 m |
| **Timing** | Lap duration (skating) | ± 0.5 sec from 27 sec |
| **Timing** | Step cadence (walking) | ± 50 ms per stride |
| **Collision** | Character/boundary | No overlap |
| **Fade Timing** | Crossfade duration | 3.2 sec ± 0.1 sec |
| **Performance** | Frame rate | 60 FPS sustained |

---

## Postcard Motion Studies

### Rink Skating (Arctic Ribbon, Frozen Pond, Superior)

**Postcard 1: Bears on Arctic Shore**
- **Cast**: Mother Bear, Cub 1, Cub 2
- **Motion**: Skating entry (from beach), lap skating, exit wave
- **Study Marks**:
  - Mother blade contact throughout lap (should show 27-sec pattern)
  - Cub 1 & 2 spacing: 0.5 m minimum during formation
  - Fade timing: 3.2 sec from hold start to black

**Postcard 2: Skaters on Frozen Pond**
- **Cast**: Claudia, Jake, 2 background skaters
- **Motion**: Pairs skating (hold hands on straightaway), individual turns, re-pair
- **Study Marks**:
  - Synchronized blade contact (Claudia/Jake off by ±50 ms max during pairs)
  - Turn radius at pond edges (≥2 m radius for safety)
  - Spacing from background skaters (≥1 m at all times)

**Postcard 3: Snowball Court**
- **Cast**: 5 children (mixed ages), throws/catches
- **Motion**: Staggered throw arcs, catch poses, dodge sequences
- **Study Marks**:
  - Throw release timing (ball leaves hand at frame N, land at frame N+40 ≈ 1.33 sec)
  - Catch hand position (within 0.3 m of ball center)
  - Dodge sidestep (< 0.5 m movement, quick)
  - Stamping (ground contact at exact same points frame-by-frame)

### Building & Carrying (Snowman Town, Builder's Workshop, Sled Hill)

**Postcard 15: Snowman Builders**
- **Cast**: Builder Adult 1, Builder Adult 2, Child Helper
- **Motion**: Roll snow, stack, decorate
- **Study Marks**:
  - Bent stance angle (hips ≥ 30° below shoulder plane)
  - Arm extension during roll (elbow joint ≥ 120°)
  - Sole plant during heavy lifting (both feet flat)
  - Load center shift (COG moves behind feet during roll)

**Postcard 20: Sled Race**
- **Cast**: Sled puller (Adult), 2 riders
- **Motion**: Acceleration, constant speed, deceleration, turn
- **Study Marks**:
  - Puller stride sync with sled momentum
  - Rider leg position (must stay within sled bounds)
  - Turn banking (riders lean inward, ≤ 15° from vertical)
  - Stopping distance (5 m deceleration over 2 sec)

### Elves (Workshop, Delivery, Chimney)

**Postcard 32: Elf Workshop**
- **Cast**: 4 elves (small, red/green outfits)
- **Motion**: Walk between workbenches, pick/place toys, carry
- **Study Marks**:
  - Stride length (≈ 0.4 m vs 0.6 m for adults)
  - Head bob amplitude (smaller = ≤ 0.03 m vs 0.08 m for adults)
  - Arm swing (more exaggerated, ± 30° vs ± 20° for adults)
  - Load carry (downward shift in COG, bent knees)

---

## Character-Specific Studies

### Bears (Mother, 2 Cubs)
- **Skating posture**: Upright on straightaway, slight crouch at turns
- **Blade curve**: Mother 27-sec lap, cubs ≈ 32 sec (slower, 20% shorter stride)
- **Crossing patterns**: 
  - Ribbon: 2 passes per lap (40 m × 2)
  - Pond: 4 lanes, mother uses outer lane
  - Superior: 4-figure formation (mother center, cubs flanking)
- **Contact enforcement**:
  - Blade clearance from ice: measure frame-by-frame during transition figures

### Humans (Claudia, Jake, Builders, Children)
- **Stride analysis**: 
  - Adult walking: 0.65 s/stride (≈ 1.5 m/s), cadence = 92 steps/min
  - Child walking: 0.85 s/stride (≈ 1.0 m/s), cadence = 71 steps/min
  - Loaded walk: 1.05 s/stride (≈ 0.8 m/s), arm swing ± 15° (dampened)
- **Skating stance**: Knees bent 20°, ankle dorsiflexion 10°
- **Arm swing coupling**: 90° out of phase with opposite leg
- **Head bob**: Sinusoidal with stride, amplitude 0.05 m

### Reindeer (Santa's Team)
- **Gait**: Trotting (front-left + rear-right synchronized)
- **Stride**: 1.2 m per stride, 0.8 s/stride (1.5 m/s)
- **Harness constraint**: Neck + shoulder harness, COG shift for pulling
- **Landing**: Hoof contact staggered (front hooves 50 ms apart from rear)

### Yeti (Rare, Woodland Scenes)
- **Gait**: Upright bipedal walking, exaggerated arm swing
- **Stride**: 1.5 m/stride, 1.2 s/stride (1.25 m/s, slower/heavier)
- **Posture**: 10° forward lean, wide stance (hip width 0.4 m)
- **Contact**: Heal strike (not toe-off), slower push-off phase

---

## Motion Study Rendering Checklist

For each postcard, render and validate:

- [ ] **Fade transition**: Measure 3.2 sec crossfade
- [ ] **Character spacing**: Minimum 0.3 m between characters, no overlap
- [ ] **Ground contact**: No sinking below Y=0, no floating
- [ ] **Joint continuity**: No pops/discontinuities at skeleton keyframes
- [ ] **Loop closure**: For repetitive cycles (skating laps), check that end pose ≈ start pose
- [ ] **Synchronization**: Multi-character scenes, check phase locks (throws/catches, pairs skating)
- [ ] **Performance**: 60 FPS sustained (no frame drops > 1 frame)

---

## Study Outputs

### Render Sheets
- **skating-rev01-stylised.png** — Stylised Arctic Ribbon lap (96 frames, 1.6 sec)
- **skating-rev02-miniature.png** — Miniature Frozen Pond lap (96 frames, 1.6 sec)
- **walking-adult-rev01.png** — Stylised adult walk cycle (60 frames)
- **walking-adult-rev02.png** — Miniature adult walk cycle (60 frames)
- **snowball-court-rev01.png** — Stylised throw/catch (120 frames, 2 sec)
- **snowball-court-rev02.png** — Miniature throw/catch (120 frames, 2 sec)
- **sled-race-rev01.png** — Stylised sled pull/ride (180 frames, 3 sec)
- **sled-race-rev02.png** — Miniature sled pull/ride (180 frames, 3 sec)

### Validation Report
- **motion-validation-rev01.txt** — Contact gaps, timing, spacing for Rev01
- **motion-validation-rev02.txt** — Contact gaps, timing, spacing for Rev02
- **fidelity-checklist.md** — Pass/fail on all criteria, with screenshots

---

## Tools & Automation

### Motion Capture Script (Python)
```python
# tools/capture_motion.py
# Usage: python capture_motion.py --postcard 1 --frame-count 96 --output skating-rev01.png
# Renders postcard N at 60 FPS, composites frames into study sheet
```

### Contact Detector (C++ shader)
```glsl
// Motion detection: render depth + contact buffer
// Output: green circles at blade/ice gaps, blue at sole contact
// Post-process to measure gaps
```

### Timing Validator (Python)
```python
# tools/validate_timing.py
# Loads motion study PNG, analyzes frame-to-frame deltas
# Checks for jitter, discontinuities, synchronization errors
```

---

## Validation Pass/Fail Criteria

### PASS (All 41 postcards)
- ✓ Blade/ice contact maintained within 1.3 mm
- ✓ No character overlap or boundary penetration
- ✓ Fade timing: 3.2 sec ± 0.1 sec
- ✓ Spacing minimum 0.3 m between characters
- ✓ No motion discontinuities (pops)
- ✓ Performance: 60 FPS sustained

### FAIL Triggers (requires fix + re-render)
- ✗ Blade penetration > 1.3 mm (adjust skating pose)
- ✗ Character overlap detected (adjust spacing in choreography)
- ✗ Fade timing outside ±0.1 sec (adjust show.hpp clock)
- ✗ Frame drops below 60 FPS (optimize geometry or render pipeline)
- ✗ Joint discontinuity > 0.05 m (smooth pose blending)

---

## Next Steps

1. Implement motion study rendering pipeline
2. Run capture on all 41 postcards (Rev01 + Rev02)
3. Composite frame sheets with annotations
4. Measure contact gaps, timing, spacing
5. Iterate on problematic scenes
6. Document final motion fidelity report
