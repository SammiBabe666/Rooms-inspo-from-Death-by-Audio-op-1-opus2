/* rooms_page.c: ROOMS's page art. Six rooms of the same strange building, fine line drawings in the OP-1's own
 * drawing calls (opus_page_line / frame / fill / dot, opus_sincos), drawn under the OS's screen so the OS's own
 * "off" overlay dims them exactly as it dims a stock effect's page. Integer only, no tables, no images.
 *
 * Colour language, the same in every room (the encoders' colours as the user's theme sets them):
 *   blue   E1  FREQ's element: the lamps, the delay's spacing, the filter's rings, the ripple's speed, the modulator
 *   green  E2  DEPTH's element and the live reflections (the wet's own level, frame by frame)
 *   white  E3  TIME's element: how far the space goes; the light source; freeze
 *   orange E4  the dry signal arriving (input peaks) and DRY/FX's exit sign
 *   grey       the unlit architecture (OPUS_COLOR_DIM, OPUS_COLOR_OFF)
 * A strip of six squares at the top is the building's floor plan: the lit square is the room you are in.
 *
 * Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#include "rooms_page.h"
#include "opus_plugin.h"

#define VX 160                     /* the vanishing point */
#define VY 70
#define X0 96                      /* the art's frame */
#define X1 224
#define Y0 16
#define Y1 126

#define E1 OPUS_COLOR_E1
#define E2 OPUS_COLOR_E2
#define E3 OPUS_COLOR_E3
#define E4 OPUS_COLOR_E4
#define DIM OPUS_COLOR_DIM
#define OFF OPUS_COLOR_OFF
#define BACK OPUS_COLOR_BACK

static inline int kn(const rp_view *v, int i, int range) { int p = v->par[i] < 0 ? 0 : v->par[i]; return (p * range) >> 15; }
static inline int lit(int level) { return level > 9000 ? E2 : (level > 2500 ? DIM : OFF); }
static inline unsigned hash(unsigned x) { x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15; return x; }
static inline int sin4096(int turn4096) { int s, c; opus_sincos(((turn4096 + 2048) & 4095) - 2048, &s, &c); return s; }

/* a frame k steps into the corridor: each 0.78 of the one before, around the vanishing point */
static void depth_rect(int k, int *x0, int *y0, int *x1, int *y1)
{
    int s = 1024;
    for (int i = 0; i < k; i++) s = (s * 799) >> 10;
    *x0 = VX - ((64 * s) >> 10); *x1 = VX + ((64 * s) >> 10);
    *y0 = VY - ((54 * s) >> 10); *y1 = VY + ((56 * s) >> 10);
}

static void rails(int k, int colour)
{
    int a0, b0, a1, b1, c0, d0, c1, d1;
    depth_rect(0, &a0, &b0, &a1, &b1);
    depth_rect(k, &c0, &d0, &c1, &d1);
    opus_page_line(a0, b0, c0, d0, colour); opus_page_line(a1, b0, c1, d0, colour);
    opus_page_line(a0, b1, c0, d1, colour); opus_page_line(a1, b1, c1, d1, colour);
}

/* the fluorescent tube: a bar with two end caps */
static void tube(int cx, int y, int hw, int colour)
{
    opus_page_fill(cx - hw, y, cx + hw, y + 1, colour);
    opus_page_fill(cx - hw - 1, y - 1, cx - hw - 1, y + 2, colour);
    opus_page_fill(cx + hw + 1, y - 1, cx + hw + 1, y + 2, colour);
}

static void floor_plan(int mode, int frozen)
{
    for (int i = 0; i < 6; i++) {
        const int x = 134 + i * 9;
        if (i == mode) opus_page_fill(x, 4, x + 6, 9, OPUS_COLOR_TEXT);
        else opus_page_frame(x, 4, x + 6, 9, DIM);
    }
    if (frozen) {                                   /* freeze: a small sealed box beside the plan */
        opus_page_frame(192, 3, 200, 10, E3);
        opus_page_fill(195, 6, 197, 7, E3);
    }
}

