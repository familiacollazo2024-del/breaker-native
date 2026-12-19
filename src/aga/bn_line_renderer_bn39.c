#include "bn_line_renderer_bn39.h"
#include <string.h>

int bn39_reconstruct_page(const uint8_t *vd1, const uint8_t *vd2,
                          uint8_t *page, uint32_t page_size)
{
    uint32_t i;
    if (!vd1 || !vd2 || !page || page_size < BN39_PAGE_BYTES) return 0;
    for (i = 0; i < 32768UL; ++i) {
        page[i * 2UL] = vd1[i];
        page[i * 2UL + 1UL] = vd2[i];
    }
    return 1;
}

int bn39_palette_init(BN39_Renderer *r, const uint8_t *page)
{
    uint8_t seen[256];
    uint16_t i;
    if (!r || !page) return 0;
    memset(seen, 0, sizeof(seen));
    memset(r->pen_of, (int)BN39_PEN_NONE, sizeof(r->pen_of));
    r->color_count = 0;
    for (i = 0; i < 0x4000u; ++i) {
        uint8_t c;
        uint8_t red;
        uint8_t b;
        uint8_t index;
        c = page[i];
        if (!seen[c]) {
            if (r->color_count >= BN39_PALETTE_SIZE) return 0;
            seen[c] = 1;
            red = (uint8_t)((c >> 2) & 7u);
            b = (uint8_t)(c & 3u);
            index = r->color_count++;
            r->color_value[index] = c;
            r->pen_of[c] = index;
            r->palette_rgb12[index] = (uint16_t)((((uint16_t)((red * 15u + 3u) / 7u)) << 8) |
                                                  (((uint16_t)(((c >> 5) & 7u) * 15u + 3u) / 7u) << 4) |
                                                  ((uint16_t)((b * 15u + 1u) / 3u)));
        }
    }
    /* The background hole starts shut. The renderer is often a local
     * that nobody cleared - bn39_palette_init is what makes it usable,
     * so it is what has to settle these too, or a stack full of
     * rubbish switches the hole on by itself. */
    memset(r->bg_tile, 0, sizeof r->bg_tile);
    r->bg_tile_count = 0;
    r->bg_transparent = 0;
    r->initialized = 1;
    return 1;
}

int bn39_set_bg_transparent(BN39_Renderer *r, const uint8_t *page,
                            uint16_t map_line, uint8_t on)
{
    uint16_t ml;
    uint8_t tx;
    unsigned n = 0;

    if (!r || !page) return 0;
    memset(r->bg_tile, 0, sizeof r->bg_tile);
    r->bg_tile_count = 0;
    r->bg_transparent = 0;
    /* The screen at `map_line` is the checker and nothing else, so
     * every tile it uses is a background tile. Twenty-four map lines
     * cover its 192 screen lines. */
    for (ml = map_line; ml < (uint16_t)(map_line + 24u); ++ml)
        for (tx = 0; tx < 32u; ++tx) {
            uint8_t t = bn39_tile_at(page, ml, tx);
            if (!r->bg_tile[t]) { r->bg_tile[t] = 1u; ++n; }
        }
    if (!n || n > 64u) {          /* not a plain background screen */
        memset(r->bg_tile, 0, sizeof r->bg_tile);
        return 0;
    }
    r->bg_tile_count = (uint8_t)n;
    r->bg_transparent = on ? 1u : 0u;
    return 1;
}

/* Swaps two pens: the colours they show and everything that points at
 * them, color_value included - the frontend reads that one to match a
 * pen to a page colour. */
static void swap_pens(BN39_Renderer *r, uint8_t a, uint8_t b)
{
    uint16_t rgb;
    uint8_t  cv;
    unsigned i;

    if (a == b) return;
    rgb = r->palette_rgb12[a];
    r->palette_rgb12[a] = r->palette_rgb12[b];
    r->palette_rgb12[b] = rgb;
    cv = r->color_value[a];
    r->color_value[a] = r->color_value[b];
    r->color_value[b] = cv;
    for (i = 0; i < 256u; ++i) {
        if (r->pen_of[i] == a)      r->pen_of[i] = b;
        else if (r->pen_of[i] == b) r->pen_of[i] = a;
    }
}

int bn39_reserve_pens(BN39_Renderer *r, const uint8_t *colors,
                      const uint8_t *pens, uint8_t count)
{
    uint8_t i, j;

    if (!r || !r->initialized || !colors || !pens) return 0;
    for (i = 0; i < count; ++i) {
        uint8_t want = pens[i];
        uint8_t have, repeat = 0u;

        if (want >= BN39_PALETTE_SIZE) return 0;
        have = r->pen_of[colors[i]];
        if (have == BN39_PEN_NONE) return 0;
        for (j = 0; j < i; ++j) if (colors[j] == colors[i]) repeat = 1u;

        if (!repeat) {
            /* The first pen asked for a colour takes it outright, and
             * whoever was there takes the colour's old pen. Both keep
             * their colour on screen; only the numbers change. */
            swap_pens(r, have, want);
            continue;
        }

        /* A second pen for the same colour: it has to carry the colour
         * with no page colour pointing at it, because pen_of can hold
         * only one. Whoever is on it moves to a pen of their own at the
         * end of the palette, which is the only place this grows. */
        if (r->color_count >= BN39_PALETTE_SIZE) return 0;
        {
            uint8_t fresh = r->color_count++;
            unsigned k;
            r->palette_rgb12[fresh] = r->palette_rgb12[want];
            r->color_value[fresh]   = r->color_value[want];
            for (k = 0; k < 256u; ++k)
                if (r->pen_of[k] == want) r->pen_of[k] = fresh;
            r->palette_rgb12[want] = r->palette_rgb12[have];
            r->color_value[want]   = r->color_value[have];
        }
    }
    return 1;
}

