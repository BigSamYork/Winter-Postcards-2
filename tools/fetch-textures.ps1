# Downloads the public-domain (CC0 1.0) material scans the textures are made from, from ambientCG
# (https://ambientcg.com, "All assets are CC0 1.0 Universal"). They go to textures\source\<id>\ (not tracked);
# tools\gimp\make_textures.py turns them into textures\*.png. See textures\SOURCES.md.
# Usage: powershell -ExecutionPolicy Bypass -File tools\fetch-textures.ps1
param([string]$Res = "1K")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dest = Join-Path $root "textures\source"
New-Item -ItemType Directory -Force $dest | Out-Null
$ids = @(
    "Rock061", "Rock030", "Rock062", "Bark004", "Bark001", "Wood049", "PaintedWood009C", "Snow006", "Snow008A",
    "Ice003", "Fabric030", "Fabric034", "Fabric018", "Leather030", "Bricks085", "RoofingTiles013A", "Plaster001",
    "Asphalt031", "Ground049A", "Ground097", "WoodFloor040", "Plaster003", "Planks023A"
)
foreach ($id in $ids) {
    $dir = Join-Path $dest $id
    if (Test-Path (Join-Path $dir "*_Color.*")) { Write-Host "have $id"; continue }
    $zip = Join-Path $dest "$id.zip"
    Write-Host "fetch $id"
    Invoke-WebRequest -UseBasicParsing "https://ambientcg.com/get?file=$($id)_$Res-PNG.zip" -OutFile $zip -TimeoutSec 600
    Expand-Archive -Force $zip $dir
    Remove-Item $zip
}
Write-Host "Sources in $dest"
