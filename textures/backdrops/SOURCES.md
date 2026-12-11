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
| `zion_overlook` | 5 Canyon at night (overlook) | [The Towers in Snow](https://commons.wikimedia.org/wiki/File:The_Towers_in_Snow_(8433360378).jpg) | Zion National Park (NPS) | Public domain (US government work) |
| `grand_canyon` | 16 Grand Canyon rim at sunset | [Grand Canyon National Park, Sunset Before the 2013 Winter Solstice](https://commons.wikimedia.org/wiki/File:Grand_Canyon_National_Park,_Sunset_Before_the_2013_Winter_Solstice_-_Flickr_-_Grand_Canyon_NPS.jpg) | Grand Canyon National Park (NPS) | Public domain (US government work) |
| `joshua_tree` | 18 Joshua Tree desert at dusk | [Sunset in Joshua Tree (Unsplash)](https://commons.wikimedia.org/wiki/File:Sunset_in_Joshua_Tree_(Unsplash).jpg) | frank mckenna (Unsplash) | CC0 1.0 |
| `death_valley` | 19 Salt flats under the Milky Way | [Dusk over the sand and scattered shrubs, Mesquite Flat Sand Dunes, Death Valley National Park](https://commons.wikimedia.org/wiki/File:Dusk_over_the_sand_and_scattered_shrubs,_Mesquite_Flat_Sand_Dunes,_Death_Valley_National_Park.jpg) | Z3lvs | CC0 1.0 |
| `rainier_peak` | 11, 25 Mountain Avenue / Lantern Market | [Mount Rainier in Winter](https://commons.wikimedia.org/wiki/File:Mount_Rainier_in_Winter_(522c96a0-9a05-47b1-8d9a-c11597f8793f).JPG) | Mount Rainier National Park (NPS) | Public domain (US government work) |
| `robson_ridge` | 2, 29, 24, 17 Forest clearings & station | [Snow covered mountains in Mount Robson (Unsplash)](https://commons.wikimedia.org/wiki/File:Snow_covered_mountains_in_Mount_Robson_(Unsplash).jpg) | Tim Gouw (Unsplash) | CC0 1.0 |
| `superior_shore` | 14, 20 Lighthouse & Lake Superior | [Gfp-michigan-pictured-rocks-national-lakeshore-lake-landscape](https://commons.wikimedia.org/wiki/File:Gfp-michigan-pictured-rocks-national-lakeshore-lake-landscape.jpg) | Yinan Chen | Public domain (PD-self) |
| `alpine_crest` | 4, 26, 10, 28, 31, 13, 30 Alpine ridges | [Snow mountain background photo (Unsplash)](https://commons.wikimedia.org/wiki/File:Snow_mountain_background_photo_(Unsplash).jpg) | Patrick Hendry (Unsplash) | CC0 1.0 |
| `lighthouse_wp1` | 14 Lighthouse / Snowy owl | Split Rock Lighthouse & cliff cutout from Winter Postcards 1 (`plate14.png`), sky & water masked out for live 3D ocean, stars, aurora & shooting stars | BigSamYork (Winter Postcards 1) | MIT License (requested by author) |
| `winter_wonderland` | 33 Santa's Workshop (window view) | [Frozen winter forest (Unsplash)](https://commons.wikimedia.org/wiki/File:Frozen_winter_forest_(Unsplash).jpg) | Unsplash contributor | CC0 1.0 |
