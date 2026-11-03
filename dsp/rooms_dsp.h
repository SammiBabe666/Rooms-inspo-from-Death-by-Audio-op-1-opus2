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
#define RM_VIB_WORDS  2048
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
} rm_state;

void rm_init(rm_state *s, int16_t *bulk, int stereo);
/* one block in place: mono when r is 0 (the synth's or drum's slot), else the master's stereo pair */
void rm_process(rm_state *s, int16_t *l, int16_t *r, const int16_t *par);

#endif
