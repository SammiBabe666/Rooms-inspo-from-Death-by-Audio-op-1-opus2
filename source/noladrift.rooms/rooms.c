/* noladrift.rooms: ROOMS - THE SPACES BETWEEN, a native Opus 2 effect type ("rooms") for the original OP-1's
 * synth, drum and master. Six processing worlds: room, digit, peak, gate, wave, gong. By Nola Drift.
 *
 * This file is the platform glue only: the Opus effect type, its page and its shift layer. The sound is
 * dsp/rooms_dsp.c, the page art interface/rooms_page.c, the presets presets/rooms_presets.h; all are compiled into
 * this one translation unit (the kit builds the .c files of this folder).
 *
 *   blue   FREQ    green  DEPTH    white  TIME    orange  DRY/FX          (parameters 0-3, the encoders)
 *   on its page, with shift held:
 *   shift + blue    choose the room (MODE, parameter 4)
 *   shift + green   TONE: the wet's tilt, dark .. bright (parameter 5)
 *   shift + white   FREEZE: clockwise holds the space, anticlockwise lets it go (parameter 6)
 *   shift + orange  the presets, 1 .. 12 (all parameters; parameter 7 remembers which)
 * Parameters 4-7 have step 0, so neither the plain encoders nor the OS's LFO move them; the OS saves all eight
 * with the sound. The OS's LFO can move FREQ, DEPTH, TIME and DRY/FX (the expression-style modulation the OP-1
 * offers an effect).
 *
 * Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#include <stdint.h>
#include "opus_plugin.h"
#include "../../dsp/rooms_dsp.c"
#include "../../interface/rooms_page.c"
#include "../../presets/rooms_presets.h"

/* ======================= the audio ======================= */

/* What the page shows of each position's instance (0 synth, 1 drum, 2 master), written by the audio after each
 * block and read by the display: single words, never read back by the sound. */
static volatile struct { int32_t in, wet, gate, load; uint32_t phase, blocks; } seen[3];

static void publish(int pos, const rm_state *s)
{
    seen[pos].in = s->m_in;
    seen[pos].wet = s->m_wet;
    seen[pos].gate = s->gate;
    seen[pos].phase = s->vph;
    seen[pos].load = s->rested ? 2 : s->lean;      /* the governor's step, for the caption */
    seen[pos].blocks++;
}

/* One block's working arrays (1.5 KB): the instance's `fast` part, which the core leases as scratch (Opus 2 beta 4,
 * core 2.21: fast memory goes to the instances that play, by priority, and back when they stop). Read at every call;
 * this one only if the core gave none. */
static rm_scratch scratch_ram;
static inline rm_scratch *scratch_of(const struct opus_fx *fx) { return fx->fast ? (rm_scratch *)fx->fast : &scratch_ram; }

/* the CPU's cycle counter, to measure each block as the core does (the load governor, rm_load) */
#if defined(__bfin__) && !defined(ROOMS_NO_GOVERNOR)   /* tests/bfin_sim's byte-for-byte run leaves it out */
static inline uint32_t cycles_now(void) { uint32_t c; __asm__ volatile("%0 = CYCLES;" : "=d"(c)); return c; }
#else
static inline uint32_t cycles_now(void) { return 0; }
#endif

static void need(int stereo, struct opus_need *n)
{
    n->state = sizeof(rm_state);
    n->bulk = RM_BULK_WORDS(stereo) * 2;           /* 66,560 bytes mono, 67,584 the master */
    n->fast = sizeof(rm_scratch);
    n->fast_moves = OPUS_FAST_SCRATCH + 1;          /* nothing kept across calls: the core may move or lend it */
}

static void init(struct opus_fx *fx)
{
    rm_init((rm_state *)fx->state, (int16_t *)fx->bulk, fx->stereo);
}

static void mono(struct opus_fx *fx, short *buf, const short *par)
{
    const uint32_t t0 = cycles_now();
    rm_process((rm_state *)fx->state, buf, 0, par, scratch_of(fx));
    rm_load((rm_state *)fx->state, cycles_now() - t0);
    publish(opus_instrument_now() == 1 ? 1 : 0, (const rm_state *)fx->state);
}

static void stereo(struct opus_fx *fx, short *l, short *r, const short *par)
{
    const uint32_t t0 = cycles_now();
    rm_process((rm_state *)fx->state, l, r, par, scratch_of(fx));
    rm_load((rm_state *)fx->state, cycles_now() - t0);
    publish(2, (const rm_state *)fx->state);
}

/* ======================= the page (display thread) ======================= */

static volatile uint32_t frames;
static uint32_t view_frame = 0x80000000u, caption_until;
static int view_owner = -1, last_preset = -1, last_pos = -1;
static short page_par[8];
static int16_t hist[RP_HIST];
static uint32_t last_blocks;

static void frame_begin(void) { frames++; }

