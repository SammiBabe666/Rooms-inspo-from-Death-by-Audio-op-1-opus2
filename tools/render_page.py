#!/usr/bin/env python3
"""render_page.py: draws ROOMS's effect page from the drawing commands tests/host/rooms_host writes (the plugin's own
page code, run on a PC), as a picture of the OP-1's screen.

This is a stand-in for the Opus core's renderer, not the core's renderer: lines are drawn anti-aliased at the
chosen scale, the corner labels and values are set in Inter (the OP-1's own font is not reproduced), and the
colours are a neutral rendering of the four encoder colours. The visible window is y 0..148 of the 320 x 160 page.
Copyright (C) 2026 Nola Drift. GPL-3.0-or-later.
"""
from PIL import Image, ImageDraw, ImageFont

W, H, VIS = 320, 160, 148
COLOURS = {
    -10: (92, 142, 255),     # E1 blue    FREQ
    -11: (52, 222, 140),     # E2 green   DEPTH
    -12: (236, 236, 244),    # E3 white   TIME
    -13: (255, 124, 46),     # E4 orange  DRY/FX
    14: (250, 250, 250),     # text
    12: (128, 128, 134),     # dim
    4: (62, 62, 68),         # off
    1: (0, 0, 0),            # back
    2: (255, 60, 60),        # alert
}
ENC = [COLOURS[-10], COLOURS[-11], COLOURS[-12], COLOURS[-13]]
FONT_M = '/usr/share/fonts/opentype/inter/Inter-Medium.otf'
FONT_L = '/usr/share/fonts/opentype/inter/Inter-Light.otf'
_fonts = {}


def font(path, size):
    key = (path, size)
    if key not in _fonts:
        try:
            _fonts[key] = ImageFont.truetype(path, size)
        except OSError:
            _fonts[key] = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', size)
    return _fonts[key]


def parse(path):
    """-> [dict(meta=[...], labels=[(label, value)]*4, caption, cmds=[...])] one per frame"""
    frames, cur = [], None
    with open(path) as f:
        for line in f:
            line = line.rstrip('\n')
            if not line:
                continue
            k = line[0]
            if k == 'F':
                p = line.split()
                cur = dict(index=int(p[1]), time=float(p[2]), par=[int(v) for v in p[3:11]], page=int(p[11]),
                           labels=[('', '')] * 4, caption='', cmds=[])
                frames.append(cur)
            elif k == 'T':
                _, i, rest = line.split(' ', 2)
                lab, val = rest.split('|', 1)
                cur['labels'] = list(cur['labels'])
                cur['labels'][int(i)] = (lab, val)
            elif k == 'C':
                cur['caption'] = line[2:]
            elif k in 'RBLD':
                cur['cmds'].append((k, [int(v) for v in line.split()[1:]]))
    return frames


def draw_screen(frame, scale=4, off=False, ss=2):
    """the page at `scale` pixels a unit (supersampled by ss), cropped to the visible window; off: the OS's off
    overlay, simulated (the page dimmed)"""
    s = scale * ss
    img = Image.new('RGB', (W * s, VIS * s), (0, 0, 0))
    d = ImageDraw.Draw(img)
    lw = max(1, int(round(s * 0.55)))

    def c(cid):
        return COLOURS.get(cid, (255, 0, 255))

    for k, a in frame['cmds']:
        if k == 'L':
            x0, y0, x1, y1, col = a
            d.line([(x0 * s + s / 2, y0 * s + s / 2), (x1 * s + s / 2, y1 * s + s / 2)], fill=c(col), width=lw)
            for (x, y) in ((x0, y0), (x1, y1)):
                d.ellipse([x * s + s / 2 - lw / 2, y * s + s / 2 - lw / 2, x * s + s / 2 + lw / 2, y * s + s / 2 + lw / 2], fill=c(col))
        elif k == 'R':
            x0, y0, x1, y1, col = a
            x0, x1 = min(x0, x1), max(x0, x1); y0, y1 = min(y0, y1), max(y0, y1)
            d.rectangle([x0 * s + s * 0.2, y0 * s + s * 0.2, (x1 + 1) * s - s * 0.2, (y1 + 1) * s - s * 0.2], fill=c(col))
        elif k == 'B':
            x0, y0, x1, y1, col = a
            x0, x1 = min(x0, x1), max(x0, x1); y0, y1 = min(y0, y1), max(y0, y1)
            d.rectangle([x0 * s + s / 2 - lw / 2, y0 * s + s / 2 - lw / 2, x1 * s + s / 2 + lw / 2, y1 * s + s / 2 + lw / 2],
                        outline=c(col), width=lw)
        elif k == 'D':
            x, y, r, filled, col = a
            box = [(x - r) * s + s / 2, (y - r) * s + s / 2, (x + r) * s + s / 2, (y + r) * s + s / 2]
            if filled:
                d.ellipse(box, fill=c(col))
            else:
                d.ellipse(box, outline=c(col), width=lw)
    # the OS's corners (an approximation of the stock effect page's layout): labels in the encoders' colours
    fl, fv = font(FONT_M, int(8 * s)), font(FONT_L, int(17 * s))
    pos = [(8, 6, 'l'), (8, 104, 'l'), (312, 6, 'r'), (312, 104, 'r')]
    for i, (x, y, al) in enumerate(pos):
        lab, val = frame['labels'][i]
        for txt, f_, yy, col in ((lab, fl, y, ENC[i]), (val, fv, y + 11, (245, 245, 245))):
            w = d.textlength(txt, font=f_)
            xx = x * s if al == 'l' else x * s - w
            d.text((xx, yy * s), txt, font=f_, fill=col)
    cap = frame['caption']
    fc = font(FONT_M, int(8 * s))
    w = d.textlength(cap, font=fc)
    d.text((160 * s - w / 2, 135 * s), cap, font=fc, fill=ENC[0])
    if off:
        dark = Image.new('RGB', img.size, (0, 0, 0))
        img = Image.blend(img, dark, 0.62)
        d2 = ImageDraw.Draw(img)
        fo = font(FONT_M, int(14 * s))
        w = d2.textlength('off', font=fo)
        d2.text((160 * s - w / 2, 62 * s), 'off', font=fo, fill=(200, 200, 200))
    if ss > 1:
        img = img.resize((W * scale, VIS * scale), Image.LANCZOS)
    return img
