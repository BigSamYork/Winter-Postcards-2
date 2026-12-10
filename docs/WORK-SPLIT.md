# Winter Postcards 2: the remaining work, split for two agents

Written at the end of session 9 (branch `session-9`, commit `ccb190f`, not yet pushed). The work left is in two
independent pieces:
- **Agent A** owns the look of the places: sets, photographs, trees, buildings, signs, characters' remaining details.
- **Agent B** owns the Christmas scene transitions between cards (PLAN phase J).

They touch different files (see "Who owns what"), so they can work at the same time on separate branches.

## For both agents: read first

1. `docs/HANDOFF.md`, the session 9 section and "Next session". Then `PLAN.md` (phases I and J) and
   `docs/ARCHITECTURE.md` (how a frame is made, the backdrops, the tree cards, water).
2. Branch from `session-9` (`ccb190f`): Agent A on `session-10-sets`, Agent B on `session-10-transitions`. Commits are
   by the global git identity with the trailer `Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>`.
   Do not push or merge to `main` unless the user asks. The user (BigSamYork) decides on PRs and releases.
3. **Build:** `build.cmd` (MSVC + Windows SDK, no developer prompt). It is incremental; a change to the compiler flags
   or a widely included header rebuilds everything (2–10 min on this laptop). The shaders are compiled by `fxc` in
   the build; a new shader entry point must be added to the list in `tools/build.ps1`. Keep the build at 0 warnings.
4. **Checks before you hand over:**
   - `out\wp-tool.exe shot|shots|sheet|montage` renders, and look at them (`WP_ZOOM=Z,px,py` for close-ups).
   - Both 41-card sheets in both styles: `wp-tool sheet studies\r1\sheetN-s0 0` and `... -s1 1`, then montage 9 a page
     into `_page0..4.jpg` (only the pages are committed; `.gitignore` drops the single cards).
   - `wp-tool study studies\r1\motion-study.md` (~3 min) must stay unchanged, apart from build times.
   - The player: `out\WinterPostcards.exe /w` starts, runs, closes; `/c` shows the About box.
   - `MpCmdRun -Scan -ScanType 3 -File out\WinterPostcards.exe -DisableRemediation` (Defender) stays clean.
5. **Rules that must not be broken:**
   - Only **public-domain or CC0** images are committed or embedded (US NPS, USFWS, NOAA, NARA, CC0 Unsplash on
     Commons). Record each in the right `SOURCES.md`. Anything else (CC BY-SA, GFDL) is reference only and stays in
     a session folder.
   - Never use or commit the original's plate photographs or any comparison image showing them.
   - Never modify `src/motion/upstream`. The cameras (lenses) never move; sets are built round them.
   - Material ids (`render/mesh.hpp` `Mat` and `scene.hlsl`), texture layers and RCDATA ids must stay in sync.
