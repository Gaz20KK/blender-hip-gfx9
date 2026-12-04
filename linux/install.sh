#!/usr/bin/env bash
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
INSTALL_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/blender-hip-gfx9"
DESKTOP_FILE="${XDG_DATA_HOME:-$HOME/.local/share}/applications/blender-hip-gfx9.desktop"

echo "=== Blender HIP GFX9 Linux Installer ==="
read -rp "Path to blender executable [/usr/bin/blender]: " BLENDER_BIN
BLENDER_BIN="${BLENDER_BIN:-/usr/bin/blender}"

mkdir -p "$INSTALL_DIR"
cp "$DIR/libhip_gfx9_shim.so" "$INSTALL_DIR/"
if [ -d "$DIR/../kernel/out" ]; then
  cp "$DIR/../kernel/out/"kernel_gfx9*.fatbin "$INSTALL_DIR/" 2>/dev/null || true
fi

HIP_LIB_DIR=""
if [ -e /opt/rocm/lib/libamdhip64.so.6 ]; then
  HIP_LIB_DIR="/opt/rocm/lib"
elif [ -e /usr/lib/x86_64-linux-gnu/libamdhip64.so.6 ]; then
  HIP_LIB_DIR="/usr/lib/x86_64-linux-gnu"
elif [ -e /usr/lib/x86_64-linux-gnu/libamdhip64.so.5 ]; then
  ln -sf /usr/lib/x86_64-linux-gnu/libamdhip64.so.5 "$INSTALL_DIR/libamdhip64.so.6"
  HIP_LIB_DIR="$INSTALL_DIR"
fi

ENV_PREFIX="HSA_XNACK=0 BLENDER_HIP_GFX9_DIR=\"$INSTALL_DIR\" LD_PRELOAD=\"$INSTALL_DIR/libhip_gfx9_shim.so\""
if [ -n "$HIP_LIB_DIR" ]; then
  ENV_PREFIX="HSA_XNACK=0 LD_LIBRARY_PATH=\"$HIP_LIB_DIR\" BLENDER_HIP_GFX9_DIR=\"$INSTALL_DIR\" LD_PRELOAD=\"$INSTALL_DIR/libhip_gfx9_shim.so\""
fi

mkdir -p "$(dirname "$DESKTOP_FILE")"
cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=Blender (HIP GFX9)
Exec=env $ENV_PREFIX "$BLENDER_BIN" %f
Icon=blender
Categories=Graphics;3DGraphics;
EOF
chmod +x "$DESKTOP_FILE"

echo "Installed to $INSTALL_DIR and created $DESKTOP_FILE"
