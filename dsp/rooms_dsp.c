/* rooms_dsp.c: ROOMS - THE SPACES BETWEEN, the sound (see rooms_dsp.h and docs/DSP_ARCHITECTURE.md).
 *
 * One block (64 samples, 44.1 kHz) runs in three stages:
 *   1. the full-rate front: the world's own input stage (PEAK's resonant band-pass, WAVE's vibrato line), giving
 *      the signal the space hears;
 *   2. the half-rate space (22.05 kHz, two samples averaged in): ROOM's pre-delay and early reflections or DIGIT's
 *      crushed feedback echoes on the delay line, then the tank: four input allpasses into a figure-of-eight loop
 *      of two modulated allpasses, two delays, two damping low-passes and two more allpasses, four taps a side;
 *   3. the full-rate back: the wet interpolated back up, the world's own output stage (GATE's gate, GONG's
 *      aliasing and ring modulator, WAVE's vibrato-to-space blend, PEAK's direct band), the tone tilt, the dry/fx
 *      mix ramped sample by sample, a soft knee.
 * All integer: Q15 coefficients, 16-bit lines, 32-bit accumulators, products truncated toward zero inside loops so
 * every tail dies to exact digital silence. Nothing allocates, nothing waits, nothing calls out.
 *
 * Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#include "rooms_dsp.h"
#include "rooms_tables.h"

#ifndef RM_PROF
#define RM_PROF(stage) ((void)0)     /* tests/bfin_sim: cycles per stage */
#endif

#define TM (RM_TANK_WORDS - 1)
#define DM (RM_DLY_WORDS - 1)
#define VM (RM_VIB_WORDS - 1)
#define HALF (RM_BLOCK / 2)

/* saturate to 16 and 17 bits: one saturating shift and one arithmetic shift on the Blackfin, no constants */
#ifdef __bfin__
#define sat16(x) ((int32_t)__builtin_bfin_shl_fr1x32((x), 16) >> 16)
#define clampw(x) ((int32_t)__builtin_bfin_shl_fr1x32((x), 15) >> 15)
#else
static inline int32_t sat16(int32_t x) { return x > 32767 ? 32767 : (x < -32768 ? -32768 : x); }
static inline int32_t clampw(int32_t x) { return x > 65535 ? 65535 : (x < -65536 ? -65536 : x); }
#endif
#define MUL16(a, b) ((int32_t)(int16_t)(a) * (int16_t)(b))
static inline int32_t clampi(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : (x > hi ? hi : x); }
/* x / 32768 truncated toward zero (odd: no DC bias, no limit cycle) */
static inline int32_t t15(int32_t x) { return (x + (int32_t)((uint32_t)(x >> 31) >> 17)) >> 15; }
/* a * b / 32768 for -65536 <= a <= 65535, |b| <= 32767 */
static inline int32_t mq(int32_t a, int32_t b) { return t15(a * b); }
/* the same for |a| <= 32767: one 16 x 16 multiply on the Blackfin */
static inline int32_t mq16(int32_t a, int32_t b) { return t15(MUL16(a, b)); }
/* a one-pole step from y toward x by k (Q15); it always reaches x, so a silent input leaves it at exactly 0 */
static inline int32_t toward(int32_t y, int32_t x, int32_t k)
{
    const int32_t d = clampw(x - y), st = mq(d, k);
    return y + (st ? st : (d > 0) - (d < 0));
}
/* a * b / 2^n for a wide a (up to 2^24) and 0 <= b < 2^n: split so nothing overflows */
static inline int32_t mulw(int32_t a, int32_t b, int n) { return (a >> n) * b + (((a & ((1 << n) - 1)) * b) >> n); }

static inline int32_t lut(const int16_t *t, int32_t k)
{
    const int32_t i = k >> 8, f = k & 255;
    return t[i] + (((t[i + 1] - t[i]) * f) >> 8);
}
static inline int32_t lut32(const int32_t *t, int32_t k)
{
    const int32_t i = k >> 8, f = k & 255;
    return t[i] + (((t[i + 1] - t[i]) * f) >> 8);
}
static inline uint32_t lutu(const uint32_t *t, int32_t k)
{
    const int32_t i = k >> 8, f = k & 255;
    return t[i] + ((t[i + 1] - t[i]) >> 8) * (uint32_t)f;
}
/* sin(2 pi ph / 2^32), Q15, computed (no table: nothing to miss in the cache). A parabola and one correction term,
 * within about 0.1 % of a sine: for the LFOs and the ring modulator. */
