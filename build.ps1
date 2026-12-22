# Build LocalMember and copy the module to the repository root.
param(
    [string]$ViseSdk = $env:VISE_SDK,
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$build = Join-Path $root "build"

if (-not $ViseSdk) {
    $candidates = @(
        (Join-Path $root "VISE-SDK"),
        (Join-Path (Split-Path $root -Parent) "VISE-SDK")
    )
    $ViseSdk = $candidates |
        Where-Object { Test-Path (Join-Path $_ "lib/cmake/VISE/VISEConfig.cmake") } |
        Select-Object -First 1
}

if (-not $ViseSdk -or -not (Test-Path (Join-Path $ViseSdk "lib/cmake/VISE/VISEConfig.cmake"))) {
    throw "VISE SDK not found. Put it in .\VISE-SDK, set VISE_SDK, or pass -ViseSdk <path>."
}

cmake -S $root -B $build -A x64 "-DCMAKE_PREFIX_PATH=$ViseSdk"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $build --config $Configuration --parallel 4
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$artifact = Join-Path $build "modules/$Configuration/LocalMember.asi"
if (-not (Test-Path $artifact)) {
    throw "Build finished, but $artifact was not found."
}

$output = Join-Path $root "LocalMember.asi"
Copy-Item $artifact $output -Force
Write-Host "Copied LocalMember.asi to $root"
