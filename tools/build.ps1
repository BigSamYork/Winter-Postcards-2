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
$srcs = Get-ChildItem src -Recurse -Filter *.cpp | Where-Object { $_.Name -notlike "*_main.cpp" -and $_.FullName -notmatch "\\(linux|macos)\\" } | ForEach-Object { $_.FullName }
$mains = Get-ChildItem src\app -Filter *_main.cpp | ForEach-Object { $_.FullName }
$libs = @("d3d11.lib", "dxgi.lib", "d3dcompiler.lib", "windowscodecs.lib", "ole32.lib", "oleaut32.lib", "user32.lib", "gdi32.lib", "shell32.lib", "advapi32.lib", "d2d1.lib", "dwrite.lib", "winmm.lib", "uuid.lib")
# Control Flow Guard, ASLR (high entropy) and DEP: the standard hardening of a modern Windows executable.
$hardenCl = @("/guard:cf")
$hardenLink = @("/guard:cf", "/DYNAMICBASE", "/HIGHENTROPYVA", "/NXCOMPAT")

# Shaders: every entry point is compiled here with fxc and embedded as bytecode named after it (compiling PS_Mesh
# at run time takes about 40 s). An entry is recompiled only when its source changed; the compiles run in parallel.
# Without fxc the executables compile the embedded sources at run time (src/render/gpu.cpp).
$entries = @(
    @("scene.hlsl", "VS_Mesh", "vs_5_0"), @("scene.hlsl", "PS_Mesh", "ps_5_0"),
    @("scene.hlsl", "PS_MeshLow", "ps_5_0"), @("scene.hlsl", "PS_MeshHigh", "ps_5_0"),
    @("scene.hlsl", "PS_DepthClip", "ps_5_0"),
    @("scene.hlsl", "VS_Shadow", "vs_5_0"), @("scene.hlsl", "VS_Sky", "vs_5_0"), @("scene.hlsl", "PS_Sky", "ps_5_0"),
    @("scene.hlsl", "VS_Snow", "vs_5_0"), @("scene.hlsl", "PS_Snow", "ps_5_0"), @("scene.hlsl", "VS_Part", "vs_5_0"),
    @("scene.hlsl", "PS_Part", "ps_5_0"), @("post.hlsl", "VS_Full", "vs_5_0"), @("post.hlsl", "PS_Prefilter", "ps_5_0"),
    @("post.hlsl", "PS_Down", "ps_5_0"), @("post.hlsl", "PS_Up", "ps_5_0"), @("post.hlsl", "PS_Dof", "ps_5_0"),
    @("post.hlsl", "PS_Composite", "ps_5_0"), @("post.hlsl", "PS_Blend", "ps_5_0"))
$fxc = "$k\bin\$sv\x64\fxc.exe"
New-Item -ItemType Directory -Force out\obj\shaders | Out-Null
$rcLines = @()
if (Test-Path $fxc) {
    $jobs = @()
    foreach ($e in $entries) {
        $src = "shaders\$($e[0])"; $cso = "out\obj\shaders\$($e[1]).cso"; $log = "out\obj\shaders\$($e[1]).log"
        if ((Test-Path $cso) -and (Get-Item $src).LastWriteTimeUtc -le (Get-Item $cso).LastWriteTimeUtc) { continue }
        $p = Start-Process -FilePath $fxc -ArgumentList "/nologo", "/O3", "/WX", "/T", $e[2], "/E", $e[1], "/Fo", $cso, $src `
             -NoNewWindow -PassThru -RedirectStandardError $log -RedirectStandardOutput "$log.out"
        $null = $p.Handle   # keeps the exit code readable after the process ends
        $jobs += @{ P = $p; Log = $log; Cso = $cso; Entry = $e[1] }
    }
    if ($jobs.Count) { Write-Host "Compiling $($jobs.Count) shader(s)" }
    $failed = @()
    foreach ($j in $jobs) {
        $j.P.WaitForExit()
        Get-Content $j.Log -ErrorAction SilentlyContinue | Where-Object { $_ -match "error|warning" } | ForEach-Object { Write-Host $_ }
        if ($j.P.ExitCode -ne 0) { Remove-Item $j.Cso -ErrorAction SilentlyContinue; $failed += $j.Entry }
    }
    if ($failed.Count) { throw "Shader compile failed: $($failed -join ', ')" }
    foreach ($e in $entries) { $rcLines += "$($e[1]) RCDATA `"$((Resolve-Path "out\obj\shaders\$($e[1]).cso").Path -replace '\\', '/')`"" }
} else { Write-Host "fxc not found: the shaders will be compiled at run time" }
[IO.File]::WriteAllLines((Join-Path $root "out\obj\shaders.rc"), [string[]]$rcLines)

$version = (Get-Content (Join-Path $root "VERSION") -TotalCount 1).Trim()
if (-not (Select-String -Path (Join-Path $root "src\version.h") -SimpleMatch "#define WP_VERSION `"$version`"" -Quiet)) {
    throw "src\version.h WP_VERSION does not match VERSION ($version)"
}
& rc.exe /nologo /i out\obj /fo out\obj\player.res src\player.rc
if ($LASTEXITCODE) { throw "rc failed" }
& rc.exe /nologo /i out\obj /d WP_TOOL /fo out\obj\tool.res src\player.rc
if ($LASTEXITCODE) { throw "rc failed (tool)" }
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
$clBase = @("/nologo", "/c", "/std:c++17", "/EHsc", "/W4", "/wd4100", "/wd4201", "/wd4324", "/MP", "/DUNICODE", "/D_UNICODE") + $hardenCl + $opt
# Objects compiled with other flags are stale too.
$flagFile = "out\obj\cl-flags.txt"; $flagSig = $clBase -join " "
$flagsChanged = -not (Test-Path $flagFile) -or (Get-Content $flagFile -Raw).Trim() -ne $flagSig
$stale = @()
foreach ($s in ($srcs + $mains)) {
    $obj = "out\obj\" + [IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
    if ($flagsChanged -or -not (Test-Path $obj)) { $stale += $s; continue }
    $t = (Get-Item $obj).LastWriteTimeUtc
    $newest = (@($s) + (Get-Deps $s) | ForEach-Object { (Get-Item $_).LastWriteTimeUtc } | Sort-Object -Descending | Select-Object -First 1)
    if ($newest -gt $t) { $stale += $s }
}
if ($stale.Count) {
    Write-Host "Compiling $($stale.Count) file(s)"
    $clArgs = $clBase + @("/Fo:out\obj\") + $stale
    & cl.exe @clArgs
    if ($LASTEXITCODE) { throw "Compile failed" }
    [IO.File]::WriteAllText((Join-Path $root $flagFile), $flagSig)
}
$objs = $srcs | ForEach-Object { "out\obj\" + [IO.Path]::GetFileNameWithoutExtension($_) + ".obj" }
& link.exe /nologo /OUT:out\WinterPostcards.exe /SUBSYSTEM:WINDOWS @hardenLink @objs out\obj\player_main.obj out\obj\player.res @libs
if ($LASTEXITCODE) { throw "Link (player) failed" }
& link.exe /nologo /OUT:out\wp-tool.exe /SUBSYSTEM:CONSOLE @hardenLink @objs out\obj\tool_main.obj out\obj\tool.res @libs
if ($LASTEXITCODE) { throw "Link (tool) failed" }
Write-Host "Built out\WinterPostcards.exe and out\wp-tool.exe"
