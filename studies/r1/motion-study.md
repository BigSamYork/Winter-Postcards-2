# Motion study (r1)

Written by `wp-tool study`. Every number below is measured by the program.

## Ground contact

The choreography stands every person and animal on y = 0. For each postcard the program samples the
choreography (12 seeds over 200 s, with visiting guests and the bear / Yeti calls where the plate takes them),
marks the 0.5 m cells under ground-level actors and reports the worst terrain height on those cells before and
after the set flattens them (`Kit::flat`). Beds deeper than 10 cm (under ice, in rivers) are excluded.
`-` means the set's ground there is level by construction (no height field to flatten) or nobody walks.

| Card | Story | Plate | Trodden cells | Worst before | Worst after | Build |
|---|---|---|---|---|---|---|
| 0 | 1 | 23 | 288 | 9.7 cm | 0.0 cm | 0.2 s |
| 1 | 2 | 4 | 368 | 0.3 cm | 0.0 cm | 0.4 s |
| 2 | 3 | 29 | 447 | 2.3 cm | 0.0 cm | 0.3 s |
| 3 | 5 | 11 | 1446 | 16.2 cm | 0.0 cm | 0.6 s |
| 4 | 15 | 13 | - | - | - | 0.2 s |
| 5 | 16 | 22 | - | - | - | 0.2 s |
| 6 | 9 | 24 | 875 | 5.3 cm | 0.0 cm | 0.6 s |
| 7 | 7 | 25 | 215 | 1.8 cm | 0.0 cm | 0.5 s |
| 8 | 8 | 28 | 60 | 43.2 cm | 0.0 cm | 0.2 s |
| 9 | 10 | 26 | 721 | 0.8 cm | 0.0 cm | 1.1 s |
| 10 | 11 | 26 | 721 | 0.8 cm | 0.0 cm | 0.0 s |
| 11 | 14 | 4 | 368 | 0.3 cm | 0.0 cm | 0.0 s |
| 12 | 12 | 4 | 368 | 0.3 cm | 0.0 cm | 0.0 s |
| 13 | 19 | 11 | 1446 | 16.2 cm | 0.0 cm | 0.0 s |
| 14 | 6 | 5 | - | - | - | 0.3 s |
| 15 | 13 | 14 | - | - | - | 0.1 s |
| 16 | 17 | 11 | 1446 | 16.2 cm | 0.0 cm | 0.0 s |
| 17 | 20 | 30 | 4 | 2.9 cm | 0.0 cm | 0.2 s |
| 18 | 21 | 31 | 295 | 1.8 cm | 0.0 cm | 0.4 s |
| 19 | 22 | 20 | 0 | 0.0 cm | 0.0 cm | 0.4 s |
| 20 | 4 | 29 | 562 | 2.3 cm | 0.0 cm | 0.6 s |
| 21 | 1 | 29 | 562 | 2.3 cm | 0.0 cm | 0.0 s |
| 22 | 18 | 21 | - | - | - | 0.1 s |
| 23 | 0 | 1 | - | - | - | 0.1 s |
| 24 | 0 | 2 | 192 | 0.2 cm | 0.0 cm | 0.1 s |
| 25 | 0 | 3 | - | - | - | 1.3 s |
| 26 | 0 | 5 | - | - | - | 0.0 s |
| 27 | 0 | 6 | - | - | - | 0.2 s |
| 28 | 0 | 7 | - | - | - | 0.2 s |
| 29 | 0 | 8 | - | - | - | 0.2 s |
| 30 | 0 | 9 | - | - | - | 0.3 s |
| 31 | 0 | 10 | - | - | - | 0.2 s |
| 32 | 0 | 12 | - | - | - | 0.2 s |
| 33 | 0 | 14 | - | - | - | 0.0 s |
| 34 | 0 | 15 | - | - | - | 0.3 s |
| 35 | 0 | 16 | - | - | - | 0.2 s |
| 36 | 0 | 17 | - | - | - | 0.2 s |
| 37 | 0 | 18 | - | - | - | 0.2 s |
| 38 | 0 | 19 | - | - | - | 0.1 s |
| 39 | 0 | 20 | - | - | - | 0.5 s |
| 40 | 0 | 21 | - | - | - | 0.0 s |

Worst remaining height under a walker: **0.0 cm**.

## Spacing and planted feet

