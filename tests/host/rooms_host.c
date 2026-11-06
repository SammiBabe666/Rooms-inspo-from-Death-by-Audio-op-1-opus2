/* rooms_host: ROOMS's own plugin source (source/noladrift.rooms/rooms.c, with the DSP, the page and the presets it
 * includes) compiled on a PC against the Opus kit's real header, with the core's calls stood in for here.
 *
 *   rooms_host test                         every check below; prints PASS/FAIL lines, exits 1 on any FAIL
 *   rooms_host render IN.raw SCORE OUT.raw FRAMES.txt
 *                                           plays IN (s16 stereo 44.1 kHz) through the master's instance with the
 *                                           score's parameter changes; writes the output and, 30 times a second,
 *                                           the page as drawing commands (for tools/make_media.py)
 *   rooms_host dump                         a fixed scenario's raw output on stdout (the simulator's reference)
 *
 * The page calls here only record what is drawn (and check where): this is a stand-in for the core's renderer,
 * not the core's renderer. Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../source/noladrift.rooms/rooms.c"

/* ======================= the core, stood in ======================= */
static const struct opus_effect *reg;
static int m_instrument, m_owner, m_page = 1;
static void (*m_frame_begin)(void);
static void (*m_frame_under)(unsigned short *);
int opus_effect_register(struct opl_self *s, const struct opus_effect *e) { (void)s; reg = e; return 8; }
int opus_instrument_now(void) { return m_instrument; }
int opus_fx_owner(void) { return m_owner; }
int opus_fx_page_shown(void) { return m_page; }
void opus_on_frame_begin(struct opl_self *s, void (*fn)(void)) { (void)s; m_frame_begin = fn; }
void opus_on_frame_under(struct opl_self *s, void (*fn)(unsigned short *)) { (void)s; m_frame_under = fn; }

static FILE *cmd_out;
static int prims, bad_place, bad_colour, minx, miny, maxx, maxy;
static void mark(int x0, int y0, int x1, int y1, int c)
{
    prims++;
    if (x0 < minx) minx = x0;
    if (y0 < miny) miny = y0;
    if (x1 > maxx) maxx = x1;
    if (y1 > maxy) maxy = y1;
    if (x0 < 0 || x1 > 319 || y0 < 2 || y1 > 146) bad_place++;
    if (!(c == OPUS_COLOR_E1 || c == OPUS_COLOR_E2 || c == OPUS_COLOR_E3 || c == OPUS_COLOR_E4 || c == OPUS_COLOR_DIM ||
          c == OPUS_COLOR_OFF || c == OPUS_COLOR_TEXT || c == OPUS_COLOR_BACK)) bad_colour++;
}
static int lo(int a, int b) { return a < b ? a : b; }
static int hi(int a, int b) { return a > b ? a : b; }
void opus_page_fill(int x0, int y0, int x1, int y1, int c) { mark(lo(x0, x1), lo(y0, y1), hi(x0, x1), hi(y0, y1), c); if (cmd_out) fprintf(cmd_out, "R %d %d %d %d %d\n", x0, y0, x1, y1, c); }
void opus_page_frame(int x0, int y0, int x1, int y1, int c) { mark(lo(x0, x1), lo(y0, y1), hi(x0, x1), hi(y0, y1), c); if (cmd_out) fprintf(cmd_out, "B %d %d %d %d %d\n", x0, y0, x1, y1, c); }
void opus_page_line(int x0, int y0, int x1, int y1, int c) { mark(lo(x0, x1), lo(y0, y1), hi(x0, x1), hi(y0, y1), c); if (cmd_out) fprintf(cmd_out, "L %d %d %d %d %d\n", x0, y0, x1, y1, c); }
void opus_page_dot(int x, int y, int r, int f, int c)
{
    if (r < 0 || r > 40) bad_place++;
    mark(x - r - 1, y - r - 1, x + r + 1, y + r + 1, c);
    if (cmd_out) fprintf(cmd_out, "D %d %d %d %d %d\n", x, y, r, f, c);
}
void opus_sincos(int t, int *s, int *c)
{
    if (t < -2048 || t > 2048) bad_place++;
    const double a = t * 2.0 * M_PI / 4096.0;
    *s = (int)lround(4096.0 * sin(a)); *c = (int)lround(4096.0 * cos(a));
}

