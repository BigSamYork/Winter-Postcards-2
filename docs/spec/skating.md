# Ice-skating motion specification (Winter Postcards 1.4.5 port)

Source: Winter Postcards 1.4.5 (MIT), `Code/RibbonRink/skating.hpp`, `face_acting.hpp`, `render.hpp`, `rink.hlsl`,
`skate_check.cpp`, `scarf_checks.hpp`, `skate_cloth.cpp`, `WinterJourney/Superior/*`, `WinterJourney/Cast/cast.hpp`
(`town::pond`), `WinterJourney/show_types.hpp`, `journey.hpp`, `route.hpp`. Short formulas are quoted from the
MIT source. Upstream uses `float32`. A `double` port reproduces the study figures: I ran an independent Python port
of the track code, and it gave minimum centre separations of **2.310 m, 1.848 m and 5.100 m**, matching the
2.31/1.85/5.10 m in the 1.4.5 motion study.

All motion is a **pure function of `(skater index, time, seed)`**. Nothing is integrated or stored, so reverse
seeking returns identical poses (upstream tests this). One shared choreography (`skateScore` → track → `skatePose`)
drives all nine positions. The three rinks differ only in their lane mapping, skeleton and costume.

---

## 0. Conventions and helpers
* **World.** Right-handed, y up, ice at y = 0. The camera is at `(0, eye, 0)`, looks along -z with no pitch, and
  renders a 1280x600 virtual frame.
* **Skater frame.** The skater **faces +z**, and **+x is the skater's LEFT**, so k = 0 is the left limb and
  `s = +1` (k = 1: `s = -1`). Local to world is `P.world + ry(P.yaw)(local*scale)`. Forward is
  `(sin yaw, 0, cos yaw)` and left is `(cos yaw, 0, -sin yaw)`. Increasing yaw turns left, which is CCW seen from
  above.
