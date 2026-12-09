# Wildlife & Flying — Motion Specification (from Winter Postcards 1.4.5, MIT)

Source files: `Code/WinterJourney/Wildlife/{wildlife.hpp, forest_routes.inl, meadow.inl, forest_stars.inl, forest_check.cpp, Build/rigs.inc, polar_wardrobe.hpp, photo_trees.hpp}`, `Tracks/yeti.{hpp,hlsli}`, `visits.hpp`, `Fire/check_meadow.cpp`, `Cast/sheep.hpp`, `Cast/cast.hpp` (sleigh Santa), `journey.hpp`, `route.hpp`, `trail_study.hpp`.
The values in "derived" tables come from compiling the upstream headers (seed 0) and are for cross-checking. They are not separate constants.

---

## 0. Conventions and shared helpers

**World.** Metres. The camera is at the origin and looks down -z. y is up and the ground is y=0. The picture is 1280×600 px.
`Camera{horizon,focal,eye}`:
- `at(px,py,depth) = ((px-640)*depth/focal, eye+(horizon-py)*depth/focal, -depth)`
- `ground(px,py) = at(px,py, focal*eye/(py-horizon))` with y forced to 0 (py must be greater than horizon)
- `project(p) = (640+p.x*focal/(-p.z), horizon+(eye-p.y)*focal/(-p.z), -p.z)`

`lensFor(plate)`: 4→{275,1020,2.20}, 23→{243,1000,2.0}, 26→{235,960,2.27}, 29→{245,1030,1.96}, others (2, 5, 14, 21, …)→{190,1020,2.14}.

**Rotations.** Each `Rot` stores its column images.
- `ry(a)`: +z→(sin a,0,cos a). **yaw = atan2(dx,dz)**, so yaw 0 faces the lens (+z) and +π/2 faces screen-right (+x).
- `rx(a)`: +z→(0,-sin a,cos a). A positive angle pitches the nose **down**.
- `rz(a)`: +x→(cos a,sin a,0), which is roll.

Rig forward is +z, so **+x is the animal's anatomical LEFT**. The lamb is the exception: its forward is +x and its left is -z.

**Helpers** (all inputs are seconds or dimensionless):
```
sat(x)=clamp(x,0,1); ease(x)=smoothstep: x=sat(x); x*x*(3-2x); mix(a,b,f)=a+(b-a)f
gate(t,a,b,c,d)=ease((t-a)/(b-a))*(1-ease((t-c)/(d-c)))          // rise a→b, fall c→d
rampIntegral(t,D)= t<=0?0 : t>=D? t-D/2 : D*u^3*(1-u/2), u=t/D     // ∫ of smooth 0→1 speed ramp
wrap(x,d)=x-d*floor(x/d)
hash01(u): u^=u>>16;u*=0x7feb352d;u^=u>>15;u*=0x846ca68b;u^=u>>16; return (u>>8)/2^24
shuffleKey(x): same mix, returns 32-bit
personality(seed,k,salt)=seed^((k+1)*0x9e3779b9)^salt
visitClock(t,seed)=t*(.95+.10*hash01(seed^4908))+.65*hash01(seed^81)   // per-visit tempo & phase
```
**Two-bone IK** `chain(root,end,pole)`: law of cosines. `along=(l²-r²+d²)/(2d)` and the knee is at `root+u*along+v*sqrt(l²-along²)`. `v` is the pole vector made orthogonal to the root→end direction, and d is clamped to [|l-r|+1e-4, l+r-1e-4]. The pole is (0,0,-1) for fore legs and (0,0,+1) for hind legs and biped legs. Biped arms use pole (side*.3,-.1,-1).

**Pose.** There are 17 bone frames (`Frame{Rot r; V offset}`, `attach(bind,to,R)` → offset = to - R*bind). There are 19 bind points (17 and 18 are extra sites). `world` is the root position, `yaw` is the heading and `scale` is uniform. A posed local point is `world + ry(yaw)(bone(bind)*scale)`.

---

## 1. Rigs

Model ids are `Sow=0, Cub=1, Hind=2 (adult reindeer), Calf=3, Walker=4 (Yeti), Snowy=5 (owl), Harnessed=6 (sleigh reindeer), Trace=7 (harness strap), CrownStar=8`. The second cub uses wardrobe slot **9** (see §5).

### 1.1 Bone semantics (quadrupeds, rig units at scale 1)
| idx | role | idx | role |
|---|---|---|---|
| 0 | body/pelvis pivot (root) | 9,10,11 | hind-L hip, stifle, hock/paw |
| 1 | neck base | 12,13,14 | hind-R |
| 2 | head (poll) | 15 | eyelid = head frame + head(0,-.038*blink,0) |
| 3,4,5 | fore-L shoulder, elbow, paw/hoof (ankle) | 16 | tail root |
| 6,7,8 | fore-R | 17 / 18 | bear nose tip / bear brow (bind-only sites) |

Hierarchy: 0 → {1 → 2 → 15, 16, limbs}. Limb frames come from IK; they are not FK children.

