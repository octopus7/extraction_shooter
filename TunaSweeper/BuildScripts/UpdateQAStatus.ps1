param(
    [Parameter(Mandatory)][ValidateSet('Shipping','Upload')][string]$Action,
    [Parameter(Mandatory)][datetime]$StartedUtc
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $project
$path = Join-Path $repo 'Tools\QAPages\status.json'
$state = if (Test-Path -LiteralPath $path) {
    [IO.File]::ReadAllText($path) | ConvertFrom-Json
} else {
    [pscustomobject]@{ build = $null; upload = $null }
}
if ($Action -eq 'Shipping') {
    $config = [IO.File]::ReadAllText((Join-Path $project 'Config\DefaultGame.ini'))
    $version = [regex]::Match($config, '(?m)^ProjectVersion=([0-9]+(?:\.[0-9]+)+)\s*$').Groups[1].Value
    if (!$version) { throw 'Missing project version' }
    $state.build = [ordered]@{ version = $version; completedAt = [datetime]::UtcNow.ToString('o') }
} else {
    $log = Get-Item -LiteralPath (Join-Path $repo 'store\steamworks\sdk\tools\ContentBuilder\output\app_build_5137900.log')
    if (!$state.build.version -or $log.LastWriteTimeUtc -lt $StartedUtc) { throw 'Missing build status or stale Steam log' }
    $last = Get-Content -LiteralPath $log.FullName -Tail 20 | Where-Object { $_ -match '\S' } | Select-Object -Last 1
    if ($last -notmatch 'Successfully finished AppID 5137900 build \(BuildID (\d+)\)\.') { throw 'No Steam upload success record' }
    $state.upload = [ordered]@{
        version = $state.build.version
        buildId = $Matches[1]
        completedAt = $log.LastWriteTimeUtc.ToString('o')
    }
}
$temp = "$path.$([guid]::NewGuid().ToString('N')).tmp"
try {
    [IO.File]::WriteAllText($temp, (($state | ConvertTo-Json -Depth 4) + [Environment]::NewLine), [Text.UTF8Encoding]::new($false))
    if ([IO.File]::Exists($path)) { [IO.File]::Replace($temp, $path, [System.Management.Automation.Language.NullString]::Value) }
    else { [IO.File]::Move($temp, $path) }
    Write-Host "[QA] Updated Tools/QAPages/status.json ($Action)."
} finally {
    if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) }
}
