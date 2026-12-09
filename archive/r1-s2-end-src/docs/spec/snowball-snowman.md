# Motion spec — Snowball fights, Snowman building, Lantern Village (31), Snow tracks

Source: Winter Postcards 1.4.5 (MIT). Files: `Cast/snowball_game.hpp`, `Cast/cast.hpp`,
`Cast/check_snowball_*.cpp`, `Tracks/snowball.hpp|.hlsli`, `NorthVillage/build_snowman.hpp`,
`builder_motion.inl`, `village31.hpp|.hlsli`, `check_builders.cpp`, `journey.hpp`, `route.hpp`.
Everything is a **pure function of (seed, time)** — no state is integrated, so seeking is exact.

## 0. Conventions and helpers

* Camera at origin, looking −z, +y up, ground y=0. `Camera{horizon,focal,eye}`;
  `at(px,py,d) = ((px−640)d/f, eye+(horizon−py)d/f, −d)`;
  `ground(px,py)` = `at(px,py, f·eye/(py−horizon))` with y=0;
  `project(p) = (640+p.x·f/−p.z, horizon+(eye−p.y)·f/−p.z)`. Picture 1280×600.
* Yaw: `yawTo(d)=atan2(d.x,d.z)`; yaw 0 faces +z (toward camera). `ry(a)` maps
  local x→(cos a,0,−sin a), z→(sin a,0,cos a). Rig local +x = the actor's left; hand/foot index
  `h=0` is the +x (left) limb, `side = h?−1:+1`.
* `sat(x)=clamp(x,0,1)`, `ease(x)=sat(x)²(3−2sat(x))` (smoothstep), `mix(a,b,f)=a+(b−a)f`,
  `curve(t,a,b)=ease((t−a)/(b−a))`, `envelope(t,a,b,c,d)=curve(t,a,b)·(1−curve(t,c,d))`
  (in over a→b, out over c→d), `fraction(x)=x−floor(x)`, `byte01(h,s)=((h>>s)&255)/255`.
* `hash(x)`: `x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b; x^=x>>16` (uint32).
* `rampIntegral(t,D)`: 0 if t≤0; `t−D/2` if t≥D; else `D·u³(1−u/2)`, u=t/D.
* Model IDs: 0,1 = the two children (snowball players **and** the snowman builders);
  5 = parcel child, 6 = north lantern adult, 7 = Claudia; prop 9 = snowball, 18 = powder puff,
  30 = buildable snowman (6 bones), 14 = Wishing-tree snowman, 10 = brass lantern, 16 = parcel.
* Skeleton joints (bind, metres): 0 pelvis/root, 1 chest, 2 neck/head, 3‑5 left hip/knee/ankle,
  6‑8 left shoulder/elbow/wrist, 9‑11 right leg, 12‑14 right arm, 15‑16 head accessories,
  17‑18 sole contact points. Child 0 head joint y=1.066 m, hip y≈0.612; child 1 head 1.153 m,
  hip ≈0.668 (child 1 is taller). Posed hat‑to‑sole height of both rigs ≈ **1.28 m**.
* Rig pose call `begin(leftSole,rightSole,squat,lean,twist,look,nod,sway)`:
  pelvis = `ry(.32 twist)·rz(.022 sway)·rx(.25 lean)`; chest = `ry(twist)·rx(lean)·rz(.017 sway)`;
  head = `ry(look)·rx(nod)`; root = `(.014 sway, hipY−soleY−squat, −.12 squat)` lowered as needed by
  2‑bone leg IK (leg length ×.996). Arms are 2‑bone IK to a palm target (`palm(h,target)`),
  pole `(±.63,−.86,−.44)`; hand contact = wrist + .034·headY along forearm.
  `rest(h,swing) = shoulder + (±.055, −.224·headY, .115+swing)`.

## 1. The five courts

`exchange = 4.5 s` per throw slot, `ballSize = .85`, `gravity = 9.81` (scaled by court `size`).

| # | Name | Story / plate (title) | Lens `{horizon,focal,eye}` | Anchor px | Court `size` | inset | heading | When |
|---|---|---|---|---|---|---|---|---|
| 1 | **Snowball meadow** | Snowballs / 29 | {245,1030,1.96} | (660,490) | 1.0 | 0 | 0 | always on this card |
| 2 | **Wishing-tree shelf** (front shelf) | Snowman / 4 | {275,1020,2.20} | (720,562) | 254/287 = **0.885** | .46 | 0 | cameo, 25 % of visits |
| 3 | **Cutter field** | Cutter / 26 | {235,960,2.27} | (272,420) | **0.51** | 0 | 0 | cameo, 25 % |
| 4 | **Lantern Court** (red door) | Quiet / 3 | {190,1020,2.14} (default) | (636,337) | from door: **≈0.3185** | 0 | **1.22 rad** | cameo, 25 % |
| 5 | **Brick yard** (Lantern Village finale) | Village / 31 | {375,930,1.85} = `village31::camera` | snowman origin (916,562) | 1.0, `yard` | — | 0 | t ≥ 55 s |

