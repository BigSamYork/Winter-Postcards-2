# Motion spec — Human walking, carrying & town/village cast choreography

Source: Winter Postcards 1.4.5 (MIT), read-only. Files: `Code/WinterJourney/Cast/{cast.hpp,walk_style.hpp,parcel_visit.hpp,sheep.hpp,check_town.cpp,check_parcel.cpp,Build/cast_bind.inc}`,
`Street/{avenue.hpp,street.hlsli,check_gait.cpp,check_road.cpp,check_walk_motion.cpp}`, `Village/{village.hpp,fair_visit.hpp,check_market_flow.cpp,GaitStudy/motion.cpp,Build/models.inc}`,
`Depot/{depot.hpp,performance.hpp,elf_bind.inc}`, `NorthVillage/village31.hpp`, `journey.hpp`, `visits.hpp`, `route.hpp`, `trail_study.hpp`, `studies/1.4.5.md`.
Companion specs: `elves-sled-depot.md` (depot elves/train detail), `snowball-snowman.md`, `scenes.md`.

## 0. Conventions

- Metres / seconds / radians. Camera at origin looking −z, +y up, ground y=0, picture 1280×600.
  `Camera{horizon,focal,eye}`: `at(px,py,d)=((px-640)d/f, eye+(horizon-py)d/f, -d)`; `ground(px,py)=at(px,py, f·eye/(py-horizon))` with y:=0;
  `project(p)=(640+p.x·f/(-p.z), horizon+(eye-p.y)·f/(-p.z), -p.z)`.
- `lensFor(plate)`: 4 `{275,1020,2.20}`, 11 `{344,960,2.03}`, 21/2/default `{190,1020,2.14}`, 24 `{211,900,3.80}`, 25 `{355,990,1.60}`,
  26 `{235,960,2.27}`, 28 `{153,930,1.56}`, 29 `{245,1030,1.96}`, 31 `{375,930,1.85}`.
- `sat`=clamp01, `ease(x)=s²(3−2s)`; `curve/beat/span(t,a,b)=ease((t−a)/(b−a))`; `mix`; `phase(t,P)=t−P·floor(t/P)`;
  `rampIntegral(t,D)= 0 (t≤0) | D·u³(1−u/2), u=t/D (t<D) | t−D/2` — distance travelled when speed ramps 0→1 smoothly over D s.
- Rotations (column form): `ry(a)` cols `{(c,0,−s),(0,1,0),(s,0,c)}` maps +z→(sin a,0,cos a); `yawTo(d)=atan2(d.x,d.z)`.
  `attach(from,to,R)` = frame `{R, to−R(from)}` (rotations are **absolute in model space**, not compounded through the parent).
- A `Draw` = model id + `Pose{bones[17], world, yaw}` + scale. Local→world: `world + ry(yaw)(p·scale)`.
- Humans face local **+z**; joint index side k=0 is **+x = character's left**, k=1 right.
- Hash (used everywhere, called `shuffleKey`/`hash`/`mixBits`): `x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b; x^=x>>16` (uint32).

## 1. Human skeleton

19 bind points (`Bind=array<V,19>`), 17 skinned bones. Hierarchy (logical; all frames stored absolute):

```
0 pelvis ─┬─ 1 chest ─┬─ 2 neck/head (pivot = j2 − (0,.04,0) town / −.065 village / −.038 elf)
          │           ├─ 6 L shoulder → 7 L elbow → 8 L wrist/hand   (12/13/14 right)
          │           └─ 15 hair/hat A → 16 hair/hat B (ponytail / cap tassel; rigid to chest in town rigs)
          └─ 3 L hip → 4 L knee → 5 L ankle/foot (+17 L sole contact point)   (9/10/11 + 18 right)
```
No toe bone: foot = ankle bone; sole contact point j17/j18. Palm contact = `wrist + unit(wrist−elbow)·0.034·headY` (town),
village rigs use authored `grips[rig][k]` (pinch points).

Rest offsets (model space, metres; right side mirrors x). Cast model ids share skeletons:

