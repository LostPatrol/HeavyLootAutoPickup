# Cook and verify the Blueprint-only gameplay mod for MintCat.
#Requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games\UE_4.27'),
    [string]$OutputDirectory,
    [switch]$Release
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$project = Join-Path $projectRoot 'engine\FSD\FSD.uproject'
$engine = Join-Path $EngineRoot 'Engine'
$editor = Join-Path $engine 'Binaries\Win64\UE4Editor-Cmd.exe'
$unrealPak = Join-Path $engine 'Binaries\Win64\UnrealPak.exe'
$build = Join-Path $engine 'Build\BatchFiles\Build.bat'
$version = Get-Content -LiteralPath (Join-Path $engine 'Build\Build.version') -Raw | ConvertFrom-Json
if ($version.MajorVersion -ne 4 -or $version.MinorVersion -ne 27 -or $version.PatchVersion -ne 2) {
    throw "Expected Unreal Engine 4.27.2 at $EngineRoot."
}

# Use the same authoring path while keeping all diagnostic assets out of the release.
$name = if ($Release) { 'HeavyLootAutoPickup' } else { 'LargeLootPickupBeta' }
$mode = if ($Release) { '-Release' } else { '-Beta' }
$marker = if ($Release) { 'HLAP_RELEASE_GENERATED' } else { 'LLP_BETA_GENERATED' }
$label = if ($Release) { 'release' } else { 'beta' }
$run = Join-Path $projectRoot ("agent\codex\$label-build-" + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$dist = if ($OutputDirectory) { $OutputDirectory } else { Join-Path $projectRoot 'dist' }
$null = New-Item -ItemType Directory -Path $run, $dist -Force

# Fail on tool errors and show the path to the corresponding build log.
function Invoke-BetaBuildStep {
    param([string]$Tool, [string]$Step, [string[]]$Arguments)

    $log = Join-Path $run "$Step.log"
    & $Tool @Arguments *> $log
    if ($LASTEXITCODE -ne 0) {
        Get-Content -LiteralPath $log -Tail 24 | Write-Host
        throw "$Step failed. See $log"
    }
}

if ($Release) { & (Join-Path $PSScriptRoot 'Prepare-ModHubDevkit.ps1') }
Invoke-BetaBuildStep $build 'build' @('FSDEditor', 'Win64', 'Development', "-Project=$project",
    '-WaitMutex', '-NoHotReloadFromIDE')
$common = @($project, '-unattended', '-nullrhi', '-nosplash', '-nosound', '-nocrashreports')
$authorLog = Join-Path $run 'author-editor.log'
Invoke-BetaBuildStep $editor 'author' ($common + @('-run=LootAuthor', $mode, "-abslog=$authorLog"))
if (!(Select-String -LiteralPath $authorLog -SimpleMatch $marker -Quiet)) {
    throw "Blueprint generation did not finish. See $authorLog"
}

$cooked = Join-Path $run 'Cooked'
$content = Join-Path (Split-Path $project) "Content\$name"
$cookLog = Join-Path $run 'cook-editor.log'
Invoke-BetaBuildStep $editor 'cook' ($common + @('-run=Cook', '-TargetPlatform=WindowsNoEditor', "-CookDir=$content",
    "-OutputDir=$cooked", '-NoDefaultMaps', '-NoGameAlwaysCook', '-unversioned', "-abslog=$cookLog"))
$registry = Join-Path $run 'AssetRegistry.bin'
$cookedRegistry = Join-Path $cooked 'FSD\AssetRegistry.bin'
Invoke-BetaBuildStep $editor 'registry' ($common + @('-run=LootAuthor', $mode,
    "-RegistryInput=$cookedRegistry", "-RegistryOutput=$registry", "-abslog=$(Join-Path $run 'registry-editor.log')"))

# Package only the owned runtime assets and their filtered asset registry.
$files = [ordered]@{ 'AssetRegistry.bin' = $registry }
$packages = if ($Release) {
    @('InitCave', 'InitSpacerig', 'SG_LootSettings', 'BP_LootHub', 'WBP_LootSettings')
} else {
    @('InitCave', 'SG_Probe')
}
$assetFiles = foreach ($package in $packages) { "$package.uasset"; "$package.uexp" }
foreach ($file in $assetFiles) {
    $files["Content/$name/$file"] = Join-Path $cooked "FSD\Content\$name\$file"
}
$response = Join-Path $run 'pak-response.txt'
$files.GetEnumerator() | ForEach-Object {
    if (!(Test-Path -LiteralPath $_.Value -PathType Leaf)) { throw "Missing cooked file $($_.Value)" }
    if ($Release) {
        $payload = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($_.Value))
        if ($payload -match 'SG_Probe|LLPM_|PrintString|LLPBetaSkipDepositCallbacks' -or
            ($payload.Contains('SaveGameToSlot') -and $_.Key -notlike '*/WBP_LootSettings.*')) {
            throw "Development references in $($_.Key)."
        }
    }
    '"{0}" "../../../FSD/{1}"' -f $_.Value, $_.Key
} | Set-Content -LiteralPath $response -Encoding utf8NoBOM