static inline int32_t sine(uint32_t ph)
{
    const int32_t t = (int32_t)ph >> 16;                    /* -32768 .. 32767: -1 .. 1 half turns */
    const int32_t at = t < 0 ? -t : t;
    int32_t p = (t * (32768 - at)) >> 13;                    /* 4 t (1 - |t|) */
    if (p > 32767) p = 32767;
    const int32_t ap = p < 0 ? -p : p;
    return p + ((((p * ap) >> 15) - p) * 7373 >> 15);      /* + 0.225 (p |p| - p) */
}

static inline int32_t slew(int32_t cur, int32_t target, int32_t step)
{
    const int32_t d = target - cur;
    return cur + (d > step ? step : (d < -step ? -step : d));
}

/* ---------------------------------------------------------------- reset */

static void reset_voice(rm_state *s)
{
    s->twp = s->end_a = s->end_b = s->lp_a = s->lp_b = 0;
    s->tlfo = 0;
    s->dwp = 0; s->dc = 0;
    s->svf_lp = s->svf_bp = 0;
    s->env = s->gate = s->hold = 0;
    s->vwp = 0; s->vph = 0;
    s->rph = 0; s->dec_acc = 0; s->hold_l = s->hold_r = 0;
    s->wo_l = s->wo_r = s->tilt_l = s->tilt_r = 0;
    s->len_a1 = (L_DA1 * 32767) >> 7; s->len_b1 = (L_DB1 * 32767) >> 7;
    s->dly_q8 = s->er_q8 = s->svf_f0 = s->vdep0 = s->blend0 = s->tmod0 = -1;   /* taken from the first targets */
    s->clear = s->words;
}

void rm_init(rm_state *s, int16_t *bulk, int stereo)
{
    uint32_t *w = (uint32_t *)s;
    for (unsigned i = 0; i < sizeof(rm_state) / 4; i++) w[i] = 0;
    s->stereo = stereo ? 1 : 0;
    if (!bulk) return;                                /* no memory: rm_process passes the sound through */
    s->tank = bulk;
    s->dly = bulk + RM_TANK_WORDS;
    s->vib = s->dly + RM_DLY_WORDS;
    s->vib2 = s->stereo ? s->vib + RM_VIB_WORDS : s->vib;
    s->words = RM_BULK_WORDS(s->stereo);
    s->rest_g = 32767;
    s->er_gs = -1;
    s->mode = -1;                                     /* the first block picks the world (wg is 0) */
    reset_voice(s);
}

/* a slice of the bulk cleared per block: 2048 words, about 1,100 cycles; the space starts when it is clean */
static void clear_slice(rm_state *s)
{
    int32_t n = s->clear < 2048 ? s->clear : 2048;
    uint32_t *p = (uint32_t *)(s->tank + (s->words - s->clear));
    for (int32_t k = n >> 1; k > 0; k--) *p++ = 0;
    s->clear -= n;
}

/* ---------------------------------------------------------------- the worlds' settings, once a block */

static const int16_t er_gain_q15[4] = { 26214, -20316, 15729, -11796 };
static const int16_t er_mult[4] = { 16, 29, 45, 67 };      /* irregular spacing, x 1/16 */

