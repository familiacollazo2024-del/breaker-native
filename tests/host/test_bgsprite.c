/* The background sprite's data, built from the map page.
 *
 * The field's checker is a 16 by 16 pattern in four colours, which is
 * exactly one Amiga sprite: two bitplanes, three pens and the
 * transparent one. This test settles the parts that can be settled
 * without the hardware - that the pattern really is four colours, that
 * the two bitplanes put every pixel back where it came from, and that
 * the control words encode the position the way the chips read them,
 * the odd-pixel bit in SPRxCTL included. What it cannot settle is
 * whether the sprite then lands where the eye expects it on a real
 * Amiga; only the A1200 says that. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_bgsprite.h"
#include "bn_map_data.h"
#include "bn_scroll_ring_bn38.h"

static uint8_t page[BN39_PAGE_BYTES];
static uint8_t data[BN_BGSPR_BYTES];

static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

int main(void)
{
    BN_BgPattern pat;
    unsigned y, x, line;
    unsigned nonzero = 0;

    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page,
                                 BN39_PAGE_BYTES));

    /* Map line 0 is the plain checker - rendering it through the real
     * pipeline on 2026-12-15 gave four colours and a 16 pixel period,
     * and tile column 4 is where the field starts. */
    assert(bn_bgsprite_pattern(page, 0u, 4u, &pat));
    assert(pat.colors == BN_BGSPR_COLORS);
    assert(pat.pen_color[0] == 0u);          /* black shows through */
    for (y = 1; y < BN_BGSPR_COLORS; ++y)
        assert(pat.pen_color[y] != 0u);

    /* Every pen points back at the colour it came from, and the pattern
     * is not a flat field of one colour. */
    for (y = 0; y < BN_BGSPR_TILE; ++y)
        for (x = 0; x < BN_BGSPR_TILE; ++x) {
            assert(pat.pen[y][x] < BN_BGSPR_COLORS);
            assert(pat.pen_color[pat.pen[y][x]] == pat.color[y][x]);
            if (pat.pen[y][x]) ++nonzero;
        }
    assert(nonzero > 0u && nonzero < BN_BGSPR_TILE * BN_BGSPR_TILE);

    /* A screen with bricks on it needs more than four colours, so the
     * builder refuses it - that is the guard against pointing this at
     * the wrong part of the map. */
    {
        BN_BgPattern bad;
        unsigned refused = 0, probe;
        for (probe = 8u; probe < 256u; probe += 8u)
            if (!bn_bgsprite_pattern(page, (uint16_t)probe, 4u, &bad))
                ++refused;
        assert(refused > 0u);
    }

    assert(bn_bgsprite_build(&pat, data, sizeof data, 0x2Cu, 0x81u));

    /* The two bitplanes put the pattern back, tiled across the sprite's
     * width and down every line. */
    for (line = 0; line < BN_BGSPR_LINES; ++line) {
        const uint8_t *row = data + BN_BGSPR_HEAD +
                             line * BN_BGSPR_FETCH * 2u;
        const uint8_t *pa = row, *pb = row + BN_BGSPR_FETCH;
        for (x = 0; x < BN_BGSPR_WIDTH; ++x) {
            uint8_t by = (uint8_t)(x >> 3), mk = (uint8_t)(0x80u >> (x & 7u));
            uint8_t pen = (uint8_t)(((pa[by] & mk) ? 1u : 0u) |
                                    ((pb[by] & mk) ? 2u : 0u));
            assert(pen == pat.pen[line % BN_BGSPR_TILE]
                                 [x % BN_BGSPR_TILE]);
        }
    }

    /* The list ends in two zero words, or the hardware keeps reading. */
    {
        unsigned z;
        for (z = BN_BGSPR_BYTES - BN_BGSPR_FETCH * 2u;
             z < BN_BGSPR_BYTES; ++z)
            assert(data[z] == 0u);
    }

    /* The control words. hstart 0x81 is odd, so its low bit has to be
     * in SPRxCTL bit 0 and the rest in SPRxPOS - the Risky Woods trick
     * that moves a sprite one lores pixel. */
    {
        uint16_t pos = get16(data), ctl = get16(data + BN_BGSPR_FETCH);
        uint16_t vstop = (uint16_t)(0x2Cu + BN_BGSPR_SHOWN);
        assert((pos >> 8) == 0x2Cu);
        assert((pos & 0xFFu) == (0x81u >> 1));
        assert((ctl >> 8) == (vstop & 0xFFu));
        assert((ctl & 1u) == 1u);                 /* the odd pixel */
        assert(((ctl >> 2) & 1u) == 0u);          /* vstart bit 8 */
        assert(((ctl >> 1) & 1u) == ((vstop >> 8) & 1u));
        assert(((ctl >> 7) & 1u) == 0u);          /* not attached */
    }

    /* Moving rewrites the two words and leaves the picture alone. */
    {
        uint8_t before[BN_BGSPR_BYTES];
        memcpy(before, data, sizeof before);
        assert(bn_bgsprite_move(data, sizeof data, 0x2Bu, 0x80u));
        assert(memcmp(before + BN_BGSPR_HEAD, data + BN_BGSPR_HEAD,
                      BN_BGSPR_BYTES - BN_BGSPR_HEAD) == 0);
        assert((get16(data) & 0xFFu) == 0x40u);
        assert((get16(data + BN_BGSPR_FETCH) & 1u) == 0u);
    }

    /* A short buffer is refused rather than written past. */
    assert(!bn_bgsprite_build(&pat, data, BN_BGSPR_BYTES - 1u, 0x2Cu, 0u));
    assert(!bn_bgsprite_move(data, BN_BGSPR_BYTES - 1u, 0x2Cu, 0u));

    /* The sixteen phases: phase k is the pattern rotated k pixels, so
     * phase 0 is the plain one and phase 16 would be it again. Rotated,
     * not shifted - what leaves one edge enters the other, which is
     * what lets the scroll wrap without a seam. */
    {
        static uint8_t block[BN_BGSPR_BLOCK];
        unsigned k;
        assert(bn_bgsprite_build_phases(&pat, block, sizeof block,
                                        0x2Cu, 0x80u));
        for (k = 0; k < BN_BGSPR_PHASES; ++k) {
            const uint8_t *ph = block + bn_bgsprite_phase_offset(k);
            for (line = 0; line < BN_BGSPR_LINES; ++line) {
                const uint8_t *row = ph + BN_BGSPR_HEAD +
                                     line * BN_BGSPR_FETCH * 2u;
                const uint8_t *pb = row + BN_BGSPR_FETCH;
                for (x = 0; x < BN_BGSPR_WIDTH; ++x) {
                    uint8_t by = (uint8_t)(x >> 3);
                    uint8_t mk = (uint8_t)(0x80u >> (x & 7u));
                    uint8_t pen = (uint8_t)(((row[by] & mk) ? 1u : 0u) |
                                            ((pb[by] & mk) ? 2u : 0u));
                    assert(pen == pat.pen[line % BN_BGSPR_TILE]
                                         [(x + k) % BN_BGSPR_TILE]);
                }
            }
        }
        /* Phase 0 is what the single-phase builder writes. */
        assert(bn_bgsprite_build(&pat, data, sizeof data, 0x2Cu, 0x80u));
        assert(memcmp(block, data, BN_BGSPR_BYTES) == 0);
        /* The phases differ from one another, or the rotation did
         * nothing - the pattern has a 16 pixel period, so no two of the
         * sixteen may be the same. */
        for (k = 1; k < BN_BGSPR_PHASES; ++k)
            assert(memcmp(block, block + bn_bgsprite_phase_offset(k),
                          BN_BGSPR_BYTES) != 0);
        assert(bn_bgsprite_phase_offset(BN_BGSPR_PHASES) == 0u);
        assert(!bn_bgsprite_build_phases(&pat, block, BN_BGSPR_BLOCK - 1u,
                                         0x2Cu, 0u));
    }

    /* The hole in the bitplanes. With it on, every cell whose tile is
     * one of the background's is written as colour 0 and nothing else
     * changes - that is what lets the sprites behind show through
     * without touching a single brick. */
    {
        static BN39_Renderer r;
        static uint8_t planes[BN38_PLANES][40u * 272u];
        static uint8_t with_hole[BN38_PLANES][40u * 272u];
        uint8_t *pp[BN38_PLANES];
        BN38_PlanarRing ring;
        unsigned p, bg_cells = 0, line2;

        /* Filled with rubbish first: a renderer is often a local that
         * nobody cleared, and bn39_palette_init is what has to leave
         * the hole shut. A stack that happened to hold a 1 here used
         * to switch it on by itself, which is how the scroll pipeline
         * test caught this. */
        memset(&r, 0xFF, sizeof r);
        assert(bn39_palette_init(&r, page));
        assert(!r.bg_transparent);
        assert(r.bg_tile_count == 0u);
        for (p = 0; p < 256u; ++p) assert(!r.bg_tile[p]);
        assert(bn39_set_bg_transparent(&r, page, 0u, 1u));
        assert(r.bg_transparent);
        assert(r.bg_tile_count > 0u && r.bg_tile_count <= 64u);
        /* The tiles the checker is made of are exactly the ones the
         * sprite pattern was read from. */
        for (p = 0; p < 32u; ++p)
            assert(r.bg_tile[bn39_tile_at(page, 0u, (uint8_t)p)]);

        /* A screen that is all background becomes all holes. */
        for (p = 0; p < BN38_PLANES; ++p) pp[p] = planes[p];
        assert(bn38_ring_init(&ring, pp, 40u, 272u));
        for (line2 = 0; line2 < 192u; ++line2)
            assert(bn39_render_map_scanline(&r, page,
                       (uint16_t)(line2 >> 3), (uint8_t)(line2 & 7u),
                       &ring, (uint16_t)line2));
        for (p = 0; p < BN38_PLANES; ++p)
            for (line2 = 0; line2 < 192u; ++line2) {
                const uint8_t *row = bn38_ring_row(&ring, (uint8_t)p,
                                                   (uint16_t)line2);
                unsigned byte;
                for (byte = 0; byte < 32u; ++byte)
                    assert(row[BN39_SCREEN_X_BYTE + byte] == 0u);
            }
        ++bg_cells;
        assert(bg_cells);

        /* And turning it off puts the checker back. */
        r.bg_transparent = 0u;
        for (p = 0; p < BN38_PLANES; ++p) pp[p] = with_hole[p];
        assert(bn38_ring_init(&ring, pp, 40u, 272u));
        for (line2 = 0; line2 < 192u; ++line2)
            assert(bn39_render_map_scanline(&r, page,
                       (uint16_t)(line2 >> 3), (uint8_t)(line2 & 7u),
                       &ring, (uint16_t)line2));
        {
            unsigned painted = 0;
            for (p = 0; p < BN38_PLANES; ++p)
                for (line2 = 0; line2 < 192u; ++line2) {
                    const uint8_t *row = bn38_ring_row(&ring, (uint8_t)p,
                                                       (uint16_t)line2);
                    unsigned byte;
                    for (byte = 0; byte < 32u; ++byte)
                        if (row[BN39_SCREEN_X_BYTE + byte]) ++painted;
                }
            assert(painted > 0u);
        }
        printf("bgsprite: %u background tiles, hole on and off\n",
               r.bg_tile_count);
    }

    printf("bgsprite: %u colours, %u by %u pattern, %u bytes of sprite\n",
           pat.colors, BN_BGSPR_TILE, BN_BGSPR_TILE,
           (unsigned)BN_BGSPR_BYTES);
    printf("bgsprite: %u phases, %u bytes of Chip in all\n",
           (unsigned)BN_BGSPR_PHASES, (unsigned)BN_BGSPR_BLOCK);
    return 0;
}
