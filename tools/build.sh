#!/usr/bin/env bash
# Build ROOMS's .opmod with the Opus plugin kit (vendored in third_party/opus-plugin-kit) and the SHARED Blackfin
# toolchain, then read it back as the core will:
#   . ~/mnt/Documents/op1-toolchain/env.sh      # OP1_BFIN_TOOLCHAIN, PATH: bfin-elf-gcc 13.3.0, binutils 2.38
#   bash tools/build.sh [OUT_DIR]               # -> OUT_DIR/noladrift.rooms.opmod (default builds/)
# This script never builds, downloads or copies a compiler.
# Copyright (C) 2026 Nola Drift. GPL-3.0-or-later.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
KIT=${OPUS_KIT:-$ROOT/third_party/opus-plugin-kit}
OUT=${1:-$ROOT/builds}
mkdir -p "$OUT"
bfin-elf-gcc --version | head -1
python3 "$KIT/plugin_tool.py" build "$ROOT/source/noladrift.rooms" --out "$OUT/noladrift.rooms.opmod"
python3 "$KIT/plugin_tool.py" show "$OUT/noladrift.rooms.opmod"
cd "$OUT" && sha256sum noladrift.rooms.opmod
