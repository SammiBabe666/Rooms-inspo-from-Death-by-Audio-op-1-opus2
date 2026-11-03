/* scenario.h: one fixed scenario, integer only, played the same way on the PC (tests/host/rooms_host dump) and as
 * Blackfin code in the instruction-set simulator (tests/bfin_sim/bfin_runner.c): every room in turn on the synth's
 * mono slot and the master's stereo pair, knob turns, a freeze, mode changes, extremes, silence. The two outputs
 * must be the same bytes. scenario_run calls out(block, n) for every processed block.
 * Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#ifndef ROOMS_SCENARIO_H
#define ROOMS_SCENARIO_H

#define SC_BLOCKS_PER_STEP 160          /* about 0.23 s */

static unsigned sc_rnd = 12345u;
static int sc_noise(void) { sc_rnd = sc_rnd * 1664525u + 1013904223u; return (int)(sc_rnd >> 17) - 16384; }
/* a decaying triangle pluck with a noise attack, every 9000 samples */
static int16_t sc_sig(long n)
{
    const long p = n % 9000;
    int tri = (int)((n * 300) & 0xffff); tri = tri < 32768 ? tri - 16384 : 49151 - tri;
    const int env = p < 9000 ? (int)(32767 - (p * 32767) / 9000) : 0;
    int v = (tri * env) >> 15;
    if (p < 300) v += sc_noise() >> 1;
    return (int16_t)v;
}

typedef void (*sc_out_fn)(const int16_t *b, int n);

static void scenario_run(const struct opus_effect *e, struct opus_fx *mono_fx, struct opus_fx *st_fx, sc_out_fn out)
{
    short par[8];
    long n = 0;
    for (int step = 0; step < 30; step++) {
        for (int i = 0; i < 8; i++) par[i] = e->defaults[i];
        par[4] = (short)(step % 6);
        par[3] = (short)(step & 1 ? 32767 : 20000);
        par[0] = (short)((step * 7919) & 32767);
        par[1] = (short)((step * 104729) & 32767);
        par[2] = (short)(step % 5 == 4 ? 32767 : (step * 3571) & 32767);
        par[5] = (short)((step * 2111) & 32767);
        par[6] = (short)(step == 13 || step == 14);
        for (int b = 0; b < SC_BLOCKS_PER_STEP; b++) {
            if (b == SC_BLOCKS_PER_STEP / 2) { par[0] = (short)(32767 - par[0]); par[1] = (short)(32767 - par[1]); }
            int16_t l[64], r[64];
            const int quiet = step % 7 == 6;
            for (int i = 0; i < 64; i++) { l[i] = quiet ? 0 : sc_sig(n + i); r[i] = quiet ? 0 : sc_sig(n + i + 77); }
            n += 64;
            if (step < 18) {
                e->mono(mono_fx, l, par);
                out(l, 64);
            } else {
                e->stereo(st_fx, l, r, par);
                out(l, 64); out(r, 64);
            }
        }
    }
}

#endif
