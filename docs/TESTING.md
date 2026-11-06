# Testing ROOMS

Three levels of testing were performed. A fourth, on a real OP-1, has **not** been performed yet. Logs of the last
runs are in [`tests/results/`](../tests/results/).

## 1. Host tests (PC): 104 checks, all passed

`tests/host/rooms_host.c` compiles the plugin's own source (`rooms.c` with its DSP, page and presets) on a PC against
the kit's real `opus_plugin.h`, standing in for the core's calls, and checks:

| Area | What is checked |
|---|---|
| registration | the type registers as `rooms`; every default inside its limits; parameters 4-7 cannot be moved by encoders or the LFO |
| memory | `need()` asks what the docs say; with no bulk memory the sound passes through untouched |
| silence | silence in gives exactly zero out, in every room |
| wet | every room's wet is actually heard |
| tails | after 2 s of plucks, every room's tail reaches exact zero (about 6 s at the defaults; gate is gated) |
| distinctness | the six rooms' outputs on the same material, pairwise correlation below 0.8 |
| extremes | 324 combinations of extreme settings: stable, no runaway, not stuck clipped |
| freeze | a frozen room still sounds 8 s after the input and plays while frozen; released, it dies to silence |
| gate | a short gate cuts the tail to silence after the hit; TIME at the top is the near-freeze loop gain |
| clicks | 36 knob jumps and room changes: the largest sample step during the change against the sound's own largest step (limit 1.5x + 64; worst 1.51x, inside the +64 margin) |
| stereo | the master's left and right are decorrelated (0.79) |
| shift layer | room wraps, tone steps and clamps, freeze on/off, presets wrap and load all eight values |
| presets | all twelve are inside the limits and play |
| page | 972 frames: everything inside the page's y 2..146 (drawn within x 96..224), only the core's colour ids, at most 217 primitives a frame (limit 400) |
| sleep | asleep after its tail and a second of silence; the first sound wakes it |
| load governor | told its blocks are too heavy, it steps leaner, then rests dry only (exactly the dry signal), with no click; told it is calm, the full room comes back |

Run (with AddressSanitizer and UndefinedBehaviorSanitizer, as recorded):

```sh
gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra \
    -Wno-unused-function -I third_party/opus-plugin-kit/sdk -o build/rooms_host tests/host/rooms_host.c -lm
./build/rooms_host test        # prints ok/FAIL lines, then "PASS: 104 checks, 0 failed"; exits 1 on any FAIL
```

Result: [`tests/results/host_tests.txt`](../tests/results/host_tests.txt).

## 2. Blackfin simulator: bit-exact, and cycle counts

`tests/bfin_sim/` builds the same DSP with the shared compiler and the kit's exact flags, runs it in GDB's Blackfin
instruction-set simulator (`bfin-elf-run`, BF524 model), and compares its output byte for byte with the PC build on a
30-step scenario that visits every room on mono and stereo with knob sweeps, freeze and mode changes.

```sh
. ~/mnt/Documents/op1-toolchain/env.sh
bash tests/bfin_sim/run.sh     # PASS blackfin: the compiled plugin's output == the PC's, 860160 bytes
bash tests/bfin_sim/prof.sh    # cycles per stage
```

Results: [`bfin_sim.txt`](../tests/results/bfin_sim.txt), [`bfin_profile.txt`](../tests/results/bfin_profile.txt).
Worst 64-sample block (1.1.0): 31,781 to 38,347 cycles on a mono slot, 33,736 to 43,018 on the master; 42,313 across a
room change; `init` 240 cycles. The byte-for-byte run builds without the load governor (`ROOMS_NO_GOVERNOR`), because
the PC has no cycle counter to match the simulator's.

**Limits of this test:** the simulator counts instructions and core stalls, but does not model the OP-1's SDRAM or
cache, so real cycle counts will be higher. It also cannot test the OS: loading, the page, the shift layer, saving.

## 3. Build check

`bash tools/build.sh` builds the `.opmod` with the shared compiler (no warnings under `-Werror`) and reads it back
with `plugin_tool.py show`: manifest, 22,668-byte image, 11 imports, `core 2.21`, built with the vendored Opus 2.0 beta 4 kit.
Two builds give the same SHA-256 (`3d4831b539dca5a29cd4c8335cb77e30d4aa65d1f03ef10bf7c59b78df4895c0`). Results: [`build.txt`](../tests/results/build.txt), [`show.txt`](../tests/results/show.txt).

## 4. On an OP-1: not done

1.0.0 was played on Sammi's OP-1 (sounded right; trouble next to DX, addressed in 1.1.x). **1.2.0 has not been
loaded on an OP-1 running Opus 2.0 beta 4.** Next to the list below, play it beside DX, and measure a `cpu.txt`
with developer mode. Before calling it released, follow the kit's `docs/sharing.md` checklist:

- [ ] Loads ("loaded" in the mods list) with developer mode off and on.
- [ ] Each room sounds as described on the synth, the drum and the master.
- [ ] The page draws correctly, and the OS's "off" overlay dims it when the effect is switched off.
- [ ] The shift layer works on ROOMS's page and nowhere else.
- [ ] Survives switching sounds and presets, saving, tape recording, disk mode, power cycles, settings at extremes.
- [ ] Loads beside the starter pack and other common plugins.
- [ ] Worst block measured (mods list, orange) in the heaviest case, written to `cpu.txt`.
- [ ] A `checked device DATE ...` line added to the manifest.
