/* rooms_page.h: ROOMS's effect page, six rooms of one building, drawn with the Opus core's page calls only.
 * Copyright (C) 2026 Nola Drift. GPL-3.0-or-later. */
#ifndef ROOMS_PAGE_H
#define ROOMS_PAGE_H
#include <stdint.h>

#define RP_HIST 16

typedef struct {
    int mode;                   /* 0 room .. 5 gong */
    int16_t par[8];             /* the page's parameters (as the OS's LFO moved them) */
    int32_t in, wet, gate;      /* the instance's last block: input peak, wet peak, GATE's gate (Q15) */
    uint32_t phase;             /* WAVE's LFO phase (2^32 a turn), from the audio */
    const int16_t *hist;        /* the wet's peak, one frame older per entry (RP_HIST entries) */
    uint32_t frame;             /* the page's frame count */
    int frozen;
} rp_view;

/* draws the room for v inside x 88..232, y 3..130 of the 320 x 160 page (the corners are the OS's values) */
void rp_draw(const rp_view *v);

#endif