### 1.2 Bind points (x,y,z) — `rigs.inc` (limbs: root → mid → ankle)
- **Sow**: j0 (0,.81,-.10), j1 (0,.88,.39), j2 (0,1.052,.943); fore (±.235,.86,.42)→(±.268,.465,.28)→(±.267,.098,.456); hind (±.255,.79,-.655)→(±.268,.485,-.475)→(±.267,.098,-.72); tail (0,.95,-1.0), nose j17 (0,1.046,1.42), brow j18 (0,1.287,1.009). Segments fore .420/.407, hind .354/.458, neck .579; nose→tail 2.42.
- **Cub**: j0 (0,.62,-.10), j1 (0,.68,.24), j2 (0,.795,.625); fore (±.201,.67,.311)→(±.223,.367,.214)→(±.222,.078,.347); hind (±.219,.645,-.485)→(±.223,.398,-.336)→(±.222,.078,-.53); tail (0,.746,-.704), nose (0,.789,.957), brow (0,1.076,.661). Segments .319/.318, .288/.374, neck .402.
- **Hind = Harnessed**: j0 (0,.99,-.10), j1 (0,1.028,.387), j2 (0,1.602,.937); fore (±.169,1.079,.341)→(±.190,.614,.202)→(±.193,.102,.363); hind (±.183,1.033,-.552)→(±.190,.648,-.314)→(±.193,.102,-.571); tail (0,1.18,-.732). Segments .486/.537, .453/.603, neck .795; nose site j2+(0,-.138,.417). **Calf** = Hind ×**.83** uniformly (nose offset ×.91).
- **Walker (Yeti)**: hips j0 (0,1.03,0), neck (0,1.69,.047), head (0,1.84,.096); legs b3–8 (±.193,1.01,-.024)→(±.201,.573,.118)→(±.198,.126,-.035) (.460/.472); arms b9–14 (±.368,1.614,-.012)→(±.525,1.233,-.121)→(±.542,.894,.052) (.426/.381); palm grip L (.542,.799,.085), R mirrored.
- **Snowy owl**: body b0 at origin, head j2 (0,.118,.16); wings b3–5/6–8 (±.09,.08,.052)→(±.393,.105,.12)→(±.59,.089,.067) (.312/.205; span 1.18).
- **Lamb** (`cast_bind.inc`[13], forward +x): body (0,.34,0), neck (.196,.402,0), head (.382,.519,0); legs k0 LH (-.221,.343,-.099)→(-.273,.174,-.119)→(-.228,.05,-.129), k1 LF (.179,.343,-.099)→(.218,.174,-.119)→(.172,.05,-.129), k2 RH (-.179,…,+.099)→(-.231,.174,.119)→(-.186,.05,.129), k3 RF (.221,.343,.099)→(.26,.174,.119)→(.214,.05,.129); hoof contact = hoof+(.013,-.050,0).

### 1.3 Show scales (`actor()`)
Main story (Bears@23, Deer@4, Yeti@29/22): Sow .81, Cub .50/.44, Hind .70, Calf .48/.41, Walker .67; other hosts ×**.78**; then cap `laneWidthPx*m/px*(Walker?.27:.14)` and, if lane.depth<6, `m/px*(depth*13+22)`. Overrides: Yeti@4 .90 (cadence .94 s); Yeti@29 .84 (guest .97). Crossing guests (true metres): Sow 1.12, Cub .76/.68, Hind .98, Calf .80/.72, Walker .94 (plate 2 ×.70). Sleigh reindeer .66, Santa .83, sleigh 1.0; owl .79 (plate 21 or lane.y≥30 & width≥200), .36 (lane.y<30), .44 (width<200); lamb .819; star 1.12; workshop Yeti 1.22. Derived nose→tail: sow@23 1.96 m, cubs .83/.73 m, reindeer@4 1.17 m; Yeti@29 head ≈1.55 m.

---

## 2. Gaits

### 2.1 Generic footfall engine (`step`) — bears, reindeer guests, Yeti
**Periods** `period`: Walker 1.09 (or cadence), Calf .72, Cub .85, Hind 1.10, Sow 1.28 s. `stridePeriod=period*(Walker?1:(nursery?.71:.86)+.15*hash01(personality(herdSeed,k,872)))`; `strideOffset=Walker?0:hash01(personality(herdSeed,k,671))`; `herdSeed=seed^0xfb7ec2a5` for deer else seed.
**Onsets** quadruped `{.83,.33,0,.50}` for LF,RF,LH,RH; biped `k*.5`. Contact occurs at stride fraction **1-onset** → **LH 0 → LF .17 → RH .50 → RF .67** (lateral-sequence 4-beat walk; hind lands .17 cycle before the ipsilateral fore). **Duty** Walker .62, Calf .57, else .66.
```
phase=wrap(t/per+onset+offset,1); u=sat((phase-duty)/(1-duty))       // swing progress
landing=t+(.5*duty-phase)*per                                        // mid-stance time
x=route(landing).p+ry(yaw)(foot*scale); z=same at landing+per        // foot=bind ankle, y=0
travel=|z-x|/scale; lift=min(Walker?.155:Calf?.19:.135, .37*travel)
sole=mix(x,z,ease(u)); sole.y+=scale*lift*sin²(πu); soleYaw=yaw0+ease(u)*Δyaw
energy=max_k sat(travel_k/.34); beat=2π*wrap(t/per+offset,1); clock=wrap(t,1800); shift=2π*hash01(seed^(k+28))
body = rz(energy*(biped?.043:.019)*sin(beat)+.008 sin(clock+shift))
     * rx(-1.20*stand + .024*energy*cos(2beat) - .098*play - .165*ask + .065*answer)
pivot= mix(j0,(j9+j12)/2,stand)                                      // bear rears about hind hips
root = pivot + ((biped?.031:.014)*energy*sin(beat), -.038+.007 sin(1.5clock+shift)+.018*energy*cos(2beat)+.025*play, -.145*stand)
```
Planted feet are world-fixed (sampled at mid-stance). **Root drop**: per support limb lower `root.y` by `max(0,h.y-e.y-sqrt(reach²-dx²-dz²))`, `reach=.998*(upper+lower)`. Paw in swing `ry(soleYaw-bodyYaw)*rx(-.14*swing*energy)`.
**Head**: `seek=.105 sin(.79c+shift)+.07 sin(.39c+shift)`; quadrupeds add `attention` (period 5.2+4.5h, random sign, amplitude .21+.21h, gate(.04,.79,1.79,2.85)). `neckTilt`: biped .038 / bear .35sniff+.32stand / deer 1.90graze. `headTilt`: biped .015 / bear .45sniff+.84stand / deer .85graze, plus `.041energy*cos2beat+.028graze*sin3.1c-.11play`. Neck yaw `seek*(graze>.02?.18:.44)`, head yaw `look*(1-.62graze)`, `look=seek+.32stand*sin1.44c+.20young*sin.61c`. Graze: bisect tilt scale so muzzle `(0,-.138,.373)` (calf ×.91) sits at y=`.057+.008 sin2.83c`.
**Biped**: `look=.52seek+clamp(lens,±.78)*ease((π-|lens|)/.65)*(.13+.87glance)+.32clamp(Δyaw(t+.48),±.68)`, `glance=gate(wrap(t+1.05+.6h,9.7),.45,1.90,4.35,5.95)`, neck .32look. Arms: `swing=.21energy*cos(beat+kπ)`, hand target `bones0(wrist)+(side*.023,.018energy,swing)`, wrist `rx(-.9swing)`.
**Blink** interval 3.2+1.31h, `gate(u,0,.067,.097,.181)`, lid -.038. **Bear tail** `u=wrap(t+1.04h+1.14k,4.93+.43k)`, `flick=gate(u,.06,.41,2.15,2.66)`, `w=u(7.5+.71k)`, `rx(-.09+flick(.45+.49 sin w))*ry(.59flick*sin(w+.55))`; others `ry(.17 sin(2.1c+shift))`. **Calf skip** `pc=wrap(t+2.42k,10.9)`, `play=gate(pc,1.15,1.55,1.85,2.22)(1-rest)`, `hop=max(0,sin(π sat((pc-1.52)/.47)))(1-rest)`, root +.155hop*scale, soles fore +.085hop / hind +.049hop.