/* ======================= instances ======================= */
typedef struct { struct opus_fx fx; struct opus_need nd; void *mem; unsigned char fastbuf[2][2048]; int flip; } inst;
static void inst_make(inst *a, int stereo_)
{
    reg->need(stereo_, &a->nd);
    a->mem = aligned_alloc(32, (a->nd.state + a->nd.bulk + 63) / 32 * 32);
    /* dirty memory, as the OS's re-made instances may find it: init must not depend on zeros */
    unsigned char *b = a->mem; unsigned x = 0xBADC0DEu;
    for (unsigned i = 0; i < a->nd.state + a->nd.bulk; i++) { x = x * 1103515245u + 12345u; b[i] = (unsigned char)(x >> 16); }
    a->fx.state = b; a->fx.bulk = b + (a->nd.state + 31) / 32 * 32; a->fx.fast = a->nd.fast ? a->fastbuf[0] : 0; a->fx.stereo = stereo_;
    a->flip = 0;
    for (unsigned i = 0; i < sizeof a->fastbuf; i++) { x = x * 1103515245u + 12345u; ((unsigned char *)a->fastbuf)[i] = (unsigned char)(x >> 16); }
    reg->init(&a->fx);
}
static void inst_free(inst *a) { free(a->mem); }

static int fails, checks;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* test signals, all synthesized here (no samples) */
static unsigned rnd = 1;
static int noise(void) { rnd = rnd * 1664525u + 1013904223u; return (int)(rnd >> 16) - 32768; }
static int16_t sig(int kind, long n)
{
    const double t = n / 44100.0;
    switch (kind) {
    case 0: return 0;
    case 1: return (int16_t)(16000 * sin(2 * M_PI * 220 * t));
    case 2: { /* plucks every 0.4 s: noise burst into a decaying tone */
        const long p = n % 17640; const double e = exp(-p / 2500.0);
        return (int16_t)(e * (12000 * sin(2 * M_PI * 330 * t) + (p < 400 ? noise() / 3 : 0))); }
    case 3: return (int16_t)(n % 22050 == 0 ? 30000 : 0);     /* impulses */
    case 4: return (int16_t)(noise() / 2);                    /* loud noise */
    default: return (int16_t)(n % 4410 < 2000 ? 32767 : -32768); /* a full-scale square, worst case */
    }
}

static const char *const MN[6] = { "room", "digit", "peak", "gate", "wave", "gong" };

/* runs `seconds` of signal `kind` (then `tail` seconds of silence) mono; returns stats */
typedef struct { double rms_play, rms_tail_early, rms_tail_late; int clip, last_nonzero_block, maxdiff; long n; } run_stats;
static run_stats run_mono(inst *a, const int16_t *par, int kind, double seconds, double tail, int16_t *keep)
{
    run_stats st; memset(&st, 0, sizeof st);
    const long nplay = (long)(seconds * 44100) / 64, ntail = (long)(tail * 44100) / 64;
    double sp = 0, se = 0, sl = 0; long ne = 0, nl = 0;
    int prev = 0;
    for (long b = 0; b < nplay + ntail; b++) {
        int16_t buf[64];
        for (int i = 0; i < 64; i++) buf[i] = b < nplay ? sig(kind, b * 64 + i) : 0;
        /* the core may move a scratch lease between calls (beta 4): every block in the other buffer, its bytes stale */
        if (a->fx.fast) { a->flip ^= 1; a->fx.fast = a->fastbuf[a->flip]; }
        reg->mono(&a->fx, buf, par);
        int nz = 0;
        for (int i = 0; i < 64; i++) {
            const int v = buf[i];
            if (v >= 32700 || v <= -32700) st.clip++;
            if (v) nz = 1;
            const int d = abs(v - prev); if (d > st.maxdiff) st.maxdiff = d; prev = v;
            if (b < nplay) sp += (double)v * v;
            else if (b < nplay + ntail / 4) { se += (double)v * v; ne++; }
            else if (b >= nplay + ntail - ntail / 4) { sl += (double)v * v; nl++; }
            if (keep) keep[b * 64 + i] = (int16_t)v;
        }
        if (nz) st.last_nonzero_block = (int)b;
    }
    st.n = (nplay + ntail) * 64;
    st.rms_play = sqrt(sp / (nplay * 64 > 0 ? nplay * 64 : 1));
    st.rms_tail_early = sqrt(se / (ne ? ne : 1));
    st.rms_tail_late = sqrt(sl / (nl ? nl : 1));
    return st;
}

