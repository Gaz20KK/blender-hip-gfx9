#!/usr/bin/env bash
set -euo pipefail
INSTALL_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/blender-hip-gfx9"
DESKTOP_FILE="${XDG_DATA_HOME:-$HOME/.local/share}/applications/blender-hip-gfx9.desktop"
DESKTOP_SHORTCUT="$HOME/Desktop/blender-hip-gfx9.desktop"
BIN_WRAPPER="$HOME/.local/bin/blender-hip"

echo "=== Blender HIP GFX9 Linux Uninstaller ==="
rm -rf "$INSTALL_DIR"
rm -f "$DESKTOP_FILE" "$DESKTOP_SHORTCUT" "$BIN_WRAPPER"
echo "Removed $INSTALL_DIR and desktop/CLI shortcuts."