Each story/plate pair is sampled for 60 s at 30 Hz (seed 11, background life on).
*Clearance* is the closest approach between two ground-level bodies' footprints (people r = 0.22 m x scale,
animals r = 0.45 m x scale; negative = footprints overlap; props, vehicles and garments are not bodies, and
pairs that are both beyond the picture's edges are skipped); where negative the time and the two actors are
given. *Slip* is how far a person's sole moves between
frames while it stays planted (sole < 6 mm in both frames; moves over 0.3 m are re-entries and are skipped;
where the worst is over 2 cm its time and actor are given);
skating cards glide by design and are not measured. *Carried* counts the planted-sole samples left out because
the body moved as one: both soles moved with the root (within 3 mm of its own move of over 3 mm) or together
(the same move, over 3 mm), as a rider on a sled, cutter or train does.
*Lowest sole* is the lowest any person's sole goes (below 0 = into the floor; parts parked more than 1 m below
the floor to hide them are ignored; where it is below -2 cm the time and actor (group x 1000 + model) are given).
Overlays sharing their owner's pose are not counted as neighbours.

| Story | Plate | Actors | Clearance | Feet | Carried | Slip p99 | Slip max | Lowest sole |
|---|---|---|---|---|---|---|---|---|
| 1 | 23 | 3 | 0.36 m | 0 | 0 | - | - | - |
| 2 | 4 | 4 | 0.02 m | 0 | 0 | - | - | - |
| 3 | 29 | 2 | 1.51 m | 4375 | 0 | 5.7 mm | 9.7 mm | -0.0 cm |
| 5 | 11 | 5 | 4.31 m | 10143 | 0 | 4.1 mm | 34.4 mm (t 13.8, 2000) | -0.0 cm |
| 15 | 13 | 3 | 1.98 m | 0 | 0 | glide | glide | -0.0 cm |
| 16 | 22 | 2 | -0.14 m (t 50.1, 3000 / 3001) | 6596 | 0 | 2.3 mm | 11.3 mm | -0.0 cm |
| 9 | 24 | 9 | 0.51 m | 6601 | 0 | 1.0 mm | 2.8 mm | -0.0 cm |
| 7 | 25 | 4 | 0.30 m | 9881 | 0 | 18.2 mm | 28.2 mm (t 6.3, 1027) | -0.0 cm |
| 8 | 28 | 1 | - | 979 | 0 | 28.8 mm | 38.0 mm (t 3.3, 1035) | -0.0 cm |
| 10 | 26 | 1 | - | 0 | 0 | - | - | 50.0 cm |
| 11 | 26 | 4 | 0.98 m | 3995 | 0 | 2.9 mm | 5.3 mm | -0.0 cm |
| 14 | 4 | 0 | - | 0 | 0 | - | - | - |
| 12 | 4 | 7 | 0.35 m | 17669 | 0 | 0.0 mm | 4.4 mm | -0.0 cm |
| 19 | 11 | 11 | 0.14 m | 22334 | 0 | 3.8 mm | 34.4 mm (t 13.8, 2000) | -0.0 cm |
| 6 | 5 | 0 | - | 0 | 0 | - | - | - |
| 13 | 14 | 0 | - | 0 | 0 | - | - | - |
| 17 | 11 | 5 | 4.31 m | 10116 | 0 | 3.9 mm | 34.4 mm (t 13.8, 2000) | -0.0 cm |
| 20 | 30 | 2 | 1.50 m | 0 | 0 | glide | glide | 3.8 cm |
| 21 | 31 | 5 | 0.51 m | 12979 | 142 | 5.6 mm | 181.1 mm (t 54.0, 2000) | -0.0 cm |
| 22 | 20 | 4 | 4.75 m | 0 | 0 | glide | glide | 3.8 cm |
| 4 | 29 | 1 | - | 0 | 0 | - | - | - |
| 1 | 29 | 3 | 1.35 m | 0 | 0 | - | - | - |
| 18 | 21 | 1 | - | 246 | 0 | 0.0 mm | 0.0 mm | -39.6 cm (t 7.3, 2008) |
| 0 | 1 | 0 | - | 0 | 0 | - | - | - |
| 0 | 2 | 0 | - | 0 | 0 | - | - | - |
| 0 | 3 | 0 | - | 0 | 0 | - | - | - |
| 0 | 5 | 0 | - | 0 | 0 | - | - | - |
| 0 | 6 | 0 | - | 0 | 0 | - | - | - |
| 0 | 7 | 0 | - | 0 | 0 | - | - | - |
| 0 | 8 | 0 | - | 0 | 0 | - | - | - |
| 0 | 9 | 0 | - | 0 | 0 | - | - | - |
| 0 | 10 | 0 | - | 0 | 0 | - | - | - |
| 0 | 12 | 0 | - | 0 | 0 | - | - | - |
| 0 | 14 | 0 | - | 0 | 0 | - | - | - |
| 0 | 15 | 0 | - | 0 | 0 | - | - | - |
| 0 | 16 | 0 | - | 0 | 0 | - | - | - |
| 0 | 17 | 0 | - | 0 | 0 | - | - | - |
| 0 | 18 | 0 | - | 0 | 0 | - | - | - |
| 0 | 19 | 0 | - | 0 | 0 | - | - | - |
| 0 | 20 | 0 | - | 0 | 0 | - | - | - |
| 0 | 21 | 0 | - | 0 | 0 | - | - | - |