### 2.2 Rest/go clocks
`score` (nursery, Yeti): `t=visitClock`, cycle 30, brake 1.15, stop 6.8, resume 17.6; `dist=lap*(30-17.6+6.8)+u-rampIntegral(u-6.8,1.15)+rampIntegral(u-17.6,1.15)`; `restTime=u`, `rest=gate(u,6.8,7.95,17.6,18.75)`.
`familyScore` (other bears/deer, per track): `tempo=.80+.31h`, `cycle=23+8h`, `beat=t*tempo+cycle*wrap(.29k+.52h,1)`, `brake=.80+.86h`, `rest=6.7+4.7h`, `go=6.8+rest`, `path=1.16*[lap(cycle-rest)+u-rampIntegral(u-6.8,brake)+rampIntegral(u-go,brake)]`; cue clock maps the rest window onto 6.8→17.6. Acts on restTime: Sow stand gate(8.6,10.8,14.7,16.6); Hind graze gate(8.2,10.0,15.8,17.35); Calf graze .65gate(9,11.6,14.5,16.6); bear sniff gate(7.3,8.15,9.2,10.5)+.23(1-rest)(.5+.5 sin(1.31c+shift)).
`passingClock(t,start,hold,brake,recovery)`: monotone warp — clock stops for `hold`, then catches up with no velocity jump.

### 2.3 Polar night — plate 23 nursery (`shoreRoute`, `familyAct`)
Sow k0 (.81) + cubs k1 (.50), k2 (.44); stride factor .71 (≈1.02/.61/.68 s). Centre `C=ground(640,494)=(0,0,-7.968)` (8.0 mm/px). Clock `t=visitClock(time)` then a private pause: `pass=floor((t-22.3)/30)`, `start=30pass+22.35+{3.60,7.25,.10}[k]+.35h`, `shorePause(hold=.68+.21h, brake .43, catch-up 1.23)` (lost distance shared before/after).
```
u=wrap(t,30); d=u-rampIntegral(u-6.8,1.15)+rampIntegral(u-22.4,1.15)
θ=π*(lap mod 2)+(d-6.8-.575)*π/14.4                // half ellipse per 14.4 s walk
p=C+((1.72+flank)sinθ+along*cosθ, 0, (.81+flank)cosθ-.88*along*sinθ+stagger)
Sow: along=-1.37, stagger=-.095
cub: along=mix(.245-(west?.34:.25)*home, 1.51-.21social-.21close, outsideLane); stagger=mix(.016,.104,outsideLane)
swap: pt=wrap(t-23.55,60); swap=pt<30?ease(pt/11.2):1-ease((pt-30)/11.2); outsideLane=k1?swap:1-swap
flank=(k1?-.40:+.40)*sin(π swap)                   // cubs pass on separate arcs
shoreBeat: west=wrap(t,60)>=30; nearCub=west?2:1; play=u-(west?6.15:0); rub=u+(west?9.4:0)
```
Rest at θ=0 (front, "east", even lap) or θ=π (back, "west", odd lap) for u≈6.8–22.4 (15.6 s), then a 14.4 s half-ellipse walk (radii 1.72 m x, .81 m z); family strung along the tangent. During swaps the heading is each cub's own track tangent (no sideslip). Facing: `social=gate(u,4.8,7.8,20.9,24.2)`, `turn=gate(u,6.1,8.18,20.2,23.1)`; rest yaw → `side*{1.49,1.50,1.44}[k]` (side +1 even lap, -1 odd: profile view); near cub → `-side*1.48` by `home=gate(rub,14.15,17.40,20.54,23.28)`; other cub → `-side*1.50` by `turn`.

| u east lap | u west lap | act |
|---|---|---|
| 4.8–7.8 | same | gather, turn to profile |
| 7.3–10.5 | 10.95–13.94 | Sow sniff (west: gate(10.95,11.97,12.55,13.94)) |
| 8.35–10.62 | 14.50–16.77 | **Cub 1 paw-tap** `tapBeat(play,1)=gate(8.35,9.28,9.84,10.62)` |
| 11.50–13.98 | 17.65–20.13 | **Cub 2 answers** `gate(11.50,12.43,13.12,13.98)` |
| 8.6–16.6 | 12.20–20.75 | **Sow stands** gate(8.6,10.8,14.7,16.6) / gate(12.2,14.4,18.7,20.75) |
| 16.8–21.41 | 7.40–12.01 | **Sow nuzzles near cub** `caress=gate(rub,16.8,18.22,20.14,21.41)` |
| 22.4→ | | walk half-circle to opposite rest |

