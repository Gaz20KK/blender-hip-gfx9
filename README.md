# blender-hip-gfx9

Enable Cycles HIP GPU rendering and GPU-accelerated OpenImageDenoise (OIDN) on **Windows** and **Linux** for **AMD GFX9 (GCN 5.0)** GPUs in modern Blender releases without modifying system files, GPU drivers, or Blender's installation directory.

## Verified Blender Versions

| Blender Version | Windows (ROCm 5.7) | Linux (Ubuntu 24.04, ROCm 6.4) | Bundled OIDN Version |
| --- | --- | --- | --- |
| **Blender 4.5 LTS** | Verified (4.5.9) | Verified (4.5.17) | `2.3.3` |
| **Blender 5.1** | Verified (5.1.2) | Verified (5.1.2) | `2.4.1` |
| **Blender 5.2 LTS** | Verified (5.2.5) | Verified (5.2.5) | `2.5.0` |
| **Blender 5.3** | Verified (5.3.0) | Verified (5.3.0) | `2.5.0` |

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

## Quick Start (Windows)

> **Important**: All precompiled release ZIPs (`*-win64.zip`) are **for Windows only** (built with the Windows ROCm 5.7 toolchain for artifact-free compatibility with Windows `amdhip64.dll`).

No ROCm SDK or compiler installation is required for Windows end users.

1. Download the release ZIP matching your Blender version from **GitHub Releases** and extract it.
2. Double-click **`install.cmd`**:
   - Auto-detects installed Blender versions (`4.5`, `5.1`, `5.2`, `5.3`, Steam, or custom path).
   - Auto-detects your GFX9 architecture and Windows HIP runtime (`amdhip64.dll` 5.7 or experimental HIP 6+).
   - Installs the matching shim, native GUI launcher, precompiled Cycles kernel, and version-matched ROCm 5.7 GPU OIDN module (`OpenImageDenoise_device_hip.dll`) into `%LOCALAPPDATA%\blender-hip-gfx9\`.
   - Sets up a lightweight user-space shadow directory (`%LOCALAPPDATA%\blender-hip-gfx9\shadow\`) using NTFS junctions for Blender's data folders so Blender loads the ROCm 5.7 OIDN GPU module without touching `C:\Program Files`.
   - Creates a Desktop shortcut named **`Blender <version> (HIP GFX9)`** with Blender's official icon.
3. Launch Blender from the Desktop shortcut, then open **Edit > Preferences > System > HIP** and enable your AMD GPU.

To remove all shortcuts and installed files cleanly, run **`uninstall.cmd`**.

## Quick Start (Linux)

Verified on bare-metal Ubuntu 24.04 with ROCm 6.4 across Blender 4.5.17 LTS, 5.1.2, 5.2.5 LTS, and 5.3.0 (including Cycles HIP and GPU OIDN).

### Prerequisites
- ROCm 6.4 HIP userspace (`hip-runtime-amd` from `repo.radeon.com`), and your user added to the `render` and `video` groups (`sudo usermod -aG render,video $USER`).
- **GFX9 APUs (`gfx902`, `gfx909`, `gfx90c`)**: Add `amdgpu.noretry=1 amdgpu.gpu_recovery=1 iommu=pt` to `GRUB_CMDLINE_LINUX_DEFAULT` in `/etc/default/grub`, run `sudo update-grub`, and reboot to prevent KFD XNACK page-fault lockups in GUI Viewport Rendered mode.

### Precompiled Release Install (Recommended)
1. Download `blender-hip-gfx9-blender<version>-linux-x64.tar.gz` from **GitHub Releases** and extract it.
2. Run `./install.sh` (installs the shim, precompiled 8-target Cycles kernels, version-matched GPU OIDN module, and desktop launcher `Blender (HIP GFX9)`).
3. Launch Blender from the app menu, then open **Edit > Preferences > System > HIP** and enable your AMD GPU.

To remove all installed Linux files and shortcuts cleanly, run `./uninstall.sh`.

### Building From Source (Linux)
*(Only needed if you want to compile the shim, kernels, or OIDN locally; requires `gcc`, `cmake`, `ninja-build`, `hip-dev`, and `hipcc`.)*
1. Compile the Linux `LD_PRELOAD` shim:
   ```bash
   cd linux
   chmod +x build_linux.sh install.sh uninstall.sh build_oidn_linux.sh
   ./build_linux.sh
   ```
2. Compile the Cycles kernel for your GFX9 architecture (example for `gfx902` and Blender 5.1):
   ```bash
   mkdir -p ../kernel/out
   /opt/rocm/bin/hipcc --offload-arch=gfx902 --genco -O1 -ffast-math -std=c++17 \
     -DWITH_NANOVDB -DHIPCC \
     -I /path/to/blender/5.1/scripts/addons_core/cycles/source \
     -o ../kernel/out/kernel_gfx902.fatbin \
     /path/to/blender/5.1/scripts/addons_core/cycles/source/kernel/device/hip/kernel.cpp
   ```
3. *(Optional)* Build GPU OIDN for your Blender version (`2.3.3` for 4.5, `2.4.1` for 5.1, `2.5.0` for 5.2/5.3):
   ```bash
   ./build_oidn_linux.sh 2.4.1
   ```
4. Install the desktop launcher (`Blender (HIP GFX9)`):
   ```bash
   ./install.sh
   ```
   Or launch directly from a terminal:
   ```bash
   HSA_XNACK=0 \
   LD_LIBRARY_PATH="/opt/rocm/lib" \
   BLENDER_HIP_GFX9_DIR="$HOME/.local/share/blender-hip-gfx9" \
   LD_PRELOAD="$HOME/.local/share/blender-hip-gfx9/libhip_gfx9_shim.so" \
   blender
   ```
5. Open **Edit > Preferences > System > HIP** and enable your AMD GPU.

To remove all installed Linux files and shortcuts cleanly, run `./linux/uninstall.sh`.

## Benchmarks (Ryzen 3 3200G / Vega 8 `gfx902`)

### Windows Cycles HIP (No Denoising, 1024x1024, 128 samples, 8 bounces)

| Device | Tile Size | Render Time |
| --- | --- | --- |
| **GPU HIP (`AMD Radeon Vega 8`)** | **`256`** | **`48.27s` (`1.83x` vs CPU)** |
| **GPU HIP (`AMD Radeon Vega 8`)** | **`512`** | **`49.05s`** |
| GPU HIP (`AMD Radeon Vega 8`) | `1024` (full frame) | `50.77s` |
| GPU + CPU (Hybrid) | `1024` (full frame) | `54.91s` |
| CPU only (`AMD Ryzen 3 3200G`) | `1024` (full frame) | `88.19s` |

### Windows GPU OIDN 2.4.1 (1024x1024, 32 samples, `Prefilter: Accurate`, `Quality: High`)

| Denoise Mode | Total Time | Estimated Denoise Time | Speedup vs CPU |
| --- | --- | --- | --- |
| No Denoising (Cycles HIP only) | `3.93s` | `0s` | - |
| OIDN CPU (`AMD Ryzen 3 3200G`) | `16.22s` | `~12.29s` | `1.0x` |
| OIDN GPU baseline (`128x128` tile only) | `13.13s` | `~9.20s` | `1.34x` |
| **OIDN GPU optimized (`128x128` + `128x64` tiles)** | **`8.45s`** | **`~4.52s`** | **`2.72x`** |

### Linux Cycles HIP + GPU OIDN (Ubuntu 24.04, ROCm 6.4, 1024x1024, 32 samples, `Prefilter: Accurate`, `Quality: High`)

| Mode | Total Time | Estimated Denoise Time | Speedup vs CPU |
| --- | --- | --- | --- |
| **GPU HIP (`-O1`, no denoising)** | **`12.56s`** | `0s` | **`1.67x` vs CPU (`21.03s`)** |
| CPU only (no denoising) | `21.03s` | `0s` | `1.0x` |
| **GPU HIP + GPU OIDN (`128x64` tile)** | **`20.61s`** | **`~8.05s`** | **`1.33x` vs CPU OIDN (`~10.74s`)** |
| GPU HIP + CPU OIDN | `23.30s` | `~10.74s` | `1.0x` |

On APUs with shared system memory, enabling only the GPU in Preferences with a tile size of `256` to `512` is recommended so CPU and iGPU do not compete for RAM bandwidth and power budget.

## How It Works

1. **HIP Shims (`shim/` for Windows, `linux/shim_linux.c` for Linux)**:
   - Report `gcnArchName = "gfx1030"` with `major = 10, minor = 1` so Cycles enables GPU rendering and GPU OIDN while keeping HIP-RT disabled, and redirect `hipModuleLoad` / `hipModuleLoadData` to the local `kernel_<real_arch>.fatbin`.
   - On Windows, `amdhip64_6.dll` forwards calls to `C:\Windows\System32\amdhip64.dll` via PE export forwarding and translates `hipGetDevicePropertiesR0600` and `hipMemoryType` across 2D/3D APIs (`amdhip64_7.dll` provides experimental HIP 6+ forwarding).
   - On Linux, `libhip_gfx9_shim.so` intercepts `dlsym` via `dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.2.5")` to hook Blender's `hipew` loader, supports both ROCm 6.4 and ROCm 5.7, and safely disables OpenGL/Vulkan+KFD interop on `gfx9*` by default (`BLENDER_HIP_GFX9_INTEROP=1` to override) to prevent Raven Ridge/Picasso XNACK lockups.
