# Building ROOMS

## The compiler: shared, never part of this repository

ROOMS builds with the Blackfin toolchain the Opus plugin kit specifies: **bfin-elf GCC 13.3.0 and binutils 2.38**,
C only, no C library. This repository does **not** contain, download or build that compiler, and none of its
scripts do. The vendored kit (`third_party/opus-plugin-kit`) has had its compiler build script removed.

The reference build used the shared toolchain at `~/Documents/op1-toolchain` (Linux/aarch64 binaries), set up with:

```sh
. ~/mnt/Documents/op1-toolchain/env.sh     # sets OP1_BFIN_TOOLCHAIN, PATH, BFIN_RUN
bfin-elf-gcc --version | head -1           # bfin-elf-gcc (GCC) 13.3.0
```

If you have your own build of the kit's toolchain, point `OP1_BFIN_TOOLCHAIN` at its prefix and put its `bin/` on
`PATH`.

Other needs: Python 3.8+ (the kit's `plugin_tool.py`, the tables), and a host C compiler (gcc or clang) for tests.

## Build the .opmod

```sh
bash tools/build.sh            # -> builds/noladrift.rooms.opmod
bash tools/build.sh OUT_DIR    # or somewhere else
```

It runs `plugin_tool.py build source/noladrift.rooms --out ...` and then `plugin_tool.py show` on the result, which
prints the manifest as the core reads it, the image size, relocations and imports, and finally the SHA-256.

The kit compiles every `.c` file at the top of `source/noladrift.rooms/` with
`-mcpu=bf524-any -O2 -ffreestanding -fno-builtin -Wall -Wextra -Werror`. There is one: `rooms.c`, which
`#include`s `dsp/rooms_dsp.c`, `interface/rooms_page.c` and `presets/rooms_presets.h`, so the whole plugin is one
translation unit. It builds with no warnings.

Expected result (1.2.0, Opus 2.0 beta 4 kit): 27,196 bytes, SHA-256
`3d4831b539dca5a29cd4c8335cb77e30d4aa65d1f03ef10bf7c59b78df4895c0`, image 22,668 bytes, zero fill 1,756, 11 imports,
`core 2.21`, `cpu unmeasured`. The build is reproducible.

## Regenerate the tables

`dsp/rooms_tables.h` is generated (do not edit it by hand):

```sh
python3 tools/make_tables.py
```

It writes the tank layout and taps and every knob curve. Rebuild afterwards.

## Regenerate the media

```sh
python3 tools/make_media.py    # needs numpy, Pillow, ffmpeg and a C compiler
```

It synthesizes the source music, renders it through the plugin's own code (`tests/host/rooms_host render`), draws
each frame's page with `tools/render_page.py`, and writes `demos/rooms_demo.mp4`, `demos/score.txt`,
`visuals/rooms_concept.png`, `visuals/rooms_six_modes.png` and `visuals/screens/*.png`. Intermediate files (the
WAV, frames) stay in `build/`, which is not committed. All output is labelled as simulated.

## Releasing a new version

1. Change `version` in `source/noladrift.rooms/manifest.txt`.
2. Build, run all tests ([TESTING.md](TESTING.md)), update `builds/SHA256SUMS.txt` and [CHANGELOG.md](CHANGELOG.md).
3. Once measured on an OP-1, add `source/noladrift.rooms/cpu.txt` (`cycles N`, the worst block seen) and a
   `checked device DATE what was played` line to the manifest, as the kit's `docs/sharing.md` asks.
