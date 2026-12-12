# Adult walking study (session 16)

**Request:** adults looked as if they were crouching while they walked; they should walk more upright.

## Method

`wp-tool gait <out.md> [seconds]` (new, `src/app/tool_main.cpp`) samples every deck card at 30 Hz for 90 s
(seed 12345). A person counts as walking while their root moves faster than 0.25 m/s; seated riders (pelvis below
0.8 of the standing height: cutter and sled passengers) are left out. For each sample it measures, from the posed
joints:

- **Stance knee:** the angle between thigh and shin of the leg on the lower sole (0 deg = straight).
- **Swing knee:** the same for the other leg (p95 shows the clearance bend).
- **Stance-leg extension:** hip-to-ankle distance over thigh + shin.
- **Pelvis height:** hip height above the stance sole over the straight-leg standing height (p10-p90 is the
  vertical bob through the stride).
- **Trunk lean:** forward pitch of the chest-to-head line relative to the bind pose.

Adults are people whose head bind point is at 1.32 m or more (as `gait.hpp`); children and elves are reported for
reference and were not changed.

Reference values for an adult walking on level ground: stance-phase knee flexion about 15-20 deg at loading and
5-15 deg through mid-stance, peak swing flexion about 60 deg, centre-of-mass bob about 4-5 cm, trunk within a few
degrees of upright.

## Finding

Before the fix ([gait-before.md](gait-before.md)) adults walked with the stance knee bent **37 deg** (median), and
**96 %** of stance samples were bent more than 25 deg. Their pelvis rode at **0.950** of the standing height, about
5 cm low through every step. That is the crouch.

The cause is in the original rig (`src/motion/upstream`): `Cast::Rig::begin` lowers the pelvis by the caller's
`squat` (3-6 cm for walkers) **plus** a walking crouch of 2.5 % of the hip height, and the Village walkers
(`Village::walking`) are given a hip drop of 6-9 cm. Children use the same rig, but the crouch suits their bouncy
gait and was left alone.

## Fix

Both rigs now carry adults upright (marked `Winter Postcards 2 (3D), session 16` in the upstream headers):

- `Cast::Rig::begin` (`upstream/WinterJourney/Cast/cast.hpp`): for adults, three quarters of a squat up to 6 cm is
  removed, fading out by a 12 cm squat, so deliberate dips (picking up a parcel), sitting (Santa in the sleigh) and
  crouching are unchanged. The walking crouch is a quarter of the original, and the leg reach keeps about 16 deg of
  knee bend (0.990 of the leg length instead of 0.996) so a stance leg never locks straight.
- `Village::walking` (`upstream/WinterJourney/Village/village.hpp`): the same three quarters of the authored hip drop
  is given back to adults before the legs are solved, with the same knee-bend reserve.
- `gait.hpp`: the adults' extra forward trunk lean is halved (brisk 0.042 -> 0.022 rad, stroller 0.008 -> 0,
  trudger 0.030 -> 0.018, loaded 0.018 -> 0.010).

Hands, held lanterns, parcels, sled cords and grips are solved after the pelvis, so everything an adult carries
follows the new height.

## Result

After the fix ([gait-after.md](gait-after.md)):

| Adults | Before | After |
|---|---:|---:|
| Stance knee, median | 37 deg | 16.5 deg |
| Stance samples bent > 25 deg | 96 % | 28 % |
| Pelvis height / standing, median | 0.950 | 0.984 |
| Pelvis bob, p10-p90 of standing height | 0.933-0.965 | 0.946-0.995 (about 4.5 cm) |
| Trunk lean vs bind, median | 4.6 deg | 4.1 deg |
| Swing knee, p95 | 54 deg | 41 deg |

The remaining bent samples are the deliberate ones: the loaded sled puller on Peppermint market keeps part of his
9 cm crouch, and the Nativity walkers kneel. The bob now follows the stride (highest over the stance leg, lowest
in double support), as an inverted-pendulum walk does. The swing knee bends less because the same boot lift now
hangs from a higher hip; the boots still clear the snow by the original arc. A higher adult heel lift in early
swing would bring the peak back towards 55-60 deg if the gait ever reads as stiff.

`wp-tool study` is unchanged by the fix apart from a 1 cm height on one existing bough contact: ground contact,
foot slip, separations and tree clearances are all as before.

Evidence: [walk-before-after.jpg](walk-before-after.jpg) shows the same frames before (top) and after (bottom)
for Lantern Village (story 21, plate 31) and Peppermint market (story 7, plate 25).