* **Rotations.** `Rot{x,y,z}` are matrix columns, and `R(p) = x*p.x + y*p.y + z*p.z`.
  * `rx(a)` = `{1,0,0},{0,c,s},{0,-s,c}`. Positive values pitch forward; a negative value lifts a toe.
  * `ry(a)` = `{c,0,-s},{0,1,0},{s,0,c}`. Positive values turn left.
  * `rz(a)` = `{c,s,0},{-s,c,0},{0,0,1}`. **Positive values tilt up toward -x (the skater's right).**
* `sat(x) = clamp(x,0,1)`, `ease(x) = sat(x)^2*(3-2*sat(x))` and `mix(a,b,f) = a+(b-a)*f`.
* `gate(t,a,b,c,d) = ease((t-a)/(b-a))*(1-ease((t-c)/(d-c)))` is a trapezoid envelope.
* `rampIntegral(t,d)` is the integral of `ease(tau/d)` from 0 to t. It is 0 for t <= 0, `t-d/2` for t >= d, and
  otherwise `d*u^3*(1-u/2)` with u = t/d.
* `aim(a,b)` is the minimal rotation taking direction a onto b. It maps
  `p -> p + ax×p + ax×(ax×p)/(1+c)` with `ax = â×b̂` and `c = â·b̂`. If c < -0.99995, use a 180° turn about
  `unit(a×(|a.x|<.8 ? X : Y))`.
* `twistAbout(axis, θ)` is the Rodrigues rotation about a unit axis.
* `Frame{r,offset}(p) = r(p) + offset`. `attach(from,to,r) = {r, to - r(from)}` sends bind point `from` to `to`.
* **Hashes** (uint32 wraparound).
  * `shuffleKey(x)`: `x^=x>>16; x*=0x7feb352d; x^=x>>15; x*=0x846ca68b; return x^(x>>16)` (same as `town::hash`).
  * The lap `timing` hash uses only the first three steps.

### Camera model (`show_types.hpp`)
`Camera{horizon, focal, eye}` is defined in 1280×600 pixel units with principal point `(640, horizon)`, which is an
off-axis, lens-shifted projection.
```
at(px,py,d)   = ((px-640)*d/focal, eye + (horizon-py)*d/focal, -d)
project(p)    = (640 + p.x*focal/(-p.z), horizon + (eye-p.y)*focal/(-p.z), depth=-p.z)
ground(px,py) = at(px,py, focal*eye/(py-horizon)) with y=0   (requires py > horizon)
```
| Rink | horizon | focal | eye (m) | hFOV | above / below horizon |
|---|---|---|---|---|---|
| Ribbon Rink (plate 13) | 170 | 1050 | 2.25 | 62.7° | 9.2° / 22.3° |
| Lantern Pond (plate 30) | 194 | 920 | 2.26 | 69.6° | 11.9° / 23.8° |
| Superior Shore (plate 20) | 359 | 960 | 3.24 | 67.4° | 20.5° / 14.1° |

`rink.hlsl` hard-codes the Ribbon projection: `ndc=(x*1050/640, (y-2.25)*1050/300 + (1-170/300)*z)` with `z=-p.z`.

---

## 1. Skeleton, bind and pose

**Bind = 19 joint positions in metres**, in the model's rest space. The skater faces +z, and the sole/ice plane is
y ≈ 0.

| idx | joint | bone driven (same index) |
|---|---|---|
| 0 | pelvis root (hip centre used = `(j3+j9)/2`) | pelvis |
| 1 | chest | chest/spine |
| 2 | head (neck pivot = `j2 - (0, .066, 0)`) | head |
| 3,4,5 | L hip, L knee, L ankle | L thigh, L shin, L boot |
| 6,7,8 | L shoulder, L elbow, L wrist | L upper arm, L forearm, L hand |
| 9,10,11 | R hip, R knee, R ankle | R thigh, R shin, R boot |
| 12,13,14 | R shoulder, R elbow, R wrist | R upper arm, R forearm, R hand |
| 15,16 | scarf knot (nape), scarf joint | scarf upper, scarf lower |
| 17,18 | L sole contact, R sole contact | (points only, carried by bones 5 / 11) |

The implied hierarchy is 0→{1,3,9}, 1→{2,6,12,15}, 3→4→5, 6→7→8, 15→16. However, **`Pose.bones[17]` stores
absolute frames in skater-local space** (rotation plus offset applied to *bind-space* points), not parent-relative
transforms. Chest and head rotations are absolute. Only their pivot positions follow the parent. Skinning is
`v' = Σ wᵢ*bones[iᵢ](v_bind)` with up to 4 weights.

`Pose { Frame bones[17]; V world; float yaw, air, spin, spiral; V soles[2]; }`. Here `soles[k]` is the posed
local sole point (`bones[5|11](j[17|18])`).

Height normaliser: **`hscale = (j2.y - j17.y)/1.54`**. Every foot/hip offset below is multiplied by it, so 1.54 m
(head-joint height) is the reference adult.

Bind tables (from `cast_bind.inc`, x, y, z in metres):

| joint | child girl #0 | child boy #1 | adult #6 | Claudia #7 |
|---|---|---|---|---|
| 0 pelvis root | 0.000, 0.618, -0.040 | 0.000, 0.655, -0.050 | 0.000, 0.963, -0.067 | 0.000, 0.889, -0.066 |
| 1 chest | 0.000, 0.770, 0.005 | 0.000, 0.832, -0.013 | 0.000, 1.200, -0.025 | 0.000, 1.129, 0.012 |
| 2 head | 0.000, 1.066, 0.026 | 0.000, 1.153, 0.047 | 0.000, 1.660, 0.049 | 0.000, 1.561, 0.048 |
| 3 L hip | 0.070, 0.612, 0.026 | 0.080, 0.668, -0.001 | 0.114, 0.968, -0.004 | 0.101, 0.874, 0.019 |
| 4 L knee | 0.104, 0.323, 0.037 | 0.107, 0.384, 0.040 | 0.157, 0.549, 0.032 | 0.143, 0.480, 0.052 |
| 5 L ankle | 0.132, 0.054, 0.011 | 0.150, 0.054, 0.010 | 0.216, 0.076, 0.018 | 0.173, 0.073, 0.034 |
| 6 L shoulder | 0.107, 0.928, 0.011 | 0.136, 1.000, 0.013 | 0.195, 1.450, 0.022 | 0.165, 1.356, 0.023 |
| 7 L elbow | 0.224, 0.798, 0.003 | 0.252, 0.868, 0.013 | 0.368, 1.251, 0.020 | 0.335, 1.172, 0.027 |
| 8 L wrist | 0.308, 0.719, 0.121 | 0.349, 0.775, 0.149 | 0.513, 1.110, 0.231 | 0.452, 1.042, 0.171 |
| 9–14 (right side) | mirror of 3–8 (x → -x) | mirror | mirror | mirror |
| 15 scarf knot | 0.025, 0.985, -0.040 | 0.000, 1.083, 0.010 | 0.000, 1.558, 0.015 | 0.037, 1.444, -0.045 |
| 16 scarf joint | 0.033, 0.944, -0.084 | 0.000, 1.083, 0.010 | 0.000, 1.558, 0.015 | 0.048, 1.376, -0.116 |
| 17 L sole | 0.128, -0.000, 0.053 | 0.148, 0.006, 0.053 | 0.216, 0.009, 0.083 | 0.173, -0.003, 0.109 |
| 18 R sole | mirror | mirror | mirror | mirror |

Derived rest lengths (thigh / shin / upper arm / forearm, m) and hscale:

| Model | thigh | shin | upper arm | forearm | hscale |
|---|---|---|---|---|---|
| #0 | .291 | .272 | .176 | .165 | .692 |
| #1 | .289 | .334 | .176 | .191 | .745 |
| #6 | .423 | .477 | .263 | .293 | 1.072 |
| #7 | .398 | .409 | .251 | .226 | 1.016 |

**The Ribbon Rink adults' binds are not in the source.** They ship inside `rink-festive.pak`, extracted from the
1.4.4 EXE. Use #7 (≈1.56 m head joint) for adults 1 and 3 and #6 for adult 2 as stand-ins, then tune. Known
constraints on those binds:
* Their blades are part of the mesh (material 6), so `j17/18` lie at the *blade edge* and `world.y = air` with no
  runner offset.
* Their long scarf runs from knot j15 to joint j16, which trails **> 0.21 m behind** (`j15.z - j16.z > .21`
  enables the festive drape, §6).
* The scarf spine satisfies `upper.y = -scale*(.18*.48 + .112*.48²)`.

Cast models (pond, Superior) have **separate runner models 19/20**, rigidly skinned to bones 5/11. Their blade edge
is 0.038 m below the boot sole (blade centre = `sole + (0, -.038, .017)` in the runner bind).

---

## 2. Choreography clock: `skateScore(who, time, seed)`

Constants: `period = 27 s` (one lap), `brake = 1.25`, `wait = 3.25`.
```
elapsed = time + who*9 + (seed % 193)*0.033          // skaters 9 s (1/3 lap) apart
lap     = floor(elapsed/27);  t = elapsed - 27*lap     // t ∈ [0,27)
timing  = lap*0x9e3779b9 + who*0xa51ed21b + seed + 127; timing^=timing>>16; timing*=0x7feb352d; timing^=timing>>15
measure = lap mod 7 (non-negative)
start   = seed*0x846ca68b; start ^= start>>16
figure  = (measure*2 + who*3 + start%7) % 7     // 0 Spiral,1 Jump,2 Duck,3 Lunge,4 Eagle,5 Slalom,6 PowerEdge
doSpin  = (timing%7) < 4  ||  measure == (start+who)%7
```
Because `2*measure mod 7` cycles through all residues, **each skater performs all 7 figures exactly once per
7 laps (189 s)**, in a seed-rotated order. Lap clocks are 9 s apart, so figure windows of different skaters never
coincide. A pivot happens in ≈ 4/7 of laps plus one guaranteed lap in every 7; my port measured 63% of
laps. Example for seed 0: skater 0 does laps 0..6 = Spiral(+3), Duck(no spin), Eagle(-3), PowerEdge(-3),
Jump(+3), Lunge(no spin), Slalom(no spin). `±n` gives the pivot direction and turn count.

### 2.1 Lap timeline (t in seconds within the 27 s lap)
| t | Phase |
|---|---|
| 0 – 3.10 | stroking (or a PowerEdge phrase from 0.10 if figure = PowerEdge) |
| 3.10 → 4.55 → 7.90 → 9.30 | **figure window**, `hold = gate(t, 3.10, 4.55, 7.90, 9.30)` (Spiral/Duck/Lunge/Eagle/Slalom) |
| 5.45 – 7.16 | Jump (if figure = Jump): crouch 5.45–6.15, flight 6.15–6.59, landing 6.59–7.16 |
| 9.30 – 12.2 | stroking |
| 12.2 – 16.7 | **pivot** (if doSpin): brake 12.2–13.45, stand 13.45–15.45, rotate 13.09–15.86, accelerate 15.45–16.7 |
| 17.0 – 17.35 | stroking |
| 17.35 – 26.80 | **power phrase every lap**: two pushes, then a long one-foot edge (`pt = t - 17.35`) |
| 26.8 – 27 | stroking |

PowerEdge figure: `pt = t - 0.10` for t < 17, giving a second power phrase from 0.10 to 9.55. No phases overlap.

### 2.2 Progress along the lane (`path`, in laps) and speed
```
dt    = t - 12.2
coast = rampIntegral(dt,1.25) - rampIntegral(dt-3.25,1.25)      // seconds "lost" while braking/stationary
repay = 0.5*3.25*(ease(t/11) + ease((t-17)/10))                  // seconds regained (total 3.25 → lap-continuous)
path  = (t + (doSpin ? repay - coast : 0)) / 27
speed = doSpin ? 1 - ease(dt/1.25) + ease((dt-3.25)/1.25) : 1    // 0 during 13.45–15.45
spin  = doSpin ? ease(dt/1.25)*(1 - ease((dt-3.25)/1.25)) : 0    // pivot pose weight
spinU = doSpin ? sat((dt-0.89)/2.77) : 0                          // pivot rotation progress 13.09→15.86
pt    = t ≥ 17 ? t-17.35 : (figure==PowerEdge ? t-0.10 : -1)
power = gate(pt, 0, .60, 8.50, 9.45)
edge  = gate(pt, 2.77, 3.85, 8.50, 9.45)                          // single-edge coast weight
path -= .14*9.45/(2π*27) * power * cos((pt-1.42)*2π/9.45)        // ±14 % surge/slowdown, peak surge at pt≈3.78
free  = (lap + who + (t≥17)) & 1                                  // which foot is free in a power phrase
```
On spin laps the skater runs up to 22–24% faster during 0–11 s and 17–27 s to repay the stop. Speed is exactly 0
while pivoting, so the rotation happens on the spot.

### 2.3 Rotations
```
jumpTime = t - 6.15, flight = .44
Jump: u = sat(jumpTime/.44); air = 4*.232*u(1-u)            // ballistic, peak 0.232 m at t=6.37, g = 9.587 m/s²
      turn = u<1 ? 2π*ease(u) : 0                           // one full CCW revolution in the air (wraps to 0 on landing)
      compress = ease((jt+.70)/.46)*(1-ease((jt+.24)/.24))           // take-off crouch 5.45→5.91→6.15
               + ease((jt-.44)/.12)*(1-ease((jt-.56)/.45))           // landing absorb 6.59→6.71→7.16
Pivot: turn += (timing&32 ? -1 : +1) * 2π*(1 + (timing>>5)%3) * ease(spinU)   // 1–3 turns, either direction
```
Peak pivot angular velocity = `n*2π*1.5/2.77` ≈ 3.4*n rad/s. The accumulated `turn` stays at ±2πn until the lap
wraps, and the jump's 2π drops to 0. **Yaw therefore jumps by exact multiples of 2π, so interpolate yaw modulo
2π.**

### 2.4 Figure weights
`spiral, duck, lunge, eagle, slalom` = `hold` for the selected figure, else 0. For the slalom:
```
u=sat((t-3.10)/1.45), v=sat((t-7.90)/1.40), dh = 6u(1-u)/1.45 - 6v(1-v)/1.40, beat=(t-3.1)*2.5
sway     = .145*slalom*sin(beat)                    // lateral metres, period 2.51 s
swayRate = .145*(dh*sin(beat) + 2.5*slalom*cos(beat))   // d(sway)/dt
```

---

## 3. Rinks, lanes and tracks

### 3.1 Ribbon Rink: 3 adults (`skateTrack`, who = 0, 1, 2)
```
radX = 4.34 + .17*who ; radZ = 1.89 + .12*who
a     = 2π*path + 0.36 + who*0.032
style = .19*sin(float(seed%241) + who*1.72);  radZ += style*sin²(π*path)     // per-seed lane wobble ±0.19 m
world = ( radX*cos a, air, -(9.23 + radZ*sin a + who*0.10) )
tangent = ( -radX*sin a, 0, -radZ*cos a - .5*style*sin(2π*path)*sin a )
yaw   = atan2(tangent.x, tangent.z)
world += (cos yaw, 0, -sin yaw)*sway                                       // slalom offset to the skater's left
yaw  += turn + (π/2)*eagleTurn(eagle) + atan2(swayRate, |tangent|*2π/27)
bank  = .085 + .035*cos a                                                  // rad, fixed (not physics)
eagleTurn(x) = ease((x - .28)/.72)
```
* **Lanes.** Three nested ellipses centred at x = 0 and z = -9.23 / -9.33 / -9.43, with semi-axes 4.34/1.89,
  4.51/2.01 and 4.68/2.13 m. Travel is **counter-clockwise from above**: the near side moves screen-right.
* **Ground speed.** `|tangent|*2π/27` gives ≈0.44 m/s at the tight ends (curvature radius radZ²/radX ≈ 0.8 m) and
  ≈1.0 m/s on the sides, with a measured peak of 1.47 m/s.
* **Extent.** Roots stay within x ±4.9 and z -11.76…-7.16, which is screen px 102–1175 and py 371–500. A 1.6 m
  adult is ≈180 px tall.
* **Ice.** The ice is a photo matte (blue channel of pack texture 3). Model it as a sheet covering at least x ±5.6
  and z -12.5…-6.4, with boards beyond. Lamps are at (-3.9, 3.14, -14.3) and (2.04, 2.60, -14.5).
* **Bank sign quirk.** `rz(+bank)` leans to the skater's right, but Ribbon skaters turn left, so upstream leans
  slightly *outward* (5–7°). Superior's lean is physical. Keep the upstream sign for fidelity.
* **Time base.** Standalone play starts at `t0 = (seed%769)*0.173`. In the Journey, the Rink card starts at
  `seed%125` and holds `76 + seed%19` s.

### 3.2 Lantern Pond: 2 children (`town::pond`, k = 0 girl #0, k = 1 boy #1)
```
P = skate(joints[k], who=k, time + seed%29 + 15, seed)          // full Ribbon track + pose, child bind
P.world = (P.world.x*0.80 - 0.10, 0.038 + P.air, P.world.z*0.80 - 0.19)   // yaw unchanged (uniform scale)
draw body model k, then runner model 19+k with the identical pose
```
The ellipses are centred at (-0.10, -7.574) and (-0.10, -7.654) with semi-axes 3.472/1.512 and 3.608/1.608 m.
Roots span x -3.7…3.5 and z -9.42…-5.94 (px 182–1071, py 415–544), with a peak root speed of 1.13 m/s. The visit
holds for `48 + seed%32` s from scene time 0, and there is a wooden rail fence behind the ice. The children's
`j15.z - j16.z` is ≤ 0.21, so their bones 15/16 use the simple flutter (§6.2).

### 3.3 Superior Shore: 4 positions (`superior::track`, i = 0..3, who = i)
```
lane(i): i/2==0 → Loop(cx=2.08, cz=-18.55, rx=7.53,  rz=2.77)   // near lane, length 34.107 m
         i/2==1 → Loop(cx=7.55, cz=-36.30, rx=12.58, rz=5.51)   // far lane,  length 59.017 m
Loop.point(a) = (cx + rx*cos a, 0, cz + rz*sin a)
Loop.angle(metres): arc-length → angle via a 129-entry cumulative chord table at a_i = 2πi/128,
                    linear interpolation inside a segment, wrapped modulo lane length
direction = (shuffleKey(seed ^ (i/2 + 318)) & 1) ? +1 : -1         // per lane
speed     = (i<2 ? 1.64 : 1.88) * (1 + 0.010*((seed>>4) % 11))     // m/s along the lane
offset    = (shuffleKey(seed + 817*(i/2)) % 991)/991 + (i%2)*0.5  // lap fraction; lane partners half a lap apart
m = skateScore(i, time, seed)
travelled = (time + (27*m.path - m.t)) * speed                     // includes stop/repay and power surge
a = lane.angle(travelled*direction + offset*lane.length)
tangent = (-rx*sin a*direction, 0, rz*cos a*direction);  yaw = atan2(tangent.x, tangent.z)
p = point(a) + (cos yaw, 0, -sin yaw)*sway;   p.y = 0.0380*runnerRatio + air
κ = rx*rz/|tangent|³ ;  bank = direction*min(0.15, speed²*κ/9.81)  // physical lean v²/(gR), clamp 0.15 rad
yaw_final = yaw + turn + (π/2)*eagleTurn(eagle) + atan2(swayRate, speed)
```
* **Direction and bank.** `direction = +1` runs clockwise from above, turning right with a positive bank into the
  turn. At lane-0 ends the bank clamps to 0.15 rad (κ ≈ 0.98/m); on the sides it is ≈0.013 rad.
* **Models.**
  * Position 0 is **Claudia #7** if `shuffleKey(seed^0xad12)%3 != 0`, otherwise girl clone **#5**.
  * Positions 1–3 are adult **#6**, girl **#0** and boy **#1**.
* **Runners.** `ref = (id==6||id==1) ? 1 : 0`, using runner model `19+ref`.
  `runnerRatio = j[id][2].y/j[ref][2].y`, which is 1.464 for #7, 1.440 for #6 and 1 for children. Draw the runner
  scaled by the ratio, with bones 5/11 re-attached by `attach(j_ref[17+k], bone_f(j_id[17+k])/fit, bone_f.r)`.
* **Knits.** `body()` is `skatePose(joints[id], i, track)` followed by **bones 15 and 16 = bones[1]**, so the
  short knits ride the chest.
* **Extent.** The near lane spans x -5.45…9.61 and z -15.8…-21.3; the far lane spans x -5.0…20.1 and
  z -30.8…-41.8.
  * On screen that is px 348–1187 and py 433–558. Adults are ≈85 px tall near; children ≈30 px far.
  * Peak root speed is 2.87 m/s.
  * The ice is the alpha of `frozen-shore.png` over the open-water plate, and blade centres must stay ±4 px
    inside it.
* **Timing.** Scene time starts at 0, and the visit holds `48 + seed%32` s.

### 3.4 How separation is maintained (no runtime avoidance)
* All skaters on a rink share the same 27 s lap and the same `path` law.
  * At Ribbon and the pond, they are phase-shifted by 9 s (⅓ lap), so their angles differ by ≈2.09 rad.
  * At Superior, lane partners are half a lap apart at the same speed, and the two pairs use separate lanes about
    18 m apart in depth.
* Ribbon/pond lanes are nested (different radii, plus centre shifts of 0.10 m in z).
* Stops are repaid within the same lap, and power surges are zero-mean, so drift never accumulates.
* Minimum horizontal centre separations (32 seeds, 202 s): **Ribbon 2.31 m, pond 1.85 m (= 0.8 × Ribbon),
  Superior 5.10 m**. The upstream asserts are > 0.98 m, and > 1.3 m for Superior.

---

## 4. Pose synthesis: `skatePose(bind j, who, track m)`

All lengths below are multiplied by `hscale`. Pose-local y = 0 is the ice under the loaded blade.

### 4.1 Stroke cycle and drivers
```
beat  = elapsed*(0.82 + 0.025*who)      // stride cycles per second (1.22 s / 1.18 s / 1.15 s per cycle; who 3 → 0.895 Hz)
cyc   = frac(beat); phase = 2π*cyc; push = sin(phase)
style = max(spiral, duck, lunge, eagle, slalom, power)
active = speed*(1-style)*(1 - sat(air/.16))           // stroking amplitude
trick  = max(spin, spiral, duck, lunge, eagle, slalom)
for k in 0,1 (power pushes):  u = sat((pt - .15 - 1.35k)/1.31)
    extension[k^free] = ease(u/.62)*(1 - ease((u-.62)/.38))       // push 1 peaks pt≈0.96, push 2 pt≈2.31
    recover[k^free]   = sin²(π*sat((u-.60)/.40))                  // pusher's recovery lift
drive    = power*(extension[0] - extension[1]);  edgeSide = free ? +1 : -1
roll = active*(.074*push + bank) + power*bank + .055*drive + .05*edgeSide*edge + .095*slalom*sin((t-3.1)*2.5)
```

### 4.2 Pelvis (bone 0)
```
hip = (j3+j9)/2
hipPos.x = (.068*push*active + .018*edgeSide*edge + .046*duck + .032*lunge)*hscale
hipPos.y = hip.y - j17.y - (.095 + .025*cos(2*phase)*active + .10*compress + .055*spiral + .325*duck
                            + .214*lunge + .047*eagle + .052*|drive|)*hscale
hipPos.z = (-.025*active - .105*duck + .075*lunge)*hscale
pel = ry(.10*push*active) * rz(roll + .045*spiral) * rx(.08 + .08*compress)
```
The base knee bend is a 0.095*hscale hip drop with a 0.08 rad forward pelvis pitch. The hip bobs twice per stride,
±25 mm. Then, per foot, **the hip is lowered so a leg never straightens** (see the clamp in 4.3).
`bones[0] = attach(hip, hipPos, pel)`.

### 4.3 Feet and the blade/ice contact rule
For each foot k (s = +1 left, -1 right):
```
u = frac(cyc + 0.5k);  swing = sat((u-.60)/.40);  arc = sin(π*swing);  load = 1-arc
side  = mix(.057,.225, ease(u/.60)) - .168*ease(swing)        // stance: blade carves outward…
reach = mix(.105,-.157, ease(u/.60)) + .262*ease(swing)       // …and backward (the push); swing returns it
contact = (s*side, .132*arc², reach)                          // free-foot lift peak 0.132
powerFoot = (s*(.093 + .28*ext[k]), .135*recover[k], s*.037 - .245*ext[k])
powerFoot = mix(powerFoot, k==free ? (s*.147, .10, -.215) : (s*.035, 0, .106), edge)   // free foot held up behind
contact = mix(contact, powerFoot, power)
contact.y = .132*arc²*(1-ease(power/.45)) + powerFoot.y*ease((power-.45)/.55)        // two-blade transfer first
target (first match):  spin   → k ? (-.14,.26,-.21) : (0,0,0)
                       spiral → k ? (-.17,.64,-.54) : (.012,0,.10)
                       duck   → k ? (-.105,.145,.605) : (.047,0,.036)
                       lunge  → k ? (-.145,0,-.58) : (.10,0,.225)
                       eagle  → (s*.315, 0, .016)
                       slalom → (s*.085, 0, s*.035)
open = eagleTurn(eagle)
lift = contact.y*(1 - ease(trick/(eagle>0 ? .28 : .43))) + target.y*ease((trick-.43)/.57)
if k==0 && eagle>0: lift += .105*sin²(π*open)                 // left boot steps over during the swivel
contact = mix(contact, target, trick); contact.y = lift
contact = mix(contact, (s*.068, k ? .12 : .057, -.049), sat(air/.17))   // tucked in flight
contact *= hscale
freePitch = k ? -.64*ease((spiral-.43)/.57) - .38*ease((spin-.43)/.57) : 0
boot[k] = ry(s*((.22*load + .045)*active + .28*power*ext[k] + (π/2)*open))
        * rx(-.16*arc*active*(1 - ease(max(trick,power)/.43)) + freePitch)
        * rz(-s*.012*load*active)
ankle[k] = contact - boot[k](j[17+k] - j[5+6k])               // sole point lands exactly on `contact`
// pelvis clamp: never stretch a supporting leg
rel = pel(j[3+6k] - hip); x = hipPos.x+rel.x-ankle.x; z = hipPos.z+rel.z-ankle.z
L = (|j4-j3| + |j5-j4|)*0.994   (that side's thigh + shin)
hipPos.y = min(hipPos.y, ankle.y - rel.y + sqrt(max(.001, L² - x² - z²)))
```
**Contact rule:** the loaded sole's local y is exactly 0, and its world y is `world.y` (0 for Ribbon, 0.038*ratio
on runners). The two-bone IK then reaches the ankle exactly, because the hip clamp keeps it within 99.4% of leg
length. The upstream checks require:
* the lower blade within -7…+4 mm of the ice whenever `air = 0`;
* single-support blade height ≤ 14 mm;
* pivot-foot drift < 1 mm per frame while `spin > 0.99999`.

