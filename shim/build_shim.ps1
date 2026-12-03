$ErrorActionPreference = "Stop"
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$env:PATH = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")

# 1. Verified HIP 5.7 backend (amdhip64_6.dll -> System32\amdhip64.dll)
$out5 = Join-Path $dir "amdhip64_6.dll"
clang -O2 -shared -o $out5 `
  (Join-Path $dir "amdhip64_6_shim.c") `
  (Join-Path $dir "amdhip64_6.def") `
  -Wno-visibility -Wno-deprecated-declarations
Write-Output "Built HIP 5.7 shim: $out5 ($((Get-Item $out5).Length) bytes)"

# 2. Experimental HIP 6+ backend (amdhip64_7.dll -> System32\amdhip64_6.dll)
$def6 = Join-Path $dir "amdhip64_7_hip6.def"
$defText = (Get-Content (Join-Path $dir "amdhip64_6.def") -Raw) `
  -replace 'LIBRARY amdhip64_6', 'LIBRARY amdhip64_7' `
  -replace '= amdhip64\.', '= amdhip64_6.'
Set-Content -Path $def6 -Value $defText -Encoding ASCII

$out6 = Join-Path $dir "amdhip64_7.dll"
clang -O2 -shared -DSHIM_BACKEND_HIP6 -o $out6 `
  (Join-Path $dir "amdhip64_6_shim.c") `
  $def6 `
  -Wno-visibility -Wno-deprecated-declarations
Write-Output "Built HIP 6+ experimental shim: $out6 ($((Get-Item $out6).Length) bytes)"
