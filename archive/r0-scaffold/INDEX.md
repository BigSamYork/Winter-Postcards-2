# Winter Postcards Next Gen - Master Index & Navigation

## 🎯 START HERE

| Need | Read | Time |
|------|------|------|
| **Quick overview** | [README.md](./README.md) | 5 min |
| **This hour's status** | [PROJECT-SUMMARY.md](./PROJECT-SUMMARY.md) | 10 min |
| **What to do next** | [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) | 15 min |
| **Project map** | [FILE-TREE.md](./FILE-TREE.md) | 5 min |
| **Startup checklist** | [HOUR-4-CHECKLIST.md](./HOUR-4-CHECKLIST.md) | 10 min |

---

## 📚 DOCUMENTATION BY PURPOSE

### 🏃 For Immediate Action (RIGHT NOW)
1. **[PROJECT-SUMMARY.md](./PROJECT-SUMMARY.md)** — What's been done in 4 hours, what's next
2. **[TACTICAL-PLAN.md](./TACTICAL-PLAN.md)** — Hour-by-hour roadmap for remaining 20 hours ⭐ CRITICAL
3. **[QUICK-REF.md](./QUICK-REF.md)** — Common tasks, key files, keyboard bindings
4. **[HOUR-4-CHECKLIST.md](./HOUR-4-CHECKLIST.md)** — Before you start: read this

### 📖 For Understanding the Project (Read Before Coding)
1. **[README.md](./README.md)** — Full project overview, features, architecture
2. **[BUILD-PLAN.md](./BUILD-PLAN.md)** — What each phase delivers, when
3. **[FILE-TREE.md](./FILE-TREE.md)** — Visual file structure and what each file does
4. **[shared/data/postcard-manifest.md](./shared/data/postcard-manifest.md)** — All 41 postcards catalogued

### 🔧 For Building & Development (Before First Compile)
1. **[INSTALL.md](./INSTALL.md)** — How to install CMake, GLFW, GLM (Windows/macOS/Linux)
2. **[DEVELOPMENT.md](./DEVELOPMENT.md)** — Build instructions, dev workflow, troubleshooting
3. **[CMakeLists.txt](./CMakeLists.txt)** — Build configuration (read once to understand structure)

### ✔️ For Code Reference (While Implementing)
1. **[QUICK-REF.md](./QUICK-REF.md)** — Common tasks, code patterns, error fixes
2. **[shared/motion/kinematics.hpp](./shared/motion/kinematics.hpp)** — Motion API you'll implement
3. **[shared/render/show.hpp](./shared/render/show.hpp)** — Playback controller interface
4. **[shared/src/main.cpp](./shared/src/main.cpp)** — Application entry point

### 🔬 For Motion Validation (During Phase 6)
1. **[docs/MOTION-STUDIES.md](./docs/MOTION-STUDIES.md)** — Motion validation methodology
2. **[tools/capture_motion.py](./tools/capture_motion.py)** — Motion study capture tool

### ⏱️ For Tracking Progress (Update Every Hour)
1. **[TIME-LOG.md](./TIME-LOG.md)** — Track actual vs. budgeted time (UPDATE AFTER EACH HOUR)

---

## 🔑 KEY DOCUMENTS (Bookmarked)

### MUST READ (Before Hour 5)
- **[PROJECT-SUMMARY.md](./PROJECT-SUMMARY.md)** — Hour 4 status and architecture overview
- **[TACTICAL-PLAN.md](./TACTICAL-PLAN.md)** — Detailed hour-by-hour execution plan (critical!)
- **[QUICK-REF.md](./QUICK-REF.md)** — Key code patterns, keyboard bindings, common tasks

### REFERENCE (Keep Open While Coding)
- **[QUICK-REF.md](./QUICK-REF.md)** — Common tasks, troubleshooting
- **[shared/motion/kinematics.hpp](./shared/motion/kinematics.hpp)** — Motion API
- **[shared/render/show.hpp](./shared/render/show.hpp)** — Playback controller

### FOR LATER (Save for Each Phase)
- **Phase 2 (Hours 4-8)**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) section "Phase 2"
- **Phase 3 (Hours 8-14)**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) section "Phase 3a & 3b"
- **Phase 4 (Hours 14-18)**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) section "Phase 4"
- **Phase 6 (Hours 16-20)**: [docs/MOTION-STUDIES.md](./docs/MOTION-STUDIES.md)

---

## 📂 SOURCE CODE QUICK MAP

