<#
.SYNOPSIS
  One-command local build for Windows.

.EXAMPLE
  .\build.ps1              # Debug build
  .\build.ps1 -Release     # Release build
  .\build.ps1 -Run         # build, then launch the Standalone app
  .\build.ps1 -Install     # build, then copy the .vst3 into your system VST3 folder (asks for admin)

  If PowerShell refuses to run scripts, run this once:
    Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
#>
param(
    [switch]$Release,
    [switch]$Run,
    [switch]$Install
)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
$config = if ($Release) { "Release" } else { "Debug" }

# --- Find CMake. Use the one on PATH, otherwise the copy bundled with Visual Studio.
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { throw "Visual Studio not found. Install VS 2022 with 'Desktop development with C++'." }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $cmake = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if (-not (Test-Path $cmake)) { throw "CMake not found. In the VS Installer, add 'C++ CMake tools for Windows'." }
}
Write-Host "Using CMake: $cmake" -ForegroundColor DarkGray

# --- Configure (only the first time, or after CMakeLists.txt changes; CMake handles that itself)
if (-not (Test-Path "build\CMakeCache.txt")) {
    Write-Host "Configuring (first run downloads JUCE, ~1-2 min)..." -ForegroundColor Cyan
    & $cmake -B build
    if ($LASTEXITCODE) { throw "Configure failed" }
}

# --- Build
Write-Host "Building $config..." -ForegroundColor Cyan
& $cmake --build build --config $config --parallel
if ($LASTEXITCODE) { throw "Build failed. If the .vst3 is locked, close your DAW and try again." }

$out = "build\FirstGain_artefacts\$config"
Write-Host "`nDone!" -ForegroundColor Green
Write-Host "  VST3:       $out\VST3\First Gain.vst3"
Write-Host "  Standalone: $out\Standalone\First Gain.exe"

if ($Install) {
    $dest = "$env:CommonProgramFiles\VST3"
    Write-Host "Copying to $dest (admin prompt)..." -ForegroundColor Cyan
    $src = (Resolve-Path "$out\VST3\First Gain.vst3").Path
    Start-Process powershell -Verb RunAs -Wait -ArgumentList "-NoProfile", "-Command",
        "Copy-Item -Recurse -Force '$src' '$dest'"
}

if ($Run) { Start-Process "$out\Standalone\First Gain.exe" }