* "Lantern Court" = Quiet/plate 3 (README 1.4.2 "door-height snowball players"; code comment: red door
  rows 231–259 at x 618). Card hold times: Snowballs/Snowman/Cutter `48+seed%32` s, Quiet `19+seed%19` s.
* Court centre = `cam.ground(px,py)`. Lantern Court size solves the photo: the red door spans
  28 px, so `size = doorPixels·(−ground.z)/(focal·1.28)`.
* Brick yard: `origin = ground(916,562) = (2.730,0,−9.201)`; pitch centre
  `origin + (−2.33,0,.81) = (0.40,0,−8.391)` (px ≈ 684,580).
* Cameo invite: `hash(seed ^ plate·0x9e3779b9) % 4 == 0` and matching story/plate.
* Game clock: meadow `time`; cameos `time + .25·(seed%46)` (0…11.25 s pre-roll);
  brick yard `time − 55`. `key = hash(seed ^ 0xd1b54a35)` for every court.
* World point of a local court coordinate: `place(L) = centre + ry(heading)(L·size)`; actor yaw
  gets `+heading`; rig scale = `size`.

### Sides, facing, extents (court-local metres before `×size`)

Child k's side: meadow/cameos `side_k = ((key^k)&1) ? +1 : −1` (always opposite);
yard `side_0 = −1`, `side_1 = +1`.
Resting yaw: `yaw = −side·(1.42 + .11·(p.z·side))` ≈ ±81° → each child faces the other across x.

Roam (wandering) position, `u = fraction(phase + t/loop)`:
```
in   = envelope(u,.01,.25,.38,.73)
hook = envelope(u,.035,.22,.26,.46) − envelope(u,.48,.67,.72,.97)
normal : ( side·(1.69 − .75·in − inset·(1−in)), 0, side·(.15 + (.34+.08k)·hook) )
shelf  : ( same x , 0, side<0 ? .255 − .027·hook : .068·hook )        // plate 4
yard   : ( side·(k ? 1.03−.19·in : 1.17−.30·in), 0, side·(.08+.16·hook) )
```
So x ∈ ±[0.94, 1.69] (shelf ±[0.94,1.23]), yard child0 x∈[−1.17,−0.87], child1 x∈[0.84,1.03].

Computed world extents (roam box corners):

| Court | Child at −x side | Child at +x side |
|---|---|---|
| Meadow 29 | x −1.53…−0.78, z −7.97…−8.81 (px 442–549, rows 474–498) | x 1.10…1.85, z −7.67…−8.51 (px 773–888) |
| Shelf 4 | x −0.48…−0.22, z ≈ −7.6 (px 576–611, row 570) | x 1.45…1.70, z ≈ −7.8 (px 827–864, row 562) |
| Cutter 26 | x −5.38…−4.99, z ≈ −11.6…−12.1 (px 197–243, row ≈420) | x −4.04…−3.65 (px 303–346) |
| Lantern Court 3 | (diagonal lane) world ≈ (−0.4…−0.1, −14.3…−14.6), px 611–634, row ≈340 | ≈ (0.0…0.3, −15.1…−15.4), px 638–660, row ≈333 |
| Brick yard 31 | (−0.77…−0.47, −8.31…−8.63) px 554–589 | (1.24…1.43, −8.15…−8.47) px 776–803 |

Yard entry stances (court-local): child0 (−1.03,0,−.09), child1 (1.28,0,.23).

## 2. Game scheduler

Slot `n = floor(clock/4.5)`, local `t = clock − 4.5n`. One throw per slot; everything derives from `Beat(n)`.

```
shooter(n)   = (n ^ hash(key + (n>>1)·0x9e3779b9)) & 1     // each PAIR of slots: both throw once, random order
throwHand(n) = hash(key + n·0x86b54fa3) >> 31               // 0 = left(+x), 1 = right
h      = hash(key ^ n·0xe21e1ac3);  style = hash(h ^ 0x7d155eaf)
underarm = (style & 7) == 0                                  // 1/8
caught = (!yard || n>0) && shooter(n+1) != who && h%4 == 0   // catcher must throw next; first yard throw never caught
release = 1.78 + 1.04·byte01(h,0)                            // s into slot (1.78–2.82)
toMark  = .46 + .09·byte01(h,8) + (underarm ? .105 : 0)      // flight time to mark (s)
dodge   = shelf ? .415 + .032·byte01(h,16) : .43 + .10·byte01(h,16)   // evade distance (m·size)
hand = throwHand(n); receive = throwHand(n+1)                // catching mitten = next throw's hand
play = Flourish((style>>8) % 3)  : Cheer | Peek | Heel       // every throw ends with one
carried = Beat(n−1).caught                                   // ball already in hand → no scoop
```
`d = t − release` is used for all phases below.