/* ---- 01 ROOM: a fluorescent hallway disappearing into the distance ---- */
static void draw_room(const rp_view *v)
{
    const int n = 4 + kn(v, 2, 7);                  /* TIME: how far the hallway goes */
    const int lamps = 1 + kn(v, 0, n);              /* FREQ: how many tubes still work (bright tone, more light) */
    const int door = 1 + kn(v, 1, n - 1);           /* DEPTH: the far door's distance (pre-delay) */
    const unsigned flick = hash(v->frame >> 2);
    for (int k = 1; k <= n; k++) {
        int x0, y0, x1, y1;
        depth_rect(k, &x0, &y0, &x1, &y1);
        opus_page_frame(x0, y0, x1, y1, lit(v->hist[k < RP_HIST ? k : RP_HIST - 1]));
    }
    rails(n, DIM);
    for (int k = 0; k < n; k++) {                   /* a tube on the ceiling between frame k and k + 1 */
        int x0, y0, x1, y1, a0, b0, a1, b1;
        depth_rect(k, &x0, &y0, &x1, &y1);
        depth_rect(k + 1, &a0, &b0, &a1, &b1);
        const int y = (y0 + b0) / 2, hw = (x1 - x0) / 7 + 1;
        if (hw < 4) break;                          /* too far away to see a tube */
        int c = k < lamps ? E1 : OFF;
        if (k < lamps && (flick % (unsigned)(n + 3)) == (unsigned)k) c = DIM;   /* one tube hums and flickers */
        tube(VX, y, hw, c);
    }
    int x0, y0, x1, y1;                             /* the door on the far wall at DEPTH's distance */
    depth_rect(door, &x0, &y0, &x1, &y1);
    const int dw = (x1 - x0) / 5 + 1, dh = (y1 - y0) / 2 + 1;
    opus_page_frame(VX - dw, y1 - dh, VX + dw, y1, E2);
    /* the exit sign over it: DRY/FX, its width the wet's share */
    const int ew = 1 + kn(v, 3, dw + 2);
    opus_page_fill(VX - ew, y1 - dh - 4, VX + ew, y1 - dh - 3, E4);
    depth_rect(0, &x0, &y0, &x1, &y1);
    opus_page_frame(x0, y0, x1, y1, v->in > 8000 ? E4 : DIM);
}

/* ---- 02 DIGIT: repeating corridor segments that fragment into digital noise ---- */
static void draw_digit(const rp_view *v)
{
    const int reps = 2 + kn(v, 1, 7);               /* DEPTH: feedback, how many repeats survive */
    const int gap = 4 + kn(v, 0, 14);               /* FREQ: delay time, the distance between repeats */
    const int noise = kn(v, 2, 12);                 /* TIME: the reverb's dust */
    int x = 100, w = 30, h = 60;
    const unsigned seed = hash(v->frame >> 1);
    for (int k = 0; k < reps && x + w <= 226; k++) {
        const int y0 = VY - h / 2, y1 = VY + h / 2;
        const int c = k == 0 ? (v->in > 8000 ? E4 : E1) : lit(v->hist[(k * 2) < RP_HIST ? k * 2 : RP_HIST - 1]);
        /* the segment: a doorway with its own little perspective; later repeats lose edges */
        const unsigned lose = k < 2 ? 0 : hash(seed + (unsigned)k * 977u) & ((1u << (k > 5 ? 4 : k - 1)) - 1);
        if (!(lose & 1)) opus_page_line(x, y0, x + w, y0, c);
        if (!(lose & 2)) opus_page_line(x, y1, x + w, y1, c);
        if (!(lose & 4)) opus_page_line(x, y0, x, y1, c);
        if (!(lose & 8)) opus_page_line(x + w, y0, x + w, y1, c);
        const int ix = w / 4, iy = h / 4;
        opus_page_frame(x + ix, y0 + iy, x + w - ix, y1 - iy, k == 0 ? DIM : OFF);
        opus_page_line(x, y0, x + ix, y0 + iy, OFF); opus_page_line(x + w, y1, x + w - ix, y1 - iy, OFF);
        /* the fracture: pixels shaken loose, more with each repeat and with TIME */
        for (int p = 0; p < k * (1 + noise / 3); p++) {
            const unsigned hsh = hash(seed * 31u + (unsigned)(k * 131 + p));
            const int px = x + (int)(hsh % (unsigned)(w + 8)) - 4, py = y0 + (int)((hsh >> 8) % (unsigned)(h + 8)) - 4;
            const int sz = (hsh >> 20) & 1;
            opus_page_fill(px, py, px + sz, py + sz, (hsh >> 24) & 3 ? DIM : E3);
        }
        x += w + gap;
        w = (w * 13) >> 4; h = (h * 14) >> 4; if (w < 6) w = 6; if (h < 10) h = 10;
    }
    /* the floor line all the repeats stand on, and the dust of the reverb on it */
    opus_page_line(98, VY + 34, 222, VY + 34, OFF);
    for (int p = 0; p < noise * 2; p++) {
        const unsigned hsh = hash(seed + 7777u + (unsigned)p);
        const int px = 100 + (int)(hsh % 120u);
        opus_page_fill(px, VY + 36 + (int)((hsh >> 9) % 8u), px, VY + 36 + (int)((hsh >> 9) % 8u), DIM);
    }
}

