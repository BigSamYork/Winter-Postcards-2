# Winter Postcards 1.4.5: scene, setting and show-clock spec

This spec is drawn from the MIT source at rev 5e056a5 (`Code\WinterJourney`, `RibbonRink`, `GlacierElves`, `macos`).
The plates are **not** MIT, so it records only geometry, timing, light and effect formulas for building original 3D sets.

Conventions:
- The active picture is **1280×600 px**, with y pointing down; UV = px/(1280,600).
- World units are metres. The camera sits at (0,eye,0), looks along −Z, has +Y up, and the ground is y=0.
- `ease(x)=smoothstep(0,1,sat(x))`, `mix(a,b,f)=a+(b−a)f`.
- `H(salt)=shuffleKey(seed^salt)`, where `shuffleKey`: `x^=x>>16;x*=0x7feb352d;x^=x>>15;x*=0x846ca68b;x^=x>>16`.

## 0. Camera
```
at(px,py,d) = ((px−640)d/f, eye+(horizon−py)d/f, −d)      ground(px,py)=at(px,py, f·eye/(py−horizon)), y=0
project(p)  = (640+p.x·f/−p.z, horizon+(eye−p.y)·f/−p.z)
```
The camera is level and uses an off-axis vertical shift, not pitch:
- hFOV = 2·atan(640/f)
- vFOV = 2·atan(300/f)
- NDC shift = (300−horizon)/300; a positive shift puts the horizon above centre.

| Lens | horizon | f px | eye m | hFOV° | shift | depth @row 600 |
|---|---|---|---|---|---|---|
| default (quiet plates, 1–3,5–10,12,14–21) | 190 | 1020 | 2.14 | 64.2 | +.37 | 5.3 |
| 4 | 275 | 1020 | 2.20 | 64.2 | +.08 | 6.9 |
| 11 | 344 | 960 | 2.03 | 67.4 | −.15 | 7.6 |
| 23 | 243 | 1000 | 2.00 | 65.2 | +.19 | 5.6 |
| 24 | 211 | 900 | **3.80** | 70.8 | +.30 | 8.8 |
| 25 | 355 | 990 | 1.60 | 65.8 | −.18 | 6.5 |
| 26 | 235 | 960 | 2.27 | 67.4 | +.22 | 6.0 |
| 28 | 153 | 930 | 1.56 | 69.1 | +.49 | 3.3 |
| 29 | 245 | 1030 | 1.96 | 63.7 | +.18 | 5.7 |
| 30 | 194 | 920 | 2.26 | 69.6 | +.35 | 5.1 |
| 31 (`village31::camera`) | 375 | 930 | 1.85 | 69.1 | −.25 | 7.7 |
| 20 *ShoreSkate* only (`superior::camera`) | 359 | 960 | 3.24 | 67.4 | −.20 | 12.9 |
| 13 Rink and 22 Glacier (own shaders) | 170 | 1050 | 2.25 | 62.7 | +.43 | 5.5 |

Lens notes:
- Plate 2 is a tighter print of the plate-29 negative. Visitors there are scaled ×0.70 and the guest mark scale is .126 (≈.33 elsewhere). The default lens therefore under-reads depth by about 2.6×; in 3D, use the 29 clearing with a ≈2.6× longer lens aimed at the cabin.
- `lensFor(22)` is the default lens, but plate 22 is rendered with the 170/1050/2.25 camera.
- Internal targets are 1920×900 (preview 640×300).

## 1. Plates (30 in rotation: 1–26, 28–31; 27 is listed as "sun" but never dealt)
`setting()` merges {2,29}→2 and {5,6,7,8,9,15}→5, which gives 24 distinct locations for the no-repeat rule.

**Keys from `sceneLighting`:**
- warm {4,11,21,25,28}; sun {16,22,23,24,26}; all others are cool/blue.
- Night (meteor-eligible): {5,14,17,19,21}.
- Continuous aurora on {2,14,17,19}; episodic aurora on 22.
- Snowfall climate: 0 on {5–9,15,18,19}, .32 on {16,22}, 1 everywhere else.
- Owl "open sky" on {1,2,12,19,20,23}, plus the special rules for 21, 26-Sled and 22-Elves.

In the table below, "Lane" is `groundLane {left,right,row,depthPx}` and "Sky" is `skyLane` (the owl row). All coordinates are pixels.