The right foot (k = 1) is always the free leg in spin, spiral, duck and lunge.

Edge tilt: the blades are **not** rolled with the lean. The only boot roll is `-s*0.012*load*active`, about 0.7°
of inward edge. Pelvis roll and lateral hip shift express the edge.

### 4.4 Chest, head and legs
```
chest = rz(.52*roll + .06*spiral) * ry(-.17*push*active - .10*spiral - .08*drive)
      * rx(.16 + .60*spiral + .14*compress + .26*duck + .14*lunge - .095*eagle)
bones[1] = attach(j1, bones[0](j1), chest)                     // absolute rotation; 0.16 rad base forward lean
neck = j2 - (0,.066,0)
head = ry(.18 + .11*sin(.70*elapsed) - .18*spin - .72*eagle) * rx(.02 + .16*spiral + .093*duck) * rz(-.027*push*active)
bones[2] = attach(neck, bones[1](neck), head)
```
The head looks 0.18 rad left (into the Ribbon turn) with a slow ±0.11 rad scan (period 8.98 s). It faces forward
during a pivot and looks back toward travel during the eagle's 90° body swivel. The torso counter-rotates against
the pelvis (pelvis ry +0.10*push, chest ry -0.17*push).

**Two-bone IK `chain(first, root, end, pole, palm)`** for limbs a = j[first], b = j[first+1], c = j[first+2]:
```
upper=|b-a|, lower=|c-b|, u=unit(end-root), d=clamp(|end-root|, |upper-lower|+.0002, upper+lower-.0001)
v=unit(pole - u(pole*u)), along=(upper²-lower²+d²)/(2d), mid = root + u*along + v*sqrt(max(0,upper²-along²)), tip=root+u*d
bones[first]=attach(a,root,aim(b-a,mid-root)); bones[first+1]=attach(b,mid,aim(c-b,tip-mid))
arms only: palm = aim(c-b, unit(tip-mid)+(0,-.16,0))          // overrides the palm passed in
bones[first+2]=attach(c,tip,palm)
```
Legs: `chain(3+6k, bones[0](j[3+6k]), ankle[k], ry(s*1.12*eagleTurn(eagle))((.09s, 0, 1)), boot[k])`. The knees
point forward and slightly out, and splay up to 1.12 rad in the eagle. Afterwards `soles[k] = bones[5+6k](j[17+k])`.