### Per-child clocks (`FeetClock`), constant per visit
`hk = hash(key + 0x664790b5·(k+1))`:
`loop = 4.8 + 1.63k + 1.3·byte01(hk,8)` (roam period, s); `step = .385 + .038k + .023·byte01(hk,16)`
(same-foot stride period, s); `phase = fraction(4.5n/loop + byte01(hk,0))`;
`stepPhase = fraction(4.5n/step + byte01(hk,24))`; `epoch = byte01(hk,24)`.
Children never move in lockstep (verified root-velocity correlation |r| ≤ .55; "only one moving" ≥ 35 %).

### Defender response (`Break`)
`hr = hash(key ^ n·0xf0243d57 ^ (2−who)·0x9a71d683)`, `pick = hr%16`:

| pick | Response | probability |
|---|---|---|
| caught or 0–2 | Cut | 3/16 (+ all catches) |
| 3–8 | Retreat (run) | 6/16 |
| 9–11 | Duck | 3/16 |
| 12–14 | Stumble | 3/16 |
| 15 | Fall (seat) + recovery | 1/16 |

`escape` (z dodge direction): mark.z > .19 → −1; < −.19 → +1; else `(hash(key+n)&4)?+1:−1`;
yard: `mark.z < −.10 ? +1 : −1`; shelf: always +1.
`run = yard ? .46+.10·byte01(hr,8) : .56+.25·byte01(hr,8)`; `hesitate = .11·byte01(hr,16)`.
Travel added for Retreat/Stumble/Fall (side = defender side):
```
kick = envelope(d, −.16+hesitate, .33, .98, 1.61)
dash = envelope(d, toMark+.21, toMark+1.00, 1.68, 4.5−release+.76)   // spills .76 s into next slot
dist = Retreat ? run : Stumble ? .49 : .32
p.x += side·(.053·kick + dist·dash);  p.z += escape·.12·dash
yaw += side·escape·(Retreat ? .44 : .27)·dash
```
The previous slot's break is still applied to its target for `t < .77` of the new slot.

## 3. Moves — phase timings (d = seconds from release) and curves

All envelopes are `envelope(d,a,b,c,d)` = in a→b, out c→d.

### Thrower (attacker)
| Move | envelope / curve | Effect |
|---|---|---|
| Plant at throw spot | `plant = env(−1.65,−1.15, .19,.94)` | `p = mix(roam, set, plant)`; `set = roam(who, release)`; yaw → `aimYaw = yawTo(mark−set)` |
| Wind-up side step | `+side·.10·env(−.67,−.29,−.20,.02)` | step outward |
| Step into throw | `−side·.12·env(−.22,.07,.24,.75)` | step inward |
| **Scoop** (if !carried) | `scoop = env(−1.64,−1.27,−1.13,−.75)` | squat +.303, lean +1.68 rad, nod +.66; hand to ground `(sh.x·.69, .052, sh.z+.02)` |
| Ball forms | size `curve(d,−1.28,−1.04)` | ball grows 0→1 in the throwing mitten |
| Hold at chest | `hold = (carried?1:curve(−1.13,−.76))·(1−curve(−.66,−.31))` | hand `sh+(−side·.07,−.18,.18)` (other hand ×.60) |
| **Load** (wind-up) | `load = env(−.68,−.31,−.105,.05)` | squat +.049; twist `handed·.76`; look `handed·.20`; off hand points `sh+(side·.04,.015,.28)` |
| **Snap** (release) | `snap = env(−.105,.05,.14,.51)` | twist `−handed·.48`; look `−.13·handed`; off hand pulls back `sh+(side·.14,−.12,−.13)` |
| Throwing stroke | `throwing = env(−.68,−.31,.14,.51)`; stroke `mix(A,B,curve(d,−.105,.05))` | **overarm** A=`(side·.085,.14,−.215)` (behind head) → B=`(−side·.03,.18,.37)`; **underarm** A=`(side·.10,−.28,−.16)` → B=`(−side·.02,.10,.34)`; relative to shoulder |
| Follow-through | `crossBody = env(.08,.30,.41,.84)` | twist `−handed·.62`, lean +.17; hand `sh+(−side·.16,−.095,.225)` |
| **Flourish** | `play = env(.42,.77,1.16,1.54)` | see below |

`handed = hand ? −1 : +1`. **Release is d=0** (ball leaves at the hand tip at `t=release`; the stroke
interpolation spans d −.105…+.05 so the mitten passes through the release point). Thrower root travel ≤ .27 m.

