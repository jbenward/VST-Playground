<#
.SYNOPSIS
  One-command local build for Windows.

.EXAMPLE
  .\build.ps1                      # Debug build of Datapath-8
  .\build.ps1 -Run                 # build, then launch the Standalone app
  .\build.ps1 -Release -Install    # optimized build, copied into your system VST3 folder (asks for admin)
  .\build.ps1 -Test                # build and run the DSP tests
  .\build.ps1 -Plugin FirstGain    # work on a different plugin

  If PowerShell refuses to run scripts, run this once:
    Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
#>
param(
    [ValidateSet("Datapath", "FirstGain")]
    [string]$Plugin = "Datapath",
    [switch]$Release,
    [switch]$Test,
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
Write-Host "Building $Plugin ($config)..." -ForegroundColor Cyan
$targets = @("${Plugin}_VST3", "${Plugin}_Standalone")
if ($Test) { $targets += "${Plugin}Tests" }
& $cmake --build build --config $config --parallel --target @targets
if ($LASTEXITCODE) { throw "Build failed. If the .vst3 is locked, close your DAW and try again." }

if ($Test) {
    & "build\plugins\$Plugin\${Plugin}Tests_artefacts\$config\${Plugin}Tests.exe"
    if ($LASTEXITCODE) { throw "Tests failed" }
}

$out = "build\plugins\$Plugin\${Plugin}_artefacts\$config"
$vst3 = Get-ChildItem "$out\VST3" -Filter *.vst3 | Select-Object -First 1
$exe  = Get-ChildItem "$out\Standalone" -Filter *.exe | Select-Object -First 1
Write-Host "`nDone!" -ForegroundColor Green
Write-Host "  VST3:       $($vst3.FullName)"
Write-Host "  Standalone: $($exe.FullName)"

if ($Install) {
    $dest = "$env:CommonProgramFiles\VST3"
    Write-Host "Copying to $dest (admin prompt)..." -ForegroundColor Cyan
    $src = $vst3.FullName
    Start-Process powershell -Verb RunAs -Wait -ArgumentList "-NoProfile", "-Command",
        "Copy-Item -Recurse -Force '$src' '$dest'"
}

if ($Run) { Start-Process $exe.FullName }
