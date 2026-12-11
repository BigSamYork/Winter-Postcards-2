# Winter Postcards 2: the remaining work, split for two agents

Updated at the end of session 9. Two branches hold this session's work, neither pushed:

| Branch (worktree) | Head | What it holds |
|---|---|---|
| `session-9` (`C:\temp\WinterPostcards`) | `7b209a6` | Defender hardening, snowman, cub vests, whale, water, photographic backdrops (1, 6–9, 15, 21, 22, 23), photo tree cards, docs |
| `session-9-transitions` (`C:\temp\WinterPostcards-transitions`) | `6f2b4c9` | **The Christmas scene transitions, finished:** PLAN phase J1–J5 and the review fixes |

**The scene transitions are done** (checked in session 9; see "Status of the transitions" below), so the split is:
- **Agent A: the places.** Sign text, Trempealeau's buildings, backdrops for the remaining plates, snow tracks, depot
  decorations, more tree cards.
- **Agent B: integration, then characters and polish.**
  1. Merge the transitions into `session-9` and verify the combined build.
  2. Then Claudia's hands, the Lantern-walk staging, the transitions' follow-ups and the release preparation.

Agent B's merge comes first and is short (about an hour with the checks). Agent A starts from the merged branch,
or from `session-9` and rebases onto the merge afterwards: the merge does not touch any of A's files except
`PLAN.md` and the README's tool table.

## Status of the transitions (checked in session 9)
`session-9-transitions` forked from `session-9` at `d871a16`. Its commits:
- `a5376c3` J1 selection and plumbing;
- `18b5489` J2 shader transitions;
- `5083fc8` J3 actor wipes;
- `44f74dd` J4 match-cut zoom;
- `717e04b` J5 verification and docs;
- `6f2b4c9` fixes from the user's Gemini review.

What it contains:
- **Picker:** `src/show/transitions.hpp|cpp` is a deterministic, seeded picker.
  - Category shares ~50/25/25.
  - The no-repeat window shrinks with the eligible pool.
  - The route check (`studies/r1/s9/transitions/route-check.txt`) found 0 rule violations over 841 fades.
- **Plumbing:**
  - `present()` takes `TransitionParams`: the raw progress, id, seed, style, time and extras (`frame.hpp`).
  - `PostCB` is 8 `float4` rows, with a `static_assert`.
  - The **S** dissolve is id −1 and stays a plain, unstepped dissolve.
- **The transitions:**
  - 10 shader transitions in `PS_Blend`: crossfade, whiteout snowfall, frost wipe, Christmas bokeh, candlelight
    ember, postcard slide-in, golden starburst, page turn, gift-wrap ribbon, snow globe.
  - Tier 1 match-cut zoom on tree, present, water and animal anchors.
  - 6 foreground actor wipes, drawn by a premultiplied `wipeTex` 4× MSAA matte pass (`Renderer::renderWipe`,
    staging in `world.cpp` and `choreo.cpp`): Claudia walk-past, horse and sleigh, Santa's sleigh with four
    reindeer, deer, polar bear and cub, snowy owl.
  - Miniature steps on twos, with an exact 38-step endpoint.