| # | Setting | Stories | Light | Sky events | Snow | Landmarks / anchors from code |
|---|---|---|---|---|---|---|
| 1 | **Yellowstone Falls** | Quiet | cool | – | 1 | Fall sheet from row ~217; plunge/mist rows 287–398. River centre x by row: 609@376, 633@410, 665@458, 660@483, 554@552, 562@600 (bends left toward the lens). Lane {54,185,577}, Sky {340,681,21} |
| 2 | **02 Blue-Hour Clearing** (Park05) | Quiet | cool, moonlit | aurora | 1 | Log cabin and spruce forest. Stump at (449,589); sapling card at (731,556), h 1.28, night grade ×(.131,.202,.342). Fire at (716,581,.23). Guest mark (724,583,.126). Lane {660,780,582}, Sky {307,748,25} |
| 3 | **03 Lantern Court** (Park06) | Quiet | cool | – | 1 | Lodge/depot with a **red door** at x 618, rows 231–259, about 25–30 m away. Snowball cameo at (636,337), heading 1.22. Lane {601,668,345} |
| 4 | **04 Cathedral Valley** (Park1) | Deer, Snowman, Nativity | **warm** | – | 1 | Two lamp-lit spruces: E (1137,568) h 1.78 and W (518,545) h 1.50, about 7.7 m away. A big spruce blocks the west edge; canyon beyond. Nativity at ground(879,542), ×.90. Snowman at ground(972,538). Front shelf (720,562). Lane {445,1220,542} |
| 5 | **Canyon at night** | Sleigh, Quiet | cool | night, meteor | 0 | Canyon and mountain backdrop. Decorated treetop at x≈335 (the sleigh climbs over it). Water is static. Sky {561,1242,85} |
| 6 | Canyon river crop | Quiet | cool | – | 0 | Print scaled .5624, offset (544.88,174.73). Campfire rig (740,500)×1. Lane {824,1160,550} |
| 7 | Canyon river crop | Quiet | cool | – | 0 | Scaled .5624, offset (544.88,382.14). No fire. Sky {616,961,23} |
| 8 | **Canyon river** (reference print) | Quiet | cool | – | 0 | Scale 1. Campfire rig (346.91,577.38)×(1.770,1.762). Lane {775,891,586} |
| 9 | Canyon river crop | Quiet | cool | – | 0 | Scaled .5624, offset (544.88,234.48). Campfire (740.01,559.71)×1. Lane {909,1114,581} |
| 10 | **10 Wreath Cabin** (Park2) | Quiet | cool | – | 1 | Log cabin with a glazed door (muntins, header, stiles), fir wreath and bow. Lane {597,719,588} |
| 11 | **11 Mountain Avenue** (Park271, Banff-like) | Santa, Gifts, Lantern | **warm** | – | 1 | Shops, streetlights, kerbs and a mountain closing the vista. Walk lanes start at x {449,534,625,738,838}, converge to x≈611 at rows 405–410, and turn at the cross street (row 591). Street-depth occluders at (129,528) and (273,511). Lane {383,870,550} |
| 12 | **Open-sky vista** (inferred) | Quiet | cool | – | 1 | Big sky (owl habitat). Sky {558,1229,82} |
| 13 | **13 Ribbon Rink** | Rink | rink lamps (§4.8) | – | 1 | Forest-pond rink with three adult skaters and two warm lamps about 14 m away |
| 14 | **Owl night** (inferred) | Owl, Quiet | cool | night, aurora, meteor | 1 | One bright light at (308,106) with a slow pulse (star, lantern or beacon). Sky {792,1234,83} |
| 15 | Canyon river, wide | Quiet | cool | – | 0 | Scaled ×(.43,.405), offset (532,312). Campfire (677.76,537.83)×(.807,.704). Lane {790,1100,561} |
| 16 | **Sunlit clearing** (inferred) | Quiet | **sun** | – | .32 | Fire at (1090,517,.26). Lane {991,1160,520} |
| 17 | **Aurora night** (inferred) | Quiet | cool | night, aurora (band a=.25), meteor | 1 | Sky {18,66,21} |
| 18 | **Snowless plate** (inferred) | Quiet | cool | – | 0 | Lane {718,854,539}, Sky {584,785,22} |
| 19 | **Desert night** (study: "Yeti appeared in the desert") | Quiet | cool | night, aurora, meteor | 0 | Open sky. Wildlife calls are deferred here. Lane {661,1227,515}, Sky {452,1227,24} |
| 20 | **20 Superior Shore** | Quiet (open water), ShoreSkate (frozen) | cool | – | 1 | Lake from horizon row 359. Skate loops: centre (2.08,−18.55) radii 7.53×2.77, and (7.55,−36.30) radii 12.58×5.51. Sky {748,1240,36} |
| 21 | **21 Driftless town** (study: "Driftless town sign") | Peek, Quiet | **warm** | night, meteor | 1 | Storefront sign (400,436), 224×96, one of 12 names per visit. Roofline at x 902 (Peek). Sky {387,1228,24} |
| 22 | **22 Glacier Alpenglow Clearing** (Lake McDonald) | Elves | moonlit override | episodic aurora | .32 | Frozen lake, snow terrace, cabins and an alpenglow mountain wall. Fir at (2.11672,0,−8.23171), h 2.64, r 1.04. Fire at (158/217,560,.43). Lane {100,1180,544}, Sky {50,1230,76} |
| 23 | **23 Arctic Shore** | Bears | sun, **back-lit** | – | 1 | Floes and an open lead across the middle, warm low sun at the horizon, near sastrugi bank with a wet rim. Lane {48,1232,494,22}, Sky {34,1246,81} |
| 24 | **24 Evergreen Station** | Express | **sun** | – | 1 | Reversed 02 forest and the 03 depot. Track along row 456 in 2.7 m rail segments. Station sign at ground(221,446). Lane {90,1190,512} |
| 25 | **25 Lantern Market** (reframed 11) | Market | **warm** | – | 1 | Packed-snow street, shops, lamps, mountain. Stall at ground(693,478); quern house with sails at ground(488,456); cast props #21 at (517,480) and (875,476). Lane {404,833,561} |
| 26 | **26 Cutter Lane** (reversed 04) | Cutter, Sled | **sun** | – | 1 | Christmas trees and canyon kept; the cliff becomes a snow terrace. Cutter sign at ground(1002,455); sled sign at ground(285,456). Lane {90,1190,524}, Sky {30,1250,109} |
| 28 | **28 Wreath Door** (from 10) | Wreath | **warm** | – | 1 | Upper door. Sill at ground(934,538); hook at row 132 directly above. Planter at lower left. Lane {784,1010,561} |
| 29 | **29 Meadow** (daylight print of 2) | Snowballs, Yeti, Bears | cool | – | 1 | Fir cards at (974,488) h 1.38 and (584,545) h 1.56; for Snowballs they sit at (1114,488) and (202,545). Court at (660,490). Fire shelves (§2.7). Lane {75,1210,489} |
| 30 | **30 Lantern Pond** | Pond | cool | – | 1 | Two children skate the rink choreography at ×0.80, offset (−.10,−.19). Reflective ice |
| 31 | **31 Lantern Village** (Chatham + Parsenn) | Village | cool (blue hour) | – | 1 | Brick cottages, timber workshop, fence, mountain shoulder, two lit spruces, wreath. Chimney pots at (1113,176) and (650,217). Window at (975,351). Meeting point ground(620,525); homes at (251,548) and (1030,498). Fire at (155,576,.29) |