static void coeffs(rm_state *s, int32_t *size)
{
    const int32_t f = s->sp[0], d = s->sp[1], t = s->sp[2];
    switch (s->mode) {
    case RM_ROOM:
        s->kin1 = 24576; s->kin2 = 20480; s->kdd1 = 22938; s->kdd2 = 16384;
        s->decay = lut(k_decay, t);
        s->damp = lut(k_damp, f);
        *size = 11469 + ((t * 21299) >> 15);             /* small room .. the whole building */
        s->tmod = 1024; s->tlfo_inc = 136348;            /* 4 samples at 0.7 Hz */
        s->tin = 11469; s->tout = 15000;
        s->dly_target = (d * 6615) >> 7;                 /* pre-delay 0 .. 300 ms, Q8 */
        s->er_step = 44 + ((*size * 397) >> 15);         /* reflections 2 .. 20 ms apart */
        s->er_gain = 18000;
        break;
    case RM_DIGIT:
        s->kin1 = 19661; s->kin2 = 16384; s->kdd1 = 16384; s->kdd2 = 13107;
        s->decay = lut(k_decay, t);
        s->damp = 22000;
        *size = 26214;
        s->tmod = 512; s->tlfo_inc = 77913;
        s->tin = 9830; s->tout = 14000;
        s->dly_target = lut32(k_digit_time, f);         /* 25 .. 720 ms */
        s->fb = (d * 31130) >> 15;                       /* feedback 0 .. 0.95 */
        s->crush_mask = ~((1 << (d >> 12)) - 1);         /* the repeats lose up to 7 bits */
        break;
    case RM_PEAK:
        s->kin1 = 24576; s->kin2 = 20480; s->kdd1 = 22938; s->kdd2 = 16384;
        s->decay = lut(k_decay, t);
        s->damp = 18000;
        *size = 29491;
        s->tmod = 1536; s->tlfo_inc = 97391;
        s->tin = 9830; s->tout = 24000;
        s->svf_f = lut(k_svf_f, f);
        s->svf_q = lut(k_svf_q, d);
        s->peak_dir = 26000;
        break;
    case RM_GATE:
        s->kin1 = 25559; s->kin2 = 22938; s->kdd1 = 22938; s->kdd2 = 16384;
        s->decay = lut(k_gate_decay, t);
        s->damp = lut(k_damp, f);
        *size = 24576;
        s->tmod = 512; s->tlfo_inc = 97391;
        s->tin = 13107; s->tout = 24000;
        s->hold_len = 1764 + ((d * 37926) >> 15);        /* hold 40 .. 900 ms */
        s->rel = 32767 / (64 + ((d * 8756) >> 15));      /* release 1.5 .. 200 ms */
        s->thresh = 1100;
        break;
    case RM_WAVE:
        s->kin1 = 22938; s->kin2 = 19661; s->kdd1 = 22938; s->kdd2 = 16384;
        s->decay = lut(k_decay, t);
        s->damp = 15000;
        *size = 32767;
        s->vinc = lutu(k_wave_rate, f);
        s->vdepth = (d * 200) >> 7;                       /* swing 0 .. 200 samples (4.5 ms), Q8 */
        s->tmod = 1024 + ((d * 5120) >> 15);             /* the space swings with it, 4 .. 24 samples */
        s->tlfo_inc = s->vinc;                           /* at half the vibrato's rate */
        s->tin = 9830; s->tout = 24000;
        s->blend = t;
        break;
    default: /* RM_GONG */ {
        s->kin1 = 25559; s->kin2 = 23593; s->kdd1 = 25559; s->kdd2 = 23593;
        s->decay = lut(k_decay, t);
        s->damp = 29491;
        *size = 11469;
        s->tmod = 0; s->tlfo_inc = 0;
        s->tin = 9830; s->tout = 14000;
        const int32_t c = f - 16384, a = clampi((c < 0 ? -c : c) * 2, 0, 32767);
        s->ramt = a;
        s->rpulse = c < 0;
        s->rinc = s->rpulse ? lutu(k_ring_pulse, a) : lutu(k_ring_sine, a);
        s->dec_q8 = 256 + ((a * 24) >> 7);               /* sample rate / 1 .. / 25 */
        s->bits = ~((1 << (a >> 12)) - 1);               /* and up to 7 bits gone */
        s->rdepth = d;
        break; }
    }
    /* freeze: the space keeps what it holds and hears nothing new */
    if (s->fz) {
        s->decay += mq(32700 - s->decay, s->fz);
        s->damp += mq(32767 - s->damp, s->fz);
        s->tin = mq(s->tin, 32767 - s->fz);
        if (s->mode == RM_DIGIT) s->fb += mq(32112 - s->fb, s->fz);
    }
}

/* ---------------------------------------------------------------- the block */

#define TK(o) tank[(wp + (o)) & TM]
#define DL(o) dly[(dwp + (o)) & DM]
static inline int32_t tread(const int16_t *tank, int32_t wp, int32_t base, int32_t q8)
{
    const int32_t o = base + (q8 >> 8), f = q8 & 255;
    return (MUL16(TK(o), 256 - f) + MUL16(TK(o + 1), f)) >> 8;     /* two 16 x 16 products */
}
static inline int32_t dread(const int16_t *dly, int32_t dwp, int32_t q8)
{
    const int32_t o = q8 >> 8, f = q8 & 255;
    return (MUL16(DL(o), 256 - f) + MUL16(DL(o + 1), f)) >> 8;
}
#define AP(B, L, g) do { const int32_t z_ = TK((B) + (L)); const int32_t w_ = sat16(acc - mq16(z_, (g))); \
                         TK(B) = (int16_t)w_; acc = z_ + mq16(w_, (g)); } while (0)


