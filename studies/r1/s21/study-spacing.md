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
| 0 | 1 | 23 | 290 | 9.7 cm | 0.0 cm | 0.2 s |
| 1 | 2 | 4 | 437 | 0.3 cm | 0.0 cm | 1.4 s |
| 2 | 3 | 29 | 534 | 4.2 cm | 0.0 cm | 0.9 s |
| 3 | 5 | 11 | 1780 | 16.9 cm | 0.0 cm | 2.0 s |
| 4 | 15 | 13 | - | - | - | 1.2 s |
| 5 | 16 | 22 | - | - | - | 0.4 s |
| 6 | 9 | 24 | 937 | 5.5 cm | 0.0 cm | 0.7 s |
| 7 | 7 | 25 | 767 | 16.9 cm | 0.0 cm | 1.0 s |
| 8 | 8 | 28 | 60 | 43.2 cm | 0.0 cm | 0.3 s |
| 9 | 10 | 26 | 591 | 0.9 cm | 0.0 cm | 0.7 s |
| 10 | 11 | 26 | - | - | - | 0.6 s |
| 11 | 14 | 4 | 437 | 0.3 cm | 0.0 cm | 0.0 s |
| 12 | 12 | 4 | 437 | 0.3 cm | 0.0 cm | 0.0 s |
| 13 | 19 | 11 | 1780 | 16.9 cm | 0.0 cm | 0.0 s |
| 14 | 6 | 5 | - | - | - | 0.4 s |
| 15 | 13 | 14 | - | - | - | 0.1 s |
| 16 | 17 | 11 | 1780 | 16.9 cm | 0.0 cm | 0.0 s |
| 17 | 20 | 30 | 4 | 2.9 cm | 0.0 cm | 0.3 s |
| 18 | 21 | 31 | 295 | 1.8 cm | 0.0 cm | 0.5 s |
| 19 | 22 | 20 | 0 | 0.0 cm | 0.0 cm | 0.5 s |
| 20 | 4 | 29 | 530 | 2.2 cm | 0.0 cm | 0.4 s |
| 21 | 1 | 29 | 530 | 2.2 cm | 0.0 cm | 0.0 s |
| 22 | 18 | 21 | - | - | - | 0.2 s |
| 23 | 23 | 32 | - | - | - | 0.4 s |
| 24 | 24 | 33 | - | - | - | 0.4 s |
| 25 | 0 | 1 | - | - | - | 0.0 s |
| 26 | 0 | 2 | 227 | 0.2 cm | 0.0 cm | 0.2 s |
| 27 | 0 | 3 | - | - | - | 1.7 s |
| 28 | 0 | 5 | - | - | - | 0.0 s |
| 29 | 0 | 6 | - | - | - | 0.4 s |
| 30 | 0 | 7 | - | - | - | 0.3 s |
| 31 | 0 | 8 | - | - | - | 0.3 s |
| 32 | 0 | 9 | - | - | - | 0.4 s |
| 33 | 0 | 10 | - | - | - | 0.3 s |
| 34 | 0 | 14 | - | - | - | 0.0 s |
| 35 | 0 | 15 | - | - | - | 0.5 s |
| 36 | 0 | 16 | - | - | - | 0.4 s |
| 37 | 0 | 17 | - | - | - | 0.3 s |
| 38 | 0 | 18 | - | - | - | 0.4 s |
| 39 | 0 | 19 | - | - | - | 0.3 s |
| 40 | 0 | 20 | - | - | - | 1.4 s |
| 41 | 0 | 21 | - | - | - | 0.0 s |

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
| 1 | 23 | 3 | 0.31 m | 0 | 0 | - | - | - |
| 2 | 4 | 4 | -0.05 m (t 50.2, 2 / 3) | 0 | 0 | - | - | - |
| 3 | 29 | 2 | 1.51 m | 4375 | 0 | 5.7 mm | 9.7 mm | -0.0 cm |
| 5 | 11 | 11 | -0.36 m (t 34.1, 2000 / 2005) | 13276 | 2 | 3.2 mm | 6.8 mm | -0.0 cm |
| 15 | 13 | 32 | -0.38 m (t 28.0, 2007 / 2006) | 0 | 0 | glide | glide | -0.0 cm |
| 16 | 22 | 2 | 0.14 m | 6524 | 22 | 2.6 mm | 10.9 mm | -0.0 cm |
| 9 | 24 | 9 | -0.16 m (t 17.5, 3000 / 3001) | 3770 | 659 | 47.7 mm | 159.5 mm (t 29.0, 3000) | -0.0 cm |
| 7 | 25 | 8 | 0.30 m | 11795 | 1 | 2.0 mm | 10.8 mm | -0.0 cm |
| 8 | 28 | 1 | - | 756 | 0 | 2.8 mm | 12.0 mm | -0.0 cm |
| 10 | 26 | 1 | - | 0 | 0 | - | - | 50.0 cm |
| 11 | 26 | 3 | 1.45 m | 0 | 904 | - | - | -19.1 cm (t 29.4, 1029) |
| 14 | 4 | 0 | - | 0 | 0 | - | - | - |
| 12 | 4 | 7 | 0.34 m | 16065 | 0 | 1.5 mm | 18.5 mm | -0.0 cm |
| 19 | 11 | 17 | -0.36 m (t 34.1, 2000 / 2005) | 24202 | 2 | 3.3 mm | 6.8 mm | -0.0 cm |
| 6 | 5 | 0 | - | 0 | 0 | - | - | - |
| 13 | 14 | 0 | - | 0 | 0 | - | - | - |
| 17 | 11 | 11 | -0.36 m (t 34.1, 2000 / 2005) | 14497 | 2 | 3.3 mm | 6.8 mm | -0.0 cm |
| 20 | 30 | 2 | 1.50 m | 0 | 0 | glide | glide | 3.8 cm |
| 21 | 31 | 5 | 0.30 m | 10989 | 126 | 5.9 mm | 200.9 mm (t 55.8, 2000) | -0.0 cm |
| 22 | 20 | 4 | 4.75 m | 0 | 0 | glide | glide | 3.8 cm |
| 4 | 29 | 1 | - | 0 | 0 | - | - | - |
| 1 | 29 | 3 | 1.16 m | 0 | 0 | - | - | - |
| 18 | 21 | 1 | - | 246 | 0 | 0.0 mm | 0.0 mm | -39.6 cm (t 7.3, 2008) |
| 23 | 32 | 4 | 1.71 m | 36 | 670 | 140.1 mm | 140.1 mm (t 38.7, 2037) | -38.7 cm (t 52.7, 2037) |
| 24 | 33 | 3 | 1.22 m | 4581 | 1104 | 141.7 mm | 264.3 mm (t 31.0, 3003) | 0.1 cm |
| 0 | 1 | 0 | - | 0 | 0 | - | - | - |
| 0 | 2 | 0 | - | 0 | 0 | - | - | - |
| 0 | 3 | 0 | - | 0 | 0 | - | - | - |
| 0 | 5 | 0 | - | 0 | 0 | - | - | - |
| 0 | 6 | 0 | - | 0 | 0 | - | - | - |
| 0 | 7 | 0 | - | 0 | 0 | - | - | - |
| 0 | 8 | 0 | - | 0 | 0 | - | - | - |
| 0 | 9 | 0 | - | 0 | 0 | - | - | - |
| 0 | 10 | 0 | - | 0 | 0 | - | - | - |
| 0 | 14 | 0 | - | 0 | 0 | - | - | - |
| 0 | 15 | 0 | - | 0 | 0 | - | - | - |
| 0 | 16 | 0 | - | 0 | 0 | - | - | - |
| 0 | 17 | 0 | - | 0 | 0 | - | - | - |
| 0 | 18 | 0 | - | 0 | 0 | - | - | - |
| 0 | 19 | 0 | - | 0 | 0 | - | - | - |
| 0 | 20 | 0 | - | 0 | 0 | - | - | - |
| 0 | 21 | 0 | - | 0 | 0 | - | - | - |