**Suggested 3D sets** (consistent with the anchors above):
- **1 Yellowstone Falls:** Ochre canyon walls under snow, with a narrow plunge fall in mid-distance and a mist plume. A green-white river bends left in the foreground. Overcast/blue-hour light, open sky above the rim.
- **2 / 29 Forest clearing:** Tall spruce ring. Plate 2 is night/blue hour, with a cabin, warm windows, a stump, a sapling and aurora. Plate 29 is daylight with a wide snow apron, two foreground firs and snow shelves at about 13–16 m.
- **3 Lantern Court:** A timber lodge with a red door across a lantern-lit court.
- **4 Cathedral Valley:** Night valley with lamp-strung spruces 1.5–1.8 m tall standing in open snow and a canyon dropping behind, warmly lit.
- **5–9, 15 Canyon River:** One canyon set seen in six framings. The river flows toward the lens and turns left upstream, with a campfire on a gravel bar and snow on the rims but no falling snow. Plate 5 is the same set at night under mountains, with one decorated treetop.
- **10 / 28 Cabin and door:** Log cabin porch and glazed door with a fir wreath and red bow, snowy threshold and planter, in warm lamp light.
- **11 / 25 Mountain Avenue and Market:** Alpine resort street with two-storey shopfronts, cast-iron streetlights and a snow peak closing the vista, in warm dusk. Plate 25 turns the roadway into packed snow with a stall, a small sail-mill and stove smoke.
- **13 / 30 Rinks:** Forest-pond ice at night or blue hour with glossy reflections.
- **14 / 17 / 19 Night plates:** Aurora over snow on 14 and 17. Plate 19 is a **snowless desert** under aurora.
- **16:** Low-sun clearing with light flurries and a campfire.
- **20 Superior Shore:** Rocky Lake Superior shore, either open swell or a frozen sheet with four skaters.
- **21 Driftless Town:** Night main street with a store sign and a right-hand roofline.
- **22 Glacier:** Lake McDonald ice, an alpenglow wall, a large fir and shore cabins, lit by moonlight plus the tree lamps.
- **23 Arctic Shore:** Pack ice with a dark lead and the sun low at the rear right; bears walk 7–30 m away.
- **24 Evergreen Station:** Spruce forest with a log depot and a straight track about 12–14 m out.
- **26 Cutter Lane:** Mirrored Cathedral trees and canyon above a snow terrace. The cutter road runs about 9–10 m out; the sled run descends from upper left to lower right.
- **31 Lantern Village:** Blue-hour brick cottages, workshop, wind-blown chimney smoke and lit windows.

## 2. Deck, route, clock
### 2.1 The 41 cards (23 story cards + 18 quiet cards; the quiet title is "Winter postcard")

| Enum | Story | Plate | Title |
|---|---|---|---|
| 1 | Bears | 23 **and** 29 | Polar night |
| 2 | Deer | 4 | Reindeer crossing |
| 3 | Snowballs | 29 | Snowball meadow |
| 4 | Yeti | 29 | Mountain visitor |
| 5 | Santa | 11 | Santa's walk |
| 6 | Sleigh | 5 | Santa's flight |
| 7 | Market | 25 | Peppermint market |
| 8 | Wreath | 28 | A wreath for the door |
| 9 | Express | 24 | Evergreen Express |
| 10 | Cutter | 26 | Horse-drawn cutter |
| 11 | Sled | 26 | Sledding hill |
| 12 | Nativity | 4 | A quiet Nativity |
| 13 | Owl | 14 | Snowy owl |
| 14 | Snowman | 4 | Wishing tree snowman |
| 15 | Rink | 13 | Ribbon Rink |
| 16 | Elves | 22 | Glacier Elves |
| 17 | Lantern | 11 | Lantern walk |
| 18 | Peek | 21 | Rooftop visitor |
| 19 | Gifts | 11 | The parcel courier |
| 20 | Pond | 30 | Lantern pond |
| 21 | Village | 31 | Lantern Village |
| 22 | ShoreSkate | 20 | Skating on Superior Shore |

Quiet cards use plates 1, 2, 3, 5, 6, 7, 8, 9, 10, 12, 14, 15, 16, 17, 18, 19, 20, 21.

### 2.2 Shuffle
- Round r uses `mt19937(shuffleKey(key^r))`, where `key` is the 32-bit show seed (BCryptGenRandom / arc4random).
- `std::shuffle` repeats until no adjacent cards share a `setting()` **and** the first card dealt (`deck.back()`) differs from the previous card's setting.
- In round 0, (Bears, 23) is forced to be dealt first, so every show opens on *Polar night* at Arctic Shore.
- Card seed = `shuffleKey(key+(++index)·0x9e3779b9)`.
- Every card appears exactly once per round. A four-hour check expects >115 visits, all 23 stories and all 30 plates.