Flourishes (attacker only, both hands blended by `play`):
* **Cheer (overhead mittens)**: `b = .5+.5cos((d−.84)·14)`; goal `sh + (side·(.21−.065b), .20+.15b, .035)` (bouncing ≈2.2 Hz).
* **Hide-and-peek**: hands to face `head(j2 + (side·.063,.088,.155))`; throwing hand slides out `side·.11·curve(d,.94,1.13)`; lean +.22·play, look +.38·play, nod +.17·play.
* **Heel flick**: swing foot `h==hand` offset `ry(yaw)((0,.23,−.15)·play·arc²·size)`; sway `handed·1.35·play`, lean +.13·play; hands `sh+(side·.33, h==hand?.01:.12, .06)`.

### Defender (receiver)
| Move | envelope | Effect |
|---|---|---|
| Brace to mark | `brace = env(−.86,−.35,.60,1.40)` | `p = mix(roam, mark, brace)`, `mark = roam(1−who, release)`; yaw → `aimYaw+π` |
| Fake (feint) | `fake = env(−.91,−.55,−.49,−.18)` | `p.z −= escape·(shelf?.042:.10)·fake` |
| **Evade** | `evade = env(−.17, toMark−.025, toMark+(caught?.11:.22), 1.38)` | `p.z += escape·(caught?.095:dodge)·evade`; `p.x += side·(caught?−.065 : yard?−.105 : +.095)·evade`; yaw `+.19·escape·side·evade` |
| Dodge pose (miss only) | `dodge = env(−.16,.31,.52,1.03)` | squat +.19, lean +.48, nod +.19, tilt sway `3·side·escape·dodge`; hands `sh+(side·.135,.095,.095)` ×(h?.92:.71) |
| **Duck** | `duck = dodge` | extra squat +.08, lean +.30 |
| **Catch – reach** | `reach = env(−.08, toMark−.08, toMark, toMark+.24)` | hands `sh+(−side·.09,.04,.29)`; nod −.13 |
| Catch – give | `give = env(toMark, +.19, +.28, +.52)` | hands `sh+(−side·.06,−.14,.115)` (cushion) |
| Catch – hold | `curve(toMark, toMark+.22)` | hand `sh+(−side·.07,−.18,.18)`; receive hand full, other ×.60 |
| **Stumble** | `trip = env(toMark−.035,+.24,+.31,+.78)` | squat +.11, lean +.71, sway `2.5·side`; hands `sh+(side·.22,.01, h?.03:.27)` |
| **Fall + recovery** | `fall = env(toMark+.015,+.37,+.63,+1.03)` | squat→.25, lean→−1.03 (backward), nod +.42, sway `3·side`; hips moved to seat |
| Run / retreat | see Break | |

Fall detail: seat target = mid‑soles(local) + `(.018·side, 0, −.32)` with `seat.y = .096`; bones 0,1,2,15,16
are translated by `(seat − hip)·fall`; legs re-IK'd to the planted soles with pole `(±.08, 2.4·fall, 1)`
(knees up, boots out front). Seat/trouser verts land 0…+.03 m above snow.

### Common body terms (`player()`)
```
speed = sat(|path(t+.018)−path(t−.018)| / (.036·size·1.45))     // full at 1.45 m/s·size
pump  = speed·sin(2π·phase(k,t))                                 // arm/torso pump while running
squat = .037+.303scoop+.19dodge+.08duck+.049load+.036speed+.11trip      → mix(.., .25, fall)
lean  = .075+1.68scoop+.48dodge+.30duck+.13speed+.17crossBody+.71trip+.22peek+.13heel → mix(.., −1.03, fall)
twist = handed(.76load−.48snap−.62crossBody) − .11pump
look  = handed(.20load−.13snap) − .075pump + .38peek
nod   = .66scoop+.19dodge−.13reach+.42fall+.17peek
sway  = .59pump + 3·side·escape·dodge + handed·1.35heel + side(2.5trip+3fall)
base hand = rest(h, side·.18·pump) + (0,.08·speed,0)
```
Hand targets are blended in this order: base → scoop → hold → reach → give → dodge → trip → fall →
(throwing hand: stroke, crossBody | off hand: load, snap) → flourish.

### Footwork (`shoes`)
Each foot: `u = fraction(stepPhase + t/step + .5h)`; swing when `u ∈ [.56,1)`, `v = (u−.56)/.44`;
position `mix(strikeA, strikeB, ease(v))`, lift `min(.105·size, .28·|B−A|)·sin²(πv)`;
heading eased between the two strike yaws. Strike marks sampled from `path()` at half-step spacing;
lateral offset `axis·(wide·size + .54·spread) + forward·(side·fore·size)` with
`wide = yard ? (k?.163:.144) : .145`, `fore = yard ? (k?−.052:.050) : .065`; `spread` = extra outward
distance of neighbouring opposite-foot marks (keeps separate lanes during lateral cuts).
Planted soles are world-locked (heading too). Verified: skinned boot edge gap ≥ .08 m, soles within ±6 mm of snow.

