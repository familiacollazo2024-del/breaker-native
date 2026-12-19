#include "bn_pen32.h"
#include <string.h>

/* A tile's pixel, the way the page stores it: 32 tiles to a band of
 * 2048 bytes, eight rows of 256 inside that, eight pixels to a tile.
 * One map line covers EIGHT screen lines - getting that wrong has cost
 * this project two wrong conclusions already. */
static uint8_t page_pixel(const uint8_t *page, uint8_t tile,
                          uint8_t row, uint8_t x)
{
    uint16_t off = (uint16_t)((uint16_t)(tile >> 5) * 2048u +
                              (uint16_t)row * 256u +
                              (uint16_t)(tile & 31u) * 8u);
    return page[off + x];
}

int bn32_pens_init(BN32_Pens *p, uint16_t window)
{
    if (!p || window == 0u) return 0;
    memset(p, 0, sizeof *p);
    memset(p->pen_of, BN39_PEN_NONE, sizeof p->pen_of);
    p->window = window;
    p->initialized = 1u;
    return 1;
}

uint8_t bn32_pen_for(const BN32_Pens *p, uint8_t color)
{
    if (!p || !p->initialized) return BN39_PEN_NONE;
    return p->pen_of[color];
}

void bn32_pens_clear_dirty(BN32_Pens *p)
{
    if (p) p->dirty_count = 0u;
}

static void mark_dirty(BN32_Pens *p, uint8_t pen)
{
    uint8_t i;
    for (i = 0; i < p->dirty_count; ++i)
        if (p->dirty[i] == pen) return;
    if (p->dirty_count < BN32_PENS) p->dirty[p->dirty_count++] = pen;
}

/* A pen for this colour: the one it already has, else a free one, else
 * the one whose colour has been gone longest - but only if it has been
 * gone for more than a window, so nothing on screen shifts colour. */
static int claim_one(BN32_Pens *p, uint8_t color, uint16_t line)
{
    uint8_t pen = p->pen_of[color];
    uint8_t i, pick = BN39_PEN_NONE;
    uint16_t oldest = 0u;

    if (pen != BN39_PEN_NONE) {
        if (line > p->last[pen]) p->last[pen] = line;
        return 1;
    }
    for (i = 0; i < BN32_PENS; ++i)
        if (!p->used[i]) { pick = i; break; }

    if (pick == BN39_PEN_NONE) {
        for (i = 0; i < BN32_PENS; ++i) {
            uint16_t age = (uint16_t)(line - p->last[i]);
            if (line < p->last[i]) continue;        /* still ahead of us */
            if (age <= p->window) continue;         /* may still be seen */
            if (pick == BN39_PEN_NONE || age > oldest) { oldest = age; pick = i; }
        }
    }
    if (pick == BN39_PEN_NONE) return 0;            /* nothing safe to take */

    if (p->used[pick]) p->pen_of[p->color[pick]] = BN39_PEN_NONE;
    p->used[pick]  = 1u;
    p->color[pick] = color;
    p->last[pick]  = line;
    p->pen_of[color] = pick;
    mark_dirty(p, pick);
    return 1;
}

int bn32_pens_claim(BN32_Pens *p, const uint8_t *page,
                    uint16_t line, uint16_t span)
{
    uint16_t y;

    if (!p || !p->initialized || !page || span == 0u) return 0;

    /* Two passes. The first renews every colour already holding a pen,
     * so the second cannot evict one that this very window needs: a
     * colour that appears only at the bottom of the span would
     * otherwise look stale while the top of the span is being served. */
    for (y = 0; y < span; ++y) {
        uint16_t ml = (uint16_t)(line + y);
        uint8_t tx;
        for (tx = 0; tx < 32u; ++tx) {
            uint8_t tile = bn39_tile_at(page, ml, tx);
            uint8_t row, x;
            for (row = 0; row < 8u; ++row)
                for (x = 0; x < 8u; ++x) {
                    uint8_t c = page_pixel(page, tile, row, x);
                    uint8_t pen = p->pen_of[c];
                    if (pen != BN39_PEN_NONE && line > p->last[pen])
                        p->last[pen] = line;
                }
        }
    }
    for (y = 0; y < span; ++y) {
        uint16_t ml = (uint16_t)(line + y);
        uint8_t tx;
        for (tx = 0; tx < 32u; ++tx) {
            uint8_t tile = bn39_tile_at(page, ml, tx);
            uint8_t row, x;
            for (row = 0; row < 8u; ++row)
                for (x = 0; x < 8u; ++x)
                    if (!claim_one(p, page_pixel(page, tile, row, x), line))
                        return 0;
        }
    }
    return 1;
}

int bn32_pens_apply(const BN32_Pens *p, BN39_Renderer *r)
{
    if (!p || !p->initialized || !r) return 0;
    memcpy(r->pen_of, p->pen_of, sizeof r->pen_of);
    return 1;
}