$pakName = if ($Release) { "${name}_P.pak" } else { "$name.pak" }
$candidate = Join-Path $run $pakName
Invoke-BetaBuildStep $unrealPak 'pack' @($candidate, "-Create=$response", '-abslog=NUL')
Invoke-BetaBuildStep $unrealPak 'verify' @($candidate, '-Verify', '-abslog=NUL')
$verify = Get-Content -LiteralPath (Join-Path $run 'verify.log') -Raw
if ($verify -notmatch "\bhealthy, $($files.Count) files checked\.") { throw "Pak verification failed. See $run\verify.log" }
Invoke-BetaBuildStep $unrealPak 'list' @($candidate, '-List', '-abslog=NUL')
$listing = Get-Content -LiteralPath (Join-Path $run 'list.log') -Raw
$entries = @([regex]::Matches($listing, '"([^"\r\n]+)" offset: \d+, size: \d+ bytes, sha1: [\da-fA-F]{40}') |
    ForEach-Object { $_.Groups[1].Value })
if ($listing -notmatch '(?m)\bMount point \.\./\.\./\.\./FSD/\r?$' -or $entries.Count -ne $files.Count -or
    (Compare-Object @($files.Keys) $entries -CaseSensitive)) {
    throw "Unexpected Pak mount or contents. See $run\list.log"
}

$pak = Join-Path $dist $pakName
Copy-Item -LiteralPath $candidate -Destination $pak -Force
Get-FileHash -LiteralPath $pak -Algorithm SHA256
if ($Release) {
    # Publish one flat archive importable by MintCat and the game's mod integration.
    $releaseVersion = '1.2.0'
    $filename = "$name-$releaseVersion.zip"
    $candidateZip = Join-Path $run $filename
    Compress-Archive -LiteralPath $candidate -DestinationPath $candidateZip
    $archive = [IO.Compression.ZipFile]::OpenRead($candidateZip)
    try {
        if ($archive.Entries.Count -ne 1 -or $archive.Entries[0].FullName -cne $pakName) {
            throw 'Release ZIP must contain exactly one root Pak.'
        }
        $entry = $archive.Entries[0].Open()
        try {
            if ((Get-FileHash -InputStream $entry).Hash -cne (Get-FileHash -LiteralPath $pak).Hash) {
                throw 'Release ZIP payload differs from the verified Pak.'
            }
        } finally { $entry.Dispose() }
    } finally { $archive.Dispose() }
    $zip = Join-Path $dist $filename
    Copy-Item -LiteralPath $candidateZip -Destination $zip -Force
    Get-Item -LiteralPath $zip | Select-Object FullName,Length
}
Write-Host "Build evidence: $run"