## 4. Snowball flight, hit/miss, catch, powder, ownership

```
g     = 9.81·size;  T = toMark
start = thrower.tip[hand] at t=release
mark  = caught ? receiver.tip[receive] at t=release+T
               : place(markRoam + (0,.65,0))           // old lower-coat mark, NOT homing
v     = (mark − start)/T + (0, .5·g·T, 0)
pos(τ)= start + v·τ − (0, .5·g·τ², 0)
contact = .064·ballSize·size  (= ball radius .0544·size)
duration = caught ? T : (v.y + sqrt(v.y² + 2g(start.y − contact)))/g   // ground hit
```
* Miss: defender has evaded (and possibly ducked/retreated), so the ball passes through the empty
  mark and continues on the same parabola to the snow. Impact ≥ 4 px from either boot.
* Draw logic per frame (`draw`): `d<0` → ball (scale `size·.85·(carried?1:curve(d,−1.28,−1.04))`) in thrower's
  `tip[hand]`; caught and `d≥T` → ball in receiver's `tip[receive]` for the rest of the slot, then carried
  into slot n+1 (receiver is the next thrower); `d<1.30` & `d<duration` → ball at `pos(d)`;
  miss and `duration ≤ d < duration+.32` → **powder** (model 18) at landing point with y=0:
  `u=(d−duration)/.32`, scale `size·(.23 + .94·curve(u,0,.86))`, opacity `1−ease(u)`, no shadow,
  rotation param `key%179`.
* Exactly 2 children + ≤1 prop per court per frame. Ball–body clearance in flight ≥ .025 m.

## 5. Boot tracks (`Tracks/snowball.hpp` + `.hlsli`)

* Buffer `KidBatch`: lens (focal,horizon,eye,count), 16×8 tile bitmask (tiles 80×75 px), **64 stamp slots**
  `{x,z,cosYaw,sinYaw,1/scale,boot(k),side(±1),pressure}`. Peak observed use 57/64; overflow throws.
* History window `life = 5.5 s`; tracks start at clock `begin` (yard 0, cameo pre-roll offset, meadow 0).
* For each child k, foot f: `phase0 = epoch + .5f`, strike i at `touch = (i−phase0)·step`,
  stance `.56·step`, lift = touch+stance. Sample the **IK-solved** sole at
  `min(now, start+.00025, mid-stance)`; stamp only if `|sole.y| ≤ .0001·size` (falls included).
* Weight: `ease((now−start)/.06) · (1 − ease((age−3)/2.5))`, `age = now−lift`;
  `pressure = weight·(1 − .35·sat(age/3))` → fully fades 3…5.5 s after lift.
* Footprint shape (boot-local metres ×1/scale, +z toes): heel pad centre `(.002·side, −.051)` radii
  `(.88w, .041)`; toe pad `(−.002·side, .024)` radii `(w, .060)`; `w = mix(.040,.038,boot)`;
  rim pad `(.004·side,.001)` radii `(w+.010, .104)`. Pads are pixel-filtered ellipses
  `1−smoothstep(.33,1.14,e)`. Stamp quad bounds x ±.060, z −.113…+.108.
* Shade: `photo·(1 − pack·(.36,.30,.24)) + (photo+.06)·rim·.12`, rim = max(0, edge−pack).
* (Separate system `Tracks/tracks.hpp`: precomputed SNOWTR02 timestamp maps for plate 26 cutter/sled
  — fresh depression decays `exp2(−age/7.5)` / `exp2(−age/15)` toward 0.36; not used by children.)

## 6. Snowman building — Lantern Village plate 31 (`snowyard`)

Origin `O = ground(916,562)` (village31 lens) = (2.730, 0, −9.201). Snowman model 30, scale **.74**,
6 rigid bones (pins, model units): 0 base (0,.39,0), 1 middle (0,.89,0), 2 head (0,1.32,0),
3 hat (0,1.535,0), 4 right‑screen twig (.25,.98,.02), 5 left twig (−.25,.98,.02).
Ball radii used for hand contact: base .44, middle .345, head .248 (×.74×growth).
The code animates only these 6 bones, so any carrot nose, coal eyes/buttons or scarf must be baked into
the head/middle meshes (inferred — not visible in source); the only placed decorations are the **hat** and
the **two twig arms**. The head and hat lie on the snow (y=floor) from t=0 until lifted.
`cue(t,a,b) = ease((t−a)/(b−a))`.