static int clamp_par(int v) { return v < 0 ? 0 : (v > 32767 ? 32767 : v); }
static int pct(int v) { return clamp_par(v) * 99 / 32767; }

/* text without a C library: the OP-1's font draws a-z as capitals, digits and . - + as they are */
static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *put_i(char *p, int v)
{
    char b[12]; int n = 0;
    if (v < 0) { *p++ = '-'; v = -v; }
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static void fmt_pct(char *p, int v) { put_i(p, pct(v)); }
static void fmt_hz(char *p, int hz)
{
    if (hz < 1000) { put_s(put_i(p, hz), "hz"); return; }
    p = put_i(p, hz / 1000); *p++ = '.'; put_s(put_i(p, (hz % 1000) / 100), "k");
}
static void fmt_tenths(char *p, int ds, const char *unit)
{
    p = put_i(p, ds / 10); *p++ = '.'; put_s(put_i(p, ds % 10), unit);
}
static void fmt_ms(char *p, int ms) { put_s(put_i(p, ms), "ms"); }

static const char *const mode_name[RM_MODES] = { "01 room", "02 digit", "03 peak", "04 gate", "05 wave", "06 gong" };
static const char *const labels[RM_MODES][4] = {
    { "tone", "predelay", "decay", "dry/fx" },
    { "time", "feedback", "reverb", "dry/fx" },
    { "freq", "resonance", "reverb", "dry/fx" },
    { "tone", "gate", "time", "dry/fx" },
    { "speed", "depth", "space", "dry/fx" },
    { "mod", "alias/ring", "reverb", "dry/fx" },
};

static int owner_pos(int o);

/* time for the caption: frames are no clock (beta 4 draws a still page only every fourth frame), the CPU's cycle
 * counter is (400 cycles a microsecond). On a PC, a frame stands for 35 ms. */
#ifdef __bfin__
static inline uint32_t clock_now(void) { uint32_t c; __asm__ volatile("%0 = CYCLES;" : "=d"(c)); return c; }
#else
static inline uint32_t clock_now(void) { return frames * 14000000u; }
#endif
#define CAPTION_CYCLES 800000000u                      /* 2 s */

static void view(const short *par, struct opus_fx_view *v)
{
    static char value[4][12], caption[40];
    const int mode = par[4] < 0 ? 0 : (par[4] >= RM_MODES ? RM_MODES - 1 : par[4]);
    const int f = clamp_par(par[0]), d = clamp_par(par[1]), t = clamp_par(par[2]);
    switch (mode) {
    case RM_ROOM:
        fmt_hz(value[0], show_damp_hz[f >> 8]); fmt_ms(value[1], d * 300 / 32767);
        fmt_tenths(value[2], show_decay_ds[t >> 8], "s"); break;
    case RM_DIGIT:
        fmt_ms(value[0], show_digit_ms[f >> 8]); put_i(value[1], d * 95 / 32767);
        fmt_tenths(value[2], show_decay_ds[t >> 8], "s"); break;
    case RM_PEAK:
        fmt_hz(value[0], show_svf_hz[f >> 8]); fmt_pct(value[1], d);
        fmt_tenths(value[2], show_decay_ds[t >> 8], "s"); break;
    case RM_GATE:
        fmt_hz(value[0], show_damp_hz[f >> 8]); fmt_ms(value[1], 40 + d * 860 / 32767);
        if (t > 27852) put_s(value[2], "hold"); else fmt_pct(value[2], t);
        break;
    case RM_WAVE: {
        const int c = show_wave_chz[f >> 8];
        char *p = put_i(value[0], c / 100); *p++ = '.';
        if (c % 100 < 10) *p++ = '0';
        put_s(put_i(p, c % 100), "hz");
        fmt_pct(value[1], d); fmt_pct(value[2], t); break; }
    default: {
        const int c = f - 16384, a = (c < 0 ? -c : c) * 2 > 32767 ? 32767 : (c < 0 ? -c : c) * 2;
        if (a < 1024) put_s(value[0], "0");
        else { value[0][0] = c < 0 ? '-' : '+'; fmt_hz(value[0] + 1, c < 0 ? show_pulse_hz[a >> 8] : show_ring_hz[a >> 8]); }
        fmt_pct(value[1], d); fmt_tenths(value[2], show_decay_ds[t >> 8], "s"); break; }
    }
    fmt_pct(value[3], par[3]);
    for (int i = 0; i < 4; i++) { v->label[i] = labels[mode][i]; v->value[i] = value[i]; }
    for (int i = 0; i < 8; i++) page_par[i] = par[i];
    /* the caption: the room's number and name; a recalled preset's name for about two seconds */
    if (par[7] != last_preset) { if (last_preset >= 0 && par[7] >= 1) caption_until = clock_now() + CAPTION_CYCLES; last_preset = par[7]; }
    char *p = caption;
    if ((int32_t)(caption_until - clock_now()) > 0 && par[7] >= 1 && par[7] <= RM_PRESETS) {
        p = put_i(put_s(p, "p"), par[7]); p = put_s(p, " "); put_s(p, rm_presets[par[7] - 1].name);
    } else {
        p = put_s(p, mode_name[mode]);
        if (par[6]) p = put_s(p, "  frozen");
        /* the load governor stepping down shows, so a lighter or dry room is never a mystery */
        const int ld = seen[owner_pos(opus_fx_owner())].load;
        if (ld) put_s(p, ld > 1 ? "  cpu: resting" : "  cpu: lean");
    }
    v->waves = 0;                                   /* the middle is the room (frame_under) */
    v->caption = caption;
    view_owner = opus_fx_owner();
    view_frame = frames;
}

/* the effect page's owner (0-7 the synth's slots, 8-15 the drum's, 16 the master) as a position */
static int owner_pos(int o) { return o >= 16 ? 2 : (o >= 8 ? 1 : 0); }

static void frame_under(unsigned short *buf)
{
    (void)buf;
    if (!opus_fx_page_shown() || frames - view_frame > 2 || opus_fx_owner() != view_owner) return;
    const int pos = owner_pos(view_owner);
    if (pos != last_pos) { for (int k = 0; k < RP_HIST; k++) hist[k] = 0; last_pos = pos; last_blocks = seen[pos].blocks; }
    const uint32_t b = seen[pos].blocks;
    const int fresh = b != last_blocks;             /* the instance ran since the last frame */
    last_blocks = b;
    for (int k = RP_HIST - 1; k > 0; k--) hist[k] = hist[k - 1];
    hist[0] = (int16_t)(fresh ? (seen[pos].wet > 32767 ? 32767 : seen[pos].wet) : 0);
    rp_view v;
    v.mode = page_par[4] < 0 ? 0 : (page_par[4] >= RM_MODES ? RM_MODES - 1 : page_par[4]);
    for (int i = 0; i < 8; i++) v.par[i] = page_par[i];
    v.in = fresh ? seen[pos].in : 0;
    v.wet = hist[0];
    v.gate = fresh ? seen[pos].gate : 0;
    v.phase = seen[pos].phase;
    v.hist = hist;
    v.frame = frames;
    v.frozen = page_par[6] != 0;
    rp_draw(&v);
}

/* ======================= the shift layer (key thread) ======================= */

static int shift_knob(short *par, int encoder, int detents)
{
    switch (encoder) {
    case 0: {                                       /* the room */
        int m = (par[4] < 0 ? 0 : par[4]) + detents % RM_MODES;
        par[4] = (short)(((m % RM_MODES) + RM_MODES) % RM_MODES);
        return 1; }
    case 1:                                         /* tone */
        par[5] = (short)clamp_par(par[5] + detents * 1024);
        return 1;
    case 2:                                         /* freeze */
        if (detents > 0) par[6] = 1; else if (detents < 0) par[6] = 0;
        return 1;
    case 3: {                                       /* the presets */
        if (!detents) return 1;
        int i = (par[7] < 1 || par[7] > RM_PRESETS ? (detents > 0 ? 0 : 1) : par[7]) + detents % RM_PRESETS;
        i = ((i - 1) % RM_PRESETS + RM_PRESETS) % RM_PRESETS;
        for (int k = 0; k < 8; k++) par[k] = rm_presets[i].par[k];
        return 1; }
    }
    return 0;
}

/* ======================= the type ======================= */

/* One detent turns FREQ .. DRY/FX by 1024 (step 8192, as the starter pack's rows: 32 detents end to end); shift turns
 * are this type's own layer (shift_knob). */
static const struct opus_effect ROOMS = {
    .size = sizeof(struct opus_effect),
    .name = "rooms",
    .defaults = { 18000, 6000, 24000, 14000, RM_ROOM, 16384, 0, 0 },
    .limits = { { 0, 32767, 8192 }, { 0, 32767, 8192 }, { 0, 32767, 8192 }, { 0, 32767, 8192 },
                { 0, RM_MODES - 1, 0 }, { 0, 32767, 0 }, { 0, 1, 0 }, { 0, RM_PRESETS, 0 } },
    .need = need,
    .init = init,
    .mono = mono,
    .stereo = stereo,
    .view = view,
    .shift_knob = shift_knob,
};

/* The compiler may emit calls to these (a struct copy, a cleared array); the core exports neither. */
#ifdef __bfin__
#define NO_LIBCALL __attribute__((optimize("no-tree-loop-distribute-patterns")))
NO_LIBCALL void *memset(void *d, int c, unsigned n);
NO_LIBCALL void *memcpy(void *d, const void *s, unsigned n);
void *memset(void *d, int c, unsigned n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif

int opl_init(struct opl_self *self)
{
    if (opus_effect_register(self, &ROOMS) < 0) return -1;
    opus_on_frame_begin(self, frame_begin);
    opus_on_frame_under(self, frame_under);
    return 0;
}
