#!/usr/bin/env bash
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
gcc -O2 -shared -fPIC -o "$DIR/libhip_gfx9_shim.so" "$DIR/shim_linux.c" -ldl
echo "Built: $DIR/libhip_gfx9_shim.so"
