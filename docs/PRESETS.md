# The twelve presets

Recall them on ROOMS's effect page with **shift + orange** (wrapping, either direction). A preset loads all eight
parameters; the caption shows `pN name` for about two seconds. After that, every knob is yours to turn, and the OS
saves what you end up with in the sound. The single source of these values is `presets/rooms_presets.h`; the host
tests check that every preset loads, stays in range, and makes sound.

Knob values below are as the page shows them (0 to 99). Tone: 16384 is flat; lower is darker, higher brighter.

| # | Name | Room | blue | green | white | orange | Tone | What it is |
|---|---|---|---|---|---|---|---|---|
| 1 | **empty hall** | room | 54 | 18 | 72 | 42 | 15000 | the default kind of hall: 55 ms pre-delay, 6.2 s decay, damped at 2.4 kHz. Start here |
| 2 | **fluorescent sleep** | wave | 12 | 36 | 78 | 54 | 12000 | a very slow (0.18 Hz) drift of 1.6 ms, mostly space, dark: humming lights in an empty office |
| 3 | **broken reception** | digit | 27 | 60 | 30 | 45 | 20000 | short 63 ms slap echoes, 58 % feedback, losing bits fast, a 1 s room: a bad phone line |
| 4 | **endless corridor** | digit | 78 | 78 | 66 | 48 | 14000 | 360 ms echoes at 75 % feedback, crushing as they go, into a 4.7 s space |
| 5 | **cathedral without walls** | room | 66 | 42 | 99 | 60 | 17000 | the largest room, a 20 s decay and 128 ms pre-delay. Pads and single notes |
| 6 | **the locked door** | gate | 60 | 12 | 48 | 51 | 16384 | a big space that shuts 145 ms after each hit: drums |
| 7 | **digital ghost** | gong | 72 | 18 | 60 | 45 | 18000 | a faint 234 Hz sine ring modulation and light aliasing on a bright metal chamber |
| 8 | **afterimage** | peak | 42 | 78 | 66 | 48 | 16384 | a 400 Hz band at Q 13 ringing into a 4.7 s space: plucks leave a glowing tone |
| 9 | **frozen chamber** | gate | 48 | 66 | 93 | 54 | 15000 | the gate's near-freeze hold with a 617 ms gate: open while you play, gone when you stop |
| 10 | **metallic dream** | gong | 27 | 72 | 72 | 45 | 16384 | an 18 Hz pulse chopping the chamber, heavy aliasing, 6.2 s decay |
| 11 | **the last room** | peak | 15 | 54 | 84 | 60 | 10000 | a low 118 Hz resonance at Q 5 into a 10.6 s dark space: a drone under everything |
| 12 | **spaces between** | wave | 42 | 66 | 90 | 66 | 18000 | a 0.7 Hz, 3 ms seasick swing, almost all space: the title track |

No preset is frozen; freeze any of them with shift + white.