- **Review fixes:** shader time wrapped on the CPU, resize/saver guards, `fxc /WX`.
- **Cost:** on this laptop, a wipe pass costs 8 ms (Claudia) to 19 ms (Santa's team) on top of two live cards.
- **Tools:** `wp-tool bench-wipe`, `route`, `transition`, `transition-batch`.
  - Evidence is in `studies/r1/s9/transitions/`: 42 dual-style contact sheets, all inspected.
- **Not done, by design:**
  - Tier 2 camera dollies: the lenses never move; ask the user first.
  - No fox, wolf, moose or bird flock wipes: the models don't exist.
- **Trial merge into `session-9`** (in a scratch worktree, then deleted):
  - Only `PLAN.md` conflicts. `README.md`, `scene.hlsl`, `frame.hpp`, `renderer.cpp` and `world.cpp` merge
    automatically.
  - The merged tree built warning-free under `fxc /WX`.
  - `transition claudia` and the water match-cut rendered correctly, plates 1 and 21 kept their backdrops, and
    `route 42` ran.
  - The wipe pass binds t3–t5 (t5 empty), and the backdrop and tree cards (t5–t7) aren't sampled by actors, so no
    conflict.
  - The full sheets, the study and the player still have to be run after the real merge (B1).

## For both agents: read first

1. Read `docs/HANDOFF.md`: its session 9 section and "Next session". Then `PLAN.md` (phases I and J) and
   `docs/ARCHITECTURE.md` (how a frame is made, the backdrops, the tree cards, water). After the merge, also read
   the transitions branch's docs (README tool table, PLAN work log).
2. **Branches:**
   - Agent B merges first (B1), in `session-9`.
   - Then Agent A works on `session-10-sets` and Agent B on `session-10-polish`, both from the merged `session-9`.
   - Commits use the global git identity with the trailer
     `Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>`.
   - Don't push or merge to `main` unless the user asks; the user (BigSamYork) decides on PRs and releases.
3. **Build:** `build.cmd` (MSVC + Windows SDK, no developer prompt).
   - It is incremental. Changing the compiler flags or a widely included header rebuilds everything (2–10 min on
     this laptop).
   - The shaders are compiled by `fxc` in the build, now with `/WX` (any shader warning fails the build).
   - Add any new shader entry point to the list in `tools/build.ps1`.
   - Keep the build at 0 warnings.
4. **Checks before you hand over:**
   - Render with `out\wp-tool.exe shot|shots|sheet|montage` and look at the results. For close-ups set
     `WP_ZOOM=Z,px,py`.
   - Both 41-card sheets in both styles: `wp-tool sheet studies\r1\sheetN-s0 0` and `... -s1 1`. Then montage 9
     cards a page into `_page0..4.jpg`. Only the pages are committed; `.gitignore` drops the single cards.
   - `wp-tool study studies\r1\motion-study.md` (~3 min) must stay unchanged, apart from build times.
   - After the merge: `wp-tool transition-batch <dir> all` for the transitions, and `wp-tool route <seed>`.
   - The player: `out\WinterPostcards.exe /w` starts, runs through several fades and closes. `/c` shows the About
     box.
   - Defender: `MpCmdRun -Scan -ScanType 3 -File out\WinterPostcards.exe -DisableRemediation` stays clean.
5. **Rules that must not be broken:**
   - Only commit or embed images that are **public domain or CC0**: US NPS, USFWS, NOAA, NARA, or CC0 Unsplash
     uploads on Commons. Record each one in the right `SOURCES.md`. Anything under another licence (CC BY-SA,
     GFDL) is reference only and stays in a session folder.
   - Never use or commit the original's plate photographs, or any comparison image that shows them.
   - Never modify `src/motion/upstream`. The cameras (lenses) never move; sets are built round them.
   - Keep material ids (`render/mesh.hpp` `Mat` and `scene.hlsl`), texture layers and RCDATA ids in sync.
6. **Where things are on this machine:**
   - Original's plates (reference only): `C:\Users\lakdu\.copilot\session-state\15bee6ed-0dcc-41eb-bf7a-4eb30cc49b60\files\plates`.
   - Original's code (shallow clone, no assets over 512 KB):
     `C:\Users\lakdu\.copilot\session-state\fdd6563f-66cc-4e2b-bcf5-7a28d5fc74c5\files\upstream`.
   - Session 9's photo searches and reference photos: `C:\Users\lakdu\.copilot\session-state\f6c1b72d-1008-4f5d-92e5-d5970700766f\files`.
     - Folders `pd\` and `ref\trempealeau\`.
     - `commons-thumbs.ps1` and `commons-get.ps1` are Commons search helpers; `grid.py` draws a pixel grid on a
       picture.
   - Python 3.15 with Pillow and NumPy; GIMP 3.2.8 at `C:\Users\lakdu\AppData\Local\Programs\GIMP 3\bin`.
   - This is the laptop (Iris Xe). The RTX 2080 desktop bench is the user's to run.

## Who owns what (after the merge)

| Area | Agent A (places) | Agent B (integration, characters, polish) |
|---|---|---|
| `src/world/sets.cpp`, `props.*`, `glacier.*`, `whale.*` | owns | does not edit |
| `src/render/backdrop.*`, `textures/`, `tools/make_*.py`, `tools/fetch-backdrops.ps1` | owns | does not edit |
| `shaders/scene.hlsl` | owns, except the wipe pass's alpha line in `PS_Mesh` | the `counts.y` wipe-pass line only |
| `src/art/actors.cpp` | the sign models (`villageProp` cases 14–16), depot decorations (36–38) | everything else |
| `src/art/characters.*`, `sdf.*` | does not edit | owns (Claudia's hands) |
| `src/motion/choreo.*` | does not edit | owns (wipe staging, Lantern walk) |
| `shaders/post.hlsl`, `src/show/*`, `src/app/player*` | does not edit | owns |
| `src/render/renderer.*`, `frame.hpp` | small, announced changes only (backdrop bindings) | owns `present()`, `renderWipe()`, `PostCB` |
| `src/world/world.*` | `compose`/`prepare` for sets and backdrops | the wipe staging in it |
| `src/app/tool_main.cpp` | add own commands as separate functions | add own commands as separate functions |
| `src/player.rc` | RCDATA 500–949 (backdrops 5xx/6xx, tree cards 7xx/8xx, sign textures 9xx) | RCDATA 950–999 if needed |
| `render/mesh.hpp` material ids | 45–49 reserved | none expected |
| `tools/build.ps1` | no changes expected | owns (release build, shader entries) |

Both agents edit the docs, each in its own sections:
- `docs/HANDOFF.md`: a "Session 10, Agent A" or "Session 10, Agent B" section.
- `CHANGELOG.md`: its own bullets under a shared "Session 10" heading.
- `PLAN.md`: only its own checkboxes.

Expect to merge the docs by hand.

---

## Agent A: places, photographs, signs, buildings

The user's goals here:
- Photorealistic backgrounds in every scene, compared with the real places.
- Real-looking trees.
- Text on the signs.

Plates 1, 6–9, 15, 21, 22 and 23 already have photographic backdrops, and all unlit trees are photo cards. Keep the
same approach:
- A public-domain photograph is the far scenery (`SetEnv::backdrop`).
- The ground the characters stand on stays 3D.
- So do the buildings, rebuilt to match the real place.

### A1. Text on the signs (the user's request)
The signs are blank boards with gold blocks for letters. The user said: "the signs need text on them. The text can
be re-used from Winter Postcards #1."
- **Which signs:**
  - Plate 26: the cutter sign (Village model 15 `CutterSign`, ground(1002,455)) and the sled sign (16 `SledSign`,
    ground(285,456)).
  - Plate 24: the station sign (14 `StationSign`, ground(221,446)).
    - All three are built in `art/actors.cpp` `villageProp` case 14/15/16: posts, board, letters on bones 1–12,
      corner ornaments 13–16.
  - Plate 21: the store sign (`sets.cpp` case 21, the gold `sg.box` blocks at photo (400,436)).
    - In the original it shows one of 12 town names, picked per visit (`H(0xc39d5a17) % 12` from a 4 × 3 atlas;
      `docs/spec/scenes.md`).
- **The wording:**
  - In the original it is raster art, not code: "original fictional names in raster lettering rendered locally
    with Georgia" (its `credits/Village-Credits.txt`). Asset 152 is the 896 × 288 town-sign atlas.
  - The shallow clone has no large assets. Clone `https://github.com/BigSamYork/Winter-Postcards` in full into a
    session folder (not the repo), or run its release build and read the signs off the screen.
  - Write the names into the code as text. The user wrote the original and asked for its text.
- **The lettering:**
  - Make our own: rasterise it with DirectWrite at start-up into a small texture, or bake it in GIMP into
    `textures/`.
  - Commit no font files.
  - Map it onto the boards with a new material or texture layer. Each style gets its own finish: painted gold in
    Storybook, hand-painted in Miniature.
- **Check:**
  - Close-ups (`WP_ZOOM`) of each sign in both styles.
  - Plate 21 on several seeds, since its name changes per visit.

### A2. Downtown Trempealeau's buildings (plate 21)
The giant window wall on the left reads as a toy. Rebuild the shop fronts after the real ones. The photos in
`...\files\ref\trempealeau` are GFDL / CC BY-SA, so use them as reference only and never commit them.
- **The buildings:**
  - The 1888 Hankey Building: red brick, cream stone bands, a corner turret with a conical roof, round-arched upper
    windows.
  - The 1895 Masonic Building: dark green storefront, maroon awnings.
  - The white clapboard Trempealeau Hotel.
- **Keep these:**
  - The store sign at photo (400,436).
  - The Peek figure looking over the parapet of the low third shop (roofline ~row 470, px 902).
  - The street 4.5 m below the eye.
  - The river-and-bluffs backdrop (id 5) visible past the end of the street.
- Night, Christmas lights, snow.

### A3. Photographic backdrops for the remaining plates
Still procedural: 5 (the overlook), 2/29, 4/26, 11/25, 12, 14, 16, 17, 18, 19, 20, 24, 31. For each:
1. Find a public-domain photograph of the real place, or the nearest one.
   - Use the Commons API, filtered by licence (`LicenseShortName` must be public domain or CC0).
   - Search Commons categories and NPS, USFWS and NARA uploads; generic searches return book scans.
2. Prepare it with `tools/make_backdrops.py`: crop, width, skyline mask, and river or falls polygons if needed.
   - Add the source to `tools/fetch-backdrops.ps1`.
3. Remove the 3D far scenery the photo replaces.
4. Grade it to the plate's light: exposure, tint, saturation (day for night), sun.

Notes per plate:
- **11/25 (Banff-like avenue):** the dark mountain closing the vista is the weak part. Parks Canada photographs
  aren't public domain, so use a US mountain town or peak (NPS).
- **14 (lighthouse):** the sea is already 3D; a far shore or headland behind it would help.
- **20 (Superior):** little sky shows past the shore trees, so a backdrop would only show as a headland at the right
  edge.
- **5 (overlook):** three 3D rock masses over a black void. Keep the black night, but Zion walls by moonlight would
  match 6–9.
- **12 (open sky, elm):** the elm crown is weak (session 4 note).
- **2/29, 4/26, 17, 24 (forest plates):** the tree cards already help; the distant ridges (`k.mountains`) are the
  weak part.
- The **match-cut anchors** (`transitions.cpp`) are screen positions of presents, trees, animals and water on each
  card. If a set change moves one of those objects, tell Agent B, or re-run `wp-tool transition-batch ... matchcut`
  and check.

### A4. Remaining set work
- **Depot decorations:** Village models 36–38 are drawn by nobody yet (`actors.cpp` returns empty).
- **Snow tracks:** the cutter and sled tracks on plate 26 (`docs/spec/scenes.md` §4.10).
- **Tree cards:**
  - More variety: there are only 5 cards, from 2 photographs. Good candidates are already downloaded in
    `...\files\pd\trees`.
  - The cards cast no shadow; consider a soft blob shadow at the foot.

### Agent A is done when
- Every plate has been compared with its real place, and the signs carry their names.
- Both sheets in both styles are rendered, and the study is unchanged.
- The match-cut sheets still land on their objects.
- Evidence is under `studies/r1/s10/`, with no original plates in it.
- `SOURCES.md` is complete, and the docs are updated: ARCHITECTURE for new mechanisms, HANDOFF, CHANGELOG, PLAN.

---

## Agent B: merge the transitions, then characters and polish

### B1. Merge `session-9-transitions` into `session-9` (do this first)
1. In `C:\temp\WinterPostcards` on `session-9`, run `git merge session-9-transitions`.
2. Resolve `PLAN.md` by keeping both sides:
   - the J1–J5 checkboxes ticked and the transitions work-log entry, from the branch;
   - `session-9`'s phase I items (backdrops, tree cards, sign text), its session 9 log entry and the review notes;
   - one session 9 work-log entry that names both parts.
3. Check the rest of the merged docs:
   - The README tool table must keep both sets of rows.
   - Add the transitions to `CHANGELOG.md`'s session 9 list, plus a line in ARCHITECTURE ("One frame" and post:
     `TransitionParams`, `renderWipe`).
   - Update `docs/HANDOFF.md`'s session 9 section.
4. **Clean rebuild:** delete `out\obj`, run `build.cmd`, and confirm 0 warnings.
5. **Checks:**
   - Both 41-card sheets, compared with `studies/r1/sheet9-s0|s1`; nothing should change.
   - The study, unchanged.
   - `wp-tool transition-batch` over all transitions, spot-checked against `studies/r1/s9/transitions`.
   - `wp-tool route` on a few seeds.
   - The player windowed and full screen through several fades and an S switch.
   - `bench-wipe` for Santa and Claudia.
   - The Defender scan.
6. Commit the merge. The transitions worktree (`C:\temp\WinterPostcards-transitions`) and branch can then be
   removed (`git worktree remove`).

### B2. Transitions follow-ups
- **The wipe actors over the new backdrops:** check a wipe going into and out of plates 1, 21 and 22. The wipe pass
  binds no backdrop, which is correct, but check that the actor's lighting suits the photo plates.
- **Polar bear wipe frequency:** it came up 0 times in `route 42` (41 cards) and 3.5 % over 841 fades. That's fine
  if intended; otherwise check its weight.
- **Cost on two live cards plus a wipe (19 ms for Santa on the laptop):**
  - Consider freezing the outgoing card's shadow map and reflection after t > .6 (the review's suggestion).
  - Have the user bench on the RTX 2080.
- Tier 2 dollies and the missing animals are only to be done if the user asks.

### B3. Characters and motion
- **Claudia's hands:** still the Storybook mittens. Her realistic head is done (`art/characters.cpp` `realHead`).
  Give her hands to match, in both styles, and check them at close range on the sled hill and Superior cards, and
  in the Claudia wipe, where she is screen-sized.
- **Lantern-walk staging** (PLAN phase G): two walkers meet head-on at the left edge of plate 11 (−0.40 m).
  - Fix it in `motion/choreo.cpp`, marked `Winter Postcards 2 (3D)`, never in `upstream`.
  - Verify with `wp-tool study ... spacing`.

### B4. Release preparation (when the user asks)
- Push, open a PR, merge, build and publish the release as in session 8.
- After the release, the user submits the new `WinterPostcards.exe` to Microsoft as a false positive
  (microsoft.com/wdsi/filesubmission, "Software developer"). Signing it (SignPath Foundation) is the lasting fix.

### Agent B is done when
- The merge is committed and verified (B1).
- The follow-ups are checked or noted (B2).
- Claudia's hands and the Lantern walk are fixed and measured (B3).
- The docs are updated.

---

## After both
1. Merge `session-10-sets` and `session-10-polish`, resolving the docs by hand.
2. Run a clean rebuild, both sheets, the transition batch, the study and the player.
3. Then the release (B4), if the user asks.
4. The user runs the RTX 2080 bench:
   - `wp-tool bench 2 4 0 1920 900 4 120`, `0 1` and `15 13`, each with and without `WP_NO_TEXTURES=1`.
   - `wp-tool bench-wipe` for Santa's sled.
