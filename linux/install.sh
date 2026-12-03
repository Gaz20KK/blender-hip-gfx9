#!/usr/bin/env bash
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
INSTALL_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/blender-hip-gfx9"
DESKTOP_FILE="${XDG_DATA_HOME:-$HOME/.local/share}/applications/blender-hip-gfx9.desktop"

echo "=== Blender HIP GFX9 Linux Installer (Experimental) ==="
read -rp "Path to blender executable [/usr/bin/blender]: " BLENDER_BIN
BLENDER_BIN="${BLENDER_BIN:-/usr/bin/blender}"

mkdir -p "$INSTALL_DIR"
cp "$DIR/libhip_gfx9_shim.so" "$INSTALL_DIR/"
if [ -d "$DIR/../kernel/out" ]; then
  cp "$DIR/../kernel/out/"kernel_gfx9*.fatbin "$INSTALL_DIR/" 2>/dev/null || true
fi

mkdir -p "$(dirname "$DESKTOP_FILE")"
cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=Blender (HIP GFX9)
Exec=env BLENDER_HIP_GFX9_DIR="$INSTALL_DIR" LD_PRELOAD="$INSTALL_DIR/libhip_gfx9_shim.so" "$BLENDER_BIN" %f
Icon=blender
Categories=Graphics;3DGraphics;
EOF

echo "Installed to $INSTALL_DIR and created $DESKTOP_FILE"
