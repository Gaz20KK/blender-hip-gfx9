# blender-hip-gfx9

Enable Cycles HIP GPU rendering on Windows for **AMD GFX9 (GCN 5.0)** GPUs in modern Blender releases without modifying Windows system files, GPU drivers, or Blender's installation directory.

## Verified Blender Versions

| Blender Version | Status | Notes |
| --- | --- | --- |
| **Blender 4.5 LTS** | Verified | Full 8-target GFX9 release package available (E2E verified on 4.5.9) |
| **Blender 5.1** | Verified | Full 8-target GFX9 release package available (E2E verified on 5.1.2) |
| **Blender 5.2 LTS** | Verified | Full 8-target GFX9 release package available (E2E verified on 5.2.5) |
| **Blender 5.3** | Verified | Full 8-target GFX9 release package available (E2E verified on 5.3.0) |

## Supported GPUs (AMD GFX9)

| Architecture | Example GPUs |
| --- | --- |
| `gfx900` | Radeon RX Vega 56 / 64, Vega Frontier Edition, Radeon Pro WX 8200 / 9100, Instinct MI25 |
| `gfx902` | Ryzen 2000G / 3000G and Mobile 2000U / 3000U (Vega 3 / 6 / 8 / 10 / 11) |
| `gfx904` | Radeon Pro Vega 16 / 20 (Vega 12) |
| `gfx906` | Radeon VII, Radeon Pro VII, Instinct MI50 / MI60 |
| `gfx908` | Instinct MI100 |
| `gfx909` | Athlon 3000G / Ryzen 3 3200U (Raven 2) |
| `gfx90a` | Instinct MI200 / MI210 / MI250 |
| `gfx90c` | Ryzen 4000 / 5000 / 7030 APUs (Renoir / Cezanne / Barcelo) |

### Runtime Support
- **HIP 5.7 (`C:\Windows\System32\amdhip64.dll`)**: Verified via `amdhip64_6.dll`.
- **HIP 6+ (`C:\Windows\System32\amdhip64_6.dll`)**: Experimental support included via `amdhip64_7.dll`, automatically selected by `install.cmd`.

## Quick Start (Windows Only)

> **Important**: All precompiled release ZIPs (`*-win64.zip`) are **for Windows only** (built with the Windows ROCm 5.7 toolchain for artifact-free compatibility with Windows `amdhip64.dll`). Linux users should not use the Windows release ZIPs and can see the experimental `linux/` directory instead.

No ROCm SDK or compiler installation is required for Windows end users.

