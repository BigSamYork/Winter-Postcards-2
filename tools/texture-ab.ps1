# A/B renders for the material textures: each card in both styles with and without textures (WP_NO_TEXTURES).
# Usage: powershell -ExecutionPolicy Bypass -File tools\texture-ab.ps1 [-Dir studies\r1\s7\ab] [-Cards "6:0:10,1:0:10"]
param([string]$Dir = "studies\r1\s7\ab", [string]$Cards = "", [int[]]$Styles = @(0, 1))
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
New-Item -ItemType Directory -Force $Dir | Out-Null
# plate:story:time - canyon, gorge, avenue, rink, depot, cabin door, snowball court, brick street, lighthouse,
# Grand Canyon rim, desert, deer forest, glacier elves, village
$list = if ($Cards) { $Cards -split ',' } else {
    @("6:0:10", "1:0:10", "11:5:20", "13:15:12", "24:9:12", "28:8:14", "29:3:20", "21:18:10", "14:0:10", "16:0:10",
      "18:0:10", "4:2:16", "22:16:60", "31:21:14")
}
foreach ($c in $list) {
    $p, $st, $t = $c -split ':'
    foreach ($s in $Styles) {
        $env:WP_NO_TEXTURES = "1"
        & .\out\wp-tool.exe shot "$Dir\p$($p)_s$($s)_a.jpg" $st $p $t 1 $s | Out-Null
        Remove-Item Env:WP_NO_TEXTURES
        & .\out\wp-tool.exe shot "$Dir\p$($p)_s$($s)_b.jpg" $st $p $t 1 $s | Out-Null
    }
}
Write-Host "A/B pairs in $Dir (_a procedural, _b textured)"
