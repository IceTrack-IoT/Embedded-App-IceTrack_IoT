#requires -Version 5.1
<#
.SYNOPSIS
    Prepares a flat folder to upload to wokwi.com without the Modest IoT library.

.DESCRIPTION
    Copies the application sources, diagram.json and only the Modest IoT Nano Framework
    files the firmware reaches through its #include directives (followed transitively,
    each header with its .cpp) into wokwi-web\. Framework includes written as <File.h> are
    rewritten to "File.h" so Wokwi compiles the local copies instead of looking for the
    library. libraries.txt only lists Adafruit NeoPixel.

    Provisioning.h is copied too (created from the template when missing): set the tunnel
    URL in it before running the script.

.PARAMETER FrameworkPath
    Folder of the modest-iot-nano-framework repository. Defaults to the sibling folder.

.EXAMPLE
    .\tools\wokwi-web.ps1
#>
param(
    [string]$FrameworkPath = ""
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

$output = Join-Path $root "wokwi-web"
if (Test-Path $output) {
    Remove-Item $output -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $output | Out-Null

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
    Copy-Source $file.FullName (Join-Path $output $file.Name)
}
foreach ($name in ($needed | Sort-Object)) {
    Copy-Source $frameworkFiles[$name] (Join-Path $output $name)
}
Copy-Item (Join-Path $root "diagram.json") $output
[System.IO.File]::WriteAllText((Join-Path $output "libraries.txt"), "Adafruit NeoPixel`n",
    (New-Object System.Text.UTF8Encoding($false)))

$total = (Get-ChildItem -Path $output -File).Count
Write-Host "Application files : $($applicationFiles.Count)"
Write-Host "Framework files   : $($needed.Count) -> $((($needed | Sort-Object) -join ', '))"
Write-Host "Folder            : $output ($total files)"
