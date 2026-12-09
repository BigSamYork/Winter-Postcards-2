# Winter Postcards Postcard Manifest

**41 total postcards across 30 unique settings.** One postcard per story/plate pair in each shuffle round.
No repeated setting on consecutive draws. Quiet story (0) uses all 18 non-exclusive plates: 1–10, 12, 14–20, 22, 23.

## Story Lineup (23 unique stories)

| ID | Story | Plate(s) | Duration | Cast | Motion | Plate Name |
|:--:|:------|:---------|:---------|:-----|:-------|:-----------|
| 0 | Quiet | 1,2,3,5,6,7,8,9,10,12,14,15,16,17,18,19,20,21,22,23 | 19±19s | None | None | Settings gallery |
| 1 | Bears | 23,29 | 48±32s | Bear family | Wildlife trail walk + play | Arctic Shore, Meadow Cabin |
| 2 | Deer | 4 | 48±32s | Reindeer herd | Crossing gate | Reindeer Crossing |
| 3 | Snowballs | 29 | 48±32s | Adults/children, 5 courts | Throw/catch/dodge/fall | Snowball Meadow |
| 4 | Yeti | 29,2,4,26 | 48±32s | Yeti visitor | Trail walk + tree star placement | Various woodland |
| 5 | Santa | 11 | 48±32s | Santa solo | Canyon flight (sine curve) | Santa's Walk |
| 6 | Sleigh | 5 | 41±0s | Santa+reindeer | Reindeer aerial crossing | Santa's Flight |
| 7 | Market | 25 | 48±32s | Adults, children, Claudia | Street walk + shop visits | Peppermint Market |
| 8 | Wreath | 28 | Fixed | Quiet door scene | Wreath in frame | Wreath Door |
| 9 | Express | 24 | Fixed | Locomotive, cutter, sled team | Train arrival, cutter launch | Evergreen Station |
| 10 | Cutter | 26 | 48±32s | Horse + cutter + sled team | Cutter lane traverse | Cutter Lane |
| 11 | Sled | 26 | 48±32s | Rider hierarchy | Descent + uphill tow + campfire (optional) | Sledding Hill |
| 12 | Nativity | 4,12 | 48±32s | Holy family, infant, lamb, visitors (optional) | Manger scene, kneeling poses | Nativity Shelter |
| 13 | Owl | 21,14 | 26s | Snowy owl | Flight arc, terrain banking | Wishing Tree, Lantern Trail |
| 14 | Snowman | 4 | Timing vary | Builders/children | Build + admire + snowball fight | North Village |
| 15 | Rink | 13 | 76±19s | 3 skaters (Ribbon) | All skating figures, lanes, scarves | Ribbon Rink |
| 16 | Elves | 22 | 128.2+30s | 2–4 elves | Tree decoration (202 lights), ladder choreography | Glacier Elves |
| 17 | Lantern | 11 | 48±32s | Adults walking | Lantern walk with carrying | Lantern Trail |
| 18 | Peek | 21 | 12s | Adults/children | Hide-and-peek game | Lantern Pond |
| 19 | Gifts | 11 | 48±32s | Parcel courier + guests | Delivery visits + presents | Rooftop Visitor |
| 20 | Pond | 30 | 48±32s | 2 skaters (Lantern Pond) | Skating figures, pond lanes | Lantern Pond Skating |
| 21 | Village | 31 | 70±11s | Adults/children, snowman, vendors | Market + snowman admiration + snowball | Lantern Village |
| 22 | ShoreSkate | 20 | 48±32s | 4 positions (Superior Shore) | Skating figures, shore lanes, ice patterns | Skating on Superior Shore |

## 41 Postcard Deal (per shuffle round)

**23 Active stories + 18 Quiet-only plates:**
1. Bears, 23 (Arctic)
2. Deer, 4 (Reindeer)
3. Snowballs, 29 (Meadow Court)
4. Santa, 11 (Santa Walk)
5. Rink, 13 (Ribbon)
6. Elves, 22 (Glacier)
7. Express, 24 (Station)
8. Market, 25 (Peppermint)
9. Wreath, 28 (Door)
10. Cutter, 26 (Cutter Lane)
11. Sled, 26 (Sledding)
12. Snowman, 4 (North Village)
13. Nativity, 4 (Shelter)
14. Gifts, 11 (Rooftop)
15. Sleigh, 5 (Flight)
16. Owl, 14 (Wishing)
17. Lantern, 11 (Trail Walk)
18. Pond, 30 (Pond Skating)
19. Village, 31 (Lantern Vill)
20. ShoreSkate, 20 (Superior)
21. Yeti, 29 (Optional visitor)
22. Bears, 29 (Meadow cabin)
23. Peek, 21 (Pond Hide)
24. Quiet, 1–23 (Rotation, one per round)

## Camera & Viewport

**Native: 1280×600 @30 Hz. Display: portrait 1280×800 (200 black rows above on projector).**
Horizon at 165 px. Focal length 1050 px. Camera eye height 2.15 m.
Projection: `screen_x = 640 + world_x * focal / −world_z`, `screen_y = horizon + (eye_y − world_y) * focal / −world_z`.
Ground depth from screen: `z = focal * eye / (screen_y − horizon)`.

## Motion Constraints & Fidelity Checks

| System | Min Spacing | Ground Gap | Contact Error | Test Count |
|--------|------------|-----------|---|------|
| Ribbon Rink (3 skaters) | 2.31 m | ≤1.3 mm | Blade on ice | 1,658,304 poses |
| Lantern Pond (2 skaters) | 1.85 m | ≤1.3 mm | Blade on ice | Subset of pond |
| Superior Shore (4 positions) | 5.10 m | ≤1.3 mm | Blade on ice | Full 4.7 s glide |
| Snowball (5 courts) | Variable | Sole contact | Boot stamp | 150,630 strikes |
| Walking (15 roles) | Site-specific | Head <14 mm bounce | Sole planted | All 269,974 poses |
| Builder/Snowman | Site-specific | Crouch <100 mm | Planted knees | 28,332 poses |
| Sled descent | Same descent curve | Rider contact | Sled base | All riders, all decents |

## Hold Times & Fade Timing

**Fade duration: 3.2 seconds** (crossfade + dissolve sampler).
**Hold by story:**
- Quiet: 19±19 s (variable per plate)
- Rink: 76±19 s
- Elves: 128.2 s + 30 s farewell
- Village: 70±11 s
- Pond: 48±32 s (default)
- Peek: 12 s
- Sleigh: 41 s (fixed)
- Other: 48±32 s or 12–26 s (varies)

**A key:** Restore story-specific timing (let Elves finish farewell before cutting).

## Guest Dispatch Rules

Calls (B: Bears, Y: Yeti) trigger with probability on suitable woodland trails (plates 2, 4, 26, 29).
- Bears: cannot appear in Nativity, only on suitable scenery/story combinations
- Yeti: places star on tree, respects hoof-trail clearance
- Requests queue until a suitable scene arrives; held for ≥40 s before dispatch timeout

## Shuffle Constraints

1. **41 cards unique per round** (no duplicates)
2. **No adjacent repeats of `setting(plate)`** (cards sharing a plate don't play back-to-back)
3. **Seed determinism**: `shuffleKey(seed ^ round*0x9e3779b9)` → deterministic Fisher-Yates shuffle
4. **Four-hour route**: >115 unique seeds, all 23 stories, all 30 plates verified

---

**Source: Winter Postcards 1.4.5 MIT player source, reverse-read from route.hpp, visits.hpp, show_types.hpp, motion studies.**
