$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$ProjectRoot = Split-Path -Parent $ScriptDir

Write-Host "Configuring project from: $ProjectRoot"
Set-Location $ProjectRoot

if (-not (Test-Path "build")) {
    New-Item -ItemType Directory -Path "build" | Out-Null
}

Set-Location "build"

# Try to find cmake
try {
    $cmakeVersion = cmake --version
    Write-Host "Found CMake: $cmakeVersion"
} catch {
    Write-Error "CMake not found in PATH."
}

# Run CMake config
cmake -S .. -B . -DCMAKE_BUILD_TYPE=Debug

if ($LASTEXITCODE -eq 0) {
    Write-Host "Configuration Successful."
} else {
    Write-Error "Configuration Failed."
}
