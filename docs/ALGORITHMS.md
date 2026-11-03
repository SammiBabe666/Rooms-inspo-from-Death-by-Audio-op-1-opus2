# The six algorithms

All six rooms share one building (the tank, see [DSP_ARCHITECTURE.md](DSP_ARCHITECTURE.md)) and differ in what
happens before it, beside it and after it, and in the tank's own settings. Each was tuned so the six really sound
different: the host tests check that no two rooms' outputs on the same material correlate above 0.8.

Notation: FREQ, DEPTH, TIME are the blue, green and white knobs, 0 to 1 here. Rates are 44.1 kHz ("full rate") or
22.05 kHz ("half rate", where the tank runs). Every number below is from `dsp/rooms_dsp.c` (`coeffs()` and the
block) and `tools/make_tables.py`.

## 01 room: a large, clean, slightly haunted hall

1. **Pre-delay** on the half-rate delay line: 0 to 300 ms from DEPTH, interpolated and gliding (1/16 of a sample a
   sample), so moving it never zips or clicks.
2. **Early reflections:** four taps after the pre-delay, at irregular spacings (x1.0, x1.8, x2.8, x4.2 of a step),
   with alternating signs and falling gains (0.8, -0.62, 0.48, -0.36). The step is 2 to 20 ms and grows with the
   room. They are heard beside the tank, not fed into it.
3. **The tank**, with strong input diffusion (0.75, 0.62), modulated allpasses swinging 4 samples at 0.7 Hz (the
   slight "haunted" drift), TIME setting both the decay (0.25 to 20 s RT60) and the **size**: the main delays' read
   points run from 35 % to 100 % of their length, so a long decay is also a big room.
4. FREQ is the **damping** inside the loop, a one-pole low-pass from 450 Hz to 9.5 kHz.

## 02 digit: a broken, digital echo into a reverb

1. A **feedback delay**, 25 to 720 ms (FREQ, exponential), at the half rate, interpolated; a new time glides in at a
   quarter sample a sample (a tape-like pitch bend, no clicks).
2. In the loop: a **DC blocker**, then the repeat is **bit-crushed toward zero**: DEPTH removes up to 7 low bits.
   Truncating toward zero (not down) means quiet repeats fall to silence instead of sticking at a DC offset.
3. DEPTH also sets the **feedback**, 0 to 0.95. More feedback, more crushing: each repeat is coarser than the last.
4. Each repeat is heard directly **and** feeds the tank (fixed damping, size 0.8, light diffusion), with TIME as the
   tank's decay. Short TIME gives dry digital echoes; long TIME smears them into a broken cloud.

## 03 peak: a resonant lamp at the end of the corridor

1. At the full rate, a **Chamberlin state-variable band-pass** filter: FREQ sets 60 Hz to 5 kHz, DEPTH the resonance
   from Q 0.7 to about 29. The coefficients are interpolated **sample by sample** across each block, so sweeping it
   (by hand or with the LFO) is smooth even at high resonance. A gain compensation turns the band down as the
   resonance rises, so high-Q settings are not much louder than low ones.
2. The band feeds the tank (size 0.9, swing 6 samples, TIME the decay) and is also heard **directly** at about 0.8,
   so you hear the ringing filter and its glow.
3. With high resonance and long decay, a single pluck becomes a sustained tone in the space; sweeping FREQ draws
   it through the room.

## 04 gate: a big space that slams shut

1. The tank, large and dense (diffusion 0.78 / 0.70), damping from FREQ like room.
2. TIME is the decay: 0.4 to 8 s over the first 85 % of the knob, then onward to a **near-freeze hold** (loop gain
   0.9985), shown as `hold`.
3. A **gate** on the wet, keyed by the dry input's envelope (peak follower, threshold about -30 dBFS): a hit opens it
   in about 0.7 ms, it holds for 40 to 900 ms after the input falls below the threshold (DEPTH), then shuts with a
   release of 1.5 to 200 ms (also DEPTH, longer with longer holds).
4. The result is the 80s gated sound at short DEPTH, and an "open while playing, silent when you stop" space at long
   DEPTH and TIME on hold.

## 05 wave: a seasick tape hallway

1. At the full rate, a **vibrato**: a 2,048-sample line read about 5 ms back, swung by a sine LFO. FREQ is the speed
   (0.1 to 10 Hz), DEPTH the swing (up to 200 samples, about 4.5 ms). On the master, the right channel's LFO is a
   quarter cycle behind the left's, so the wobble moves across the stereo field.
2. The vibrato feeds the tank (the biggest size, damped to about 2 kHz), and the tank's own modulated allpasses follow a
   **linked LFO** at half the vibrato's speed, their swing growing from 4 to 24 samples with DEPTH: the whole hall
   bends with the note.
3. TIME is mainly a **blend**: at 0 you hear only the vibrato, at the top only its space. TIME also sets the tank's
   decay, so more space is also a longer space.
4. Depth changes are slewed and the blend ramped, so moving either is smooth.

## 06 gong: a metal chamber

1. Two short **inharmonic feedback combs** (67 and 101 half-rate samples, gains +0.52 and -0.42) before a small,
   very diffuse tank (0.78 / 0.72 everywhere, no modulation, almost no damping): a bright, metallic ring.
2. FREQ is bipolar around the centre:
   - centre: clean;
   - to the right: a **sine ring modulator**, 30 Hz to 2.5 kHz the further you go;
   - to the left: a **pulse ring modulator** (a clipped sine, a hard on/off), 2 to 260 Hz;
   - either way, further from the centre also **aliases**: sample-and-hold down to 1/25 of the rate, and up to 7
     bits lost.
3. DEPTH blends from the clean chamber to the fully mangled one. TIME is the decay.
4. Pointing the OP-1's LFO at FREQ sweeps through clean, ring and aliasing.

## Shared by all rooms

- **Tone** (shift + green): a one-pole split near 1.4 kHz on the wet, the highs times 0 to 2. Skipped entirely while
  flat.
- **Freeze** (shift + white): the tank's decay rises to 0.998 and its damping opens fully, its input is muted; digit's
  feedback also rises to 0.98. Glides in and out.
- **Mix and output:** dry and wet gains ramped sample by sample, then a soft knee above -2.5 dBFS so a big build-up
  rounds off instead of clipping hard.
- **Tails end in true silence:** every loop multiplies with truncation toward zero, and the damping one-poles always
  step at least one unit, so a tail always reaches exactly 0 (tested: about 6 s from the defaults) instead of hissing
  at the least significant bit forever.
