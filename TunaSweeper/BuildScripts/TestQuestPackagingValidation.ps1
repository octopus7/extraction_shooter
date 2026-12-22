$ErrorActionPreference = 'Stop'
$fixture = Join-Path ([IO.Path]::GetTempPath()) ('quest-validation-' + [guid]::NewGuid())
$validator = Join-Path $PSScriptRoot 'ValidateQuestTranslations.ps1'
$utf8 = [Text.UTF8Encoding]::new($false)
function Write-Fixture([string]$RelativePath, [string]$Content) {
    $path = Join-Path $fixture $RelativePath
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path)) | Out-Null
    [IO.File]::WriteAllText($path, $Content, $utf8)
}
function Assert-Validation([string]$Flavor, [bool]$Success, [string[]]$Expected = @(), [switch]$WithoutDataFileImport) {
    if ($WithoutDataFileImport) {
        $output = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $fixture 'RunWithoutDataFileImport.ps1') -Validator $validator -Flavor $Flavor -ProjectDirectory $fixture 2>&1 | Out-String
    } else {
        $output = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $validator -Flavor $Flavor -ProjectDirectory $fixture 2>&1 | Out-String
    }
    if (($LASTEXITCODE -eq 0) -ne $Success) { throw "Unexpected validator result: $output" }
    foreach ($text in $Expected) { if (-not $output.Contains($text)) { throw "Missing diagnostic '$text': $output" } }
}
try {
    Write-Fixture 'RunWithoutDataFileImport.ps1' @'
param([string]$Validator, [string]$Flavor, [string]$ProjectDirectory)
Import-Module Microsoft.PowerShell.Utility
Remove-Item Function:\Import-PowerShellDataFile
$PSModuleAutoLoadingPreference = 'None'
if (Get-Command Import-PowerShellDataFile -ErrorAction SilentlyContinue) { throw 'Regression fixture must remove the function' }
& $Validator -Flavor $Flavor -ProjectDirectory $ProjectDirectory
exit $LASTEXITCODE
'@
    Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`npublic.title,KO,EN,JA,SC,TC,RU`n"
    Write-Fixture 'External/MainPayload/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`nmain.title,KO,,,SC,TC,RU`nmain.description,KO,EN,,SC,TC,RU`n"
    Write-Fixture 'Authoring/QuestStudio/QuestStudioNotes.ko.csv' "string_key,ko`nnotes,KO`n"
    Assert-Validation Demo $true
    Assert-Validation Full $false @('main.title', 'main.description', 'en', 'ja', 'QuestTextStrings.csv')
    Assert-Validation Full $false @('main.title', 'main.description') -WithoutDataFileImport
    Write-Fixture 'External/MainPayload/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`nmain.title,KO,EN,JA,SC,TC,RU`n"
    Assert-Validation Full $true
    Assert-Validation Full $true @('Quest translation validation passed') -WithoutDataFileImport
    Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`nquoted.title,`"KO, text`nsecond line`",EN,JA,SC,TC,RU`n"
    Assert-Validation Demo $true
    Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`npublic.title,KO,`"  `",JA,SC,TC,RU`n"
    Assert-Validation Demo $false @('public.title', 'en')
    Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en`npublic.title,KO,EN`n"
    Assert-Validation Demo $false @('QuestTextStrings.csv')
    Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`npublic.title,KO,,JA,SC,TC,RU`n"
    Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`nmissing.title,KO,EN,JA,,,`n"
    Assert-Validation Demo $false @('missing.title', 'zh-Hans', 'zh-Hant', 'ru')
    Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`npublic.title,KO,,JA,SC,TC,RU`n"
    Write-Fixture 'TunaSweeper.uproject' '{}'
    Write-Fixture 'FakeUE/Engine/Build/BatchFiles/RunUAT.bat' "@echo UAT_REACHED`n@exit /b 77`n"
    Write-Fixture 'BuildScripts/BuildFlavorData.ps1' "throw 'PREPARE_REACHED'"
    Copy-Item -LiteralPath $validator -Destination (Join-Path $fixture 'BuildScripts')
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'SteamPackage.ps1') -Destination (Join-Path $fixture 'BuildScripts')
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'QuestValidationStrings.psd1') -Destination (Join-Path $fixture 'BuildScripts')
    $oldEngine = $env:UE_5_8_ROOT
    try {
        $env:UE_5_8_ROOT = Join-Path $fixture 'FakeUE'
        foreach ($bat in Get-ChildItem (Join-Path $PSScriptRoot '../BatchScripts/Package*.bat')) {
            Write-Fixture ('BatchScripts/' + $bat.Name) (Get-Content -LiteralPath $bat.FullName -Raw)
            $output = & cmd.exe /d /c (Join-Path $fixture ('BatchScripts/' + $bat.Name)) 2>&1 | Out-String
            if ($LASTEXITCODE -eq 0 -or -not $output.Contains('public.title') -or $output.Contains('UAT_REACHED') -or $output.Contains('PREPARE_REACHED')) {
                throw "Packaging guard failed for $($bat.Name): $output"
            }
        }
        Write-Fixture 'Content/Data/QuestTextStrings.csv' "string_key,ko,en,ja,zh-Hans,zh-Hant,ru`npublic.title,KO,EN,JA,SC,TC,RU`n"
        Write-Fixture 'BuildScripts/BuildFlavorData.ps1' "Write-Output 'PREPARE_REACHED'"
        foreach ($bat in Get-ChildItem (Join-Path $fixture 'BatchScripts/Package*.bat')) {
            $output = & cmd.exe /d /c $bat.FullName 2>&1 | Out-String
            if ($LASTEXITCODE -ne 77 -or -not $output.Contains('UAT_REACHED') -or -not $output.Contains('PREPARE_REACHED')) {
                throw "Packaging pass-through failed for $($bat.Name): $output"
            }
        }
        Write-Fixture 'FakeUE/Engine/Binaries/Win64/UnrealPak.exe' ''
        Write-Fixture 'BuildScripts/ValidateSteamFullLootClasses.ps1' @'
param($PackageRoot, $UnrealPak)
if (-not (Test-Path -LiteralPath $UnrealPak -PathType Leaf)) { throw "Missing UnrealPak: $UnrealPak" }
Write-Output 'UNREALPAK_FOUND'
'@
        $steamFull = Join-Path $fixture 'BatchScripts/PackageTunaSweeperSteamFullWin64.bat'
        # Exercise the real BAT routing and ZIP writer without SteamCMD or a real depot.
        $local = Join-Path $fixture 'Builds/SteamDevelopment'
        $blocked = Join-Path $fixture 'Builds/SteamUploadBlocked'
        Write-Fixture 'Builds/Steam/Full/Windows/keep.txt' 'shipping'
        Write-Fixture 'Config/DefaultGame.ini' 'SteamFullGameAppId=1234567'
        Write-Fixture 'FakeUE/Engine/Build/BatchFiles/RunUAT.bat' @'
@echo off
echo %*
exit /b 0
'@
        Write-Fixture 'BuildScripts/ValidateMovementCheatPackage.ps1' @'
param($PackageRoot)
if ($env:TUNA_STEAM_BUILD_LOCK -eq 'Development') {
    $bin = Join-Path $PackageRoot 'TunaSweeper/Binaries/Win64'
    [void][IO.Directory]::CreateDirectory($bin)
    [IO.File]::WriteAllText((Join-Path $PackageRoot 'TunaSweeper.exe'), 'launcher')
    [IO.File]::WriteAllText((Join-Path $bin 'TunaSweeper.exe'), 'development')
}
'@
        $output = & cmd.exe /d /c $steamFull Development 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0 -or !$output.Contains('-clientconfig=Development') -or
            !$output.Contains('Builds\SteamDevelopment') -or !(Test-Path $blocked) -or
            !(Test-Path (Join-Path $fixture 'Builds/Steam/Full/Windows/keep.txt'))) {
            throw "Development isolation failed: $output"
        }
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $local 'TunaSweeper-Steam-Development-Win64.zip'))
        try {
            if (!$zip.GetEntry('TunaSweeper.exe') -or !$zip.GetEntry('LOCAL_DEVELOPMENT_ONLY.txt') -or
                !(($zip.Entries.FullName -replace '\\','/') -contains 'TunaSweeper/Binaries/Win64/steam_appid.txt')) {
                throw 'Expected a launchable local-only ZIP.'
            }
        } finally { $zip.Dispose() }
        $guard = Join-Path $fixture 'BuildScripts/SteamPackage.ps1'
        $message = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $guard -Action ValidateUpload 2>&1 | Out-String
        if ($LASTEXITCODE -eq 0 -or !$message.Contains('Upload blocked')) { throw 'Development upload was not blocked' }
        foreach ($root in @('FakeUE', 'FakeUE/Engine')) {
            $env:UE_5_8_ROOT = Join-Path $fixture $root
            $output = & cmd.exe /d /c $steamFull 2>&1 | Out-String
            if ($LASTEXITCODE -ne 0 -or -not $output.Contains('UNREALPAK_FOUND')) {
                throw "Steam Full UnrealPak lookup failed for ${root}: $output"
            }
            if ((Test-Path $local) -or (Test-Path $blocked)) { throw 'Shipping must clear local ZIP and reset the block' }
        }
    } finally { $env:UE_5_8_ROOT = $oldEngine }
    # ValidateUpload only inspects the fixture. Never call SteamCMD from tests.
    $scripts = 'store/steamworks/sdk/tools/ContentBuilder/scripts'
    $depot = Join-Path $fixture "$scripts/depot_5137901.vdf"
    $root = 'Game/Builds/Steam/Full/Windows'
    $shipping = Join-Path $fixture $root
    $check = Join-Path $fixture 'Game/BuildScripts/SteamPackage.ps1'
    Write-Fixture 'Game/BuildScripts/SteamPackage.ps1' ([IO.File]::ReadAllText($guard))
    Write-Fixture "$root/TunaSweeper.exe" 'launcher'
    Write-Fixture "$root/TunaSweeper/Binaries/Win64/TunaSweeper-Win64-Shipping.exe" 'shipping'
    Write-Fixture "$scripts/app_5137900.vdf" ('"5137901" "' + $depot + '"')
    function Assert-UploadGuard([bool]$Allowed) {
        $output = & pwsh.exe -NoProfile -File $check -Action ValidateUpload 2>&1 | Out-String
        if (($LASTEXITCODE -eq 0) -ne $Allowed) { throw "Unexpected upload check result: $output" }
    }
    Write-Fixture "$scripts/depot_5137901.vdf" ('"contentroot" "' + $local + '"')
    Assert-UploadGuard $false
    Write-Fixture "$scripts/depot_5137901.vdf" ('"contentroot" "' + $shipping + '"')
    Assert-UploadGuard $true
    Write-Fixture "$root/TunaSweeper/Binaries/Win64/TunaSweeper.exe" 'development'
    Assert-UploadGuard $false
    Remove-Item -LiteralPath (Join-Path $shipping 'TunaSweeper/Binaries/Win64/TunaSweeper.exe')
    Write-Fixture "$root/accidental.zip" 'development'
    Assert-UploadGuard $false
    Write-Output 'PASS: translation validation, BAT preflight, Steam Development ZIP, cleanup and upload isolation.'
} finally {
    $resolved = [IO.Path]::GetFullPath($fixture)
    $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    if (-not $resolved.StartsWith($tempRoot, [StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe test cleanup path' }
    if (Test-Path -LiteralPath $resolved) { Remove-Item -LiteralPath $resolved -Recurse -Force }
}