1. Download the release ZIP for your Blender version from **GitHub Releases** and extract it.
2. Double-click **`install.cmd`**:
   - Auto-detects your Blender directory and asks you to confirm or enter a custom path (supports standard, Steam, and portable installs).
   - Auto-detects your GFX9 architecture and Windows HIP runtime version.
   - Installs the matching shim, native GUI launcher, and precompiled kernel into `%LOCALAPPDATA%\blender-hip-gfx9\`.
   - Creates a Desktop shortcut named **`Blender 5.1 (HIP GFX9)`** with Blender's official icon.
3. Launch Blender from the Desktop shortcut, then open **Edit > Preferences > System > HIP** and enable your AMD GPU.

To remove the shortcut and all installed files cleanly, run **`uninstall.cmd`**.

## Benchmark (Ryzen 3 3200G / Vega 8 `gfx902`)

Test scene: 1024x1024, 128 samples, 8 bounces, no denoising (subdivided metallic Suzanne, glass sphere, glossy sphere, reflective floor, area light):

| Device | Tile Size | Render Time |
| --- | --- | --- |
| **GPU HIP (`AMD Radeon Vega 8`)** | **`256`** | **`48.27s` (~1.83x faster than best CPU)** |
| **GPU HIP (`AMD Radeon Vega 8`)** | **`512`** | **`49.05s`** |
| GPU HIP (`AMD Radeon Vega 8`) | `1024` (full frame) | `50.77s` |
| GPU + CPU (Hybrid) | `1024` (full frame) | `54.91s` |
| CPU only (`AMD Ryzen 3 3200G`) | `1024` (full frame) | `88.19s` |
| CPU only (`AMD Ryzen 3 3200G`) | `256` | `88.21s` |
| CPU only (`AMD Ryzen 3 3200G`) | `64` | `88.75s` |

On APUs with shared system memory, enabling only the GPU in Preferences with a tile size of `256` to `512` is recommended for medium and heavy scenes so CPU and iGPU do not compete for RAM bandwidth and power budget.

## How It Works

1. **Universal C Shim (`shim/`)**:
   - `amdhip64_6.dll` forwards HIP calls to `C:\Windows\System32\amdhip64.dll` via PE export forwarding, translates `hipGetDevicePropertiesR0600` and `hipMemoryType` across 2D/3D texture and pointer APIs, and satisfies Blender's driver and compute capability checks.
   - `amdhip64_7.dll` (experimental) forwards directly to `C:\Windows\System32\amdhip64_6.dll` for systems with HIP 6+ drivers.
   - Both shims report `gfx1010` to Blender so Cycles invokes `hipModuleLoadData`, which the shim redirects to the local `kernel_<real_arch>.fatbin`. This removes any dependency on Cycles cache hashes and keeps Blender's installation and `%APPDATA%` folders untouched.
2. **Native GUI Launcher (`launcher/blender-hip-launcher.exe`)**:
   - Prepends `%LOCALAPPDATA%\blender-hip-gfx9\` to `PATH` for the child `blender.exe` process without flashing a console window and forwards command-line arguments (including `.blend` drag-and-drop).
3. **Precompiled Kernels (`kernel/`)**:
   - Built offline with ROCm 5.7 (`-O3 -ffast-math -DWITH_NANOVDB -DHIPCC`) for all 8 GFX9 targets.

## Known Limitations

- **OpenImageDenoise GPU**: Blender 5.x bundles `OpenImageDenoise_device_hip.dll` compiled with ROCm 6.x, which cannot initialize on Windows HIP 5.7 runtimes. Use **OpenImageDenoise (CPU)** with **Prefilter: Fast** and **Quality: Balanced** for fast denoising.
- **HIP-RT (Hardware Raytracing)**: Automatically kept disabled on GFX9.

## Building From Source

Prerequisites: **LLVM-MinGW (UCRT)** (`clang`) for the shim and launcher, plus **AMD HIP SDK 5.7 Core** if compiling kernels.

```powershell
.\shim\build_shim.ps1
.\launcher\build_launcher.ps1
.\kernel\build_kernels.ps1
```

## Linux Usage (Experimental)

Precompiled release ZIPs are for Windows only. On Linux, build the `LD_PRELOAD` shim and Cycles kernel locally using your installed ROCm toolchain:

### Prerequisites
- ROCm / HIP runtime (`libamdhip64.so`) installed, and your user added to the `render` and `video` groups.
- `gcc` and `hipcc` (ROCm compiler) installed.

### Steps
1. Compile the Linux `LD_PRELOAD` shim:
   ```bash
   cd linux
   chmod +x build_linux.sh install.sh
   ./build_linux.sh
   ```
2. Compile the Cycles kernel for your GFX9 architecture (example for `gfx902` and Blender 5.1):
   ```bash
   mkdir -p ../kernel/out
   hipcc --offload-arch=gfx902 --genco -O1 -ffast-math -std=c++17 \
     -DWITH_NANOVDB -DHIPCC \
     -I /path/to/blender/5.1/scripts/addons_core/cycles/source \
     -o ../kernel/out/kernel_gfx902.fatbin \
     /path/to/blender/5.1/scripts/addons_core/cycles/source/kernel/device/hip/kernel.cpp
   ```
3. Run the installer to create a desktop application entry (`Blender (HIP GFX9)`):
   ```bash
   ./install.sh
   ```
   Or launch Blender directly from a terminal:
   ```bash
   BLENDER_HIP_GFX9_DIR="$HOME/.local/share/blender-hip-gfx9" \
   LD_PRELOAD="$HOME/.local/share/blender-hip-gfx9/libhip_gfx9_shim.so" \
   blender
   ```
4. Open **Edit > Preferences > System > HIP** and enable your AMD GFX9 GPU.

> **Status**: `linux/shim_linux.c` is CI mock-tested on Ubuntu (`verify-linux-shim`). Physical Linux GPU rendering tests are still pending community feedback.

## Roadmap

- Verify and package precompiled Linux releases after physical Linux GPU testing.

## License

Apache-2.0
