#!/usr/bin/env bash
# ROOMS's compiled Blackfin code in the instruction-set simulator: its output against the PC's (byte for byte, the
# scenario in scenario.h), and its cycles per process call. Uses the shared toolchain, never a copy of it:
#   . ~/mnt/Documents/op1-toolchain/env.sh && bash tests/bfin_sim/run.sh [OUT_DIR]
# Needs a C compiler on the PC side for the reference (tests/host/rooms_host dump).
# Copyright (C) 2026 Nola Drift. GPL-3.0-or-later.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
RUN=${BFIN_RUN:-$(command -v bfin-elf-run)}
B=${1:-$ROOT/build/sim}
SDK=$ROOT/third_party/opus-plugin-kit/sdk
mkdir -p "$B"
F="-mcpu=bf524-any -O2 -ffreestanding -fno-builtin -Wall -Wextra -Werror"     # = the Opus kit's CFLAGS
M="--environment virtual --model bf524 --memory-region 0x0,0x4000000 --memory-region 0xFF800000,0x8000"
bfin-elf-gcc $F -c "$HERE/start.S" -o "$B/start.o"
for mode in dump cycles; do
    C=""; [ $mode = cycles ] && C=-DSIM_CYCLES
    bfin-elf-gcc $F -fno-common -Wno-unused-function $C -I "$SDK" -c "$HERE/bfin_runner.c" -o "$B/rooms_$mode.o"
    bfin-elf-gcc -mcpu=bf524-any -nostdlib -T "$HERE/sim.ld" "$B/start.o" "$B/rooms_$mode.o" -lgcc -o "$B/rooms_$mode.elf"
done
"$RUN" $M "$B/rooms_dump.elf" > "$B/bfin.raw"
"$RUN" $M "$B/rooms_cycles.elf" | tee "$B/cycles.txt"
cc -std=gnu11 -O2 -w -I "$SDK" "$ROOT/tests/host/rooms_host.c" -o "$B/rooms_host" -lm
"$B/rooms_host" dump > "$B/host.raw"
if cmp -s "$B/bfin.raw" "$B/host.raw"; then
    echo "PASS blackfin: the compiled plugin's output == the PC's, $(wc -c < "$B/bfin.raw") bytes"
else
    echo "FAIL blackfin: $(cmp "$B/bfin.raw" "$B/host.raw" || true)"; exit 1
fi
