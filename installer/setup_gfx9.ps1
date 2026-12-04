param(
  [ValidateSet("install", "uninstall")]
  [string]$Action = "install"
)

$ErrorActionPreference = "Stop"
$installDir = Join-Path $env:LOCALAPPDATA "blender-hip-gfx9"
$desktopDir = [Environment]::GetFolderPath("Desktop")

if ($Action -eq "uninstall") {
  Get-ChildItem -Path $desktopDir -Filter "Blender*(HIP GFX9).lnk" -ErrorAction SilentlyContinue | ForEach-Object {
    Remove-Item $_.FullName -Force
    Write-Output "Removed shortcut: $($_.FullName)"
  }
  if (Test-Path $installDir) {
    $shadowDir = Join-Path $installDir "shadow"
    if (Test-Path $shadowDir) {
      cmd.exe /c "rmdir /s /q `"$shadowDir`"" | Out-Null
    }
    Remove-Item $installDir -Recurse -Force
    Write-Output "Removed folder: $installDir"
  }
  Write-Output "Uninstall complete."
  exit 0
}

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$rootDir = Split-Path -Parent $scriptDir

# locate blender installations (auto-detect all versions + user confirmation)
$searchRoots = @(
  "C:\Program Files\Blender Foundation",
  "$env:LOCALAPPDATA\Programs\Blender Foundation"
)
$candidates = @()
foreach ($sr in $searchRoots) {
  if (Test-Path $sr) {
    $candidates += Get-ChildItem -Path $sr -Directory -Filter "Blender*" -ErrorAction SilentlyContinue |
      Sort-Object Name -Descending |
      Where-Object { Test-Path (Join-Path $_.FullName "blender.exe") } |
      Select-Object -ExpandProperty FullName
  }
}
$steamBlender = "C:\Program Files (x86)\Steam\steamapps\common\Blender"
if (Test-Path (Join-Path $steamBlender "blender.exe")) {
  $candidates += $steamBlender
}

$detectedBlender = if ($candidates.Count -gt 0) { $candidates[0] } else { "" }

Write-Output "=== Blender HIP GFX9 Installer ==="
if ($candidates.Count -gt 1) {
  Write-Output "Detected Blender installations:"
  for ($i = 0; $i -lt $candidates.Count; $i++) {
    Write-Output "  [$($i + 1)] $($candidates[$i])"
  }
  $inputDir = Read-Host "Press Enter for [1], enter a number, or paste a custom Blender folder path"
  if ([string]::IsNullOrWhiteSpace($inputDir)) {
    $blenderDir = $candidates[0]
  } elseif ($inputDir -match '^\d+$' -and [int]$inputDir -ge 1 -and [int]$inputDir -le $candidates.Count) {
    $blenderDir = $candidates[[int]$inputDir - 1]
  } else {
    $blenderDir = $inputDir.Trim('"').Trim()
  }
} elseif ($detectedBlender) {
  Write-Output "Detected Blender directory: $detectedBlender"
  $inputDir = Read-Host "Press Enter to use this directory, or paste a custom Blender folder path"
  $blenderDir = if ([string]::IsNullOrWhiteSpace($inputDir)) { $detectedBlender } else { $inputDir.Trim('"').Trim() }
} else {
  $blenderDir = (Read-Host "Blender was not auto-detected. Enter the folder containing blender.exe").Trim('"').Trim()
}

$blenderExe = Join-Path $blenderDir "blender.exe"
if (!(Test-Path $blenderExe)) {
  Write-Error "blender.exe not found at: $blenderExe"
  exit 1
}

# detect gfx9 architecture via amdhip64.dll using blender's bundled python
$pyExe = Get-ChildItem $blenderDir -Recurse -Filter "python.exe" -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName
$arch = ""
if ($pyExe -and (Test-Path "C:\Windows\System32\amdhip64.dll")) {
  $probe = @'
import ctypes, re
hip = ctypes.CDLL(r"C:\Windows\System32\amdhip64.dll")
hip.hipInit(0)
cnt = ctypes.c_int(0)
if hip.hipGetDeviceCount(ctypes.byref(cnt)) == 0 and cnt.value > 0:
    buf = ctypes.create_string_buffer(4096)
    if hip.hipGetDeviceProperties(buf, 0) == 0:
        m = re.search(rb"gfx9[0-9a-f]{2}", buf.raw)
        if m:
            print(m.group(0).decode())
'@
  $arch = ($probe | & $pyExe - 2>$null | Select-Object -First 1).Trim()
}

if ([string]::IsNullOrWhiteSpace($arch)) {
  Write-Output "Could not auto-detect GFX9 architecture from amdhip64.dll."
  $arch = (Read-Host "Enter your GPU architecture manually (e.g. gfx900, gfx902, gfx904, gfx906, gfx908, gfx909, gfx90a, gfx90c)").Trim()
}
Write-Output "Target GPU architecture: $arch"

# select shim backend (experimental HIP 6+ if System32\amdhip64_6.dll exists, else verified HIP 5.7)
$useHip6 = Test-Path "C:\Windows\System32\amdhip64_6.dll"
$shimName = if ($useHip6) { "amdhip64_7.dll" } else { "amdhip64_6.dll" }
if ($useHip6) {
  Write-Output "Detected HIP 6+ runtime in System32: using experimental $shimName shim."
} else {
  Write-Output "Detected HIP 5.7 runtime in System32: using verified $shimName shim."
}

$shimSrc = @(
  (Join-Path $scriptDir $shimName),
  (Join-Path $rootDir "shim\$shimName"),
  (Join-Path $rootDir $shimName)
) | Where-Object { Test-Path $_ } | Select-Object -First 1

$launcherSrc = @(
  (Join-Path $scriptDir "blender-hip-launcher.exe"),
  (Join-Path $rootDir "launcher\blender-hip-launcher.exe")
) | Where-Object { Test-Path $_ } | Select-Object -First 1

$kernelSrc = @(
  (Join-Path $scriptDir "kernels\kernel_$arch.fatbin"),
  (Join-Path $rootDir "kernel\out\kernel_$arch.fatbin")
) | Where-Object { Test-Path $_ } | Select-Object -First 1

$oidnHipSrc = @(
  (Join-Path $scriptDir "OpenImageDenoise_device_hip.dll"),
  (Join-Path $rootDir "oidn\OpenImageDenoise_device_hip.dll"),
  (Join-Path $rootDir "OpenImageDenoise_device_hip.dll")
) | Where-Object { Test-Path $_ } | Select-Object -First 1

if (!$shimSrc) { Write-Error "amdhip64_6.dll not found."; exit 1 }
if (!$launcherSrc) { Write-Error "blender-hip-launcher.exe not found."; exit 1 }

New-Item -ItemType Directory -Force -Path $installDir | Out-Null
Remove-Item (Join-Path $installDir "amdhip64_6.dll"), (Join-Path $installDir "amdhip64_7.dll") -Force -ErrorAction SilentlyContinue
Copy-Item $shimSrc (Join-Path $installDir $shimName) -Force
Copy-Item $launcherSrc (Join-Path $installDir "blender-hip-launcher.exe") -Force

$launchExe = $blenderExe
$blenderShared = Join-Path $blenderDir "blender.shared"
if ($oidnHipSrc -and (Test-Path (Join-Path $blenderShared "OpenImageDenoise_device_hip.dll"))) {
  $shadowDir = Join-Path $installDir "shadow"
  if (Test-Path $shadowDir) {
    cmd.exe /c "rmdir /s /q `"$shadowDir`"" | Out-Null
  }
  New-Item -ItemType Directory -Force -Path (Join-Path $shadowDir "blender.shared") | Out-Null

  # link data directories via user-space junctions and copy runtime binaries
  Get-ChildItem -Path $blenderDir | ForEach-Object {
    if ($_.Name -eq "blender.shared") { return }
    $dst = Join-Path $shadowDir $_.Name
    if ($_.PSIsContainer) {
      if ($_.Name -eq "blender.crt") {
        Copy-Item -Recurse -Force $_.FullName $dst
      } else {
        New-Item -ItemType Junction -Path $dst -Target $_.FullName | Out-Null
      }
    } else {
      Copy-Item $_.FullName $dst -Force
    }
  }

  Get-ChildItem -Path $blenderShared -File | ForEach-Object {
    if ($_.Name -eq "OpenImageDenoise_device_hip.dll") { return }
    Copy-Item $_.FullName (Join-Path "$shadowDir\blender.shared" $_.Name) -Force
  }
  Copy-Item $oidnHipSrc (Join-Path "$shadowDir\blender.shared" "OpenImageDenoise_device_hip.dll") -Force
  $launchExe = Join-Path $shadowDir "blender.exe"
  Write-Output "Installed GPU OIDN (ROCm 5.7) in user-space shadow directory: $shadowDir"
}

Set-Content -Path (Join-Path $installDir "blender_path.txt") -Value $launchExe -Encoding ASCII

if ($kernelSrc) {
  Copy-Item $kernelSrc (Join-Path $installDir "kernel_$arch.fatbin") -Force
  Write-Output "Installed kernel: kernel_$arch.fatbin"
} else {
  Write-Warning "Precompiled kernel_$arch.fatbin not found yet. Build kernels first or place it in $installDir."
}

# create desktop shortcut with official blender icon
$blenderLabel = Split-Path -Leaf $blenderDir
if ($blenderLabel -notmatch '^Blender') { $blenderLabel = "Blender" }
$shortcutPath = Join-Path $desktopDir "$blenderLabel (HIP GFX9).lnk"
$wsh = New-Object -ComObject WScript.Shell
$sc = $wsh.CreateShortcut($shortcutPath)
$sc.TargetPath = Join-Path $installDir "blender-hip-launcher.exe"
$sc.WorkingDirectory = $blenderDir
$sc.IconLocation = "$blenderExe,0"
$sc.Description = "Launch $blenderLabel with AMD GFX9 HIP support"
$sc.Save()

Write-Output ""
Write-Output "Installation complete!"
Write-Output "Desktop shortcut created: $shortcutPath"
Write-Output "Open Blender from the shortcut, then enable your GPU under Edit > Preferences > System > HIP."
