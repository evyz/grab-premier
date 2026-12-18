# Tests the plugin. With -Sdk <folder> also builds the addon and dist\Grab-Premiere.ccx.
# The SDK is the unpacked UXP Hybrid Plugin SDK from https://developer.adobe.com/console
param([Parameter(Mandatory)][string]$Engine, [string]$Sdk)
$ErrorActionPreference = 'Stop'
$Engine = (Resolve-Path $Engine).Path
if ($Sdk) { $Sdk = (Resolve-Path $Sdk).Path }
Set-Location (Split-Path $PSScriptRoot)
$null = New-Item -ItemType Directory -Force build, dist

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vcvars = & $vswhere -all -latest -products * -find 'VC\Auxiliary\Build\vcvars64.bat' | Select-Object -First 1
if (!$vcvars) { throw 'Install Visual Studio with "Desktop development with C++"' }
# /MT: the addon must not need the Visual C++ runtime on the user's computer.
$flags = '/nologo /std:c++17 /utf-8 /EHsc /O2 /MT /W4 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /Fobuild\'
function Invoke-Compiler($arguments) {
    # A file avoids quoting problems between PowerShell and cmd.
    "@call `"$vcvars`" >nul`r`n@cl $flags $arguments" | Set-Content build\compile.cmd -Encoding ascii
    cmd /c build\compile.cmd
    if ($LASTEXITCODE) { throw 'Compilation failed' }
}

node --test test/core.test.js
if ($LASTEXITCODE) { throw 'Panel tests failed' }
Invoke-Compiler '/WX native\job.cpp native\job_test.cpp /Fe:build\job_test.exe /link shell32.lib ole32.lib'
& .\build\job_test.exe $Engine
if ($LASTEXITCODE) { throw 'Native tests failed' }
if (!$Sdk) { 'Tests passed. Pass -Sdk to build the plugin.'; return }

$header = Get-ChildItem $Sdk -Recurse -Filter UxpAddon.h | Select-Object -First 1
$shared = Get-ChildItem $Sdk -Recurse -Filter UxpAddonShared.h | Select-Object -First 1
if (!$header -or !$shared) { throw "UxpAddon.h was not found in $Sdk" }
$sources = (Get-ChildItem $header.DirectoryName -Filter *.cpp | ForEach-Object { "`"$($_.FullName)`"" }) -join ' '
$include = "/I`"$($header.DirectoryName)`" /I`"$($shared.DirectoryName)`""
Invoke-Compiler "/LD $include native\addon.cpp native\job.cpp $sources /Fe:build\grab.dll /link shell32.lib ole32.lib"

$stage = 'build\plugin'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
Copy-Item plugin $stage -Recurse
$null = New-Item -ItemType Directory -Force "$stage\win\x64"
Copy-Item build\grab.dll "$stage\win\x64\grab.uxpaddon"

# A .ccx file is a ZIP with manifest.json at the root and forward slashes in names.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$ccx = Join-Path $PWD 'dist\Grab-Premiere.ccx'
if (Test-Path $ccx) { Remove-Item $ccx }
$root = (Resolve-Path $stage).Path
$zip = [IO.Compression.ZipFile]::Open($ccx, 'Create')
try {
    foreach ($file in Get-ChildItem $root -Recurse -File) {
        $name = $file.FullName.Substring($root.Length + 1).Replace('\', '/')
        $null = [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $file.FullName, $name)
    }
} finally { $zip.Dispose() }
Copy-Item scripts\install-tools.ps1 dist -Force
Get-FileHash dist\Grab-Premiere.ccx, dist\install-tools.ps1 |
    ForEach-Object { "$($_.Hash.ToLower())  $(Split-Path $_.Path -Leaf)" } |
    Set-Content dist\SHA256SUMS.txt -Encoding ascii
"Built $ccx"