### Pieces (positions in metres relative to O; `s = .74`)
| k | Piece | Builder | Motion |
|---|---|---|---|
| 0 | Base ball | child 0 | roll `u=cue(.7,8.4)`: x −1.54→0, y `s·.39·g`, growth g .56→1, roll `rz((1−u)·6.15)` |
| 1 | Middle | child 1 | roll `u=cue(4.4,12.7)`: x 1.95→.64, z −.15→0, g .68→1, `rz(−(1−u)·6.20)`, y `s·.34·g`; lift `cue(13.0,15.2)` y→`.89s+.075`; across `cue(14.7,17.0)` x→0; set `cue(16.95,17.65)` drop .075 |
| 2 | Head | child 0 | from floor (−1.12, .25s, −.70) [made off-stage/pre-rolled]: lift `cue(18.3,21.8)` → y `1.32s+.065`; across `cue(21.9,25.9)`; seat `cue(25.9,26.8)` −.065; yaw `ry((1−across)·.60)` |
| 3 | Hat | child 1 | from floor (.95, .318s·sin .56+.004, −.70) lying tilted .56 rad about axis yaw `yawTo(1,0,−.55)`; lift `cue(25.2,27.7)` (uprights), across `cue(27.7,30.4)`, seat `cue(30.4,31.2)` −.044 |
| 4/5 | Twig arms | child 1 → k4 (side +1), child 0 → k5 (side −1) | lying at (side·.34,.018,.63); lift `cue(36.1,38)` → `pin·s+(side·.14,0,.28)`; seat/insert `cue(38.1,40.5)` → pin; rot `rz(side·.31(1−lift))·rx(−.60(1−lift))` |

From t ≥ 40.5 s the snowman is frozen (all bones identity) for the rest of the card.

### Builder jobs and grip (0…1 two‑mitten contact weight)
```
child0: t<10   : base   grip cue(−.5,.7)·(1−cue(8.4,9.7))
        t<27.8 : head   grip cue(15.4,18.2)·(1−cue(26.8,27.7))
        else   : twig5  grip cue(34.45,36.1)·(1−cue(40.5,42.1))
child1: t<21   : middle grip cue(1.2,4.3)·(1−cue(17.65,18.55))
        t<32   : hat    grip cue(23.75,25.15)·(1−cue(31.2,31.94))
        else   : twig4  (same grip as twig5)
```
Mitten targets (`palms`), `s_w = who?+1:−1`, `side = h?−1:+1`, `out = outside(w,k)`, `right=(−out.z,0,out.x)`:
* outside: k<2 `unit(s_w,0,.06)`; k=2,3 `unit(s_w,0,−.55)`; k≥4 `unit(.28s_w,0,1)`.
* balls k≤2: `at + (out·(k==2?.82:.65) + right·side·.48 + (0, k==2 ? mix(.29,−.21,cue(at.y,.25,.76)) : .56, 0))·r + out·(k==2?.040:.023) + (0,.008,0)`
  (hands on the upper back of the ball, pushing).
* hat: `at + R(out·.232 + right·side·.088 + (0,.016,0))`.
* twig: fork hand (`side·s_w<0`) at `R(s_w·.52, .256, 0)·.74`, other at `R(s_w·.245, .39·.245, 0)·.74`, plus `out·(.035−.008cue(at.y,.20,.52))` / `out·.024`.

### Builder stations, paths, timeline
Station = mid‑mitten point + `out·reach` (y=0), facing `−out`;
`reach = mix(k≥4?.434 : k<2?.443 : .475, k==3?.336:.375, cue(grip.y,.28,.99))`.
Transfers ("visit") along an outward arc: `p.x += side·bow·sin(πf)`, turn to travel dir over f∈[0,.24],
to destination yaw over [.76,1]:

| t (s) | Child 0 | Child 1 |
|---|---|---|
| 0–0.7 | crouch onto base ball | walking up, grip 1.2–4.3 |
| 0.7–8.4 | **crouch-and-roll** base from x −1.54 to 0 (radius ×.56→1) | 4.4–12.7 roll middle 1.95→.64 |
| 8.4–9.7 | release base | — |
| 9.7–15.4 | walk to head station (bow .55) | 13.0–17.65 **lift** middle onto base (up 13–15.2, across 14.7–17, set 16.95–17.65) |
| 15.4–26.8 | grip head; lift 18.3–21.8, carry 21.9–25.9, seat 25.9–26.8 | 18.6–23.92 walk to hat (bow .55); grip 23.75 |
| 26.8–27.7 | release | hat lift 25.2–27.7, carry 27.7–30.4, seat 30.4–31.2 |
| 27.7–34.8 | walk to twig k5 (bow .43) | 31.94–35.04 walk to twig k4 (bow .43) |
| 34.45–42.1 | twig: grip 34.45–36.1, lift 36.1–38, insert 38.1–40.5, release 40.5–42.1 | same |
| 41.15–43.05 | step back to admire spot `(side·.84,0,.51)` facing snowman | same |
| 41.6–47.7 | **admire**: `beat(41.6,43.1,46.8,47.7)`; gaze ≤ 0.4 rad off head (O+1.08y) | same |
| 46.8–54.8 | walk: turn 46.8–47.8, to corner 47.5–49.5 (c0 (−1.53,0,.73), c1 (.72,0,1.07)), turn 49–50.1, to court entry 49.55–53.35, face 53–54.8 | same |
| 54.8–55 | blend all bones to `Rally(yard,0).player(w,0)` | same |
| ≥ 55 | **snowball fight** on yard pitch (§2–4); first throw always a miss into the snow | |

