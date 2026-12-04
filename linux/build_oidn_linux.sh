#!/usr/bin/env bash
set -euo pipefail

VER="${1:-2.4.1}"
TARGETS="${GPU_TARGETS:-gfx900,gfx902,gfx904,gfx906,gfx908,gfx909,gfx90a,gfx90c}"
ROCM_PATH="${ROCM_PATH:-/opt/rocm}"
HIP_COMPILER="${HIP_COMPILER:-$ROCM_PATH/bin/amdclang++}"
DIR="$(cd "$(dirname "$0")" && pwd)"
WORK_DIR="${WORK_DIR:-$HOME/oidn-$VER}"

if [ ! -d "$WORK_DIR" ]; then
  git clone --depth 1 --branch "v$VER" --recursive --shallow-submodules \
    https://github.com/RenderKit/oidn.git "$WORK_DIR"
fi

python3 - "$WORK_DIR" "$TARGETS" <<'EOF'
import re, sys

root, targets = sys.argv[1], sys.argv[2]

p = f"{root}/external/composable_kernel/include/ck/ck.hpp"
t = open(p).read()
if "__gfx902__" not in t:
    t = t.replace(
        "defined(__gfx803__) || defined(__gfx900__) || defined(__gfx906__)",
        "defined(__gfx803__) || defined(__gfx900__) || defined(__gfx902__) || defined(__gfx904__) || defined(__gfx906__) || defined(__gfx909__) || defined(__gfx90c__)"
    )
    t = t.replace(
        "defined(__gfx803__) || defined(__gfx900__) //",
        "defined(__gfx803__) || defined(__gfx900__) || defined(__gfx902__) || defined(__gfx904__) || defined(__gfx909__) || defined(__gfx90c__) //"
    )
    open(p, "w").write(t)

p = f"{root}/external/composable_kernel/include/ck/tensor_operation/gpu/device/impl/device_grouped_conv_fwd_dl_multiple_d_nhwc_kyxc_nhwk.hpp"
t = open(p).read()
if "__gfx902__" not in t:
    t = t.replace(
        "#if(!defined(__HIP_DEVICE_COMPILE__) || defined(__gfx906__)",
        "#if(!defined(__HIP_DEVICE_COMPILE__) || defined(__gfx900__) || defined(__gfx902__) || defined(__gfx904__) || defined(__gfx906__) || defined(__gfx909__) || defined(__gfx90c__)"
    )
    t = t.replace(
        'ck::get_device_name() == "gfx906"',
        '(ck::get_device_name() == "gfx900" || ck::get_device_name() == "gfx902" || ck::get_device_name() == "gfx904" || ck::get_device_name() == "gfx906" || ck::get_device_name() == "gfx909" || ck::get_device_name() == "gfx90c")'
    )
    open(p, "w").write(t)

p = f"{root}/devices/hip/hip_device.cpp"
t = open(p).read()
if '"gfx902"' not in t:
    t = t.replace(
        'if (name == "gfx1030"',
        'if (name == "gfx900" || name == "gfx902" || name == "gfx904" || name == "gfx906" || name == "gfx908" || name == "gfx909" || name == "gfx90a" || name == "gfx90c" || name == "gfx1030"'
    )
    open(p, "w").write(t)

p = f"{root}/devices/hip/CMakeLists.txt"
t = open(p).read()
t = re.sub(
    r'set\(GPU_TARGETS "[^"]+" CACHE INTERNAL ""\)',
    f'set(GPU_TARGETS "{targets}" CACHE INTERNAL "")',
    t
)
open(p, "w").write(t)

p = f"{root}/devices/hip/ck_conv_dl.cpp"
t = open(p).read()
t = t.replace("StreamConfig{}", "StreamConfig{engine->getHIPStream()}")
open(p, "w").write(t)
EOF

BUILD_DIR="$WORK_DIR/build_rocm64"
rm -rf "$BUILD_DIR" && mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DROCM_PATH="$ROCM_PATH" \
  -DOIDN_DEVICE_CPU=OFF -DOIDN_DEVICE_HIP=ON \
  -DOIDN_DEVICE_HIP_COMPILER="$HIP_COMPILER" \
  -DOIDN_APPS=OFF -DOIDN_FILTER_RT=OFF -DOIDN_FILTER_RTLIGHTMAP=OFF \
  -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH="\$ORIGIN:$ROCM_PATH/lib" ..
ninja OpenImageDenoise_device_hip

cd "$BUILD_DIR/devices/hip/build"
cmake -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_RPATH="\$ORIGIN:$ROCM_PATH/lib" .
ninja

mkdir -p "$DIR/oidn"
cp "$BUILD_DIR/libOpenImageDenoise_device_hip.so.$VER" "$DIR/oidn/libOpenImageDenoise_device_hip.so.$VER"
echo "Built: $DIR/oidn/libOpenImageDenoise_device_hip.so.$VER"
