# Winter Postcards - Quick Reference Card

## Project at a Glance

**Winter Postcards Next Gen** — 41 animated Christmas postcards with procedurally-generated kinematics, dual animation styles (Stylised + Realistic), real-time style switching.

- **Language**: C++17
- **Graphics**: OpenGL 4.5 (GLFW + GLM)
- **Resolution**: 1280×600 @ 30-60 Hz
- **Build**: CMake 3.20+
- **Status**: Phase 2-7 in development (24-hour delivery target)

---

## Critical Files

| File | Purpose | Edit when |
|------|---------|-----------|
| `shared/motion/kinematics.hpp` | Motion engine (skating, walking, physics) | Implementing character animation |
| `shared/render/show.hpp` | Playback controller (shuffle, fade, timing) | Changing postcard logic or fade behavior |
| `rev01-stylised/src/geometry.cpp` | Stylised (KungFu Panda) character meshes | Tweaking exaggerated proportions, colors |
| `rev02-miniature/src/geometry.cpp` | Realistic (miniature village) character meshes | Adjusting anatomical accuracy, detail level |
| `shared/src/main.cpp` | Application entry point, keyboard control | Changing startup behavior or key bindings |
| `shared/src/unified_renderer.cpp` | Style switcher, common rendering logic | Adding new post-processing effects |
| `CMakeLists.txt` | Build configuration | Adding libraries or compilation flags |

---

## Key Data Structures

### Motion Engine (kinematics.hpp)

```cpp
struct Pose {
    // Skeleton joint positions + rotations (25+ bones)
    std::vector<glm::vec3> pos;
    std::vector<glm::quat> rot;
};

struct Track {
    // Time-indexed motion curve (27-60 seconds)
    std::vector<Pose> frames;
    float duration;
};

Track skatePose(Actor who, Time now, uint64_t seed);
Pose walkPose(Role role, Time now, uint64_t seed);
Pose snowballThrow(Child child, Target target, Time now, uint64_t seed);
```

### Playback System (show.hpp)

```cpp
class Player {
    std::vector<Postcard> deck_;          // 41 postcards (shuffled)
    int currentPostcard_ = 0;
    double holdExpiry_ = 0;               // When to advance
    double fadeStart_ = 0;                // 3.2s fade clock
    
    void frame(double elapsed);           // Update playback
    void key(char c);                      // Handle keyboard input
};
```

### Geometry (rev01/rev02 geometry.hpp)

```cpp
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    // Render with VAO/VBO/EBO
};

Mesh GeometryBuilder::createBearHead();   // Per-style implementation
Mesh GeometryBuilder::createBearBody();
Mesh GeometryBuilder::createBearLimb();
Mesh GeometryBuilder::createGroundPlane(float w, float h);
```

---

## Build & Run (Quick)

```bash
# Build
cd C:\temp\WinterPostcards\build
cmake --build . --config Release

# Run
.\Release\WinterPostcards.exe /w

# Style toggle
Press 'S' to switch between Stylised (Rev01) and Miniature (Rev02)

# Exit
Press ESC
```

---

## Keyboard Bindings

| Key | Handler | Action |
|-----|---------|--------|
| **S** | `setStyle()` | Toggle Rev01 ↔ Rev02 |
| **Space** | `player_->key(' ')` | Fade to next postcard |
| **N** | `player_->key('N')` | Cut to next (no fade) |
| **P** | `player_->key('P')` | Pause |
| **A** | `player_->key('A')` | Resume |
| **1-9** | `player_->key('1'-'9')` | Hold for N seconds |
| **B** | `player_->key('B')` | Request bears |
| **Y** | `player_->key('Y')` | Request yeti |
| **G** | `garage_ = !garage_` | Toggle garage mode |
| **ESC** | `glfwSetWindowShouldClose()` | Exit |

---

## Common Tasks

### Add a New Animation

1. **Define motion function** in `kinematics.hpp`:
   ```cpp
   Pose elfWalking(Elf elf, Time now, uint64_t seed);
   ```

2. **Implement** in `kinematics.cpp` (or inline):
   ```cpp
   Pose elfWalking(Elf elf, Time now, uint64_t seed) {
       // Elf stride: 0.6 s/cycle, 50% scale of adult
       float t = fmod(now, 0.6f);
       Pose p;
       p.pos[LEG_LEFT] = glm::vec3(sin(t * TAU) * 0.2f, 0, 0);
       // ... more bone positions
       return p;
   }
   ```

3. **Call from postcard** in `show.hpp`:
   ```cpp
   case Postcard::ELF_WORKSHOP:
       pose = elfWalking(cast.elves[0], now, seed);
       break;
   ```

### Add a New Postcard

1. **Extend Postcard enum** in `show.hpp`:
   ```cpp
   enum class Postcard {
       BEARS_ON_SHORE = 0,
       SKATERS_POND = 1,
       // ... existing postcards ...
       NEW_SCENE = 41,  // New postcard
   };
   ```