Court entry (O-relative): c0 (−3.36,0,.72), c1 (−1.05,0,1.04), facing `yawTo(−side·2.31,0,−side·.32)`.
Slot 0 of the fight blends entry→roam over `curve(t,.20,.86)`.

### Builder body (crouch-and-roll pose)
```
low    = 1 − cue(target.y, .19, .89)          // target = mid-mitten height
lean   = .055 + grip·(.11 + 1.02·low) + .045·speed
sit    = .027 + grip·(.036 + (w?.19:.17)·low) − .044·grip·cue(target.y,.88,1.14)
         then sit ≥ (hipY − desired)·grip, desired = target.y + (k<2 ? mix(.24,.285,cue(target.y,.25,.42)) : k≥4 ? .145 : .20) − (shoulderY−hipY)·cos(lean)
support= cos(2π(uLeft − .30))·speed            // >0: left leg loaded
root   = (.040·support, hipY − sit + .008·speed·support², −.065·low·grip)
pelvis = rz(−.039 support)·rx(.74 lean);  trunk = rz(−.030 support)·rx(lean)
head   = rx(mix(nod, lean, .46)),  nod = .05 + grip(.22+.54low) − .15·admire + .025 sin(2.1t)·admire
knee pole = (side·(.16 + .28·low·grip), 0, 1)
```
Root height is clamped into the intersection of both arms' reach spheres, and by leg IK (×.992).
Builder gait: same-foot period **c0 .88 s, c1 .84 s**, phase offset `.17·w`, swing u∈[.60,1],
lift `min(.056, .23·stride)`, lateral `(w?.163:.144) + .66·lateral`, fore `(w?−.052:.050)·s`.
Rolling knee angle 35°–155°. Walking hands use `walkHand(h, walkBeat(t, period, speed))`;
twig hands use pole blend `(±.63,−.86,−.44)→(±.74,−.26,−.93)`.

