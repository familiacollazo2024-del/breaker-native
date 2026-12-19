/* TELA_PONTOS (ABD7): the five rows of sample blocks, the five lines of
 * double-height text beside them, and the rotation the three COPY_VRAM
 * calls add up to.
 *
 * Given a path as argv[1] it also writes the screen as a PPM, so the thing
 * the player sees can actually be looked at without WinUAE. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_line_renderer_bn39.h"
#include "bn_scroll_ring_bn38.h"
#include "bn_map_data.h"
#include "bn_text.h"

#define MAP_LINE   0x1F58u
#define LINES      212u
#define BPR        40u
#define RING_ROWS  272u
#define FIELD_X    32
#define TEXT_X     0x69u
#define BLK_BYTE   ((FIELD_X + 0x20) / 8)
#define BLK_BYTES  8u
#define ROW_H      0x10u

static BN39_Renderer renderer;
static uint8_t      *page;
static uint8_t       planes[BN38_PLANES][BPR * RING_ROWS];
static BN38_PlanarRing ring;

static const uint8_t row_y[5] = { 0x20u, 0x40u, 0x60u, 0x80u, 0xA0u };

static const char s_scores[] = {
    '1','0',' ','2','0',' ','3','0',' ','4','0',' ','P','O','I','N','T','S'
};
static const char s_action[] = {
    (char)0xC1,'C','T','I','O','N',' ',(char)0xC2,'L','O','C','K','S'
};
static const char s_bonus[] = {
    (char)0xC2,'O','N','U','S',' ',(char)0xC2,'L','O','C','K','S'
};
static const char s_expand[] = {
    (char)0xC5,'X','P','A','N','D',' ','&',' ','S','H','R','I','N','K'
};
static const char s_special[] = {
    (char)0xD3,'P','E','C','I','A','L',' ',(char)0xC2,'L','O','C','K','S'
};

static unsigned pen_at(unsigned x, unsigned y)
{
    unsigned pen = 0u, p;
    for (p = 0; p < BN38_PLANES; ++p) {
        const uint8_t *row = bn38_ring_row(&ring, (uint8_t)p, (uint16_t)y);
        if (row[x >> 3] & (uint8_t)(0x80u >> (x & 7u))) pen |= 1u << p;
    }
    return pen;
}

static void rotate_blocks(void)
{
    unsigned i, k, p, j;
    for (i = 0; i < 5u; ++i) {
        for (k = 0; k < ROW_H; ++k) {
            unsigned y = row_y[i] + k;
            for (p = 0; p < BN38_PLANES; ++p) {
                uint8_t *row = bn38_ring_row(&ring, (uint8_t)p, (uint16_t)y)
                               + BLK_BYTE;
                uint8_t keep0 = row[BLK_BYTES - 2u];
                uint8_t keep1 = row[BLK_BYTES - 1u];
                for (j = BLK_BYTES; j-- > 2u; ) row[j] = row[j - 2u];
                row[0] = keep0;
                row[1] = keep1;
            }
        }
    }
}

/* A signature of the 16x16 block at index b of the row starting at y0. */
static unsigned long block_sig(unsigned y0, unsigned b)
{
    unsigned long h = 1469598103u;
    unsigned k, x;
    for (k = 0; k < ROW_H; ++k)
        for (x = 0; x < 16u; ++x)
            h = (h ^ pen_at(FIELD_X + 0x20u + b * 16u + x, y0 + k)) * 16777619u;
    return h;
}

/* The frontend's pen_nearest: #FC is in the page, #1C is not, so the red
 * shadow lands on the nearest red there is. */
static int pen_nearest(uint8_t want)
{
    int exact = bn39_pen_for_color(&renderer, want);
    int best = -1, bestd = 0x7FFF, i;

    if (exact >= 0) return exact;
    for (i = 0; i < (int)renderer.color_count; ++i) {
        int dg = (int)((renderer.color_value[i] >> 5) & 7u) - (int)((want >> 5) & 7u);
        int dr = (int)((renderer.color_value[i] >> 2) & 7u) - (int)((want >> 2) & 7u);
        int db = (int)(renderer.color_value[i] & 3u) - (int)(want & 3u);
        int d = dg * dg + dr * dr + db * db * 4;
        if (d < bestd) { bestd = d; best = i; }
    }
    return best;
}

static void draw_text(void)
{
    BN_PlanarTarget t;
    BN_TextStyle style;
    unsigned p;
    int pen_text = pen_nearest(0xFCu);
    int pen_shadow = pen_nearest(0x1Cu);

    for (p = 0; p < BN38_PLANES; ++p)
        t.plane[p] = bn38_ring_row(&ring, (uint8_t)p, 0);
    t.row_bytes = BPR;
    t.rows = LINES;

    assert(pen_text >= 0);
    assert(pen_shadow >= 0);
    assert(pen_text != pen_shadow);

    style.pen_text = (uint8_t)pen_text;
    style.pen_shadow = (uint8_t)pen_shadow;
    style.tall = 1u;
    style.advance = (uint8_t)BN_TEXT_ADVANCE;
    style.surround = 0u;
    style.opaque = 0u;
    style.pen_bg = 0u;

#define LINE(str, r)                                                         \
    bn_text_draw_styled(&t, (str), (uint16_t)sizeof (str),                   \
                        FIELD_X + (int)TEXT_X, (int)row_y[(r)], &style)
    LINE(s_scores, 0); LINE(s_action, 1); LINE(s_bonus, 2);
    LINE(s_expand, 3); LINE(s_special, 4);
#undef LINE
}

