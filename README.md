# Winter Postcards 2

A 3D re-creation of [Winter Postcards 1.4.5](https://github.com/BigSamYork/Winter-Postcards) (MIT) for Windows. The original
show of 41 animated winter postcards plays over 30 photographic plates. This version rebuilds every plate as a
procedural 3D set and every character as a procedural model, in two art styles you can switch live. The original
choreography is ported verbatim, so every skater, elf, bear and courier moves as in the original show. The only
departures are a few staging changes the solid 3D sets need, such as the bears bending around a fir the original drew as a
flat card. They are marked `Winter Postcards 2 (3D)` in the code and listed in the changelog.

Version: see [VERSION](VERSION). Changes: [CHANGELOG.md](CHANGELOG.md). Repository:
<https://github.com/BigSamYork/Winter-Postcards-2>.

## Download

A ready-built player for Windows 10 and 11 (x64) is attached to each
[release](https://github.com/BigSamYork/Winter-Postcards-2/releases/latest): download `WinterPostcards.exe` and run it.
It is one self-contained file (shaders and textures embedded, no installer, no runtime to install) and needs a
Direct3D 11 graphics card, falling back to software rendering without one. Run it with `/w` for a window; rename it
to `.scr` to use it as a screen saver. Windows SmartScreen may warn the first time, because the file is not signed.

## Build

Requirements: Windows 10 or 11, the Visual Studio C++ build tools (MSVC x64) and a Windows 10/11 SDK. There are no
other dependencies or downloads. Geometry, skies and motion are generated in code. The materials are shader code
plus 26 tileable textures (`textures/*.jpg`, 5 MB) made in GIMP from public-domain (CC0) scans and GIMP's own noise
and brushes. They are committed and embedded at build time, so GIMP is only needed to remake them
(see [textures/SOURCES.md](textures/SOURCES.md)).

```
build.cmd            (Release; or: build.cmd Debug)
```

The build finds MSVC and the SDK itself (no developer prompt needed). It is incremental and follows `#include "..."`.
Delete `out\obj` to force a full rebuild (about 2.5 minutes). It produces:

| File | What it is |
|---|---|
| `out\WinterPostcards.exe` | The player (copy or rename it to `.scr` to use it as a screen saver) |
| `out\wp-tool.exe` | Offline renders, benchmarks and the measured motion study |

The shaders (compiled by `fxc` during the build) and the textures are embedded in the executables. To edit them
without rebuilding, set `WP_SHADER_DIR=C:\path\to\WinterPostcards\shaders` (and
`WP_TEXTURE_DIR=C:\path\to\WinterPostcards\textures`) and the player compiles and loads them from disk; compiling the
mesh shader takes about 40 s, so that start is slow. `WP_NO_TEXTURES=1` renders the procedural-only materials, for
comparisons.

## Running

| Command line | Mode |
|---|---|
| *(none)* | The show: borderless, topmost, on the monitor under the cursor |
| `/w` | In a window |
| `/garage` | Garage framing (the original's alternative crop) |
| `/s` | Screen saver: exits on any input |
| `/c` | About box |
| `/p <hwnd>` | Screen-saver preview |
| `/storybook`, `/miniature` | Start in that style |
| `/low`, `/medium`, `/high`, `/auto` | Start in that graphics fidelity tier (`/auto` is the default: benchmarks on startup) |
| `/seed <n>` | A fixed route |
| `/card <story> <plate>` | Start on one card (development) |

### Keys

| Key | Action |
|---|---|
| **S** | Switch art style (0.8 s dissolve) |
| **Q**, **L** / **M** / **U** | Cycle graphics fidelity, or switch directly to Low / Medium / High |
| Right arrow, Space | Fade to the next postcard |
| N, Page Down | Cut to the next postcard |
| P, Pause | Pause / resume |
| B / Y | Call the polar bears / the yeti |
| 1–9 | Hold each postcard 10–90 s; 0: 60–120 s; A: the original timing |
| G | Garage framing |
| F, F11, Alt+Enter | Full screen / window |
| H, F1 | Help: the version and these keys; press again for the revision history, again to close |
| F2 | Frame rate, GPU time per postcard, render scale, card id |
| F12 | Save a picture to `Pictures\Winter Postcards 2` |
| Esc | Asks "Are you sure you want to quit?" over the help: Y or Enter quits, N or Esc keeps watching, H turns the page |
| Alt+F4 | Quit at once |

The help and the quit question close by themselves after a minute without a key. In screen-saver mode (`/s`) any
key, Esc included, still ends the show at once. The macOS player shows the same help in its caption. The Linux
player shows it in a message box; the show waits while the box is open, and the box doesn't close by itself.

The hold time and style are saved under `HKCU\Software\Winter Postcards 2` (`SceneHold`, `Style`). This is a
different key from the original's, so the two players don't share settings.

## The two styles

| | Storybook 3D | Stop-Motion Miniature |
|---|---|---|
| Look | Feature-animation holiday special: rounded, exaggerated forms, saturated cloth, soft shadows, bloom | A hand-made set: felt, clay, cotton-wool snow, glitter, painted wood, practical lights |
| Camera | Deep focus, cinematic grade | Tilt-shift depth of field, film grain, gate weave |
| Timing | Smooth | Animated on twos (12 poses a second) with a slight boil |

The motion, timing and routes are identical in both, and only the rendering differs. See [docs/STYLES.md](docs/STYLES.md).

## `wp-tool`

| Command | What it does |
|---|---|
| `shot <out.png> <story> <plate> <time> [seed] [style]` | One postcard |
| `shots <prefix> <story> <plate> <seed> <style> <t1> <t2> …` | Many moments of one card (fast). A `bears` or `yeti` token among the times calls that guest at time 0 for the shots after it |
| `sheet <dir> <style> [time]` | All 41 postcards |
| `montage <out.jpg> <cols> <thumbW> [--crop x y w h] <dir or files…>` | Labelled contact sheet, optionally of the same crop of every image |
| `study <out.md> [spacing or obstacles]` | The measured motion study (about 3 minutes): ground contact, spacing, planted feet, the glacier decorations, skate blades on the ice, and actors' own meshes against the set's trees and solid pieces. A section name runs only that section, plus ground contact |
| `bench <story> <plate> [style w h msaa frames start csv]` | Preparation time, per-pass GPU time, draws and triangles each pass submits (and the emissive-bulb share), point lights per shaded triangle, the largest meshes, frame median / p95 / p99; optional per-frame CSV |
| `bench-wipe <id or name> [style w h msaa frames csv]` | Frame time during a transition or 3D actor wipe: outgoing card, incoming card, wipe pass and blend apart (median / p95 / p99), GPU passes per card before and after 60 %; optional per-frame CSV |
| `auto-bench [warp]` | Runs the startup Ribbon Rink (`15/13`) hardware test and prints the selected graphics tier (`Low`, `Medium` or `High`) |

All `wp-tool` render and benchmark commands also accept `--low`, `--medium`, `--high` or `--quality low|medium|high` (or `WP_QUALITY=low|medium|high`).
| `gait <out.md> [seconds]` | Walking study: stance and swing knee flexion, leg extension, pelvis height and trunk lean of every walking adult, child and elf ([studies/r1/s16/gait-study.md](studies/r1/s16/gait-study.md)) |
| `backdrop-wait` | How long a request for a ready photo backdrop waits while another backdrop builds on a worker thread |
| `route <seed> [count]` | Lists a seeded route's card transitions and checks the anti-repetition and weight rules |
| `transition <out.jpg> <id or name> <s0> <p0> <s1> <p1> <style> [seed] [frames]` | Contact sheet of frames through one transition between two live postcards |
| `transition-batch <dir> [shaders, wipes, matchcut, or all]` | Renders dual-style transition contact sheets in one pass |
| `actors <story> <plate> <seed> <time> [bears or yeti]` | Every actor the choreography places at that moment (people with hip, knee and sole heights) |
| `lineup`, `portrait <out> [style] [head, face, hands or back]`, `inventory` | Character sheets (`portrait`: Claudia whole, her heads, her face, her hands or her sweater's back close up) and the mesh inventory |

`tools\devshot.ps1 -Plates a,b -Story n -Style s` builds and renders one shot per plate for set work.
`tools\texture-ab.ps1` renders 14 cards in both styles with and without textures (`studies\r1\s7\ab`).
For close-ups, `WP_ZOOM=Z,px,py` makes `shot` and `shots` turn the lens toward pixel (px, py) of the 1280 × 600 card
and magnify it Z times (the card's own geometry and levels of detail, only larger; the player ignores it).

### Textures

| Script | What it does |
|---|---|
| `tools\fetch-textures.ps1` | Downloads the CC0 scans from ambientCG into `textures\source` (not tracked) |
| `tools\make-textures.ps1 [-Only a,b] [-Jobs n] [-PackOnly]` | Runs `tools\gimp\make_textures.py` in GIMP 3's batch mode and writes `textures\*.jpg` |
| `python tools\make_icon.py` | Generates the multi-resolution Christmas postcard application icon (`src\icon.ico` and `textures\icon.png`) |

## Source layout

```
src/core     math, hashing and noise, image writing (WIC)
src/render   D3D11 device, meshes, renderer (shadows, reflection, sky, snow, post)
src/art      character construction (SDF bodies, outfits, animals), actor meshes
src/motion   the verbatim upstream choreography (motion/upstream) and its adapter (choreo.cpp)
src/world    the 30 sets (sets.cpp), props, the glacier fir and its decorations, the whale, the world composer
src/show     the deck, route shuffle, journey clock, visits and calls
src/app      the player and wp-tool
shaders      HLSL (embedded into the executables)
textures     material textures (embedded), SOURCES.md; tools\gimp holds the GIMP script that makes them
docs         ARCHITECTURE.md, STYLES.md, HANDOFF.md (working notes), spec/ (the upstream motion, read from source)
studies      rendered evidence and the motion study, per revision
archive      earlier revisions' sources
```

How the pieces fit: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Credits and licence

The choreography in `src/motion/upstream` is from Winter Postcards 1.4.5 by BigSamYork, MIT licence
(`src/motion/upstream/LICENSE-upstream.txt`). The original's photographs, shaders and assets are not used. Some plates
show public-domain photographs (US National Park Service and US Fish and Wildlife Service) behind their 3D sets, and
the background trees are cut out of CC0 photographs; see [textures/backdrops/SOURCES.md](textures/backdrops/SOURCES.md)
and [textures/trees/SOURCES.md](textures/trees/SOURCES.md). The
sets were modelled by eye against the photographs, and every mesh, material and sky is generated in code. The
material textures were made in GIMP from scans released into the public domain (CC0 1.0) by
[ambientCG](https://ambientcg.com) and from GIMP's own noise and brushes; see
[textures/SOURCES.md](textures/SOURCES.md).
