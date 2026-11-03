#!/usr/bin/env python3
"""make_tour.py: "Welcome to Opus", a longer tour of ROOMS: the welcome, the page graphics, two sound examples for
each of the six rooms, freeze and tone, all twelve presets, the native off state, and the closing card.

    python3 tools/make_tour.py            # -> demos/rooms_tour.mp4 (and demos/tour_score.txt)

Made exactly like tools/make_media.py (which it reuses): music synthesized here, played through the plugin's own
code (tests/host/rooms_host render: rooms.c with its DSP, page and presets, the files the .opmod is built from), the
page drawn from the plugin's own drawing commands by tools/render_page.py, in a plain original device mock-up.

SIMULATED: rendered on a computer, not captured from an OP-1; every frame says so. The "off" section draws the OS's
off overlay with a stand-in (render_page.py), with the effect's mix at dry, as the OP-1 passes the dry sound when an
effect is off. Copyright (C) 2026 Nola Drift. GPL-3.0-or-later.
"""
import math
import os
import subprocess
import sys
from multiprocessing import Pool

import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import render_page as rp  # noqa: E402
import make_media as mm   # noqa: E402

FS, FPS, VW, VH = mm.FS, mm.FPS, mm.VW, mm.VH
BUILD = os.path.join(ROOT, 'build', 'tour')
BG = mm.BG
note, hz = mm.note, mm.hz
BEAT = 60 / 96

# ------------------------------------------------------------------ the running order
# (start, end, title, subtitle, example line)
WELCOME = 7.0
SHOW = (7.0, 19.0)
ROOMS0, RLEN = 19.0, 16.0                      # six rooms, two examples of 8 s each
FREEZE = (115.0, 125.0)
TONE = (125.0, 131.0)
PRESETS0, PLEN = 131.0, 2.6                    # twelve presets
OFF = (162.2, 169.0)
CLOSE = 169.0
TOTAL = 176.0

NAMES = mm.NAMES
WORLD = mm.WORLD
EXAMPLES = [
    ('piano notes in a hall that keeps growing (white: decay)', 'a drum loop, the pre-delay pushing the walls away (green)'),
    ('staccato notes, the echoes crumbling as feedback rises (green)', 'a lead line while the echo time glides (blue)'),
    ('a saw chord with the resonant lamp swept (blue)', 'drums through a high-resonance band'),
    ('drums: a big space slammed shut after every hit', 'pads with the gate held open, TIME up to "hold"'),
    ('a slow pad: the whole hallway bends with the vibrato', 'quick notes with a faster, deeper wobble'),
    ('a bell melody, from the clean chamber into sine ring modulation', 'drums through the pulse ring and aliasing'),
]
PRESET_NAMES = ['empty hall', 'fluorescent sleep', 'broken reception', 'endless corridor', 'cathedral without walls',
                'the locked door', 'digital ghost', 'afterimage', 'frozen chamber', 'metallic dream', 'the last room',
                'spaces between']


def segments():
    """[(t0, t1, title, subtitle, example)] for the overlay"""
    s = [(SHOW[0], SHOW[1], 'six rooms, one building', 'the page draws each room from the sound itself', '')]
    for m in range(6):
        t0 = ROOMS0 + m * RLEN
        for e in range(2):
            s.append((t0 + e * 8, t0 + (e + 1) * 8, f'0{m + 1}  {NAMES[m]}', WORLD[NAMES[m]],
                      f'example {e + 1}: {EXAMPLES[m][e]}'))
    s.append((FREEZE[0], FREEZE[1], 'freeze', 'shift + white: the space holds what it has, new notes pass over it', ''))
    s.append((TONE[0], TONE[1], 'tone', 'shift + green: darker or brighter, the space only', ''))
    s.append((PRESETS0, PRESETS0 + 12 * PLEN, 'twelve presets', 'shift + orange: one turn, a new room', ''))
    s.append((OFF[0], OFF[1], 'off', "the OS's own grey overlay dims the page, like any stock effect", ''))
    return s


SEGS = segments()

# ------------------------------------------------------------------ the music
rng = np.random.default_rng(11)


def place(buf, t, y, pan=0.0, t0=0.0):
    mm.place(buf, t - t0, y, pan)