2. **Register in `postcard-manifest.md`**:
   ```
   | 42 | NEW_SCENE | Story 24 | Cast: ... | Duration: 30 s | Motion: ... |
   ```

3. **Implement motion** in `kinematics.hpp`

4. **Set up camera** in `unified_renderer.cpp`:
   ```cpp
   case 42:  // NEW_SCENE
       eye = glm::vec3(2.0f, 1.5f, -4.0f);
       center = glm::vec3(0, 0.5f, 1.0f);
       break;
   ```

### Adjust Motion Timing

**Fade duration** (3.2 seconds):
```cpp
// shared/render/show.hpp
const float FADE_DURATION = 3.2f;  // seconds
```

**Hold time** (key press 1-9):
```cpp
// shared/src/main.cpp, line ~180
case '1': player_->holdFor(1.0); break;
case '2': player_->holdFor(2.0); break;
// ... etc
```

**Skating lap duration** (27 seconds):
```cpp
// shared/motion/kinematics.hpp
const float SKATE_LAP_DURATION = 27.0f;  // seconds
```

### Profile Performance

```bash
# Check FPS (target: 60)
# Check GPU memory (monitor in renderer)
# Check for frame drops (maintain consistent frame time)

# If slow:
# 1. Reduce geometry tessellation (stacks/slices in geometry.cpp)
# 2. Simplify shaders (remove complex lighting)
# 3. Reduce postcard resolution (1280×600 is already minimal)
```

---

## Motion Validation Checklist

Before declaring a postcard "done":

- [ ] **Blade contact**: < 1.3 mm gap throughout skating (measure per-frame)
- [ ] **Sole plant**: Foot on ground at correct frame (no floating/sinking)
- [ ] **Spacing**: ≥ 0.3 m between characters (no overlap)
- [ ] **Timing**: Motion duration within tolerance (±5%)
- [ ] **Continuity**: No joint pops/discontinuities
- [ ] **Performance**: 60 FPS sustained (no drops)

**Render motion study**:
```bash
python tools/capture_motion.py --postcard 1 --frames 96 --style stylised
```

---

## Common Errors & Fixes

| Error | Cause | Fix |
|-------|-------|-----|
| "undefined reference to `main`" | Missing main.cpp | Ensure `shared/src/main.cpp` exists |
| "GLFW initialization failed" | GLFW not installed | `choco install glfw` (Windows) or `brew install glfw` (macOS) |
| "OpenGL 4.5 not supported" | Old GPU driver | Use OpenGL 4.1 fallback in CMakeLists.txt |
| "Shader compilation error" | GLSL syntax issue | Check console; adjust shader version if needed |
| "Cannot open geometry.hpp" | Wrong include path | Verify CMakeLists.txt `target_include_directories` |
| "Blank black window" | No geometry rendered | Check if `render()` function is being called |

---

## Documentation Map

- **README.md** — Project overview, features, quick start
- **BUILD-PLAN.md** — 7-phase timeline, deliverables, checkpoints
- **TACTICAL-PLAN.md** — Hour-by-hour execution plan (critical path)
- **TIME-LOG.md** — Actual progress vs. budget (update regularly)
- **DEVELOPMENT.md** — Build instructions, dev workflow
- **INSTALL.md** — Dependency installation guide (Windows/macOS/Linux)
- **MOTION-STUDIES.md** — Motion validation methodology, criteria
- **API-REFERENCE.md** — Motion engine C++ API details (TODO)

---

## Git Workflow

```bash
# Initial setup
cd C:\temp\WinterPostcards
git init
git config user.name "Copilot"
git config user.email "223556219+Copilot@users.noreply.github.com"

# Track files
git add .
git status

# Commit (DO NOT PUSH to public GitHub; keep local)
git commit -m "Winter Postcards Next Gen - [description]

Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>"

# View history
git log --oneline
```

---

## Success Metrics (Hour 24)

- ✅ Builds without errors
- ✅ Runs and renders at 60 FPS
- ✅ All 41 postcards load
- ✅ Motion plays (skating, walking visible)
- ✅ Fade timing 3.2 sec ± 0.1 sec
- ✅ Style toggle (S key) works
- ✅ All controls responsive
- ✅ Motion studies captured
- ✅ Git committed (local)

---

## Remaining Hours

| Phase | Hours | Status |
|-------|-------|--------|
| Phase 2 (Motion) | 4 | 🟡 25% |
| Phase 3 (Geometry) | 12 | ⏳ Ready |
| Phase 4 (Render) | 4 | 🟡 25% |
| Phase 6 (Studies) | 3 | ⏳ Ready |
| Phase 7 (Polish) | 1 | ⏳ Ready |
| **Total** | **~20 hours** | ✅ On budget |

**Next checkpoint**: End of Hour 8 (Phases 2 complete)

---

**Questions? Check [TACTICAL-PLAN.md](./TACTICAL-PLAN.md) for detailed execution.**