/* soft knee above -2.5 dBFS */
static inline int16_t knee(int32_t o)
{
    int32_t a = o < 0 ? -o : o;
    if (a > 24576) {
        const int32_t e = a - 24576;
        a = e < 16384 ? 24576 + (e >> 2) : 28672 + ((e - 16384) >> 4);
        if (a > 32767) a = 32767;
        o = o < 0 ? -a : a;
    }
    return (int16_t)o;
}

/* ---------------------------------------------------------------- the load governor */

/* Called by the glue after each block with what the block cost. RM_LOAD_OVER blocks of the last 64 above
 * RM_LOAD_HIGH (half of what Opus allows before it switches a plugin off): one step leaner (1: the tank's input
 * diffusion halved and ROOM's early reflections faded out; 2: the wet fades out and the space rests, dry only).
 * RM_LOAD_BACK blocks in a row below RM_LOAD_CALM: one step back. */
void rm_load(rm_state *s, uint32_t cycles)
{
    if (!cycles || !s->tank) return;
    s->over_hist[1] = (s->over_hist[1] << 1) | (s->over_hist[0] >> 31);
    s->over_hist[0] = (s->over_hist[0] << 1) | (cycles > RM_LOAD_HIGH);
    int n = 0;
    for (int k = 0; k < 2; k++) for (uint32_t h = s->over_hist[k]; h; h &= h - 1) n++;
    if (n >= RM_LOAD_OVER && s->lean < 2) { s->lean++; s->over_hist[0] = s->over_hist[1] = 0; s->calm = 0; }
    if (cycles < RM_LOAD_CALM) s->calm++; else s->calm = 0;
    if (s->calm >= RM_LOAD_BACK && s->lean > 0) { s->lean--; s->calm = 0; }
}