def drums(buf, t0, t1, base, amp=1.0, hats=True):
    t, k = t0, 0
    while t < t1 - 0.05:
        if k % 4 == 0:
            place(buf, t, note(0, 0.5, 'kick', 0.5 * amp), t0=base)
        if k % 8 == 4:
            place(buf, t, note(0, 0.4, 'snare', 0.42 * amp), t0=base)
        if hats and k % 2 == 1:
            place(buf, t, note(0, 0.08, 'hat', 0.2 * amp), pan=0.3, t0=base)
        t += BEAT / 2
        k += 1


MEL = [57, 60, 64, 67, 64, 60, 62, 65, 69, 65, 62, 59]


def plucks(buf, t0, t1, base, step=1.0, octave=0, dur=1.4, amp=0.3, every=1):
    t, k = t0, 0
    while t < t1 - 0.3:
        place(buf, t, note(hz(MEL[(k * every) % 12] + octave), dur, 'pluck', amp), pan=0.25 * math.sin(k * 1.7), t0=base)
        t += BEAT * step
        k += 1


def chord(buf, t, notes, dur, kind, amp, base):
    for i, m in enumerate(notes):
        place(buf, t, note(hz(m), dur, kind, amp), pan=(i - 1.5) * 0.15, t0=base)


def part(t0, t1, fill, level=0.8):
    """one stretch of music, normalized on its own so every example is heard"""
    buf = np.zeros((int((t1 - t0) * FS) + 1, 2))
    fill(buf, t0)
    p = np.max(np.abs(buf))
    return buf / p * level if p > 0 else buf


def music():
    out = np.zeros((int(TOTAL * FS), 2))

    def put(t0, t1, fill, level=0.8):
        b = part(t0, t1, fill, level)
        i = int(t0 * FS)
        j = min(len(out), i + len(b))
        out[i:j] += b[:j - i]

    # welcome: a soft pad and a few notes
    def welcome(b, base):
        chord(b, 0.4, (45, 52, 57, 64), 6.0, 'pad', 0.1, base)
        for i, m in enumerate((64, 67, 69, 72)):
            place(b, 2.0 + i * 0.9, note(hz(m), 2.0, 'pluck', 0.22), pan=0.3 * (i - 1.5), t0=base)
    put(0, WELCOME, welcome, 0.6)
    # the show: a steady arpeggio while the rooms change every 2 s
    put(SHOW[0], SHOW[1], lambda b, base: (plucks(b, SHOW[0], SHOW[1], base, 0.5, 12, 0.6, 0.26),
                                           chord(b, SHOW[0], (45, 52), 12, 'pad', 0.08, base)), 0.7)
    # the rooms, two examples each
    for m in range(6):
        a0 = ROOMS0 + m * RLEN
        b0 = a0 + 8
        if m == 0:
            put(a0, b0, lambda b, base: plucks(b, base, b0 - 1.2, base, 1.0, 0, 1.6, 0.32))
            put(b0, b0 + 8, lambda b, base: drums(b, base, base + 7.6, base))
        elif m == 1:
            put(a0, b0, lambda b, base: plucks(b, base, b0 - 1.5, base, 1.5, 12, 0.22, 0.3, 5))
            def lead(b, base):
                for i, m_ in enumerate((69, 72, 74, 76, 74, 72)):
                    place(b, base + i * 1.0, note(hz(m_), 0.7, 'saw', 0.12), t0=base)
            put(b0, b0 + 8, lead, 0.4)
        elif m == 2:
            put(a0, b0, lambda b, base: chord(b, base + 0.1, (45, 52, 57, 60), 7.4, 'saw', 0.07, base))
            put(b0, b0 + 8, lambda b, base: drums(b, base, base + 7.4, base), 1.0)
        elif m == 3:
            put(a0, b0, lambda b, base: drums(b, base, base + 7.6, base, hats=False), 1.0)
            def pads(b, base):
                for i in range(3):
                    chord(b, base + i * 2.4, (50 + i * 2, 57 + i * 2, 62 + i * 2), 1.2, 'pad', 0.12, base)
            put(b0, b0 + 8, pads)
        elif m == 4:
            put(a0, b0, lambda b, base: chord(b, base + 0.1, (57, 64, 69), 7.4, 'pad', 0.14, base))
            put(b0, b0 + 8, lambda b, base: plucks(b, base, base + 7.6, base, 0.5, 12, 0.5, 0.28, 3))
        else:
            def bells(b, base):
                for i, m_ in enumerate((69, 76, 72, 79, 74, 67)):
                    place(b, base + i * 1.2, note(hz(m_), 2.2, 'bell', 0.25), t0=base)
            put(a0, b0, bells)
            put(b0, b0 + 8, lambda b, base: drums(b, base, base + 7.6, base), 1.0)
    # freeze: a chord, frozen at 118.5, then plucks played over the held space
    def frz(b, base):
        chord(b, base + 0.2, (45, 52, 57, 64, 69), 3.0, 'pad', 0.1, base)
        plucks(b, base + 4.4, FREEZE[1] - 0.6, base, 1.0, 12, 0.5, 0.2, 7)
    put(FREEZE[0], FREEZE[1], frz, 0.75)
    put(TONE[0], TONE[1], lambda b, base: (plucks(b, base, TONE[1] - 0.4, base, 0.5, 0, 0.8, 0.26, 5),
                                            drums(b, base, TONE[1] - 0.2, base, 0.6)), 0.8)
    # presets: one groove under all twelve
    p1 = PRESETS0 + 12 * PLEN

    def groove(b, base):
        drums(b, base, p1, base, 0.7)
        plucks(b, base, p1, base, 1.0, 0, 0.9, 0.24, 5)
        for i in range(0, 12, 2):
            chord(b, base + i * PLEN, (45 + (i % 4), 52 + (i % 4), 57 + (i % 4)), PLEN * 2 - 0.2, 'pad', 0.06, base)
    put(PRESETS0, p1, groove, 0.8)
    put(OFF[0], OFF[1], lambda b, base: plucks(b, base + 0.3, OFF[1] - 0.6, base, 1.0, 0, 1.0, 0.3), 0.7)
    put(CLOSE, TOTAL, lambda b, base: chord(b, base + 0.2, (45, 52, 57, 64), 6.0, 'pad', 0.1, base), 0.55)
    p = np.max(np.abs(out))
    out = out / p * 0.85
    return (out * 32767).astype(np.int16)


