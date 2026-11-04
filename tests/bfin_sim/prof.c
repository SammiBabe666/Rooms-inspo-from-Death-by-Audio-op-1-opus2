/* prof: the cycles of each stage of rm_process (the RM_PROF points in dsp/rooms_dsp.c), per room, mono and master,
 * in the simulator: where the time goes. Built and run by tests/bfin_sim/prof.sh.
 * Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#include <stdint.h>
uint32_t sim_cycles(void);
static uint32_t prof_t[8];
#define RM_PROF(stage) do { prof_t[(stage)] = sim_cycles(); } while (0)
#include "../../source/noladrift.rooms/rooms.c"
#include "scenario.h"
int sim_syscall(int nr, const int *args);
static void out_bytes(const void *p, int n) { int a[3] = { 1, (int)p, n }; sim_syscall(5, a); }
static void out_text(const char *s) { int n = 0; while (s[n]) n++; out_bytes(s, n); }
static void out_num(uint32_t v) { char b[12]; int i = 11; b[i] = 0; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); out_text(b + i); }
static const struct opus_effect *reg;
int opus_effect_register(struct opl_self *s, const struct opus_effect *e) { (void)s; reg = e; return 8; }
int opus_instrument_now(void) { return 0; }
int opus_fx_owner(void) { return 0; }
void *opus_fast(struct opl_self *s, unsigned n) { (void)s; (void)n; return 0; }
int opus_fx_page_shown(void) { return 0; }
void opus_on_frame_begin(struct opl_self *s, void (*fn)(void)) { (void)s; (void)fn; }
void opus_on_frame_under(struct opl_self *s, void (*fn)(unsigned short *)) { (void)s; (void)fn; }
void opus_page_fill(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_page_frame(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_page_line(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_page_dot(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_sincos(int t, int *s, int *c) { (void)t; *s = 0; *c = 4096; }
static uint8_t st_[512] __attribute__((aligned(32)));
static int16_t bulk[RM_BULK_WORDS(1)] __attribute__((aligned(32)));
int main(void)
{
    struct opl_self self = { sizeof(struct opl_self), "noladrift.rooms", "", 0 };
    opl_init(&self);
    static const char *const name[6] = { "room ", "digit", "peak ", "gate ", "wave ", "gong " };
    out_text("room  slot   entry  front  half   tank   back   mix    total\n");
    for (int stv = 0; stv < 2; stv++) for (int m = 0; m < 6; m++) {
        struct opus_fx fx = { st_, bulk, 0, stv };
        reg->init(&fx);
        short par[8]; for (int i = 0; i < 8; i++) par[i] = reg->defaults[i];
        par[4] = (short)m; par[3] = 24000; par[0] = 26000; par[1] = 26000;
        uint32_t acc[6] = { 0 }, n = 0;
        for (int b = 0; b < 200; b++) {
            int16_t l[64], r[64];
            for (int i = 0; i < 64; i++) { l[i] = sc_sig(b * 64 + i); r[i] = sc_sig(b * 64 + i + 33); }
            const uint32_t t0 = sim_cycles();
            if (stv) reg->stereo(&fx, l, r, par); else reg->mono(&fx, l, par);
            if (b >= 60) {
                acc[0] += prof_t[0] - t0;
                for (int k = 1; k < 6; k++) acc[k] += prof_t[k] - prof_t[k - 1];
                n++;
            }
        }
        out_text(name[m]); out_text(stv ? " st  " : " mono");
        uint32_t tot = 0;
        for (int k = 0; k < 6; k++) { out_text("  "); out_num(acc[k] / n); tot += acc[k] / n; }
        out_text("  "); out_num(tot); out_text("\n");
    }
    return 0;
}