### 2.3 Hold (`hold()`), first match wins
1. **Elves:** `holdAge+max(0, 339.65−clock)`, where `elfFarewell=showTime(176.65)+30=309.65+30`. This ignores the user hold.
2. User fixed hold N∈{10..90}: N s.
3. User "0": `60+seed%61` s.
4. Plate 21 with an owl: 26 s.
5. Original timing:

   | Story | Hold (s) |
   |---|---|
   | Quiet | `19+seed%19` |
   | Peek | 12 |
   | Sleigh | 41 |
   | Rink | `76+seed%19` |
   | Village | `70+seed%11` |
   | All others | `48+seed%32` |

Start clocks:
- Normal cards start at 0.
- **Rink** starts at `seed%125`.
- **Elves** resumes at `elfBookmark` (the clock when the last Elves card was cut early). Its seed is `shuffleKey(key^0xf1a2d4cb^elfPlot)`; `elfPlot++` and the bookmark resets only after a finished farewell.

### 2.4 Cue, fade, cut, finish
- `fadeSeconds=3.2`.
- `tick(dt)`: `weather+=dt`. If the hold is reached, `cue()`. While fading, both postcard clocks advance and `phase+=dt`; at 3.2, `finish()`.
- `cue()`: does nothing if already fading. Otherwise takes the next card; if its setting equals the current one (a guard), takes one more. Then `phase=0`, `fading=true`.
- `finish()`: saves the Elves bookmark, sets `now=incoming`, `holdAge=0`, then calls `dispatchCalls()`.
- `cut()`: `cue()` if not fading, then `finish()` immediately.
- A hold change does not alter `phase`, and repeating a cue does not restart the fade.
- **Blend:** `lerp(outgoingFinal, incomingFinal, ease(phase/3.2))` after each card's own atmosphere pass. There is no camera move and no black frame.

### 2.5 Controls, window, garage, saved hold
| Key | Action |
|---|---|
| Right / Space | Fade (Space does **not** pause in this build) |
| N / PgDn | Cut |
| P / Pause | Pause; the wall clock and the weather clock stop |
| B / Y | Bear / Yeti call (§2.6) |
| A | Original timing |
| 1–9 (also numpad) | Hold of 10–90 s |
| 0 | Hold of 60–120 s |
| G | Garage framing |
| Esc / Alt-F4 | Exit |

- Key auto-repeat is ignored.
- Hold labels shown for 3 s: "Scene hold: original timing", "Scene hold: 60-120 seconds", "Scene hold: N seconds".
- **Saved hold:** `HKCU\Software\Christmas Lantern II`, DWORD `SceneHold` (0,10..90). `A` deletes it, and an invalid value is a startup error. Mac uses NSUserDefaults suite `com.github.BigSamYork.WinterPostcards`, key `holdSeconds`.
- **Command line:**
  - `/w`: window, client rect (60,60)–(1060,529)
  - `/s` or `.scr`: saver
  - `/show`: default
  - `/garage`: show with garage framing
  - `/c`: about box
  - `/p hwnd`: 640×300 preview
  - `/study dir`: validation renders
- Show mode is borderless and topmost on the cursor's monitor, hides the cursor and keeps the display awake.
- The saver exits on mouse movement over 5 px after 1 s, a click, the wheel, deactivation, or any non-show key.
- **Garage framing:** `s=min(W/1280, H/(g?800:600))`. The picture is 1280s×600s at x `(W−1280s)/2` and y `(H−(g?800:600)s)/2+(g?200s:0)`, with black elsewhere. On a 1280×800 projector this gives 200 black rows on top.
- **Mac:** full screen by default, `--window`, `--garage`, Ctrl-Cmd-F, and the same keys.

### 2.6 Bear and Yeti calls (`trailSeconds=40`)
On B/Y when not fading, let `elapsed=clock−arrivalStart`:
- **Already coming:** if the card's scheduled guest is already that animal, it is not yet started by a call, `elapsed≥0`, and either `elapsed<40` or (Y on plate 4, or on 29 when the story is not Snowballs), only the label "Polar bears on the trail" / "Yeti on the trail" is shown.
- **Otherwise:** the call becomes pending and `dispatchCalls()` runs. The label is "Wildlife requested for the next snowy trail" while pending, otherwise the animal label. Labels last 3 s.

`dispatchCalls()` (on each call and each `finish`):
1. Skip if fading or `hold−holdAge<1.5`.
2. A Bears or Yeti story card clears its own pending flag.
3. If the card's guest is Cutter or Sled, keep the request pending.
4. `woodland={2,4,26,29}`.
5. **Bear:** requires story ≠ Nativity, plate ∈ woodland∪{23}, and guest ≠ Nativity. Then `bearStart=clock` (unless a bear trail started less than 40 s ago).
6. **Yeti:** requires a woodland plate. `decorated = plate 4 || (29 && story≠Snowballs)`. If story≠Yeti and (`yetiStart<0`, or not decorated and the last trail is ≥40 s old), set `yetiStart=clock`. The pending flag always clears.

Additional rules:
- Bears and reindeer never appear in either manger scene.
- A Yeti on 4 or 29 seats a star on each fir card; the stars persist until the card ends.

### 2.7 Guests, campfires and arrival (`visits(s)`)
Salts: `ticket=H(0x379df781)`, `place=H(0x79e23b5d)`, `sky=H(0x83ed2781)`.