# ------------------------------------------------------------------ the score (the knobs, as the plugin hears them)
PRESETS = None


def load_presets():
    import re
    src = open(os.path.join(ROOT, 'presets', 'rooms_presets.h')).read()
    return [[int(v) for v in p.split(',')] for _, p in re.findall(r'\{ "([^"]+)",\s*\{([^}]*)\}', src)]


def score():
    L = []

    def par(t, i, v):
        L.append(f'{t:.3f} par {i} {int(v)}')

    def ramp(t, i, v, d):
        L.append(f'{t:.3f} ramp {i} {int(v)} {d:.3f}')

    def knobs(t, vals, mode):
        for i, v in enumerate(vals):
            par(t, i, v)
        par(t, 4, mode)

    pr = load_presets()
    for i, v in enumerate(pr[0]):                          # welcome: preset 1, empty hall
        par(0, i, v)
    par(0, 7, 0)
    # the show: every room in turn, 2 s each, each at a picture-friendly setting
    show = [(18000, 6000, 26000, 16000), (14000, 22000, 22000, 16000), (16000, 26000, 22000, 16000),
            (20000, 12000, 20000, 16000), (16000, 22000, 26000, 18000), (26000, 18000, 22000, 16000)]
    for m in range(6):
        knobs(SHOW[0] + 2 * m, show[m], m)
    # the rooms
    R = ROOMS0
    knobs(R, (20000, 4000, 12000, 16000), 0); ramp(R + 1.0, 2, 32000, 5.0)                # hall grows
    par(R + 8, 2, 14000); par(R + 8, 1, 0); ramp(R + 9.0, 1, 26000, 5.0)                   # pre-delay on drums
    R += RLEN
    knobs(R, (10000, 8000, 14000, 17000), 1); ramp(R + 1.0, 1, 29000, 5.0)                 # feedback crumbles
    knobs(R + 8, (14000, 20000, 18000, 17000), 1); ramp(R + 8.5, 0, 26000, 3.0); ramp(R + 12.0, 0, 9000, 3.0)
    R += RLEN
    knobs(R, (6000, 26000, 20000, 17000), 2); ramp(R + 0.5, 0, 28000, 3.5); ramp(R + 4.5, 0, 8000, 3.0)
    knobs(R + 8, (15000, 31000, 22000, 13000), 2); ramp(R + 9.0, 0, 24000, 5.0)
    R += RLEN
    knobs(R, (22000, 2500, 18000, 16384), 3)
    knobs(R + 8, (18000, 26000, 20000, 19000), 3); ramp(R + 9.0, 2, 32767, 3.0)
    R += RLEN
    knobs(R, (5000, 20000, 26000, 18000), 4); ramp(R + 2.0, 1, 30000, 3.0)
    knobs(R + 8, (24000, 30000, 18000, 18000), 4)
    R += RLEN
    knobs(R, (16384, 20000, 22000, 18000), 5); ramp(R + 2.0, 0, 30000, 4.0)
    knobs(R + 8, (8000, 20000, 20000, 15000), 5); ramp(R + 10.0, 0, 1000, 4.0)
    # freeze: room, long; frozen at 118.5, released at 123.5
    knobs(FREEZE[0], (18000, 6000, 26000, 20000), 0)
    par(FREEZE[0], 5, 16384)
    par(FREEZE[0] + 3.5, 6, 1)
    par(FREEZE[1] - 1.5, 6, 0)
    # tone: dark to bright across the room
    knobs(TONE[0], (22000, 6000, 22000, 20000), 0)
    par(TONE[0], 5, 2000)
    ramp(TONE[0] + 0.5, 5, 32767, 4.5)
    # presets 1 .. 12 (all eight parameters, as shift + orange loads them)
    for i, p in enumerate(pr):
        for k, v in enumerate(p):
            par(PRESETS0 + i * PLEN, k, v)
    # off: the room at the preset's settings, mix to dry (the OS passes the dry when an effect is off)
    for i, v in enumerate(pr[0]):
        par(OFF[0], i, v)
    par(OFF[0], 3, 0)
    for i, v in enumerate(pr[0]):
        par(CLOSE, i, v)
    path = os.path.join(ROOT, 'demos', 'tour_score.txt')
    with open(path, 'w') as f:
        f.write('# ROOMS tour score: SECONDS par INDEX VALUE | SECONDS ramp INDEX VALUE SECONDS (tools/make_tour.py)\n')
        f.write('\n'.join(sorted(L, key=lambda s: float(s.split()[0]))) + '\n')
    return path


