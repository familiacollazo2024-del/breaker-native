/* TELA_RECORDES (B121) drawn: the table, the heading, and the name field.
 * Given a directory as argv[1] it writes a PPM per stage. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_line_renderer_bn39.h"
#include "bn_scroll_ring_bn38.h"
#include "bn_map_data.h"
#include "bn_scores.h"
#include "bn_scores_screen.h"
#include "bn_font_text.h"

#define MAP_LINE   0x1F98u   /* NIVEL_VRAM #1FA0 less eight map rows */
#define LINES      212u
#define BPR        40u
#define RING_ROWS  272u
#define FIELD_X    32

static BN39_Renderer   renderer;
static uint8_t        *page;
static uint8_t         planes[BN38_PLANES][BPR * RING_ROWS];
static BN38_PlanarRing ring;
static BN_PlanarTarget target;
static BN_ScoresPens   pens;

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

static unsigned ink_in(unsigned x0, unsigned x1, unsigned y0, unsigned y1)
{
    unsigned x, y, n = 0;
    for (y = y0; y <= y1; ++y)
        for (x = x0; x <= x1; ++x)
            if (pen_at(FIELD_X + x, y) == pens.pen_text) ++n;
    return n;
}

static void background(void)
{
    unsigned y;
    for (y = 0; y < LINES; ++y)
        assert(bn39_render_map_scanline(&renderer, page,
                   (uint16_t)(MAP_LINE + (y >> 3)), (uint8_t)(y & 7u),
                   &ring, (uint16_t)y));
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
    BN_Scores sc;
    unsigned p, row, n_before, n_after;
    char buf[BN_SCORES_NAME_MAX];
    uint8_t slot, len;

    page = (uint8_t *)malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    for (p = 0; p < BN38_PLANES; ++p) plane_ptr[p] = planes[p];
    assert(bn38_ring_init(&ring, plane_ptr, BPR, RING_ROWS));
    for (p = 0; p < BN38_PLANES; ++p)
        target.plane[p] = bn38_ring_row(&ring, (uint8_t)p, 0);
    target.row_bytes = BPR;
    target.rows = LINES;

    {
        int t = pen_nearest(0xFCu), s = pen_nearest(0x1Cu);
        int b = pen_nearest(BN_SCORES_BG_COLOR);
        assert(t >= 0 && s >= 0 && b >= 0);
        pens.pen_text = (uint8_t)t;
        pens.pen_shadow = (uint8_t)s;
        pens.pen_bg = (uint8_t)b;
    }

    background();
    /* TXT_COR_FUNDO is the colour the boxes in the map are already filled
     * with, which is why printing over them leaves no visible cell. */
    assert(pen_at(FIELD_X + 0x60, 0x60) == pens.pen_bg);

    /* The table with no new score: seven rows of ink, none of them empty,
     * and nothing outside the rows. */
    bn_scores_defaults(&sc);
    bn_scores_draw_table(&target, &sc, &pens, FIELD_X);
    bn_scores_draw_heading(&target, &pens, FIELD_X, 0);
    dump(dir, "0-table");
    for (row = 1u; row <= BN_SCORES_SLOTS; ++row) {
        unsigned y0 = BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * row;
        /* the name on the left, the score on the right eight lines down */
        assert(ink_in(BN_SCORES_NAME_X, BN_SCORES_PTS_X - 1u, y0, y0 + 9u) > 10u);
        assert(ink_in(BN_SCORES_PTS_X, 255u,
                      y0 + 8u, y0 + 17u) > 30u);
    }
    /* " HIGHSCORES" is up at y #22, above the first row at #3A. */
    assert(ink_in(BN_SCORES_HEAD_X, 255u, BN_SCORES_HEAD_Y,
                  BN_SCORES_HEAD_Y + 9u) > 40u);

    /* A score that makes the table opens the field on its row, blank. */
    background();
    bn_scores_defaults(&sc);
    slot = bn_scores_insert(&sc, 400u);
    assert(slot == 4u);
    bn_scores_draw_table(&target, &sc, &pens, FIELD_X);
    bn_scores_draw_heading(&target, &pens, FIELD_X, 1);
    bn_scores_draw_field(&target, &pens, FIELD_X, slot, buf, 0u, 1);
    dump(dir, "1-asking");
    {
        unsigned y0 = BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * slot;
        /* only the cursor, one glyph wide, at the start of the field */
        n_before = ink_in(BN_SCORES_NAME_X, BN_SCORES_NAME_X + 9u, y0, y0 + 9u);
        assert(n_before > 0u);
        assert(ink_in(BN_SCORES_NAME_X + 10u, BN_SCORES_PTS_X - 1u,
                      y0, y0 + 9u) == 0u);
    }

    /* Typing moves the cursor along and leaves the letters behind. */
    len = 0u;
    buf[len++] = (char)bn_scores_fold_key('A');
    buf[len++] = (char)bn_scores_fold_key('n');
    buf[len++] = (char)bn_scores_fold_key('a');
    bn_scores_draw_field(&target, &pens, FIELD_X, slot, buf, len, 1);
    dump(dir, "2-typed");
    {
        unsigned y0 = BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * slot;
        unsigned cx = BN_SCORES_NAME_X + (unsigned)len * BN_SCORES_SPACE;
        assert(ink_in(cx, cx + 9u, y0, y0 + 9u) > 0u);       /* the cursor */
        assert(ink_in(BN_SCORES_NAME_X, cx - 1u, y0, y0 + 9u) > 20u);
    }

    /* Backspace rubs the last letter out: the field goes back to what two
     * letters and a cursor looked like. */
    bn_scores_draw_field(&target, &pens, FIELD_X, slot, buf, 2u, 1);
    n_after = ink_in(BN_SCORES_NAME_X, BN_SCORES_PTS_X - 1u,
                     BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * slot,
                     BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * slot + 9u);
    bn_scores_draw_field(&target, &pens, FIELD_X, slot, buf, 3u, 1);
    bn_scores_draw_field(&target, &pens, FIELD_X, slot, buf, 2u, 1);
    assert(ink_in(BN_SCORES_NAME_X, BN_SCORES_PTS_X - 1u,
                  BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * slot,
                  BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * slot + 9u) == n_after);

    /* And the finished table, name in place and no cursor. */
    background();
    {
        uint8_t i;
        for (i = 0u; i < BN_SCORES_NAME_CAP; ++i)
            sc.name[slot][i] = (i < 3u) ? (uint8_t)buf[i] : 0u;
        sc.name_len[slot] = 3u;
    }
    bn_scores_draw_table(&target, &sc, &pens, FIELD_X);
    bn_scores_draw_heading(&target, &pens, FIELD_X, 1);
    dump(dir, "3-done");

    free(page);
    printf("test_scores_screen                ok\n");
    return 0;
}