### 4.5 Arms (wrist target in skater-local axes, as a fraction of arm length)
```
shoulder = bones[1](j[6+6k]); arm = |j7-j6| + |j8-j7|; balance = .13*cos(a + .6*who)  (a = lane angle)
to = (s*(.48 + balance + s*.13*push), -.68 + .10*s*push, .16 - s*.28*push)      // stroke: counter-swing to legs
to = mix(to, (s*.92, .04 + (k ? .06 : -.04), k ? .23 : -.16), spiral)            // wings
to = mix(to, (s*(.52+.16*edge), -.61 + .12*s*drive, .20 - .26*s*drive), power)
to = mix(to, (s*.24, -.13, .87), duck)                                          // reach forward
to = mix(to, k ? (-.68,.12,-.42) : (.43,.16,.74), lunge)                         // L forward, R back
to = mix(to, (s*.92, .12, -.07), eagle)                                         // wide
to = mix(to, (s*.60, -.48, .24 - s*roll), slalom)
tuck = sin(π*spinU); to = mix(to, (s*(.90-.99*tuck), -.12-.31*tuck, .12+.40*tuck), spin)   // open→hug→open
to = mix(to, (-.12s, -.32, .48), sat(air/.16))                                    // crossed in flight
chain(6+6k, shoulder, shoulder + to*arm, pole=(s*.45, -1, -.67), …)              // elbows down/back/out
```