# ------------------------------------------------------------------ the pictures
F_TITLE, F_MED = mm.F_TITLE, mm.F_MED
text_c = mm.text_c


def fade(t, t0, t1, a=0.5, b=0.5):
    return max(0.0, min(1.0, (t - t0) / a, (t1 - t) / b))


def scale(col, a):
    return tuple(int(c * a) for c in col)


def welcome_card(t):
    img = Image.new('RGB', (VW, VH), BG)
    d = ImageDraw.Draw(img)
    a1, a2, a3 = fade(t, 0.3, WELCOME, 0.8, 0.8), fade(t, 1.4, WELCOME, 0.8, 0.8), fade(t, 2.6, WELCOME, 0.8, 0.8)
    text_c(d, 250, 'welcome to Opus', 40, scale((150, 150, 158), a1), F_MED)
    text_c(d, 360, 'ROOMS', 130, scale((240, 240, 246), a2))
    text_c(d, 520, 'the spaces between', 46, scale((170, 170, 178), a2))
    text_c(d, 640, 'a new effect, exclusive for Opus', 34, scale((235, 235, 242), a3), F_MED)
    text_c(d, 700, 'by nola drift  ·  for the original op-1', 26, scale((140, 140, 150), a3), F_MED)
    for i in range(4):
        x = VW // 2 + (i - 1.5) * 60
        d.ellipse([x - 9, 790, x + 9, 808], fill=scale(rp.ENC[i], a3))
    return img


def close_card(t):
    img = Image.new('RGB', (VW, VH), BG)
    d = ImageDraw.Draw(img)
    a = fade(t, CLOSE, TOTAL + 1, 0.8, 1.0)
    b = fade(t, CLOSE + 0.8, TOTAL + 1, 0.8, 1.0)
    text_c(d, 330, 'ROOMS', 110, scale((240, 240, 246), a))
    text_c(d, 470, 'exclusive for Opus', 52, scale((235, 235, 242), a), F_MED)
    text_c(d, 560, 'noladrift.rooms 1.0.0  ·  core 2.2 or later  ·  the original op-1', 28, scale((150, 150, 158), b), F_MED)
    text_c(d, 610, 'six rooms  ·  twelve presets  ·  freeze  ·  tone', 28, scale((150, 150, 158), b), F_MED)
    text_c(d, 700, 'nola drift', 40, scale((200, 200, 208), b))
    return img


