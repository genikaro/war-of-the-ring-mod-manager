<#
Builds everything and starts the game with The One Patch, for development.

    ./run.ps1 -Game "D:\Games\War of the Ring"
    $env:WOTR_GAME = "D:\Games\War of the Ring"; ./run.ps1

-Game is the folder with Rings.exe. A running Rings.exe is closed first. The patch's log is
printed after the start; it is written to build\mods\the-one-patch\TheOnePatch.log.
#>
param(
    [string]$Game = $env:WOTR_GAME,
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
if (-not $Game) { throw 'Pass -Game with the folder that has Rings.exe, or set WOTR_GAME.' }

Get-Process Rings -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500

if (-not $NoBuild) { & (Join-Path $PSScriptRoot 'build.ps1') }

$build = Join-Path $PSScriptRoot 'build'
$dll = Join-Path $build 'mods\the-one-patch\TheOnePatch.dll'
& (Join-Path $build 'loader.exe') $Game $dll
if ($LASTEXITCODE -ne 0) { throw 'The loader could not start the game.' }

Start-Sleep -Seconds 2
Get-Content (Join-Path $build 'mods\the-one-patch\TheOnePatch.log')
