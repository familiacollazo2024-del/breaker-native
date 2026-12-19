/* TELA_GAME_OVER (AEB4): the words, then the five stretches of
 * ANIM_GAME_OVER_1 and _2 that blow them up to fill the screen.
 *
 * Given a directory as argv[1] it writes a PPM per stage, so the animation
 * can be looked at without WinUAE. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_line_renderer_bn39.h"
#include "bn_scroll_ring_bn38.h"
#include "bn_map_data.h"
#include "bn_text.h"
#include "bn_game_over_anim.h"

#define MAP_LINE   0x1F38u   /* NIVEL_VRAM #1F40 less eight map rows */
#define LINES      212u
#define BPR        40u
#define RING_ROWS  272u
#define FIELD_X    32

static BN39_Renderer   renderer;
static uint8_t        *page;
static uint8_t         planes[BN38_PLANES][BPR * RING_ROWS];
static BN38_PlanarRing ring;
static BN_PlanarTarget target;

/* #C7 "AME " #CF "VER" at AF01. */
static const char go_text[] = {
    (char)0xC7,'A','M','E',' ',(char)0xCF,'V','E','R'
};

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

static unsigned pen_at(unsigned x, unsigned y)
{
    unsigned pen = 0u, p;
    for (p = 0; p < BN38_PLANES; ++p) {
        const uint8_t *row = target.plane[p] + (size_t)y * BPR;
        if (row[x >> 3] & (uint8_t)(0x80u >> (x & 7u))) pen |= 1u << p;
    }
    return pen;
}

/* The extent of the text colour, which no part of the background uses. */
static void extent(unsigned pen, unsigned *x0, unsigned *x1,
                   unsigned *y0, unsigned *y1, unsigned *count)
{
    unsigned x, y;
    *x0 = 0xFFFFu; *y0 = 0xFFFFu; *x1 = 0u; *y1 = 0u; *count = 0u;
    for (y = 0; y < LINES; ++y)
        for (x = 0; x < 320u; ++x)
            if (pen_at(x, y) == pen) {
                if (x < *x0) *x0 = x;
                if (x > *x1) *x1 = x;
                if (y < *y0) *y0 = y;
                if (y > *y1) *y1 = y;
                ++*count;
            }
}

static void dump(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    unsigned x, y;

    if (!dir) return;
    sprintf(path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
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

int main(int argc, char **argv)
{
    uint8_t *plane_ptr[BN38_PLANES];
    const char *dir = (argc > 1) ? argv[1] : 0;
    BN_TextStyle style;
    unsigned p, y, d;
    int pen_text, pen_shadow;
    unsigned x0, x1, y0, y1, n;
    unsigned w0, h0, w1, h1, w2, h2;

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
    for (p = 0; p < BN38_PLANES; ++p)
        target.plane[p] = bn38_ring_row(&ring, (uint8_t)p, 0);
    target.row_bytes = BPR;
    target.rows = LINES;

    /* AED8-AF0B: cyan on dark red, shadow all round, double height,
     * spacing 6, at (#64,#60). */
    pen_text = pen_nearest(0xE3u);
    pen_shadow = pen_nearest(0x04u);
    assert(pen_text >= 0 && pen_shadow >= 0 && pen_text != pen_shadow);
    style.pen_text = (uint8_t)pen_text;
    style.pen_shadow = (uint8_t)pen_shadow;
    style.tall = 1u;
    style.advance = 6u;
    style.surround = 0xFFu;
    style.opaque = 0u;
    style.pen_bg = 0u;

    /* The cyan must be the text's alone, or the measurements below would
     * be measuring the background too. */
    extent((unsigned)pen_text, &x0, &x1, &y0, &y1, &n);
    assert(n == 0u);

    bn_text_draw_styled(&target, go_text, (uint16_t)sizeof go_text,
                        FIELD_X + 0x64, 0x60, &style);
    dump(dir, "0-text");

    extent((unsigned)pen_text, &x0, &x1, &y0, &y1, &n);
    assert(n > 200u);
    /* Nine characters, eight of them advancing by six, in a 10-wide box. */
    assert(x0 >= (unsigned)(FIELD_X + 0x64));
    assert(x1 <= (unsigned)(FIELD_X + 0x64 + 8 * 6 + 10));
    /* Double height: the glyph box is 18 tall, so the ink spans more than
     * the 10 a single-height box could. */
    assert(y1 - y0 >= 12u);
    assert(y0 >= 0x60u && y1 < 0x60u + 18u);
    w0 = x1 - x0 + 1u; h0 = y1 - y0 + 1u;

    /* One tall pass doubles the height about the line between #67 and #68,
     * and leaves the width alone. */
    for (d = BN_GAME_OVER_TALL_STEPS; d-- > 0u; )
        bn_game_over_tall_step(&target, FIELD_X, (int)d);
    dump(dir, "1-tall");
    extent((unsigned)pen_text, &x0, &x1, &y0, &y1, &n);
    h1 = y1 - y0 + 1u; w1 = x1 - x0 + 1u;
    assert(w1 == w0);
    assert(h1 >= 2u * h0 - 2u && h1 <= 2u * h0 + 2u);

    /* One wide pass doubles the width about the line between #7F and #80,
     * and leaves the height alone. */
    for (d = BN_GAME_OVER_WIDE_STEPS; d-- > 0u; )
        bn_game_over_wide_step(&target, FIELD_X, (int)d);
    dump(dir, "2-wide");
    extent((unsigned)pen_text, &x0, &x1, &y0, &y1, &n);
    w2 = x1 - x0 + 1u; h2 = y1 - y0 + 1u;
    assert(h2 == h1);
    assert(w2 >= 2u * w0 - 4u && w2 <= 2u * w0 + 4u);

    /* AF0E-AF1A runs tall, wide, tall, wide, tall. Three more passes and
     * the words should be filling the picture. */
    for (d = BN_GAME_OVER_TALL_STEPS; d-- > 0u; )
        bn_game_over_tall_step(&target, FIELD_X, (int)d);
    for (d = BN_GAME_OVER_WIDE_STEPS; d-- > 0u; )
        bn_game_over_wide_step(&target, FIELD_X, (int)d);
    for (d = BN_GAME_OVER_TALL_STEPS; d-- > 0u; )
        bn_game_over_tall_step(&target, FIELD_X, (int)d);
    dump(dir, "3-full");

    extent((unsigned)pen_text, &x0, &x1, &y0, &y1, &n);
    /* Three tall passes and two wide ones, and nothing reaches the frame
     * to be clipped: exactly four times the width and eight times the
     * height of the printed words - 212x112 from 53x14. */
    assert(x1 - x0 + 1u == 4u * w0);
    assert(y1 - y0 + 1u == 8u * h0);
    /* It never reaches the brick frame the stretches deliberately skip:
     * x #10 wide #E0, y #10 tall #AE. */
    assert(x0 >= (unsigned)(FIELD_X + 0x10));
    assert(x1 <= (unsigned)(FIELD_X + 0x10 + 0xE0 - 1));
    assert(y0 >= 0x10u && y1 <= 0x10u + 0xAEu - 1u);

    free(page);
    printf("test_game_over_anim               ok\n");
    return 0;
}
