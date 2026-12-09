# Motion spec — Glacier Elves (plate 22), Sledding Hill (plate 26), Evergreen Express & Depot (plate 24)

Source: Winter Postcards 1.4.5 (MIT). Files: `Code/GlacierElves/{work.hpp,glacier.hpp,check_ladder.cpp,workshop.hlsl,Build/*.inc}`,
`Code/WinterJourney/{journey.hpp,route.hpp,visits.hpp,journey.hlsl}`, `SledHill/{hill.hpp,snow.hpp,snow.hlsli}`,
`Depot/{depot.hpp,performance.hpp,elf_bind.inc}`, `Village/village.hpp` (train, child sled, towed sled), `Wildlife/wildlife.hpp` (Yeti star topper),
`Cast/{cast.hpp,walk_style.hpp}`.

## 0. Conventions and shared helpers

- Units metres/seconds/radians. Camera at origin looking −z, y up, ground y=0. `Camera{horizon,focal,eye}`;
  `ground(px,py)`: `d=focal*eye/(py-horizon)`, `p=((px-640)*d/focal, 0, -d)`. Picture 1280×600.
- `sat(x)=clamp(x,0,1)`, `ease(x)=s*s*(3-2s), s=sat(x)` (smoothstep), `fade(t,a,b)=ease((t-a)/(b-a))` (also called `beat`/`span`/`curve`).
  `mix(a,b,f)=a+(b-a)f`. `gate(t,a,b,c,d)=fade(t,a,b)*(1-fade(t,c,d))`.
- Yaw: `facing(yaw)=(sin yaw,0,cos yaw)`, `bearing(d)=atan2(d.x,d.z)`. `ry(a)` maps +z → facing(a). Rotations: `rx(a)` columns
  `{(1,0,0),(0,c,s),(0,-s,c)}`, `rz(a)` columns `{(c,s,0),(-s,c,0),(0,0,1)}`. `blendAngle(a,b,f)=a+remainder(b-a,2π)*f`.
- Two-bone IK everywhere: `along=(la²-lb²+d²)/(2d)`, mid = root + u·along + pole⊥·√(la²−along²); d clamped to `[|la-lb|+1e-4, la+lb-5e-5]`.
  Hands reach to a palm point `wrist + unit(wrist-elbow)*.047` (elves) / `.034*headY` (town cast).