---

## 5. Figure catalogue (offsets × hscale; L = k0 supports unless noted)

| Figure | When (lap t) | Feet | Body | Arms / head |
|---|---|---|---|---|
| **Stroke** (default) | no other weight | antiphase feet; stance 60 %: out .057→.225, back .105→-.157; swing 40 %: lift .132, toe-out .265 rad, toe-up .16 | hip x ±.068, bob ±.025 (2×/cycle), roll ±.074+bank, pelvis/chest yaw ±.10/∓.17 | counter-swing ±.28 fore-aft |
| **Corner** | lane ends (Ribbon R≈0.8 m) | same stroke: **no crossover steps upstream** | bank; heading = lane tangent | arm spread `.13*cos(a+.6who)` varies round the lap |
| **2 pushes → long edge** | pt 0–9.45 (t 17.35–26.8 each lap; +0.10–9.55 if PowerEdge) | push 1 by foot `free` pt .15–1.46, push 2 other foot 1.50–2.81 (out .28, back .245, toe-out .28 rad); edge 2.77–9.45: free (s*.147,.10,-.215), support (s*.035,0,.106) | drop .052*\|drive\|, hip x .018*edgeSide, roll .055*drive+.05*edgeSide | wide (.52+.16*edge) |
| **Spiral** | hold | L (.012,0,.10); R up behind (-.17,.64,-.54), boot pitch -.64 | chest pitch +.60, drop .055 | wings (±.92,≈0,±.2); head +.16 |
| **Jump** (1 rev CCW) | crouch 5.45–6.15, air 6.15–6.59, land –7.16 | tuck (s*.068,.057/.12,-.049) | compress: drop .10, pelvis +.08, chest +.14 | crossed (-.12s,-.32,.48) |
| **Shoot the duck** | hold | L (.047,0,.036); R forward (-.105,.145,.605) | drop .325, hip z -.105, chest +.26 | forward (±.24,-.13,.87); head +.093 |
| **Travelling lunge** | hold | L fwd (.10,0,.225); R trailing on ice (-.145,0,-.58) | drop .214, hip z +.075, chest +.14 | L (.43,.16,.74), R (-.68,.12,-.42) |
| **Spread eagle** | hold | ±.315 wide; boots ±π/2*open (heels in); L steps .105*sin²(π*open) during swivel | body yaw +π/2*open (travels sideways), drop .047, chest -.095 | wide (±.92,.12,-.07); head -.72 |
| **Two-foot slalom** | hold | parallel (s*.085,0,s*.035) | sway ±.145 m @2.5 rad/s, roll .095*sin | low (±.60,-.48,.24∓roll) |
| **Pivot** (1–3 rev, ±) | 12.2–16.7 if doSpin | L sole at local origin (axis); R (-.14,.26,-.21), pitch -.38 | speed 0 for 13.45–15.45 | open→hug→open; head -.18 |