6. **Where things are on this machine:**
   - Original's plates (reference only): `C:\Users\lakdu\.copilot\session-state\15bee6ed-0dcc-41eb-bf7a-4eb30cc49b60\files\plates`.
   - Original's code (shallow clone, no assets over 512 KB):
     `C:\Users\lakdu\.copilot\session-state\fdd6563f-66cc-4e2b-bcf5-7a28d5fc74c5\files\upstream`.
   - Session 9's photo searches and reference photos: `C:\Users\lakdu\.copilot\session-state\f6c1b72d-1008-4f5d-92e5-d5970700766f\files`
     (`pd\`, `ref\trempealeau\`; `commons-thumbs.ps1`, `commons-get.ps1`, `grid.py` are search and grid helpers).
   - Python 3.15 with Pillow and NumPy; GIMP 3.2.8 at `C:\Users\lakdu\AppData\Local\Programs\GIMP 3\bin`.
   - This is the laptop (Iris Xe). The RTX 2080 desktop bench is the user's to run.

## Who owns what

| Area | Agent A (sets) | Agent B (transitions) |
|---|---|---|
| `src/world/sets.cpp`, `props.*`, `glacier.*`, `whale.*` | owns | does not edit |
| `src/art/*` | owns | reads only (to stage actors) |
| `src/render/backdrop.*`, `textures/`, `tools/make_*.py`, `tools/fetch-backdrops.ps1` | owns | does not edit |
| `shaders/scene.hlsl` | owns | does not edit (wipe actors use the existing `PS_Mesh`) |
| `shaders/post.hlsl`, `src/show/*` (incl. a new `transition.*`) | does not edit | owns |
| `src/app/player_main.cpp`, `src/app/player.*` | does not edit | owns |
| `src/render/renderer.*`, `frame.hpp` | small, announced changes only | owns `present()`, the post constant buffer, any wipe pass |
| `src/world/world.*` | owns `compose`/`prepare` for sets | may add a separate `world/wipe.*` for wipe staging |
| `src/app/tool_main.cpp` | add own commands as separate functions | add own commands as separate functions |
| `src/player.rc` | RCDATA 500–949 (backdrops 5xx/6xx, tree cards 7xx/8xx, sign textures 9xx) | RCDATA 950–999 if needed |
| `render/mesh.hpp` material ids | 45–49 reserved | none expected |
| `tools/build.ps1` | no changes expected | add shader entry points if needed |

Both agents edit the docs. Each writes only its own section: in `docs/HANDOFF.md` a "Session 10, Agent A/B"
section, in `CHANGELOG.md` its own bullets under one "Session 10" heading, and in `PLAN.md` only its own checkboxes.
Expect to merge these by hand.

---

## Agent A: places, photographs, signs, buildings

The goal is the user's: photorealistic backgrounds in every scene, compared with the real places; real-looking trees;
and the signs given their text. Plates 1, 6–9, 15, 21, 22 and 23 already have photographic backdrops; all unlit
trees are photo cards. The approach to keep: a public-domain photograph as the far scenery (`SetEnv::backdrop`),
the ground the characters stand on, and the buildings, stay 3D, rebuilt to match the real place.

### A1. Text on the signs (the user's request)
The signs are blank boards with gold blocks for letters. The user: "the signs need text on them. The text can be
re-used from Winter Postcards #1."
- **The signs:**
  - Plate 26: the cutter sign (Village model 15 `CutterSign`, ground(1002,455)) and the sled sign (16 `SledSign`,
    ground(285,456)).
  - Plate 24: the station sign (14 `StationSign`, ground(221,446)).
  - In WP2 they are built in `art/actors.cpp` `villageProp` (case 14/15/16: posts, board, letters on bones 1–12,
    corner ornaments 13–16).
  - Plate 21: the store sign (`sets.cpp` case 21, the gold `sg.box` blocks at photo (400,436)). In the original it
    is one of 12 town names chosen per visit (`H(0xc39d5a17) % 12`, a 4 × 3 atlas, `docs/spec/scenes.md`).
- **The wording:**
  - In the original it is raster art, not code ("original fictional names in raster lettering rendered locally
    with Georgia", its `credits/Village-Credits.txt`; asset 152 is the 896 × 288 town-sign atlas).
  - The shallow clone has no large assets. Clone `https://github.com/BigSamYork/Winter-Postcards` in full into a
    session folder (not the repo), or run its release build and read the signs off the screen.
  - Write the names down in the code as text. The user wrote the original, and they have asked for its text.
- **The lettering:**
  - Our own: rasterise it (DirectWrite at start-up into a small texture, or bake it in GIMP into `textures/`).
  - Commit no font files.
  - Map it onto the boards; a new material or a texture layer, each style its own (Storybook painted gold,
    Miniature hand-painted).
- **Check:** close-ups (`WP_ZOOM`) of each sign in both styles. Check plate 21 on several seeds, since the name
  changes per visit.

### A2. Downtown Trempealeau's buildings (plate 21)
The giant window wall on the left reads as a toy. Rebuild the shop fronts after the real ones. The photos in
`...\files\ref\trempealeau` are GFDL / CC BY-SA, so they are reference only and must not be committed:
- The 1888 Hankey Building: red brick, cream stone bands, a corner turret with a conical roof, round-arched upper
  windows.
- The 1895 Masonic Building: dark green storefront, maroon awnings.
- The white clapboard Trempealeau Hotel.

Keep the staged constraints:
- The store sign at photo (400,436).
- The Peek story's figure looks over the parapet of the low third shop (roofline ~row 470, px 902).
- The street stays 4.5 m below the eye.
- The river-and-bluffs backdrop (id 5) must stay visible past the end of the street.

Night, Christmas lights, snow.

### A3. Photographic backdrops for the remaining plates
Still procedural: 5 (the overlook), 2/29, 4/26, 11/25, 12, 14, 16, 17, 18, 19, 20, 24, 31. For each:
1. Find a public-domain photograph of the real or nearest place.
   - Use the Commons API, filtered by licence (`LicenseShortName` must say Public domain or CC0).
   - Search Commons categories and NPS, USFWS and NARA uploads; generic searches return book scans.
2. Cut and place it with `tools/make_backdrops.py` (crop, width, skyline mask, optional river/falls polygons).
   Add the source to `tools/fetch-backdrops.ps1`.
3. Remove the 3D far scenery it replaces. Grade it to the plate's light: exposure, tint, saturation (day for night),
   sun.

Notes:
- **11/25 (Banff-like avenue):** the dark mountain closing the vista is the weak part. Parks Canada photographs are
  not public domain, so use a US mountain town or peak (NPS).
- **14 (lighthouse):** the sea is already 3D; a far shore or headland behind would help.
- **20 (Superior):** little sky shows past the shore trees, so only a headland at the right edge would show.
- **5 (overlook):** the three 3D rock masses over a black void. Keep the black night, but Zion walls by
  moonlight would match 6–9.
- **12 (open sky, elm):** the elm crown is weak (session 4 note).
- **2/29, 4/26, 17, 24:** the forest plates. The tree cards already help; distant ridges (`k.mountains`) are the
  weak part.

### A4. Remaining weak spots
- **Claudia's hands:** still the Storybook mittens (her realistic head is done; `art/characters.cpp` `realHead`).
- **Depot decorations:** Village models 36–38, drawn by nobody yet (`actors.cpp` returns empty).
- **Snow tracks:** plate 26 cutter and sled tracks (`docs/spec/scenes.md` §4.10).
- **Tree cards:**
  - More variety: only 5 cards from 2 photographs. Good candidates are already downloaded in `...\files\pd\trees`.
  - The cards cast no shadow; consider a soft blob shadow at the foot.
- **Lantern walk staging** (PLAN phase G): two walkers meet head-on at the left edge of plate 11 (−0.40 m).
  - A staging fix in `motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`, never in `upstream`.
  - Verify with `wp-tool study ... spacing`.

### Done when
- Every plate has been compared with its real place, and the signs carry their names.
- Sheets in both styles, the study unchanged, and evidence under `studies/r1/s10/` (no original plates in it).
- `SOURCES.md` complete, docs updated (ARCHITECTURE for new mechanisms, HANDOFF, CHANGELOG, PLAN).

---

## Agent B: Christmas scene transitions (PLAN phase J)

The user's design is `docs/spec/transitions.md` (keep it verbatim). PLAN phase J lists the steps J1–J5 and the
places the spec's assumptions differ from this code. The user's Gemini review (`docs/WinterPostcards2_GeminiCodeReview.md`,
local, not tracked) reviewed transition code that did not exist yet. Its applicable advice is summarised in PLAN
phase J.

### What the code does today (checked in session 9)
- **The fade itself:**
  - A card-to-card fade is 3.2 s (`JourneyClock::fadeSeconds`, `show/show.cpp`).
  - The player renders the outgoing card into LDR slot 0 and the incoming one into slot 1, live, every frame of the
    fade (`player_main.cpp` ~283).
  - It then calls `Renderer::present(rtv, x, y, w, h, blend)`.
- **What reaches the shader:**
  - `blend` is already eased (`ease(phase / fadeSeconds)`). The transitions need the raw progress.
  - `present()` builds its own `PostCB` and passes `t` in `dof.w`; `PS_Blend` (`shaders/post.hlsl`) does a plain
    lerp.
  - `frame.xyzw` and `grade1.zw` are free in that call, but style and time must be filled in.
- **The S style dissolve:**
  - It uses the same `present()` with a 0.8 s blend.
  - It must stay a plain dissolve, so pass transition id 0 for it.
  - Pressing S during a card fade flips the style at once and lets the card fade finish (`styleFade = -1` while
    fading). Document this in `show.hpp`, as the review suggests.
- **What already handles the review's other concerns:**
  - `Present` returns device-removed → the player exits with a message.
  - `ResizeBuffers` unbinds the back buffer and guards 0 × 0.
  - Environment variables use `GetEnvironmentVariableA`.
  - Every `fxc`/`cl`/`rc`/`link` call is checked.
  - The shader clock is per card.
- **Actors available for wipes:** Claudia (Cast 7), the horse (Village 9 body + 30 legs), Santa's sleigh (Cast
  prop 15) with the reindeer harness rig (Wildlife 6), deer (Wildlife 2/3), polar bears (0/1), the yeti (4), the
  owl (5).
  - Their motion comes from the original's choreography (`wp-tool actors` shows who is where on a card).
  - There is no fox, wolf, moose or flock of birds: either leave those out or ask the user.
  - Claudia wears her sweater (no coat or hat) in every story.

### B1. Selection and plumbing (J1)
- A `Transition` id and seed per fade, chosen deterministically from the route seed (`/seed <n>` reproducible) in
  `JourneyClock`. Use the spec's weights and no-repeat rules.
- **The no-repeat window shrinks to the number of eligible transitions** (the review's point).
- `present()` passes the id, seed, aspect (from the target size, not 1280/600), style, time and raw progress, plus
  a `transitionExtra` row.
- Keep `PostCB` all `float4` rows; `static_assert(sizeof(PostCB) % 16 == 0)`, mirrored in `post.hlsl`.
- A `wp-tool` command that renders a fade between two given cards at given progresses (two slots + `present` into
  an offscreen target, read back). Add an optional `WP_TRANSITION=name[,t]` override, clamped to [0, 1].

### B2. Shader transitions in `PS_Blend` (J2)
- First Whiteout Snowfall Surge, Frost Wipe, Christmas Bokeh, Postcard Slide-In.
- Then Golden Starburst, Candlelight Ember, Page Turn, Ribbon Unwrap, Snow Globe, plus the classic crossfade.
- In Miniature the progress is stepped on twos and must land exactly on 1.0: integer step count, or return 1 at
  t ≥ .9999 (the review's catch).
- All radial shapes aspect-corrected.

### B3. Foreground actor wipes (J3)
- An RGBA `wipeTex` rendered with the existing mesh pipeline, the actor staged close to the lens with its own
  cycle.
- Composite it premultiplied in `PS_Blend` (`scene * (1 - a) + wipe.rgb`) behind a soft trailing edge, with snow
  spray.
- On twos in Miniature.
- Measure the cost with GPU timestamps around both slots and the wipe (`bench` already times passes). The fades
  already render two full cards each frame, so keep the wipe pass lean: no shadows or reflection for it.

### B4. Match-cut zoom (J4)
- Per-card anchors (present, tree, animal, water) in screen pixels, used only when the next card shares a
  category.
- Tier 1 (a screen-space zoom in `PS_Blend`) first. Tier 2 dollies would move the card's camera, which the
  original's lenses never do: ask the user before trying it.

### B5. Verification (J5)
- Contact sheets of every transition at 8+ progresses in both styles (`studies/r1/s10/transitions`).
- A seeded route listing that checks the anti-repetition rules.
- The player windowed and full screen through several fades.
- A frame-time check during actor wipes.

### Done when
- Every transition in the spec that this code can support is in, selected deterministically, in both styles.
- The S dissolve is unchanged.
- The study, the sheets and the player are checked.
- Docs updated: ARCHITECTURE "One frame"/post, README keys if any change, HANDOFF, CHANGELOG, PLAN J checkboxes.

---

## After both: for the user or a coordinating agent
- Merge `session-10-sets` and `session-10-transitions` (docs by hand), then:
  - a clean rebuild (delete `out\obj`, 0 warnings);
  - both sheets;
  - the study;
  - the player.
- Push, open a PR, merge, build and publish the release as session 8 did, if the user asks.
- Submit the new `WinterPostcards.exe` to Microsoft as a false positive (microsoft.com/wdsi/filesubmission,
  "Software developer"). Signing it (SignPath Foundation) is the lasting fix.
- The user runs the RTX 2080 bench: `wp-tool bench 2 4 0 1920 900 4 120`, `0 1` and `15 13`, each with and without
  `WP_NO_TEXTURES=1`, and now through a fade with an actor wipe.
