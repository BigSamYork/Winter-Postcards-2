param([int[]]$Plates = @(6), [int]$Story = 0, [double]$Time = 10, [int]$Style = 0, [string]$Tag = "", [string]$Dir = "studies\r1\s4", [switch]$NoBuild)
# Dev helper: build, then render one shot per plate into $Dir (default studies\r1\s4).
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
if (-not $NoBuild) {
    $b = cmd /c build.cmd 2>&1
    $err = $b | Select-String -Pattern "error|warning C"
    if ($err) { $err | Select-Object -First 20 | ForEach-Object { $_.Line } }
    if ($LASTEXITCODE -ne 0) { "BUILD FAILED"; exit 1 }
}
$d = $Dir; New-Item -ItemType Directory -Force $d | Out-Null
foreach ($p in $Plates) {
    $o = "$d\p$p`_st$Story`_s$Style$Tag.png"
    & .\out\wp-tool.exe shot $o $Story $p $Time 1 $Style | Select-Object -Last 1
}
