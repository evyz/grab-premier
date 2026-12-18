# Prepares dist for a GitHub release from the package in the release folder.
# Stops when the tag, the manifest or the panel differ from what the package contains.
param([Parameter(Mandatory)][string]$Tag)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
Add-Type -AssemblyName System.IO.Compression.FileSystem
$package = Join-Path $PWD 'build\package'
if (Test-Path $package) { Remove-Item $package -Recurse -Force }
[IO.Compression.ZipFile]::ExtractToDirectory((Join-Path $PWD 'release\Grab-Premiere.ccx'), $package)

$version = (Get-Content "$package\manifest.json" -Raw -Encoding UTF8 | ConvertFrom-Json).version
if ($Tag -cne "v$version") { throw "Tag $Tag does not match version $version of the package" }
if (!(Test-Path "$package\win\x64\grab.uxpaddon")) { throw 'The package has no addon' }
foreach ($file in Get-ChildItem plugin -File) {
    if ((Get-FileHash $file.FullName).Hash -ne (Get-FileHash "$package\$($file.Name)").Hash) {
        throw "$($file.Name) differs from the package. Build it again and copy dist\Grab-Premiere.ccx to release"
    }
}

$null = New-Item -ItemType Directory -Force dist
$files = 'release\Grab-Premiere.ccx', 'scripts\install-tools.ps1'
Copy-Item $files dist -Force
Get-FileHash $files -Algorithm SHA256 |
    ForEach-Object { "$($_.Hash.ToLower())  $(Split-Path $_.Path -Leaf)" } |
    Set-Content dist\SHA256SUMS.txt -Encoding ascii
"Release $Tag is ready in dist"