Hold figures blend in over 1.45 s and out over 1.40 s. Foot positions blend linearly by weight, but target lift
enters only after weight .43 (`ease((w-.43)/.57)`). Feet therefore slide into place before lifting. Stroke lift
fades out by weight .43 (.28 for the eagle).

---

## 6. Secondary motion

### 6.1 Ribbon adult scarves: `drapeScarf` (festive/Journey build; enabled when `j15.z - j16.z > .21`)
The scarf reacts **only** while loaded: during a jump (t 6.15–7.32) or a pivot (`spinU>0 && t≤16.60`). At all
other times every sample is zero, so the scarf rests in the drape. Ordinary curves never lift it.
```
for i=1..9: re-evaluate track at time - i*0.08; for consecutive pairs (now, past), if either has 0<spinU<1 or air>0:
    ω_i = wrap(now.yaw - past.yaw)/0.08 ;  jump_i = sat(max(now.air,past.air)/0.18)
sign = who==0 ? -1 : +1;  upper = j16-j15;  scale = -upper.y/(.18*.48 + .112*.48²)
lower = (sign*.116, -.292, -(.48+.025*who))*scale - upper
for k in {0 (upper, radius .14, decay .60), 1 (lower, radius .29, decay .77)}:
    outward_i = min(25, radius*ω_i²); weights 1, decay, decay², …
    side = Σw*copysign(outward,ω)/Σw ; orbit = Σw*outward/Σw ; lift = Σw*jump/Σw
    rest = k ? lower : upper ;  from = k ? bones[15](j16) : bones[1](j15)
    back = {{-.104,-.154,-.140},{-.143,-.162,-.141}}[k][who];  room = {0,.041,.016}[who]*spiral + (who==1 ? .009*duck : 0)
    dist = |upper| + (k ? |lower| : 0)
    guide = bones[k?0:1]((j15.x, j15.y - .91*dist, back - room))
    z = clamp((guide.z-from.z)/|rest|, -.86 - (who==1 ? .065*spiral : 0), .23)
    resting = unit(((guide.x-from.x)/|rest|, -sqrt(1-z²), z))
    dir = unit(resting*9.81 + (.51*side, 2.4*lift, -.72*orbit - 5*lift))
    // roll: keep knitted face flat on the back
    u = k ? 1 : .39
    tangent = unit((sign*(.116+.040π*cos πu), -.18-.224u, -(.48+.025who) - .015π*cos πu))
    width = twistAbout(tangent, sign*(.32 + 1.4u - .49*sin(2πu + .38who)))(unit(tangent × (0,1,0)))
    bend = aim(rest, dir);  old = ⊥dir(bend(width));  level = ⊥dir(bones[1].r.x)
    roll = atan2(dir*(old×level), old*level) + sign*.048 + .23*tanh(.1*side)
    bones[15+k] = attach(j[15+k], from, twistAbout(dir, roll)*bend)
```
* **Hem push-back.** The shader moves scarf-tail vertices (mat 71, uv.y < .56) back along chest -z by `16*pad*h²`.
  Here `h = s(1-s)`, `s = sat((uv.y-.035)/.525)` and pad = .026/.049/.027 for who 0/1/2.