Cub sniff ×(1-gate(7.65,8.31,14.32,15.12)) east, 0 west; cub attention ×(1-gate(restTime,5,7.5,21,24)).
- **Tap ("wrestling")**: asker body `rx(-.165ask)` (chest rears), neck -.21ask, head -.25ask; answerer `rx(+.065answer)`, neck +.08, head +.07. Near forelimb (`nearFore=sin(yaw)>0?R:L`) IK to sibling's chin `j2+(∓.059,-.046,.268)`; toe `j5+(0,.0432,.1728)`, paw `rx(-.37f)`, blend f, clamp .997 reach.
- **Caress**: Sow neck (j1→j2) + head (j2→nose j17) as two rigid links to `cubBrow=j18_cub+(0,-.022s,.070s)`, `s=gate(rub,18.25,19.18,19.35,20.10)` (stroke along forehead); upper solution (poll above), blend directions by f. Near cub leans `lean=caress(.76+.24cos(3.1(rub-19.2)))`: neck -.18lean, head -.27lean; face yaw ×(1-.83attend).
- **Stand**: body `rx(-1.20stand)` about hind-hip midpoint, root z -.145stand; fore paws tuck to `bones0(shoulder+(±.035,-.48,.021))+(0,-.08,.12)`, paw `rx(.63stand)`, no support constraint.
- **Not upstream**: no rolling or belly-sliding exists in 1.4.5; play = tap exchange, stand, nuzzle, sniff, lane swap. Additions must keep planted feet.

### 2.4 Bears plate 29 and the generic family loop (`route()` default)
Lane 29 is `{75,1210,y=489,depth=14 px}`. A width over 650 px gives a trio and a width over 270 px gives a pair.
```
th = path*(2π/38.4) - 1.22 + .32(hash01(seed^176)-.5) - k*(family?.075:.40)
young: th += .083 sin(path*(Calf?.91:.56)+k)
trio corridors: mid = left+w*{.790,.452,.169}[k], rx = w*{.10,.087,.077}[k]
pair: mid = left+w*{.735,.255}, rx=.108w ; non-family: mid=centre, rx=w*(w>650?.334:.25)
x = mid + rx sin th ;  y = lane.y + depth cos th + {0,-1,+1}[k]*.48*depth   (pixels)
p = ground(x,y); yaw from a ground tangent probe 0.075 rx/rz ahead
```
Plate 2 overrides the Walker and deer to `mid=680, rx=15`. On plate 29, deer use y-40 and the Walker uses `forestLoop`.
At plate 29 (non-main) the scales are Sow .632 and cubs .39/.343, with stride periods ≈1.21, .74 and .80 s.

### 2.5 Reindeer crossing — plate 4 meadow (`meadow.inl`)
**Cast.** Hind k0 (.70), older calf k1 (.48) and younger calf k2 (.41). The origin is `O = ground(830,542) = (1.566,0,-8.404)`. The clock is `visitClock`, plus a per-deer `meadowClock`:
- `start = 40*lap + {34.15,20.13,28.42}[k] + .63h`
- `passingClock` with hold .42+.47h, brake .48, recovery 1.44

**Blocking.** The loop is 40 s and positions are metres relative to O. E is yaw +1.57 and W is -1.57. Between marks, x, z and yaw are eased.

Hind marks:
```
0(-1.84,-.33,E) 2(=) 4.6(.48,-.33,E) 6.7(.48,-.33,W) 10.8(-.55,-.33,W) 13.15(-.55,-.33,0)
15.1(-.55,.04,0) 16.5(=,W) 19.7(=,W) 22(=,E) 23.8(-.14,.04,E) 28.2 31.9(=) 34.5(=,W)
37.15(-1.84,-.33,W) 39.1(=,E) 40(=,E)
```
Older calf (k1) marks:
```
0(-.79,.22,E) 2 4.35(1.31,.22,E) 5.85 7.05(=,W) 9.97(-2.06,.22,W) 10.55 12.4(=,E)
14.9(-2.06,.055,E) 20.1 22.4(-1.52,.10,E) 24.3(=,W) 25.6 27.5(-2.06,.055,W) 29(=,E)
31.5(-1.62,.22,E) 37 39(-.79,.22,E) 40
```
Younger calf (k2) marks:
```
0(.23,.22,W) .75 1.70(=,E) 3.9(3.00,.66,E) 5.12(=,W) 7.60 10.67(-.72,.22,W) 12.2(=,E)
15.8(1.32,.12,E) 18.1(=,W) 28.4 30.65(.78,.18,W) 32.3(=,E) 34.35(1.32,.12,E) 36.1(=,W)
36.7 39.6(.23,.22,W) 40
```
- The whole stage is then rotated rigidly about O by **ry(.55)**, and .55 is added to yaw.
- From u≥28.4, k2 takes a detour round the east tree. These marks are already rotated: `28.4(rot(1.32,.12),W+.55) 29.9(.53,-.58,-1.48) 30.7(.53,-.58,-.12) 32.6(.31,.96,-.12) 33.4(.31,.96,1.38) 35.5(1.90,1.21,1.38) 36.7(1.90,1.21,-1.76) 38.35(.75,.96,-1.84) 39.12(.62,.35,-1.64) 39.95(rot(.23,.22),W+.55)`.
- Social offset: `p += (.83*clearance, 0, -.91*social)`.
  - k0/k1: `social = gate(u,7.9,12.6,35.0,38.0)`, `clearance = gate(u,7.6,11.8,37.9,39.95)`.
  - k2: `social` falls 32.4→34.85 and `clearance` falls 31.85→34.2.
- These offsets keep the group upstage while the Yeti walks the apron.

