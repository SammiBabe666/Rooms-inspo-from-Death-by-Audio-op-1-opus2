# ROOMS: the spaces between

**An effect for the original OP-1, exclusive for Opus. Designed by Nola Drift.**

ROOMS is six strange spaces in one effect. Put it on the synth, the drum or the master like any stock effect, and
choose a room: a hall that keeps going, an echo that falls apart, a resonant lamp at the end of a corridor, a door
that slams shut, a seasick tape hallway, or a metal chamber full of aliasing and ring modulation. Each room has its
own line drawing on the effect page, drawn from what the sound is doing right now.

It is inspired by the idea of the Death By Audio ROOMS pedal (several very different reverb worlds on four knobs),
but the sound and the art are original work. Nothing here is copied from Death By Audio or Teenage Engineering, and
this project is not affiliated with either.

![concept](visuals/rooms_concept.png)

> **Status, honestly:** version 1.2.0 is built natively for **Opus 2.0 beta 4** with its plugin kit and the shared
> Blackfin compiler. It passes 104 checks on a PC, and its compiled Blackfin code gives byte-for-byte the same output
> as the PC build in GDB's Blackfin simulator. Version 1.0.0 was played on a real OP-1 (sounds right; trouble next to
> DX, fixed since). **1.2.0 itself has not yet been played on an OP-1 running beta 4.** The demo video and
> screenshots are simulations (the plugin's own code run on a computer). See [What is not done yet](#what-is-not-done-yet).

## Contents

- [Download and install](#download-and-install)
- [The controls](#the-controls)
- [The six rooms](#the-six-rooms)
- [The twelve presets](#the-twelve-presets)
- [CPU, memory and being a good neighbour](#cpu-memory-and-being-a-good-neighbour)
- [The demo video and pictures](#the-demo-video-and-pictures)
- [Building it yourself](#building-it-yourself)
- [Tests](#tests)
- [What is not done yet](#what-is-not-done-yet)
- [Repository layout](#repository-layout)
- [Licence and credits](#licence-and-credits)

## Download and install

You need an **original OP-1** (not the OP-1 Field) running **Opus 2.0 beta 4** (core 2.30). ROOMS asks for
**core 2.21 or later**, so a later beta works too.

1. Get [`builds/noladrift.rooms.opmod`](builds/noladrift.rooms.opmod) (27,196 bytes, version 1.2.0; its SHA-256 is in
   [`builds/SHA256SUMS.txt`](builds/SHA256SUMS.txt)).
2. On the OP-1, enter disk mode (**shift + COM**, then **T3**) and connect it to your computer.
3. Copy `noladrift.rooms.opmod` into the disk's **mods** folder, eject, and switch the OP-1 off and on.
4. Open Opus's menu (hold **synth + drum + tape + mixer**), **T2** for the mods list, and check that **Rooms** says
   "loaded".
5. Choose **rooms** in the effect list of the synth, the drum or the master, the same way you choose a stock effect.

Because no CPU figure has been measured on a device yet, Opus holds ROOMS to its budget for unmeasured plugins. The
simulator says it fits comfortably (see [CPU](#cpu-memory-and-being-a-good-neighbour)). If you want to see exactly
what it does on your OP-1 first, switch on **developer mode** in Opus's system settings while you try it.

More detail, including how to remove it and what to do if something goes wrong:
[docs/INSTALLATION.md](docs/INSTALLATION.md).

## The controls

The four encoders always do the same kind of job, whichever room you are in:

| Encoder | Name | What it does |
|---|---|---|
| **blue** | FREQ | the room's colour or frequency: damping, delay time, filter frequency, LFO speed, modulation |
| **green** | DEPTH | how much of the room's special character: pre-delay, feedback, resonance, gate hold, vibrato depth, ring/alias depth |
| **white** | TIME | how long the space rings: decay time (or, in WAVE, how much of the space you hear) |
| **orange** | DRY/FX | the mix: fully dry at the left, 50/50 in the middle, fully wet at the right |

The corner labels change with the room so you always see the real meaning and value (for example `decay 4.2s`,
`freq 338hz`, `time 180ms`).

**The shift layer** (on ROOMS's own effect page, hold **shift** and turn):

| Shift + | Does |
|---|---|
| **blue** | choose the room: room, digit, peak, gate, wave, gong (wraps around) |
| **green** | tone: darker to the left, brighter to the right, flat in the middle |
| **white** | freeze: turn clockwise to hold the space forever, anticlockwise to let it go |
| **orange** | step through the twelve presets (loads all settings, shows the preset's name for two seconds) |

**Modulation:** the OP-1's own LFO can move FREQ, DEPTH, TIME and DRY/FX, the same way it moves a stock effect's
knobs. That is the only modulation input; ROOMS does not have, or pretend to have, an expression pedal or CV input.

**Off:** when you switch the effect off, the OS's own grey "off" overlay covers the page. ROOMS draws its picture
underneath the OS's screen on purpose, so the native overlay dims it exactly like a stock effect.

Every control, label and value range: [docs/CONTROLS.md](docs/CONTROLS.md).

## The six rooms

![the six rooms](visuals/rooms_six_modes.png)

| # | Room | The idea | blue FREQ | green DEPTH | white TIME |
|---|---|---|---|---|---|
| 01 | **room** | a large, clean, slightly haunted hall | tone (damping 450 Hz to 9.5 kHz) | pre-delay 0 to 300 ms | decay 0.25 to 20 s, and the room grows with it |
| 02 | **digit** | an echo that loses bits every time it comes back, into a reverb | delay time 25 to 720 ms | feedback 0 to 95 %, and up to 7 bits lost per repeat | reverb decay |
| 03 | **peak** | a distant lamp: a resonant band-pass that sings into the space | filter frequency 60 Hz to 5 kHz | resonance (Q 0.7 to about 29) | reverb decay |
| 04 | **gate** | a big space that slams shut after each hit | tone (damping) | gate hold 40 to 900 ms (release follows) | decay 0.4 to 8 s, then a near-freeze "hold" at the top |
| 05 | **wave** | a seasick tape hallway: vibrato that drags the reverb with it | LFO speed 0.1 to 10 Hz | vibrato depth (up to 4.5 ms of swing) | how much of the space (0 = pure vibrato) |
| 06 | **gong** | a metal chamber: inharmonic combs, aliasing and ring modulation | centre = clean; right = sine ring mod 30 Hz to 2.5 kHz; left = pulse ring mod 2 to 260 Hz; further out = more aliasing and lost bits | how much of that metal you hear | reverb decay |

How each one works, step by step: [docs/ALGORITHMS.md](docs/ALGORITHMS.md). The building they share:
[docs/DSP_ARCHITECTURE.md](docs/DSP_ARCHITECTURE.md).

Changing room never clicks: the wet fades out (about 17 ms), the old space is cleared a slice at a time, and the
new room fades in (about 23 ms) while the dry signal carries on untouched.

## The twelve presets

Shift + orange steps through them. Each loads all eight settings (the four knobs, the room, tone and freeze).

| # | Name | Room | # | Name | Room |
|---|---|---|---|---|---|
| 1 | empty hall | room | 7 | digital ghost | gong |
| 2 | fluorescent sleep | wave | 8 | afterimage | peak |
| 3 | broken reception | digit | 9 | frozen chamber | gate |
| 4 | endless corridor | digit | 10 | metallic dream | gong |
| 5 | cathedral without walls | room | 11 | the last room | peak |
| 6 | the locked door | gate | 12 | spaces between | wave |

Every value and what each one is for: [docs/PRESETS.md](docs/PRESETS.md).

## CPU, memory and being a good neighbour

ROOMS was designed to sit lightly beside other plugins.

**CPU** (measured in GDB's Blackfin simulator, BF524 model, worst 64-sample block of each room's scenario):

| Room | synth / drum (mono) | master (stereo) |
|---|---|---|
| room | 37,872 cycles (6.5 %) | 39,827 (6.8 %) |
| digit | 33,532 (5.7 %) | 35,487 (6.1 %) |
| peak | 36,294 (6.2 %) | 38,240 (6.5 %) |
| gate | 35,167 (6.0 %) | 37,497 (6.4 %) |
| wave | 38,145 (6.5 %) | 44,488 (7.6 %) |
| gong | 39,844 (6.8 %) | 44,488 (7.6 %) |

Percentages are of the 580,525-cycle audio block. Every room stays under the 58,052-cycle allowance Opus gives a
plugin with no measured figure. **The simulator does not model SDRAM and cache stalls**, so the real figure on an
OP-1 will be higher; by how much is not yet known. That is why `cpu.txt` is deliberately absent until it is measured
on a device.

What keeps it light:

- The reverb tank runs at half the sample rate (22.05 kHz), where most of the work is.
- A mono slot sums its two output sides into one; only the master computes two channels.
- **Sleep:** after about a second of silence in and out (and once the tail has died to exact zero), ROOMS stops
  computing the space and passes the dry signal through for almost nothing. The first sound wakes it.
- Fixed-point integer maths throughout (the OP-1 has no floating-point unit); no libc, no allocation, no waiting.
- **The load governor (1.1.1):** ROOMS times every block with the CPU's cycle counter, as Opus does. If 4 of the last
  64 blocks cost more than 68,000 cycles (about 17 % over its allowance, before Opus's own 25 % limit), it steps leaner: half the tank's input diffusion,
  and room's early reflections fade out. If it is still too heavy, it **rests**: the wet fades out over about 20 ms,
  the dry passes untouched, and the space waits. After about three seconds of calm (blocks under 58,000 cycles) it steps
  back up and the room fades in again. So next to a heavy engine such as DX, ROOMS gives way gracefully instead of
  being switched off by Opus or pushing the whole OP-1 into audio dropouts.
- **Fewer cache misses:** on the OP-1 every 32-byte line of ordinary memory a block touches costs about 107 cycles.
  The LFOs and the ring modulator compute their sines (no 2 KB table to miss in), the vibrato line is 1 KB instead
  of 4 KB, and one block's working arrays sit in fast memory instead of on the audio stack.
- **Behind the OS's own effects:** they leave a small constant on silence. ROOMS follows and removes that offset at
  its input (1.2.0), so it still falls asleep there instead of computing a silent room forever.

**Memory** per instance:

| | synth / drum | master |
|---|---|---|
| state | about 340 bytes | about 340 bytes |
| delay memory ("bulk") | 66,560 bytes | 67,584 bytes |

The OS's synth and drum slots share one bulk area, so ROOMS on all three positions takes about 134 KB of delay
memory. Its **1.5 KB of fast memory** is a scratch lease for one block's working arrays (beta 4's `fast_moves`), so
the core may move or lend it between blocks and nothing is taken for good; if the core gives none, ROOMS uses
ordinary memory instead. The plugin image itself is 22,668 bytes (plus 1,756 bytes of zeroed data), with 11 imports
from the core and nothing else.

**Neighbourliness:** ROOMS touches nothing outside its own effect: no OS patches, no global hooks beyond drawing its
own page, no settings files. Its shift layer only acts on its own effect page.

## The demo video and pictures

- [`demos/rooms_demo.mp4`](demos/rooms_demo.mp4): 52 seconds, 1920 x 1080, real audio, walking through all six
  rooms with the knobs turning. Opening and closing cards say "exclusive for Opus".
- [`demos/rooms_tour.mp4`](demos/rooms_tour.mp4): the "welcome to Opus" tour, about 3 minutes: the page graphics,
  two sound examples for each room, freeze, tone, all twelve presets and the native off state (`tools/make_tour.py`).
- [`visuals/rooms_concept.png`](visuals/rooms_concept.png): the concept image.
- [`visuals/rooms_six_modes.png`](visuals/rooms_six_modes.png): all six rooms' pages side by side.
- [`visuals/screens/`](visuals/screens/): each room's page, plus a simulation of the "off" state.

**These are simulations, and labelled as such in the video.** The sound is the plugin's own C code processing
synthesized music on a computer (the same code is bit-identical to the Blackfin build in the simulator). The page is
the plugin's own drawing code, rendered by a stand-in for the OP-1's screen: lines are the plugin's, but the corner
text is set in Inter, not the OP-1's font, and the device around it is a plain original mock-up. Nothing was
captured from an OP-1.

`python3 tools/make_media.py` rebuilds all of them from source.

## Building it yourself

ROOMS builds with the **shared** Blackfin toolchain (bfin-elf GCC 13.3.0, binutils 2.38) that the Opus plugin kit
specifies. This repository does not contain, download or build a compiler.

```sh
. ~/mnt/Documents/op1-toolchain/env.sh     # or point OP1_BFIN_TOOLCHAIN at your own copy of the kit's toolchain
bash tools/build.sh                        # -> builds/noladrift.rooms.opmod, then prints what the core will see
```

It uses the **Opus 2.0 beta 4** plugin kit vendored in `third_party/opus-plugin-kit` (see its `VENDORED.txt`). The
build is reproducible: two builds of the same sources give the same 27,196-byte file with SHA-256
`3d4831b539dca5a29cd4c8335cb77e30d4aa65d1f03ef10bf7c59b78df4895c0`.

Full steps, including the tables generator and the media: [docs/BUILD_INSTRUCTIONS.md](docs/BUILD_INSTRUCTIONS.md).

## Tests

| Test | Where it ran | Result |
|---|---|---|
| 104 host checks: silence, tails to exact zero, distinct rooms, 324 extreme settings, clicks, freeze, gate, stereo, shift layer, presets, page bounds, sleep (also behind a DC offset), moving fast memory, the load governor | PC, with AddressSanitizer and UBSan | **104 passed, 0 failed** |
| Compiled Blackfin output vs the PC's, 30-step scenario | GDB Blackfin simulator | **identical, 860,160 bytes** |
| CPU per room and slot | GDB Blackfin simulator | 33,532 to 44,488 cycles worst block (allowance 58,052) |
| Build and `plugin_tool.py show` | shared toolchain | beta 4 kit: builds, manifest core 2.21, 11 imports; two builds identical |
| Loading and playing on an OP-1 (1.0.0) | Sammi's OP-1 | sounds right; one problem next to the DX engine, fixed in 1.1.1 |
| Loading and playing 1.2.0 on Opus 2.0 beta 4 | not done yet | **not tested on hardware** |

Logs are in [`tests/results/`](tests/results/). How to run each one: [docs/TESTING.md](docs/TESTING.md).

## What is not done yet

- **No hardware test of 1.2.0 on beta 4.** 1.0.0 played on an OP-1; 1.1.1 and 1.2.0 have not been loaded on one yet,
  and the DX case in particular needs listening to.
- **CPU on the device is unmeasured.** The simulator figures leave out memory stalls; `cpu.txt` waits for a real
  measurement.
- **The pictures are approximations of the OP-1's screen.** The line art is the plugin's own; the fonts, colours and
  the dimming of the "off" overlay are drawn by a stand-in renderer.
- **Synth and drum share delay memory** (an Opus rule). Switching instruments while a long tail rings may carry a
  moment of the other's tail across; this has not been heard on a device.
- **No expression pedal or CV.** The OP-1 has neither for effects; the OP-1's LFO is the modulation source.
- **Freeze, tone and preset are on the shift layer only.** Opus gives an effect four encoders; the extra controls
  live under shift on ROOMS's own page.

## Repository layout

```
source/noladrift.rooms/   the plugin: manifest.txt and rooms.c (Opus glue: effect type, page text, shift layer)
dsp/                      the sound: rooms_dsp.c/.h and the generated rooms_tables.h
interface/                the page art: rooms_page.c/.h (six line drawings)
presets/                  the twelve presets (rooms_presets.h)
builds/                   the built .opmod and its SHA-256
tests/host/               PC test harness (104 checks, render and dump modes)
tests/bfin_sim/           Blackfin simulator: bit-exactness and cycle counts
tests/results/            logs of the last runs
tools/                    build.sh, make_tables.py, render_page.py, make_media.py
demos/  visuals/          the simulated demo video, concept image, six-room sheet, screenshots
docs/                     installation, controls, algorithms, DSP architecture, presets, build, testing,
                          changelog, credits
third_party/              the Opus plugin kit (GPL-3.0), vendored without its compiler build script
```

## Licence and credits

ROOMS is free software under the **GNU General Public License v3.0 or later** ([LICENSE](LICENSE)), as the Opus
plugin kit it builds with. Design and code by Nola Drift. See [docs/CREDITS.md](docs/CREDITS.md) for the tools and
references, and [docs/CHANGELOG.md](docs/CHANGELOG.md) for the history.

## Compliance

Self-audited for intellectual property, licensing and trademark issues on 14 December 2026: see [COMPLIANCE_AUDIT.md](COMPLIANCE_AUDIT.md).