| joint | Adult M (2 Santa, 6 courier, 23 Magus) | Woman (3 Mary, 7 Claudia) | Joseph (4) | Magus 22 | Child A (0, 5) | Child B (1, 8) | Elf (depot #0) |
|---|---|---|---|---|---|---|---|
| 0 pelvis | 0,.963,−.067 | 0,.889,−.066 | 0,.940,−.066 | 0,.907,−.061 | 0,.618,−.040 | 0,.655,−.050 | 0,.635,−.048 |
| 1 chest | 0,1.200,−.025 | 0,1.129,.012 | 0,1.173,−.024 | 0,1.125,−.048 | 0,.770,.005 | 0,.832,−.013 | 0,.806,.009 |
| 2 head | 0,1.660,.049 | 0,1.561,.048 | 0,1.621,.048 | 0,1.533,.035 | 0,1.066,.026 | 0,1.153,.047 | 0,1.118,.031 |
| 3 L hip | .114,.968,−.004 | .101,.874,.019 | .111,.945,−.004 | .116,.889,−.004 | .070,.612,.026 | .080,.668,−.001 | .073,.625,.013 |
| 4 L knee | .157,.549,.032 | .143,.480,.052 | .154,.514,.031 | .151,.518,.027 | .104,.323,.037 | .107,.384,.040 | .103,.342,.036 |
| 5 L ankle | .216,.076,.018 | .173,.073,.034 | .199,.073,.019 | .169,.067,−.003 | .132,.054,.011 | .150,.054,.010 | .126,.052,.023 |
| 6 L shoulder | .195,1.450,.022 | .165,1.356,.023 | .191,1.417,.022 | .175,1.350,.008 | .107,.928,.011 | .136,1.000,.013 | .118,.970,.016 |
| 7 L elbow | .368,1.251,.020 | .335,1.172,.027 | .360,1.223,.019 | .332,1.182,.022 | .224,.798,.003 | .252,.868,.013 | .238,.838,.019 |
| 8 L wrist | .513,1.110,.231 | .452,1.042,.171 | .494,1.095,.209 | .445,1.076,.180 | .308,.719,.121 | .349,.775,.149 | .322,.746,.122 |
| 15 hair A | 0,1.558,.015 | .037,1.444,−.045 | 0,1.523,.015 | 0,1.451,.009 | .025,.985,−.040 | 0,1.083,.010 | .024,1.032,−.030 |
| 16 hair B | =15 | .048,1.376,−.116 | =15 | =15 | .033,.944,−.084 | =15 | .032,.986,−.077 |
| 17 L sole | .216,.009,.083 | .173,−.003,.109 | .196,.007,.083 | .166,.005,.066 | .128,0,.053 | .148,.006,.053 | .126,.001,.072 |

Segment lengths (m): adult M thigh .422 / shin .477 / upper arm .263 / forearm .293, hip width .227, shoulder width .389;
woman .397/.409/.251/.226, .202/.330; Joseph .435/.443/.257/.266; child A .291/.272/.176/.165, .139/.214; child B .289/.334/.176/.191;
elf .286/.291/.178/.162, .145/.236. Magus 24 head 1.641. Bind arms are in an A-pose (wrists forward +z ≈ .12–.23).
**Role classification**: `walkStyle` picks Child if `j2.y<1.3` (ids 0,1,5,8), Loaded if flagged, else Adult. Elves always Elf.
Village-pack rigs (`models.inc`): Clerk head 1.511 (pelvis .858), DriverActor = adult-M skeleton (1.660), Guest = woman skeleton (1.561),
Child 1.006 (pelvis .518). PineBuyer uses Clerk rig; TrailHanger uses DriverActor rig.

## 2. Gait model

### 2.1 Style parameters (`postcard_walk::style(kind, actor, visit)`)
```
identity=hash(actor+0x9e3779b9); key=hash(identity^visit^0x735c47ad)
byte(x,n)=((x>>n)&255)/255;   trait(n)=.72*byte(identity,n)+.28*byte(key,n)   // 72% stable per actor, 28% per visit
period   = {Child .60, Elf .61, Loaded .86, Adult .82} + {Elf .14, Child .15, else .17}*trait(0)   // same-foot strike period
offset   = byte(key,8)*.96                       // phase in cycles
otherFoot= .485+.030*trait(16)                   // right-foot phase lag (≈ half cycle, slightly asymmetric)
duty     = .558+.041*trait(8)                    // stance fraction per foot
lift     = {Child .039, Elf .038, Loaded .030, Adult .034}+.011*trait(24)   // max boot clearance (m)
arm      = {Loaded .50, Elf .63, Child .72, Adult .59}+{Child .27, else .32}*trait(8)
sway     = .56+.39*trait(16);   lag = .037+.039*trait(24)   // arm/torso lag in cycles
```
Double support = `2·duty−1` of the cycle (0.116–0.198), split into two phases ≈ `duty−.5` each (shifted by `otherFoot−.5`). No flight phase.
Per-actor ranges over all seeds (computed from the formula; ids are the `actor` argument):

| role (actor id, kind) | period s | duty | lift m | arm | sway |
|---|---|---|---|---|---|
| child 0 "cocoa", Child | .635–.677 | .585–.596 | .039–.042 | .90–.97 | .84–.95 |
| child 1 "bells" | .622–.664 | .568–.579 | .044–.047 | .79–.86 | .65–.76 |
| child 5 "lantern" | .657–.699 | .578–.590 | .044–.047 | .86–.93 | .58–.69 |
| child 8 "short"/peek | .640–.682 | .582–.593 | .041–.044 | .88–.95 | .66–.77 |
| Santa 2, Adult | .919–.966 | .567–.579 | .034–.037 | .66–.75 | .74–.84 |
| courier 6 Adult / Loaded | .847–.895 / .887–.935 | .582–.593 | .041–.044 / .037–.040 | .77–.86 / .68–.77 | .78–.89 |
| Claudia 7, Adult | .925–.973 | .578–.589 | .036–.039 | .75–.83 | .80–.91 |
| Magi 22/23/24, Loaded | .864–.912 / .937–.985 / .978–1.026 | .568–.588 | .030–.039 | .58–.74 | .63–.88 |
| depot elves 45/46, Elf | .675–.714 / .643–.682 | .574–.593 | .042–.048 | .76–.90 | .57–.89 |
| sled puller Guest 28, Loaded **+.10 s** | 1.035–1.082 | .584–.596 | .034–.037 | .71–.80 | .83–.94 |
| wreath TrailHanger 35, Loaded | .883–.931 | .570–.582 | .033–.036 | .59–.68 | .69–.80 |
| market Guest 28 / PineBuyer 34 / DriverActor 27, Adult | .895–.942 / .834–.881 / .896–.943 | .57–.60 | .034–.041 | .70–.89 | .67–.94 |

Study (120 Hz, 3 seeds): avenue children 0.625–0.683 s, unloaded adults 0.850–0.967, loaded sled puller 1.042–1.058, elves 0.642–0.708.
Stride length = speed × period (avenue: ≈0.87 m adult at 0.93 m/s; ≈0.65 m child at 1.0 m/s — children keep pace with shorter, faster steps).

### 2.2 Footfall clock (planted-foot world locking)
```
Step step(at, foot):  shift=offset+foot*otherFoot; clock=at/period+shift; index=floor(clock)
    mark  = (index-shift+.5*duty)*period        // route time at MID-STANCE of this footfall
    swing = clamp((clock-index-duty)/(1-duty),0,1)   // 0 during stance, 0→1 during swing
```
The stance position is sampled from the route at the integer-strike-derived time `mark`, so it is **bit-identical for the entire stance** (zero slide, even
through turns); study max slip 0.021 mm. Sole target (`walkSole`, town):
```
markPos(τ) = route(τ).p + ry(route(τ).yaw)((foot? -w : +w, 0, 0))      // w = .098·size road, .102 parcel, .091 village31
a = markPos(mark); b = markPos(mark+period)
p = mix(a,b,ease(swing)); p.y += min(lift, .17·|b−a|)·sin(π·swing)
```
Village rigs (`walking()`): lateral mark `(±.135, 0, .058)` (market/wreath exit), arc `sin(π·swing)²`, lift `min(bootLift,.27|b−a|)`,
**ankle pitch** `rx(−.14·arc·min(1,lift/.04))` during swing; elves: width ±.081, z +.030/−.019, lift factor .34.
Town rigs keep the foot bone at bind orientation (flat, follows body yaw); no authored hip/knee/ankle angle curves — **all leg angles come from IK**
of pelvis → ankle with knee pole `(±.08,0,1)` (town) / `(±.07,0,1)` (village/elf).

### 2.3 Torso, pelvis, head (`Rig::begin(left,right,squat,lean,twist,look,nod,sway,walking)`)
```
hip=(j3+j9)/2; squat += walking*.025*(hip.y-j17.y)          // reserve knee flex while walking (≈2.4 cm adult)
root = (.014*sway, hip.y-j17.y - squat + mix(.5,.12,walking)*(left.y+right.y), -.12*squat)
for each foot: root.y = min(root.y, ankle.y-d.y+sqrt(max(1e-4, L²-x²-z²)))   // L=.996*(thigh+shin): pelvis drops at double support
pelvis R = ry(.32*twist)*rz(.022*sway)*rx(.25*lean)
chest  R = ry(twist)*rx(lean)*rz(.017*sway)
head   R = ry(look)*rx(nod)       // absolute → head does not inherit chest lean/twist (stabilised)
bones 15,16 = chest rotation (rigid)
```
The vertical pelvis bob is emergent: reach clamp lowers the pelvis when feet are apart; raised swing foot adds only 12 % of its lift.
Measured peak 1-s ranges: avenue hip/head < 25 mm, head < 14 mm (Banff/market).

**Beat** (arm/torso oscillator, opposite-arm-to-leg):
`beat(t,speed) = −(.94·cos a + .06·cos(2a+.40))·speed,  a = 2π(t/period + offset − lag)`.
`speed` = normalised walking speed 0..1 (road: `sat(|p(t+.04)−p(t−.04)|/.088)` ≈ v/1.1 m/s), so swing fades in/out with locomotion.

**Avenue/road walker torso call** (`roadWalker`): `sw = gait.sway·beat`; `begin(..., squat .034, lean .062, twist .050·sw, look .10−.085·sw,
nod .016·sin(.72t), sway .65·sw, walking=1)`. Head yaw counter-rotates the chest twist (shoulder counter-rotation + head stabilisation).
Village31: squat .037, lean .03+.047·speed, twist .065·sw, look −.05·sw, sway .67·sw. Parcel: squat .045+.70·dip, twist .056·sw, sway .6·sw.

### 2.4 Arm swing (`walkHand`) and hand override
```
reach = upper+fore+.034*headY;  side = k? -1 : +1
forward = .042 + side*.155*armBeat         // armBeat = gait.arm*gait.beat(t,speed)
sideSpace = (id==2 Santa) ? .345 : .285    // Santa's belly
target = chest( j_shoulder + (side*sideSpace, -sqrt(.986²-forward²-sideSpace²), forward)*reach )
```
Left hand (k=0) is fore when beat>0, i.e. opposite the left foot. Fore-aft range ≈ ±.155·arm of reach (≤ +.20/−.12 reach verified).
Hands solved by `palm(k,target)`: two-bone IK shoulder→palm-contact, elbow pole `(±.63,−.86,−.44)` (out, down, back).
Idle hand: `rest(k,swing)=shoulder+(±.055, −.224·headY, .115+swing)`.
Village rigs: `arm target = shoulder+(±.096, −.935·reach, .042±.155·reach·arm·beat)`, pole `(±.60,−.83,−.31)`, hand rotation aimed so the
grip point hits the target.

**Carrying priority**: any hand with a job is driven to the prop (`mix(walkHand, propTarget, holdWeight)`) with smooth `curve` envelopes;
the free hand keeps swinging. Two-handed props (parcels, Magi gifts, village31 box) override both arms. Exception: the avenue lantern child
keeps both arms swinging and the lantern is pinned to the swinging right palm (`tip[1]`).

### 2.5 Turning at junctions (`AvenueTurn`, plate 11 & 25 street)
```
AvenueTurn(cam, origin, laneX, side): corner=ground(laneX,591); edge=ground(side>0?1410:-130, 591)
in=unit(corner-origin); out=unit(edge-corner); approach=|corner-origin|; total=approach+|edge-corner|; R=min(.41,.28*approach)
at(d)  = origin + in*d + (out-in)*rampIntegral(d-approach+R, 2R)     // C¹ fillet of radius ≈R
yaw(d) = atan2 of mix(in,out, ease((d-approach+R)/(2R)))
```
Walkers keep between the converging kerbs until the near cross street (row 591), then turn left/right (study: 0 sole excursions in 269,974 samples).
Reversal at a route end: `yaw += π/2·(1 − tanh(7·sin φ))` (180° pivot while speed≈0).

## 3. Stories

Card hold (route.hpp) for these stories: `48 + seed%32` s; Peek 12 s. All clocks below are card time `t=s.time` unless noted.

### 3.1 Santa's walk — Story::Santa, plate 11 "Mountain Avenue", lens `{344,960,2.03}`
- 1 actor: Santa (cast model 2, adult-M rig with belly), scale 1.0. Wardrobe from texture (traditional Santa suit).
- `roadWalker(s, id=2, lane=2, t + 8 + (seed%23)·.21, size 1, wave)`.
- **roadWalker** (shared): `lanes px = {449,534,625,738,838}`; `x=lanes[lane]`; `side = ((seed>>(lane+2))^lane)&1 ? +1 : −1`;
  `origin = ground(611+(x−611)·.225, 405+1.35·lane)`; `street = AvenueTurn(cam, origin, x, side)`;
  `cycle = street.total·(3.12+.13·lane)`; `φ=2π·t/cycle`; `u=(1−cos φ)/2`; `d=total·u`; `pos=street.at(d)`;
  `yaw=street.yaw(d)+π/2·(1−tanh(7 sin φ))`. Peak speed = `π/(3.12+.13·lane)` = 1.007, .967, .929, .895, .863 m/s (lanes 0–4).
- World geometry (plate 11): origins z≈−32…−29 m (far up the avenue), corner row 591 at z=−7.89, edges x=±6.33. Lane 2: origin (−0.82,0,−30.6),
  corner (−0.12,0,−7.89), approach 22.7 m, total ≈ 29 m, cycle ≈ 98 s → reaches the junction ≈ 34 s (walker clock), exits frame ≈ 49 s, then walks back.
- **Wave**: `ft=fmod(t,17)`; `wave=curve(ft,3,4.3)·(1−curve(ft,7,8.2))`; left palm → `mix(walkHand, shoulder0+(.24+.073 sin 5t, .17, .12), wave)` (0.8 Hz side-to-side wave every 17 s).
- (Story::Sleigh, not walking: Santa model 2 seated in sleigh 15 at `flightAnchor`, scale .83, `begin` squat .27, left hand waving `.15+.035 sin 3t`.)

### 3.2 Lantern walk — Story::Lantern, plate 11
- 1 child (model 5, child A rig) at scale 1.08: `roadWalker(s,5,lane 1,t+12,1.08)`. Brass lantern prop 10 at `tip[1]` (right palm), scale .78, yaw = walker yaw;
  lantern rides the swinging arm (no swing damping here).

### 3.3 The parcel courier / Gifts — Story::Gifts, plate 11
**Background strollers** (5): `{id, phase, size}` = `{0,2,1.0}, {1,44,1.02}, {5,14,1.01}, {8,51,.95}, {6,22,.95}` on lanes 0..4,
clock `t + phase + (seed%19)·.21`; id 5 carries lantern 10 (scale .72) in right hand. Names (gait study): cocoa child, bells child, lantern child, short child, courier-type adult.

**ParcelVisit** (`parcel_visit.hpp`): who=0 courier (model 6, **Loaded** gait), who=1 Claudia (model 7, Adult gait). Draw stops at t>44 s.
- `meeting = ground(668,499)` = (0.367,0,−12.57). Marks: courier `meeting+(.38,0,−.12)`, Claudia `meeting+(−.39,0,.12)` (0.79 m apart).
  Starts: courier `ground(739,465)` (1.66,0,−16.1, far right), Claudia `ground(550,563)` (−0.83,0,−8.9, near left).
- Approach: `in = curve(t,0,6.40 courier | 6.60 Claudia)`; `pos = mix(start,mark,in) + (street.at(dist) − mark)`.
- Exit: `leave = t − (18.05 | 18.70)`; `dist = rampIntegral(leave,.88)·(.74 | .81 m/s)` along `AvenueTurn(cam, mark, 552 | 727, −1 | +1)`
  (courier exits left, Claudia right); verified off-frame by 44 s.
- Yaw: start `yawTo(mark−start)`; face partner `(∓.78,0,±.17)` over `curve(t,4.1,6.4)`; turn onto street over `curve(leave,−.82,.75)`.
- Glance: `look = ±.22·curve(t,6.4,7.8)·(1−curve(t,16.7,18))` (courier −, Claudia +).
- Stoop: `dip` courier `curve(7.95,10.0)·(1−curve(10.39,12.56))`, Claudia `curve(8.15,10.08)·(1−curve(10.38,12.65))`;
  thanks-bow `curve(14.92,15.42)·(1−curve(15.78,16.39))`. `begin(squat .045+.70dip, lean .08+.68dip+.09thanks, twist .056·sw, look, nod .03+.46dip+.27thanks, sway .6·sw, walking=sat(11·|Δp over ±.05s|))`.
- Parcels: prop 16 (box .36×.24×.29 m), drawn at scale .88 (low/courier) and .78 yaw −.12 (high/Claudia's). `basket(r)=r.world(mid(shoulders)+(0,−.37,.235))`.
  Courier arrives carrying both stacked (high = low + (0,.213,0)).
  - t=6.40 release high, t=6.74 release low: free fall from basket, `flight=sqrt(2y0/9.81)`, xz linear to ground marks
    `box0=meeting+(.23,0,.10)`, `box1=meeting+(−.265,0,.24)`; `y=y0−4.905·age²`; landing bump `.022·sin(π·sat((age−flight)/.135))`.
  - Pick-up: both stoop; t 10.28→12.55 each box lifts `basket(holder)+(groundBox−basket(body at 10.28))·(1−curve)`.
  - Handover: Claudia's box → `handover = meeting+(−.012,.966,.20)` over `curve(12.55,13.80)`; then onto courier's stack (`low+.213`) over `curve(14.50,15.68)`.
- Hands: grip faces `center + ry(yaw)(0,.082, ±.145·(.78 high | .88 low))` (opposite Z faces). Hold weight: courier `(1−curve(6.74,7.23)) + curve(8.20,10.05)`,
  Claudia `curve(8.20,10.05)·(1−curve(14.50,15.30))`. During handover both hands of Claudia and courier's left go to
  `handle(top)=top+ry(−.12)(±.1404,.082, Claudia ±.055)`, weight `curve(12.55,13.80)` (courier released by `curve(15.68,16.35)`).
  Claudia's wave: left palm → `shoulder0+(.19,.113+.022 sin 7t,.138)` weight `curve(15.24,15.94)·(1−curve(16.94,17.65))`.
- Spacing: no runtime avoidance; check requires the pair gap to shrink monotonically before 6.4 s; pick-up contact error < 25 mm, handover < 12 mm.

### 3.4 Claudia (model 7)
Woman rig. "East lantern keeper and the courier's neighbour". Look: Christmas-red hair streak opposite a gold star, blue-grey eyes, light freckles,
AI-pattern sweater. Garment chosen once per visit: `look = hash(seed ^ 0x434C4155) % 3` → 0 black leggings (base mesh), 1 black skirt over
leggings (extra draw model 28, same pose), 2 black snow pants (model 29). Appears on Gifts (§3.3), Lantern Village 31 (§3.10), Sled hill and Superior (not here).

### 3.5 Rooftop visitor / Peek — Story::Peek, plate 21, lens `{190,1020,2.14}`, hold 12 s
- Child model 8, scale .62, yaw .38, no shadow. `f = curve(t,2,3.5)·(1−curve(t,7.1,8.4))`; drawn only while f>0.
- Root `cam.at(902, 488−43f, depth 10)` (rises 43 px ≈ 0.42 m behind the roofline; x=2.57, z=−10).
- `begin(feet (.09,0,0),(−.09,0,.03), squat .28, lean .22, twist 0, look .54·sin t, nod .12)`; hands `rest`. Occlusion by the plate's roof mask (shader flag `lens[3]=1`), not a crop.

### 3.6 Peppermint market — Story::Market, plate 25 "Lantern Market", lens `{355,990,1.60}`
Static: stall at `c=ground(693,478)`=(0.69,0,−12.88); quern-house mill `ground(488,456)` with sails `rz(rotor)`, `rotor=.84t+.28 sin(.32t)+.17(seed%7)`,
millstone `ry(−2.5·rotor)`; stove smoke puffs at `c+(−1.14,2.98,−1.15)`; two cast props 21 at `ground(517,480)` yaw −.22 and `ground(875,476)` yaw .29, scale 1.25.
- **Clerk** (Clerk rig) at `c+(−.10,0,−.265)`, yaw .97, hips −.038, lean .10, look `.13 sin(.74t)`. Left hand script (a = t − sale time):
  home→coin .22–1.30, →till 1.82–2.68, →rest 2.98–3.83, →offer 4.14–5.08, →high stock 5.80–6.53, →stock 6.54–7.02, →high 7.21–7.96,
  →rest+.132 8.0–8.67, →rest 8.68–9.24, →home 9.52–10.48. Points: `coin=c+(.277,1.166,.048)`, `offer=c+(.272,1.265,.058)`, `till=c+(.390,1.079,−.170)`,
  `rest=c+(.227,1.201,−.061)`, `stock=c+(.206,.981,−.484)`, `high=stock+(0,.353,0)`. Coin in clerk hand 1.55–3.12 (drops into till 2.83–3.12);
  bag on counter a<3.97 or ≥9.38, in clerk hand 3.97–5.46 & 7.08–9.38 (fetches the replacement).
- **Rounds**: 84 s; `n=floor(t/84)`, `key=hash(seed+0x9e3779b9·n)`, `busy=((hash(seed)^n)&1)`, `side = key&4 ? +1 : −1`.
  Sales `sale(i)=14+i·(busy?13:21)`. Customer models `{Guest, PineBuyer, DriverActor}[((key>>5)%3 + i·(key&2?2:1))%3]` (3 shoppers, Adult gait seeded by `key`).
- Positions: `stop=c+(.67,0,.32)`, `wait1=stop+(side·.63,0,1.33)`, `wait2=stop+(side·1.23,0,2.38)`.
  Inbound street `AvenueTurn(cam, entryMark, side>0?822:498, side)` walked in reverse from the screen edge; outbound `AvenueTurn(cam, stop, exitSide>0?915:413, exitSide)`.
  Busy: shopper 0 side −side, others +side; all exit to −side. Quiet: shopper side `side·(i==1?−1:1)`, exits own side.
- Schedule busy: #0 enters 0→stop by 14; #1 1.8→wait1 by 15.4, wait1→stop sale−3.10…sale; #2 4.7→wait2 by 18.7, wait2→wait1 sale−14.9…−12.5, →stop sale−3.10…sale.
  Quiet: each enters `sale−14 … sale`. All: turn to outbound `sale+6.04…7.13`, walk out `sale+7.13 … sale+22`; visible `[enter, sale+22)`.
- FairPath leg profile: accel/decel ramps r=.14 (streets r=.12), constant speed in the middle; `stride=min(1,u/r,(1−u)/r)`;
  yaw turns to travel dir in first 19 %, to next facing in last 20 % (street: 12 %/15 %). Counter facing −1.99 rad.
- Customer hand (u=t−sale): coin out 0–1.22, back 1.84–2.75, take bag at offer 4.20–5.12, carry pose `idle+ry(yaw)(.088,.047,.045)` 5.80–6.92; coin visible u<1.55, bag in hand u≥5.46.
- Body: `actor(hips (0,−.071+.0045·stride·cos(4π·cycles),0), lean .052, look .05 sin(.72t+i))` + `walking()`.
- Spacing: check demands no simultaneous on-camera pair closer than 0.68 m (10 seeds × 168 s).

### 3.7 A wreath for the door — Story::Wreath, plate 28, lens `{153,930,1.56}`
- 1 adult: TrailHanger (DriverActor rig; bright-red trail shell, black insulated overtrousers), Loaded gait; wreath prop.
- `arrive = 4.75 + .12·(seed%5)`; `τ = max(0,t) − arrive`. `sill=ground(934,538)`=(1.19,0,−3.77); hook `cam.at(934,132,−sill.z)` (y 1.645); `hung = hook+(0,−.229,.019)`.
  `start = sill+(−.355,0,.292)`; `origin = ground(−760,1090)` (off-frame lower left). At τ≥16 only the hung wreath remains.
- Approach τ∈[−arrive,0]: `pos=mix(origin,start,beat(τ,−arrive,0))`, yaw from `atan2(start−origin)` → 2.22 over `beat(τ,−1.05,−.05)`;
  marks `±.139, 0, .035`, with `τ += .56·beat(τ,−1.2,−.55)` so the last landing completes before the two-boot pose.
- Hang: `up=beat(τ,1.20,4.28)`: wreath from carry point `pos+ry(yaw−2.22)(.22, 1.02+.008·sin(4π·cycles), −.21)` to `hung` (+ z bulge `.074 sin(π·up)`);
  hand contacts on wreath `(−.180,−.105,.027)` and `(.108,.173,.027)`; hands release `beat(τ,4.92,6.22)`.
- Step back: `away=beat(τ,6.80,8.65)`, `delta=(−.27,0,.116)`; left foot in first half, right in second, foot arc `.069 sin(π f)`; look back `(.06+.46·away)`.
- Pivot `beat(τ,9.25,10.85)` to `atan2(−.84,.5426)+2π`; exit τ>10.85 along `heading=unit(−.70,0,.714)` at `.89·rampIntegral(τ−10.85,.68)`;
  facing blends to heading over 10.85–11.65; outbound gait offset `.53 + (seed&1 ? 0 : .5)`. Hips `−.060+.005·stride·cos(4π cycles)`, lean `.055+.055·up·(1−pivot)`.

### 3.8 Nativity — Story::Nativity, plate 4 (lens `{275,1020,2.20}`), and visiting mangers
See §5 for layout. Visiting manger (`Guest::Nativity`, rolled in `visits()` on Quiet/Snowballs/etc. cards of plates 2, 26, 29 except Bears/Deer stories):
the whole `nativity()` output is re-staged `moveStage(origin=lens4.ground(879,542), dest=cam.ground(mark), scale)` with marks
plate 2 `(724,583, .126)`, 26 `(673,414, .33)`, 29 `(947,424, .31)` (4 `(624,519,.32)` for Snowman card). Positions scale about the origin; draw scale ×mark.z
(i.e. a miniature crèche). Uses card time `s.time`. Bears/reindeer never co-appear; manual bear calls are deferred.

### 3.9 Evergreen Express — Story::Express, plate 24 station, lens `{211,900,3.80}`
- **Locomotive** (village `train()`): `center=ground(640,456)`=(0,0,−13.96); `edge=|ground(1280,456).x|`=9.93; track pieces every 2.7 m.
  `dist = phase(1.56·t + edge + 4.9, 2·edge+25.4)` (loop 45.25 m → **29.0 s**, constant 1.56 m/s, no stop); `engine=center+(dist−edge−5,0,0)` (travels +x).
  Tender at −4.25 m, coaches at −8.02 and −12.57 m.
- Drivers r=.50 at x −1.24/−.16/.92, axle y `.121+.50`; rotation `a=−dist/.50` (+π/2 on the −z side: quartering); crank .19;
  coupling bar at −1.24; main rod pin at −.16, length 1.59 to crosshead at y .68: `dx=sqrt(1.59²−dy²)`, rod `rz(atan2(dy,dx))`;
  truck wheels r=.302 at x {2.22,−4.98,−3.52,−9.45,−6.59,−14.00,−11.14}, `rz(−dist/.302)`.
- Cab lever bone 1 `rz(.25·adjust)`, `adjust=.5−.5cos(2π·phase(t,60)/12)`; engineer (DriverActor) seated at cab[4] (−2.045,1.237,.268), yaw 1.24, deck .854,
  lean `.095+.036 adjust`, look `.21−.38 adjust`, left hand on lever, right on cab[3].
- Passengers: 3 per coach at `car+(−.48+(k−1)·.95, 0, −.02)`, seated (seat 1.16, deck .90, yaw π/2), models `{Guest,DriverActor,Clerk}[(k+coach)%3]`.
  Waving seat: `seats=hash-ish(seed)`; per coach `wavingSeat=seats%3; seats/=3`; waver look −1.26, torso −.72, right hand
  `(−.36, 1.16+.86+.062 sin(.84t+coach), .12+.093 sin(beat))`, `beat=(coach?4.68:5.30)·t+1.4·coach`.
- **Smoke**: 16 puffs, life 2.75 s, vent `engine+(1.28,2.59,0)`; `age=phase(t+k·life/16+.021(seed%11), life)`, `curl=sin(3.8age+seed%5)`;
  `p=vent+((−1.56−.34)age+.045age·curl, .94age−.064age², .024age·curl)`; scale `.28+.66age`; opacity `.98·ease(u/.038)·(1−ease((u−.34)/.66))`; roll `rz(.37curl)`.
- **Depot performance** (same card; detail in `elves-sled-depot.md`): two elves, Elf gait actors 45/46, `world(p)=(−.90,0,−18.60)+ry(−.52)(p)`.
  Electrician (#0, right-handed) pays out a 32-link light string with 12 lamps from x −3.23→−1.55 in four eased spans `1.5+5k … 4.85+5k`;
  jeweler (#1) hangs 4 glass drops: per 6-s job pick .90–1.76, lift 2.06–3.88, release 4.52–5.50; shuffles between pins over `6k−.7…6k+.86`.
  Retreat/inspect: electrician 22.0–25.1 (`+(−.63,0,.60)`), jeweler 25.6–28.1 (`+(.54,0,.60)`). Clock clamps at 40 s then idles `40+fmod(t−40,900)`.
  Elf colours (workshop shader, linear multipliers): #0 red trousers (.63,.039,.034), green coat (.076,.26,.116), red hat; #1 green trousers (.025,.35,.095), red coat (.41,.069,.050), green hat.
- Optional background guest on this card (`Guest::Cutter` or `Guest::Sled`, §4.3).

### 3.10 Lantern Village (plate 31, lens `{375,930,1.85}`) — Claudia's lantern exchange (for completeness)
26-s loop. Courier-type adult (6) west home `ground(251,548)`, Claudia east home `ground(1030,498)`; meeting `ground(620,525)`, marks ±.475 x.
Out `.4–8.2 / 1.9–9.3`, back `15.4–23.3 / 16.2–24.2` (`travel` accel .86 s); face across 7.8–9.05 / 9.0–9.95, turn back 14.1–15.4 / 14.8–16.1, face out 24.3–25.85.
Greeting wave of the free hand; both inside hands reach the lantern bail `meeting+(0,1.10,.16)` over `span(10.15,11.95)·(1−span(13.72,15.10))`;
ownership flips at beat 12.85 every loop. Lantern 10 scale 1.24, swing `rx(.13·moving·sin(2π·cycles−.39))`. Child 5 shuttles a parcel (prop 16, .72) on a 34-s loop
`ground(333,511)↔ground(1007,486)` (out 1–14.5, back 17.4–30.9), both hands at box ±.126. Gait periods quantised: `period=6188/round(6188/period)`.

## 4. Horse + cutter, towed sled

### 4.1 Horse walk (`walkingHorse(root, distance, t)`; Muybridge *Animal Locomotion* pl. 567 "horse walking, pulling", analytic)
Horse faces +x, horse-left = −z. Constants `stride=1.50 m`, `speed=1.18 m/s` (cycle 1.27 s), `duty=.635` (always ≥2 hooves down).
Leg pack order k: 0 RF, 1 LH, 2 LF, 3 RH; `touchdown={.75, 0, .25, .5}` → LH 0, LF .25, RH .5, RF .75 (lateral-sequence walk).
```
cycle=distance/1.5; θ=2π·frac(cycle)
body: y=−.086+.012cos(2θ−.46); sway z=.014 sin(θ+.28); R=rz(.015 sin(2θ−.6))·rx(.021 sinθ)
per leg: u=frac(cycle−touchdown[k]); v=sat((u−duty)/(1−duty)); wave=max(0,sin πv); arc=1.25·wave³/(.25+wave)
 hoof angle = u<duty ? .062(1−quintic(u/.084)) − .40·quintic((u−duty+.14)/.14)
                     : −.40(1−quintic(v/.83)) − .10arc + .062·quintic((v−.53)/.43)
 pivot      = u<duty ? mix(−.088,.088,quintic((u−.18)/.20)) : mix(.088,−.088,quintic((v−.22)/.55))   // heel→toe rocker
 hoof x = j.x+.060 + 1.5·(duty/2 − u + swingAdvance(v)) + pivot;  y = (hind? .145 : .172)·arc·(1.2−.4v);  z += ±.018·arc
 pastern = angle + .32·sin²(π·sat(u/duty)) − .15·arc
quintic(u)=u³(10−15u+6u²); swingAdvance: half-cosine accel ramp r=.34, constant middle, mirrored (C² join with stationary hoof)
```
Leg IK (3 segments hip→knee/stifle→fetlock): `slack=l1+l2+l3−|fetlock−hip|`; `share = hind ? .67−.12arc : .45−.13arc`;
fore cannon folds back under the knee, hind folds forward below the hock (`knuckle` with bend ±x). Limb root positions (HorseLimbsBind): fore (.57,1.405,±.182), hind (−.66,1.39,∓.181).
Head/neck: `nod=.083 sin(2θ−.81)` (twice per stride) at neck base (.47,1.48); head bone 13 extra `rz(−.033 sin(2θ−1.48))`;
neck chain 2–4 blend `neck={.31,1,1}`, lag `.10 sin(2θ−1.55−.28i)`, roll `rx(.084 sin(θ−.48i))`. Tail root 14 `rx(.13 sin(θ−.64))·rz(.055 sin 1.9t)`, tail 6 `rx(.16 sin(θ−1.7))`.

### 4.2 Cutter (Story::Cutter, plate 26, lens `{235,960,2.27}`)
`center=ground(640,494)`=(0,0,−8.41); `edge`=5.61; `distance=phase(1.18t+edge+4.6, 2edge+9.8)` (21.0 m loop, **17.8 s**); `seat=center+(distance−edge−5,0,0)`;
horse root `seat+(3.02,0,0)`. Driver (DriverActor) seated at `seat+(−.56,0,.03)`, yaw π/2, seat .838, deck .50, lean `.069+.020 sin(2θ−1.31)`, look `.05 sin .83t`,
torso `.023 sin(θ−.36)`; hands `(±.151, 1.207+.021 sin(2θ−1.27+.14k), .36+.032 sin(2θ−.9))`.
Harness lines (straight segments): trace `seat+(1.11,.548,∓.486)` → horse chest `(.645,1.335,∓.316)`; tug `seat+(3.26,1.21,∓.439)` → saddle `(.24,1.356,∓.376)`;
reins hand → sag point `mix(hand,fairlead,.48)−(0,.135,0)` → fairlead `(−.27,1.42,∓.362)` → `mix(fairlead,bit,.57)+(0,−.071,∓.069)` → bit on head bone 13 `(1.30,1.715,∓.107)`.
Sign `CutterSign` at `ground(1002,455)` yaw −.08 (seeded post growth).

### 4.3 Background transport guest (plates 24 Express, 29 Snowballs)
`key=hash'(seed ^ plate·0x9e3779b9)`; row `(24? 496 : 435)+key%5`; `center=ground(640,row)`; scale `.79` (24) / `.59` (29); yaw `key&16 ? π : 0`;
`half=ground(1280,row).x/scale+9`; one crossing of `2·half/speed` s starting at `arrivalClock = t − (3.5 + .1·(hash(seed^0x462ac55)%43))`.
**Cutter**: as 4.2 at 1.18 m/s. **Towed sled (loaded sled puller)**: Guest adult, Loaded gait seeded by `key`, `period += .10`, `walkerSpeed=1.04`;
`load=.5+.5 sin(2θ−.61)`; hips `−.091+.011cos 2θ`; lean `.13+.04load`; look `−.13cos(θ/2)`; feet `(±.135)`, bootLift .123; towing hand `(key>>5)&1`
held behind at `(±.245, .904+.021load, −.201−.028load)`; 8-link towline 1.29 m sagging by `(.058+.162(1−load))(1−2i/7)`, chord solved to the toboggan eye `(.688,.419,0)`;
child seated on the toboggan (riddenSled).

## 5. Nativity layout (`town::nativity`, plate 4)
`center=ground(879,542)`=(1.969,0,−8.404); `scale=.90`; `offset(p)=center+p·.9`. All figures scale .9.

| item | model | placement / pose |
|---|---|---|
| shelter (log posts + roof) | 12 | at center, scale .9 |
| crib / infant | 11 | `offset(0,0,.23)`; bone1 breathing `y=.0028(1+sin 2.43t)`; bone2 head turn `ry(.021 sin .41t)` about pillow (.145,.504,.011) |
| hanging lantern (light source; no separate animated star in code) | 10 | `offset(−.96,1.61,.28)`, scale 1.28·.9 |
| Mary — kneeling low | 3 | `offset(−.49,0,−.01)`, yaw .73; `begin(feet (.095,0,.21),(−.11,0,.16), squat .43, lean .29+.035 sin .24t, twist .06, look .31, nod .42, sway .12)`; bone 15 reset; soothe `s=.5−.5cos .48t` (13.1 s): left palm `mix(shoulder0+(.018,−.33,.25), offset(−.095,.52,.23), .75s)` (hand to infant); right `rest(1,.073+.032s)` |
| Joseph — standing with staff | 4 | `offset(.60,0,−.15)`, yaw −.76; `begin((.11,0,.04),(−.10,0,−.08), .039, .074, −.07, −.19+.11 sin .23t, .26, .09)`; left palm `shoulder0+(.08,−.21,.23)` grips staff (prop 17 standing at `(hold.x,0,hold.z)`); right alternates `rest(1,.10)`↔`shoulder1+(.09,−.165,.23)` by `.5+.5 sin .32t` |
| lamb | 13 | start `offset(1.92,0,.71)`, scale .819, yaw −2.82 → travels along `ry(−2.82)(1,0,0)=(−.949,0,.316)` (toward the manger side, slightly camera-ward), ≈0.89 m local |
| three Magi with gifts | 22,23,24 + gifts 25,26,27 | see below |

**Magi** k=0..2: final marks `offset({(−1.63,0,.67), (−2.38,0,.13), (−3.18,0,.36)}[k])`; approach `curve(t, 1+1.85k, 6.2+1.85k)` from `−.84` x / `+.12` z
(walk in, Loaded gait, width .098); yaw `yawTo(center−at)−.17`. `beat=.5+.5 sin(.32t+2.11k)`; offer `curve(t,7.2+4k,9.5+4k)·(1−curve(t,12+4k,15+4k))` (presented in turn);
`bow=.047+.17offer+.037beat+(k==0?.08:0)` (first Magus kneels lower); `begin(squat bow, lean .10+.57bow, twist .045, look .07 sin(.29t+k), nod .19+.73bow, sway .045beat)`;
gift held two-handed at `(0, shoulder0.y−.285+.038beat+.09offer, .285+.032beat+.11offer) ± (.090,0,0)`, prop at hand midpoint −(0,.026,0).
**Lamb** (`sheep.hpp`, Silva et al. 2024 ovine stance): faces local +x; legs LH(3–5) LF(6–8) RH(9–11) RF(12–14), hoof = `j[5+3k]+(.013,−.05,0)`.
`period=.89`; `distance(t)` = two walking bouts `.200·(rI(t−.62,.53)−rI(t−3.64,.53)) + .148·(rI(t−9.12,.53)−rI(t−11.08,.53))`, clamped t≤13 (time frozen at 14 s for travel).
Leg k phase `u=frac(t/.89 − .25k)`, duty hind .665 / fore .635; stance mark world-locked (`mid=t+(.5duty−u)·period`); swing quintic smooth, loft `arc²·min(.052,.29Δ)`, hoof roll `rz(−.20 sin(2πsw)·arc²)`.
Body `(0,.34,0)+(0,−.006+.004act·cos2β+.0016breath, .006act·sinβ)`; graze `curve(4.20,5.52)·(1−curve(7.45,8.65))`, then every 11.7 s `curve(p,.32,1.76)·(1−curve(p,7.4,8.8))`;
neck `ry(.42scan)·rz(−1.72graze…)`, head `ry(scan)·rz(−.98graze…)`, `scan=.24 sin(2π·clock/11.7)(1−graze)`. Verified: ≥2 hooves down, lock drift < .4 mm, ≥0.14 m clearance to people & crib.

## 6. Determinism & seeding
- Every pose is a pure function of `(story, plate, time, seed, camera)`; no integrators or persistent state → exact reverse seek (study: all 45 tracks replay bit-identically).
- Seeds: gait `style(kind, actorId, visitSeed)` (town: model id + `s.seed`; market: model id + round `key`; sled: model + lane `key`; elves 45/46 + seed).
  Clock offsets: Santa `(seed%23)·.21 + 8`, Lantern `+12`, Gifts strollers `phase+(seed%19)·.21`, road turn side `((seed>>(lane+2))^lane)&1`.
  Claudia outfit `hash(seed^0x434C4155)%3`; market `busy/side/models` per 84-s round from `hash(seed+0x9e3779b9·n)`; wreath `arrive=4.75+.12(seed%5)`, exit foot `seed&1`;
  train waving seats from `seed` (hash prefix `x^=x>>16; x*=0x7feb352d; x^=x>>15`); smoke `.021(seed%11)`, `seed%5`; mill `.17(seed%7)`;
  transport lane `hash'(seed^plate·0x9e3779b9)`; guest arrival `3.5+.1·(hash(seed^0x462ac55)%43)`; guest pick in `visits()` (`ticket=hash(seed^0x379df781)`, `ticket%100<54`).
- Street occlusion (plates 11/25): photo occluders encoded as ground-contact rows in `streetDepth` (2× res); actor fragment clipped if `z > lens.z·lens.x/(contact+340−lens.y)+.005`.
