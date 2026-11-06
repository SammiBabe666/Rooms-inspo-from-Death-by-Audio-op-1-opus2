# Installing ROOMS

## What you need

- An **original OP-1** (the 2011 model). ROOMS is not for the OP-1 Field.
- **Opus 2.0 beta 4** (core 2.30) installed on it. The manifest asks for **core 2.21 or later**: ROOMS calls
  `opus_instrument_now`, `opus_fx_owner` and `opus_fx_page_shown` (core 2.2) and takes its fast memory as a scratch
  lease (`fast_moves`, core 2.21). On an older core the mods list says it needs a newer core and ROOMS does not load;
  nothing else is affected.
- The file [`builds/noladrift.rooms.opmod`](../builds/noladrift.rooms.opmod). Check it if you like:

  ```sh
  sha256sum noladrift.rooms.opmod
  # 3d4831b539dca5a29cd4c8335cb77e30d4aa65d1f03ef10bf7c59b78df4895c0
  ```

## Steps

1. **Optional, recommended for a first try: developer mode.** Open Opus's menu (hold **synth + drum + tape +
   mixer**), **T1** for system settings, and switch **developer mode** on. While it is on, Opus never switches a
   plugin off for using too much CPU, so you hear what ROOMS really does. Switch it off when you are done.
2. **Disk mode:** press **shift + COM**, then **T3**, and connect the OP-1 to your computer.
3. Copy `noladrift.rooms.opmod` into the disk's **mods** folder.
4. Eject the disk, then switch the OP-1 off and on.
5. **Check it loaded:** Opus's menu, **T2** for the mods list, turn **blue** to **Rooms**. It should say "loaded".
   Push **orange** there for its details (memory, worst CPU block, version 1.1.0).
6. **Use it:** in the synth's, the drum's or the master's effect list, choose **rooms**, like a stock effect.

## Removing it

Delete `noladrift.rooms.opmod` from the **mods** folder in disk mode and restart. A sound saved with ROOMS then loads
with its effect switched off (an Opus rule); put ROOMS back and the sound has it again.

## If something goes wrong

- **"needs opus_something"** in the mods list: your Opus core is older than 2.2. Update Opus.
- **"not loaded: no room"**: not enough memory with the other plugins you have. ROOMS needs about 24 KB for itself
  and up to about 134 KB of delay memory when it runs on all three positions.
- **"switched off"** with CPU figures: Opus decided it used too much CPU for an unmeasured plugin. Please report the
  figures shown (they are the first real measurement), and use developer mode in the meantime.
- **The OP-1 crashes:** Opus leaves a plugin that crashed out at the next start. Holding **Stop** while switching on
  starts with no plugins at all, then you can delete the file in disk mode. Nothing a plugin does can touch the OP-1's
  update and recovery mode: you can always reinstall Opus (hold **COM** while switching on). After a crash, disk mode
  shows a log in the **crash** folder; please attach it to a report.

ROOMS has **not yet been tested on a real OP-1**, so a first report of how it loads and sounds is very welcome.
