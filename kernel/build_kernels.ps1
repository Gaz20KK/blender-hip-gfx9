param(
  [string[]]$Targets = @("gfx900", "gfx902", "gfx904", "gfx906", "gfx908", "gfx909", "gfx90a", "gfx90c"),
  [string]$RocmPath = "C:\Program Files\AMD\ROCm\5.7",
  [string]$BlenderDir = "C:\Program Files\Blender Foundation\Blender 5.1",
  [int]$MaxParallel = 4
)

$ErrorActionPreference = "Stop"
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$stubs = Join-Path $dir "hip_stubs"
$outDir = Join-Path $dir "out"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

$clangpp = Join-Path $RocmPath "bin\clang++.exe"
if (!(Test-Path $clangpp)) { throw "ROCm clang++ not found at $clangpp" }

$clangExe = (Get-Command clang -ErrorAction SilentlyContinue).Source
if (!$clangExe) {
  $env:PATH = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")
  $clangExe = (Get-Command clang -ErrorAction Stop).Source
}
$mingwRoot = Split-Path -Parent (Split-Path -Parent $clangExe)
$mingwInc = Join-Path $mingwRoot "include"

$src = Join-Path $BlenderDir "5.1\scripts\addons_core\cycles\source"
if (!(Test-Path "$src\kernel\device\hip\kernel.cpp")) { throw "Cycles HIP source not found under $src" }

Write-Output "Compiling $($Targets.Count) GFX9 kernels (max parallel: $MaxParallel)..."
$jobs = @()
foreach ($arch in $Targets) {
  while (($jobs | Where-Object { $_.State -eq 'Running' }).Count -ge $MaxParallel) {
    Start-Sleep -Seconds 2
  }
  $outFile = Join-Path $outDir "kernel_$arch.fatbin"
  Write-Output "Starting $arch -> $outFile"
  $jobs += Start-Job -Name $arch -ScriptBlock {
    param($clangpp, $stubs, $mingwInc, $RocmPath, $arch, $src, $outFile)
    $output = & $clangpp -std=c++17 --target=x86_64-w64-windows-gnu -D_MSC_VER=1930 `
      -isystem $stubs -isystem $mingwInc -isystem "$RocmPath\include" --rocm-path="$RocmPath" `
      --offload-arch=$arch -mllvm -amdgpu-early-inline-all=true -mllvm -amdgpu-function-calls=false `
      --cuda-device-only -O3 -ffast-math -DWITH_NANOVDB -DHIPCC `
      -I $src -x hip -o $outFile "$src\kernel\device\hip\kernel.cpp" 2>&1
    [PSCustomObject]@{ Arch = $arch; ExitCode = $LASTEXITCODE; OutFile = $outFile; Output = ($output | Out-String) }
  } -ArgumentList $clangpp, $stubs, $mingwInc, $RocmPath, $arch, $src, $outFile
}

Wait-Job $jobs | Out-Null
foreach ($j in $jobs) {
  $r = Receive-Job $j
  if ($r.ExitCode -eq 0) {
    $sz = (Get-Item $r.OutFile).Length
    Write-Output "OK: $($r.Arch) ($sz bytes)"
  } else {
    Write-Output "FAIL: $($r.Arch) (exit $($r.ExitCode))"
    Write-Output $r.Output
  }
}
Remove-Job $jobs