### Plate 4 "Wishing tree snowman" (story Snowman)
Not built — a living snowman prop 14 at `ground(972,538)` (lens {275,1020,2.2}) = (2.78,0,−8.53),
scale 1.04, yaw −.20: arm bones 1,2 pivot at (±.24,.98,.02), `rz(side·.24·sin(.72t+k))`;
smile bones 4–10 offset `joint·(.5−.5cos(2πt/14))`; blink every 5.37 s (`fmod(t+1.4,5.37)`), eyelids
(bones 11,12 at (±.082,1.405,.198)) y‑scale `1 − .92·curve(b,0,.09)·(1−curve(b,.14,.28))`.
In 25 % of visits the **front-shelf snowball court** (#2) plays in front of hearth/elves/snowman.

## 7. Lantern Village 31 — full card (`village31` + `snowyard`)

Camera `village31::camera = {horizon 375, focal 930, eye 1.85}`. Card hold **70 + seed%11 s**
("admire the snowman, then play beyond it"). Draw order: residents 6, 7, lantern 10, parcel child 5,
parcel 16, snowman 30, builders 0,1 (or fight children 0,1 + ball/powder).

**Lantern exchange (26 s loop, `beat = t mod 26`)** — adult 6 (who=0) and Claudia 7 (who=1):
* Homes: who0 `ground(251,548)` = (−4.16,0,−9.95); who1 `ground(1030,498)` = (5.87,0,−13.99).
  Meeting `M = ground(620,525)` = (−0.25,0,−11.47); marks `M + (∓.475, 0, ±.018)` (who0 at −x).
* Travel `u = travel(beat, who?1.9:.4, who?9.3:8.2) − travel(beat, who?16.2:15.4, who?24.2:23.3)`
  with `travel(t,a,b) = (rampIntegral(t−a,.86) − rampIntegral(t−b+.86,.86))/(b−a−.86)`.
* Yaw: face meeting → across (who0 +π/2, who1 −π/2) over [7.8,9.05]/[9.0,9.95]; → home over
  [14.1,15.4]/[14.8,16.1]; → face meeting over [24.3,25.85].
* Greet `span(7.8,8.7)·(1−span(9.4,10.4))` (who1: 9–9.7 / 10.2–11.1): free hand waves to
  `shoulder + (∓.19, .108 + .033 sin 5.7t, .18)`.
* Reach `span(10.15,11.95)·(1−span(13.72,15.10))`: inside hands (who0 right, who1 left) meet on the bail
  at `M + (0,1.10,.16)`; carrier swaps at **beat 12.85**: `carrying = ((floor(t/26) + (beat≥12.85)) & 1) == who`.
* Lantern prop 10, scale 1.24, pinned to carrier tip; swing `rx(.13·moving·sin(2π·cycles − .39))`.
* Walk pose: squat .037, lean `.03+.047speed`, twist `.065·arm`, look `.18 sin(2πt/17 + who)·(.4+.6greet) − .05arm`,
  nod `.04+.12reach+.11greet`, sway `.67·arm`. Gait period re-fit so `6188/period` is an integer.

**Parcel child (id 5, 34 s loop)**: clock `ct = t + 3 + .22·(seed%19)`; lane `ground(333,511)` (−4.18,0,−12.65)
→ `ground(1007,486)` (6.12,0,−15.50): out `travel(beat,1,14.5)`, back `travel(17.4,30.9)`; turn [14.7,16.3],
[31.4,33.4]. Box held at `(0, shoulderY−.22, .237)`, mittens ±.126 m; parcel prop 16 scale .72 at
mid-mittens −.063 y. nod `.16+.07 sin(2πct/26)`, look `.19 sin(2πct/17)`.

**Snowman build** 0–55 s (§6) at O = (2.73,0,−9.20); **fight** from 55 s on the yard pitch (0.40,0,−8.39).
**Finale:** snowman stays finished; children play an endless seeded snowball fight (opening miss + powder,
catches from the 2nd throw) until the card fades (≈15–25 s of play at default hold).

Ambient shader (`village31.hlsli`): chimney wisps from px (1113,176) length 69 px, wind 23, and (650,217)
length 48, wind 15 (`phase = .89t − 11.1h + offset`, width `1.7+8.2h` px); window occupant crossing the
curtains at px (975,351) every 23 s (`frac((t+3)/23)`, sweep in first 31 %, darkening .27).

## 8. Spacing / no-collision rules

* Snowball children: always opposite sides (sides ±1), inner roam limit |x| ≥ .94·size (yard .84/.87),
  so nominal centre gap ≥ 1.7 m·size before evade offsets (≤ .105). Planted boots are world-locked; outside
  boot widened by `.54·spread` during cuts; skinned boot gap ≥ .08 m; soles within ±6 mm of snow.
* Defender must shift ≥ .24 m on an opening miss; head drop ≥ .14 m; thrower root moves ≤ .27 m.
* Miss impact ≥ 4 px from any defender boot; powder lateral error < 4 mm from last ball position.
* Ball never homes; in flight it clears both children's faces/coats ≥ .025 m.
* Builders: centre separation ≥ .70 m; ≥ .75 m from resident/parcel lanes; ≥ 3 m from the hearth fire
  at `ground(155,576)`; non-working body/sleeves never touch snowman pieces (gap > 8 mm / 2 mm);
  working mittens touch surface within 2 mm (IK error < 8 mm). Fight ball ≥ 1.1 m from the snowman axis.
* Max per-frame (60 Hz) head step < .037 m during build, < .070 m overall (fall).

## 9. Wardrobe / colours

Upstream colours live only in the packed asset `Cast/Build/cast.pak` (MakeHuman CC0 bodies via the
Ribbon Rink cast, project knitwear, fitted winter boots/cowl, knit headwear; a separately proportioned child
mesh with a **knitted cap**). No colour constants exist in the source, so the values below are a **port
proposal, not upstream data**: keep the two children distinguishable at 30 px heights.

| Actor | Role | Suggested palette (non-upstream) |
|---|---|---|
| Child 0 (shorter, head 1.07 m) | left/west builder, base+head+left twig | red knit cap & mittens, navy parka, dark snow pants, brown boots |
| Child 1 (taller, head 1.15 m) | east builder, middle+hat+right twig | green/cream knit cap, mustard coat, grey pants, black boots |
| Adult 6 | west lantern keeper | dark wool coat, scarf |
| Claudia 7 | east lantern keeper | AI sweater; per visit `hash(seed^0x434c4155)%3`: black leggings / skirt (model 28) / snow pants (29) |
| Child 5 | parcel courier | knit cap, winter coat |
| Snowball / powder | props 9 / 18 | white snow; powder unshadowed, alpha fade |
| Snowman 30 | — | white snow, black hat, twig arms (+ baked carrot/coal/scarf) |
