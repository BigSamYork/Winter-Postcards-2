# Winter Postcards - Tactical Execution Plan (Remaining ~20 hours)

## Current Status (Hour 4 of 24)
- ✅ **Phase 1 (Specification)**: 100% complete
  - Postcard manifest, motion API structures, file organization all done
- 🟡 **Phase 2 (Motion Engine)**: 25% complete
  - Structures scaffolded; needs skating splines, walking phases, scene choreography
- 🟡 **Phase 3a & 3b (Geometry)**: 10% complete
  - Base meshes generated (bear, human limbs, skates, ground); needs assembly, texturing
- 🟡 **Phase 4 (Renderer)**: 25% complete
  - Window, shaders, unified renderer done; needs postcard cameras, fade system, effects
- ✅ **Phase 5 (Integration)**: 100% complete
  - Keyboard control fully implemented
- ⏳ **Phase 6 (Motion Studies)**: 0% (queued for end)
- ⏳ **Phase 7 (Polish)**: 0% (final phase)

---

## Critical Path (Next 20 Hours)

### Hour 4-6: Motion Engine Completion (Phase 2b)
**Goal**: Make skating and walking kinematics deterministic and playable

#### 4.1 Skating Figures (Splines & Choreography)
- [ ] Define 3 rink layouts with spline paths:
  - **Arctic Ribbon**: Straight × 2 (40 m each), tight turns (5 m radius)
  - **Frozen Pond**: 4 parallel lanes (20 m × 15 m each)
  - **Superior**: 4-figure formation (mother center, 2 cubs flanking, 1 background)
- [ ] Implement 10 skating figures per rink:
  - Stroke (push off, extension, weight transfer)
  - Edge (outside/inside edge) 
  - Corner (turn entry, pivot, exit)
  - Spiral (continuous turn, increasing radius)
  - Jump (takeoff, air time, landing)
  - Shoot-duck (low crouch, acceleration burst)
  - Lunge (extended reach, weight on one leg)
  - Spread-eagle (both legs extended, glide)
  - Slalom (zigzag weaving)
  - Backward (reverse stride pattern)
- [ ] Contact enforcement:
  - Measure blade Y-position vs ice at frame N
  - If gap > 1.3 mm, adjust ankle dorsiflexion
  - Log contact map for motion studies

#### 4.2 Walking & Carrying Kinematics
- [ ] Implement 4 roles with procedural stride:
  - **Adult walk** (0.65 s/stride, 1.5 m/s, arm swing ±20°)
  - **Child walk** (0.85 s/stride, 1.0 m/s, arm swing ±25°)
  - **Loaded walk** (1.05 s/stride, 0.8 m/s, arm swing ±15°, bent knees)
  - **Elf walk** (0.6 s/stride, 1.2 m/s, arm swing ±30°, head bob)
- [ ] Pose blending:
  - Contact phase (foot plant, weight acceptance)
  - Mid-swing phase (non-weight-bearing leg advance)
  - Terminal swing (pre-contact preparation)
  - Push-off phase (propulsion)
- [ ] Scene-specific choreography:
  - Snowball throw: arm extension + weight shift
  - Catch: hand convergence, body adjustment
  - Dodge: sidestep + balance recovery
  - Snowman build: crouch + lift pose
  - Sled pull: weight on rear foot, forward lean

#### 4.3 Elves, Yeti, Santa, Reindeer
- [ ] Elf walk variant (smaller stride, faster cadence)
- [ ] Yeti loping gait (1.2 m stride, exaggerated arm swing, forward lean)
- [ ] Santa weight/posture (jolly stomp, weight distribution over belly)
- [ ] Reindeer trot (synchronized front-left + rear-right, hoof stagger)

---

### Hour 6-12: Geometry Generation (Phase 3a & 3b)

#### 6-8: Stylised Character Assembly (Rev01)
- [ ] **Mother Bear**:
  - Head + Body + 4 limbs + tail
  - Joint hierarchy: Spine → Shoulder → UpperArm → Forearm → Hand
  - Procedural fur: vertex shader noise, anti-aliased edges
  - Eyes: white sclera + black iris, exaggerated expression
- [ ] **Cubs** (scaled 60% of mother):
  - Same skeleton, proportionally adjusted meshes
  - Slightly more vibrant colors (juvenile coloring)
- [ ] **Humans** (Claudia, Jake, children, builders):
  - Head + torso + 2 arms + 2 legs
  - Clothing: simple mesh overlays (jacket, pants, hat)
  - Facial features: exaggerated eyes, simple nose, mouth
  - Hand/foot detail: mitten shapes, boot outlines
