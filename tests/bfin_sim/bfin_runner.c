/* bfin_runner: ROOMS's plugin source compiled for the Blackfin with the Opus kit's own flags, the core's names
 * stubbed, run bare-metal in the instruction-set simulator (bfin-elf-run --model bf524).
 *   default:      tests/bfin_sim/scenario.h's output on stdout, raw (compared with the PC's, byte for byte)
 *   -DSIM_CYCLES: the cycles of every process call, worst and mean, per room, mono and stereo, at heavy settings
 * Built and run by tests/bfin_sim/run.sh. Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#ifndef SIM_CYCLES
#define ROOMS_NO_GOVERNOR     /* the byte-for-byte run: the PC has no cycle counter, so neither may this */
#endif
#include "../../source/noladrift.rooms/rooms.c"
#include "scenario.h"

int sim_syscall(int nr, const int *args);
uint32_t sim_cycles(void);
static void out_bytes(const void *p, int n) { int a[3] = { 1, (int)p, n }; sim_syscall(5, a); }
static void out_text(const char *s) { int n = 0; while (s[n]) n++; out_bytes(s, n); }
static void out_num(uint32_t v) { char b[12]; int i = 11; b[i] = 0; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); out_text(b + i); }

/* the core, stubbed (the page's calls are counted only: their cost is the core's renderer's) */
static const struct opus_effect *reg;
int opus_effect_register(struct opl_self *s, const struct opus_effect *e) { (void)s; reg = e; return 8; }
int opus_instrument_now(void) { return 0; }
int opus_fx_owner(void) { return 0; }
int opus_fx_page_shown(void) { return 0; }
void opus_on_frame_begin(struct opl_self *s, void (*fn)(void)) { (void)s; (void)fn; }
void opus_on_frame_under(struct opl_self *s, void (*fn)(unsigned short *)) { (void)s; (void)fn; }
void opus_page_fill(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_page_frame(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_page_line(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_page_dot(int a, int b, int c, int d, int e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void opus_sincos(int t, int *s, int *c) { (void)t; *s = 0; *c = 4096; }

static uint8_t state_m[512] __attribute__((aligned(32))), state_s[512] __attribute__((aligned(32)));
static int16_t bulk_m[RM_BULK_WORDS(0)] __attribute__((aligned(32)));
static int16_t bulk_s[RM_BULK_WORDS(1)] __attribute__((aligned(32)));
static uint8_t fast_m[2048] __attribute__((aligned(32))), fast_s[2048] __attribute__((aligned(32)));
static struct opus_fx fxm, fxs;

static uint32_t dirt = 0x5EEDu;
static void dirty(void *p, unsigned n) { uint8_t *b = p; for (unsigned i = 0; i < n; i++) { dirt = dirt * 1103515245u + 12345u; b[i] = (uint8_t)(dirt >> 16); } }

#ifndef SIM_CYCLES
static void out_block(const int16_t *b, int n) { out_bytes(b, 2 * n); }
#endif

int main(void)
{
    struct opl_self self = { sizeof(struct opl_self), "noladrift.rooms", "", 0 };
    if (opl_init(&self) || !reg) return 3;
    struct opus_need nm, ns;
    reg->need(0, &nm); reg->need(1, &ns);
    if (nm.state > sizeof state_m || nm.bulk > sizeof bulk_m || ns.bulk > sizeof bulk_s || nm.fast > sizeof fast_m) return 4;
    /* dirty memory (not the same bytes as rooms_host: the output must not depend on what was there) */
    dirty(state_m, nm.state); dirty(bulk_m, nm.bulk);
    fxm.state = state_m; fxm.bulk = bulk_m; fxm.fast = fast_m; dirty(fast_m, sizeof fast_m); fxm.stereo = 0;
    reg->init(&fxm);
    dirty(state_s, ns.state); dirty(bulk_s, ns.bulk);
    fxs.state = state_s; fxs.bulk = bulk_s; fxs.fast = fast_s; dirty(fast_s, sizeof fast_s); fxs.stereo = 1;
    reg->init(&fxs);
#ifndef SIM_CYCLES
    scenario_run(reg, &fxm, &fxs, out_block);
#else
    static const char *const name[6] = { "room ", "digit", "peak ", "gate ", "wave ", "gong " };
    uint32_t worst_all = 0;
    out_text("| room | slot | worst block (cycles) | mean | share of the 580,525-cycle block |\n|---|---|---|---|---|\n");
    for (int st = 0; st < 2; st++) for (int m = 0; m < 6; m++) {
        short par[8];
        for (int i = 0; i < 8; i++) par[i] = reg->defaults[i];
        par[4] = (short)m; par[3] = 24000; par[6] = 0;
        uint32_t worst = 0; uint64_t sum = 0; uint32_t cnt = 0;
        for (int b = 0; b < 700; b++) {
            /* heavy settings, turned while it plays: every knob swept, a freeze in the middle */
            par[0] = (short)((b * 211) & 32767); par[1] = (short)(32767 - ((b * 97) & 16383)); par[2] = (short)(20000 + ((b * 53) & 12767));
            par[6] = (short)(b > 400 && b < 500);
            int16_t l[64], r[64];
            for (int i = 0; i < 64; i++) { l[i] = sc_sig(b * 64 + i); r[i] = sc_sig(b * 64 + i + 33); }
            const uint32_t t0 = sim_cycles();
            if (st) reg->stereo(&fxs, l, r, par); else reg->mono(&fxm, l, par);
            const uint32_t c = sim_cycles() - t0;
            if (b >= 60) { if (c > worst) worst = c; sum += c; cnt++; }   /* after the room is clean and open */
        }
        if (worst > worst_all) worst_all = worst;
        out_text("| "); out_text(name[m]); out_text(st ? " | master | " : " | synth/drum | "); out_num(worst);
        out_text(" | "); out_num((uint32_t)(sum / cnt)); out_text(" | "); out_num(worst * 1000u / 580525u / 10u); out_text(".");
        out_num(worst * 1000u / 580525u % 10u); out_text(" % |\n");
    }
    /* the cleaning blocks after a change of room, and init */
    short par[8]; for (int i = 0; i < 8; i++) par[i] = reg->defaults[i];
    uint32_t cw = 0;
    for (int b = 0; b < 60; b++) {
        int16_t l[64], r[64];
        for (int i = 0; i < 64; i++) l[i] = r[i] = sc_sig(b * 64 + i);
        par[4] = (short)(b < 30 ? 1 : 2);
        const uint32_t t0 = sim_cycles(); reg->stereo(&fxs, l, r, par); const uint32_t c = sim_cycles() - t0;
        if (c > cw) cw = c;
    }
    const uint32_t t0 = sim_cycles(); reg->init(&fxs); const uint32_t ci = sim_cycles() - t0;
    out_text("worst block across a change of room (fade, clean, fade in): "); out_num(cw);
    out_text("\ninit: "); out_num(ci); out_text("\nworst block overall: "); out_num(worst_all); out_text("\n");
#endif
    return 0;
}
