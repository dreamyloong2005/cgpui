[CmdletBinding()]
param(
  [Parameter(Mandatory = $true)]
  [ValidateSet("Debug", "Release")]
  [string]$Mode,
  [string]$OutputRoot = "build/release/ide-workbench",
  [switch]$KeepWorktree,
  [switch]$WithTools,
  [switch]$WithWidgets,
  [switch]$WithContent,
  [switch]$WithOffscreen,
  [ValidateSet("stored", "deflate-9")][string]$ZipMethod = "stored"
)

# Build the /MD SDK from committed sources in a temporary HEAD worktree.
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

if ($env:OS -ne "Windows_NT") {
  throw "windows-sdk-package.ps1 requires Windows"
}

function Invoke-Checked {
  param([string]$What, [scriptblock]$Command)
  & $Command
  if ($LASTEXITCODE -ne 0) {
    throw "$What failed with exit code $LASTEXITCODE"
  }
}

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\.."))
$modeName = $Mode.ToLowerInvariant()
# mcpp has no debug CRT: both packages use the release DLL CRT.
$runtime = "MD"
if (-not [System.IO.Path]::IsPathRooted($OutputRoot)) {
  $OutputRoot = Join-Path $repoRoot $OutputRoot
}
$outputRoot = [System.IO.Path]::GetFullPath($OutputRoot)
$ZipMethod = $ZipMethod.ToLowerInvariant()
if ($ZipMethod -eq "deflate-9") { $outputRoot = Join-Path $outputRoot "deflate-9" }
$buildPrefix = (Join-Path $repoRoot "build").TrimEnd('\') + '\'
if (-not $outputRoot.StartsWith(
      $buildPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
  throw "output root must stay inside the ignored build directory: $outputRoot"
}
$packer = Join-Path $PSScriptRoot "sdk-package.py"
$archiver = Join-Path $PSScriptRoot "create-release-artifact.py"
$variant = $modeName
$componentArgs = @()
if ($WithTools)   { $variant += "-tools";   $componentArgs += "--with-tools" }
if ($WithWidgets) { $variant += "-widgets"; $componentArgs += "--with-widgets" }
if ($WithContent) { $variant += "-content"; $componentArgs += "--with-content" }
if ($WithOffscreen) { $variant += "-offscreen"; $componentArgs += "--with-offscreen" }
$packageName = "cgpui-sdk-windows-x64-$variant"
$worktree = Join-Path $outputRoot "worktree-$variant"
$finalPackage = Join-Path $outputRoot "windows-$variant"
$archive = Join-Path $outputRoot "$packageName.zip"
# Do not let an existing junction redirect a variant's cleanup or archive writes.
foreach ($target in @($worktree, $finalPackage, $archive, "$archive.sha256")) {
  for ($path = $target; $path -and $path -ne $repoRoot; $path = [IO.Path]::GetDirectoryName($path)) {
    $item = Get-Item -LiteralPath $path -Force -ErrorAction SilentlyContinue
    if ($item -and ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
      throw "SDK output cannot traverse a reparse point: $path"
    }
  }
}

# Tracked changes would not reach the worktree: refuse them. Untracked
# files stay in this checkout and are not packaged.
Invoke-Checked "clean-tree check" {
  & python $packer check-clean --repo-root $repoRoot --allow-untracked
}
$commit = (& git -C $repoRoot rev-parse HEAD).Trim()
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
if (Test-Path -LiteralPath $worktree) {
  Invoke-Checked "git worktree remove" {
    & git -C $repoRoot worktree remove --force $worktree
  }
}
Invoke-Checked "git worktree add" {
  & git -C $repoRoot worktree add --detach $worktree $commit
}
try {
  Invoke-Checked "worktree clean-tree check" {
    & python $packer check-clean --repo-root $worktree
  }
  $packageScript = Join-Path $worktree "scripts\ci\windows-package.ps1"
  & $packageScript -Mode $Mode -OutputRoot "build\sdk-package" `
    -Runtimes $runtime | Out-Host
  if ($LASTEXITCODE -ne 0) {
    throw "windows-package.ps1 failed with exit code $LASTEXITCODE"
  }
  $buildOutput = Join-Path $worktree "build\sdk-package"
  $buildDir = (Get-Content -LiteralPath (Join-Path $buildOutput "build-dir.txt")).Trim()
  $profileName = if ($modeName -eq "debug") { "dev" } else { "release" }
  . (Join-Path $PSScriptRoot "windows-dependencies.ps1")
  $mcpp = Set-CgpuiWindowsDependencyEnvironment
  $workPackage = Join-Path $buildOutput "package"
  Invoke-Checked "sdk-package.py finalize" {
    & python $packer finalize --platform windows --mode $modeName `
      --profile $profileName --runtime $runtime --repo-root $worktree `
      --workspace (Join-Path $buildOutput "workspace") --build-dir $buildDir `
      --mcpp $mcpp --package-root $workPackage `
      --executable hello-window/hello_window `
      --executable example-workbench/example_workbench @componentArgs
  }
  if ($modeName -eq "release") {
    & (Join-Path $worktree "scripts/ci/windows-image-consumer.ps1") -Prefix $workPackage | Out-Host
  }
  if (Test-Path -LiteralPath $finalPackage) {
    Remove-Item -LiteralPath $finalPackage -Recurse -Force
  }
  Copy-Item -LiteralPath $workPackage -Destination $finalPackage -Recurse
} finally {
  if (-not $KeepWorktree) {
    & git -C $repoRoot worktree remove --force $worktree
    & git -C $repoRoot worktree prune
  }
}

$env:SOURCE_DATE_EPOCH = "1704067200"
Invoke-Checked "create-release-artifact.py" {
  & python $archiver --platform windows --mode $modeName `
    --package-root $finalPackage --package-name $packageName `
    --archive-name "$packageName.zip" --output $archive --zip-method $ZipMethod
}
# .NET directly: Get-FileHash is missing when PSModulePath points at
# another PowerShell edition.
$stream = [System.IO.File]::OpenRead($archive)
try {
  $digest = [System.Security.Cryptography.SHA256]::Create().ComputeHash($stream)
} finally {
  $stream.Dispose()
}
$hash = -join ($digest | ForEach-Object { $_.ToString("x2") })
# LF line ending, so `sha256sum -c` reads it as written.
[System.IO.File]::WriteAllText("$archive.sha256", "$hash  $packageName.zip`n",
  [System.Text.UTF8Encoding]::new($false))
Write-Output "$archive $hash"