Rules are checked in order; "Stop" ends the evaluation.
1. **26 with Sled:** fire at (90,420,.20) if `place%8<3`; owl if `(sky&3)==0`. Stop.
2. **21:** owl if `(sky&3)==0`. Stop.
3. **Elves:** with `roll=H(0xb4f30621)`, on plate 22 if `roll%8<3`, fire at (roll&256 ? 158 : 217, 560, .43). Stop.
4. **4 with Deer:** the guest is the Yeti. Stop.
5. **Rink, Sleigh, Peek:** no guests.
6. **Campfire** if `place%100<38`, with `left=place&256`:
   - Plate 29: `a=((place>>9)&1023)/1023`, `b=(place>>22)/1023`. Left: x=mix(166,275,a), y=mix(388,397,b). Right: x=mix(647,712,a), y=mix(370,384,b). Scale `.39(y−245)/211`.
   - Plate 2: (716,581,.23).
   - Plate 26: (643,425,.29).
   - Plate 4 (Snowman only): (555,546,.31).
   - Plate 16: (1090,517,.26).
   - Plate 31 (Village only): (155,576,.29).
7. **Owl:** open plate, `sky%13==0` (≈7.7%), story≠Owl.
8. **Guest pool** if `ticket%100<54`, chosen uniformly by `shuffleKey(ticket)%n`:
   - Plates {2,29,26,4}: +Deer and Bears unless story ∈ {Deer, Bears, Nativity}; +Yeti unless story=Yeti.
   - Plates {29,26} or 4-Snowman: +Elves.
   - Plates {29,26,2} unless story ∈ {Bears, Deer}: +Nativity.
   - 24-Express or 29-Snowballs: +Cutter and Sled.
   - On plate 2, a guest cancels the fire.

**Arrival and staging:**
- `arrivalStart=3.5+(H(0x462ac55)%43)·0.1`, i.e. 3.5–7.7 s. The guest clock is `time−arrivalStart`.
- **Stage marks (px, scale):**
  - Plate 2: (724,583,.126)
  - Plate 4: (624,519,.32)
  - Plate 26: Elves (810,418,.41), other guests (673,414,.33)
  - Default: Elves (370,407,.35), other guests (947,424,.31)
- Guest Nativity is the plate-4 Nativity (origin ground(879,542) under the plate-4 lens), scaled onto the mark. Guest Elves are the Glacier crew and tree, at `workTime=min(showTime(161), t+seed%15)`.
- **Cutter/Sled pass** (plates 24 and 29): row `(24?496:435)+key%5`, scale .79/.59, ±X direction from `key&16`. Horse speed 1.18 m/s, walker 1.04 m/s; the pass happens once.
- **Animal crossings:**
  - Plate 2: row 575 (passes in front of the stump at x 449).
  - Plate 4: row 530 (enters east, U-turns at x 700, exits east).
  - Plate 23: row 490.
  - Plate 26: row 454.
  - Plate 29: circuit round both firs.
  - Progress follows `u=(t+.31 sin(.58t+…))/31.5`.

**Snowball cameos** (each 25% when `hash%4==0`): Snowman-4 at (720,562); Cutter-26 at (272,420,×.51); Quiet-3 at (636,337). On Village-31 a yard game starts at 55 s.

### 2.8 Owl
- **Open-sky crossing:** 16 s. Side from `seed&1`. x=640±(2t/16−1)·760 at a depth of 24 m on the sky row.
  - Wing cycle 5.7 s: flapping climb for 3.15 s, then glide. Flap rate 2.18 Hz.
  - Scale: .36 if row<30, .44 if the lane is under 200 px wide, else .79.
- **Plate 21:** 24 s flight.
  1. Enters from x −145.
  2. Orbits from 5.4 s with period 14.4 s, radius 3.65–4.0 m, centre x 856–896 px, depth 27 m, row 59, bank up to .31.
  3. Exits toward x 1425.
- **Owl story (14):** continuous orbit with period 25–27 s.
- **Glacier:** a ⅓ chance of a 16 s pass starting at `showTime(187)+H(771)%4`.

## 3. Lighting (`sceneLighting`)
```
dir = unit( p==23 ? (.84,.46,−.55) : warm ? (−.58,.78,.26) : sun ? (−.72,.54,.48) : (−.62,.68,.53) )  // toward key
intensity = warm 1.25 | sun 1.10 | cool .94
radiance  = warm (1.28,.83,.55) | sun (1.04,.93,.79) | cool (1.04,.99,1.16);   fill = warm .78 | else .93
plate 22: intensity .43, radiance (.73,.83,1.15), fill .51
```
Key elevations: cool ≈43° from the front-left, warm ≈51° from the front-left, sun ≈33° from the front-left. Plate 23 is ≈27° from the **rear-right** (back light).

Constant buffer contents:
- `lens=(f,horizon,eye,Peek)`
- `print=(H(0xc39d5a17)%12 sign tile, ShoreSkate)`
- `hearth=(fireX,fireY,fireScale,(seed%223)·.083)`
- `site=(plate, fmod(t,12000), (seed%991)·.071, Cutter 1 / Sled 2, or the crossfade factor during the blend)`