**Gait clock**: integer strides per 40 s loop → seamless: `deerPeriod=40/{65,82,87}` = **.615/.488/.460 s**. **Run gate**: hind `gate(u,2.03,2.57,3.98,4.53)`; calves `gate(u,a,a+.30,a+1.87,a+2.20)+gate(u,b,b+.35,b+2.55,b+2.99)`, (a,b)=(2.0,7.05) k1, (1.7,7.60) k2.
**Hoof timing** (contact fraction, legs LF,RF,LH,RH): walk {.17,.67,0,.50} (lateral, duty .65); gallop {.31,.42,0,.10} (LH,RH,LF,RF transverse, duty .265); bound "gather" {.095,.15,0,.045} (duty .20) when run>.999 and `stride mod 3==1`.
```
start=(stride+mix(walk[leg], bound?gather[leg]:gallop[leg], run))*per
end=min(start+(bound?.20:mix(.65,.265,run))*per, start+.65*(nextStart-start))
planted hoof = route at stance midpoint; swing f: lift=sin²(πf), height scale*min(.63travel,.14+.24run),
  horizontal ease(f), hoof pitch rx(-lift(.16+.40run))
air (all 4 free & run>.99) = 4.90*v(1-v)*dur², dur=flight*per, flight=bound?.65:.308, v=sat((ph-1+flight)/flight)
body = rx(run(.034+.13wave)+.082invite-.044reply)*rz(.013*activity*wave), wave=sin(2π phase)
rootY = -.040+.008 sin(πu/2+k)+run(-.025+.053wave)-.056invite
neckPitch=.54inv-.19rep-lean+.16run+.06run*wave ; headPitch=.23inv-.14rep-.73lean-.056run*wave
tail = rx(-.15-.52run)*ry(.15 sin(πu+k))
```
**Social acts** (u=wrap(clock,40)): k2 invites gate(.02,.24,.53,.91), k1 replies gate(.54,.80,1.02,1.36); k1 invites gate(4.62,4.94,5.38,5.76), k2 replies gate(5.30,5.58,5.91,6.27). Hind grazes gate(28.50,30.08,31.88,33.05) (snout y=.054+.009 sin3.2u, 10-step bisection). **Nuzzles**: calf 1 gate(15.6,16.75,18.75,19.70), calf 2 gate(23.65,24.80,26.90,28.05): mother's neck+head two-link IK to the calf's nose; calf lean `rub(.21+.10 sin(2.8(u-{16.75|24.80})))`. Look `.105 sin(.3πu+k)(1-rub)(1-graze)` + attention*gate(10.8,12.1,38.2,39.6).

### 2.6 Yeti (Walker)
Biped `step` (duty .62, onsets 0/.5, lift .155), period 1.09 s (.94 on plate 4); paws yaw with the sole (`forestSoles`). Generic loops use `score()`; crossings have no rest. Placing routes are **eased cue lists** (position and yaw `ease`d between consecutive cues, so the Yeti stops fully at every cue).

**Plate 4 placing route** (guest on the Deer card; the time is guest time).
- Trees: `cathedralTree(cam,0) = photoTreeAt(model 2, px 1137,568, h 1.78)` at (3.732,0,-7.659), yaw -.453. The tree's own yaw faces the lens: `atan2(-x,-z)`.
- `cathedralTree(cam,1) = (model 3, 518,545, h 1.50)` at (-.994,0,-8.311), yaw .119.
- `treeFloor(tree,s,d) = tree.world + ry(tree.yaw)(s,0,d)`.

| t | mark | yaw |
|---|---|---|
| 0 | treeFloor(E,3.8,-1.05) [entry, off right] | E.yaw-π/2 |
| 6.7 | treeFloor(E,-.28,-.87) | E.yaw-π/2 |
| 8.0–12.1 | **first** = treeFloor(E,-.30,-.765) | E.yaw-.54 (reach) |
| 13.1 | treeFloor(E,-.28,-.88) | 1.13 |
| 14.95 | treeFloor(E,2.12,-.89) | .77 |
| 16.85 | (5.35,0,-6.23) near edge | -1.61 |
| 21.8–26.8 | **second** = treeFloor(W,.71,.685) | -.84 |
| 28.5 | treeFloor(W,.78,1.35) | 1.23 |
| 31.3 | apron (1.18,0,-6.97) | 1.46 |
| 40 | (5.35,0,-6.23) exit | 1.43 |

**Plate 29 placing route** (`meadowPlacingRoute`). `guest = crossing`.
- Trees: `meadowTree(0)` is model 1 at px (974,488) [(1114,488) on the court] with h 1.38, at (2.694,0,-8.308), yaw -.314.
- `meadowTree(1)` is model 0 at (584,545) [(202,545) court] with h 1.56, at (-.366,0,-6.729), yaw .054.

| t | primary (story) | guest |
|---|---|---|
| 0 | entry ground(1235±22,468), yaw -1.55 | ground(1485±22,433) |
| 4.65 | (same entry; primary starts at mark 2) | ground(974,431), -.98 |
| 6.7 | treeFloor(E,-.33,-.79), -1.47 | treeFloor(E,-.44,-1.16) |
| 8.0–12.25 | first treeFloor(E,-.34,-.64), E.yaw-.49 | treeFloor(E,-.44,-1.04), E.yaw-1.14 |
| 13.55 | treeFloor(E,-.56,-.84), -1.50 | treeFloor(E,-.76,-1.19) |
| 15.65 | ground(797,470), -.53 | ground(758,457) |
| 19.05 | ground(789,582), -.84 | ground(759,582) |
| 21.5–26.8 | second treeFloor(W,.49,.69), W.yaw-.97 | treeFloor(W,.70,.76) |
| 28.9 | treeFloor(W,.67,.90), 1.04 | treeFloor(W,.44,.90), -1.49 |
| 32.4 | forestLoop(.32) start | ground(319,577), -1.56 |
| 40 | — | ground(-250,574), -1.59 (exit left) |

**Primary Yeti after 32.4 s.** It loops for the rest of the hold with `forestLoop(.32+.101*rampIntegral(t-32.4,1.25), front 584, back 431)`:
- `x = 653+527 sin θ` px
- `row = mix(back, front, ease((cos θ+.39)/.78))`, with row offsets {0,-4,+3} for k
- The heading is the numeric tangent. At .101 rad/s one lap takes about 62 s.

**Star placement** (`placeStars`). `forestSeated = {10.7, 24.8}`, one per hand:
- k=0 is the anatomical-left hand and goes to the east tree (index 0).
- k=1 is the right hand and goes to the west tree.