static double corr(const int16_t *a, const int16_t *b, long n)
{
    double ab = 0, aa = 0, bb = 0;
    for (long i = 0; i < n; i++) { ab += (double)a[i] * b[i]; aa += (double)a[i] * a[i]; bb += (double)b[i] * b[i]; }
    return aa > 0 && bb > 0 ? ab / sqrt(aa * bb) : 1.0;
}

static void draw_page(const short *par, int owner)
{
    struct opus_fx_view v; memset(&v, 0, sizeof v);
    m_owner = owner;
    m_frame_begin();
    reg->view(par, &v);
    if (cmd_out) {
        for (int i = 0; i < 4; i++) fprintf(cmd_out, "T %d %s|%s\n", i, v.label[i], v.value[i]);
        fprintf(cmd_out, "C %s\n", v.caption ? v.caption : "");
    }
    m_frame_under(0);
}

/* ======================= the checks ======================= */
static int test(void)
{
    struct opl_self self = { sizeof(struct opl_self), "noladrift.rooms", "/yaffs2/mod/noladrift.rooms", 0 };
    CHECK(opl_init(&self) == 0 && reg, "opl_init registers the effect");
    CHECK(strcmp(reg->name, "rooms") == 0 && strlen(reg->name) <= 15, "name 'rooms'");
    CHECK(reg->size == sizeof(struct opus_effect), "struct size");
    for (int i = 0; i < 8; i++) CHECK(reg->defaults[i] >= reg->limits[i][0] && reg->defaults[i] <= reg->limits[i][1], "default %d inside its limits", i);
    for (int i = 4; i < 8; i++) CHECK(reg->limits[i][2] == 0, "parameter %d is not moved by encoders or the LFO", i);
    struct opus_need n0, n1; reg->need(0, &n0); reg->need(1, &n1);
    printf("info need: state %u, bulk %u (mono), %u (master), fast %u\n", n0.state, n0.bulk, n1.bulk, n0.fast);
    CHECK(n0.bulk == 66560 && n1.bulk == 67584 && n0.fast == sizeof(rm_scratch) && n0.fast <= 2048 && n0.fast_moves == OPUS_FAST_SCRATCH + 1,
          "memory: bulk sizes; the 1.5 KB fast part leased as scratch (fast_moves)");

    /* 1. silence in, silence out, every world, from the first block */
    for (int m = 0; m < 6; m++) {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[4] = (short)m; par[3] = 32767;
        run_stats st = run_mono(&a, par, 0, 3, 0, 0);
        CHECK(st.last_nonzero_block == 0 && st.rms_play == 0, "%s: silence stays exact silence", MN[m]);
        inst_free(&a);
    }

    /* 2. every world: plays, is not silent, decays to exact digital silence after the input stops */
    double tail_s[6];
    for (int m = 0; m < 6; m++) {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[4] = (short)m; par[3] = 32767;
        run_stats st = run_mono(&a, par, 2, 2, 40, 0);
        tail_s[m] = (st.last_nonzero_block + 1) * 64 / 44100.0 - 2.0;
        CHECK(st.rms_play > 300, "%s: the wet is heard (rms %.0f)", MN[m], st.rms_play);
        CHECK(st.rms_tail_late == 0 && tail_s[m] < 38, "%s: the tail dies to exact silence (%.1f s after the input)", MN[m], tail_s[m]);
        inst_free(&a);
    }

    /* 3. the six worlds are six different sounds: the same input, the wet outputs compared */
    {
        const long N = 4 * 44100 / 64 * 64;
        int16_t *o[6];
        for (int m = 0; m < 6; m++) {
            o[m] = malloc(N * 2);
            inst a; inst_make(&a, 0);
            short par[8]; memcpy(par, reg->defaults, sizeof par); par[4] = (short)m; par[3] = 32767;
            par[0] = 20000; par[1] = 20000; par[2] = 20000;
            run_mono(&a, par, 2, 4, 0, o[m]);
            inst_free(&a);
        }
        for (int i = 0; i < 6; i++) for (int j = i + 1; j < 6; j++) {
            const double c = corr(o[i], o[j], N);
            CHECK(fabs(c) < 0.8, "%s vs %s: distinct (correlation %.2f)", MN[i], MN[j], c);
        }
        for (int m = 0; m < 6; m++) free(o[m]);
    }

    /* 4. every parameter at its extremes, every world, with a loud worst-case input: stable and bounded */
    {
        const short vals[3] = { 0, 16384, 32767 };
        int combos = 0, bad = 0;
        for (int m = 0; m < 6; m++)
            for (int f = 0; f < 3; f++) for (int d = 0; d < 3; d++) for (int t = 0; t < 3; t++) for (int z = 0; z < 2; z++) {
                inst a; inst_make(&a, 0);
                short par[8] = { vals[f], vals[d], vals[t], 32767, (short)m, vals[(f + d) % 3], (short)z, 0 };
                run_stats st = run_mono(&a, par, f == 1 ? 5 : 4, 1.5, z ? 1.0 : 6.0, 0);
                combos++;
                /* bounded: the knee keeps every sample in range by construction; check it never sits clipped */
                const double clip_frac = (double)st.clip / st.n;
                const int grows = !z && t < 2 && st.rms_tail_late > st.rms_tail_early + 1;
                if (clip_frac > 0.25 || grows) {
                    bad++;
                    printf("  extreme %s f%d d%d t%d frz%d: clip %.3f tail %.0f -> %.0f\n", MN[m], f, d, t, z, clip_frac, st.rms_tail_early, st.rms_tail_late);
                }
                inst_free(&a);
            }
        CHECK(bad == 0, "extremes: %d combinations stable (no runaway, not stuck clipped)", combos);
    }

    /* 5. freeze holds the space and lets go */
    {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[3] = 32767;
        run_mono(&a, par, 2, 1, 0, 0);                  /* play, then freeze what the room holds */
        par[6] = 1;
        run_stats st = run_mono(&a, par, 0, 0, 8, 0);
        CHECK(st.rms_tail_late > 50, "freeze: the room still sounds 8 s after the input (rms %.0f)", st.rms_tail_late);
        st = run_mono(&a, par, 2, 1, 0, 0);
        CHECK(st.rms_play > 0, "freeze: plays while frozen");
        par[6] = 0;
        st = run_mono(&a, par, 0, 0, 40, 0);
        CHECK(st.rms_tail_late == 0, "freeze off: the held room dies away to silence");
        inst_free(&a);
    }

    /* 6. GATE: the gate shuts the tail, TIME at the top approaches a hold */
    {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[4] = RM_GATE; par[3] = 32767; par[1] = 0; par[2] = 32767;
        run_stats st = run_mono(&a, par, 3, 0.5, 2, 0);
        CHECK(st.rms_tail_late == 0, "gate: a short gate cuts the tail to silence after the hit");
        rm_state *s = (rm_state *)a.fx.state;
        CHECK(s->decay >= 32700, "gate: TIME at the top is a freeze-like loop gain (%d)", s->decay);
        inst_free(&a);
    }

    /* 7. clicks: a change (a knob jump, a new room) may not make a step larger than the sound's own steps on either
     *    side of it. Each world's own steps (GONG's sample-and-hold, DIGIT's crushed repeats) are measured first. */
    {
        const short A[4] = { 6000, 8000, 9000, 16384 }, B[4] = { 27000, 25000, 26000, 16384 };
        int worst_ratio_x100 = 0, nbad = 0;
        for (int ma = 0; ma < 6; ma++) for (int mb = 0; mb < 6; mb++) {
            int own = 0, jump = 0;
            for (int pass = 0; pass < 3; pass++) {
                inst a; inst_make(&a, 0);
                short par[8]; memcpy(par, reg->defaults, sizeof par);
                long n = 0; int prev = 0;
                for (int b = 0; b < 44100 * 2 / 64; b++) {
                    const int after = b >= 44100 / 64;           /* the change at 1 s */
                    const int use_b = pass == 1 ? 1 : (pass == 2 ? after : 0);
                    for (int k = 0; k < 4; k++) par[k] = use_b ? B[k] : A[k];
                    par[4] = (short)(use_b ? mb : ma);
                    int16_t buf[64];
                    for (int i = 0; i < 64; i++) buf[i] = sig(1, n++);
                    reg->mono(&a.fx, buf, par);
                    for (int i = 0; i < 64; i++) {
                        const int d = abs(buf[i] - prev); prev = buf[i];
                        if (b < 30) continue;
                        if (pass < 2 && d > own) own = d;
                        if (pass == 2 && after && b < 44100 / 64 + 120 && d > jump) jump = d;
                    }
                }
                inst_free(&a);
            }
            const int ratio = jump * 100 / (own ? own : 1);
            if (ratio > worst_ratio_x100) worst_ratio_x100 = ratio;
            if (jump > own * 3 / 2 + 64) { nbad++; printf("  click %s -> %s: step %d against its own %d\n", MN[ma], MN[mb], jump, own); }
        }
        printf("info clicks: worst step at a change %.2f x the sound's own largest step\n", worst_ratio_x100 / 100.0);
        CHECK(nbad == 0, "clicks: knob jumps and room changes make no step beyond the sound's own (36 pairs)");
    }

    /* 8. the master: true stereo out of a mono input, decorrelated sides */
    {
        inst a; inst_make(&a, 1);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[3] = 32767;
        const long N = 3 * 44100 / 64;
        int16_t *L = malloc(N * 128), *R = malloc(N * 128);
        for (long b = 0; b < N; b++) {
            int16_t l[64], r[64];
            for (int i = 0; i < 64; i++) l[i] = r[i] = sig(2, b * 64 + i);
            reg->stereo(&a.fx, l, r, par);
            memcpy(L + b * 64, l, 128); memcpy(R + b * 64, r, 128);
        }
        const double c = corr(L, R, N * 64);
        CHECK(c < 0.9, "master: left and right wet are distinct (correlation %.2f)", c);
        free(L); free(R); inst_free(&a);
    }

    /* 9. the shift layer */
    {
        short par[8]; memcpy(par, reg->defaults, sizeof par);
        CHECK(reg->shift_knob(par, 0, 1) == 1 && par[4] == 1, "shift + blue: next room");
        reg->shift_knob(par, 0, -2); CHECK(par[4] == 5, "shift + blue: wraps room -> gong");
        reg->shift_knob(par, 0, 1); CHECK(par[4] == 0, "shift + blue: wraps gong -> room");
        reg->shift_knob(par, 1, 40); CHECK(par[5] == 32767, "shift + green: tone clamps high");
        reg->shift_knob(par, 1, -40); CHECK(par[5] == 0, "shift + green: tone clamps low");
        reg->shift_knob(par, 2, 1); CHECK(par[6] == 1, "shift + white clockwise: freeze");
        reg->shift_knob(par, 2, -1); CHECK(par[6] == 0, "shift + white anticlockwise: release");
        memcpy(par, reg->defaults, sizeof par);
        reg->shift_knob(par, 3, 1); CHECK(par[7] == 1 && !memcmp(par, rm_presets[0].par, 16), "shift + orange: preset 1, all eight parameters");
        reg->shift_knob(par, 3, -1); CHECK(par[7] == 12, "shift + orange: wraps 1 -> 12");
        reg->shift_knob(par, 3, 1); CHECK(par[7] == 1, "shift + orange: wraps 12 -> 1");
        memcpy(par, reg->defaults, sizeof par);
        reg->shift_knob(par, 3, -1); CHECK(par[7] == 12, "shift + orange anticlockwise from none: preset 12");
        for (int i = 0; i < RM_PRESETS; i++) {
            int ok = rm_presets[i].par[7] == i + 1;
            for (int k = 0; k < 8; k++) ok &= rm_presets[i].par[k] >= reg->limits[k][0] && rm_presets[i].par[k] <= reg->limits[k][1];
            CHECK(ok, "preset %d (%s) inside the limits", i + 1, rm_presets[i].name);
        }
    }

    /* 10. every preset plays, stable */
    for (int i = 0; i < RM_PRESETS; i++) {
        inst a; inst_make(&a, 0);
        run_stats st = run_mono(&a, rm_presets[i].par, 2, 3, 3, 0);
        CHECK(st.rms_play > 300 && (double)st.clip / st.n < 0.01, "preset %d %s plays (rms %.0f)", i + 1, rm_presets[i].name, st.rms_play);
        inst_free(&a);
    }

    /* 11. the page: every room at its extremes and levels, inside the window, the core's colours, a bounded cost */
    {
        const short vals[3] = { 0, 16384, 32767 };
        int worst_prims = 0, frames_drawn = 0;
        inst a; inst_make(&a, 0);
        for (int m = 0; m < 6; m++) for (int f = 0; f < 3; f++) for (int d = 0; d < 3; d++) for (int t = 0; t < 3; t++) for (int lv = 0; lv < 2; lv++) {
            short par[8] = { vals[f], vals[d], vals[t], vals[(t + 1) % 3], (short)m, 16384, (short)lv, (short)(lv * 5) };
            /* levels: a block of loud input through the instance (or none) before each frame */
            int16_t buf[64];
            for (int k = 0; k < 4; k++) { for (int i = 0; i < 64; i++) buf[i] = lv ? sig(4, i) : 0; reg->mono(&a.fx, buf, par); }
            for (int fr = 0; fr < 3; fr++) {
                prims = 0; minx = miny = 99999; maxx = maxy = -99999;
                draw_page(par, 0);
                frames_drawn++;
                if (prims > worst_prims) worst_prims = prims;
            }
        }
        printf("info page: %d frames, worst %d primitives a frame, drawn within x %d..%d y %d..%d (last)\n", frames_drawn, worst_prims, minx, maxx, miny, maxy);
        CHECK(bad_place == 0, "page: everything within x 0..319, y 2..146 (%d outside)", bad_place);
        CHECK(bad_colour == 0, "page: only the core's colour ids (%d other)", bad_colour);
        CHECK(worst_prims < 400, "page: at most 400 primitives a frame (%d)", worst_prims);
        inst_free(&a);
    }

    /* 12a. the load governor: told the blocks are too heavy, it gets leaner, then rests (dry only), without a click;
     * told it is calm again, it comes back */
    {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[3] = 20000;
        rm_state *s = (rm_state *)a.fx.state;
        long n = 0; int prev = 0, worst_step = 0, own_step = 0, lean1 = 0, rest_dry = 1, rest_blocks = 0;
        double wet_back = 0;
        for (int b = 0; b < 3 * 689 + 2 * 4200 + 700; b++) {
            int16_t buf[64], in[64];
            for (int i = 0; i < 64; i++) in[i] = buf[i] = sig(2, n + i);
            n += 64;
            reg->mono(&a.fx, buf, par);
            const int phase = b < 689 ? 0 : (b < 2 * 689 ? 1 : (b < 2 * 689 + 2 * 4200 ? 2 : 3));
            for (int i = 0; i < 64; i++) {
                const int d = abs(buf[i] - prev); prev = buf[i];
                if (phase == 0) { if (d > own_step) own_step = d; } else if (d > worst_step) worst_step = d;
            }
            if (phase == 0 && b > 600) rm_load(s, 20000);
            else if (phase == 1) { rm_load(s, 80000); if (s->lean == 1) lean1++; }
            else if (phase == 2) {
                rm_load(s, b < 2 * 689 + 200 ? 80000 : 20000);
                if (s->rested && s->lean == 2) {
                    rest_blocks++;
                    /* dry only: what the dry gain makes of the input, through the knee */
                    for (int i = 0; i < 64; i++) if (buf[i] != knee(mq(in[i], s->dry_g))) rest_dry = 0;
                }
            } else for (int i = 0; i < 64; i++) wet_back += fabs((double)buf[i] - knee(mq(in[i], s->dry_g)));
        }
        CHECK(lean1 > 0, "governor: heavy blocks make it leaner (step 1 for %d blocks)", lean1);
        CHECK(rest_blocks > 100 && rest_dry, "governor: still heavy, it rests: dry only (%d blocks)", rest_blocks);
        CHECK(s->lean == 0 && !s->rested && wet_back > 1e5, "governor: calm again, the full room comes back");
        CHECK(worst_step <= own_step * 3 / 2 + 64, "governor: no click stepping down or back (%d against %d)", worst_step, own_step);
        inst_free(&a);
    }

    /* 12a'. the OP-1's ordinary cost (with its memory stalls, up to Opus's own allowance) never makes it back off:
     * 1.1.0 rested, dry only, at this load */
    {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[3] = 20000;
        rm_state *s = (rm_state *)a.fx.state;
        int leaned = 0; long n = 0;
        for (int b = 0; b < 4000; b++) {
            int16_t buf[64];
            for (int i = 0; i < 64; i++) buf[i] = sig(2, n + i);
            n += 64;
            reg->mono(&a.fx, buf, par);
            rm_load(s, (b % 9) ? 52000 : 66000);        /* busy, with peaks, still within Opus's limits */
            if (s->lean) leaned++;
        }
        CHECK(!leaned, "governor: an ordinary busy OP-1 (52,000 cycles, peaks of 66,000) keeps the full room");
        inst_free(&a);
    }

    /* 12c. behind the OS's effects, "silence" can be a small constant: it still sleeps, and the dry passes as it is */
    {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par);
        run_mono(&a, par, 2, 1, 0, 0);
        rm_state *s = (rm_state *)a.fx.state;
        int ok = 1;
        for (int b = 0; b < 6000 + 800; b++) {         /* the tail (about 6 s), then a second of the constant */
            int16_t buf[64];
            for (int i = 0; i < 64; i++) buf[i] = -37;
            reg->mono(&a.fx, buf, par);
            if (b > 6700) for (int i = 0; i < 64; i++) if (buf[i] != knee(mq(-37, s->dry_g))) ok = 0;
        }
        CHECK(s->idle >= 690 && ok, "sleep: a constant left by the OS's effects still lets it sleep, the dry untouched");
        inst_free(&a);
    }

    /* 12b. asleep in silence, awake at the first sound */
    {
        inst a; inst_make(&a, 0);
        short par[8]; memcpy(par, reg->defaults, sizeof par); par[3] = 32767;
        run_mono(&a, par, 2, 1, 12, 0);
        rm_state *s = (rm_state *)a.fx.state;
        CHECK(s->idle >= 690, "sleep: after its tail and a second of silence the room sleeps (idle %d)", s->idle);
        run_stats st = run_mono(&a, par, 2, 1, 0, 0);
        CHECK(s->idle == 0 && st.rms_play > 300, "sleep: the first sound wakes it (rms %.0f)", st.rms_play);
        inst_free(&a);
    }

    /* 12. no bulk memory (the pool full): the effect passes the sound through untouched */
    {
        rm_state s; int16_t buf[64], ref[64];
        rm_init(&s, 0, 0);
        for (int i = 0; i < 64; i++) ref[i] = buf[i] = sig(1, i);
        static rm_scratch w; rm_process(&s, buf, 0, reg->defaults, &w);
        CHECK(!memcmp(buf, ref, sizeof buf), "no memory: the sound passes through");
    }
    printf("info tails after 2 s of plucks at the defaults:");
    for (int m = 0; m < 6; m++) printf(" %s %.1f s", MN[m], tail_s[m]);
    printf("\n%s: %d checks, %d failed\n", fails ? "FAIL" : "PASS", checks, fails);
    return fails ? 1 : 0;
}

