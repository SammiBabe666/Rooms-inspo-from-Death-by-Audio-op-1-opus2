# Changelog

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
