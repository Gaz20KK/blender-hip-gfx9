param(
  [Parameter(Mandatory=$true)]
  [string]$Version
)

$ErrorActionPreference = "Stop"
$rootDir = Split-Path -Parent $PSScriptRoot
$workDir = Join-Path $rootDir "oidn_build_$Version"
$targets = "gfx900;gfx902;gfx904;gfx906;gfx908;gfx909;gfx90a;gfx90c"

if (!(Test-Path $workDir)) {
  git clone --depth 1 --branch "v$Version" https://github.com/RenderKit/oidn.git $workDir
  if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
  git -C $workDir submodule init external/composable_kernel
  git -C $workDir config core.longpaths true
  $ckDir = Join-Path $workDir "external\composable_kernel"
  New-Item -ItemType Directory -Force -Path $ckDir | Out-Null
  $ckUrl = git -C $workDir config --get submodule.external/composable_kernel.url
  $ckHash = (git -C $workDir ls-tree HEAD external/composable_kernel).Split()[2]
  git -C $ckDir init
  git -C $ckDir config core.longpaths true
  git -C $ckDir config core.sparseCheckout true
  Set-Content -Path (Join-Path $ckDir ".git\info\sparse-checkout") -Value "include/`nlibrary/include/`n" -Encoding ASCII
  git -C $ckDir remote add origin $ckUrl
  git -C $ckDir fetch --depth 1 origin $ckHash
  git -C $ckDir checkout FETCH_HEAD
  if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

# apply gfx9 + 128x64 tile + rocm 5.7 msvc patches
$patchPy = @'
import re, sys

root, targets = sys.argv[1], sys.argv[2]

p = f"{root}/external/composable_kernel/include/ck/ck.hpp"
t = open(p, encoding="utf-8").read()
if "__gfx902__" not in t:
    t = t.replace(
        "defined(__gfx803__) || defined(__gfx900__) || defined(__gfx906__)",
        "defined(__gfx803__) || defined(__gfx900__) || defined(__gfx902__) || defined(__gfx904__) || defined(__gfx906__) || defined(__gfx909__) || defined(__gfx90c__)"
    )
    t = t.replace(
        "defined(__gfx803__) || defined(__gfx900__) //",
        "defined(__gfx803__) || defined(__gfx900__) || defined(__gfx902__) || defined(__gfx904__) || defined(__gfx909__) || defined(__gfx90c__) //"
    )
    open(p, "w", encoding="utf-8").write(t)

p = f"{root}/external/composable_kernel/include/ck/tensor_operation/gpu/device/impl/device_grouped_conv_fwd_dl_multiple_d_nhwc_kyxc_nhwk.hpp"
t = open(p, encoding="utf-8").read()
if "__gfx902__" not in t:
    t = t.replace(
        "#if(!defined(__HIP_DEVICE_COMPILE__) || defined(__gfx906__)",
        "#if(!defined(__HIP_DEVICE_COMPILE__) || defined(__gfx900__) || defined(__gfx902__) || defined(__gfx904__) || defined(__gfx906__) || defined(__gfx909__) || defined(__gfx90c__)"
    )
    t = t.replace(
        'ck::get_device_name() == "gfx906"',
        'ck::get_device_name().rfind("gfx9", 0) == 0'
    )
    open(p, "w", encoding="utf-8").write(t)

p = f"{root}/devices/hip/hip_device.cpp"
t = open(p, encoding="utf-8").read()
if '"gfx902"' not in t:
    t = t.replace(
        'if (name == "gfx1030"',
        'if (name == "gfx900" || name == "gfx902" || name == "gfx904" || name == "gfx906" || name == "gfx908" || name == "gfx909" || name == "gfx90a" || name == "gfx90c" || name == "gfx1030"'
    )
    open(p, "w", encoding="utf-8").write(t)

p = f"{root}/devices/hip/CMakeLists.txt"
t = open(p, encoding="utf-8").read()
t = re.sub(r'set\(GPU_TARGETS "[^"]+" CACHE INTERNAL ""\)', f'set(GPU_TARGETS "{targets}" CACHE INTERNAL "")', t)
t = t.replace("CK_USE_WMMA\n", "").replace("CK_USE_WMMA\r\n", "")
t = t.replace("CK_USE_OCP_FP8\n", "").replace("CK_USE_OCP_FP8\r\n", "")
t = re.sub(r'set_source_files_properties\(\s*ck_conv_wmma\.cpp[\s\S]*?\)', '', t)
if "_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH" not in t:
    t = t.replace("DL_KERNELS", "DL_KERNELS\n  _ALLOW_COMPILER_AND_STL_VERSION_MISMATCH")
open(p, "w", encoding="utf-8").write(t)

p = f"{root}/devices/hip/ck_conv_dl.cpp"
t = open(p, encoding="utf-8").read()
t = t.replace("StreamConfig{}", "StreamConfig{engine->getHIPStream()}")
tile64 = "      CKConvDL<half, float, activation,   256,   128,    64,    16,  2,          4,          2,      1,       S<8, 2>,       S<8, 2>,      S<8, 1, 1, 2>,      S<2, 1, 128, 1>,  S<1, 2, 0, 3>,  S<1, 2, 0, 3>,       S<4, 1, 1, 2>,      S<1, 2, 0, 3>,       S<1, 1, 1, 2>,      S<4, 1, 1, 2>,      S<4, 1,  64, 1>,  S<1, 2, 0, 3>,  S<1, 2, 0, 3>,       S<4, 1, 1, 2>,      S<1, 2, 0, 3>,       S<1, 1, 1, 2>, S<0, 1, 2, 3, 4, 5>,               5,                  2>::getFactory(),"
if "128,    64" not in t:
    t = re.sub(r'(CKConvDL<half, float, activation,\s+256,\s+128,\s+128,[^\n]+)', r'\1\n' + tile64, t)
open(p, "w", encoding="utf-8").write(t)
'@

$patchFile = Join-Path $workDir "apply_gfx9_patch.py"
Set-Content -Path $patchFile -Value $patchPy -Encoding UTF8
python $patchFile $workDir $targets
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$buildDir = Join-Path $workDir "build_msvc"
if (Test-Path $buildDir) { Remove-Item -Recurse -Force $buildDir }

$env:CMAKE_POLICY_VERSION_MINIMUM = "3.5"
$env:HIP_PLATFORM = "amd"
$env:PATH = "C:\Program Files\Git\usr\bin;$env:PATH"

cmd.exe /c "call D:\VSBuildTools\VC\Auxiliary\Build\vcvars64.bat && cmake -S `"$workDir`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DOIDN_DEVICE_CPU=OFF -DOIDN_DEVICE_HIP=ON -DOIDN_APPS=OFF -DOIDN_FILTER_RT=OFF -DOIDN_FILTER_RTLIGHTMAP=OFF && cmake --build `"$buildDir`" --target OpenImageDenoise_device_hip -j 4"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$outDll = Join-Path $PSScriptRoot "OpenImageDenoise_device_hip_$Version.dll"
Copy-Item (Join-Path $buildDir "OpenImageDenoise_device_hip.dll") $outDll -Force
Get-Item $outDll | Select-Object Name, Length
