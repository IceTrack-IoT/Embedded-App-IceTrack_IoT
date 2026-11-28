#requires -Version 5.1
<#
.SYNOPSIS
    Builds (or uploads) the IceTrack firmware with arduino-cli.

.DESCRIPTION
    Arduino requires the main .ino file to match its folder name, while Wokwi expects
    sketch.ino. The script stages the sources in build/stage/IceTrack, compiles them
    against the Modest IoT Nano Framework sources and writes the binaries to build/,
    where wokwi.toml expects them.

    On the first run it creates Provisioning.h from Provisioning.example.h.

.PARAMETER FrameworkPath
    Folder of the modest-iot-nano-framework repository. Defaults to the sibling folder.

.EXAMPLE
    .\tools\build.ps1

.EXAMPLE
    .\tools\build.ps1 -Upload -Port COM5
#>
param(
    [string]$FrameworkPath = "",
    [string]$Fqbn = "esp32:esp32:esp32",
    [string]$ArduinoCli = "",
    [string]$Port = "",
    [switch]$Upload
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

if (-not $FrameworkPath) {
    $FrameworkPath = Join-Path (Split-Path -Parent $root) "modest-iot-nano-framework"
}
if (-not (Test-Path (Join-Path $FrameworkPath "library.properties"))) {
    throw "Modest IoT framework not found at '$FrameworkPath'. Pass -FrameworkPath <folder>."
}

if (-not $ArduinoCli) {
    $candidates = @(
        (Get-Command arduino-cli -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -ErrorAction SilentlyContinue),
        (Join-Path $env:LOCALAPPDATA "arduino-cli\arduino-cli.exe")
    ) | Where-Object { $_ -and (Test-Path $_) }
    if (-not $candidates) {
        throw "arduino-cli was not found. Install it or pass -ArduinoCli <path>."
    }
    $ArduinoCli = @($candidates)[0]
}

$provisioning = Join-Path $root "Provisioning.h"
if (-not (Test-Path $provisioning)) {
    Copy-Item (Join-Path $root "Provisioning.example.h") $provisioning
    Write-Warning "Created Provisioning.h from the template. Edit EDGE_BASE_URL before simulating."
}

$build = Join-Path $root "build"
$stage = Join-Path $build "stage\IceTrack"
if (Test-Path $stage) {
    Remove-Item $stage -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stage | Out-Null
Copy-Item -Path (Join-Path $root "*.h") -Destination $stage
Copy-Item -Path (Join-Path $root "*.cpp") -Destination $stage
Copy-Item -Path (Join-Path $root "sketch.ino") -Destination (Join-Path $stage "IceTrack.ino")

Write-Host "arduino-cli : $ArduinoCli"
Write-Host "Framework   : $FrameworkPath"
Write-Host "Board       : $Fqbn"

$arguments = @("compile", "--fqbn", $Fqbn, "--library", $FrameworkPath, "--warnings", "default",
               "--output-dir", $build, $stage)
if ($Upload) {
    if (-not $Port) {
        throw "Pass -Port <COMx> together with -Upload."
    }
    $arguments += @("--upload", "--port", $Port)
}

# Compiler warnings arrive on stderr; they must not abort the script
$ErrorActionPreference = "Continue"
& $ArduinoCli @arguments
exit $LASTEXITCODE
