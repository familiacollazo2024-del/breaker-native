#include "bn_scroll_ring_bn38.h"

int bn38_ring_init(BN38_PlanarRing *r, uint8_t *const p[BN38_PLANES],
                   uint16_t row_bytes, uint16_t rows)
{
    uint8_t i;
    if (!r || !p || row_bytes < 2u || (row_bytes & 1u) || rows < BN38_MIN_ROWS)
        return 0;
    for (i = 0; i < BN38_PLANES; ++i) if (!p[i]) return 0;
    for (i = 0; i < BN38_PLANES; ++i) r->plane[i] = p[i];
    r->row_bytes = row_bytes;
    r->rows = rows;
    r->origin_row = 0u;
    r->last_scroll_y = 0u;
    r->initialized = 1u;
    return 1;
}

int bn38_ring_sync(BN38_PlanarRing *r, uint8_t scroll_y)
{
    uint8_t delta;
    if (!r || !r->initialized) return 0;
    /* Accept either direction for standalone tests/adapters, choosing the
     * shortest modulo-256 phase delta. Original SCROLL_PASSO decrements. */
    {
        uint8_t forward = (uint8_t)(scroll_y - r->last_scroll_y);
        uint8_t backward = (uint8_t)(r->last_scroll_y - scroll_y);
        delta = (forward < backward) ? forward : backward;
    }
    if (delta > 16u) return 0;
    /* The origin moves BACKWARD, which is what makes the picture move down.
     *
     * The original scrolls the stage by decrementing VDP R#23 (SCROLL_Y), so
     * the display starts one VRAM line earlier and the image appears to slide
     * down; LOGICA_QUADRO B737-B790 then draws the two newly needed tile lines
     * ABOVE the old top, at MAPA_DESLOC_Y - 8 and - 16, decrementing
     * NIVEL_VRAM once for each. The core agrees: bn_game_scroll_step()
     * decrements SCROLL_Y and MAPA_DESLOC_Y and increments BOLA_Y, so the ball
     * travels down the screen as the stage comes down past it.
     *
     * physical = (origin + screen_y) mod rows, so content at a fixed physical
     * row appears further down the screen only as origin decreases.
     *
     * rows is at least 272 and delta is at most 16, so one addition of rows
     * is enough to stay positive. No division or modulo: VBCC has no 32-bit
     * helpers here (BN45). */
    r->origin_row = (uint16_t)(r->origin_row + r->rows - delta);
    if (r->origin_row >= r->rows) r->origin_row = (uint16_t)(r->origin_row - r->rows);
    r->last_scroll_y = scroll_y;
    return 1;
}

uint16_t bn38_ring_physical_row(const BN38_PlanarRing *r, uint16_t y)
{
    if (!r || !r->initialized || y >= 256u) return 0xFFFFu;
    /* y is in [0,255], and rows >= 272. The sum can cross the ring
     * boundary at most once. */
    {
        uint16_t row = (uint16_t)(r->origin_row + y);
        if (row >= r->rows) row = (uint16_t)(row - r->rows);
        return row;
    }
}

uint8_t *bn38_ring_row(BN38_PlanarRing *r, uint8_t plane, uint16_t y)
{
    uint16_t row;
    if (!r || !r->initialized || plane >= BN38_PLANES || y >= 256u) return 0;
    row = bn38_ring_physical_row(r, y);
    if (row == 0xFFFFu) return 0;
    return r->plane[plane] + (uint32_t)row * r->row_bytes;
}

uint16_t bn38_ring_run(const BN38_PlanarRing *r, uint16_t y, uint16_t want)
{
    uint16_t row, to_end;
    if (!r || !r->initialized || y >= 256u || want == 0u) return 0u;
    row = bn38_ring_physical_row(r, y);
    if (row == 0xFFFFu) return 0u;
    to_end = (uint16_t)(r->rows - row);
    return (to_end < want) ? to_end : want;
}