For hand k with seat time `at`:
```
lift=ease((t-(at-2.95))/2.22)  seat=ease((t-(at-.73))/.73)  release=ease((t-at-.22)/1.23)
withdraw=ease((t-at-.22)/.48)  lower=ease((t-at-.53)/.92)  watch=gate(t,at-3.65,at-2.30,at+.55,at+1.50)
carry=shoulder+(side*.13,-.38,.29)   goal=star.world+(0,.100(1-seat)+.100*1.12,0)
raised=mix(carry, goal-palm(grip-wrist), lift)+((0,.23,0)-approach*.23)*sin(π lift)
end=mix(raised-approach*.20*withdraw, freeWristPos, lower)
elbow pole=mix((side*.65,-.22,.81),(side*.48,.80,0)-approach*.48, lift*(1-lower))
```
- `approach` is the star's facing in walker space: ±z of the tree yaw for k0/k1.
- `palm` rotates from `carry = rx(-.86)` toward the approach direction (k0 adds -.55y; k1 uses -.72 tangent and -.20y). It returns to rest with `release`.
- The head turns to the goal with yaw clamped to ±.94 and pitch to [-.62,.60].
- Before `at`, the star rides the grip with tilt `rz(side*.31*(1-lift))` and yaw `mix(.38 sin(yaw), tree.yaw, lift)`.

**Seated star.**
- `world = photoLeader(tree) - (0,.020,0)`, `yaw = tree.yaw`, `scale = 1.12`, no shadow.
- `photoLeader = tree.world + ry(yaw)(tip[model]*h)`, with tips (.0121,.9867), (.00595,.9256), (.01302,.93359), (.00629,.91981).
- Derived leaders: cathedral (3.753,1.662,-7.649) and (-.985,1.380,-8.312); meadow (2.702,1.277,-8.305) and (-.347,1.539,-6.730).

**Persistence/limits.** Both stars exist from guest t=0 (carried); from t≥24.8 they are static props on the leaders until the card changes. No stars on plate 2 or on the 29 snowball court. Verified: arm links joined <2 mm, grip <.2 mm, 60 Hz star step <12 cm, no tree-plane cut (hand exempt above leader-.045 during [at-2.97, at+1.5]).

**Workshop finale** (plate 22 Elves, 163–186.8 s, scale 1.22): `crownRoute` entrance (6.24,0,-8.97)→home (1.57,0,-8.71) by `ease((t-163)/9.6)`, back by `ease((t-178.2)/8.6)`; yaw -π/2→.32 (170.95–173.1)→1.624 (177.5–179.75); arm raise 172.90–175.80, seat →176.65, release 176.85–178.17; gaze gate(171.8,173.9,177.35,178.65); star stays at `crownSocket (2.11672,2.640,-8.23171)`.

### 2.7 Snowy owl (`owlArc`, `bird`)
**Wing cycle** (straight crossings and town entry/exit), period 5.7 s:
```
u=wrap(t,5.7); u<3.15: lift=ease(u/3.15)-.5, beats=ease(u/.38)*ease((3.15-u)/.48)   // flap & CLIMB
else: lift=.5-ease((u-3.15)/2.55), beats=0                                           // glide & DESCEND
```
**Flapping.**
- `flap = sin(2π*2.18t+.8)` (**2.18 Hz**) and `glide = 1-beats`.
- Humerus: `bank*rz(side(.14+.73(1-glide)flap))`.
- Hand/primaries: `hum*rz(side(-.14+.46(1-glide)sin(2π*2.18t-.27)))`.
- Body: `rz(bank)*rx(-.065*lift)`. Head: `ry(.07 sin .46t)`.
- Gliding holds the wings at +.14 at the humerus with -.14 at the hand (slight dihedral).

**Straight crossing** (guest owl, 16 s; `crossing && plate≠21`).
- `side = seed&1 ? +1 : -1`.
- `x = 640+side*(2t/16-1)*760` px at depth `24-size*lift`, with `size = min(.65,depth*.025)`.
- `y = at(640,lane.y,24).y + lift*clamp(.039*lane.depth,.095,.46)`.
- Yaw is side*π/2. Bank is `.035 sin(.49t+phase)`.

**Orbit** (Owl story, plate 14; `phase = hash01(seed^934)`).
- `period = 25+2*phase`, `R = laneW*.40*26/focal`, `mid = 26`, `cx = at(laneCentre,0,26).x`.
- `a = 2π*wrap(t+period*phase,period)/period`.
- `p = (cx+R sin a, y, -(mid+R cos a))`: a=0 is the far point and the owl moves right there.
- `lift = -.5 cos a`. It flaps (`beats = ease(u/.038)*ease((.5-u)/.043)`) on the first half orbit while climbing far→near, and glides down for the second half.
- `y = at(640,lane.y,26).y + lift*clamp(.045*depth,.14,.54)`.
- `yaw = π/2-a`, constant bank .23 (rad).

Plate 14 sky lane is {792,1234,y 83,depth 8}, so R ≈ 4.51 m, the altitude swing is ±.18 m and the scale is .79. The turn-rate target is 8–30°/s.

**Town flight** (plate 21, 24 s; `townOrbitStart = 5.4`, `townOrbitPeriod = 14.4`, `townFlightSeconds = 24`).
- Orbit radius 3.65+.35*phase, mid 27, `cx = at(856+40phase,0,27).x`.
- Altitude `at(640,59,27).y + .42*lift`.
- **Entry** (local<0) and **exit** (local>14.4): `x = cx+speed*dt+(edge-cx-sign*speed*span)*(|dt|/span)³`. The edges are px -145 and 1425 at the far depth, and `speed = 2πR/14.4`. The wings use `wingCycle(dt)`.
- Heading: `rampIntegral(local+.45,.9) - rampIntegral(local-14.4+.45,.9)`, which anticipates the turn by half a beat.
- Bank: `.31*ease((local+.75)/1.5)*ease((14.4+.75-local)/1.5)`.
- The owl is drawn with a terrain-mask clip (mask α≥.4) everywhere except plate 26.

