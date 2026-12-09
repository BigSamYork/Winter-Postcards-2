# Winter Postcards 2 build script (MSVC x64 + Windows 10/11 SDK). No vcvars needed.
# Usage: powershell -ExecutionPolicy Bypass -File tools\build.ps1 [-Config Release|Debug]
param([string]$Config = "Release")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

function Find-Msvc {
    $cands = @()
    foreach ($base in @("$env:ProgramFiles\Microsoft Visual Studio", "${env:ProgramFiles(x86)}\Microsoft Visual Studio")) {
        if (Test-Path $base) { $cands += Get-ChildItem "$base\*\*\VC\Tools\MSVC" -Directory -ErrorAction SilentlyContinue }
    }
    foreach ($c in $cands) {
        $v = Get-ChildItem $c.FullName -Directory | Sort-Object Name -Descending | Where-Object { Test-Path "$($_.FullName)\bin\Hostx64\x64\cl.exe" } | Select-Object -First 1
        if ($v) { return $v.FullName }
    }
    throw "MSVC x64 tools not found. Install Visual Studio C++ Build Tools."
}
function Find-Sdk {
    $k = "${env:ProgramFiles(x86)}\Windows Kits\10"
    $v = Get-ChildItem "$k\Include" -Directory | Sort-Object Name -Descending | Where-Object { Test-Path "$k\Lib\$($_.Name)\um\x64\d3d11.lib" } | Select-Object -First 1
    if (-not $v) { throw "Windows 10/11 SDK not found." }
    return @{ Root = $k; Ver = $v.Name }
}

$msvc = Find-Msvc; $sdk = Find-Sdk; $k = $sdk.Root; $sv = $sdk.Ver
$env:PATH = "$msvc\bin\Hostx64\x64;$k\bin\$sv\x64;$env:PATH"
$env:INCLUDE = "$msvc\include;$k\Include\$sv\ucrt;$k\Include\$sv\um;$k\Include\$sv\shared;$k\Include\$sv\winrt"
$env:LIB = "$msvc\lib\x64;$k\Lib\$sv\ucrt\x64;$k\Lib\$sv\um\x64"

New-Item -ItemType Directory -Force out\obj | Out-Null
$opt = if ($Config -eq "Debug") { @("/Od", "/Zi", "/D_DEBUG") } else { @("/O2", "/DNDEBUG") }
$srcs = Get-ChildItem src -Recurse -Filter *.cpp | Where-Object { $_.Name -notlike "*_main.cpp" } | ForEach-Object { $_.FullName }
$mains = Get-ChildItem src\app -Filter *_main.cpp | ForEach-Object { $_.FullName }
$libs = @("d3d11.lib", "dxgi.lib", "d3dcompiler.lib", "windowscodecs.lib", "ole32.lib", "oleaut32.lib", "user32.lib", "gdi32.lib", "shell32.lib", "advapi32.lib", "d2d1.lib", "dwrite.lib", "winmm.lib", "bcrypt.lib", "uuid.lib")

& rc.exe /nologo /fo out\obj\player.res src\player.rc
if ($LASTEXITCODE) { throw "rc failed" }
# Incremental: recompile a source only if it, or anything it includes (recursively), is newer than its object.
$depCache = @{}
function Get-Deps([string]$file) {
    if ($depCache.ContainsKey($file)) { return $depCache[$file] }
    $depCache[$file] = @()
    $dir = Split-Path $file
    $list = New-Object System.Collections.Generic.List[string]
    foreach ($m in (Select-String -Path $file -Pattern '^\s*#include\s+"([^"]+)"' -AllMatches)) {
        $inc = [IO.Path]::GetFullPath((Join-Path $dir $m.Matches[0].Groups[1].Value))
        if (Test-Path $inc) { $list.Add($inc); foreach ($d in (Get-Deps $inc)) { $list.Add($d) } }
    }
    $depCache[$file] = $list | Select-Object -Unique
    return $depCache[$file]
}
$stale = @()
foreach ($s in ($srcs + $mains)) {
    $obj = "out\obj\" + [IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
    if (-not (Test-Path $obj)) { $stale += $s; continue }
    $t = (Get-Item $obj).LastWriteTimeUtc
    $newest = (@($s) + (Get-Deps $s) | ForEach-Object { (Get-Item $_).LastWriteTimeUtc } | Sort-Object -Descending | Select-Object -First 1)
    if ($newest -gt $t) { $stale += $s }
}
if ($stale.Count) {
    Write-Host "Compiling $($stale.Count) file(s)"
    $clArgs = @("/nologo", "/c", "/std:c++17", "/EHsc", "/W4", "/wd4100", "/wd4201", "/wd4324", "/MP", "/DUNICODE", "/D_UNICODE", "/Fo:out\obj\") + $opt + $stale
    & cl.exe @clArgs
    if ($LASTEXITCODE) { throw "Compile failed" }
}
$objs = $srcs | ForEach-Object { "out\obj\" + [IO.Path]::GetFileNameWithoutExtension($_) + ".obj" }
& link.exe /nologo /OUT:out\WinterPostcards.exe /SUBSYSTEM:WINDOWS @objs out\obj\player_main.obj out\obj\player.res @libs
if ($LASTEXITCODE) { throw "Link (player) failed" }
& link.exe /nologo /OUT:out\wp-tool.exe /SUBSYSTEM:CONSOLE @objs out\obj\tool_main.obj out\obj\player.res @libs
if ($LASTEXITCODE) { throw "Link (tool) failed" }
Write-Host "Built out\WinterPostcards.exe and out\wp-tool.exe"
