# Puts grab-engine, yt-dlp, FFmpeg, FFprobe and Deno into %LOCALAPPDATA%\MediaTools.
# Every download is checked against its SHA-256. Programs that are already there stay as they are.
# -Update replaces yt-dlp, FFmpeg and Deno with the latest versions. No administrator rights needed.
param([switch]$Update, [string]$Folder = (Join-Path $env:LOCALAPPDATA 'MediaTools'))
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$engineUrl = 'https://github.com/evyz/grab-engine/releases/download/v0.1.0/grab-engine.exe'
$engineHash = '9b282987b46707dd4b9dfefc26802bf968273c25754011f56e5eabb6e9132969'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$null = New-Item -ItemType Directory -Force $Folder
$temp = (New-Item -ItemType Directory (Join-Path ([IO.Path]::GetTempPath()) "grab-$([guid]::NewGuid())")).FullName

function Save-File($url, $hash, $name) {
    $file = Join-Path $temp $name
    Write-Host "Downloading $name"
    curl.exe -fL --retry 3 --progress-bar -o $file $url
    if ($LASTEXITCODE) { throw "Download failed: $url" }
    if ((Get-FileHash $file -Algorithm SHA256).Hash -ne $hash) { throw "Wrong SHA-256: $name" }
    return $file
}
function Save-Latest($repo, $name) {
    $release = Invoke-RestMethod "https://api.github.com/repos/$repo/releases/latest" -UseBasicParsing
    $asset = $release.assets | Where-Object { $_.name -eq $name }
    if ($asset.digest -notmatch '^sha256:([a-f0-9]{64})$') { throw "No SHA-256 for $name" }
    return Save-File $asset.browser_download_url $Matches[1] $name
}
function Test-Needed([string[]]$names) {
    return $Update -or @($names | Where-Object { !(Test-Path (Join-Path $Folder $_)) }).Count -gt 0
}

try {
    $engine = Join-Path $Folder 'grab-engine.exe'
    if (!(Test-Path $engine) -or (Get-FileHash $engine -Algorithm SHA256).Hash -ne $engineHash) {
        Copy-Item (Save-File $engineUrl $engineHash 'grab-engine.exe') $engine -Force
    }
    if (Test-Needed 'yt-dlp.exe') { Copy-Item (Save-Latest 'yt-dlp/yt-dlp' 'yt-dlp.exe') $Folder -Force }
    if (Test-Needed 'deno.exe') {
        Expand-Archive (Save-Latest 'denoland/deno' 'deno-x86_64-pc-windows-msvc.zip') "$temp\deno"
        Copy-Item "$temp\deno\deno.exe" $Folder -Force
    }
    if (Test-Needed 'ffmpeg.exe', 'ffprobe.exe') {
        Expand-Archive (Save-Latest 'BtbN/FFmpeg-Builds' 'ffmpeg-master-latest-win64-gpl.zip') "$temp\ff"
        foreach ($name in 'ffmpeg.exe', 'ffprobe.exe') { Copy-Item "$temp\ff\*\bin\$name" $Folder -Force }
    }
    & $engine tools
    if ($LASTEXITCODE) { throw 'The engine did not find its programs' }
    Write-Host "Done. Installed in $Folder" -ForegroundColor Green
} finally {
    Remove-Item $temp -Recurse -Force -ErrorAction SilentlyContinue
}