/* ---- 03 PEAK: a distant fluorescent light in concentric architectural waveforms ---- */
static void draw_peak(const rp_view *v)
{
    const int rings = 3 + kn(v, 1, 6);              /* DEPTH: resonance, more and brighter rings */
    const int step = 4 + kn(v, 0, 7) ;              /* FREQ: the rings' spacing (higher, wider) */
    const int reach = kn(v, 2, 4);                  /* TIME: the corridor around the light */
    for (int k = 1; k <= 4; k++) {
        int x0, y0, x1, y1;
        depth_rect(k - 1, &x0, &y0, &x1, &y1);
        if (k <= reach) opus_page_frame(x0, y0, x1, y1, k == 1 ? DIM : OFF);
    }
    if (reach) rails(reach, OFF);
    const int tail = v->wet;
    for (int k = 0; k < rings; k++) {
        const int r = 6 + k * step;
        if (r > 39) break;
        const int c = k < 2 ? E2 : (tail > (k * 3000) ? E2 : (k < rings - 1 ? DIM : OFF));
        if (k & 1) opus_page_frame(VX - r, VY - r, VX + r, VY + r, c);   /* the building's squares */
        else opus_page_dot(VX, VY, r, 0, c);                            /* the sound's circles */
    }
    /* an onset travels outward in orange */
    const int pr = 6 + (int)((v->frame * 3u) % 34u);
    if (v->in > 6000) opus_page_dot(VX, VY, pr, 0, E4);
    /* the lamp itself: a tube hanging in the middle */
    opus_page_fill(VX - 4, VY - 1, VX + 4, VY + 1, E3);
    opus_page_line(VX, VY - 1, VX, Y0 + 2, DIM);
    opus_page_fill(VX - 10 - kn(v, 0, 8), VY + 3, VX + 10 + kn(v, 0, 8), VY + 3, E1);   /* the filter's band */
}

/* ---- 04 GATE: a doorway into an enormous illuminated chamber, opening and abruptly closing ---- */
static void draw_gate(const rp_view *v)
{
    const int dx0 = 138, dx1 = 182, dy0 = 34, dy1 = 124;
    const int open = (v->gate * (dx1 - dx0 - 1)) >> 15;
    const int far = 1 + kn(v, 2, 5);                /* TIME: how deep the chamber is */
    /* the wall: two pilasters and the floor line */
    opus_page_line(X0, dy1, X1, dy1, DIM);
    opus_page_line(X0 + 8, Y0 + 4, X0 + 8, dy1, OFF); opus_page_line(X1 - 8, Y0 + 4, X1 - 8, dy1, OFF);
    /* the chamber beyond, only inside the doorway: its back wall and rails toward it */
    const int lit_c = open > 2 ? E2 : OFF;
    const int bw = 14 - far * 2, bh = 22 - far * 3;
    opus_page_frame(VX - bw, VY + 10 - bh, VX + bw, VY + 10 + bh, v->frozen ? E3 : lit_c);
    opus_page_line(dx0 + 1, dy0 + 1, VX - bw, VY + 10 - bh, lit_c); opus_page_line(dx1 - 1, dy0 + 1, VX + bw, VY + 10 - bh, lit_c);
    opus_page_line(dx0 + 1, dy1 - 1, VX - bw, VY + 10 + bh, lit_c); opus_page_line(dx1 - 1, dy1 - 1, VX + bw, VY + 10 + bh, lit_c);
    const int lamps = 1 + kn(v, 0, 3);              /* FREQ: the chamber's lights */
    for (int k = 0; k < lamps; k++) tube(VX, dy0 + 6 + k * 7, 6 - k, open > 2 ? E1 : OFF);
    /* the door leaf covers the part still shut */
    if (dx0 + 1 + open < dx1) {
        opus_page_fill(dx0 + 1 + open, dy0 + 1, dx1 - 1, dy1 - 1, BACK);
        opus_page_frame(dx0 + 1 + open, dy0 + 1, dx1 - 1, dy1 - 1, DIM);
        opus_page_fill(dx1 - 6, VY + 18, dx1 - 5, VY + 20, DIM);           /* the handle */
    }
    opus_page_frame(dx0, dy0, dx1, dy1, v->in > 8000 ? E4 : E3);           /* the door frame */
    /* the light it lets out across the floor */
    if (open > 2) {
        opus_page_line(dx0, dy1, dx0 - 10 - open / 2, 129, E2);
        opus_page_line(dx0 + open, dy1, dx0 + open + 10 + open / 2, 129, E2);
    }
    /* DEPTH: the gate's hold, as ticks along the lintel */
    const int ticks = 1 + kn(v, 1, 8);
    for (int k = 0; k < ticks; k++) opus_page_fill(dx0 + 2 + k * 5, dy0 - 4, dx0 + 4 + k * 5, dy0 - 3, E2);
}

