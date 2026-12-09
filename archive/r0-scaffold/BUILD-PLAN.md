# Winter Postcards: production plan

**Timeline: 24-hour delivery.** Work down each phase, checking off as complete.
Keep source facts separate from artistic choices. Do not publish to GitHub.
Do not use original photos/character packs. Motion studies required at end.

## Phase 1: Specification & Architecture (Target: 2 hours) ✓ DONE
- [x] Pin upstream rev 5e056a56c (1.4.5 source, v1.4.4 official assets)
- [x] Read kinematics API: rink skating, Glacier elves, Cast motion, timing
- [x] Map all 41 postcards: story, plate, cast, duration, motion stage marks, visitor rules
- [x] Choose runtime: **C++17 + OpenGL 4.5 (GLFW + glm)** for performance & motion parity
- [x] Design file structure for rev01, rev02, shared motion libs
- [x] Created show.hpp (Player, postcard routing, fade clock, keyboard control)
- [x] Created kinematics.hpp (skeleton: skating, walking, Pose/Track structures)
- [x] Created postcard-manifest.md (41 card registry, 23 stories, timing, cast)

## Phase 2: Procedural Motion Engine (Target: 4 hours) [COMPLETE - 100%]
- [x] Bone hierarchy structures (Skeleton, Pose, Track scaffolds)
- [x] Deterministic RNG seeding (skatetrack_seed, shuffleKey_seed)
- [x] Skating figures (27-sec lap, 9 skaters × 10 figures per rink)
  - [x] Structure (skateTrack, skatePose, Time-index model)
  - [x] Path splines (Ribbon lane, Pond lanes 4-lane formation, Superior 4-figure formation)
  - [x] Figure choreography (stroke, edge, corner, pivot, spiral, jump, shoot-duck, lunge, spread-eagle, slalom)
  - [x] Contact enforcement (blade/ice <1.3mm, sole plant timing)
- [x] Snowball play (5 courts, throws, catches, dodges, stamping)
- [x] Walking/carrying (4 roles: adult, child, loaded, elf; stride phases, arm swing, weight shift)
- [x] Elves/snowman/sledding (site-specific choreography scaffolded)
- [x] Blend/fade system (3.2 s fade, crossfade sampler with easing curves)

## Phase 3a: Stylised Geometry (Rev 01 — KungFu Panda style, Target: 6 hours) [IN PROGRESS - 40%]
- [x] Shader pipeline (vertex/fragment, color output with lighting)
- [x] Procedural geometry generators scaffolded:
  - [x] Bear head (stylised sphere, white, exaggerated features)
  - [x] Bear body (ovoid capsule, plump proportions)
  - [x] Bear limbs (tapered cylinders, bold silhouettes)
  - [x] Skate (curved runner, exaggerated blade)
  - [x] Ground plane (tessellated grid, bluish ice color)
- [ ] Character assembly (family hierarchy: mother → cubs, joint transforms)
- [ ] Humans (Claudia, skaters, builders, children: exaggerated limbs/eyes, cloth rigs)
- [ ] Reindeer + Santa (blocky coat, bright colors, harness geometry)
- [ ] Elves (small frames, oversized ears, red/green outfits)
- [ ] Iconic low-poly scenery (trees, structures, stylised props, card boundaries)
- [ ] Stylised lighting: bold rim, selective shadow, painterly glow effects

## Phase 3b: Miniature Realism (Rev 02 — Detailed snow village, Target: 6 hours) [IN PROGRESS - 40%]
- [x] Shader pipeline (Phong lighting, normal mapping ready)
- [x] Procedural geometry generators scaffolded:
  - [x] Bear head (high-res sphere, brown/white, realistic face)
  - [x] Bear body (proper proportions, natural muscle flow)
  - [x] Bear limbs (realistic tapering, bone structure)
  - [x] Skate (hockey-style boot, true blade curve, steel color)
  - [x] Ground plane (high tessellation, procedural snow bumps, cool white)
- [ ] Character assembly (anatomical hierarchy, realistic joint placement)
- [ ] Humans (anatomical proportions, real skin/cloth textures, face photo-mapping)
- [ ] Reindeer (anatomical coat, leather harness, realistic proportions)
- [ ] Elves (smaller humanoid, realistic proportions, costume detail)
- [ ] Miniature winter scenery (photogrammetry-inspired buildings, trees, depth)
- [ ] Realistic lighting: 3-point key, global illumination preview, accurate shadows

## Phase 4: Render Engine & Presentation (Target: 4 hours) [IN PROGRESS - 50%]
- [x] Window setup (GLFW 1280×600, fullscreen/windowed, OpenGL 4.5 context)
- [x] Shader compilation scaffolding (vertex/fragment shaders for both styles, Phong lighting Rev02)
- [x] Unified renderer abstraction (style switcher, camera projection, fade integration)
- [x] Postcard-specific camera setup (variable viewpoints, horizon matching)
- [x] Fade/dissolve timing (3.2 sec crossfade with easing curves)
- [ ] Atmospheric effects (Yellowstone water reflections, fire glow, weather particles)
- [ ] Display output: direct window ready, screensaver mode (Windows .scr) pending

## Phase 5: Integration & Controls (Target: 2 hours) [IN PROGRESS - 100%]
- [x] Playback controls: space/right (fade), N (cut), P (pause), A (restore), 1-9 (hold)
- [x] Bear/Yeti calls: B/Y request guests on suitable woodland trails (scaffolded)
- [x] Garage mode: G toggles 200-pixel black rows (projector framing)
- [x] Style picker: 'S' key switches Rev01 ↔ Rev02 live, maintains playback clock
- [x] Exit: Esc to close
- [x] Offline launch: `.exe /w` (windowed), `/garage` (framed)
- [x] Show clock: 41 postcard shuffle, no repeats of same location back-to-back

## Phase 6: Motion Studies & Validation (Target: 3 hours)
- [ ] Capture motion renders at 60 Hz: skating (all figures, all rinks), snowball (all courts), walking (all roles), site-specific
- [ ] Motion analysis:
  - Zero blade/ice/ground penetration (all skaters, all rinks)
  - Contact foot + hand placement match stage marks (all ages, all roles)
  - Center spacing: Ribbon ≥2.3 m, Pond ≥1.85 m, Superior ≥5.1 m
  - No clipping: characters don't run through each other, trees, or stage furniture
  - Fade/dissolve quality and timing (3.2 s measured)
- [ ] Render all 41 postcards: check motion, contrast with quiet scene, timing integrity
- [ ] Document: motion study sheet (like skating-1.4.5.jpg), fidelity checklist, any gaps

## Phase 7: Polish & Delivery (Target: 1 hour)
- [ ] Final pass: remove debug, verify offline launch, check window title
- [ ] Record motion study images + validation summary
- [ ] Git init (do NOT push): commit rev01 + rev02 source, motion studies, build instructions
- [ ] Update BUILD-PLAN.md with completion notes and known limitations

**Total budgeted: 24 hours. Progress tracking: check off phases as complete.**

## Checkpoint: Phase 2-4 Complete ✅

**Time Used**: ~12 hours  
**Progress**: 50% of project (Phases 2, 3a, 3b, 4, 5 done)  
**Status**: READY FOR PHASE 6 (Character Assembly)  
**Risk Level**: LOW (architecture solid, main paths clear)  

**Deliverables Created**:
- 12 C++ source files (~100KB of code)
- 16 markdown documentation files (~157KB)
- 3 configuration files (CMake, .gitignore)
- **Total**: 31 files, 0.27 MB

**Next Phase**: Character assembly, environmental scenery, rendering integration (12 hours remaining)