uint16_t bn39_sprite_row(const uint8_t *page, uint8_t pattern, uint8_t row)
{
    uint16_t base;
    if (!page || row >= 16u) return 0u;
    base = (uint16_t)(BN39_SPRITE_TABLE + (uint16_t)pattern * 8u);
    return (uint16_t)(((uint16_t)page[base + row] << 8) | page[base + 16u + row]);
}

int bn39_pen_for_rgb4(const BN39_Renderer *r, uint16_t rgb4)
{
    uint8_t i;
    if (!r) return -1;
    for (i = 0; i < r->color_count; ++i)
        if ((uint16_t)(r->palette_rgb12[i] & 0x0FFFu) == (uint16_t)(rgb4 & 0x0FFFu))
            return (int)i;
    return -1;
}

uint8_t bn39_tile_at(const uint8_t *page, uint16_t map_line, uint8_t tile_x)
{
    uint16_t v = (uint16_t)(map_line & BN39_MAP_LINE_MASK);
    uint16_t rec_off = (uint16_t)(0x8000u + ((v & 0x7FF8u) >> 1));
    uint8_t  block = page[rec_off + (uint16_t)(tile_x >> 3)];
    uint16_t block_row = (uint16_t)(0x4000u + (uint16_t)(block >> 5) * 2048u +
                                    (uint16_t)(v & 7u) * 256u +
                                    (uint16_t)(block & 31u) * 8u);
    return page[block_row + (uint16_t)(tile_x & 7u)];
}

int bn39_pen_for_color(const BN39_Renderer *r, uint8_t c)
{
    if (!r || !r->initialized) return -1;
    if (r->pen_of[c] == BN39_PEN_NONE) return -1;
    return (int)r->pen_of[c];
}

static int render_scanline(const BN39_Renderer *r, const uint8_t *page,
                           uint16_t vram_y, const uint8_t *tiles,
                           uint8_t pixel_row, BN38_PlanarRing *ring,
                           uint16_t screen_y)
{
    uint8_t pixels[BN39_WIDTH];
    uint8_t bx, tx, bit;
    uint16_t x;
    uint8_t *dst[BN38_PLANES];
    if (!r || !r->initialized || !page || !ring || pixel_row >= 8u || screen_y >= 256u)
        return 0;
    /* One row of 32 background tiles, resolved through bn39_tile_at so the
     * renderer and the collision map share one definition of the cell grid. */
    for (bx = 0; bx < 4u; ++bx) {
        for (tx = 0; tx < 8u; ++tx) {
            uint8_t tile = tiles ? tiles[bx * 8u + tx]
                                 : bn39_tile_at(page, vram_y,
                                                (uint8_t)(bx * 8u + tx));
            uint16_t tile_row;
            uint8_t x;
            /* The background is drawn by the sprites now, so its cells
             * are left as colour 0 for them to show through. One test
             * per cell, not per pixel. */
            if (r->bg_transparent && r->bg_tile[tile]) {
                for (x = 0; x < 8u; ++x)
                    pixels[(uint16_t)bx * 64u + (uint16_t)tx * 8u + x] = 0u;
                continue;
            }
            tile_row = (uint16_t)((uint16_t)(tile >> 5) * 2048u +
                                  (uint16_t)pixel_row * 256u +
                                  (uint16_t)(tile & 31u) * 8u);
            for (x = 0; x < 8u; ++x)
                pixels[(uint16_t)bx * 64u + (uint16_t)tx * 8u + x] = page[tile_row + x];
        }
    }
    for (bit = 0; bit < BN38_PLANES; ++bit) {
        dst[bit] = bn38_ring_row(ring, bit, screen_y);
        if (!dst[bit] || ring->row_bytes < 36u) return 0;
        /* Only the 256 pixels of the stage. What is left of the row on
         * either side is the border, which the frontend writes into the
         * ring once and the scroll must not keep wiping: clearing the
         * whole row meant every copy to the screen had to put the
         * margins back, 9 216 byte writes a frame. */
        memset(dst[bit] + BN39_SCREEN_X_BYTE, 0, (size_t)(BN39_WIDTH / 8u));
    }
    for (x = 0; x < BN39_WIDTH; ++x) {
        /* One load, where this used to walk the palette comparing. */
        uint8_t idx = r->pen_of[pixels[x]];
        uint16_t off = (uint16_t)(BN39_SCREEN_X_BYTE + (x >> 3));
        uint8_t mask = (uint8_t)(0x80u >> (x & 7u));
        if (idx == BN39_PEN_NONE) return 0; /* not one of the page's colours */
        for (bit = 0; bit < BN38_PLANES; ++bit)
            if ((idx & (uint8_t)(1u << bit)) != 0u) dst[bit][off] |= mask;
    }
    return 1;
}

int bn39_render_map_scanline(const BN39_Renderer *r, const uint8_t *page,
                             uint16_t vram_y, uint8_t pixel_row,
                             BN38_PlanarRing *ring, uint16_t screen_y)
{
    return render_scanline(r, page, vram_y, 0, pixel_row, ring, screen_y);
}

int bn39_render_map_scanline_tiles(const BN39_Renderer *r, const uint8_t *page,
                                   const uint8_t tiles[32], uint8_t pixel_row,
                                   BN38_PlanarRing *ring, uint16_t screen_y)
{
    if (!tiles) return 0;
    return render_scanline(r, page, 0u, tiles, pixel_row, ring, screen_y);
}