Actor shading:
```
ambient = mix((.43,.49,.64),(.70,.73,.80), sat(.45n.y+.55))·fill
lit = albedo·(ambient + radiance·intensity·wrap(n,L,w))   wrap=sat((n·L+w)/(1+w)); w skin .29, knit .23, else .12
spec = radiance·k·(n·h)^(24|60); k metal .72, glass .37, else .02–.09
```
- **Bear fur:** fill `mix((.29,.33,.40),(.68,.69,.74),.49+.51n.y)·fill`. Key `mix((.99,.95,.89),radiance,.65)·intensity·(.075+.56·smoothstep(−.3,1,n·L))`, plus rim .055.
- **Planar shadows** follow the key: `xz −= y·key.xz/max(.28,key.y)`. Composite `photo *= 1−mask.g·coverage·(.37,.32,.27)` with a soft radius of 2.6+3·height px.
- **Prop bulbs (mat 6):** `.71+.24 sin(.93w+φ)+.10 sin(2.81w−φ)+.30 cos⁹(1.70w+φ)`.

### 3.1 Weather clock
`evening` = all unpaused seconds since launch; it does **not** reset at scene changes.
```
slot=floor(evening/72); f=ease(frac);  density(k)={0,.13,.33,.61,.95,.43}[shuffleKey(k+key)%6]
snow = mix(density(slot),density(slot+1),f)·climate(plate)
```
### 3.2 Aurora strength
- Plates {2,14,17,19}: `.77+.22 sin(.081·evening)` (period 77.6 s).
- **Plate 22 episodes:**
  - Timing: `ep=floor(t/46)`, `τ=t−46ep`, `k=shuffleKey(seed^ep·0x987b5a13)`. Start `(k>>6)%9` s; duration `21+(k>>16)%10` s.
  - Gate: `ease((τ−start)/4.4)·(1−ease((τ−start−dur)/4.8))`, set to 0 when `k%5==0`.
  - Strength: gate × `(.67+.23 sin(.37·evening)+.10 sin(1.58·evening))`.

### 3.3 Meteor
On night plates when `seed%3==0`: `w=(t−(9+seed%8))/0.96`. One 0.96 s streak, starting 9–16 s into the card.

## 4. Effects
Pass order:
1. Mirrored actors at ½ resolution (reflective stories only).
2. Shadow buffer at ½ resolution.
3. Actors with MSAA.
4. `stageComposite` (plate, water, fire, tracks, shadow, reflection, actors).
5. `atmospherePS` (lamps, canyon fire, village air, aurora, meteor, snow).

Rink and Elves cards use their own renderer for steps 1–4.

Plate mask channels:
- r: foreground.
- g: snow ground (receives shadows and tracks).
- b: water/ice.
- a: sky (aurora, meteor, Peek hold-out).

### 4.1 Snowfall (screen-space; rebuild as 3D particles at a matching density)
| Cell px | Layer | Weight | Fall | Drift |
|---|---|---|---|---|
| 30 | .41 | .30 | ≈9.5 px/s | 1.7 px/s |
| 57 | 1.03 | .47 | ≈25 px/s | 5.7 px/s |
| 97 | 1.85 | .60 | ≈60 px/s | 13 px/s |

- Each layer also sways by `+.14 sin(.31t+layer)` cells.
- A flake is present when `hash<.16+.72·snow`. Radius `(.44+.72L)(.58+.65h)` px with a .65 px soft edge and y×.75.
- Flakes blend to (.80,.84,.90) by `sat(a·snow)`.
- **Close crystals:** 146 px cells, present when `hash<.27·snow`. They drift `(16t+10 sin .34t, 69t)` px. Each is a six-armed dendrite (r 6.3–12.4 px, side twigs at .34r and .6r), tumbling and foreshortened by `|cos .78t|`. Colour (.83,.88,.95)·smoothstep(.14,.64,snow).
- Snow draws **over** the actors.

### 4.2 Aurora (multiplied by `mask.a·strength·(1−actorCover)`)
```
a = A + .103 sin(5.8x+.087t+site.z) + .048 sin(13.5x−.106t)      A = .175 (22) | .25 (17) | .33
rayX = x+.041(v−a)sin(6x+.09t)
ray = .50+.23 sin(97rayX+5.3 sin(17x+.2t))+.16 sin(183rayX+3 sin(39x−.3t))+.10 sin(326rayX+.48t)
curtain = exp(−|v−a|·(v>a?49:12))·(.34+.76ray)·(.69+.31 sin(7x−.42t))
veil = exp(−24|v−(a−.11−.048 sin(12x+.13t))|)·(.35+.25 cos(69x−.47t))
hue = mix((.031,.43,.151),(.20,.078,.38), sat(.08+.25 sin(3x+.093t)+3.9(a−v)))
add hue·curtain + (.030,.118,.122)·veil
```
The result is a green curtain with a sharp lower edge, rays rising into violet, and a teal veil 0.11 UV higher.

### 4.3 Meteor
The head travels from (1090,48) to (610,187). Trail ≤85 px. Colour (.61,.75,.92)·exp(−.43d²)·exp(−.045·along)·sin(πw)·mask.a.

### 4.4 Plate lamps (emit map: r energy, g sparkle, b·17 = circuit id + sparkle phase; lamp colour = plate RGB)
```
phase=2.39996·circuit+site.z; sp=2π·frac(17b)+phase; pulse=cos¹³(t(1.75+.37frac(.618c))+sp)
strength=.72+.40 sin(.86t+phase)+.13 sin(2.15t+sp)+.65 pulse
base += lamp·sat(.89r+.37g)·(strength−1) + (.69lamp+(.20,.13,.055))·g·.19·pulse + r(.13+.12lamp)·cos²⁴(t(1.13+.44frac(.38c))+3.1sp)
```
Plate 14 beacon at (308,106) (radius ≈26 px): `strength=.58+1.07 cos⁷(.93t)`, a 6.8 s cycle.

