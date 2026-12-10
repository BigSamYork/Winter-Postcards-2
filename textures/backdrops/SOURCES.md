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
