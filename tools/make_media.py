#!/usr/bin/env python3
"""make_media.py: ROOMS's demonstration video and its pictures, reproducibly, from the plugin's own code.

    python3 tools/make_media.py            # -> demos/rooms_demo.mp4, visuals/*.png (the WAV stays in build/media)

1. Synthesizes the source music (numpy only: plucks, pads and drums made here; no samples).
2. Writes the score: the six rooms in turn, their knobs turned (demos/score.txt).
3. tests/host/rooms_host renders it: the real plugin source (rooms.c with its DSP, page and presets, the very files
   the .opmod is built from) runs on a PC as the master's effect, block by block, and writes the processed audio and,
   30 times a second, the page's drawing commands.
4. tools/render_page.py draws each frame's page; this script puts it in a plain device mock-up (an original drawing,
   not Teenage Engineering's artwork) with the four encoders turned to the knobs' values, adds the titles, and pipes
   frames and audio to ffmpeg (H.264 + AAC, 1920 x 1080, 30 fps).

SIMULATED: the picture is the plugin's own drawing code rendered on a computer and the sound is the plugin's own DSP
run on a computer (bit-identical to the Blackfin build in the simulator). It is not a capture of an OP-1.
Needs: a C compiler, Python 3 with numpy and Pillow, ffmpeg. Copyright (C) 2026 Nola Drift. GPL-3.0-or-later.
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

FS, FPS, VW, VH = 44100, 30, 1920, 1080
BUILD = os.path.join(ROOT, 'build', 'media')
BG = (10, 10, 12)
NAMES = ['room', 'digit', 'peak', 'gate', 'wave', 'gong']
WORLD = {
    'room': 'a fluorescent hallway, disappearing',
    'digit': 'repeating corridors, fragmenting',
    'peak': 'a distant light in resonant rings',
    'gate': 'a door to a chamber, opening and shutting',
    'wave': 'the hallway bends and ripples',
    'gong': 'a chamber of strange circular resonance',
}

# ------------------------------------------------------------------ the music (synthesized here)
rng = np.random.default_rng(7)


def note(f, dur, kind='pluck', amp=0.3):
    n = int(dur * FS)
    t = np.arange(n) / FS
    if kind == 'pluck':
        env = np.exp(-t * 5.0) * np.minimum(1, t * 400)
        y = sum((0.6 ** k) * np.sin(2 * np.pi * f * (k + 1) * t) for k in range(5))
    elif kind == 'pad':
        env = np.minimum(1, t / 0.4) * np.minimum(1, (dur - t) / 0.5).clip(0, 1)
        y = sum(np.sin(2 * np.pi * f * d * t + k) for k, d in enumerate((1, 1.003, 0.997, 2.001))) / 3
    elif kind == 'saw':
        env = np.minimum(1, t / 0.05) * np.minimum(1, (dur - t) / 0.2).clip(0, 1)
        y = sum(np.sin(2 * np.pi * f * k * t) / k for k in range(1, 14)) * 0.6
    elif kind == 'kick':
        env = np.exp(-t * 9)
        y = np.sin(2 * np.pi * (50 + 120 * np.exp(-t * 30)) * t) * 1.4
    elif kind == 'snare':
        env = np.exp(-t * 18)
        y = rng.standard_normal(n) * 0.7 + np.sin(2 * np.pi * 190 * t) * 0.5
    elif kind == 'hat':
        env = np.exp(-t * 60)
        y = rng.standard_normal(n) * 0.35
    else:
        env = np.exp(-t * 2.5)
        y = sum(np.sin(2 * np.pi * f * r * t) * (0.8 ** i) for i, r in enumerate((1, 2.76, 5.4, 8.93)))
    return (y * env * amp).astype(np.float64)


def place(buf, t, y, pan=0.0):
    i = int(t * FS)
    j = min(len(buf), i + len(y))
    if j <= i:
        return
    buf[i:j, 0] += y[:j - i] * (1 - pan) ** 0.5
    buf[i:j, 1] += y[:j - i] * (1 + pan) ** 0.5


def hz(m):
    return 440 * 2 ** ((m - 69) / 12)


SEG = [  # (room index, start, end)
    (0, 4.0, 11.5), (1, 11.5, 18.5), (2, 18.5, 25.5), (3, 25.5, 33.0), (4, 33.0, 40.5), (5, 40.5, 48.0)]
TOTAL = 52.0


def music():
    buf = np.zeros((int(TOTAL * FS), 2))
    beat = 60 / 96
    mel = [57, 60, 64, 67, 64, 60, 62, 65, 69, 65, 62, 59]
    # title: a soft pad and a few notes through ROOM
    for i, m in enumerate((57, 64)):
        place(buf, 0.5 + i * 1.5, note(hz(m), 3.0, 'pad', 0.12))
    for seg, t0, t1 in SEG:
        t = t0
        k = 0
        while t < t1 - 0.6:
            if seg == 0:      # ROOM: sparse piano-like plucks
                place(buf, t, note(hz(mel[k % 12]), 1.6, 'pluck', 0.32), pan=0.2 * math.sin(k))
                t += beat * (2 if k % 3 == 2 else 1)
            elif seg == 1:    # DIGIT: short staccato plucks
                place(buf, t, note(hz(mel[(k * 5) % 12] + 12), 0.25, 'pluck', 0.3))
                t += beat * (1.5 if k % 2 else 1)
            elif seg == 2:    # PEAK: a sustained saw chord, and hats
                if k % 8 == 0:
                    for m in (45, 52, 57, 60):
                        place(buf, t, note(hz(m), beat * 8, 'saw', 0.07))
                place(buf, t, note(0, 0.1, 'hat', 0.25))
                t += beat / 2
            elif seg == 3:    # GATE: drums
                if k % 4 == 0:
                    place(buf, t, note(0, 0.5, 'kick', 0.45))
                if k % 4 == 2:
                    place(buf, t, note(0, 0.4, 'snare', 0.4))
                t += beat / 2
            elif seg == 4:    # WAVE: long tones
                place(buf, t, note(hz(mel[(k * 3) % 12]), beat * 4, 'pad', 0.2))
                place(buf, t, note(hz(mel[(k * 3 + 2) % 12] - 12), beat * 4, 'pad', 0.12))
                t += beat * 4
            else:             # GONG: struck metal and low plucks
                place(buf, t, note(hz(mel[(k * 7) % 12]), 2.0, 'bell', 0.25))
                if k % 2 == 0:
                    place(buf, t, note(0, 0.5, 'kick', 0.25))
                t += beat * 2
            k += 1
    peak = np.max(np.abs(buf))
    buf = buf / peak * 0.85
    return (buf * 32767).astype(np.int16)


# ------------------------------------------------------------------ the score
def score():
    L = []

    def par(t, i, v):
        L.append(f'{t:.3f} par {i} {int(v)}')

    def ramp(t, i, v, d):
        L.append(f'{t:.3f} ramp {i} {int(v)} {d:.3f}')

    # title: ROOM under the title card
    for i, v in enumerate((20000, 6000, 22000, 14000, 0, 16384, 0, 0)):
        par(0, i, v)
    # 01 ROOM: the hallway grows, the pre-delay pushes the door away
    par(4, 4, 0)
    ramp(4.5, 2, 32000, 4.0)
    ramp(6.0, 1, 22000, 3.5)
    ramp(8.5, 0, 9000, 2.5)
    ramp(5.0, 3, 19000, 2.0)
    # 02 DIGIT: delay time swept, feedback up
    for i, v in enumerate((10000, 9000, 12000, 17000)):
        par(11.5, i, v)
    par(11.5, 4, 1)
    ramp(12.0, 1, 27000, 3.0)
    ramp(14.0, 0, 26000, 3.0)
    ramp(16.5, 2, 26000, 1.5)
    # 03 PEAK: the filter swept, resonance up
    for i, v in enumerate((6000, 14000, 20000, 18000)):
        par(18.5, i, v)
    par(18.5, 4, 2)
    ramp(19.0, 0, 27000, 3.0)
    ramp(19.5, 1, 29000, 2.0)
    ramp(22.0, 0, 9000, 3.0)
    # 04 GATE: short and explosive, then the hold grows toward a freeze
    for i, v in enumerate((22000, 2000, 18000, 19000)):
        par(25.5, i, v)
    par(25.5, 4, 3)
    ramp(28.5, 1, 16000, 2.0)
    ramp(29.5, 2, 32767, 2.5)
    # 05 WAVE: vibrato into a modulated space
    for i, v in enumerate((10000, 8000, 3000, 20000)):
        par(33.0, i, v)
    par(33.0, 4, 4)
    ramp(33.5, 1, 26000, 2.5)
    ramp(35.0, 0, 22000, 2.0)
    ramp(36.5, 2, 30000, 3.0)
    # 06 GONG: mellow in the middle, strange to either side
    for i, v in enumerate((16384, 4000, 22000, 18000)):
        par(40.5, i, v)
    par(40.5, 4, 5)
    ramp(41.5, 0, 30000, 2.0)
    ramp(43.0, 1, 28000, 1.5)
    ramp(44.5, 0, 3000, 2.5)
    ramp(46.5, 0, 16384, 1.0)
    ramp(47.0, 3, 0, 4.0)
    path = os.path.join(ROOT, 'demos', 'score.txt')
    with open(path, 'w') as f:
        f.write('# ROOMS demo score: SECONDS par INDEX VALUE | SECONDS ramp INDEX VALUE SECONDS (tools/make_media.py)\n')
        f.write('\n'.join(sorted(L, key=lambda s: float(s.split()[0]))) + '\n')
    return path


# ------------------------------------------------------------------ the device mock-up and the titles
F_TITLE = '/usr/share/fonts/opentype/inter/Inter-Light.otf'
F_MED = '/usr/share/fonts/opentype/inter/Inter-Medium.otf'
SCR_S = 4                                  # 320 x 148 units -> 1280 x 592
SCR_X, SCR_Y = (VW - 320 * SCR_S) // 2, 196


def device(img, frame):
    d = ImageDraw.Draw(img)
    bx0, by0, bx1, by1 = SCR_X - 70, SCR_Y - 44, SCR_X + 320 * SCR_S + 70, SCR_Y + 148 * SCR_S + 200
    d.rounded_rectangle([bx0, by0, bx1, by1], radius=26, fill=(26, 26, 30), outline=(48, 48, 54), width=2)
    d.rounded_rectangle([SCR_X - 14, SCR_Y - 14, SCR_X + 320 * SCR_S + 14, SCR_Y + 148 * SCR_S + 14], radius=8,
                        fill=(4, 4, 6), outline=(40, 40, 46), width=2)
    # four encoders, turned to the knobs' values
    cy = SCR_Y + 148 * SCR_S + 100
    for i in range(4):
        cx = VW // 2 + (i - 1.5) * 190
        r = 50
        d.ellipse([cx - r - 6, cy - r - 6, cx + r + 6, cy + r + 6], fill=(18, 18, 20))
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=rp.ENC[i])
        v = max(0, min(32767, frame['par'][i])) / 32767.0
        a = math.radians(-225 + 270 * v)
        d.line([(cx + math.cos(a) * 14, cy + math.sin(a) * 14), (cx + math.cos(a) * (r - 8), cy + math.sin(a) * (r - 8))],
               fill=(20, 20, 22), width=7)


def text_c(d, y, s, size, col, path=F_TITLE):
    f = rp.font(path, size)
    w = d.textlength(s, font=f)
    d.text(((VW - w) / 2, y), s, font=f, fill=col)


def card(t, kind):
    """the opening and closing cards, fading"""
    img = Image.new('RGB', (VW, VH), BG)
    d = ImageDraw.Draw(img)
    if kind == 'open':
        a = min(1, t / 0.8) * min(1, (4.0 - t) / 0.6)
        col = tuple(int(c * a) for c in (240, 240, 246))
        sub = tuple(int(c * a) for c in (150, 150, 158))
        text_c(d, 380, 'ROOMS', 120, col)
        text_c(d, 530, 'the spaces between', 44, sub)
        text_c(d, 640, 'nola drift  ·  exclusive for Opus', 30, sub, F_MED)
        for i in range(4):
            x = VW // 2 + (i - 1.5) * 60
            c = tuple(int(v * a) for v in rp.ENC[i])
            d.ellipse([x - 9, 740, x + 9, 758], fill=c)
    else:
        a = min(1, (t - 48.0) / 0.8) * min(1, (TOTAL - t) / 0.8)
        col = tuple(int(c * max(0, a)) for c in (240, 240, 246))
        sub = tuple(int(c * max(0, a)) for c in (150, 150, 158))
        text_c(d, 400, 'nola drift', 80, col)
        text_c(d, 520, 'opus 2  ·  exclusive for Opus', 40, sub)
        text_c(d, 600, 'rooms: the spaces between  ·  for the original op-1', 26, sub, F_MED)
    return img, a


def compose(args):
    frame, out = args
    t = frame['time']
    page = rp.draw_screen(frame, SCR_S)
    img = Image.new('RGB', (VW, VH), BG)
    device(img, frame)
    img.paste(page, (SCR_X, SCR_Y))
    d = ImageDraw.Draw(img)
    seg = next((s for s in SEG if s[1] <= t < s[2]), None)
    if seg:
        a = min(1, (t - seg[1]) / 0.5) * min(1, (seg[2] - t) / 0.4)
        nm = NAMES[seg[0]]
        col = tuple(int(c * a) for c in (235, 235, 242))
        sub = tuple(int(c * a) for c in (140, 140, 150))
        f = rp.font(F_MED, 34)
        d.text((80, 40), f'0{seg[0] + 1}  {nm}', font=f, fill=col)
        d.text((80, 84), WORLD[nm], font=rp.font(F_TITLE, 26), fill=sub)
    d.text((80, VH - 52), 'simulated: the plugin\'s own C code (sound and page) rendered on a computer, not an OP-1 capture',
           font=rp.font(F_MED, 18), fill=(90, 90, 98))
    if t < 4.0:
        c, a = card(t, 'open')
        img = Image.blend(img, c, max(0.0, min(1.0, 1 - max(0, (t - 3.4) / 0.6))))
    elif t >= 48.0:
        c, a = card(t, 'close')
        img = Image.blend(img, c, max(0.0, min(1.0, (t - 48.0) / 0.6)))
    img.save(out, quality=92) if out.endswith('.jpg') else img.save(out)
    return out


def main():
    os.makedirs(BUILD, exist_ok=True)
    os.makedirs(os.path.join(ROOT, 'demos'), exist_ok=True)
    os.makedirs(os.path.join(ROOT, 'visuals', 'screens'), exist_ok=True)
    host = os.path.join(BUILD, 'rooms_host')
    subprocess.run(['cc', '-std=gnu11', '-O2', '-w', '-I', os.path.join(ROOT, 'third_party/opus-plugin-kit/sdk'),
                    os.path.join(ROOT, 'tests/host/rooms_host.c'), '-o', host, '-lm'], check=True)
    src = music()
    src_raw = os.path.join(BUILD, 'source.raw')
    src.tofile(src_raw)
    sc = score()
    out_raw, frames_txt = os.path.join(BUILD, 'out.raw'), os.path.join(BUILD, 'frames.txt')
    subprocess.run([host, 'render', src_raw, sc, out_raw, frames_txt], check=True)
    wav = os.path.join(BUILD, 'rooms_demo.wav')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 's16le', '-ar', str(FS), '-ac', '2', '-i', out_raw, wav], check=True)
    frames = rp.parse(frames_txt)
    print(f'{len(frames)} frames')
    fdir = os.path.join(BUILD, 'frames')
    os.makedirs(fdir, exist_ok=True)
    jobs = [(f, os.path.join(fdir, f'{f["index"]:05d}.jpg')) for f in frames]
    with Pool(os.cpu_count() or 4) as p:
        p.map(compose, jobs, chunksize=8)
    mp4 = os.path.join(ROOT, 'demos', 'rooms_demo.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-framerate', str(FPS), '-i', os.path.join(fdir, '%05d.jpg'),
                    '-i', wav, '-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '20', '-preset', 'medium',
                    '-c:a', 'aac', '-b:a', '192k', '-shortest', '-movflags', '+faststart', mp4], check=True)
    stills(frames)
    print('wrote', mp4)


# ------------------------------------------------------------------ the pictures
def pick(frames, t):
    return min(frames, key=lambda f: abs(f['time'] - t))


def stills(frames):
    vis = os.path.join(ROOT, 'visuals')
    at = {0: 9.6, 1: 16.2, 2: 21.0, 3: 27.0, 4: 38.0, 5: 42.6}
    shots = {}
    for m, t in at.items():
        f = pick(frames, t)
        shots[m] = f
        rp.draw_screen(f, 3).save(os.path.join(vis, 'screens', f'{m + 1:02d}_{NAMES[m]}.png'))
    rp.draw_screen(shots[0], 3, off=True).save(os.path.join(vis, 'screens', '01_room_off_simulated.png'))
    # A. the concept: the ROOM page in the mock-up, with the authorship
    f = shots[0]
    img = Image.new('RGB', (VW, VH), BG)
    device(img, f)
    img.paste(rp.draw_screen(f, SCR_S), (SCR_X, SCR_Y))
    d = ImageDraw.Draw(img)
    d.text((80, 36), 'ROOMS  ·  the spaces between', font=rp.font(F_MED, 34), fill=(235, 235, 242))
    d.text((80, 82), 'nola drift  ·  exclusive for Opus  ·  an effect for the original op-1', font=rp.font(F_TITLE, 26), fill=(140, 140, 150))
    d.text((80, VH - 52), 'rendered from the plugin\'s own page code on a computer (the OS\'s corner text approximated); device body a mock-up',
           font=rp.font(F_MED, 18), fill=(90, 90, 98))
    img.save(os.path.join(vis, 'rooms_concept.png'))
    # B. the six rooms
    sw, sh = 320 * 2, 148 * 2
    gap, top = 40, 150
    sheet = Image.new('RGB', (3 * sw + 4 * gap, top + 2 * (sh + 90) + 60), BG)
    d = ImageDraw.Draw(sheet)
    d.text((gap, 40), 'ROOMS  ·  six rooms of the same strange building', font=rp.font(F_MED, 34), fill=(235, 235, 242))
    d.text((gap, 88), 'nola drift  ·  exclusive for Opus  ·  rendered from the plugin\'s own page code', font=rp.font(F_TITLE, 22), fill=(140, 140, 150))
    for m in range(6):
        x = gap + (m % 3) * (sw + gap)
        y = top + (m // 3) * (sh + 90)
        d.rectangle([x - 3, y - 3, x + sw + 2, y + sh + 2], outline=(44, 44, 50), width=2)
        sheet.paste(rp.draw_screen(shots[m], 2), (x, y))
        d.text((x, y + sh + 14), f'0{m + 1}  {NAMES[m]}', font=rp.font(F_MED, 26), fill=(235, 235, 242))
        d.text((x + 150, y + sh + 18), WORLD[NAMES[m]], font=rp.font(F_TITLE, 19), fill=(140, 140, 150))
    sheet.save(os.path.join(vis, 'rooms_six_modes.png'))


if __name__ == '__main__':
    main()