* **Study targets.**
  * Rest drop > .49 m, with mean back gap < .115 m.
  * A pivot moves the hem sideways by > .18 m with the correct handedness.
  * A jump trails the hem back by .14 m, and it settles within .84 s.

### 6.2 Simple scarf flutter (non-festive build; pond children)
```
flutter_k = .12*sin(4.4*elapsed + (k-15)*.92);  parent = k==15 ? 1 : 15
bones[k] = attach(j[k], bones[parent](j[k]), bones[parent].r * rx(.15 + .19*speed + flutter) * rz(.8*flutter))
```
Superior instead sets both bones to `bones[1]`.

### 6.3 Facial acting: `faceAct(time, key)` (Journey only, not in the standalone Ribbon Rink)
```
key = sceneSeed + actor*92821 + member*51679
noise(tick,salt): v=key+0x9e3779b9*tick+salt; v^=v>>16; v*=0x7feb352d; v^=v>>15; v*=0x846ca68b; v^=v>>16; return (v>>8)/2^24
held(T,salt,turn): ph=time/T + 2*noise(0,salt^9831); n=floor(ph); return mix(noise(n,salt),noise(n+1,salt), ease((frac(ph)-.52)/turn))
yaw   = (.5 - held(3.9,31,.18))*.34        pitch = (held(5.3,41,.24) - .5)*.104   // head: head.r*ry(yaw)*rx(pitch) about j2-(0,.04,0)
smile = ease((held(4.7,75,.34) - .32)/.56)  brow  = held(3.1,81,.32) - .5
ph=time+3.8*noise(0,511); slot=floor(ph/3.8); τ=ph-3.8*slot-.25-2.9*noise(slot,99)
closure(u)=ease(u/.074)*(1-ease((u-.086)/.131))          // ≈0.22 s blink
blink = closure(τ) + (noise(slot,711) > .88 ? closure(τ-.32) : 0)   // 1 per 3.8 s slot, 12 % double
```
* **Shader deformation** (s = eye half-spacing).
  * Lids close by `(d.y+.065)*1.2*blink*s`.
  * Mouth corners move by `(±.094, .171)*s*smile`.
  * Brows rise by `.19*brow*s`.