/* ======================= the simulator's reference ======================= */
/* scenario.h: the same blocks run on the PC (here) and as Blackfin code in the simulator (tests/bfin_sim) */
#include "../bfin_sim/scenario.h"
static void out_block(const int16_t *b, int n) { fwrite(b, 2, (size_t)n, stdout); }
static int dump(void)
{
    struct opl_self self = { sizeof(struct opl_self), "noladrift.rooms", "", 0 };
    opl_init(&self);
    inst a, b; inst_make(&a, 0); inst_make(&b, 1);
    scenario_run(reg, &a.fx, &b.fx, out_block);
    return 0;
}

/* ======================= render a score ======================= */
static int render(const char *in_path, const char *score_path, const char *out_path, const char *frames_path)
{
    struct opl_self self = { sizeof(struct opl_self), "noladrift.rooms", "", 0 };
    opl_init(&self);
    FILE *fi = fopen(in_path, "rb"), *fs = fopen(score_path, "r"), *fo = fopen(out_path, "wb");
    cmd_out = fopen(frames_path, "w");
    if (!fi || !fs || !fo || !cmd_out) { fprintf(stderr, "cannot open files\n"); return 2; }
    /* the score: "SECONDS par INDEX VALUE" (a jump), "SECONDS ramp INDEX VALUE SECONDS" (a turn), "SECONDS page on|off" */
    typedef struct { double t, dur; int kind, idx, val; } ev;
    ev evs[4096]; int ne = 0; char line[256];
    while (fgets(line, sizeof line, fs) && ne < 4096) {
        ev e = { 0, 0, 0, 0, 0 }; char k[16];
        if (line[0] == '#' || sscanf(line, "%lf %15s", &e.t, k) < 2) continue;
        if (!strcmp(k, "par")) { e.kind = 0; sscanf(line, "%*f %*s %d %d", &e.idx, &e.val); }
        else if (!strcmp(k, "ramp")) { e.kind = 1; sscanf(line, "%*f %*s %d %d %lf", &e.idx, &e.val, &e.dur); }
        else if (!strcmp(k, "page")) { e.kind = 2; e.val = strstr(line, " on") != 0; }
        else continue;
        evs[ne++] = e;
    }
    inst a; inst_make(&a, 1);
    short par[8]; memcpy(par, reg->defaults, sizeof par);
    double from[8], to[8], t0[8], t1[8];
    for (int i = 0; i < 8; i++) { from[i] = to[i] = par[i]; t0[i] = t1[i] = 0; }
    m_owner = 16;
    long blk = 0; int next_ev = 0; long next_frame = 0; int frame = 0, page_on = 1;
    int16_t io[128];
    while (fread(io, 4, 64, fi) == 64) {
        const double now = blk * 64 / 44100.0;
        while (next_ev < ne && evs[next_ev].t <= now) {
            ev *e = &evs[next_ev++];
            if (e->kind == 0) { par[e->idx] = (short)e->val; from[e->idx] = to[e->idx] = e->val; t1[e->idx] = 0; }
            else if (e->kind == 1) { from[e->idx] = par[e->idx]; to[e->idx] = e->val; t0[e->idx] = e->t; t1[e->idx] = e->t + e->dur; }
            else page_on = e->val;
        }
        for (int i = 0; i < 8; i++) if (t1[i] > 0) {
            double u = (now - t0[i]) / (t1[i] - t0[i]); if (u > 1) { u = 1; t1[i] = 0; }
            par[i] = (short)lround(from[i] + (to[i] - from[i]) * u);
        }
        int16_t l[64], r[64];
        for (int i = 0; i < 64; i++) { l[i] = io[2 * i]; r[i] = io[2 * i + 1]; }
        reg->stereo(&a.fx, l, r, par);
        for (int i = 0; i < 64; i++) { io[2 * i] = l[i]; io[2 * i + 1] = r[i]; }
        fwrite(io, 4, 64, fo);
        blk++;
        while (blk * 64 >= next_frame) {                       /* 30 frames a second */
            fprintf(cmd_out, "F %d %.4f", frame, now);
            for (int i = 0; i < 8; i++) fprintf(cmd_out, " %d", par[i]);
            fprintf(cmd_out, " %d\n", page_on);
            m_page = 1;
            draw_page(par, 16);
            frame++;
            next_frame = (long)((frame) * 44100.0 / 30.0);
        }
    }
    fclose(fi); fclose(fs); fclose(fo); fclose(cmd_out); cmd_out = 0;
    inst_free(&a);
    fprintf(stderr, "rendered %ld blocks, %d frames\n", blk, frame);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 2 && !strcmp(argv[1], "test")) return test();
    if (argc >= 2 && !strcmp(argv[1], "dump")) return dump();
    if (argc >= 6 && !strcmp(argv[1], "render")) return render(argv[2], argv[3], argv[4], argv[5]);
    fprintf(stderr, "usage: rooms_host test | dump | render IN.raw SCORE OUT.raw FRAMES.txt\n");
    return 2;
}