def compose(args):
    frame, out = args
    t = frame['time']
    if t < WELCOME - 0.6:
        welcome_card(t).save(out, quality=92)
        return out
    off = OFF[0] <= t < OFF[1]
    page = rp.draw_screen(frame, mm.SCR_S, off=off)
    img = Image.new('RGB', (VW, VH), BG)
    mm.device(img, frame)
    img.paste(page, (mm.SCR_X, mm.SCR_Y))
    d = ImageDraw.Draw(img)
    for t0, t1, title, sub, ex in SEGS:
        if t0 <= t < t1:
            a = fade(t, t0, t1, 0.4, 0.3)
            d.text((80, 40), title, font=rp.font(F_MED, 34), fill=scale((235, 235, 242), a))
            d.text((80, 84), sub, font=rp.font(F_TITLE, 26), fill=scale((140, 140, 150), a))
            if ex:
                f = rp.font(F_MED, 24)
                w = d.textlength(ex, font=f)
                d.text((VW - 80 - w, 46), ex, font=f, fill=scale(rp.ENC[0], a))
            if title == 'twelve presets':
                i = min(11, int((t - PRESETS0) / PLEN))
                s = f'{i + 1:02d} / 12  {PRESET_NAMES[i]}'
                f = rp.font(F_MED, 26)
                w = d.textlength(s, font=f)
                d.text((VW - 80 - w, 46), s, font=f, fill=scale(rp.ENC[3], a))
    if t >= SHOW[0]:
        d.text((VW - 360, VH - 52), 'exclusive for Opus', font=rp.font(F_MED, 22), fill=(120, 120, 130))
    d.text((80, VH - 52), "simulated: the plugin's own C code (sound and page) rendered on a computer, not an OP-1 capture",
           font=rp.font(F_MED, 18), fill=(90, 90, 98))
    if t < WELCOME:
        img = Image.blend(welcome_card(t), img, (t - (WELCOME - 0.6)) / 0.6)
    elif t >= CLOSE:
        img = Image.blend(img, close_card(t), min(1.0, (t - CLOSE) / 0.6))
    img.save(out, quality=92)
    return out


def main():
    os.makedirs(BUILD, exist_ok=True)
    host = os.path.join(BUILD, 'rooms_host')
    subprocess.run(['cc', '-std=gnu11', '-O2', '-w', '-I', os.path.join(ROOT, 'third_party/opus-plugin-kit/sdk'),
                    os.path.join(ROOT, 'tests/host/rooms_host.c'), '-o', host, '-lm'], check=True)
    src_raw = os.path.join(BUILD, 'source.raw')
    music().tofile(src_raw)
    sc = score()
    out_raw, frames_txt = os.path.join(BUILD, 'out.raw'), os.path.join(BUILD, 'frames.txt')
    subprocess.run([host, 'render', src_raw, sc, out_raw, frames_txt], check=True)
    wav = os.path.join(BUILD, 'rooms_tour.wav')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 's16le', '-ar', str(FS), '-ac', '2', '-i', out_raw,
                    '-af', f'afade=t=out:st={TOTAL - 2.5}:d=2.5', wav], check=True)
    frames = rp.parse(frames_txt)
    print(f'{len(frames)} frames')
    fdir = os.path.join(BUILD, 'frames')
    os.makedirs(fdir, exist_ok=True)
    jobs = [(f, os.path.join(fdir, f'{f["index"]:05d}.jpg')) for f in frames]
    with Pool(os.cpu_count() or 4) as p:
        p.map(compose, jobs, chunksize=8)
    mp4 = os.path.join(ROOT, 'demos', 'rooms_tour.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', str(FPS), '-i', os.path.join(fdir, '%05d.jpg'),
                    '-i', wav, '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '21', '-preset', 'medium',
                    '-c:a', 'aac', '-b:a', '192k', '-shortest', '-movflags', '+faststart', mp4], check=True)
    print('wrote', mp4)


if __name__ == '__main__':
    main()
