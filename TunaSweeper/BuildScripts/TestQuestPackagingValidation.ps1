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
        Write-Fixture 'FakeUE/Engine/Build/BatchFiles/RunUAT.bat' "@exit /b 0`n"
        Write-Fixture 'FakeUE/Engine/Binaries/Win64/UnrealPak.exe' ''
        Write-Fixture 'BuildScripts/ValidateSteamFullLootClasses.ps1' @'
param($PackageRoot, $UnrealPak)
if (-not (Test-Path -LiteralPath $UnrealPak -PathType Leaf)) { throw "Missing UnrealPak: $UnrealPak" }
Write-Output 'UNREALPAK_FOUND'
'@
        Write-Fixture 'BuildScripts/ValidateMovementCheatPackage.ps1' 'param($PackageRoot)'
        $steamFull = Join-Path $fixture 'BatchScripts/PackageTunaSweeperSteamFullWin64.bat'
        foreach ($root in @('FakeUE', 'FakeUE/Engine')) {
            $env:UE_5_8_ROOT = Join-Path $fixture $root
            $output = & cmd.exe /d /c $steamFull 2>&1 | Out-String
            if ($LASTEXITCODE -ne 0 -or -not $output.Contains('UNREALPAK_FOUND')) {
                throw "Steam Full UnrealPak lookup failed for ${root}: $output"
            }
        }
    } finally { $env:UE_5_8_ROOT = $oldEngine }
    Write-Output 'PASS: translation validation, missing Import-PowerShellDataFile compatibility, and all four BAT preflight guards.'
} finally {
    $resolved = [IO.Path]::GetFullPath($fixture)
    $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
    if (-not $resolved.StartsWith($tempRoot, [StringComparison]::OrdinalIgnoreCase)) { throw 'Unsafe test cleanup path' }
    if (Test-Path -LiteralPath $resolved) { Remove-Item -LiteralPath $resolved -Recurse -Force }
}
