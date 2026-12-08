param([ValidateSet('Debug','Release')][string]$Configuration='Release',[switch]$Test)
$ErrorActionPreference='Stop'
$projectRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
Push-Location $projectRoot
$presetName=$Configuration.ToLower()
try {
    & cmake --preset windows-msvc -DWINDING_ENABLE_GPU_TESTS=ON
    if ($LASTEXITCODE) { throw 'CMake configure failed.' }
    & cmake --build --preset $presetName --parallel
    if ($LASTEXITCODE) { throw 'Build failed.' }
    if ($Test) {
        & ctest --preset $presetName --output-on-failure
        if ($LASTEXITCODE) { throw 'Tests failed.' }
    }
} finally { Pop-Location }
