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
    # Trees (tools/make_trees.py)
    @{ Name = "tree_gallman.jpg"; Title = "Snow covered spruce trees (Unsplash).jpg"; Width = 2448 },
    @{ Name = "tree_fir_cold.jpg"; Title = "Fir trees in the cold snow (Unsplash).jpg"; Width = 3840 },
    @{ Name = "tree_yosemite.jpg"; Title = "Yosemite National Park trees (Unsplash).jpg"; Width = 3840 }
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