### 2.8 Santa's flight — plate 5 (`flightAnchor`, `flight`)
**Anchor path.**
```
x = fmod(t,45)*40 - 270            // px, 40 px/s, -270 → 1530
u = (x+270)/1800 ; hill=(x-335)/275 ; clear=exp(-hill^4)
anchor = cam.at(x, mix(164,78,clear) + 3 sin(9u), 36 m)
```
- With the default lens the anchor is at depth 36 m and moves 1.41 m/s. It flies at y≈3.0 m (px 164) and rises to ≈6.1 m (px 78) around x≈335 px (t≈15 s) to clear the decorated treetop.
- The hold is 41 s, which gives exactly one pass.
- Derived px: t0 (-270,164), 9 s (90,121), 15 s (330,78), 21 s (570,111), 27 s (810,162), 39 s (1290,167).

**Sleigh and Santa.**
- The sleigh is cast prop 15 at the anchor, scale 1, with no shadow.
- Santa is Rig 2 at `anchor+(.11,.58,0)`, yaw π/2, scale .83, seated with crouch .27.
- One hand holds the reins at `shoulder+(-.06,-.21,.27)`. The other is raised at `shoulder+(.25,.15+.035 sin 3t,.10)`. Body sway is .10 sin t.

**Team.** Six `Harnessed` reindeer (k=0..5): `rank = k/2`, `side = k odd ? +1 (near) : -1 (far)`, scale .66.
```
w = 2π*wrap(1.13t + .216*rank + .123k, 1)                 // 1.13 Hz air gallop
world = anchor + (2.04 + 1.90*rank + .20*side, .11*rank - .56 + .067 sin w, .58*side)
yaw = π/2 + .045*side ; body = rx(-.095 + .060 sin w) ; neck = body*rx(-.065) ; head = neck*ry(.04 sin w)
leg a (0..3, a<2 fore): ph = w + (a%2)*.74 + (fore?0:2.63)
   paw target = hip/shoulder + (0, -.60+.18cos ph, .32 sin ph) ; hoof rot rx(.39+.43cos ph)
```
- Ranks sit 1.90 m apart along the flight, and the files are 1.16 m apart. The near file leads by .40 m and the team climbs .11 m per rank.
- Derived offsets from the anchor: (1.84,-.50,-.58), (2.24,-.53,.58), (3.74,-.52,-.58), (4.14,-.49,.58), (5.64,-.27,-.58), (6.04,-.29,.58).
- **Traces** (model 7, scale = length) run from the hitch `anchor+(.74,.10,∓.28)` to each deer's collar at local `(-side*.221,1.13,.48)`. They are then chained: each deer's collar becomes the next hitch in the same file.

### 2.9 Lamb (Nativity, `sheep.hpp`)
**Placement.** `centre = ground(879,542)` on plate 4's lens, (1.969,0,-8.404). The lamb starts at `centre+(1.92,0,.71)*.90`, yaw -2.82 (walks left and slightly toward the lens), scale .819.

**Travel.** `d(t) = .200(R(t-.62)-R(t-3.64)) + .148(R(t-9.12)-R(t-11.08))`, where `R = rampIntegral(*,.53)` and t is clamped to [0,13]. Total ≈ .894 rig-m.

**Gait.**
- Period .89 s. Leg order LH, LF, RH, RF, with phase `u = t/.89-.25k`.
- Duty: hind .665, fore .635.
- Swing: quintic smootherstep, loft `sin²*min(.052,.29Δd)` and hoof roll `rz(-.20 sin(2πsw)*arc²)`.
- Chest bob: `(0,-.006+.004act*cos2b+.0016 breath, .006act*sin b)`.

**Head.**
- Graze `curve(4.20,5.52)*(1-curve(7.45,8.65))`. After 11.7 s it repeats every 11.7 s as `curve(p,.32,1.76)(1-curve(p,7.4,8.8))`.
- Neck: `ry(.42*scan)*rz(-1.72graze)`. Head: `ry(scan)*rz(-.98graze)`.
- `scan = .24 sin(2π*clock/11.7)*(1-graze)`.

Bears and reindeer are never invited to the Nativity, but the lamb always stays.

---

## 3. Routes, guests and timing

**Guests (`visits`).** Deer@4 → guest is always **Yeti**. Else `ticket=shuffleKey(seed^0x379df781)`; if `ticket%100<54` pick `pool[shuffleKey(ticket)%count]`: plates 2/29/26/4 add Deer+Bears (unless story Deer/Bears/Nativity) and Yeti (unless story Yeti); Elves/Nativity/Cutter/Sled per plate. None on Rink/Sleigh/Peek. **Arrival** `arrivalStart=3.5+.1*(shuffleKey(seed^0x462ac55)%43)` (3.5–7.7 s); guest time `gt=time-start`, alive for **trailSeconds=40**. **B/Y keys** queue bear/Yeti for next woodland card (2/4/26/29; bears also 23), dispatched if ≥1.5 s hold remains; decorated plates (4, 29 non-court) never repeat a Yeti. **Owl**: plate 21 and 26-Sled `(shuffleKey(seed^0x83ed2781)&3)==0` (1/4; plate 21 hold→26 s, flies at scene time); plates 1,2,12,19,20,23 `sky%13==0`, 16 s pass from arrival; plate 22 Elves 1/3 after the light show. **Holds**: Sleigh 41 s, Quiet 19+seed%19, others 48+seed%32.

**Crossing routes** (`crossingRoute`): `clock=gt-3.1k` (followers trail 3.1 s), `u=(clock+.31 sin(.58clock+5h))/31.5`. Deer/Calf/Walker on 2/4/29 → `forestCrossing`; all others straight along a row: 2→575, 4→530, 23→490, 26→454, else 446 px.
- Straight: `x=side*half*(2u-1)`, `half=ground(1700,row-20).x`, `side=seed&1?+1:-1`; `z=centre.z+{0,-.30,+.27}[k]+.075 sin(2πu+4h)`; yaw = analytic tangent. Plate 2: +.36 m z-hump `exp(-q²)`, `q=(x-ground(449,589).x)/1.15` (round the stump).
- Plate 4 bears: enter at `ground(1670,504).x`, run west to pivot `ground(700,530)`, planted U-turn radius `.77+lateral`, exit east.
- `forestCrossing` plate 4 (deer): U-turn in east-tree frame, `back=-.98+stg, front=.75+stg` (stg {0,-.1,.1}), straight tree-x 4.35→-2.62, half-turn r=(front-back)/2, out east. Plate 2: along cabin-tree plane (px 731,556, h1.28) at offset `(seed&2?.65:-.75)+.10*exp(-((x-449)/107)²)`, blending to row `577+11*detour` beyond |x-731|>195 px, +75 px off-edge pad for antlers. Plate 29: `x=640+side(2v-1)1060`, row `435+4 sin πv`, ±3 px per ordinal.
- Both lifetime ends fully off-frame (every joint ±.54 rig-m outside x∈[0,1280]); on-screen root step <.16 m per 1/24 s. Derived (seed 0): plate 29 hind enters px≈1695, calves +2.4 m behind.

