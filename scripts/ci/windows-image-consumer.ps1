param([Parameter(Mandatory)][string]$Prefix, [switch]$PhaseG)

$ErrorActionPreference = "Stop"
$missing = @("cl.exe", "rc.exe", "mt.exe") | Where-Object { -not (Get-Command $_ -ErrorAction SilentlyContinue) }
if ($missing -or $env:VSCMD_ARG_TGT_ARCH -ne "x64" -or !$env:LIB -or !$env:INCLUDE) {
  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if (!$vs) { throw "MSVC x64 development shell required" }
  & (Join-Path $vs 'Common7\Tools\Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
}
$flags = @()
if ($PhaseG) { $flags += "--phase-g" }
& python -B (Join-Path $PSScriptRoot "sdk_image_consumer.py") $Prefix @flags
if ($LASTEXITCODE) { throw "Installed image consumer failed with code $LASTEXITCODE" }
