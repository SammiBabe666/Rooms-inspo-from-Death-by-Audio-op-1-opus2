# ROOMS controls

ROOMS is an Opus **effect type**. Each of the synth, the drum and the master can run it, each with its own settings,
saved with the sound like a stock effect's.

## The four encoders

Each encoder turns its parameter 0 to 32767 in 32 detents. The corner of the page shows what it means in the
current room, in the encoder's colour, with its real value.

| Encoder | Parameter | room | digit | peak | gate | wave | gong |
|---|---|---|---|---|---|---|---|
| **blue** FREQ | 0 | `tone` 450 Hz to 9.5 kHz (damping) | `time` 25 to 720 ms | `freq` 60 Hz to 5 kHz | `tone` 450 Hz to 9.5 kHz | `speed` 0.10 to 10 Hz | `mod`: `0` at centre, `+30hz` to `+2.5k` (sine ring) to the right, `-2hz` to `-260hz` (pulse ring) to the left |
| **green** DEPTH | 1 | `predelay` 0 to 300 ms | `feedback` 0 to 95 | `resonance` 0 to 99 | `gate` hold 40 to 900 ms | `depth` 0 to 99 | `alias/ring` 0 to 99 |
| **white** TIME | 2 | `decay` 0.2 to 20 s | `reverb` decay | `reverb` decay | `time` 0 to 99, then `hold` | `space` 0 to 99 | `reverb` decay |
| **orange** DRY/FX | 3 | `dry/fx` 0 to 99 | same | same | same | same | same |

**DRY/FX** law: from the left to the middle the dry stays at full level while the wet rises to full; from the middle
to the right the dry falls to nothing while the wet stays full. In the middle both are at full level.

Every knob is smoothed (about 11 ms) and every gain is ramped sample by sample, so turning any knob, at any speed,
does not click. Delay times glide rather than jump.

## The shift layer

On ROOMS's own effect page, hold **shift** and turn:

| Shift + | Parameter | Does |
|---|---|---|
| **blue** | 4, MODE | the next or previous room, wrapping: room, digit, peak, gate, wave, gong |
| **green** | 5, TONE | the wet's tilt, 1024 a detent: darker to the left, brighter to the right; 16384 (the middle) is flat |
| **white** | 6, FREEZE | clockwise freezes, anticlockwise releases |
| **orange** | 7, preset | the next or previous of the twelve presets, wrapping; loads all eight parameters |

These declared shift uses are listed in the manifest (`uses blue_turn shift modal "choose the room"` and so on), so
Opus knows about them. Parameters 4 to 7 have a step of 0: plain encoder turns and the OP-1's LFO never move them.

**Freeze** glides in over a few tens of milliseconds: the space stops hearing new sound and keeps what it holds, decaying
almost not at all, undamped. In digit, the echo's feedback also rises to hold the repeats. Release, and the space
decays naturally again. The page shows a small sealed box beside the floor plan and the caption says `frozen`.

**Choosing a room** fades the wet out (about 17 ms), clears the old room's memory a slice at a time (the dry carries
on), and fades the new room in (about 23 ms).

## The page

- **Corners:** the four labels and values above, in the encoders' colours (drawn by the OS).
- **Top strip:** a floor plan of six squares, the current room's filled.
- **Middle:** the current room's line drawing, alive with the sound: see the six-room sheet in
  [`visuals/rooms_six_modes.png`](../visuals/rooms_six_modes.png).
- **Caption** (blue, under the picture): the room's number and name (`01 room`), plus `frozen` when frozen. Right
  after a preset is recalled, `pN name` (for example `p6 the locked door`) for about two seconds.
- **Off:** the picture is drawn under the OS's screen (`opus_on_frame_under`), so when the effect is switched off the
  OS's own grey "off" overlay dims it, exactly like a stock effect's page.

## Modulation

The OP-1's LFO can be pointed at an effect's parameters; ROOMS's FREQ, DEPTH, TIME and DRY/FX respond to it like any
encoder turn (with the same smoothing). Pointing it at gong's FREQ, for example, sweeps through clean, ring and
aliasing. There is no expression pedal or CV input on an OP-1 effect, and ROOMS does not claim one.