void rm_process(rm_state *s, int16_t *l, int16_t *r, const int16_t *par, rm_scratch *w)
{
    if (!s->tank) return;
    int16_t *const xm = w->xm, *const src = w->src, *const vl = w->vl, *const vr = w->vr;
    int32_t *const wl = w->wl, *const wr = w->wr;
    const int stereo = r != 0;

    /* parameters: smoothed (about 11 ms), the first block taken as they are */
    const int32_t want = clampi(par[4], 0, RM_MODES - 1);
    static const int8_t idx[5] = { 0, 1, 2, 3, 5 };
    for (int i = 0; i < 5; i++) {
        const int32_t p = clampi(par[idx[i]], 0, 32767);
        s->sp[i == 4 ? 5 : i] = s->mode < 0 ? p : s->sp[i == 4 ? 5 : i] + ((p - s->sp[i == 4 ? 5 : i]) >> 3);
    }
    s->fz += ((par[6] ? 32767 : 0) - s->fz) >> 4;
    if (s->fz < 64 && !par[6]) s->fz = 0;

    /* a new world: fade the wet out (17 ms), switch, clear the building, fade it in (23 ms) */
    if (want != s->mode) {
        s->wg -= 2730;
        if (s->wg <= 0) { s->wg = 0; s->mode = want; reset_voice(s); }
    } else if (!s->clear && s->wg < 32767) {
        s->wg += 2048;
        if (s->wg > 32767) s->wg = 32767;
    }

    /* the mix: dry full until the middle then down, wet up to the middle then full */
    const int32_t m = s->sp[3];
    const int32_t dg = m <= 16384 ? 32767 : (32767 - m) * 2;
    /* resting (the governor's step 2): the wet fades out, the space is cleared and waits; back, it fades in */
    if (s->lean >= 2) { s->rest_g -= 2048; if (s->rest_g < 0) s->rest_g = 0; }
    else if (!s->clear && s->rest_g < 32767) { s->rest_g += 2048; if (s->rest_g > 32767) s->rest_g = 32767; }
    if (s->lean >= 2 && s->rest_g == 0 && !s->rested) { s->rested = 1; reset_voice(s); }
    if (s->lean < 2) s->rested = 0;
    const int32_t wgm = mq(m >= 16384 ? 32767 : m * 2, mq(s->wg, s->rest_g));
    const int32_t dg0 = s->dry_g, wg0 = s->wet_g;
    s->dry_g = dg; s->wet_g = wgm;

    /* what the space hears: the input, mono, less its DC (tracked below about 3 Hz). The OS's own effects can leave a
     * small constant on silence; held out, the space still dies to exact zero and sleeps behind them. The dry is
     * untouched. */
    int32_t pk = 0, dc = s->dcin;
    for (int i = 0; i < RM_BLOCK; i++) {
        const int32_t x = stereo ? (l[i] + r[i]) >> 1 : l[i];
        dc = toward(dc, x, 16);
        xm[i] = (int16_t)sat16(x - dc);
        const int32_t a = xm[i] < 0 ? -xm[i] : xm[i];
        if (a > pk) pk = a;
    }
    s->dcin = dc;
    s->m_in = pk;

    /* asleep: a second of silence in and out, every line long since empty (its tails die to exact zero) and no
     * freeze holding anything. The building costs nothing until a sound arrives. */
    if (pk == 0 && s->m_wet == 0 && !par[6] && !s->fz && want == s->mode) { if (s->idle < 700) s->idle++; }
    else s->idle = 0;
    if (s->clear || s->idle >= 690 || s->rested) {    /* being cleaned, asleep or resting: dry only */
        if (s->clear) clear_slice(s);
        for (int i = 0; i < RM_BLOCK; i++) {
            const int32_t g = dg0 + (((dg - dg0) * i) >> 6);
            l[i] = knee(mq(l[i], g));
            if (stereo) r[i] = knee(mq(r[i], g));
        }
        s->m_wet = 0;
        return;
    }

    int32_t size = 32767;
    coeffs(s, &size);
    const int mode = s->mode;

    RM_PROF(0);
    /* ---- 1. the full-rate front ---- */
    if (mode == RM_PEAK) {
        int32_t lp = s->svf_lp, bp = s->svf_bp;
        if (s->svf_f0 < 0) { s->svf_f0 = s->svf_f; s->svf_q0 = s->svf_q; }
        const int32_t f0 = s->svf_f0, q0 = s->svf_q0, df = s->svf_f - f0, dq_ = s->svf_q - q0;
        s->svf_f0 = s->svf_f; s->svf_q0 = s->svf_q;
        for (int i = 0; i < RM_BLOCK; i++) {
            const int32_t f = f0 + ((df * i) >> 6), q = q0 + ((dq_ * i) >> 6);   /* the sweep, sample by sample */
            const int32_t gq = q * 2 > 16384 ? 16384 : q * 2;
            lp = clampi(lp + mulw(bp, f, 15), -(1 << 23), 1 << 23);
            const int32_t hp = clampi(xm[i] - lp - mulw(bp, q, 14), -(1 << 23), 1 << 23);
            bp = clampi(bp + mulw(hp, f, 15), -(1 << 23), 1 << 23);
            src[i] = (int16_t)sat16(mulw(bp, gq, 14));
        }
        if (pk == 0 && lp > -64 && lp < 64 && bp > -64 && bp < 64) lp = bp = 0;   /* settle to silence */
        s->svf_lp = lp; s->svf_bp = bp;
    } else if (mode == RM_WAVE) {
        int16_t *const vib = s->vib, *const vib2 = s->vib2;
        int32_t vwp = s->vwp;
        uint32_t ph = s->vph;
        const uint32_t inc = s->vinc;
        const int32_t d0 = s->vdep0 < 0 ? s->vdepth : s->vdep0;
        const int32_t d1 = slew(d0, s->vdepth, 512);          /* 2 samples of swing a block at most */
        s->vdep0 = d1;
        for (int i = 0; i < RM_BLOCK; i++) {
            const int32_t dep = d0 + (((d1 - d0) * i) >> 6);
            vwp = (vwp - 1) & VM;
            ph += inc;
            int32_t o = (220 << 8) + ((dep * sine(ph)) >> 15), oi = o >> 8, fr = o & 255, a, b;
            if (stereo) {
                vib[vwp] = l[i]; vib2[vwp] = r[i];
                a = vib[(vwp + oi) & VM]; b = vib[(vwp + oi + 1) & VM];
                vl[i] = (int16_t)(a + (((b - a) * fr) >> 8));
                o = (220 << 8) + ((dep * sine(ph + 0x40000000u)) >> 15); oi = o >> 8; fr = o & 255;
                a = vib2[(vwp + oi) & VM]; b = vib2[(vwp + oi + 1) & VM];
                vr[i] = (int16_t)(a + (((b - a) * fr) >> 8));
                src[i] = (int16_t)((vl[i] + vr[i]) >> 1);
            } else {
                vib[vwp] = xm[i];
                a = vib[(vwp + oi) & VM]; b = vib[(vwp + oi + 1) & VM];
                vl[i] = vr[i] = src[i] = (int16_t)(a + (((b - a) * fr) >> 8));
            }
        }
        s->vwp = vwp; s->vph = ph;
    } else {
        for (int i = 0; i < RM_BLOCK; i++) src[i] = xm[i];
    }

    RM_PROF(1);
    /* ---- 2. the half-rate space ---- */
    int32_t *const hu = w->hu, *const hx = w->hx;    /* what the tank hears; what is heard beside it */
    {
        /* 2a. the world's own half-rate stage, on the delay line */
        int16_t *const dly = s->dly;
        int32_t dwp = s->dwp;
        for (int t = 0; t < HALF; t++) { hu[t] = (src[2 * t] + src[2 * t + 1]) >> 1; hx[t] = 0; }
        if (mode == RM_ROOM) {
            int32_t dq = s->dly_q8 < 0 ? s->dly_target : s->dly_q8;
            const int32_t dt = s->dly_target;
            const int32_t eg_want = s->lean ? 0 : s->er_gain;     /* lean: the reflections fade out (and cost nothing) */
            const int32_t eg0 = s->er_gs < 0 ? eg_want : s->er_gs, eg = slew(eg0, eg_want, 1024);
            s->er_gs = eg;
            s->er_q8 = s->er_q8 < 0 ? s->er_step << 8 : slew(s->er_q8, s->er_step << 8, 64);
            int32_t eo[4];
            for (int k = 0; k < 4; k++) eo[k] = 256 + ((s->er_q8 * er_mult[k]) >> 4);   /* Q8, interpolated */
            for (int t = 0; t < HALF; t++) {
                dwp = (dwp - 1) & DM;
                dly[dwp] = (int16_t)hu[t];
                dq = slew(dq, dt, 16);                    /* pre-delay glides, 1/16 sample a sample */
                hu[t] = dread(dly, dwp, dq + 256);
                if (eg | eg0) {
                    int32_t er = 0;
                    for (int k = 0; k < 4; k++) er += mq16(dread(dly, dwp, dq + eo[k]), er_gain_q15[k]);
                    hx[t] = mq(clampw(er), eg == eg0 ? eg : eg0 + (((eg - eg0) * t) >> 5));
                }
            }
            s->dly_q8 = dq;
        } else if (mode == RM_DIGIT) {
            int32_t dq = s->dly_q8 < 0 ? s->dly_target : s->dly_q8, dc = s->dc;
            const int32_t dt = s->dly_target, fb = s->fb, cmask = s->crush_mask, keep_in = 32767 - s->fz;
            for (int t = 0; t < HALF; t++) {
                dwp = (dwp - 1) & DM;
                dq = slew(dq, dt, 64);                    /* a new time glides in, a quarter sample a sample */
                const int32_t e = dread(dly, dwp, dq);
                dc += (e * 256 - dc) >> 7;                /* DC blocker, Q8 */
                int32_t c = sat16(e - (dc >> 8));
                c = c >= 0 ? (c & cmask) : -((-c) & cmask);   /* crushed toward zero: no DC creeps in */
                dly[dwp] = (int16_t)sat16(mq16(hu[t], keep_in) + mq16(c, fb));
                hu[t] = hx[t] = e;
            }
            s->dly_q8 = dq; s->dc = dc;
        } else if (mode == RM_GONG) {
            for (int t = 0; t < HALF; t++) {              /* two short inharmonic combs: the chamber's metal */
                dwp = (dwp - 1) & DM;
                const int32_t y = sat16(hu[t] + mq16(DL(67), 17039) - mq16(DL(101), 13762));
                dly[dwp] = (int16_t)y;
                hu[t] = mq16(y, 13107);
            }
        }
        s->dwp = dwp;
    }
    {
        RM_PROF(2);
        /* 2b. the tank, the same building for every world, only its settings differ */
        int16_t *const tank = s->tank;
        int32_t wp = s->twp;
        int32_t end_a = s->end_a, end_b = s->end_b, lp_a = s->lp_a, lp_b = s->lp_b;
        uint32_t lfo = s->tlfo;
        const uint32_t linc8 = s->tlfo_inc * 8;
        const int32_t kin1 = s->kin1, kin2 = s->kin2, kdd1 = s->kdd1, kdd2 = s->kdd2;
        s->tmod0 = s->tmod0 < 0 ? s->tmod : slew(s->tmod0, s->tmod, 32);   /* the swing changes slowly */
        const int32_t decay = s->decay, damp = s->damp, tin = s->tin, tmod = s->tmod0, tout = s->tout;
        /* room size: the two first delays' reads, slewed (a quarter sample a block) */
        s->len_a1 = slew(s->len_a1, (L_DA1 * size) >> 7, 64);
        s->len_b1 = slew(s->len_b1, (L_DB1 * size) >> 7, 64);
        const int32_t la1 = s->len_a1, lb1 = s->len_b1;
        const int lean = s->lean;
        int32_t ma = 0, mb = 0;
        for (int t = 0; t < HALF; t++) {
            wp = (wp - 1) & TM;
            int32_t acc = mq(hu[t], tin);
            AP(B_AP0, L_AP0, kin1);
            AP(B_AP1, L_AP1, kin1);
            if (!lean) {                                  /* lean: two input allpasses, not four */
                AP(B_AP2, L_AP2, kin2);
                AP(B_AP3, L_AP3, kin2);
            }
            acc = clampw(acc);
            if (!(t & 7)) {                               /* the slow LFO, every 8 half-rate samples (0.36 ms) */
                lfo += linc8;
                ma = (tmod * sine(lfo)) >> 15; mb = (tmod * sine(lfo + 0x40000000u)) >> 15;
            }
            int32_t a, b, z, w;
            /* side A, fed by B's end */
            a = clampw(acc + mq16(sat16(end_b), decay));
            z = tread(tank, wp, B_APA, (L_APA << 8) + ma);
            w = sat16(a + mq16(z, kdd1)); TK(B_APA) = (int16_t)w; a = z - mq16(w, kdd1);
            TK(B_DA1) = (int16_t)sat16(a);
            z = tread(tank, wp, B_DA1, la1);
            lp_a = toward(lp_a, z, damp);
            a = mq16(lp_a, decay);
            z = TK(B_APA2 + L_APA2); w = sat16(a - mq16(z, kdd2)); TK(B_APA2) = (int16_t)w; a = z + mq16(w, kdd2);
            TK(B_DA2) = (int16_t)sat16(a);
            const int32_t na = TK(B_DA2 + L_DA2);
            /* side B, fed by A's end */
            b = clampw(acc + mq16(sat16(end_a), decay));
            z = tread(tank, wp, B_APB, (L_APB << 8) + mb);
            w = sat16(b + mq16(z, kdd1)); TK(B_APB) = (int16_t)w; b = z - mq16(w, kdd1);
            TK(B_DB1) = (int16_t)sat16(b);
            z = tread(tank, wp, B_DB1, lb1);
            lp_b = toward(lp_b, z, damp);
            b = mq16(lp_b, decay);
            z = TK(B_APB2 + L_APB2); w = sat16(b - mq16(z, kdd2)); TK(B_APB2) = (int16_t)w; b = z + mq16(w, kdd2);
            TK(B_DB2) = (int16_t)sat16(b);
            end_b = TK(B_DB2 + L_DB2);
            end_a = na;
            /* four taps a side (one sum for a mono slot) */
            if (stereo) {
                wl[t] = mq(clampw(TAPS_L()), tout) + hx[t];
                wr[t] = mq(clampw(TAPS_R()), tout) + hx[t];
            } else {
                wl[t] = mq(clampw((TAPS_L() + TAPS_R()) >> 1), tout) + hx[t];
            }
        }
        s->twp = wp;
        s->end_a = end_a; s->end_b = end_b; s->lp_a = lp_a; s->lp_b = lp_b; s->tlfo = lfo;
    }

    RM_PROF(3);
    /* ---- 3. the full-rate back (one channel for a mono slot) ---- */
    int32_t *const A = w->A, *const Bc = w->B;
    {
        int32_t wo_l = s->wo_l, wo_r = s->wo_r;
        for (int t = 0; t < HALF; t++) {                 /* back to the full rate: half way, then the new sample */
            A[2 * t] = (wo_l + wl[t]) >> 1; A[2 * t + 1] = wo_l = wl[t];
            if (stereo) { Bc[2 * t] = (wo_r + wr[t]) >> 1; Bc[2 * t + 1] = wo_r = wr[t]; }
        }
        s->wo_l = wo_l; s->wo_r = wo_r;
    }
    const int nch = stereo ? 2 : 1;
    switch (mode) {
    case RM_PEAK: {                                       /* the band itself, at the full rate, beside its space */
        const int32_t k = s->peak_dir;
        for (int i = 0; i < RM_BLOCK; i++) { const int32_t d = mq16(src[i], k); A[i] += d; Bc[i] += d; }
        break; }
    case RM_WAVE: {                                       /* the vibrato, blended into its space by TIME */
        const int32_t bl0 = s->blend0 < 0 ? s->blend : s->blend0, dbl = s->blend - bl0;
        s->blend0 = s->blend;
        for (int i = 0; i < RM_BLOCK; i++) {
            const int32_t bl = bl0 + ((dbl * i) >> 6);
            A[i] = vl[i] + mq(clampw(A[i] - vl[i]), bl);
            if (stereo) Bc[i] = vr[i] + mq(clampw(Bc[i] - vr[i]), bl);
        }
        break; }
    case RM_GATE: {                                       /* the gate: open on a hit, hold, shut */
        int32_t env = s->env, gate = s->gate, hold = s->hold;
        const int32_t th = s->thresh, hl = s->hold_len, rel = s->rel;
        for (int i = 0; i < RM_BLOCK; i++) {
            const int32_t x = xm[i] < 0 ? -xm[i] : xm[i];
            env = x > env ? x : env - ((env >> 10) + 1);
            if (env < 0) env = 0;
            if (env > th) hold = hl; else if (hold > 0) hold--;
            if (hold > 0) { gate += 1024; if (gate > 32767) gate = 32767; }
            else { gate -= rel; if (gate < 0) gate = 0; }
            A[i] = mq(clampw(A[i]), gate);
            if (stereo) Bc[i] = mq(clampw(Bc[i]), gate);
        }
        s->env = env; s->gate = gate; s->hold = hold;
        break; }
    case RM_GONG: {                                       /* aliasing (sample-and-hold, lost bits) .. ring modulation */
        uint32_t rph = s->rph;
        int32_t dacc = s->dec_acc;
        int32_t hold[2] = { s->hold_l, s->hold_r };
        const int32_t dec = s->dec_q8, bits = s->bits, ramt = s->ramt, rd = s->rdepth, pulse = s->rpulse;
        const uint32_t rinc = s->rinc;
        for (int i = 0; i < RM_BLOCK; i++) {
            rph += rinc;
            int32_t mo = sine(rph);
            if (pulse) mo = clampi(mo * 4, -32767, 32767);
            const int32_t g = (32767 - ramt) + mq16(mo, ramt);
            int take = 1;
            if (dec > 256) { dacc += 256; take = dacc >= dec; if (take) dacc -= dec; }
            for (int c = 0; c < nch; c++) {
                int32_t *const w = c ? Bc : A;
                const int32_t v = sat16(w[i]);
                if (take) hold[c] = v & bits;
                w[i] = hold[c] + mq(mq16(v, g) - hold[c], rd);
            }
        }
        s->rph = rph; s->dec_acc = dacc; s->hold_l = hold[0]; s->hold_r = hold[1];
        break; }
    default: break;
    }
    RM_PROF(4);
    /* tone (a one-pole split near 1.4 kHz, the highs times 0 .. 2; skipped while flat), the mix ramped across the
     * block, the knee */
    const int32_t tilt = s->sp[5];
    const int flat = tilt > 16128 && tilt < 16640;
    const int32_t sd = ((dg - dg0) * 1024) >> 6, sw = ((wgm - wg0) * 1024) >> 6;   /* ramps, Q10 a sample */
    int32_t wpk = 0;
    for (int c = 0; c < nch; c++) {
        int32_t *const w = c ? Bc : A;
        int16_t *const o = c ? r : l;
        int32_t tl = c ? s->tilt_r : s->tilt_l;
        int32_t gd = dg0 * 1024, gw = wg0 * 1024;
        for (int i = 0; i < RM_BLOCK; i++) {
            int32_t a = clampw(w[i]);
            if (flat) tl = a;
            else { tl = toward(tl, a, 6000); a = clampw(tl + 2 * mq(clampw(a - tl), tilt)); }
            const int32_t aa = a < 0 ? -a : a;
            if (aa > wpk) wpk = aa;
            o[i] = knee((MUL16(o[i], gd >> 10) >> 15) + ((a * (gw >> 10)) >> 15));
            gd += sd; gw += sw;
        }
        if (c) s->tilt_r = tl; else s->tilt_l = tl;
    }
    s->m_wet = wpk;
    RM_PROF(5);
}
