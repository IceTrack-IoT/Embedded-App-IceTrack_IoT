#requires -Version 5.1
<#
.SYNOPSIS
    Prepares a self-contained firmware folder for wokwi.com or the Arduino IDE, without the
    Modest IoT library.

.DESCRIPTION
    Copies the application sources and only the Modest IoT Nano Framework files the firmware
    reaches through its #include directives (followed transitively, each header with its
    .cpp). Framework includes written as <File.h> are rewritten to "File.h" so the local
    copies are compiled instead of the library.

    By default it writes wokwi-web\ with diagram.json and a libraries.txt that only lists
    Adafruit NeoPixel. With -ArduinoIde it writes arduino-ide\IceTrack\IceTrack.ino, the
    layout the Arduino IDE requires (the main .ino named like its folder).

    Provisioning.h is copied too (created from the template when missing): set its values
    before running the script.

.PARAMETER FrameworkPath
    Folder of the modest-iot-nano-framework repository. Defaults to the sibling folder.

.PARAMETER ArduinoIde
    Writes the Arduino IDE sketch folder instead of the wokwi.com folder.

.EXAMPLE
    .\tools\wokwi-web.ps1

.EXAMPLE
    .\tools\wokwi-web.ps1 -ArduinoIde
#>
param(
    [string]$FrameworkPath = "",
    [switch]$ArduinoIde,
    [string]$WokwiEdgeUrl = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

if (-not $FrameworkPath) {
    $FrameworkPath = Join-Path (Split-Path -Parent $root) "modest-iot-nano-framework"
}
$frameworkSource = Join-Path $FrameworkPath "src"
if (-not (Test-Path (Join-Path $frameworkSource "Device.h"))) {
    throw "Modest IoT framework sources not found at '$frameworkSource'. Pass -FrameworkPath <folder>."
}

$provisioning = Join-Path $root "Provisioning.h"
if (-not (Test-Path $provisioning)) {
    Copy-Item (Join-Path $root "Provisioning.example.h") $provisioning
    Write-Warning "Created Provisioning.h from the template. Set EDGE_BASE_URL and run the script again."
}

if ($ArduinoIde) {
    $output = Join-Path $root "arduino-ide\IceTrack"
} else {
    $output = Join-Path $root "wokwi-web"
}
# Empty the folder instead of deleting it: the Arduino IDE keeps the folder open
New-Item -ItemType Directory -Force -Path $output | Out-Null
Get-ChildItem -Path $output -Force | Remove-Item -Recurse -Force

$includePattern = '^\s*#\s*include\s*[<"]([^>"]+)[>"]'
$frameworkFiles = @{}
Get-ChildItem -Path $frameworkSource -File | ForEach-Object { $frameworkFiles[$_.Name] = $_.FullName }

function Get-FrameworkIncludes([string]$path) {
    Select-String -Path $path -Pattern $includePattern |
        ForEach-Object { $_.Matches[0].Groups[1].Value } |
        Where-Object { $frameworkFiles.ContainsKey($_) }
}

# Application files: every source except the provisioning template
$applicationFiles = Get-ChildItem -Path $root -File |
    Where-Object { ($_.Extension -in ".h", ".cpp", ".ino") -and $_.Name -ne "Provisioning.example.h" }

# Follow the framework includes transitively, adding each header's implementation
$needed = New-Object System.Collections.Generic.HashSet[string]
$pending = New-Object System.Collections.Generic.Queue[string]
foreach ($file in $applicationFiles) {
    foreach ($name in Get-FrameworkIncludes $file.FullName) { $pending.Enqueue($name) }
}
while ($pending.Count -gt 0) {
    $name = $pending.Dequeue()
    if (-not $needed.Add($name)) { continue }
    foreach ($child in Get-FrameworkIncludes $frameworkFiles[$name]) { $pending.Enqueue($child) }
    if ($name.EndsWith(".h")) {
        $implementation = $name.Substring(0, $name.Length - 2) + ".cpp"
        if ($frameworkFiles.ContainsKey($implementation)) { $pending.Enqueue($implementation) }
    }
}

# Copy a source, rewriting framework <File.h> includes to local "File.h" includes
function Copy-Source([string]$source, [string]$destination) {
    $text = [System.IO.File]::ReadAllText($source)
    $text = [regex]::Replace($text, '#\s*include\s*<([^>]+)>', {
        param($match)
        $header = $match.Groups[1].Value
        if ($frameworkFiles.ContainsKey($header)) { "#include `"$header`"" } else { $match.Value }
    })
    [System.IO.File]::WriteAllText($destination, $text, (New-Object System.Text.UTF8Encoding($false)))
}

foreach ($file in $applicationFiles) {
    # The Arduino IDE requires the main sketch to be named like its folder
    $name = if ($ArduinoIde -and $file.Name -eq "sketch.ino") { "IceTrack.ino" } else { $file.Name }
    Copy-Source $file.FullName (Join-Path $output $name)
}
foreach ($name in ($needed | Sort-Object)) {
    Copy-Source $frameworkFiles[$name] (Join-Path $output $name)
}
if (-not $ArduinoIde) {
    # Wokwi only provides the DHT22 part: the simulation must read it, whatever the local flag says
    $wokwiProvisioning = Join-Path $output "Provisioning.h"
    $wokwiText = [System.IO.File]::ReadAllText($wokwiProvisioning)
    $wokwiText = $wokwiText -replace 'constexpr bool SIMULATION = false;', 'constexpr bool SIMULATION = true;'
    # Wokwi only offers the open Wokwi-GUEST network
    $wokwiText = $wokwiText -replace 'constexpr const char\* WIFI_SSID = ".*?";', 'constexpr const char* WIFI_SSID = "Wokwi-GUEST";'
    $wokwiText = $wokwiText -replace 'constexpr const char\* WIFI_PASSWORD = ".*?";', 'constexpr const char* WIFI_PASSWORD = "";'
    # Wokwi cannot reach the site LAN: it needs the public tunnel URL (-WokwiEdgeUrl)
    if ($WokwiEdgeUrl) {
        $wokwiText = $wokwiText -replace 'constexpr const char\* EDGE_BASE_URL = ".*?";', "constexpr const char* EDGE_BASE_URL = `"$WokwiEdgeUrl`";"
    } else {
        Write-Warning "No -WokwiEdgeUrl given: the Wokwi copy keeps the LAN URL, which Wokwi cannot reach."
    }
    [System.IO.File]::WriteAllText($wokwiProvisioning, $wokwiText, (New-Object System.Text.UTF8Encoding($false)))
    Copy-Item (Join-Path $root "diagram.json") $output
    [System.IO.File]::WriteAllText((Join-Path $output "libraries.txt"), "Adafruit NeoPixel`n",
        (New-Object System.Text.UTF8Encoding($false)))
}

$total = (Get-ChildItem -Path $output -File).Count
Write-Host "Application files : $($applicationFiles.Count)"
Write-Host "Framework files   : $($needed.Count) -> $((($needed | Sort-Object) -join ', '))"
Write-Host "Folder            : $output ($total files)"
