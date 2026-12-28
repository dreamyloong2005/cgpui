# Opt-in developer tool. Resolve only artifacts emitted by this build, not old binaries.
param(
  [string]$Source = 'examples/component_lab/effects/progress.slang',
  [string]$Live,
  [switch]$Probe,
  [switch]$Measure,
  [ValidateSet('dx12','vulkan')][string]$EffectTarget
)
$ErrorActionPreference = 'Stop'
if ($Measure -and !$Probe) { throw '-Measure requires -Probe' }
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if (!$Probe) {
  $sourcePath = (Resolve-Path -LiteralPath $Source).Path
  if ($Live) { $livePath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Live) }
}
Push-Location $root
try {
  $member = if ($Probe) { 'tests/devtools' } else { 'examples/inspector' }
  $target = if ($Probe) { 'lab_shader_probe' } else { 'lab_inspector' }
  $events = & ./scripts/dev/build.ps1 --release -p $member --message-format json
  if ($LASTEXITCODE) { throw "Failed to build $member" }
  # The build events can contain environment variables. Don't print or persist them.
  $build = @($events | Where-Object { $_.Trim() } | ForEach-Object { $_ | ConvertFrom-Json -AsHashtable } |
      Where-Object { $_.kind -eq 'mcpp.build' })
  if ($build.Count -ne 1 -or $build[0].data.status -ne 'ok') { throw 'Expected one successful build' }
  $bin = @($build[0].data.artifacts | Where-Object { $_.name -eq $target -and $_.kind -eq 'bin' })
  if ($bin.Count -ne 1) { throw "Expected one $target artifact" }
  $exe = (Resolve-Path -LiteralPath $bin[0].path).Path
  $backends = 'dx12','vulkan'
  $options = @()
  if ($EffectTarget) {
    $backends = @($EffectTarget.ToLowerInvariant())
    $options = @('--target', $backends[0])
  }
  if ($Probe) {
    if ($Measure) { $options += '--measure' }
    foreach ($backend in $backends) {
      & python tests/ci/live_effect_probe.py $exe $backend @options
      if ($LASTEXITCODE) { throw "Shader probe failed: $backend" }
    }
  } else {
    if ($Live) { $options += @('--live', $livePath) }
    & python scripts/dev/watch_effect.py $sourcePath --inspector $exe @options
    if ($LASTEXITCODE) { throw 'Shader preview failed' }
  }
} finally {
  Pop-Location
}