### 6.4 Ice interaction (render reference)
* **Contact darkening.** Each sole adds `exp(-1.15(d²+s²))*exp(-13*max(0,y))`, with `d = along/(.14+.16y)` and
  `s = side/(.039+.13y)`. The ice darkens by .39*contact.
* **Shadow.** Planar projection from lamp (-3.9, 3.14, -14.3).
* **Reflection.** Mirror y, blur, and mix at `ice*(.23-.065*grain)` with tint (.83, .88, .98). On Superior,
  reflections are at ×0.59.

---

## 7. Costumes and frame layout
Linear RGB unless marked sRGB. Visual notes come from the rendered 1.4.5 study.

| Ribbon who | Look | Coat (mat 74) | Knit/scarf main, accent (mat 70/71/75) | Other |
|---|---|---|---|---|
| 0 | Woman, brown hair, no hat, jeans, white skates | red (.47,.018,.043) | fir (.023,.17,.088), cream (.88,.77,.59) | hair (.53,.47,.38); mat 7 (.42,.115,.075); mat 1 top berry (.57,.065,.115) |
| 1 | Man, red Santa hat (mat 72 (.54,.023,.043)) with cream trim (mat 73 (.87,.82,.71)), jeans, dark skates | green (.021,.225,.095) | berry (.46,.021,.045), cream | hair (.051,.040,.035) |
| 2 | Claret pullover with Nordic yoke ((.57,.42,.28) diamonds at y≈1.325); oatmeal beanie and scarf | claret (.32,.018,.031) | oatmeal (.71,.62,.43), berry | hair (.18,.14,.12); mat 7 teal (.12,.30,.35); mat 1 top teal (.09,.35,.38) |

* **Other Ribbon materials.**
  * Steel (mat 6): (.078, .091, .105). Mat 5: (.046, .037, .033).
  * Denim (below y 1.01): ×(.54, .49, .51).
  * Scarf border bands at uv.y .872 / .923 (herringbone) / .975.
* **Pond.**
  * Girl #0: red Christmas jumper, red bobble beanie, grey trousers.
  * Boy #1: darker skin, green-and-gold jumper, green beanie.
  * Runner models 19/20.
* **Superior.**
  * Position 1: Claudia (dark hair, red streak, multicolour sweater). Legwear is
    `hash(seed^0x434c4155)%3` → leggings / black skirt (model 28) / black snow pants (model 29). Girl #5 takes the
    position in ⅓ of seeds.
  * Position 2: adult #6 (brown beanie) with an adult collar knit in teal (79,170,170 sRGB) with cream
    (220,231,207) stripes.
  * Position 3: girl #0 with a child collar in mustard (247,182,55) with burgundy (103,40,47) stripes.
  * Position 4: boy #1.
* **Collar geometry** (rigid to the chest; values are adult / child).
  * Ring: 41×9 vertices at y 1.524 / .963, z +.034 / +.016, radii .118×.112 / .083×.077, height .085 / .061.
  * Front tail: 22×7 strip falling .312 / .196 m, plus 9 tassels.
  * Texture: 64×128, stripes where `y%32` is in [4,7), [10,14) or [28,30).

---

## 8. Determinism and seeding summary
* Pose = f(who, time, seed). History-dependent effects (scarf) re-sample the track at past times, so nothing is
  stateful.
* Per-seed choices:
  * phase jitter `(seed%193)*0.033 s`
  * figure order offset `start%7`
  * per-lap spin/turn hash `timing`
  * Ribbon lane wobble `style`
  * pond clock offset `seed%29 + 15`
  * Superior lane direction, speed (+0–10%), lane offset and Claudia/legwear
* Journey card seeds are `shuffleKey(routeKey + index*0x9e3779b9)`. The standalone Ribbon seed comes from the OS
  RNG.
* Chapter windows used by the coverage study:
  * Ribbon: `[seed%125, +76 s)`
  * Pond and Superior: `[0, 48 s)`
* Across 32 seeds, every move occurs in at least 2 seeds' windows. All six spin-hand × turn-count combinations
  occur.

### Test vectors (double-precision port; float32 upstream may differ ≈1e-4)
| call | result |
|---|---|
| Ribbon who=0, t=0, seed=0 | world (4.0618, 0, -9.8958), yaw -2.4288, figure Spiral, doSpin |
| Ribbon who=1, t=10, seed=0 | lap t 19.0, path 0.64207, world (-1.2730, 0, -7.2551), yaw -17.4030 (≡ mod 2π) |
| Ribbon who=2, t=37.3, seed=7 | lap t 1.531, path 0.05670, world (3.3262, 0, -10.9248), yaw -1.9959, Duck, no spin |
| Ribbon who=0, t=14, seed=0 | speed 0 (pivoting), world (-3.6277, 0, -8.1925) |
| Superior i=0, t=0, seed=0 | (9.6100, -18.5500), dir +1, child #5 |
| Superior i=2, t=20, seed=3 | (18.1989, -33.3665), dir -1 |
| Superior lane lengths | 34.10708 m, 59.01720 m |
