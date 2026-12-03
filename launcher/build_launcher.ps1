$ErrorActionPreference = "Stop"
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Join-Path $dir "blender-hip-launcher.exe"

$env:PATH = [System.Environment]::GetEnvironmentVariable("Path","Machine") + ";" + [System.Environment]::GetEnvironmentVariable("Path","User")
clang -O2 -mwindows -o $out (Join-Path $dir "launcher.c")

Write-Output "Built: $out ($((Get-Item $out).Length) bytes)"