## Glacier decorations

Every glass ball, lamp strand and garland the elves hang is drawn from the elf's hand until a set
instant, then from its place on the fir. *Jump* is how far the piece's line (start, middle, end) moves at
that swap, sampled 1/60 s before it (Glacier card, seed 1). *Lamps lit* counts the lamps hanging on the fir.

| Piece | Count | Swaps seen | Worst jump |
|---|---|---|---|
| Glass ball | 10 | 10 | 0.0 mm |
| Lamp strand | 14 | 14 | 0.0 mm |
| Garland | 18 | 18 | 0.0 mm |

| Show clock | 30 | 60 | 100 | 150 | 200 | 260 | 318.97 |
|---|---|---|---|---|---|---|---|
| Lamps lit | 54 | 94 | 137 | 162 | 171 | 202 | 202 |

## Skate blades on the ice

Each skating card is sampled for 60 s at 30 Hz (seed 11). For every skater on the ice (not in the
air), the program skins the steel blade vertices of its actual mesh with that frame's bones and takes the
bottom of the lower blade: 0 = touching the ice, negative = cutting into it. Upstream checks require
-7...+4 mm. *Separation* is the closest approach of two skaters' centres (upstream minimum over 32 seeds:
Ribbon 2.31 m, pond 1.85 m, Superior 5.10 m).

| Card | Style | Samples | Lowest | p1 | Median | p99 | Highest | Separation |
|---|---|---|---|---|---|---|---|---|
| Ribbon Rink | Storybook | 5387 | -3.5 mm | -0.3 mm | -0.0 mm | 0.0 mm | 0.0 mm | 2.42 m |
| Ribbon Rink | Miniature | 5387 | -3.5 mm | -0.3 mm | -0.0 mm | 0.0 mm | 0.0 mm | 2.42 m |
| Lantern pond | Storybook | 3600 | -3.2 mm | -0.5 mm | 0.0 mm | 0.0 mm | 0.1 mm | 1.94 m |
| Lantern pond | Miniature | 3600 | -3.2 mm | -0.5 mm | 0.0 mm | 0.0 mm | 0.1 mm | 1.94 m |
| Superior shore | Storybook | 7181 | -4.6 mm | -0.5 mm | 0.0 mm | 0.0 mm | 0.1 mm | 5.19 m |
| Superior shore | Miniature | 7181 | -4.6 mm | -0.5 mm | 0.0 mm | 0.0 mm | 0.1 mm | 5.19 m |

## Set obstacles

Each postcard is sampled over 200 s at 2 Hz for 4 seeds (with the bear / Yeti calls where the plate takes
them). *Trunk* and *Boughs* test every vertex of each nearby actor's own mesh (Storybook, skinned with that
frame's bones) against the spruce's real outline: the largest radius its bark and its needles reach in each
10 cm slice of height and 10-degree sector. *Solid* tests the actor's footprint (people r = 0.22 m x scale,
animals 0.45 m x scale) against every other placed piece where its triangles reach into the 0.15-1.5 m band
(walls, boards, fences, props; 10 cm cells). *Depth* is the deepest an actor reaches into one (negative = the
closest it stays clear); *> 5 cm* counts actor samples deeper than that. *Worst at* gives the tree or the
actor's position (solid); the trees reached are listed under the table.

