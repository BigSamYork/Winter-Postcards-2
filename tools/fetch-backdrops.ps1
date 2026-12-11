# Downloads the public-domain photographs the backdrops are made from (textures/backdrops/SOURCES.md) from
# Wikimedia Commons into textures\backdrops\source (not tracked). tools\make_backdrops.py turns them into
# textures\backdrops\*.jpg.
# Usage: powershell -ExecutionPolicy Bypass -File tools\fetch-backdrops.ps1
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dest = Join-Path $root "textures\backdrops\source"
New-Item -ItemType Directory -Force $dest | Out-Null
$ua = @{ "User-Agent" = "WinterPostcards2-backdrops/1.0 (https://github.com/BigSamYork/Winter-Postcards-2)" }
# Local file name, Commons file title, width to fetch.
$files = @(
    @{ Name = "mcdonald_feb.jpg"; Title = "Lake McDonald 2 17 16 (26221614832).jpg"; Width = 3840 },
    @{ Name = "arctic_clouds3.jpg"; Title = "Clouds and ice on the Chukchi Sea (51358345735).jpg"; Width = 3840 },
    @{ Name = "yellowstone_lookout.jpg"; Title = "View of Lower Falls in the snow from Lookout Point (1) (52559753864).jpg"; Width = 3840 },
    @{ Name = "zion_spring.jpg"; Title = "Spring Snow (6871772136).jpg"; Width = 3840 },
    @{ Name = "trempealeau_refuge.jpg"; Title = "Snowy observations (15155356393).jpg"; Width = 2048 },
    @{ Name = "zion_towers.jpg"; Title = "The Towers in Snow (8433360378).jpg"; Width = 3688 },
    @{ Name = "grand_canyon_solstice.jpg"; Title = "Grand Canyon National Park, Sunset Before the 2013 Winter Solstice - Flickr - Grand Canyon NPS.jpg"; Width = 2500 },
    @{ Name = "joshua_tree_sunset.jpg"; Title = "Sunset in Joshua Tree (Unsplash).jpg"; Width = 3840 },
    @{ Name = "death_valley_dusk.jpg"; Title = "Dusk over the sand and scattered shrubs, Mesquite Flat Sand Dunes, Death Valley National Park.jpg"; Width = 3840 },
    @{ Name = "rainier_winter.jpg"; Title = "Mount Rainier in Winter (522c96a0-9a05-47b1-8d9a-c11597f8793f).JPG"; Width = 3840 },
    @{ Name = "robson_snow.jpg"; Title = "Snow covered mountains in Mount Robson (Unsplash).jpg"; Width = 2992 },
    @{ Name = "pictured_rocks.jpg"; Title = "Gfp-michigan-pictured-rocks-national-lakeshore-lake-landscape.jpg"; Width = 3311 },
    @{ Name = "alpine_crest.jpg"; Title = "Snow mountain background photo (Unsplash).jpg"; Width = 3840 },
    @{ Name = "winter_wonderland.jpg"; Title = "Frozen winter forest (Unsplash).jpg"; Width = 1600 },
    # Trees (tools/make_trees.py)
    @{ Name = "tree_gallman.jpg"; Title = "Snow covered spruce trees (Unsplash).jpg"; Width = 2448 },
    @{ Name = "tree_fir_cold.jpg"; Title = "Fir trees in the cold snow (Unsplash).jpg"; Width = 3840 },
    @{ Name = "tree_yosemite.jpg"; Title = "Yosemite National Park trees (Unsplash).jpg"; Width = 3840 },
    @{ Name = "tree_two_spruce.jpg"; Title = "Two spruce trees on a winter's day (Unsplash).jpg"; Width = 3840 },
    @{ Name = "tree_norris_canyon.jpg"; Title = "Snow laden trees along the Norris to Canyon Road (31218031662).jpg"; Width = 3840 },
    @{ Name = "tree_norris_mammoth.jpg"; Title = "Snow laden trees on Norris to Mammoth Road (a83faacf-7b81-4790-81ad-cf97013fccfd).jpg"; Width = 3840 }
)
foreach ($f in $files) {
    $out = Join-Path $dest $f.Name
    if (Test-Path $out) { Write-Host "have $($f.Name)"; continue }
    $api = "https://commons.wikimedia.org/w/api.php?action=query&format=json&prop=imageinfo&iiprop=url&iiurlwidth=$($f.Width)&titles=" + [uri]::EscapeDataString("File:" + $f.Title)
    $r = Invoke-RestMethod -UseBasicParsing $api -Headers $ua
    $ii = ($r.query.pages.PSObject.Properties.Value | Select-Object -First 1).imageinfo[0]
    Write-Host "fetch $($f.Name)"
    Invoke-WebRequest -UseBasicParsing $ii.thumburl -OutFile $out -Headers $ua
    Start-Sleep -Milliseconds 800
}
Write-Host "Sources in $dest"