| File | What It Does | Implement | Status |
|------|---|---|---|
| **shared/motion/kinematics.hpp** | Animation engine (skeleton, motion curves) | Phase 2 | 🔄 Scaffolded |
| **shared/render/show.hpp** | Playback controller (41-card shuffle, fade) | Phase 2 | 🔄 Scaffolded |
| **shared/src/main.cpp** | Application entry, keyboard control | Phase 1 | ✅ DONE |
| **rev01-stylised/geometry.cpp** | Stylised (exaggerated) character meshes | Phase 3a | 🟡 Partial |
| **rev02-miniature/geometry.cpp** | Realistic (anatomical) character meshes | Phase 3b | 🟡 Partial |
| **shared/src/unified_renderer.cpp** | Style switcher (Rev01 ↔ Rev02) | Phase 4 | 🔄 Scaffolded |

---

## 🎯 PHASE-BY-PHASE NAVIGATION

### PHASE 1: Specification (Hours 0-2) ✅ COMPLETE
- Deliverables: [postcard-manifest.md](./shared/data/postcard-manifest.md), kinematics API, file structure
- Checkpoint: All 41 postcards catalogued, motion API designed
- Next: → Start Phase 2 (Hour 4+)

### PHASE 2: Motion Engine (Hours 4-8) 🔄 IN PROGRESS
- **What to do**: Implement skating, walking, scene choreography
- **Read first**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) Phase 2 section
- **Edit these files**:
  - [shared/motion/kinematics.hpp](./shared/motion/kinematics.hpp) — Add skating/walking functions
  - [shared/render/show.hpp](./shared/render/show.hpp) — Wire motion to postcard scenes
- **Success criteria**: Postcard 1 animates with visible skating
- **Checkpoint**: End of Hour 8
- **Next**: → Phase 3a & 3b (Geometry)

### PHASE 3a: Stylised Geometry (Hours 8-14) ⏳ QUEUED
- **What to do**: Assemble character skeletons, stylised textures
- **Read first**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) Phase 3a section
- **Edit these files**:
  - [rev01-stylised/src/geometry.cpp](./rev01-stylised/src/geometry.cpp) — Character assembly
- **Success criteria**: Mother bear + cubs renderable with animation
- **Checkpoint**: Hour 14

### PHASE 3b: Realistic Geometry (Hours 8-14) ⏳ QUEUED
- **What to do**: Assemble realistic character skeletons, anatomical detail
- **Read first**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) Phase 3b section
- **Edit these files**:
  - [rev02-miniature/src/geometry.cpp](./rev02-miniature/src/geometry.cpp) — Character assembly
- **Success criteria**: Mother bear + cubs renderable with animation (realistic style)
- **Checkpoint**: Hour 14

### PHASE 4: Render Pipeline (Hours 14-18) ⏳ QUEUED
- **What to do**: Postcard cameras, fade system, atmospheric effects
- **Read first**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) Phase 4 section
- **Edit these files**:
  - [shared/src/unified_renderer.cpp](./shared/src/unified_renderer.cpp) — Camera + fade system
- **Success criteria**: All 41 postcards render with smooth fade transitions
- **Checkpoint**: Hour 18

### PHASE 6: Motion Studies (Hours 16-20) ⏳ QUEUED
- **What to do**: Render motion study sheets, validate contact/spacing/timing
- **Read first**: [docs/MOTION-STUDIES.md](./docs/MOTION-STUDIES.md)
- **Use these files**:
  - [tools/capture_motion.py](./tools/capture_motion.py) — Frame capture tool
- **Success criteria**: All 41 postcards pass validation (blade gap, spacing, timing)
- **Checkpoint**: Hour 20

### PHASE 7: Polish (Hours 20-24) ⏳ QUEUED
- **What to do**: Final testing, git commit, delivery
- **Read first**: [BUILD-PLAN.md](./BUILD-PLAN.md) Phase 7
- **Deliverables**: Buildable executable, motion studies, documentation
- **Checkpoint**: Hour 24 (DELIVERY)

---

## 🚀 EXECUTION ROADMAP

**Hour 4 (NOW)**
1. Read [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) completely (critical!)
2. Read [QUICK-REF.md](./QUICK-REF.md) for key patterns
3. Install build dependencies ([INSTALL.md](./INSTALL.md))

**Hour 4-5: Skating Kinematics**
- Edit: [shared/motion/kinematics.hpp](./shared/motion/kinematics.hpp)
- Implement: Arctic Ribbon spline path + 10 skating figures
- Reference: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) "Phase 2b Skating"

**Hour 5-6: Walking Kinematics**
- Edit: [shared/motion/kinematics.hpp](./shared/motion/kinematics.hpp)
- Implement: 4 walking roles + stride phases
- Reference: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) "Phase 2b Walking"

**Hour 6-7: Scene Choreography**
- Edit: [shared/motion/kinematics.hpp](./shared/motion/kinematics.hpp)
- Implement: Snowball, snowman, sled, elf actions

**Hour 7-8: Motion Validation**
- Render Postcard 1 (Bears on Arctic Shore)
- Measure blade contact, spacing, timing
- Success: Postcard 1 animates correctly

