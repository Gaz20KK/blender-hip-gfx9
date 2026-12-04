param(
  [ValidateSet("install", "uninstall")]
  [string]$Action = "install"
)

$ErrorActionPreference = "Stop"
$installDir = Join-Path $env:LOCALAPPDATA "blender-hip-gfx9"
$desktopDir = [Environment]::GetFolderPath("Desktop")
$shortcutPath = Join-Path $desktopDir "Blender 5.1 (HIP GFX9).lnk"

if ($Action -eq "uninstall") {
  if (Test-Path $shortcutPath) {
    Remove-Item $shortcutPath -Force
    Write-Output "Removed shortcut: $shortcutPath"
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

# locate blender installation (auto-detect + user confirmation)
$candidates = @(@(
  "C:\Program Files\Blender Foundation\Blender 5.1",
  "$env:LOCALAPPDATA\Programs\Blender Foundation\Blender 5.1",
  "C:\Program Files (x86)\Steam\steamapps\common\Blender"
) | Where-Object { Test-Path (Join-Path $_ "blender.exe") })

$detectedBlender = if ($candidates.Count -gt 0) { $candidates[0] } else { "" }

Write-Output "=== Blender HIP GFX9 Installer ==="
if ($detectedBlender) {
  Write-Output "Detected Blender directory: $detectedBlender"
  $inputDir = Read-Host "Press Enter to use this directory, or paste a custom Blender folder path"
  $blenderDir = if ([string]::IsNullOrWhiteSpace($inputDir)) { $detectedBlender } else { $inputDir.Trim('"').Trim() }
} else {
  $blenderDir = (Read-Host "Blender 5.1 was not auto-detected. Enter the folder containing blender.exe").Trim('"').Trim()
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
$wsh = New-Object -ComObject WScript.Shell
$sc = $wsh.CreateShortcut($shortcutPath)
$sc.TargetPath = Join-Path $installDir "blender-hip-launcher.exe"
$sc.WorkingDirectory = $blenderDir
$sc.IconLocation = "$blenderExe,0"
$sc.Description = "Launch Blender 5.1 with AMD GFX9 HIP support"
$sc.Save()

Write-Output ""
Write-Output "Installation complete!"
Write-Output "Desktop shortcut created: $shortcutPath"
Write-Output "Open Blender from the shortcut, then enable your GPU under Edit > Preferences > System > HIP."