| Card | Story | Plate | Trees | Trunk | Boughs | Solid | > 5 cm | Worst at |
|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 23 | 0 | - | - | -2547 cm | 0 | - |
| 1 | 2 | 4 | 439 | -20 cm | 1 cm | - | 0 | boughs (-1.0, -8.3) at 1.41 m up, t 25.0, seed 1 yeti, actor 4 |
| 2 | 3 | 29 | 170 | - | - | -96 cm | 0 | - |
| 3 | 5 | 11 | 20 | - | - | 22 cm (-8.4, -23.4) | 71 | solid (-8.4, -23.4), t 33.5, seed 1, actor 2005 |
| 4 | 15 | 13 | 0 | - | - | -483 cm | 0 | - |
| 5 | 16 | 22 | 0 | - | - | - | 0 | - |
| 6 | 9 | 24 | 104 | - | - | -58 cm | 0 | - |
| 7 | 7 | 25 | 24 | - | - | -88 cm | 0 | - |
| 8 | 8 | 28 | 120 | - | - | -13 cm | 0 | - |
| 9 | 10 | 26 | 378 | - | - | - | 0 | - |
| 10 | 11 | 26 | 378 | - | - | - | 0 | - |
| 11 | 14 | 4 | 439 | -20 cm | 1 cm | - | 0 | boughs (-1.0, -8.3) at 1.41 m up, t 25.0, seed 1 yeti, actor 4 |
| 12 | 12 | 4 | 439 | -124 cm | -12 cm | - | 0 | - |
| 13 | 19 | 11 | 20 | - | - | 22 cm (-8.4, -23.4) | 71 | solid (-8.4, -23.4), t 33.5, seed 1, actor 2005 |
| 14 | 6 | 5 | 0 | - | - | - | 0 | - |
| 15 | 13 | 14 | 0 | - | - | - | 0 | - |
| 16 | 17 | 11 | 20 | - | - | 22 cm (-8.4, -23.4) | 71 | solid (-8.4, -23.4), t 33.5, seed 1, actor 2005 |
| 17 | 20 | 30 | 152 | - | - | -143 cm | 0 | - |
| 18 | 21 | 31 | 70 | - | - | -23 cm | 0 | - |
| 19 | 22 | 20 | 37 | - | - | -265 cm | 0 | - |
| 20 | 4 | 29 | 170 | -48 cm | 1 cm | -149 cm | 0 | boughs (-0.4, -6.7) at 0.67 m up, t 153.0, seed 2, actor 4 |
| 21 | 1 | 29 | 170 | -22 cm | 0 cm | -96 cm | 0 | boughs (2.7, -8.3) at 1.30 m up, t 11.0, seed 1 yeti, actor 4 |
| 22 | 18 | 21 | 0 | - | - | - | 0 | - |
| 23 | 0 | 1 | 0 | - | - | - | 0 | - |
| 24 | 0 | 2 | 198 | -22 cm | -5 cm | - | 0 | - |
| 25 | 0 | 3 | 3001 | - | - | - | 0 | - |
| 26 | 0 | 5 | 0 | - | - | - | 0 | - |
| 27 | 0 | 6 | 0 | - | - | - | 0 | - |
| 28 | 0 | 7 | 0 | - | - | - | 0 | - |
| 29 | 0 | 8 | 0 | - | - | - | 0 | - |
| 30 | 0 | 9 | 0 | - | - | - | 0 | - |
| 31 | 0 | 10 | 120 | - | - | - | 0 | - |
| 32 | 0 | 12 | 0 | - | - | - | 0 | - |
| 33 | 0 | 14 | 0 | - | - | - | 0 | - |
| 34 | 0 | 15 | 0 | - | - | - | 0 | - |
| 35 | 0 | 16 | 0 | - | - | - | 0 | - |
| 36 | 0 | 17 | 197 | - | - | - | 0 | - |
| 37 | 0 | 18 | 0 | - | - | - | 0 | - |
| 38 | 0 | 19 | 0 | - | - | - | 0 | - |
| 39 | 0 | 20 | 258 | - | - | - | 0 | - |
| 40 | 0 | 21 | 0 | - | - | - | 0 | - |

Trees reached deeper than 5 cm:

- none