---

## 💾 FILE SIZES & TYPES

| Category | Files | Total | Purpose |
|----------|-------|-------|---------|
| **Documentation** | 11 MD | ~65 KB | Planning, reference, guides |
| **Source (C++)** | 11 files | ~1.5 KB | Motion, render, geometry |
| **Build** | 1 CMake | 2.2 KB | Compilation configuration |
| **Data** | 1 MD | 3.1 KB | 41-postcard registry |
| **Tools** | 1 Python | 5.7 KB | Motion study capture |
| **Config** | 1 gitignore | 0.5 KB | Git configuration |
| **TOTAL** | 25 files | ~78 KB | Complete project |

---

## 🔗 INTERNAL LINKS QUICK MAP

### Documentation Hierarchy
```
README.md (Start)
├─ DEVELOP.md (Build instructions)
├─ QUICK-REF.md (Common tasks)
├─ TACTICAL-PLAN.md (Detailed roadmap)
└─ BUILD-PLAN.md (Phase breakdown)
```

### Source Code Hierarchy
```
CMakeLists.txt (Build config)
├─ shared/motion/kinematics.hpp (Animation engine)
├─ shared/render/show.hpp (Playback controller)
├─ shared/src/main.cpp (Entry point)
├─ rev01-stylised/geometry.cpp (Stylised meshes)
└─ rev02-miniature/geometry.cpp (Realistic meshes)
```

---

## ⚡ POWER TIPS

1. **Keep TACTICAL-PLAN.md open** — Reference it every hour
2. **Keep TIME-LOG.md updated** — Track progress (update each hour)
3. **Keep QUICK-REF.md bookmarked** — Copy-paste code patterns from it
4. **Watch FILE-TREE.md** — Visual guide to what exists and where
5. **Follow HOUR-4-CHECKLIST.md** — Verifies you're ready before Hour 5

---

## 📊 STATUS AT HOUR 4

| Item | Status |
|------|--------|
| **Phase 1: Specification** | ✅ 100% COMPLETE |
| **Phase 2: Motion Engine** | 🟡 25% (structures ready) |
| **Phase 3: Geometry** | 🟡 10% (base meshes ready) |
| **Phase 4: Render Pipeline** | 🟡 25% (framework ready) |
| **Phase 5: Integration** | ✅ 100% COMPLETE |
| **Phase 6: Motion Studies** | ⏳ 0% (queued) |
| **Phase 7: Polish** | ⏳ 0% (queued) |
| **Total Progress** | ~40% (1/4 hour → 20h remaining) |

---

## 🎓 RECOMMENDED READING ORDER

**For New Developers on This Project:**

1. **5 minutes**: [README.md](./README.md) — Get the big picture
2. **10 minutes**: [PROJECT-SUMMARY.md](./PROJECT-SUMMARY.md) — Understand current status
3. **15 minutes**: [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) — Learn the roadmap
4. **5 minutes**: [QUICK-REF.md](./QUICK-REF.md) — Key shortcuts and patterns
5. **10 minutes**: [FILE-TREE.md](./FILE-TREE.md) — Visualize the structure
6. **5 minutes**: [HOUR-4-CHECKLIST.md](./HOUR-4-CHECKLIST.md) — Verify readiness

**Total: ~50 minutes of reading before first line of code**

Then: Pick a task from [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) Phase 2 and start coding.

---

## 🆘 GETTING HELP

**If stuck:**
1. Check [QUICK-REF.md](./QUICK-REF.md) "Common Errors & Fixes"
2. Check [DEVELOPMENT.md](./DEVELOPMENT.md) "Troubleshooting"
3. Check relevant phase section in [TACTICAL-PLAN.md](./TACTICAL-PLAN.md)
4. Check source file comments and structure

---

## 📋 FINAL VERIFICATION (Before Continuing)

- [ ] Read [PROJECT-SUMMARY.md](./PROJECT-SUMMARY.md) — Understand current status ✅
- [ ] Read [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) — Know your roadmap ✅
- [ ] Read [QUICK-REF.md](./QUICK-REF.md) — Key shortcuts ✅
- [ ] Installed build dependencies — Ready to compile ⏳
- [ ] Verified CMake works — `cmake ..` completes ⏳
- [ ] Updated [TIME-LOG.md](./TIME-LOG.md) — Tracking progress ⏳

**Once verified: Proceed to PHASE 2 (Motion Engine implementation)**

---

**Winter Postcards Next Gen — Master Index Complete**

**All documentation organized. All files indexed. Ready for immediate implementation.**

**Next Stop: PHASE 2 — Implement Motion Engine (Hours 4-8)**

**Remaining Time: 20 hours. Status: ON SCHEDULE.**
