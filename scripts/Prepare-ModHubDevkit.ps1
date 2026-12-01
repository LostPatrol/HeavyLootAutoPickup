# Stage the pinned editor interfaces used by the Mod Hub Blueprint graphs.
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$destination = Join-Path $projectRoot 'engine/FSD/Content/_ModHub'
# Reuse Enemy Wave Indicator's verified devkit when building from the shared workspace.
$localDevkit = Join-Path (Split-Path $projectRoot -Parent) 'EnemyWaveIndicator/engine/FSD/Content/_ModHub'
# Match the interface definitions already used by Enemy Wave Indicator.
$revision = 'd6ff9fac56abf15937a01824332aa970232768f6'
$hashes = @{
    IHub = 'C1AB428E26A86336B62D6CAB88DF85BA361863BE688D1E41FB3D8169FF75E069'
    IHubMod = 'F5BDEEB6A9D90D06BCE78CAED4E6F156101D22191C885B5D2965980CD776E7ED'
    IHubPageWidget = '77409B31C25966FEC0CC0E4A334AFC4EB172BB40542BAC3D7436ADA133911A41'
}

$null = New-Item -ItemType Directory -Path $destination -Force
foreach ($name in $hashes.Keys) {
    $filename = "$name.uasset"
    $file = Join-Path $destination $filename
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) {
        $source = Join-Path $localDevkit $filename
        if ((Test-Path -LiteralPath $source -PathType Leaf) -and (Get-FileHash -LiteralPath $source).Hash -eq $hashes[$name]) {
            Copy-Item -LiteralPath $source -Destination $file
        } else {
            Invoke-WebRequest "https://raw.githubusercontent.com/trumank/drg-mods/$revision/Content/_ModHub/$filename" -OutFile $file
        }
    }
    if ((Get-FileHash -LiteralPath $file).Hash -ne $hashes[$name]) { throw "Unexpected Mod Hub interface contents at $file" }
}