---

## 4. Footprints and tracks

Only the **Yeti** prints in 1.4.5 (bears/deer have none). **Stateless**: enumerate footfalls `n=ceil((max(begin,now-32)-stance)/per+offset)…floor(end/per+offset)`, contact `(n-offset)*per`, stance `duty*per`; keep if the sole is planted at `probe=min(now,start+.0002,mid-stance)` (`|y|≤1e-4`, swing≤.002). Window: from guest 0 (workshop 163 s) to `calledEnd` (guest 40 s); stamps survive 32 s past cutoff.
```
ramp = ease((now-start)/.065)*(1-ease((age-25)/7))          // age from lift-off
wall = ramp*(.36+.64*2^(-age/7.5)) ; pack = ramp*(.36+.64*2^(-age/15))
stamp {x,z,cos yaw,sin yaw,1/size,side(+1 L/-1 R),wall,pack}; ≤64; merge duplicates by max
extent local x±.17, z -.16..+.36 (×scale); bins 80×75 px (16×8)
sole field (walker metres, x*=side): heel c(.009,-.026) r(.089,.106); ball c(-.003,.126) r(.127,.111);
 arch c(.029,.046) r(.066,.127); toes j0..4 c((j-2)*.044,.252-.013j) r(.029,.050-.003j)
 r=min(normalised dists); packing=1-smoothstep(.58,1.07,r); rim=.25*2^(-27(r-1.09)^2); height=.040(rim-packing)
slope = d(height) along light (-.72c-.48s, -.72s+.48c), step .014
photo += mask*[photo*(min(0,slope*wall)(.40,.36,.31) - pack*packing(.23,.19,.15)) + (photo+.16)*max(0,slope*wall)(.44,.41,.36)]
```
Yaw = sole yaw on plate 29 primary, else route yaw. Verified: planted toe vs stamp <.1 mm.

---

## 5. Wardrobe, colours, markings

Upstream meshes/textures are in binary `wildlife.pak` (not in source). Code-level facts:
- **Sow** wears a **Santa hat** ("cap", part of the Sow mesh; no hat bone → rigid to head bone 2).
- **Cubs** wear **different Christmas sweaters**: `wardrobeModel` renders the *second* Cub after a Sow (unsorted draw order) with mesh slot **9**; both remain `Cub` for posing/IK/contact.
- **Pelt shader** (mat 18, matte fibre): `fill=lerp((.29,.33,.40),(.68,.69,.74),sat(.49+.51n.y))*exposure`; `key=lerp((.99,.95,.89),radiance,.65)*I`; `out=albedo*(fill+key*(.075+.56*smoothstep(-.3,1,n*L))+.055*key*(1-n*v)³*sat(.55+.45n*L))`. Ivory lit planes, cooler darker undersides, no scalloped locks.
- **Reindeer**: antlers/hooves on mesh; `Harnessed` adds tack, collar site (∓.221,1.13,.48); `Trace` = unit strap along +z. **Owl**: white plumage, articulated wings, terrain-mask clipped. **Star**: gold CrownStar, conical spring over the leader, stem grip +.100 (forest)/+.057 (workshop), no shadow.

Suggested port palette (NOT upstream): fur ivory (.86,.83,.74)→belly (.62,.66,.72), nose/pads (.03,.03,.035); hat red (.62,.04,.05) + white trim/pompom (.92,.92,.90); sweater A red with white reindeer band, sweater B green (.05,.30,.10) with white zigzag; reindeer brown (.30,.20,.12), pale mane (.75,.70,.60), antlers (.35,.27,.18); team red harness + gold bells; owl white (.93,.93,.92) with sparse brown barring, yellow eyes; Yeti white-grey fur, grey-blue face/palms/soles.

---

## 6. Spacing and no-overlap logic

- **Corridors**: trio lane fractions .790/.452/.169 (rx .10/.087/.077*w), pair .735/.255 (.108w); rows ±.48*depth px; follower lag Δθ .075 (family) / .40. Young re-phase by distance only (never backwards).
- **Nursery**: tangential slots Sow -1.37 m, cubs .245–1.51 m; swap on opposite ±.40 m arcs; monotone `shorePause`/`passingClock` (planted feet never slide).
- **Crossings**: 3.1 s trail, lateral -.30/+.27 m, rows -3/+3 px (forest) or -4/+3 (loop).
- **Meadow**: rigid .55 rad stage rotation; social shift (+.83x, -.91z) while Yeti uses the apron; per-deer `passingClock`.
- **Tree cards**: finite yawed planes, half-extents {-40/289…54/289, -12/56…11/56, -45/128…46/128, -31/106…35/106}*h. Within projected width an actor must be wholly in front/behind (only the Yeti hand above leader-.045 during [at-2.97, at+1.5] is exempt).
- **Hearth (plate 29)**: shelves x166–275/y388–397 and x647–712/y370–384, scale `.39(y-245)/211`, ring 124×38 px*scale; joints clear ring by >.18 m (`.38*scale` envelope); trunks >.8 m; planted Yeti soles >1 ring radius.
- **Sleigh**: ranks 1.90 m, files 1.16 m, 36 m deep, no shadows; anchor hump clears treetop. **Owl**: no opacity envelope; off-frame entry/exit; altitude sign must match wing state.