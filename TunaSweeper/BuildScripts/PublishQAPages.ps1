$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$source = Join-Path $repo 'Tools\QAPages'
$npx = (Get-Command npx.cmd -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
# Only the three public assets belong in the upload, even if local files are present.
$stage = Join-Path ([IO.Path]::GetTempPath()) ("TunaQA-" + [guid]::NewGuid().ToString('N'))
$previousCI = $env:CI
$previousMetrics = $env:WRANGLER_SEND_METRICS
Push-Location -LiteralPath $repo
try {
    [void][IO.Directory]::CreateDirectory($stage)
    foreach ($name in 'index.html','notice.json','status.json') {
        $file = Get-Item -LiteralPath (Join-Path $source $name)
        if ($file.PSIsContainer -or !$file.Length -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Invalid QA asset: $name"
        }
        $copy = Join-Path $stage $name
        [IO.File]::Copy($file.FullName, $copy)
        if ($name.EndsWith('.json')) {
            if (!([IO.File]::ReadAllText($copy) | ConvertFrom-Json)) { throw "Invalid JSON: $name" }
        }
    }
    # Never prompt for login or download a new CLI during a Steam build.
    $env:CI = 'true'
    $env:WRANGLER_SEND_METRICS = 'false'
    Write-Host '[QA] Publishing tuna-sweeper-qa...'
    & $npx --offline --yes wrangler@4.172.1 pages deploy $stage --project-name=tuna-sweeper-qa --branch=main --commit-dirty=true
    if ($LASTEXITCODE -ne 0) { throw "Wrangler exited with code $LASTEXITCODE" }
    Write-Host '[QA] Published https://tuna-sweeper-qa.pages.dev/'
} finally {
    $env:CI = $previousCI
    $env:WRANGLER_SEND_METRICS = $previousMetrics
    Pop-Location
    foreach ($name in 'index.html','notice.json','status.json') {
        [IO.File]::Delete((Join-Path $stage $name))
    }
    if ([IO.Directory]::Exists($stage)) { [IO.Directory]::Delete($stage) }
}