2. **GPU OpenImageDenoise (`oidn/` and `linux/build_oidn_linux.sh`)**:
   - Built for all 8 GFX9 targets (`gfx900` through `gfx90c`) matching each Blender version's bundled OIDN (`2.3.3`, `2.4.1`, `2.5.0`), keeping CPU OIDN fallback intact when **Use GPU** is unchecked.
   - Includes Composable Kernel (CK) fixes for GFX9 (`CK_BUFFER_RESOURCE_3RD_DWORD` and device architecture guards) plus a custom `128x64` DL convolution tile alongside the default `128x128` tile, cutting wasted padding compute in half on 32 to 64 channel UNet layers.
3. **100% User-Space Deployment**:
   - Never modifies `C:\Program Files`, `System32`, `DriverStore`, or `/usr`.

## Known Limitations

- **HIP-RT (Hardware Raytracing)**: Automatically kept disabled on GFX9.

## Building From Source (Windows)

Prerequisites: **LLVM-MinGW (UCRT)** (`clang`) for the shim and launcher, **AMD HIP SDK 5.7 Core** for kernels and OIDN, plus **Visual Studio 2022 Build Tools (MSVC)** for OIDN.

```powershell
.\shim\build_shim.ps1
.\launcher\build_launcher.ps1
.\kernel\build_kernels.ps1
.\oidn\build_oidn_win.ps1 -Version 2.4.1
```

## License

Apache-2.0
