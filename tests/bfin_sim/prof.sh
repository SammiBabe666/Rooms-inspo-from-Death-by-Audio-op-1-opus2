#!/usr/bin/env bash
# Where ROOMS's audio time goes, stage by stage, in the simulator (the shared toolchain: . ~/mnt/Documents/op1-toolchain/env.sh).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd); B=${1:-$ROOT/build/sim}; mkdir -p "$B"
F="-mcpu=bf524-any -O2 -ffreestanding -fno-builtin -Wall -Wextra -Werror -Wno-unused-function"
bfin-elf-gcc $F -c "$HERE/start.S" -o "$B/start.o"
bfin-elf-gcc $F -fno-common -I "$ROOT/third_party/opus-plugin-kit/sdk" -c "$HERE/prof.c" -o "$B/prof.o"
bfin-elf-gcc -mcpu=bf524-any -nostdlib -T "$HERE/sim.ld" "$B/start.o" "$B/prof.o" -lgcc -o "$B/prof.elf"
"${BFIN_RUN:-bfin-elf-run}" --environment virtual --model bf524 --memory-region 0x0,0x4000000 --memory-region 0xFF800000,0x8000 "$B/prof.elf"