/* ---- 05 WAVE: hallway lines bending and rippling through space ---- */
static void draw_wave(const rp_view *v)
{
    const int lines = 3 + kn(v, 2, 4);              /* TIME: more of the space joins the ripple */
    const int amp = 1 + kn(v, 1, 7);                /* DEPTH: how far the lines bend */
    const int ph = (int)(v->phase >> 20);           /* the LFO itself (FREQ: its speed) */
    for (int k = 0; k < lines; k++) {
        const int yc = Y0 + 6 + k * 8, yf = Y1 - 4 - k * 8;
        const int c = k == 0 ? E1 : (k == lines - 1 ? OFF : DIM);
        int px = X0, pyc = yc, pyf = yf;
        for (int sgm = 1; sgm <= 16; sgm++) {
            const int x = X0 + sgm * (X1 - X0) / 16;
            const int pull = (VY - yc) * (8 - (x > VX ? x - VX : VX - x) / 8) / 32;   /* lines lean to the middle */
            const int wv = (amp * sin4096(ph + sgm * 256 + k * 600)) >> 12;
            const int y1c = yc + pull + wv, y1f = yf - pull - wv;
            opus_page_line(px, pyc, x, y1c, c);
            opus_page_line(px, pyf, x, y1f, c);
            px = x; pyc = y1c; pyf = y1f;
        }
    }
    /* the tubes on the ceiling ride the ripple */
    for (int k = 0; k < 5; k++) {
        const int x = X0 + 14 + k * 25;
        const int wv = (amp * sin4096(ph + (x - X0) * 32)) >> 12;
        tube(x, Y0 + 2 + wv, 4, E1);
    }
    /* the far door, swaying, lit by the reflections */
    const int sway = (amp * sin4096(ph + 1024)) >> 12;
    opus_page_frame(VX - 7 + sway, VY - 12, VX + 7 + sway, VY + 18, lit(v->hist[2]));
    if (v->in > 8000) opus_page_frame(VX - 9 + sway, VY - 14, VX + 9 + sway, VY + 20, E4);
}

/* ---- 06 GONG: a massive abandoned chamber with strange circular resonance patterns ---- */
static void draw_gong(const rp_view *v)
{
    const int c0 = (v->par[0] < 0 ? 0 : v->par[0]) - 16384;
    const int far = c0 < 0 ? -c0 : c0;              /* FREQ: away from the middle, stranger */
    const int circles = 2 + ((far * 6) >> 14);
    const int solid = kn(v, 1, circles + 1);        /* DEPTH: aliasing (broken) .. ring modulation (whole) */
    const int pillars = 2 + kn(v, 2, 3);            /* TIME: how much of the hall stands */
    const int cy = VY + 18;
    /* the hall: pillars receding to each side, the floor's horizon */
    opus_page_line(X0, cy + 28, X1, cy + 28, DIM);
    for (int k = 0; k < pillars; k++) {
        const int off = 62 - k * 12, top = Y0 + 4 + k * 6;
        opus_page_line(VX - off, top, VX - off, cy + 28 - k * 2, k ? OFF : DIM);
        opus_page_line(VX + off, top, VX + off, cy + 28 - k * 2, k ? OFF : DIM);
    }
    opus_page_line(X0 + 2, Y0 + 4, X1 - 2, Y0 + 4, OFF);
    /* the resonance: circles in the floor, whole ones ring, broken ones alias */
    for (int k = 0; k < circles; k++) {
        const int r = 6 + k * 5;
        if (r > 34) break;
        const int c = lit(v->hist[k < RP_HIST ? k : RP_HIST - 1]) == OFF && k > 1 ? OFF : (k < 2 ? E2 : DIM);
        if (k < solid) {
            opus_page_dot(VX, cy, r, 0, c);
        } else {
            const int dots = 8 + k * 4;              /* the circle sampled: points instead of a line */
            for (int p = 0; p < dots; p++) {
                int s, cc;
                opus_sincos(((p * 4096) / dots) - 2048, &s, &cc);
                const int x = VX + ((r * cc) >> 12), y = cy + ((r * s) >> 12) / 2 + ((r * s) >> 13);
                opus_page_fill(x, y, x, y, c);
            }
        }
    }
    /* the struck centre */
    opus_page_dot(VX, cy, 3, 1, v->in > 6000 ? E4 : E3);
    /* FREQ's dial along the floor: the middle mellow, either side extreme */
    opus_page_line(VX - 40, cy + 34, VX + 40, cy + 34, OFF);
    opus_page_fill(VX, cy + 32, VX, cy + 36, DIM);
    const int fx = VX + (c0 * 40) / 16384;
    opus_page_fill(fx - 1, cy + 32, fx + 1, cy + 36, E1);
}

void rp_draw(const rp_view *v)
{
    floor_plan(v->mode, v->frozen);
    switch (v->mode) {
    case 0: draw_room(v); break;
    case 1: draw_digit(v); break;
    case 2: draw_peak(v); break;
    case 3: draw_gate(v); break;
    case 4: draw_wave(v); break;
    default: draw_gong(v); break;
    }
}
