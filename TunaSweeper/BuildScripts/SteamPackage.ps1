param([Parameter(Mandatory)][ValidateSet('Development','Shipping','Upload','ValidateUpload')][string]$Action)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$builds = Join-Path $project 'Builds'
$local = Join-Path $builds 'SteamDevelopment'
$shipping = Join-Path $builds 'Steam\Full\Windows'
$blocked = Join-Path $builds 'SteamUploadBlocked'
$binary = 'TunaSweeper\Binaries\Win64'

# WARNING: never change the depot to the local output. Both build modes DELETE
# SteamDevelopment including the ZIP. Only successful Shipping unlocks uploads.
function Assert-NoLink([string]$Path) {
    if ((Get-Item -LiteralPath $Path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Refusing linked package path: $Path"
    }
}
function Assert-PackageTree([string]$Path) {
    Assert-NoLink $Path
    foreach ($entry in Get-ChildItem -LiteralPath $Path -Force) {
        if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Linked file: $entry" }
        if ($entry.PSIsContainer) { Assert-PackageTree $entry.FullName }
    }
}
function Assert-ShippingUpload {
    if ((Test-Path -LiteralPath $blocked) -or (Test-Path -LiteralPath $local)) {
        throw 'Upload blocked. Build Steam Shipping successfully first. This clears SteamDevelopment and its ZIP.'
    }
    $scripts = Join-Path (Split-Path -Parent $project) 'store\steamworks\sdk\tools\ContentBuilder\scripts'
    $depot = Join-Path $scripts 'depot_5137901.vdf'
    $appText = [IO.File]::ReadAllText((Join-Path $scripts 'app_5137900.vdf'))
    $depotText = [IO.File]::ReadAllText($depot)
    $roots = [regex]::Matches($depotText, '(?im)^\s*"contentroot"\s+"([^"]*)"')
    $depots = [regex]::Matches($appText, '(?im)^\s*"(\d+)"\s+"([^"]*)"')
    if ($depots.Count -ne 1 -or $depots[0].Groups[1].Value -ne '5137901' -or
        $depots[0].Groups[2].Value -ne $depot -or $roots.Count -ne 1 -or
        $roots[0].Groups[1].Value -ne $shipping -or $appText -match '(?i)"contentroot"\s+"[^"]+' -or
        $depotText -match '(?i)"localpath"\s+"(?!\*")') {
        throw 'Unexpected Steam app/depot mapping. Only Steam\Full\Windows is allowed.'
    }
    Assert-NoLink (Join-Path $builds 'Steam')
    Assert-NoLink (Join-Path $builds 'Steam\Full')
    Assert-PackageTree $shipping
    $game = Join-Path $shipping "$binary\TunaSweeper-Win64-Shipping.exe"
    if (!(Test-Path -LiteralPath $game -PathType Leaf) -or
        !(Test-Path -LiteralPath (Join-Path $shipping 'TunaSweeper.exe') -PathType Leaf)) {
        throw 'Missing Steam Shipping package.'
    }
    foreach ($file in Get-ChildItem -LiteralPath $shipping -Recurse -Force -File) {
        if ($file.Extension -eq '.zip' -or $file.Name -eq 'LOCAL_DEVELOPMENT_ONLY.txt' -or
            ($file.Name -like 'TunaSweeper*.exe' -and $file.FullName -ne $game -and
             $file.FullName -ne (Join-Path $shipping 'TunaSweeper.exe'))) {
            throw "Unexpected file in Shipping depot: $($file.FullName)"
        }
    }
}
function New-DevelopmentZip {
    $windows = Join-Path $local 'Windows'
    Assert-PackageTree $windows
    foreach ($name in @('TunaSweeper.exe', "$binary\TunaSweeper.exe")) {
        if (!(Test-Path -LiteralPath (Join-Path $windows $name) -PathType Leaf)) {
            throw "Missing Development executable: $name"
        }
    }
    # Keep a local launch from redirecting to the installed Steam depot.
    # The game still checks Steam ownership and the signed-in session.
    $appId = Select-String -LiteralPath (Join-Path $project 'Config\DefaultGame.ini') -Pattern '^SteamFullGameAppId=([1-9]\d*)\s*$'
    if (@($appId).Count -ne 1) { throw 'Missing or ambiguous SteamFullGameAppId.' }
    Set-Content -LiteralPath (Join-Path $windows "$binary\steam_appid.txt") -Encoding Ascii -Value $appId.Matches[0].Groups[1].Value
    Set-Content -LiteralPath (Join-Path $windows 'LOCAL_DEVELOPMENT_ONLY.txt') -Encoding Ascii -Value 'LOCAL DEVELOPMENT ONLY - DO NOT UPLOAD TO STEAM'
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = Join-Path $local 'TunaSweeper-Steam-Development-Win64.zip'
    Write-Host "Creating local-only ZIP: $zip"
    # ZipFile supports ZIP64 and includes hidden files. Publish only after close.
    [IO.Compression.ZipFile]::CreateFromDirectory($windows, "$zip.partial", [IO.Compression.CompressionLevel]::Fastest, $false)
    [IO.File]::Move("$zip.partial", $zip)
    Write-Host "ZIP ready: $zip"
}

[void][IO.Directory]::CreateDirectory($builds)
Assert-NoLink $builds
if ($Action -eq 'ValidateUpload') { Assert-ShippingUpload; return }
$lock = [IO.File]::Open((Join-Path $builds 'SteamPackage.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
$previousLock = $env:TUNA_STEAM_BUILD_LOCK
$startedUtc = [datetime]::UtcNow
function Update-QAPageStatus {
    try {
        & (Join-Path $PSScriptRoot 'UpdateQAStatus.ps1') -Action $Action -StartedUtc $startedUtc
    } catch {
        Write-Warning "Steam $Action succeeded but the QA status file was not updated: $_"
        return
    }
    try {
        & (Join-Path $PSScriptRoot 'PublishQAPages.ps1')
    } catch {
        Write-Warning "Steam $Action succeeded; QA Pages deployment failed: $_. Retry with BuildScripts\PublishQAPages.ps1"
    }
}
try {
    $env:TUNA_STEAM_BUILD_LOCK = $Action
    if ($Action -eq 'Upload') {
        Assert-ShippingUpload
        & (Join-Path $builds 'UploadSteamFull.bat')
        $uploadResult = $LASTEXITCODE
        if ($uploadResult -eq 0) { Update-QAPageStatus }
        exit $uploadResult
    }
    [void][IO.Directory]::CreateDirectory($blocked)
    if (Test-Path -LiteralPath $local) {
        Assert-PackageTree $local
        if ((Resolve-Path -LiteralPath $local).Path -ne (Join-Path $project 'Builds\SteamDevelopment')) {
            throw 'Unexpected local package directory.'
        }
        Remove-Item -LiteralPath $local -Recurse -Force
    }
    if ($Action -eq 'Shipping') {
        foreach ($dir in @('Steam','Steam\Full','Steam\Full\Windows')) {
            $path = Join-Path $builds $dir
            if (Test-Path -LiteralPath $path) { Assert-NoLink $path }
        }
    }
    & (Join-Path $project 'BatchScripts\PackageTunaSweeperSteamFullWin64.bat') $Action
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    if ($Action -eq 'Development') { New-DevelopmentZip }
    else {
        [IO.Directory]::Delete($blocked)
        Update-QAPageStatus
        exit 0
    }
} finally {
    $env:TUNA_STEAM_BUILD_LOCK = $previousLock
    $lock.Dispose()
}
