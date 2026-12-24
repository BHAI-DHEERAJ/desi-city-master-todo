# Download the selected CC0 models from their public Mint pages.
# Run manually to refresh sources. Normal builds use the checked-in files.
$ErrorActionPreference = 'Stop'
$root = Join-Path $PSScriptRoot '../models/crowd'
$slugs = @(
    'realistic-male-character', 'realistic-female-character', 'realistic-human',
    'realistic-woman', 'realistic-man', 'man-in-business-suit',
    'realistic-old-man', 'realistic-guy',
    'realistic-young-man', 'man-in-casual-clothes', 'chinese-woman-in-casual-clothes',
    'chinese-man-in-casual-clothes', 'realistic-person', 'construction-worker-character',
    'businesswoman-character', 'office-worker-character', 'woman-in-casual-clothes',
    'walking-pedestrian-man', 'man-in-black-suit', 'man-in-winter-coat',
    'arab-man-in-thobe', 'arab-woman-in-abaya', 'afghan-man-in-perahan-tunban',
    'police-officer-character'
)
foreach ($slug in $slugs) {
    $page = "https://mint.gg/free-3d-models/$slug"
    try {
        $html = (Invoke-WebRequest -Uri $page -UseBasicParsing -TimeoutSec 40).Content
        if ($html -notmatch 'CC0 1.0 Universal') { throw 'CC0 license not found on model page' }
        $match = [regex]::Match($html, 'https://cdn\.mint\.gg/owned-artifacts/[a-f0-9]+')
        if (!$match.Success) { throw 'GLB download link missing' }
        $dir = Join-Path $root $slug
        New-Item -ItemType Directory -Force $dir | Out-Null
        $file = Join-Path $dir 'source.glb'
        if (!(Test-Path $file)) { Invoke-WebRequest -Uri $match.Value -OutFile $file -UseBasicParsing -TimeoutSec 90 }
        $meta = @{ title = ($slug -replace '-', ' '); creator = 'Mint'; page = $page
                   source = $match.Value; license = 'CC0 1.0'; sha256 = (Get-FileHash $file -Algorithm SHA256).Hash.ToLower() }
        [System.IO.File]::WriteAllText((Join-Path $dir 'source.json'), ($meta | ConvertTo-Json), (New-Object System.Text.UTF8Encoding($false)))
        Write-Output "Downloaded $slug"
    } catch { Write-Output "Skipped $slug - $($_.Exception.Message)" }
}
