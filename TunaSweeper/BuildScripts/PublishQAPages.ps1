param([switch]$ValidateOnly)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$source = Join-Path $repo 'Tools\QAPages'
$npx = (Get-Command npx.cmd -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$images = Join-Path (Split-Path -Parent $repo) 'tuna-artifact\qa-updates'
# Stage only public files and images explicitly referenced by the release data.
$stage = Join-Path ([IO.Path]::GetTempPath()) ("TunaQA-" + [guid]::NewGuid().ToString('N'))
$previousCI = $env:CI
$previousMetrics = $env:WRANGLER_SEND_METRICS
$files = [Collections.Generic.List[string]]::new()
$dirs = [Collections.Generic.Stack[string]]::new()
function New-StageDirectory([string]$Directory) {
    if ([IO.Directory]::Exists($Directory)) { return }
    if ($Directory -ne $stage) { New-StageDirectory (Split-Path -Parent $Directory) }
    [void][IO.Directory]::CreateDirectory($Directory)
    $dirs.Push($Directory)
}
function Copy-PublicAsset([string]$Name, [string]$Path) {
    $file = Get-Item -LiteralPath $Path
    if ($file.PSIsContainer -or !$file.Length -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Invalid QA asset: $Name"
    }
    $copy = Join-Path $stage $Name
    New-StageDirectory (Split-Path -Parent $copy)
    if ($files.Contains($copy)) { return }
    $files.Add($copy)
    [IO.File]::Copy($file.FullName, $copy)
    if ($Name.EndsWith('.json')) {
        $raw = [IO.File]::ReadAllText($copy)
        if ($Name.StartsWith('updates/') -and !$raw.TrimStart().StartsWith('[')) { throw "Expected array: $Name" }
        $data = $raw | ConvertFrom-Json
        if (!$data) { throw "Invalid QA data: $Name" }
        return $data
    }
}
Push-Location -LiteralPath $repo
try {
    foreach ($name in 'index.html','notice.json','status.json','updates/index.html','updates/feed.js') {
        $null = Copy-PublicAsset $name (Join-Path $source $name)
    }
    $guideImages = Join-Path (Split-Path -Parent $repo) 'tuna-artifact\qa-guides'
    foreach ($imageName in 'steam-manage.png','steam-properties.png','steam-beta.png','steam-beta-active.png') {
        Copy-PublicAsset "guides/$imageName" (Join-Path $guideImages $imageName)
    }
    Copy-PublicAsset 'performance/index.html' (Join-Path $source 'performance/index.html')
    $performanceImages = Join-Path (Split-Path -Parent $repo) 'tuna-artifact\qa-performance\2026-12-24'
    foreach ($imageName in 'tsr.png','taa.png','tsr-repeat.png','shadow-before.png','shadow-after.png','vram-before.png','vram-after.png') {
        Copy-PublicAsset "performance/images/2026-12-24/$imageName" (Join-Path $performanceImages $imageName)
    }
    $releases = Copy-PublicAsset 'updates/versions.json' (Join-Path $source 'updates/versions.json')
    $seen = @{}
    foreach ($release in $releases) {
        $version = $release.version
        if ($version -notmatch '^\d+\.\d+\.\d+$' -or $seen[$version] -or !$release.at) {
            throw "Invalid or duplicate release: $version"
        }
        [void][DateTimeOffset]::Parse($release.at)
        $seen[$version] = $true
        $name = "updates/$version.json"
        $posts = Copy-PublicAsset $name (Join-Path $source $name)
        $ids = @{}
        foreach ($post in $posts) {
            if (!$post.id -or $post.id -cnotmatch '^[a-z0-9-]+$' -or $ids[$post.id] -or
                !$post.title -or !$post.summary -or !$post.category -or !$post.change -or !$post.check) {
                throw "Invalid or duplicate post in $name"
            }
            $ids[$post.id] = $true
            foreach ($image in $post.images) {
                if (!$image.alt -or $image.file -cnotmatch '^[a-z0-9_-]+\.(png|jpe?g|webp)$') {
                    throw "Invalid screenshot in $name"
                }
                $asset = "$version/$($image.file)"
                Copy-PublicAsset "updates/images/$asset" (Join-Path $images $asset)
            }
        }
    }
    Write-Host "[QA] Checked $($files.Count) files for $($seen.Count) versions."
    if ($ValidateOnly) { return }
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
    foreach ($file in $files) { [IO.File]::Delete($file) }
    while ($dirs.Count) { [IO.Directory]::Delete($dirs.Pop()) }
}
