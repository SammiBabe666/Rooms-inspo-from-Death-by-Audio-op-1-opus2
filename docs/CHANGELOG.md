# Changelog

## 1.1.1 (2026-11-04, held locally until Opus 4.0 beta)

- **Fixed: only the dry sound came through in 1.1.0.** The load governor stepped down at 46,000 cycles in 3 of 16
  blocks, which the OP-1's real memory costs reach in ordinary use, so the room rested (dry only) almost all the
  time. It now steps down only at 68,000 cycles in 4 of the last 64 blocks, just short of where Opus itself would
  switch the plugin off (72,565 in 8 of 64), and comes back after 3 s under 58,000.
- The caption shows `cpu: lean` or `cpu: resting` while the governor has stepped down.
- New host check: an ordinary busy OP-1 (52,000 cycles a block, peaks of 66,000) keeps the full room (103 checks).

## 1.1.0 (2026-11-04): a better neighbour under heavy load

After the first hardware test (sounds right, but trouble next to the DX engine), ROOMS assumes the worst load:

- **Load governor:** ROOMS times each block with the CPU's cycle counter. When it runs heavy (3 of 16 blocks over
  46,000 cycles) it steps leaner (half the tank's input diffusion, room's early reflections faded out); still heavy,
  it rests (the wet fades out, the dry passes untouched) instead of being switched off by Opus or causing dropouts.
  After about 6 s of calm it comes back and fades in.
- **Fewer cache misses on the device:** sines are computed (the 2 KB sine table is gone), the vibrato line is 1 KB
  instead of 4 KB, one block's working arrays moved off the audio stack into 1.5 KB of fast memory (ordinary memory if
  none is left).
- Delay memory down from 69,632 / 73,728 to 66,560 / 67,584 bytes (mono / master).
- 4 new host checks for the governor (102 in all); the Blackfin build is still byte-for-byte the PC's.
- The sound at normal load is unchanged apart from the LFO and ring modulator sines, now within 0.1 % of the old
  table's.

## 1.0.0 (2026-11-03)

First release. **Not yet tested on an OP-1.**

- Six rooms: room, digit, peak, gate, wave, gong, sharing one half-rate figure-of-eight tank.
- Four encoders: FREQ, DEPTH, TIME, DRY/FX, with per-room labels and real values on the page.
- Shift layer on ROOMS's page: choose the room, tone, freeze, presets.
- Twelve presets.
- Six original line drawings on the effect page, drawn under the OS's screen so the native "off" overlay dims them.
- Click-free knob, room, freeze and preset changes; tails that end in exact silence.
- Light on CPU: 31k to 43k cycles a block in the simulator, sleep when silent, no fast memory.
- Host tests (98 checks), Blackfin simulator bit-exactness and cycle counts.
- Simulated demo video, concept image, six-room sheet and screenshots.

### Made along the way (before 1.0.0, not released)

- Digit's echo could sustain a small DC offset when crushed; fixed with a DC blocker and crushing toward zero.
- Tails could stick at a level of 1 to 3; fixed with one-pole steps that always reach their target.
- Gate and gong sounded too alike (correlation 0.83); gong gained its inharmonic combs and a smaller size (now 0.73).
- Clicks found by the tests and removed: early reflections, wave's depth and blend, peak's sweep, the tank's swing.
- CPU cut from about 55k to 31k-43k cycles: half-rate stage split from the tank, four taps instead of seven, the LFO
  every 8 samples, Blackfin saturating builtins, mono slots computing one channel, a skipped flat tilt, sleep.
