<#
Builds ModManager.exe, loader.exe and the mods into build/.

Needs a gcc that can emit 32-bit code; the default is MSYS2's UCRT64 toolchain
(pacman -S mingw-w64-ucrt-x86_64-gcc), which does with -m32 even though it is a 64-bit
compiler: the programs here use no C runtime, and their import libraries are generated from
tools/imports/*.def. Pass -Toolchain or set MSYS2_BIN to use another bin folder.

    ./build.ps1
    ./build.ps1 -Toolchain D:\msys64\ucrt64\bin
#>
param(
    [string]$Toolchain = $(if ($env:MSYS2_BIN) { $env:MSYS2_BIN } else { 'C:\msys64\ucrt64\bin' })
)
$ErrorActionPreference = 'Stop'

if (-not (Test-Path (Join-Path $Toolchain 'gcc.exe'))) {
    throw "gcc.exe was not found in $Toolchain. Install MSYS2 with the UCRT64 gcc, or pass -Toolchain."
}
$env:PATH = "$Toolchain;$env:PATH"

$root = $PSScriptRoot
$build = Join-Path $root 'build'
$obj = Join-Path $build 'obj'
New-Item -ItemType Directory -Force $obj | Out-Null

function Invoke-Tool {
    & $args[0] $args[1..($args.Count - 1)]
    if ($LASTEXITCODE -ne 0) { throw "$($args[0]) failed" }
}

$cflags = @('-m32', '-O2', '-std=gnu11', '-Wall', '-Wextra', '-Wno-unused-parameter',
    '-ffreestanding', '-fno-builtin', '-fno-stack-protector', '-fno-asynchronous-unwind-tables',
    '-mno-stack-arg-probe', '-march=i686')

# Import libraries for the 32-bit Windows DLLs we call.
$libs = foreach ($def in Get-ChildItem (Join-Path $root 'tools\imports') -Filter *.def) {
    $lib = Join-Path $obj "lib$($def.BaseName).a"
    Invoke-Tool dlltool -k -m i386 --as-flags=--32 --input-def $def.FullName --output-lib $lib
    $lib
}

function Build-Binary([string]$Name, [string[]]$Sources, [string]$Output, [string[]]$LinkFlags,
                      [string[]]$Objects = @()) {
    $objects = @(foreach ($src in $Sources) {
        $o = Join-Path $obj ("$Name-" + [IO.Path]::GetFileNameWithoutExtension($src) + '.o')
        Invoke-Tool gcc @cflags -c $src -o $o
        $o
    }) + $Objects
    New-Item -ItemType Directory -Force (Split-Path $Output) | Out-Null
    Invoke-Tool ld -m i386pe --enable-stdcall-fixup @LinkFlags -o $Output @objects @libs
    Write-Host "built $Output"
}

$crt = Join-Path $root 'tools\crt.c'
$launch = Join-Path $root 'loader\launch.c'
$launcher = Join-Path $root 'launcher'

# The loader: a 32-bit console program that starts Rings.exe with the mods loaded. Its version
# info has the mod manager's version, from launcher\version.h.
$loader = Join-Path $root 'loader'
$resources = Join-Path $obj 'loader-resources.o'
Invoke-Tool windres -F pe-i386 --include-dir $loader --include-dir $launcher -i (Join-Path $loader 'loader.rc') -o $resources
Build-Binary 'loader' @((Join-Path $loader 'loader.c'), $launch, $crt) (Join-Path $build 'loader.exe') `
    @('--subsystem', 'console', '-e', '_start') @($resources)

# The mod manager: the window players use to find the game, tick mods and play.
$resources = Join-Path $obj 'launcher-resources.o'
Invoke-Tool windres -F pe-i386 --include-dir $launcher -i (Join-Path $launcher 'launcher.rc') -o $resources
$sources = @(Get-ChildItem $launcher -Filter *.c | ForEach-Object FullName) + $launch + $crt
Build-Binary 'launcher' $sources (Join-Path $build 'ModManager.exe') `
    @('--subsystem', 'windows', '-e', '_start', '--stack', '0x100000,0x100000') @($resources)

# A mod's .ini in build/ holds the player's settings: the mod manager writes each change there
# at once. So a build copies the defaults only when there is no .ini yet; otherwise it keeps the
# player's values and adds the settings the file lacks, each at the end of its section.
function Merge-Settings([string]$From, [string]$To) {
    if (-not (Test-Path $To)) { Copy-Item $From $To; return }
    $lines = [Collections.Generic.List[string]]::new([string[]]@(Get-Content $To))
    $have = @{}; $last = @{}; $section = ''
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i] -match '^\s*\[(.+?)\]') { $section = $Matches[1]; $last[$section] = $i }
        elseif ($lines[$i] -match '^\s*([^;\s][^=]*?)\s*=') { $have["$section|$($Matches[1])"] = $true; $last[$section] = $i }
    }
    $missing = [ordered]@{}; $section = ''
    foreach ($line in Get-Content $From) {
        if ($line -match '^\s*\[(.+?)\]') { $section = $Matches[1] }
        elseif ($line -match '^\s*([^;\s][^=]*?)\s*=' -and -not $have["$section|$($Matches[1])"]) {
            if (-not $missing.Contains($section)) { $missing[$section] = [Collections.Generic.List[string]]::new() }
            $missing[$section].Add($line.Trim())
        }
    }
    if ($missing.Count -eq 0) { return }
    # Into the sections the file has, from the bottom up so the line numbers hold; new sections last.
    foreach ($s in @($missing.Keys | Where-Object { $last.Contains($_) } | Sort-Object { $last[$_] } -Descending)) {
        $lines.InsertRange($last[$s] + 1, $missing[$s])
    }
    foreach ($s in @($missing.Keys | Where-Object { -not $last.Contains($_) })) {
        $lines.Add(''); $lines.Add("[$s]"); $lines.AddRange($missing[$s])
    }
    Set-Content -Path $To -Value $lines -Encoding Ascii
    Write-Host "added to ${To}: $(@($missing.Values | ForEach-Object { $_ }) -join ', ')"
}

# Version info for a mod's DLL, from its mod.json: the name (its English text, when it has
# several), the version and the DLL's file name. Returns the compiled resource object.
function Build-ModResources([string]$Name, $Manifest) {
    $title = $Manifest.name
    if ($title -and $title -isnot [string]) { $title = if ($title.en) { $title.en } else { @($title.PSObject.Properties.Value)[0] } }
    if (-not $title) { $title = $Name }
    $version = if ($Manifest.version) { [string]$Manifest.version } else { '0' }
    $numbers = @(($version -split '[.+-]') | Select-Object -First 4 | ForEach-Object {
        if ($_ -match '^\d{1,5}') { [Math]::Min(65535, [int]$Matches[0]) } else { 0 }
    })
    while ($numbers.Count -lt 4) { $numbers += 0 }
    # An .rc string escapes backslashes, and doubles its quotes.
    $text = { param($s) '"' + ($s -replace '\\', '\\' -replace '"', '""') + '"' }
    $rc = @"
1 VERSIONINFO
FILEVERSION $($numbers -join ',')
PRODUCTVERSION $($numbers -join ',')
FILEOS 0x4
FILETYPE 0x2
BEGIN
    BLOCK "StringFileInfo"
    BEGIN
        BLOCK "040904b0"
        BEGIN
            VALUE "FileDescription", $(& $text "$title (a War of the Ring mod)")
            VALUE "FileVersion", $(& $text $version)
            VALUE "OriginalFilename", $(& $text $Manifest.dll)
            VALUE "ProductName", $(& $text $title)
            VALUE "ProductVersion", $(& $text $version)
        END
    END
    BLOCK "VarFileInfo"
    BEGIN
        VALUE "Translation", 0x409, 1200
    END
END
"@
    $source = Join-Path $obj "$Name-resources.rc"
    [IO.File]::WriteAllText($source, $rc, [Text.UTF8Encoding]::new($false))
    $resources = Join-Path $obj "$Name-resources.o"
    Invoke-Tool windres -F pe-i386 -c 65001 -i $source -o $resources
    $resources
}

# Each mod folder with a src/ folder builds into build/mods/<mod>/, with its .ini beside it.
foreach ($mod in Get-ChildItem (Join-Path $root 'mods') -Directory) {
    $src = Join-Path $mod.FullName 'src'
    if (-not (Test-Path $src)) { continue }
    $manifest = Get-Content (Join-Path $mod.FullName 'mod.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    $dest = Join-Path $build "mods\$($mod.Name)"
    $sources = @(Get-ChildItem $src -Filter *.c | ForEach-Object FullName) + $crt
    Build-Binary $mod.Name $sources (Join-Path $dest $manifest.dll) `
        @('--shared', '-e', '_DllMain@12', '--image-base', '0x6A000000') @(Build-ModResources $mod.Name $manifest)
    foreach ($extra in Get-ChildItem $mod.FullName -File | Where-Object { $_.Extension -in '.ini', '.json' }) {
        if ($extra.Extension -eq '.ini') { Merge-Settings $extra.FullName (Join-Path $dest $extra.Name) }
        else { Copy-Item $extra.FullName $dest -Force }
    }
}
