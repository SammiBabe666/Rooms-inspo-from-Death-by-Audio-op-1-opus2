# noladrift.rooms: ROOMS, the spaces between

An Opus effect type (`rooms`) for the original OP-1's synth, drum and master, by Nola Drift. Exclusive for Opus.
Six rooms (room, digit, peak, gate, wave, gong) on four encoders: blue FREQ, green DEPTH, white TIME, orange DRY/FX.
On its effect page with shift: blue the room, green tone, white freeze, orange the twelve presets.

- Built for Opus 2.0 beta 4; needs core 2.21 or later. 1.5 KB of fast memory as a scratch lease; 66,560 bytes of delay memory mono, 67,584 on the master.
- CPU: 31k to 43k cycles a block in the Blackfin simulator, not yet measured on a device (no `cpu.txt`).
- **Not yet tested on an OP-1.**

Everything else (controls, the rooms, presets, building, tests): the repository's [README](../../README.md) and
[docs](../../docs/).
