# Builds textures\*.png from the CC0 sources (tools\fetch-textures.ps1) and GIMP-made layers, by running
# tools\gimp\make_textures.py in GIMP 3's batch mode (-Jobs GIMP instances in parallel). The build itself does
# not need GIMP: the outputs are committed and embedded into the executables (src\player.rc).
# Usage: powershell -ExecutionPolicy Bypass -File tools\make-textures.ps1 [-Only name,name] [-Jobs 4]
param([string]$Only = "", [int]$Jobs = 4, [string]$Gimp = "", [switch]$PackOnly)
$root = Split-Path -Parent $PSScriptRoot
if (-not $Gimp) {
    $cands = @("$env:LOCALAPPDATA\Programs\GIMP 3\bin\gimp-console-3.2.exe", "$env:ProgramFiles\GIMP 3\bin\gimp-console-3.2.exe",
               "$env:LOCALAPPDATA\Programs\GIMP 3\bin\gimp-console-3.0.exe", "$env:ProgramFiles\GIMP 3\bin\gimp-console-3.0.exe")
    $Gimp = $cands | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $Gimp) { throw "GIMP 3 not found; pass -Gimp <path to gimp-console-3.x.exe>" }
}
$src = Join-Path $root "textures\source"
Remove-Item (Join-Path $src "_make_textures_*.log") -ErrorAction SilentlyContinue
$script = Join-Path $root "tools\gimp\make_textures.py"
$procs = for ($k = 0; $k -lt $Jobs; $k++) {
    $env:WP_ROOT = $root; $env:WP_ONLY = $Only; $env:WP_PART = "$k/$Jobs"; $env:WP_PACK_ONLY = $(if ($PackOnly) { "1" } else { "" })
    Start-Process -FilePath $Gimp -PassThru -WindowStyle Hidden -RedirectStandardError (Join-Path $src "_gimp_err_$k.txt") `
        -ArgumentList @("-i", "--batch-interpreter", "python-fu-eval", "-b", "`"exec(open(r'$script', encoding='utf-8').read())`"", "--quit")
}
$procs | Wait-Process
Get-Content (Join-Path $src "_make_textures_*.log")