- 19-joint rig (all humanoids): 0 pelvis, 1 chest, 2 neck/head, 3/4/5 L hip/knee/ankle, 6/7/8 L shoulder/elbow/wrist,
  9/10/11 R hip/knee/ankle, 12/13/14 R shoulder/elbow/wrist, 15→16 hat/tassel chain (parented 1→15), 17/18 L/R sole point.
  Index k=0 is the +x (character's left) side. Model faces +z.

### Shared walking gait (`postcard_walk::style(kind, actorId, visitSeed)`)
`identity=mix(actor+0x9e3779b9)`, `key=mix(identity^visit^0x735c47ad)`, `byte(x,n)=((x>>n)&255)/255`, `trait(n)=.72*byte(identity,n)+.28*byte(key,n)`.
For **Elf**: `period=.61+.14*trait(0)` (same-foot strike 0.61–0.75 s; study measured 0.642–0.708), `offset=byte(key,8)*.96`,
`otherFoot=.485+.030*trait(16)`, `duty=.558+.041*trait(8)`, `lift=.038+.011*trait(24)`, `arm=.63+.32*trait(8)`, `sway=.56+.39*trait(16)`, `lag=.037+.039*trait(24)`.
(Adult .82+.17t, child .60+.15t, loaded .86+.17t; lift .034/.039/.030; arm .59/.72/.50 base.)
`step(at,foot)`: `shift=offset+foot*otherFoot; c=at/period+shift; i=floor(c)` → `mark=(i-shift+.5*duty)*period`, `swing=clamp((c-i-duty)/(1-duty))`.
Sole = mix(sole(mark), sole(mark+period), ease(swing)); `y=min(lift, k*len(b-a))*sin(π*swing)` (k=.30 workshop floor, .34 depot).
Arm beat: `beat(at,speed)=-(.94cos a+.06cos(2a+.40))*speed`, `a=2π(at/period+offset-lag)`.

---

## 1. Glacier Elves — rig, tree, ladder

### 1.1 Camera & placement
- Workshop renderer camera (hard-coded in `rink.hlsl`/`workshop.hlsl`): **horizon 170, focal 1050, eye 2.25**
  (`lensFor(22)` = default `{190,1020,2.14}` is only used for lighting constants/guests).
- Tree origin (world): `tree = (2.11672, 0, -8.23171)`. **All hooks, stations, festoons, ladder and elf marks below are tree-local**; world = tree + local.

### 1.2 Elves (2 performers, models `workshop.pak`; same binds as `Depot/elf_bind.inc`)
| joint | Elf 0 (green coat) | Elf 1 (red coat) |
|---|---|---|
| 0 pelvis | (0,.635,−.048) | (0,.671,−.047) |
| 1 chest | (0,.806,.009) | (0,.836,−.017) |
| 2 neck/head | (0,1.118,.031) | (0,1.157,.034) |
| 3/9 hip | (±.0726,.625,.013) | (±.0791,.675,−.003) |
| 4/10 knee | (±.103,.342,.036) | (±.110,.383,.022) |
| 5/11 ankle | (±.126,.052,.023) | (±.151,.053,.013) |
| 6/12 shoulder | (±.118,.970,.016) | (±.136,1.010,.015) |
| 7/13 elbow | (±.238,.838,.019) | (±.256,.872,.014) |
| 8/14 wrist | (±.322,.746,.122) | (±.357,.774,.161) |
| 15/16 tassel | (.024,1.032,−.030)/(.032,.986,−.077) | (0,1.086,.011) both |
| 17/18 sole | (±.126,.001,.072) | (±.151,.006,.058) |

Overall ≈1.3 m tall (head joint 1.12–1.16 m). Tassel bones: `rx(.10+.07 sin(2.4t+k))` relative to parent (depot: `.073+.051 sin(2.7t+k)`).
Breath: pelvis y `+.007 sin(1.82t+who)`. Head idle turn `.08 sin(.49t+who)`, default look pitch `.06`.

### 1.3 Tree
- `height = 2.64` (crown/star socket at local (0,2.64,0)), ladder-foot radius `radius = 1.04`.
- Needle-cone radius profile (shader cavity term): `R(y) = max(.10, .84 * (1-(y-.18)/2.46)^.82)` (skirt starts y≈.18, apex 2.64).
- Material 21 (needles) wind sway in VS: `wind=.0043 sin(T*1.04+5.7y+1.8z)+.0019 sin(2.13T+8x)`, `x += wind*(.35+.65*sat(y*.48))*uv.x`.
- Base colours: needles darkened `*(.70,.80,.71)*(.48+.52uv.x)` with frost dust `(.37,.43,.42)`; snow load mat 22 `(.67,.73,.77)`; `cavity=.43+.48*sat(r/R(y))`.

### 1.4 Ladder (`ladder(t)`, t = blocking time)
- Length `L = hypot(2.64,1.04) = 2.8375`; rung pitch `rung = .222` (12 usable rungs, hand index capped at 12); rails at side ±.15
  (rail radius ≈ .023 at foot tapering to .016 at top), rung radius ≈ .014; boot sockets at side ±.062, hand sockets ±.116.
- Frame: `travel=fade(t,74,85)`, `strike=fade(t,164,168)`, `lift=fade(t,70,74)*(1-fade(t,85,89))+strike`;
  `angle=mix(-1.48,.43,travel)`; `r=facing(angle)` (radial), `w=(r.z,0,-r.x)` (across);
  `lean=mix(atan2(1.04,2.64)=.3757 rad (21.5°), .066, lift)`; `up=r*(-sin lean)+(0,cos lean,0)`;
  axes `{w, up, cross(w,up)}`, origin `r*1.04 + (2.75*fade(t,168,179), .113*lift, .045*fade(t,168,179))`.
  `at(h,side,out)=origin + w*side + up*h + cross(w,up)*out`. Leaning, the top `at(L)` meets the crown (verified ≤1 mm).
- Positions: initial angle −1.48 → radial (−.996,0,.091) (tree’s left); after move .43 → (.417,0,.909) (front-right). Rotates +1.91 rad about the trunk.
- Carry grips (four-hand): hand k at `at(k ? .67 : .89, (who ? -1 : 1)*.15, .010)`.
- Star exchange grip (non-journey only): `at(1.14,.132,.174)`.

---

## 2. Glacier work timeline

### 2.1 Two clocks
Show clock `clock ∈ [0, cycle)`, **cycle = 321.00 s**. Blocking clock `t = blockingTime(clock)` freezes during pauses:

| pause stop (blocking) | len s | show-clock window | what happens during the pause |
|---|---|---|---|
| 1 | 6 | 1–7 | visit 0: both elves, stations 0 & 7 (ground) |
| 7 | 6 | 13–19 | visit 1: stations 1 & 8 |
| 13 | 6 | 25–31 | visit 2: stations 2 & 9 (+glass) |
| 19 | 6 | 37–43 | visit 3: stations 3 & 10 (+glass) |
| 24 | 31 | 48–79 | floor festoons 0–5 for both elves |
| 33 | 6 | 88–94 | visit 4: station 4 (elf 0 on ladder) |
| 42 | 6 | 103–109 | visit 5: station 5 |
| 50.8 | 21 | 117.8–138.8 | elf 0 high festoons 6–8 (ladder) |
| 51 | 6 | 139–145 | visit 6: station 6 |
| 98 | 6 | 192–198 | visit 7: station 11 (elf 1) |
| 107 | 6 | 207–213 | visit 8: station 12 |
| 115.8 | 21 | 221.8–242.8 | elf 1 high festoons 6–8 |
| 116 | 6 | 243–249 | visit 9: station 13 |

```
showTime(b)   = b + Σ seconds(p) for p.stop <= b      // 188 -> 321, 176.65 -> 309.65
beforeStop(b) = b + Σ seconds(p) for p.stop <  b      // visitStart(v)=beforeStop(visits[v])
blockingTime(c): walk pauses; if c inside a pause -> p.stop; else c - Σ elapsed pauses
```
Total pause time 133 s; after blocking 116, show = blocking + 133.
`visits = {1,7,13,19,33,42,51,98,107,116}`. Station→visit: elf 0 stations 0–6 → visits 0–6; elf 1 stations 7–13 → visits 0,1,2,3,7,8,9.
A station is active while `0 ≤ clock − visitStart(visit) < 6` (`beat`).

### 2.2 Build constants (tree-local)
**Original ornament hooks** (`anchors.inc`, job i; i<7 elf 0, 7–13 elf 1 mirrored in x; 14 = crown):
```
0 (-.7713,.53,.1976)  1 (-.6120,.72,.4105)  2 (-.3911,.86,.5716)  3 (-.2342,1.00,.6038)
4 (-.4925,1.32,.2263) 5 (-.3910,1.62,.1990) 6 (-.2843,1.92,.1669)
7..10 = mirror(0..3) (x→-x)   11 (.3193,1.32,.4379) 12 (.1987,1.62,.3911) 13 (.1695,1.92,.2828)
14 crown (0,2.64,0)
```
`schedule` (blocking start of each ornament job) = `{1,7,13,19,33,42,51, 1.46,7.46,13.46,19.46,98,107,116, 139}`.

**Stations** (`stations.inc`: `{visit, glass, first, last}`; one strand of 9 lamps from `first` to `last`; extra glass ball when `i%7>=2`):
```
0 v0 glass(-.6943,.677,.3983) first(-.7652,.605,.2416) last(-.7011,.565,.4306)
1 v1 (-.4800,.867,.5584) (-.6817,.795,.2889) (-.4782,.755,.5913)
2 v2 (-.2230,1.007,.6512) (-.4930,.935,.4885) (-.2110,.895,.6820)
3 v3 (-.0638,1.147,.6364) (-.3436,1.075,.5481) (-.0466,1.035,.6649)
4 v4 (-.5231,1.458,.3285) (-.5208,1.395,.1279) (-.5046,1.355,.3533)
5 v5 (-.3885,1.758,.2663) (-.4110,1.695,.1185) (-.3941,1.655,.3001)
6 v6 (-.2644,2.058,.2056) (-.2948,1.995,.1045) (-.2787,1.955,.2399)
7..10 = mirror of 0..3 except 7.first=(.8009,.605,.0488)
11 v7 (.0497,1.467,.5507) (.3148,1.395,.4702) (-.0290,1.355,.5799)
12 v8 (-.0304,1.767,.4329) (.2623,1.695,.3379) (-.0973,1.655,.4567)
13 v9 (0,2.067,.3073) (.2086,1.995,.2331) (-.0484,1.955,.3433)
```
**Festoons** (`festoons.inc`: `{who, order, startShowClock, first, last}`), 9 per elf:
```
elf0: o0 50.00 (-.2530,.3650,.8179)->(-.5668,.3885,.6463)  o1 54.50 ->(-.7923,.4120,.3641)
      o2 59.00 (-.6608,.8312,.3037)->(-.4785,.7793,.5456)  o3 63.50 ->(-.2170,.7842,.7016)
      o4 68.00 (-.1842,1.1517,.5955)->(-.4042,1.1318,.4608) o5 72.50 ->(-.5389,1.1987,.2477)
      o6 118.25 (-.48,1.54,.18)->(-.295,1.64,.356)  o7 124.53 (-.28,2.095,.055)->(-.14,2.16,.22)
      o8 130.81 (-.145,2.38,.025)->(-.041,2.44,.125)
elf1: o0 50.00 (-.1658,.3650,.8437)->(.4491,.3815,.7561)  o1 54.50 ->(.8068,.3979,.2538)
      o2 59.00 (.6915,.8128,.2175)->(.3777,.7765,.6359)   o3 63.50 ->(-.1430,.7799,.7277)
      o4 68.00 (-.1211,1.1452,.6163)->(.3127,1.1313,.5265) o5 72.50 ->(.5858,1.1781,.1843)
      o6 222.25 (-.228,1.65,.44)->(.329,1.608,.36)  o7 228.53 (-.153,2.16,.25)->(.25,2.10,.14)
      o8 234.81 (-.044,2.44,.13)->(.141,2.385,.057)
```
(o1/o3/o5 start where o0/o2/o4 end.) Inventory: 14 original + 10 station glass = **24 ornaments**; **14 strands × 9 lamps**
on stations; 18 festoon garlands carry the ribbon, candy canes, bells and remaining lamps (README: **202 lamps** total;
the per-garland split is in mesh data, not code).

### 2.3 Ornament job (14 in Journey; 15 standalone) — `dt = t − schedule[i]`, active for 4.45 s
- Hand = side of target in elf-local x (`local(target).x<0 → hand 1`).
- Take from belt pouch (`pouch = hip+(±.109,.041,.102)` in pelvis frame): `take=fade(dt,0,.40)*(1-fade(dt,3.6,4.43))`.
- Reach `reach=fade(dt,.63,2.47)*(1-fade(dt,3.18,4.42))`; hand target `mix(rest→pouch, hook, reach)`, `+ .047 sin(π reach)` y-arc.
- Crouch `max(0,.93-target.y)*.61*reach` (pelvis lowered). Lean adds `.18 reach (+.31 reach on ladder)` + `.27 crouch`.
- Head: pitch toward target clamped [−.67,.58], turn `reach*clamp(bearing,±.62)`, weight `fade(dt,0,.42)*(1-fade(dt,3.81,4.45))`.
- Ornament: hidden (`dt<.38`), in palm `.38 ≤ dt < 2.73`, **released on hook at dt=2.73**. Swing after release:
  `rz(.14 * exp(-1.53 age) * sin(9 age) * (i odd ? -1 : 1))`, age = dt−2.73; during `.38–.71` swing scaled by `fade(dt,.38,.71)`.
- Show-clock release times: elf 0 jobs 9.73, 21.73, 33.73, 45.73, 96.73, 111.73, 147.73; elf 1 10.19, 22.19, 34.19, 46.19, 200.73, 215.73, 251.73.

### 2.4 Station visit (6 s, during a pause) — `beat = clock − visitStart`
- Glass (only `i%7 ≥ 2`, `beat<2.30`): ball emerges in palm with scale `fade(beat,.42,.67)`; take `fade(beat,0,.40)`; reach
  `fade(beat,.45,1.33)*(1-fade(beat,1.69,2.25))` to `glass` (hung ≈1.33–1.69).
- Strand: take from pouch `fade(beat,2.0,2.40)`; reach `fade(beat,2.48,3.33)*(1-fade(beat,5.09,5.87))`; target
  `mix(first,last,fade(beat,3.55,4.72))`. Cable: from palm, clip to `first` `clip=fade(beat,3.33,3.55)`; unroll
  `fade(beat,3.55,4.72)`, fullness `mix(.38,1,unroll)`. Garland frame: x-axis (b−a)/|last−first|, y = (0,fullness,0), z outward*fullness.
  Hand release `fade(beat,5.35,5.95)`; look weight `fade(beat,0,.39)*(1-fade(beat,5.35,6))`. Stations ≥11 use hand 0.
- Committed lamps/glass are static meshes that become visible at authored show-clock instants (shader interval skins:
  visible iff `uv.x ≤ clock < uv.y`), swapping with the moving copy at one instant.

### 2.5 Floor festoons (show 48–79, both elves) and high festoons
- Active 4.48 s from `start`. `sewPoint`: `u=fade(age,1.35,3.43)`, `p=mix(first,last,u)`; orders <6 bulge outward
  `+ unit(p.xz)*.052 sin(πu)`.
- Elf stand: `base = p + radial*(order≥4 ? .075 : .13) + (who?+.10:-.10, 0, +.17)`, y=0, facing p; blend in
  `fade(clock, start-(first of run? 1.95 : .91), start+.13)`; back to normal mark `fade(clock, 77, 79)`.
- Reach `fade(age,.36,1.11)*(1-fade(age,3.81,4.46))`; crouch `clamp((1.04-target.y)*.86,0,.38)*reach`; hand: elf 0 → 1, elf 1 → 0.
- Cable: visible `fade(age,.23,.58)`, clip `fade(age,1.11,1.35)`, payout `fade(age,1.35,3.43)`, fullness `mix(.055,1,payout)`.
- High festoons on the ladder change the work level: `workLevel = climbing + fade(a,4.53,6.12) + fade(a,10.85,12.46) − 2 fade(a,17.16,20.44)`,
  a = clock − festoons[who*9+6].start (elf 0: rung 5→6→7→5 during show 117.8–138.8).

### 2.6 Ground marks (`layout(t,who)`, tree-local, y=0)
- Ornament stance for ground job i (0–3): `hook + (s*.246,0,.16)` (s=−1 elf 0, +1 elf 1); exceptions elf 0 i=0 `(-.13,0,.33)`,
  elf 0 i=3 `(-.185,0,.12)`; facing the hook. Move to next: `fade(t, sched[i]-1.8, sched[i]-.15)`.
- `b = r*1.04` (ladder foot). `rail = at(.77)` with y=0. Marks: `climb = b + r*.265` (facing −r);
  `team = rail + w*(sec*.438) + r*.15` facing `bearing(w*(-sec*.78) - r*.61)`; `brace` same with .62 (sec = +1 elf 0, −1 elf 1).
- Elf 1 approach (walks around the front of the boughs): front `(-.54,0,1.09)` 23.8–26 → outside `b+r*.64+w*.51` 26–28.4 → rear
  `b+r*.64-w*.50` 28.4–30.9 → brace 30.9–32.6. Elf 0: aisle `b+r*.36+w*.55` 23.8–25.7 → climb 25.7–27.
- Then: team 66–69; (elf1→climb, elf0→brace) 89–91; Journey: aside `rail+w*(sec*.46)+r*.35` 133–137; team 158.2–162.5.
- Ground step (non-free-floor): `period .70, stance .57, phase=t/.70+foot*.5+who*.29`; soles ±.068 lateral; lift `min(.085,.36*len)*sin(πf)`.
  Pad around the ladder foot: `m.p += r * (1-fade(|lateral|,.25,.435)) * max(0, .32-front)` (t≥24).
- Free floor (shared gait, actor id who+43) applies while `t < (who ? 32.8 : 27)`.

### 2.7 Climbing (rung timing, hands, feet)
Level (in rungs) — Journey build (`WINTER_JOURNEY`):
```
elf0: 2 fade(t,28,32.7) + 2 fade(t,38.4,41.7) + fade(t,47.2,50.4) - 5 fade(t,56.5,65.3)   onLadder 27..66
elf1: 2 fade(t,92,97.6) + 2 fade(t,103.2,106.7) + fade(t,112.2,115.6) - 5 fade(t,121,132) onLadder 91..132.8
standalone elf1: ... -3 fade(121,125.3) +7 fade(130.7,138.6) -9 fade(144.5,157.2) (climbs to 11 for the star; dismount 158)
```
Show-clock: elf 0 up 83–87.7 / 99.4–102.7 / 114.2–117.4, down 150.5–159.3; elf 1 up 186–191.6 / 203.2–206.7 / 218.2–221.6, down 254–265.

Per rung (`n=floor(level)`, fraction split in halves — **left foot + right hand in the first half, right foot + left hand in the second**):
```
foot k: f=sat(2(level-n)-k); u=n+ease(f)
  p = at(rung*u, k?+.062:-.062) + r*(mix(.32,.054,ease(u)) + .127 sin(πf));  p.y += .015 ease(u)
hand k: f=ease(2(level-n)-(1-k)); hh=rung*min(n+f+4,12)   // hands 4 rungs above feet
  target = at(hh, k?+.116:-.116, .018+.033 sin(πf)), blended by load
  load: elf0 fade(t,27,28)*(1-fade(t,65.3,66)); elf1 fade(t,91,92)*(1-fade(t,dismount-.8,dismount))
root = (foot0+foot1)/2 + r*.074 ease(level), y=0, facing −r
```
Body on ladder: lean `+.43 ease(level)`, pelvis `rx(lean*.27+.48 ease(level)(1-.4 reach))`, look up `-.28*max(ease(level),brace)`.
The working hand overrides its rung grip for the job.

### 2.8 Bracing & four-hand ladder carry
- Brace (foot of ladder, hands on rails at .89/.67): elf 1 `fade(t,31.2,32.8)*(1-fade(t,66,69))`; elf 0 `fade(t,88.9,91.6)*(1-fade(t,dismount,dismount+3))`.
- Carry `fade(t,67.5,69.7)*(1-fade(t,89.3,90.9)) + fade(t,161.2,163.7)`; support lean `+.26*support`, pelvis shift `.045*support`.
- Ladder move #1 (blocking 70–89 = show 164–183): lift 70–74, swing round tree 74–85, set down 85–89.
- Strike (Journey finale): look up at crown `−.53*fade(t,156.8,158.7)*(1-fade(t,161.6,164))`; carry 161.2–163.7; lift 164–168;
  carried +2.75 m x (+.045 z) 168–179 (show 301–312), elves walking with it.

### 2.9 Star
- **Journey (combined build): the Yeti places it** (`fauna::topper`, times in blocking clock, scale 1.22):
  route `p = mix(mix(entrance,home,a),entrance,exit)` with world `entrance (6.24,0,-8.97)`, `home (1.57,0,-8.71)`,
  `a=ease((t-163)/9.6)`, `exit=ease((t-178.2)/8.6)`; yaw −π/2 → .32 over 170.95–173.1, → 1.624 over 177.5–179.75.
  Right arm: `raise=ease((t-172.9)/2.9)`, `seat=ease((t-175.8)/.85)`, `release=ease((t-176.85)/1.32)`;
  carry point `shoulder+(.135,-.334,.37)`; target `crownSocket(2.11672,2.64,-8.23171)+(0,(1-seat)*.068,0)+stem(0,.057,0)`;
  palm `rx(-mix(.85,2.15,raise)*(1-release))`. Star tilt while carried `ry(-.49(1-raise))*rz(-.26(1-raise))`; seated at **176.65 (show 309.65)**.
  Gaze gate(171.8,173.9,177.35,178.65). After 186.8 only the star remains. Elf-carried star hidden (`omit=14`).
- Standalone: elf 0 draws star from pouch 125–125.65, offers 125.7–127.8 at the exchange grip, hand-off at 128.28 to elf 1 (on rung ~4–11),
  who places it as job 14 at 139 (seated 141.73); star flips upright `rz(π(1-fade(t,125.7,127.55)))`.

### 2.10 Key show-clock beats (Journey)
| show s | event |
|---|---|
| 0–47.8 | ground work: visits 0–3 (both elves), ornaments 0–3 / 7–10 |
| 47.8–82 | elves move to the tree; floor festoons 48–79; elf 1 walks round to brace, elf 0 to ladder |
| 83–159 | elf 0 climbs; stations 4–6, ornaments 4–6, high festoons 117.8–138.8; descends 150.5–159.3 |
| 160–185 | team carry: ladder swung to the right side (164–183); roles swap |
| 186–265.8 | elf 1 climbs; stations 11–13, ornaments 11–13, high festoons 221.8–242.8; descends 254–265 |
| 266–270 | both step aside; idle to 289.8; look up 289.8–291.7 |
| 291–312 | team strike: ladder lifted and carried off right |
| 296–319.8 | Yeti enters, seats the star at **309.65**, exits |
| 309.65–339.65 | **30-s light show** (`elfStarSeated`→`elfFarewell=+30`); figures frozen at clock 318.97 (`cycle−2.03`), lamps use the live clock |

Journey card hold = `elfFarewell − clock` (+ a 3.2 s crossfade); a card cut earlier resumes from the bookmark.
The card seed changes after a complete show. Owl (1 in 3) crosses at `showTime(187)+seed%4` for 16 s.

### 2.11 Lights (`workshop.hlsl`, mat 24; T = show clock)
```
circuit = floor(local.y*4) + .61*floor(local.x*3)
glint   = .77 + .28 sin(.97T + 2circuit) + .08 sin(3.03T + circuit) + .34 pow(sat(cos(1.43T - circuit)), 9)
warm    = (1.45,.64,.19) * glint                                 // before the show (HDR)
s = T - 309.65; if s >= 0:
  beat  = sin(3.3s - .85circuit) + .43 sin(1.65s + .47circuit)
  pulse = smoothstep(-.32,.37,beat)
  jewel = frac(circuit*.411) >= .5 ? (.09,1.10,.28) green : (1.7,.067,.018) red
  color = lerp(warm, jewel*(.14+1.32 pulse), smoothstep(0,1.75,s))
```
Standalone (non-Journey) lamps: `lerp((1.5,.51,.10),(1.65,1.05,.44), .67+.33 sin(22y+27x+uv.x)) * (.92+.08 sin(2.5T+8y))`.
Scene night grade: `lit = lit*(.32,.39,.54) + base*(.40,.20,.061)*smoothstep(5.9,82,T)*exp(-1.48*|xz−tree.xz|)`; star mat 44 `+base*(.32,.22,.08)`.
Plate-22 weather: 46-s snow episodes, start `(sky>>6)%9`, duration `21+(sky>>16)%10`, ramps 4.4/4.8 s, 1 in 5 dry; key light .43.
Campfire: 3 in 8 seeds (`roll%8<3`), picture (158 or 217, 560), scale .43.

---

## 3. Sledding Hill (plate 26, Story::Sled)

Camera `lensFor(26) = {horizon 235, focal 960, eye 2.27}`. Ground is flat (y=0); the slope is in the photo. The “hill profile”
is the speed profile along straight ground corridors running upper-left → lower-right on screen.

### 3.1 Lanes (`route(lane,u)` → `Frame{at, yaw, scale}`, `point(p)=at+ry(yaw)(p*scale)`, local x across, y up, z downhill)
| lane | start `ground(px,py)` → world | end → world | length | figure scale |
|---|---|---|---|---|
| 0 front | (−165,541) → (−5.972,0,−7.122) | (905,564) → (1.828,0,−6.624) | 7.816 m | .86 |
| 1 rear | (−225,392.35) → (−12.479,0,−13.849) | (1500,451) → (9.038,0,−10.089) | 21.84 m | .70 |
`yaw = atan2(dx,dz)` of b−a. Toboggan mesh drawn with yaw−π/2.

### 3.2 Front lane: Claudia + neighbors, period 32.4 s
Clock: `lap period 3*10.8 = 32.4`, launch `-2.70+.10*(hash(seed)%5)`, local `t = (at-launch) mod 32.4 - 3` ∈ [−3, 29.4).
Rider: `key=hash(seed^0x72696465)`, `slot=lap+(key&1)`; even slot → **Claudia** (cast id 7), odd → `{6,1,0}[((slot>>1)+key/8)%3]`
(id 6 adult, ids 1/0 children). Jog start on alternate laps: `jog = !((lap+seed)&1)`; otherwise the rider is seated from the start.

Constants: `mount 3.70, board 5.30, brakeEnd 9.80, off 11.85, tow 15.25, crest 28.70`; strides `jog .70, walk .85, marshal 1.07`.
Position `u` (fraction of lane, runout .9985, backstage −.315); world = `route(0, u/.9985)`:
```
t<-2     : u = -.315 + .0525*sat(t+3)^2                 (push-off offstage)
-2..4.6  : u = .0525 + .105(t-1)                         (glide .82 m/s)
4.6..7   : a=t-4.6; u = .4305 + a(.105 + .5*.065*a/2.4)   (accelerate to 1.33 m/s)
7..9.8   : a=sat((9.8-t)/2.8); u = .9985 - .238a²        (brake to stop at lane end)
>=9.8    : haul back: ramp .9, span 13.45, a=clamp(t-15.25,0,span), b=span-a
           haul = a<.9 ? .5a²/.9 : b<.9 ? span-.9-.5b²/.9 : a-.45
           u = mix(.9985, -.315, haul/(span-.9))           (uphill tow ≈.82 m/s, stern first)
```
Metres from lane start: t=1 → .41, 3.7 → 2.63, 7 → 5.95, 9.8 → 7.82 (stop); tow 15.25→28.7 back to −2.47 (offstage).

Sled-local points (×scale): `seat (0,0,-.265)`, rider flank `(-.58,0,-.265)`, aft crosspiece `cleat (-.252,.098,-.61)`,
bow cord eyes `(±.237,.392,.66)`, deck boots `deck(k)=(k?-.122:.124, .087, k?.126:.167)`, stowed bow cord `(.14,.155,-.14)`.

Rider sequence:
- **Jog lap**: runs at the flank; sole strike `front(at+.5*hold*.70).point(flank ± .117 x)`, stride .70, swing hold
  `jogHold = mix(.33,.58,fade(touch, 3.40, 3.70))`, lift `min(.12,.29*len)*sin(πsw)`. Boarding: foot 0 lifts 3.70 → lands on deck 4.39;
  foot 1 lifts 4.60 → lands 5.30; arc height .14*scale. `aboard = fade(t,3.70,5.30)`. Jog arm beat `(1-aboard) sin(2πt/.70)`.
- **Ride** (aboard=1 until 9.80): hips at seat, squat `deep = j3.y - j17.y + .087 - .256` (non-ride squat .059);
  lean `.115+.05*speed`; twist `.085*aboard + .035*stride`; look `.18+.23cos(.78t+.31*(seed%7))`; nod `.024 sin(.72t)`; sway `.34*stride`.
  Hands: `(±.163, .53+.019 sin(2.7t+k), k ? .025 : .31)` — left hand forward on the bow cord, right by the hip.
- **Dismount** 9.80–11.85: `aboard→0` via `1-fade(t,9.80,11.85)`; foot 0 steps off 9.80–10.76, foot 1 10.76–11.85 (arc .145*scale);
  the bow cord is laid on the cushion over the same interval.
- **Turn & take rope**: yaw `f.yaw − π*fade(t,11.86,13.47)` (faces uphill); walks flank → lead
  `(towGlove.x-.20, 0, towGlove.z-.16)` over 11.97–15.05; right hand to `towGlove` over 12.65–15.09.
  `towGlove(id) = cleat + (-.032, h, -sqrt(1.16² - h² - .032²))`, `h = headY*.585 - .098` (rope chord 1.16).
- **Tow** 15.25–28.70: walks uphill ahead of the sled (stride .85, `town::step`: strike phase .29, stance .58, lift `min(.048,.17*len)`),
  arm beat `walkBeat = -cos(2π(t/.85-.055))*speed`. Rope sag midpoint `−slack`, slack `mix(.060,.011,fade(t,11.85,15.25))*scale`.

### 3.3 Rear lane: passengers, period 10.8 s
Clock `launch 3.8+.10*(hash(seed^53)%5)`, `t ∈ [0,10.8)`; `u=sat(t/9.65)`; position `route(1, u*(.82+.18u))` → speed 1.86 → 2.67 m/s;
wraps offstage behind side mattes (stopped at end 9.65–10.8 off-picture). Passenger cycles per lap through
`{PineBuyer, DriverActor, Guest, TrailHanger, Clerk}[(lap%5 + hash(seed^0x746f7073)%5) % 5]`.
Pose `seated(seat .15, deck .087, lean .10+.027 sin(1.7t), look -.26, torsoYaw -.08)`; both hands `(±.162,.58,.33)` holding cords to the bow eyes
(slack .053*scale). Lane spacing: front laps are exactly 3 rear laps; three sleds share the hill.

### 3.4 Steward (“marshal”, cast id 5, scale .66) — uses the rear clock
Walk `w = fade(lt,.25,3.65)*(1-fade(lt,7.15,10.64))`; position `ground(699+57w, 405+1.6w)` = (0.788,−12.82) → (1.534,−12.70);
faces `ground(858,431)`. Stride 1.07, sole width .091. Look `-.15+.49 fade(6.2,9.4)*(1-fade(10,10.65))`.
Left arm signals: `give = fade(4.35,5.25)*(1-fade(7.40,8.45))` → `shoulder+(.29, .19+.047 sin 4.5t, .175)`.

### 3.5 Village child sled (`sledScene`, always also drawn on Sled/26)
`t=(time+3) mod 10.8`, `u=t/10.8`, `progress=.64u+.36u²`; screen `px=mix(-203,1505,progress)`, `py=457+76p+4.7 sin(πp)`;
ground (−8.62,−9.82)→(6.59,−7.31) ≈15.4 m. Child seated at `-.28` x; seat .150, deck .087; lean `.13+.059 sin 3.1t`;
hands `(±.14,.492+.023 sin(3t+.24k),.242)`; cords to bow `(.66,.392,∓.237)` sag .053. Sled sign at `ground(285,456)`.
Hill extras: fire 3 in 8 at picture (90,420) scale .20; owl 1 in 4.

### 3.6 Snow tracks (`snow.hpp` / `snow.hlsli`)
- Runner patches: both lanes sampled every **.32 s** for the last **8.5 s**; each patch spans along-axis from
  `min(travel,0)-.78*scale` to `max(travel,0)+.44*scale`, half-width `.325*scale`; exposure `1-fade(age,3,8.5)`.
  Profile across (in sled-scale units): bed `|x|<.25..276`, skeg grooves at `|x|=.185` (σ .025), rim lip at `.285` (σ .022);
  darken `best.x = .33 bed + .62 skeg`, rim lighten `.68 rim`.
- Boot prints (life 6.4 s, fade 2.7–6.4 s): jogger (strides .70, only for t ≤ mount+.90), walker (.85, from dismount), steward (1.07);
  prints only when sole y≈0. Heel pad at (0,−.049) r(.043,.047), toe (0,.026) r(.048,.065), outline r(.058,.107); 128-mark budget.
- Composite: `photo*(1-best.x*(.36,.31,.25)) + (photo+.04)*best.y*.17`, only on snow mask.

---

## 4. Evergreen Express station (plate 24, Story::Express)

Camera `lensFor(24) = {211, 900, 3.80}`.

### 4.1 Train (`village.hpp train()`) — continuous pass, **no stop**
- Rail centre `ground(640,456) = (0,0,-13.959)`; half-width `edge = 9.927`; track pieces every 2.7 m.
- `velocity = 1.56 m/s` toward +x; `span = 2*edge + 25.4 = 45.25 m` → loop **29.0 s**;
  `dist = (time*1.56 + edge + 4.9) mod span`, engine `= centre + (dist - edge - 5, 0, 0)` (enters left, exits right, wraps offstage).
- Consist (x offsets from engine): tender −4.25; coaches −8.02, −12.57.
- Driving wheels r .50 at x −1.24, −.16, .92, axle height `.121+.50`, z ±.616, spin `rz(-dist/.5 + (side<0? π/2 : 0))`;
  crank radius .19; coupling bar on crank; main rod 1.59 m from crank pin (x −.16) to crosshead at y .68:
  `dy=.68-pin.y, dx=sqrt(1.59²-dy²)`, `rz(atan2(dy,dx))`. Truck wheels r .302 at x 2.22, −4.98, −3.52, −9.45, −6.59, −14.00, −11.14, spin `-dist/.302`.
- Cab lever: `a = .5-.5cos(2π*(time mod 60)/12)`; lever `rz(.25a)` about cab joint 1. Engineer seated at cab[4] yaw 1.24,
  lean `.095+.036a`, look `.21-.38a`, hands on lever (cab[2]) and cab[3]. LocomotiveBind cab joints: 1 (−1.46,1.34,.095),
  2 (−1.63,1.578,.102), 3 (−1.66,1.46,.483), 4 seat (−2.045,1.237,.268), 5 deck y .854.
- Passengers: 3 per coach at `car+(-.48+(k-1)*.95,0,-.02)`, yaw π/2, seat 1.16, deck .90; ids rotate `{Guest,DriverActor,Clerk}[(k+coach)%3]`.
  One waver per coach (`seats%3`): look −1.26, torso −.72, arm 1 to `(-.36, 1.16+.86+.062 sin(.84t+coach), .12+.093 sin(beat))`,
  beat rate 5.30 / 4.68 rad/s.
- Smoke: 16 puffs at `engine+(1.28,2.59,0)`, life 2.75 s; `p = vent + ((-1.56-.34)age + .045 age·curl, .94age - .064age², .024 age·curl)`,
  `curl=sin(3.8age+seed%5)`, scale `.28+.66age`, opacity `.98*ease(u/.038)*(1-ease((u-.34)/.66))`, `rz(.37curl)`.
- Station sign at `ground(221,446)`. Guest transports (Cutter/Sled, ~46% visits) cross on row `496+key%5`, scale .79,
  once only; flat-sled walker 1.04 m/s (loaded gait period +.10) pulls a child on a toboggan by an 8-link 1.29 m towline.

### 4.2 Depot elves (`Depot/performance.hpp`) — two-elf decorating, 0–28 s then idle
Depot frame: `origin (-.90,0,-18.60)`, `yaw -.52`; `world(p) = origin + ry(-.52)(p)`. Same two elf models/colours as the Glacier.
Clock: `t = min(time,40)`; after 40 s `t = 40 + (time-40) mod 900` (idle only; installs locked).

**Electrician (elf 0, works right-handed with hand 1) — light string, 12 lamps, 32 cable links**
- Installed line: `installed(u) = world(mix(-3.23,-1.55,u), 1.066 - .082 w², .311 + .018 w²)`, `w = sin(4πu)` (4 scallops).
- Progress: `u = Σ_{k=0..3} .25*fade(t, 1.5+5k, 4.85+5k)` → pegs at 4.85, 9.85, 14.85, 19.85 s.
- Hand target `feed(u) = installed(u) + ry(yaw)(.012L, .082L, .096L)`, `L = sin²(4πu)`; active `1 - fade(t,20.05,21.3)`.
- Stance `x = mix(-3.23,-1.55,u) - .154`, `z = .595`; retreat `+(-.63, 0, .60)*fade(t,22.0,25.1)`; inspect gaze 20.8–24.9;
  yaw `-.52 + π - .57 - .95*fade(t,21.3,23.6)`.
- Cable vertex v∈[0,1]: if `v ≤ u`: `installed(v) + (hand - installed(u))*ease((v-prev)/(u-prev))`, `prev=floor(4u)/4`;
  else coiled in hand: `rem=(v-u)*1.68, ang=rem/.0615`, `hand + ry(yaw)(.016rem, .0615(cos ang - 1), .0615 sin ang)`.
  Lamp i at `v=(i+.5)/12`. Other hand attends `aim + (±.094,-.105,-.055)` ×.86.

**Jeweler (elf 1, hand 0) — four glass drops**
- Pins `glassPin(n) = world(.64+.644n, 1.083, .319)`, rack `glassRack(n) = world(.64+.644n, .687, .310)`, n=0..3.
- Job `k = min(3, floor(t/6))`, `bt = t - 6k`: pick `fade(bt,.90,1.76)`, lift `fade(bt,2.06,3.88)`, release `fade(bt,4.52,5.50)`;
  aim `mix(rack,pin,lift) + ry(yaw)(0, .013 sin(πlift), .136 sin(πlift))`; crouch dip `.17*pick*(1-lift)`.
- Glass i: at rack while `t-6i < 1.88`, in hand until 4.19, then on pin with swing `rz(.11 exp(-1.7a) sin(8a))`, a = t−6i−4.19.
- Walks between pins: `x = .64 + Σ_{k=1..3} .644*fade(t, 6k-.7, 6k+.86)`; stance `x+.296, z .495`; retreat `+(.54,0,.60)*fade(t,25.6,28.1)`;
  inspect 24–27.6; yaw `-.52 + π + 1.18 + .86*fade(t,25,27.2)`.
- Shared: gait Elf style actor `who+45`; soles `(±.081, 0, foot ? .030 : -.019)`; lean `.049+.115 active+.55 dip`;
  pelvis bob `.0035 cos(2.23t+who)`; head look at aim clamped yaw ±.62, pitch [−.5,.66], inspect gaze `(who?-.40:.42)+.22 sin .67t`.

Depot palette (sRGB 0–255): cord Spruce (39,58,50); Brass (178,137,69); glass Ruby (178,44,55), Honey (211,149,49), Teal (42,127,127),
Ivory (193,202,198); lamps cycle `i%3`: red (255,114,80), gold (255,210,113), green (109,233,193). Drops alternate radius .081/.067,
height .16/.20, brass cap radius .024.

---

## 5. Wardrobe / colours (linear RGB from `workshop.hlsl`; material-slot roles partly inferred)

| slot | Elf 0 | Elf 1 | notes |
|---|---|---|---|
| 1 cloth | trousers **red** (.63,.039,.034), coat **green** (.076,.26,.116) | trousers **green** (.025,.35,.095), coat **red** (.41,.069,.050) | coat above `smoothstep(.58,.72,local.y)`; × (.21+2.9 lum) trousers, × (.18+3.6 / .2+4.1 lum) coat |
| 8 hat | red (.46,.045,.034) | green (.04,.21,.115) | woven texture |
| 2 boots | (.13,.066,.032) | same | spec power 43 |
| 5 hair | (.19,.106,.049) | (.185,.154,.115) | |
| 7 / 10 / 11 / 12 | (.43,.214,.068) / (.32,.245,.15) / (.18,.14,.10) / (.084,.044,.024) | same | belts, pouch, leather (woven 7,8,11) |
| 9 | (.045,.025,.018) | | eyes/buckles |
| 15, 25, 44 | brass/gold (.56,.284,.052) | | 25 lamp caps, 44 star (reflective) |
| 20 / 26 | ladder rails (.105,.058,.029) / rungs (.42,.226,.088) | | wood grain `.62+.42 grain` |
| 23 | strand wire (.027,.046,.032) | | |
| 54 | (.19,.12,.050) | | lamp-related (omitted with lamps) |
| 30–43 / 56–69 | original / extra glass: `choice=(m-30 or m-54 + seedRoll)&3` → red (.48,.027,.037), gold (.57,.31,.07), teal (.064,.31,.27), silver-blue (.44,.52,.58) | | m 31/36/40 gold band at y≈−.09; `seedRoll=(seed+cycleIndex)%4` |
| 72–78 | ribbon (.40,.016,.027), bells (.70,.40,.093), candy-cane red (.68,.012,.024)/cream (.89,.82,.65), red glass (.55,.029,.045), green glass (.035,.36,.25) | | festoon trims |

Sled hill: Claudia (cast 7) wears her sweater with base black leggings, or by `hash(seed^0x434c4155)%3` a black skirt (model 28) or black
snow pants (model 29). Other riders/passengers use their village/cast textures. Toboggan and cord are village models.
