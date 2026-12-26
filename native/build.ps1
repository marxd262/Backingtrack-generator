# Configures and builds native/, then runs the tests.
#   native\build.ps1              app and core
#   native\build.ps1 -NoApp       core and tests only (no JUCE download)
#   native\build.ps1 -Run         build, then start the app
#   native\build.ps1 -NoTests     build without running the tests (start.cmd: -Run -NoTests -IfChanged; run_tests.cmd runs them)
#   native\build.ps1 -IfChanged   build only when something that goes into the app changed since its last finished build (start.cmd)
#   native\build.ps1 -Tuning      for measuring: the analysis takes its numbers from the environment (tools\analysis-sweep.ps1)
param([string]$Config = 'Release', [switch]$NoApp, [switch]$Run, [switch]$NoTests, [switch]$Tuning, [switch]$IfChanged)
$ErrorActionPreference = 'Stop'

$build = Join-Path $PSScriptRoot 'build'
function Find-App {
    Get-ChildItem (Join-Path $build 'app') -Recurse -Filter '*.exe' -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match "\\$Config\\Standalone\\" } | Select-Object -First 1
}

# A finished build of the app leaves a mark that carries the time the build began. -IfChanged builds nothing while no file or folder
# that goes into the app is newer than the mark (a folder is newer when a file in it was added, removed or renamed).
$mark = Join-Path $build ".built-$Config"
if ($IfChanged -and -not $NoApp -and -not $Tuning -and (Test-Path $mark)) {
    $since = (Get-Item $mark).LastWriteTimeUtc
    $exe = Find-App
    $roots = @('CMakeLists.txt', 'app', 'core', 'platform', 'assets', 'models' | ForEach-Object { Join-Path $PSScriptRoot $_ } | Where-Object { Test-Path $_ } | Get-Item)
    $newer = @($roots) + @($roots | Where-Object PSIsContainer | Get-ChildItem -Recurse -Force) | Where-Object { $_.LastWriteTimeUtc -gt $since } | Select-Object -First 1
    if ($exe -and -not $newer) {
        "Nothing changed since the build of $($since.ToLocalTime().ToString('yyyy-MM-dd HH:mm')): not building."
        "App: $($exe.FullName)"
        if ($Run) { Start-Process $exe.FullName }
        exit 0
    }
    if ($newer) { "Changed since the last build: $($newer.FullName)" }
}

$cmake = Get-Command cmake -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source
if (-not $cmake) {
    # Visual Studio ships CMake without putting it on PATH.
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $cmake = & $vswhere -latest -products * -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1
    }
}
if (-not $cmake) { throw 'cmake not found. Install it (winget install Kitware.CMake) or the Visual Studio component "C++ CMake tools for Windows".' }

# The beat model is not in the repository; without it the analysis falls back to its own beat tracker.
if (Get-Command node -ErrorAction SilentlyContinue) { node "$PSScriptRoot\tools\get-models.mjs"; if ($LASTEXITCODE -ne 0) { Write-Warning 'beat model not downloaded' } }
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'

$app = if ($NoApp) { 'OFF' } else { 'ON' }

# Until this build has finished, nothing counts as built.
$began = Get-Date
if (Test-Path $mark) { Remove-Item $mark }
& $cmake -S $PSScriptRoot -B $build "-DBTG_BUILD_APP=$app" "-DBTG_TUNING=$(if ($Tuning) { 'ON' } else { 'OFF' })"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $cmake --build $build --config $Config --parallel
if ($LASTEXITCODE) { exit $LASTEXITCODE }
if (-not $NoTests) {
    & $ctest --test-dir $build -C $Config --output-on-failure
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
}

if (-not $NoApp) {
    $exe = Find-App
    "App: $($exe.FullName)"
    # A change made while the build ran is newer than the mark. A build for measuring (-Tuning) is not the app start.cmd means.
    if (-not $Tuning) { (New-Item $mark -ItemType File -Force).LastWriteTime = $began }
    if ($Run) { Start-Process $exe.FullName }
}