### 4.5 Water
- **Generic ripple** (mask.b, except plates 1, 5–9, 13, 15, 20, 30): `x += .94px·sin(1.13t+331v+1.5 sin 29u)`; `y += .33px·cos(.79t+36u+211v)`.
- **Canyon river (6–9, 15):** advection in river-plane space, in plate-8 pixels.
  - Geometry: `z=max(80,y−95)`, `centre=160+4.48(y−238)+.128·max(241−y,0)²`, `plane=(175·(x−centre)/z, 225 ln(z/170))`.
  - Broad waves scroll `−t(.58,3.18)`; short waves scroll `−t(−.72,5.1)`.
  - Two transport samples cross-fade at rate `.52t`, with speed ∝ z.
  - Luminance gain `exp2(.70broad+.39fine)`. No foam.
- **Yellowstone (1):** a seamless 32 s loop in which every layer moves whole 256-texel tiles.
  - Sheet descent `sqrt(1+.042(y−217))−1`; the fall moves 2 px per ⅛ s.
  - Plume rows 287–398.
  - River speed `9+.096(y−375)` px/s along the bend tangent.
  - Foam tint (.031,.048,.057).
- **Superior, open water:** `d=y−359`, `plane=((x−640)·105/(85+d), 145 ln(1+d/62))`.
  - Swell `t(−2.2,3.8)`; capillaries `t(3.6,6.1)`.
  - Reflection bend up to (12,4.5) px; sheen ×(.06+.31·persp).
- **Superior, frozen (ShoreSkate):** a sheet texture covers the lake. Shadows land only on the sheet, and `mask.b=.59·sheet.a` (still reflection, no ripple).

### 4.6 Reflections
- **Reflective stories:** Bears, Deer, Pond and ShoreSkate. Actors are mirrored at y→−y.
- `mirror=.23·mask.b`; `photo=photo(1−mirror·a)+refl·mirror·(.78,.86,.95)`.
- Offset `(1.65 sin(855v+t), 1.1)` px (x=0 on frozen Superior).

### 4.7 Fire (`fire.hlsli`)
The reference is the 06 print: pit (740,558), flame base row 530, `x=px−740`, `h=530−py`.
```
flicker=.53 sin(7.17t+.35 sin1.37t)+.30 sin(10.83t+1.3)+.17 sin16.7t ; lobe=.55 sin(3.21t+.023x)+.45 sin(5.86t−.043x)
glow pool ellipse 116×44 px: src += spill²·(.65flicker+.35lobe)·(src·(.30,.20,.07)+(.029,.008,.0014))
```
**Five flame sheets:**

| Root x | Half-width (px) | Reach (px) |
|---|---|---|
| −2 | 21 | 103+12·tip, where tip=sin 3.69t+.55 sin(6.42t+1.4) |
| −23 | 13 | 68+13 sin(4.31t+.6) |
| 20 | 15 | 77+12 sin(3.35t+1.7) |
| −40 | 9 | 43+8 sin 4.83t |
| 38 | 10 | 46+9 sin(4.15t+1) |

- Lean `1.8+4.2 sin1.51t+3.4 sin2.31t`. Noise rises at 45 px/s; width tapers by (1−.98u); necks and folds stay translucent.
- Colour by heat: ember (.83,.112,.012) → orange (1,.51,.059) → yellow (1,.91,.53) → core (1,.961,.76).
- Aura (.18,.039,.0034). Two sparks at .56 Hz and .37 Hz rise ~122 px, colour (.96,.36,.039).

**Portable pit:** `p=(px−hearth.xy)/scale+(740,558)`.
- Photo logs (244×100) with brightness ×(.72+.11 sin(5.7t+φ)).
- Snow darkening `1−.30exp(−2.6r²)` over 115×33 px.
- Warm pool (.12,.047,.006).

**Physical size from the lens:**

| Plate(s) | Pit width | Flame height | Distance |
|---|---|---|---|
| 29 | 0.88 m (constant) | 0.42 m | 13–16 m |
| 26 | 0.85 m | – | 11.5 m |
| 4, 22, 31 | ≈0.6 m | – | 6–8.5 m |
| 16 | 0.42 m | – | – |

Build it as a ~0.8 m stone-ringed log pit with 0.4–0.6 m flames.

**Canyon campfires (6, 8, 9, 15):** always lit at the §1 rigs, with clock `t+.413·plate`.

### 4.8 Ribbon Rink (13)
- Lamp A at (−3.9,3.14,−14.3): colour (1.72,1.03,.52)·clamp(35/(6+d²),.40,1.50).
- Lamp B at (2.04,2.60,−14.5): colour (1.00,.72,.48)·clamp(28/(6+d²),.42,1.45).
- Fill at (−3.8,3.4,−3): colour (.73,.66,.65).
- Ambient mix((.40,.40,.75),(.34,.41,.64)).
- Haze toward (.29,.24,.29), 1.1–1.5%.
- Shadows are projected from lamp A.
- **Ice:**
  - Reflection factor `ice(.23−.065grain)`, tint (.83,.88,.98).
  - 9-tap blur; roughness `1.6+3sat((v−.48)2.5)`.
  - Groove displacement comes from the photo luminance gradient.
  - Blade contacts darken the ice by .39.

