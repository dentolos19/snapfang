# Packages the built `snapfang.exe` as an installer and as an archive that runs without one.
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true
Set-Location (Split-Path $PSScriptRoot)

$version = [regex]::Match((Get-Content -Raw package.blood), '(?m)^\s*version: "(.+)"').Groups[1].Value

# Not every computer has this file, and the app does not start without it.
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$runtime = & $vswhere -latest -products * -find "VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT\vcruntime140.dll" | Select-Object -Last 1
Copy-Item $runtime .

New-Item -ItemType Directory -Force dist | Out-Null
Compress-Archive -Force -Path snapfang.exe, vcruntime140.dll -DestinationPath dist\snapfang-windows-x64.zip

$compiler = (Get-Command iscc -ErrorAction SilentlyContinue)?.Source ?? "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $compiler)) { throw "Install Inno Setup 6 first, such as with ``choco install innosetup``." }
& $compiler "/DVersion=$version" packaging\windows\snapfang.iss
