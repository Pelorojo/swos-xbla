<#
.SYNOPSIS
  Configure and build the SWOS XBLA recompilation on Windows.
.EXAMPLE
  .\scripts\build.ps1 -SdkDir C:\dev\rexglue-sdk\out\install\win-amd64
  .\scripts\build.ps1 -SdkDir ... -Config debug -Jobs 3 -Reconfigure
#>
param(
  [Parameter(Mandatory = $true)][string]$SdkDir,          # installed ReXGlue SDK (contains bin\rexglue.exe)
  [ValidateSet("debug", "release", "relwithdebinfo")][string]$Config = "relwithdebinfo",
  [int]$Jobs = 4,                                           # keep low: generated sources need ~2 GB RAM each
  [switch]$Reconfigure
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

if (!(Test-Path "$root\assets\default.xex")) {
  throw "assets\default.xex not found. Copy (or junction) your SWOS XBLA game folder to $root\assets, see README."
}

# Visual Studio developer shell (needs the 'C++ Clang Compiler for Windows' component).
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath
if (!$vs) { throw "No Visual Studio with the Clang component found." }
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null

if (!$env:VULKAN_SDK) { $env:VULKAN_SDK = [Environment]::GetEnvironmentVariable("VULKAN_SDK", "Machine") }
$env:CMAKE_PREFIX_PATH = $SdkDir
$env:PATH = "$SdkDir\bin;$env:PATH"

Set-Location $root
if ($Reconfigure -or !(Test-Path "out\build\win-amd64\build.ninja")) {
  cmake --preset win-amd64
  if ($LASTEXITCODE) { exit $LASTEXITCODE }
}
cmake --build --preset "win-amd64-$Config" -j $Jobs
exit $LASTEXITCODE
