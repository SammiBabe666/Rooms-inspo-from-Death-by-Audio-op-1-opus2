/* rooms_dsp.h: ROOMS - THE SPACES BETWEEN, the sound. Six processing worlds in one fixed-point effect.
 *
 * Portable C (stdint only, no C library, no floating point, no allocation): the same file is compiled for the
 * OP-1's Blackfin by the Opus plugin kit and for a PC by the host tests. It knows nothing of Opus: the plugin glue
 * (source/noladrift.rooms/rooms.c) hands it the instance's memory and the eight parameters.
 *
 *   par[0] FREQ  (blue)    par[1] DEPTH (green)   par[2] TIME (white)   par[3] DRY/FX (orange)     0..32767
 *   par[4] MODE  0 room, 1 digit, 2 peak, 3 gate, 4 wave, 5 gong
 *   par[5] TONE  wet tilt, 0 dark .. 16384 flat .. 32767 bright (the shift layer)
 *   par[6] FREEZE 0 / 1 (the shift layer)
 *   par[7] the preset last recalled (the page's caption only; the sound ignores it)
 *
 * Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#ifndef ROOMS_DSP_H
#define ROOMS_DSP_H
#include <stdint.h>

#define RM_BLOCK 64
enum { RM_ROOM, RM_DIGIT, RM_PEAK, RM_GATE, RM_WAVE, RM_GONG, RM_MODES };

/* one instance's bulk memory, in 16-bit words: the tank ring, the half-rate delay line, the vibrato line(s) */
#define RM_TANK_WORDS 16384
#define RM_DLY_WORDS  16384
#define RM_VIB_WORDS  512              /* the vibrato reads at most 421 samples back */
#define RM_BULK_WORDS(stereo) (RM_TANK_WORDS + RM_DLY_WORDS + RM_VIB_WORDS * ((stereo) ? 2 : 1))

typedef struct {
    int16_t *tank, *dly, *vib, *vib2;
    int32_t stereo, words;
    int32_t clear;                      /* words of bulk still to clear (lazy, a slice a block); wet is muted */
    int32_t mode;                       /* the world that plays */
    int32_t wg;                         /* the wet's fade, Q15: down to 0 on a mode change, up again after */
    int32_t sp[6];                      /* smoothed parameters 0-3 and 5 */
    int32_t fz;                         /* freeze amount, Q15, smoothed */
    int32_t dry_g, wet_g;               /* the last block's mix gains (ramped sample by sample) */
    /* tank */
    int32_t twp, end_a, end_b, lp_a, lp_b;
    uint32_t tlfo, tlfo_inc;
    int32_t kin1, kin2, kdd1, kdd2, decay, damp, tin, tmod, tmod0;  /* tmod: swing, Q8 samples; tmod0 slewed */
    int32_t len_a1, len_b1;                                  /* the first delays' read lengths, Q8, slewed (room size) */
    int32_t tout;                                            /* tank output gain, Q15 */
    /* the half-rate delay line: ROOM's pre-delay and reflections, DIGIT's echoes */
    int32_t dwp, dly_q8, dly_target, er_step, er_q8, er_gain, fb, crush_mask, dc;
    /* PEAK */
    int32_t svf_lp, svf_bp, svf_f, svf_q, svf_f0, svf_q0, peak_dir;  /* f0, q0: the last block's, ramped from */
    /* GATE */
    int32_t env, gate, hold, hold_len, rel, thresh;
    /* WAVE */
    int32_t vwp;
    uint32_t vph, vinc;
    int32_t vdepth, vdep0, blend, blend0;  /* vdep0: the swing now, slewed toward vdepth */
    /* GONG */
    uint32_t rph, rinc;
    int32_t rpulse, ramt, rdepth, dec_q8, dec_acc, hold_l, hold_r, bits;
    /* output */
    int32_t wo_l, wo_r, tilt_l, tilt_r, tilt;
    /* levels for the page (written each block, never read back by the sound) */
    int32_t m_in, m_wet;
    int32_t idle;                       /* blocks of silence in and out: past a second it sleeps */
    int32_t dcin;                       /* the input's DC (a constant the OS's effects may leave on silence), held out of the space */
    /* the load governor (rm_load): 0 full, 1 lean, 2 resting (dry only until the CPU is calm again) */
    int32_t lean, rest_g, rested, er_gs, calm;
    uint32_t over_hist[2];              /* the last 64 blocks: 1 where a block cost more than RM_LOAD_HIGH */
} rm_state;

/* one block's working arrays: kept off the audio stack (the glue puts them in fast memory when it can get it) */
typedef struct {
    int16_t xm[RM_BLOCK], src[RM_BLOCK], vl[RM_BLOCK], vr[RM_BLOCK];
    int32_t wl[RM_BLOCK / 2], wr[RM_BLOCK / 2], hu[RM_BLOCK / 2], hx[RM_BLOCK / 2];
    int32_t A[RM_BLOCK], B[RM_BLOCK];
} rm_scratch;

/* the governor's thresholds, cycles a block. Opus holds an unmeasured plugin to 58,052 and switches it off when it
 * goes a quarter over (72,565) in 8 of the last 64 blocks. ROOMS steps down only when it is close to that: 4 blocks
 * of the last 64 above RM_LOAD_HIGH. (1.1.0 stepped down at 46,000 in 3 of 16, which the OP-1's real memory costs
 * reach in ordinary use: it rested, dry only, almost all the time.) */
#define RM_LOAD_HIGH 68000              /* 4 blocks of the last 64 above: one step leaner */
#define RM_LOAD_OVER 4
#define RM_LOAD_CALM 58000              /* 2048 blocks (about 3 s) in a row below: one step back up */
#define RM_LOAD_BACK 2048

void rm_init(rm_state *s, int16_t *bulk, int stereo);
/* one block in place: mono when r is 0 (the synth's or drum's slot), else the master's stereo pair */
void rm_process(rm_state *s, int16_t *l, int16_t *r, const int16_t *par, rm_scratch *w);
/* what the last rm_process cost, in CPU cycles as the glue measured them (0 where it cannot: no change) */
void rm_load(rm_state *s, uint32_t cycles);

#endif