### 4.9 Glacier (22)
- **Base light:** sun (−.83,.80,.40) with colour (1.22,.84,.50); ambient mix((.52,.61,.79),(.68,.75,.82)).
- **Combined show light:** `lit·(.32,.39,.54) + albedo·(.40,.20,.061)·lamps·exp(−1.48r)`. Here r = distance to the tree and `lamps=smoothstep(5.9,82,clock)`, i.e. moonlight plus the warm tree glow.
- Shadows shear `x+=.96y`, `z−=.39y`. Needle wind amplitude 4.3 mm.
- **Tree lamps:** warm (1.5,.51,.10)…(1.65,1.05,.44) × glint `.77+.28 sin(.97t+2c)+.08 sin(3.03t+c)+.34cos⁹(1.43t−c)`.
- **Farewell show:** after 309.65 s, the lamps chase between jewel red (1.7,.067,.018) and green (.09,1.10,.28) via `smoothstep(−.32,.37,sin(3.3t−.85c)+.43 sin(1.65t+.47c))`, faded in over 1.75 s.
- The cycle is 321 s, and the render clamps at `cycle−2.03`.
- The finished tree has 202 lamps, glass ornaments, ribbon, candy canes and bells.
- A Yeti topper enters from (6.24,0,−8.97) and seats the crown star.

### 4.10 Snow tracks (decals on mask.g; rebuild as deformable snow)
- **Plate 26 only:**
  - Cutter: rows 472–520 (fore hooves, hind hooves, runners), lap 17.8123 s.
  - Sled: rows 440–552 (slat bed, shoes), lap 10.8 s.
  - Relief: depth `.36+.64·exp2(−age/7.5)`, rim `.36+.64·exp2(−age/15)`; the .36 floor is permanent.
  - Shading: depression `−photo(.43,.39,.34)·r.x−photo(.22,.19,.15)·r.y`; raised rim `(photo+.16)(.48,.45,.40)`.
- **Yeti feet:** heel, ball, arch and five toe pads, about .34×.52 m, shaded from the upper-left key.
- **Snowball children's boots:** heel and toe ellipses about .04×.06 m, packed ×(.36,.30,.24) with a rim of .12; at most 64 stamps.
- **Sled hill:** runner bed .25 m half-width, skeg at .185, lip at .285, plus boot pads.

### 4.11 Santa's sleigh (Sleigh, plate 5)
```
x=fmod(t,45)·40−270 px  (−270→1530; hold 41 s)   u=(x+270)/1800   clear=exp(−((x−335)/275)⁴)
anchor = cam.at(x, mix(164,78,clear)+3 sin 9u, 36 m)
```
- World path: y ≈3.06 m, rising to 6.1 m over the decorated treetop/mountain at world x ≈−10.8 m. The pass spans x −32→+31 m at z −36.
- Sleigh prop at the anchor; Santa at anchor+(.11,.58,0), ×.83.
- **Six reindeer** (×.66) in three ranks at anchor+(2.04+1.90·rank±.20, .11·rank−.56+.067 sin wing, ±.58). Wing rate 1.13 Hz.
- No shadows. The team draws **over** the mountain photo (no sky stencil).

### 4.12 Other environment animation
- **Plate 31 chimneys:**
  - Pot (1113,176): length 69 px, wind 23.
  - Pot (650,217): length 48 px, wind 15.
  - Width `1.7+8.2h`; centre `pot.x+wind·h²+(1+6h)h·sin(.76(.89t−11.1h+o)+o)`; colour (.49,.49,.53) at ≤25%.
- **Plate 31 window:** panes at (975,351)+[0–25] and [34–57], 46 px tall. A shadow sweeps −14→73 px during the first 31% of each 23 s cycle, up to 27% dark.
- **Smoke:**
  - Locomotive: 16 puffs, 2.75 s, rising .94 m/s, size .28→.94 m.
  - Plate-24 smoke is dark grey: `mix((.060,.058,.059),(.006,.005,.006),density)`.
  - Market stove: 6 puffs, 2.8 s, rising .43 m/s, α .33.
- **Market:** sails at `.84t+.28 sin .32t`; millstone at −2.5× that rate.
- **Express:** 1.56 m/s, wrapping every `2·edge+25.4` m; locomotive, tender and two coaches, each coach with one waving passenger.
- **Plate 21:** the sign is tile `H(0xc39d5a17)%12` from a 4×3 atlas, fixed per visit.
- **Peek:** cast id 8, ×.62, depth 10 m, x 902. Rises 43 px from row 488 over 2–3.5 s and sinks over 7.1–8.4 s, clipped by the sky mask (behind the roofline).

### 4.13 Grade and output
- There is **no vignette, bloom or global grade** in the code. Mood is baked into each plate, and actors match it through `radiance`/`fill`.
- Linear compositing into sRGB targets. Actor edges get a 5-tap soft filter (.52+4×.12) to match the plate's lens softness.
- The 3D rebuild should set per-setting exposure and white balance from §3 and the moods in §1.

## 5. Titles
- Initial caption: **"Christmas Lantern II - Winter Postcards"** (the RC string table and FileDescription match; version 1.4.5).
- Live title (in `/w` only): `"Christmas Lantern II - "+title(story) + (fading?" (crossfading)":"") + (label<3 s?" - "+label:"") + (paused?" (paused)":"")`.
- Labels:
  - "Polar bears on the trail"
  - "Yeti on the trail"
  - "Wildlife requested for the next snowy trail"
  - "Scene hold: original timing"
  - "Scene hold: 60-120 seconds"
  - "Scene hold: N seconds"
- Mac: the window starts as "Winter Postcards", then shows `status()` (the same string).
- About box: "Winter Postcards 1.4.5 | Christmas Lantern II" followed by the key list.
