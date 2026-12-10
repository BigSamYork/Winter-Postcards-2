# Backdrop sources

Photographic backdrops (`src/render/backdrop.hpp`) are made only from photographs in the **public domain**: works of
US federal employees (National Park Service, US Fish and Wildlife Service, NOAA) or files released under CC0. No
other licence is accepted, because the backdrops are committed here and embedded in the released executable.

`tools\fetch-backdrops.ps1` downloads the sources into `textures\backdrops\source` (not tracked) and
`python tools\make_backdrops.py` (Pillow, NumPy) crops and scales them and cuts the sky mask along the skyline.

| Backdrop | Plate | Source | Author | Licence |
|---|---|---|---|---|
| `mcdonald` | 22 Glacier (Lake McDonald) | [Lake McDonald 2.17.16](https://commons.wikimedia.org/wiki/File:Lake_McDonald_2_17_16_(26221614832).jpg) | Glacier National Park (NPS) | Public domain (US government work) |
| `arctic` | 23 Arctic shore | [Clouds and ice on the Chukchi Sea](https://commons.wikimedia.org/wiki/File:Clouds_and_ice_on_the_Chukchi_Sea_(51358345735).jpg) | US Fish and Wildlife Service, Alaska | Public domain (US government work) |
| `yellowstone` | 1 Yellowstone Falls | [View of Lower Falls in the snow from Lookout Point (1)](https://commons.wikimedia.org/wiki/File:View_of_Lower_Falls_in_the_snow_from_Lookout_Point_(1)_(52559753864).jpg) | Yellowstone National Park (NPS) | Public domain (US government work) |
| `zion` | 6-9, 15 Canyon river | [Spring Snow](https://commons.wikimedia.org/wiki/File:Spring_Snow_(6871772136).jpg) | Zion National Park (NPS) | Public domain (US government work) |
| `trempealeau` | 21 Driftless town (Trempealeau) | [Snowy observations](https://commons.wikimedia.org/wiki/File:Snowy_observations_(15155356393).jpg), the frozen Mississippi and the Minnesota bluffs from the Trempealeau refuge; composited (telescope painted out, bluffs stretched about three times taller) | U.S. Fish and Wildlife Service, Midwest Region | Public domain (US government work) |