int main(int argc, char **argv)
{
    uint8_t *plane_ptr[BN38_PLANES];
    unsigned i, p, y, x;
    unsigned long before[5][4], after[5][4];

    page = (uint8_t *)malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    for (p = 0; p < BN38_PLANES; ++p) plane_ptr[p] = planes[p];
    assert(bn38_ring_init(&ring, plane_ptr, BPR, RING_ROWS));
    for (y = 0; y < LINES; ++y)
        assert(bn39_render_map_scanline(&renderer, page,
                   (uint16_t)(MAP_LINE + (y >> 3)), (uint8_t)(y & 7u),
                   &ring, (uint16_t)y));

    /* The five rows of sample blocks are where the text rows are: the
     * viewport is NIVEL_VRAM #1F60 less eight map rows. Pairs repeat inside
     * a row - two arrows point the same way on screen, the expand row is
     * > > < < - but no row may be four of the same block, or the rotation
     * below would prove nothing. */
    for (i = 0; i < 5u; ++i) {
        unsigned b;
        for (b = 0; b < 4u; ++b) before[i][b] = block_sig(row_y[i], b);
        assert(before[i][0] != before[i][1] || before[i][1] != before[i][2] ||
               before[i][2] != before[i][3]);
    }

    /* One step rotates each row right by one: the fourth block becomes the
     * first, the rest shift along. */
    rotate_blocks();
    for (i = 0; i < 5u; ++i) {
        unsigned b;
        for (b = 0; b < 4u; ++b) after[i][b] = block_sig(row_y[i], b);
        assert(after[i][0] == before[i][3]);
        assert(after[i][1] == before[i][0]);
        assert(after[i][2] == before[i][1]);
        assert(after[i][3] == before[i][2]);
    }
    /* Four steps bring every row back. */
    rotate_blocks(); rotate_blocks(); rotate_blocks();
    for (i = 0; i < 5u; ++i) {
        unsigned b;
        for (b = 0; b < 4u; ++b) assert(block_sig(row_y[i], b) == before[i][b]);
    }

    {
        /* Snapshot the picture, draw the text, and see exactly which
         * pixels moved. The background is a brick pattern, not blank, so
         * "has ink" only means anything against the before image. */
        static unsigned char was[LINES][256];
        unsigned long sig[5][4];
        for (y = 0; y < LINES; ++y)
            for (x = 0; x < 256u; ++x)
                was[y][x] = (unsigned char)pen_at(FIELD_X + x, y);
        for (i = 0; i < 5u; ++i) {
            unsigned b;
            for (b = 0; b < 4u; ++b) sig[i][b] = block_sig(row_y[i], b);
        }

        draw_text();

        /* The text is at x #69, clear of the blocks at #20..#5F, so
         * rotating them never disturbs it and drawing it never disturbs
         * them. */
        for (i = 0; i < 5u; ++i) {
            unsigned b;
            for (b = 0; b < 4u; ++b) assert(block_sig(row_y[i], b) == sig[i][b]);
        }

        /* Each row must have ink, and it must be 16 glyph rows tall: with
         * TXT_ALTO the box is 10x18, so changed pixels reach y+16, while
         * nothing spills into the gap before the next row 32 lines down. */
        for (i = 0; i < 5u; ++i) {
            unsigned ink = 0, deep = 0, spill = 0;
            for (y = 0; y < 32u; ++y) {
                unsigned sy = row_y[i] + y;
                if (sy >= LINES) break;
                for (x = TEXT_X; x < 256u; ++x) {
                    if (pen_at(FIELD_X + x, sy) == was[sy][x]) continue;
                    if (y < 18u) { ++ink; if (y >= 14u) ++deep; }
                    else ++spill;
                }
            }
            assert(ink > 100u);
            assert(deep > 0u);    /* taller than a 10x10 box could reach */
            assert(spill == 0u);
        }

        /* And the text starts where TXT_POS puts it: nothing to the left
         * of x #69 changed. */
        for (y = 0; y < LINES; ++y)
            for (x = 0; x < TEXT_X; ++x)
                assert(pen_at(FIELD_X + x, y) == was[y][x]);
    }

    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb");
        assert(f);
        fprintf(f, "P6\n320 %u\n255\n", LINES);
        for (y = 0; y < LINES; ++y)
            for (x = 0; x < 320u; ++x) {
                unsigned rgb = renderer.palette_rgb12[pen_at(x, y)];
                unsigned char px[3];
                px[0] = (unsigned char)(((rgb >> 8) & 0xFu) * 17u);
                px[1] = (unsigned char)(((rgb >> 4) & 0xFu) * 17u);
                px[2] = (unsigned char)((rgb & 0xFu) * 17u);
                fwrite(px, 1, 3, f);
            }
        fclose(f);
    }

    free(page);
    printf("test_points_screen                ok\n");
    return 0;
}
