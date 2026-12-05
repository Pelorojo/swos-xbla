<#
.SYNOPSIS
  Clone (if needed), patch, build and install the ReXGlue SDK this project was made with.
  The patches in patches\rexglue are applied once each (one already in is skipped):
    0001  message boxes wrap their text at a set width (ImGui wrapped it at a few letters a line)
    0002  REX_EXTRA_LOCAL_USERS=n signs in local users 1..n too (two-pad play, off without it)
.EXAMPLE
  .\scripts\build_sdk.ps1 -Dir C:\dev\rexglue-sdk
#>
param(
  [Parameter(Mandatory = $true)][string]$Dir,
  [string]$Commit = "ebac1cf0d04bab0042a5dd6148b34ab3953e9c0d",   # v0.11.0.671-dev, tested
  [int]$Jobs = 4                                                  # 8+ ran out of memory on 16 GB
)
$ErrorActionPreference = "Stop"
if (!(Test-Path $Dir)) {
  git clone https://github.com/rexglue/rexglue-sdk.git $Dir
  git -C $Dir checkout $Commit
  git -C $Dir submodule update --init --recursive
}
foreach ($patch in Get-ChildItem "$PSScriptRoot\..\patches\rexglue\*.patch" | Sort-Object Name) {
  git -C $Dir apply --reverse --check $patch.FullName 2>$null
  if ($LASTEXITCODE -eq 0) { Write-Host "$($patch.Name): already applied"; continue }
  git -C $Dir apply $patch.FullName
  if ($LASTEXITCODE) { throw "$($patch.Name) does not apply to $Dir" }
  Write-Host "$($patch.Name): applied"
}
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath
if (!$vs) { throw "No Visual Studio with the Clang component found." }
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
if (!$env:VULKAN_SDK) { $env:VULKAN_SDK = [Environment]::GetEnvironmentVariable("VULKAN_SDK", "Machine") }
Set-Location $Dir
cmake --preset win-amd64
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build out/build/win-amd64 --target install -j $Jobs
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Write-Host "SDK installed to $Dir\out\install\win-amd64"
