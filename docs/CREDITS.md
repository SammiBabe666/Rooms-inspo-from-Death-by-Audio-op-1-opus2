# Credits

**ROOMS: the spaces between** by **Nola Drift**: concept, sound design, DSP, page art, presets.
Exclusive for Opus.

## Inspiration

The idea of several very different reverb "worlds" behind four knobs comes from the Death By Audio ROOMS pedal. No
Death By Audio code, sound, name of a mode's algorithm, artwork or branding is used; the six rooms here are original
designs and the drawings are original. ROOMS is not affiliated with or endorsed by Death By Audio.

The page drawings take their mood from "backrooms"-style liminal spaces: empty halls, fluorescent tubes, doors. They
are drawn from scratch in code.

## Platform

- **Opus** and its plugin kit by LizardMan245 (https://github.com/LizardMan245/opus), GPL-3.0. Vendored here in
  `third_party/opus-plugin-kit` at commit d7f28b0 (see `VENDORED.txt` there), without its compiler build script.
- The **OP-1** is made by Teenage Engineering. ROOMS runs on it through Opus; no Teenage Engineering code or artwork is
  used, and the device in the demo video is a plain original mock-up. Not affiliated with or endorsed by Teenage
  Engineering.

## Tools

- GNU GCC 13.3.0 and binutils 2.38 for bfin-elf; GDB 14.2's Blackfin simulator (`bfin-elf-run`). Used from a shared
  installation, not included here.
- Python 3, NumPy and Pillow (tables, media, page renderer); FFmpeg (the video); the Inter typeface (text in the
  rendered pictures only; not part of the plugin).

## Techniques (general, public knowledge)

- Figure-of-eight allpass/delay reverb tanks, as described in the audio DSP literature (for example Jon Dattorro,
  "Effect Design, Part 1", JAES 1997). ROOMS's tank, line lengths and taps are its own.
- Chamberlin state-variable filter (Hal Chamberlin, "Musical Applications of Microprocessors").
- Ring modulation, sample-and-hold decimation and bit reduction: standard techniques.

## Built with help from

Claude (Anthropic), working from Nola Drift's design brief.