- [ ] **Reindeer** (Santa's team):
  - Head + neck + torso + 4 legs + antlers
  - Harness: simple mesh strap
- [ ] **Elves**:
  - Scaled 50% human, simplified features
  - Pointy ears (procedural geometry)
  - Red/green costume with detail
- [ ] **Props**:
  - Snowmen: 3-ball stack with simple features
  - Sleds: simple rectangular platform
  - Snowballs: spheres
  - Trees/buildings: low-poly silhouettes

#### 8-10: Realistic Character Assembly (Rev02)
- [ ] **Mother Bear**:
  - High-resolution fur mesh (procedural per-pixel displacement)
  - Realistic face: eyes, nose, mouth with individual detail
  - Joint structure: realistic bone placement
  - Anatomy: muscle groups, real weight distribution
- [ ] **Humans**:
  - Anatomically correct proportions
  - Detailed faces: procedural skin texture, eye detail
  - Clothing: fabric-like mesh, folds, seams
  - Realistic hand/foot structure
- [ ] **Reindeer**: Realistic coat, harness detail
- [ ] **Props**: Detailed snowmen with real ice texture

#### 10-12: Scene Assembly & Lighting
- [ ] **Background scenery** (per-postcard):
  - Ice rinks with procedural texture
  - Snow terrain with drifts
  - Buildings (cabins, workshop, etc.)
  - Trees (procedural trunk + branches)
- [ ] **Lighting setup**:
  - Rev01: Bold rim lighting, selective shadows, painterly glow
  - Rev02: 3-point key (key + fill + back), shadows, fog
- [ ] **Camera paths** (one per postcard):
  - Adjust eye position, FOV, look-at point for each scene
  - Maintain 1280×600 aspect, horizon at 165px equivalent

---

### Hour 12-16: Render Pipeline & Fade System (Phase 4)

#### 12-14: Postcard Camera Setup
- [ ] Load postcard-specific camera data:
  - Eye position (3D world coords)
  - Look-at point
  - Up vector
  - FOV (if non-default)
  - Near/far planes
- [ ] Camera interpolation: smooth blend between postcard scenes
- [ ] Horizon matching: verify horizon line at 165px for original fidelity

#### 14-15: Fade/Dissolve System
- [ ] **Fade clock**: 3.2 seconds divided into phases:
  - 0.0-1.5: Fade out (hold visible, opacity 1→0)
  - 1.5-1.6: Black frame
  - 1.6-3.2: Fade in (new scene visible, opacity 0→1)
- [ ] **Cut system** (N key): instant scene switch (no fade)
- [ ] **Pause system** (P key): freeze time, hold last frame
- [ ] **Resume** (A key): continue from pause
- [ ] **Hold timer** (1-9 keys): extend hold by N seconds

#### 15-16: Atmospheric Effects
- [ ] **Yellowstone water**: procedural wave animation, reflection buffer
- [ ] **Fire glow**: particle emission + bloom shader
- [ ] **Weather particles**: snow/wind effect layers
- [ ] **Depth fog**: z-based opacity for depth cue

---

### Hour 16-20: Motion Studies & Validation (Phase 6)

#### 16-18: Render Motion Study Sheets
- [ ] Configure postcard rendering mode:
  - Set FPS to 60 (double refresh rate)
  - Enable frame capture to PNG sequence
  - Use `tools/capture_motion.py` to composite
- [ ] Capture critical postcards:
  - Postcard 1 (Bears on Arctic Shore): skating lap
  - Postcard 2 (Skaters on Frozen Pond): pairs skating
  - Postcard 3 (Snowball Court): throw/catch sequence
  - Postcard 15 (Snowman Builders): crouch + build pose
  - Postcard 20 (Sled Race): acceleration + turn
  - ... (sample key postcards from each motion type)
- [ ] Generate study sheets: 12 frames/row × 8 rows = 96 frames ≈ 1.6 sec per sheet

#### 18-19: Validate Motion
- [ ] **Contact enforcement**:
  - Render blade/ice gap indicator (green circles where gap < 1.3 mm)
  - Measure sole plant contact points (blue circles on ground)
  - Log any penetration or floating
- [ ] **Spacing validation**:
  - Measure center-to-center distances between characters
  - Verify minimum 0.3 m spacing maintained
  - Check for collisions with stage furniture/boundaries
- [ ] **Timing validation**:
  - Measure fade duration (should be 3.2 sec ±0.1 sec)
  - Check skating lap periodicity (27 sec ±0.5 sec)
  - Verify walk cadence (adult 92 steps/min, child 71 steps/min)
- [ ] **Performance**:
  - Monitor FPS (should maintain 60 FPS)
  - Profile GPU memory usage
  - Check for frame drops > 1 frame

#### 19-20: Document Motion Fidelity
- [ ] Create motion validation report:
  - List all 41 postcards with PASS/FAIL status
  - Document any motion issues found + fixes applied
  - Provide before/after comparison for major fixes
- [ ] Capture reference images:
  - Best skating lap examples (both styles)
  - Best walking example (all roles)
  - Snowball court moment
  - Fade transition sequence

---

### Hour 20-24: Final Integration & Polish (Phase 7)

#### 20-22: Full Integration Test
- [ ] Build unified executable: `cmake --build build --config Release`
- [ ] Test all 41 postcards:
  - Load each postcard
  - Verify motion plays correctly
  - Check fade timing
  - Switch styles mid-playback (S key)
- [ ] Test all controls:
  - Space/N (fade/cut)
  - P/A (pause/resume)
  - 1-9 (hold timer)
  - B/Y (bear/yeti request)
  - G (garage mode)
  - S (style toggle)
  - ESC (exit)
- [ ] Test startup modes:
  - Windowed: `WinterPostcards /w`
  - Fullscreen: `WinterPostcards`
  - Garage: `WinterPostcards /garage`

#### 22-23: Polish & Bug Fixes
- [ ] Remove debug console output (keep error messages)
- [ ] Verify shader error messages are clear
- [ ] Test on different resolutions (1280×600 primary, 1920×1080 secondary)
- [ ] Optimize geometry tessellation if needed (reduce memory/GPU load)
- [ ] Add window title: "Winter Postcards" + version
- [ ] Verify cross-platform paths (Windows backslash handling)

#### 23-24: Final Delivery
- [ ] Create .gitignore (exclude build/, *.o, *.exe)
- [ ] Git init + initial commit:
  ```bash
  cd C:\temp\WinterPostcards
  git init
  git config user.name "Copilot"
  git config user.email "223556219+Copilot@users.noreply.github.com"
  git add -A
  git commit -m "Initial commit: Winter Postcards Next Gen (dual-style 3D animation)

  - 41 postcards with kinematics-driven character motion
  - Rev01: Stylised (KungFu Panda style)
  - Rev02: Miniature (Realistic snow village)
  - Procedural geometry, deterministic motion, real-time style toggle
  - Full motion validation and study documentation

  Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>"
  ```
- [ ] Update BUILD-PLAN.md with final completion notes
- [ ] Create DELIVERY.md:
  - Build instructions
  - Known limitations
  - Future work recommendations
  - Performance baseline
- [ ] Final verification: all 41 postcards render without error

---

## Tactical Priorities (Order of Implementation)

If running behind schedule, prioritize in this order:
1. **Core skating** (Postcard 1) — Must have basic skating working
2. **Walking + snowball** (Postcards 2-3) — Demonstrates motion diversity
3. **Camera system** (all postcards) — Needed for all visual output
4. **Fade system** (3.2 sec timing) — Critical for user experience
5. **Style switching** (S key) — Key differentiator (Rev01 vs Rev02)
6. **Motion validation** (sample postcards) — Proof of motion fidelity
7. **Polish** (all 41 postcards) — Nice-to-have if time allows

---

## Contingency Plans

**If Phase 2 (Motion) runs over:**
- Use simplified sine-wave motion as placeholder
- Skip scene-specific choreography (snowball, sled, elf)
- Focus on core skating and walking

**If Phase 3 (Geometry) runs over:**
- Use primitive shapes (cubes, spheres) as placeholder
- Delay realistic texturing/detail to Rev 2 release
- Focus on silhouette correctness

**If Phase 4 (Render) runs over:**
- Skip atmospheric effects (fog, particles, water reflections)
- Use simple flat-shaded rendering
- Keep camera fixed (no per-postcard adjustment)

**If Phase 6 (Motion Studies) runs over:**
- Spot-check 5-10 key postcards instead of all 41
- Skip detailed annotation; just verify timing + spacing visually
- Document known gaps for future revision

---

## Success Criteria at Hour 24

✅ **Buildable**: `cmake --build . --config Release` completes without errors
✅ **Runnable**: `WinterPostcards /w` launches window, renders scene
✅ **Two styles**: Press S to toggle between Stylised and Miniature
✅ **Motion**: Characters animate; skating lap plays, walking cadence visible
✅ **Fade timing**: 3.2 sec measured from hold to black (±0.5 sec acceptable)
✅ **All 41 postcards**: Load without crash, motion plays to end of hold time
✅ **Control**: Space/N/P/A/1-9/S/G/ESC all respond
✅ **Git commit**: Code committed (no push)
✅ **Documentation**: README, DEVELOPMENT.md, MOTION-STUDIES.md all complete
✅ **Motion studies**: Sample sheets generated + validation report

---

**Execution starts immediately. Update this file as phases complete. Final delivery by hour 24.**
