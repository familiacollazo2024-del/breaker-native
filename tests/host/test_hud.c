/* The scoreboard: MOSTRA_PLACAR (9586) with the original geometry, the
 * original labels and the original digit font. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_game_core.h"
#include "bn_hud.h"
#include "bn_font_digits.h"
#include "bn_map_data.h"
#include "bn_sprites.h"

/* Pens with several bits set exercise all six planes. The frontend picks its
 * own; the scoreboard takes them as parameters. */
#define PEN_TU 62u
#define PEN_TL 63u
#define PEN_BO 59u

#define BPR  40u
#define ROWS BN39_VISIBLE_LINES

static uint8_t *plane[BN38_PLANES];
static BN_PlanarTarget target;
static uint8_t *page;

static void setup(void)
{
    uint8_t i;
    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * ROWS);
        assert(plane[i]);
        target.plane[i] = plane[i];
    }
    target.row_bytes = BPR;
    target.rows = ROWS;
}
static void teardown(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) free(plane[i]);
    free(page);
}
static void clear(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) memset(plane[i], 0, BPR * ROWS);
}

/* Read back one row of a block drawn at an arbitrary x, undoing the shift,
 * and check that no plane outside the pen was touched inside the mask. */
static uint16_t read_bits(int x, int y, int row, uint8_t wide, uint8_t pen)
{
    uint16_t off = (uint16_t)(x >> 3);
    uint8_t shift = (uint8_t)(x & 7);
    uint8_t width = (uint8_t)(wide * 8u);
    uint8_t slide = (uint8_t)(24u - width - shift);
    uint32_t mask = (uint32_t)(((uint32_t)1ul << width) - 1ul) << slide;
    uint32_t got = 0ul;
    int seen = 0;
    uint8_t bit;

    for (bit = 0; bit < BN38_PLANES; ++bit) {
        uint16_t at = (uint16_t)(y + row) * BPR + off;
        uint32_t v = ((uint32_t)plane[bit][at] << 16) |
                     ((uint32_t)plane[bit][at + 1u] << 8) |
                      (uint32_t)plane[bit][at + 2u];
        v &= mask;
        if ((pen & (uint8_t)(1u << bit)) != 0u) { got = v; seen = 1; }
        else assert(v == 0ul);
    }
    /* pen 0 means "nothing should be here": every plane was just asserted clear. */
    assert(seen || pen == 0u);
    return (uint16_t)(got >> slide);
}

static void read_block(int x, int y, uint8_t wide,
                       uint8_t pen_upper, uint8_t pen_lower, uint16_t out[8])
{
    int row;
    for (row = 0; row < 8; ++row)
        out[row] = read_bits(x, y, row, wide, (row < 4) ? pen_upper : pen_lower);
}

static void test_font_is_original(void)
{
    static const uint8_t zero[8] = { 0x3E, 0x73, 0x73, 0x73, 0x73, 0x73, 0x3E, 0x00 };
    assert(memcmp(bn_font_digits[0], zero, 8) == 0);
}

/* A digit is two-tone: rows 0-3 in one pen, rows 4-7 in the other, which is
 * the colour table the game loads for slots 8-15. */
static void test_digit_two_tone(void)
{
    uint16_t got[8];
    uint8_t d;

    for (d = 0; d < 10u; ++d) {
        clear();
        assert(bn_hud_digit(&target, 8 * (int)d, 16, d, PEN_TU, PEN_TL));
        read_block(8 * (int)d, 16, 1u, PEN_TU, PEN_TL, got);
        for (uint8_t r = 0; r < 8u; ++r)
            assert(got[r] == (uint16_t)bn_font_digits[d][r]);
    }
    assert(!bn_hud_digit(&target, 0, 16, 10u, PEN_TU, PEN_TL));
    assert(!bn_hud_digit(&target, 0, (int)ROWS - 4, 0u, PEN_TU, PEN_TL));
}

/* RT_STR_NUM emits a digit for every power of ten: zero padded, not blanked.
 *
 * Each case clears first: the scoreboard draws like a sprite and does not
 * erase what is under it. The frontend re-blits the ring beneath the band
 * every frame, so on screen the previous digits are already gone. */
static void test_number_is_zero_padded(void)
{
    uint16_t got[8];
    int c;
    const uint8_t want[5] = { 0, 4, 2, 1, 0 }; /* 4210 in five columns */

    clear();
    assert(bn_hud_number(&target, 0, 32, 4210u, 5u, PEN_TU, PEN_TL));
    for (c = 0; c < 5; ++c) {
        read_block(c * 8, 32, 1u, PEN_TU, PEN_TL, got);
        assert(got[0] == (uint16_t)bn_font_digits[want[c]][0]);
    }

    /* Zero shows as 00000, never blank. */
    clear();
    assert(bn_hud_number(&target, 0, 32, 0u, 5u, PEN_TU, PEN_TL));
    for (c = 0; c < 5; ++c) {
        read_block(c * 8, 32, 1u, PEN_TU, PEN_TL, got);
        assert(got[0] == (uint16_t)bn_font_digits[0][0]);
    }

    /* Too wide for the field: all nines. */
    clear();
    assert(bn_hud_number(&target, 0, 48, 1234567ul, 3u, PEN_TU, PEN_TL));
    for (c = 0; c < 3; ++c) {
        read_block(c * 8, 48, 1u, PEN_TU, PEN_TL, got);
        assert(got[0] == (uint16_t)bn_font_digits[9][0]);
    }

    /* Every value up to five digits round-trips. */
    {
        unsigned long v;
        for (v = 0; v < 100000ul; v += 997ul) {
            unsigned long rest = v;
            clear();
            assert(bn_hud_number(&target, 0, 64, (uint32_t)v, 5u, PEN_TU, PEN_TL));
            for (c = 4; c >= 0; --c) {
                unsigned long d = rest - ((rest / 10ul) * 10ul);
                read_block(c * 8, 64, 1u, PEN_TU, PEN_TL, got);
                assert(got[0] == (uint16_t)bn_font_digits[d][0]);
                rest /= 10ul;
            }
        }
    }
}

/* The labels are not redrawn: they come from the sprite pattern table of the
 * original page, where MOSTRA_PLACAR's own write addresses land. */
static void test_labels_come_from_the_page(void)
{
    uint16_t got[8];
    uint8_t i, half;
    const uint8_t pats[4] = { BN_HUD_PAT_A, BN_HUD_PAT_B, BN_HUD_PAT_C, BN_HUD_PAT_D };

    for (half = 0; half < 2u; ++half) {
        for (i = 0; i < 4u; ++i) {
            int x = 8 + (int)i * 16;
            uint8_t r;
            clear(); /* the band draws like a sprite: it does not erase */
            assert(bn_hud_sprite_half(&target, page, pats[i], x, 80, half, PEN_TU, PEN_TL));
            read_block(x, 80, 2u, PEN_TU, PEN_TL, got);
            for (r = 0; r < 8u; ++r)
                assert(got[r] == bn39_sprite_row(page, pats[i], (uint8_t)(half * 8u + r)));
        }
    }
    /* #C000 + #C8*8 is #C640, the address MOSTRA_PLACAR writes the level to. */
    assert(BN39_SPRITE_TABLE + 0xC8u * 8u == 0xC640u);
    assert(BN39_SPRITE_TABLE + 0xE8u * 8u == 0xC740u);
    /* And the labels really carry ink, in both halves. */
    for (i = 0; i < 4u; ++i) {
        uint16_t ink = 0u;
        uint8_t r;
        for (r = 0; r < 16u; ++r) ink |= bn39_sprite_row(page, pats[i], r);
        assert(ink != 0u);
    }
}

static void test_level(void)
{
    assert(bn_hud_level_for_map_line(0x1F18u) == 1u);
    assert(bn_hud_level_for_map_line(0x1F18u - 64u) == 2u);
    assert(bn_hud_level_for_map_line(0x1F18u - 128u) == 3u);
    assert(bn_hud_level_for_map_line(0x1F18u + 200u) == 1u);
}

static void test_scoreboard(void)
{
    BN_GameState g;
    BN_HudPens pens;
    uint16_t got[8];

    pens.top_upper = PEN_TU; pens.top_lower = PEN_TL; pens.bottom = PEN_BO;
    clear();
    bn_game_init(&g);
    g.score = 116u;
    g.lives = 3u;
    assert(bn_hud_draw(&target, page, &g, 2u, &pens));

    /* SCORE:00116 then the appended "0" - the board reads 001160, x10. */
    {
        const uint8_t want[6] = { 0, 0, 1, 1, 6, 0 };
        int c;
        for (c = 0; c < 6; ++c) {
            read_block(BN_HUD_X_SCORE + c * 8, BN_HUD_TOP_Y, 1u, PEN_TU, PEN_TL, got);
            assert(got[0] == (uint16_t)bn_font_digits[want[c]][0]);
        }
    }
    /* LEVEL:02 on the top line, BALLS:03 on the bottom, both zero padded. */
    read_block(BN_HUD_X_NUMS, BN_HUD_TOP_Y, 1u, PEN_TU, PEN_TL, got);
    assert(got[0] == (uint16_t)bn_font_digits[0][0]);
    read_block(BN_HUD_X_NUMS + 8, BN_HUD_TOP_Y, 1u, PEN_TU, PEN_TL, got);
    assert(got[0] == (uint16_t)bn_font_digits[2][0]);
    read_block(BN_HUD_X_NUMS, BN_HUD_BOTTOM_Y, 1u, PEN_BO, PEN_BO, got);
    assert(got[0] == (uint16_t)bn_font_digits[0][0]);
    read_block(BN_HUD_X_NUMS + 8, BN_HUD_BOTTOM_Y, 1u, PEN_BO, PEN_BO, got);
    assert(got[0] == (uint16_t)bn_font_digits[3][0]);

    /* The labels on both lines are the page's bitmaps. */
    read_block(BN_HUD_X_LABEL_A, BN_HUD_TOP_Y, 2u, PEN_TU, PEN_TL, got);
    assert(got[1] == bn39_sprite_row(page, BN_HUD_PAT_A, 1u));
    read_block(BN_HUD_X_LABEL_A, BN_HUD_BOTTOM_Y, 2u, PEN_BO, PEN_BO, got);
    assert(got[1] == bn39_sprite_row(page, BN_HUD_PAT_A, 9u));

    /* The blink clears only the score field. */
    assert(bn_hud_blank_score(&target));
    read_block(BN_HUD_X_SCORE, BN_HUD_TOP_Y, 1u, 0u, 0u, got);
    assert(got[0] == 0u);
    read_block(BN_HUD_X_NUMS, BN_HUD_TOP_Y, 1u, PEN_TU, PEN_TL, got);
    assert(got[0] != 0u); /* the level survives */
}

/* The band is where SPRITES_PLACAR puts it, and it fits the real screen. */
/* The scoreboard is a sprite overlay: it must leave the stage untouched
 * wherever its pattern bit is 0. Masking by the cell rectangle instead put a
 * black box around every label. */
static void test_background_survives(void)
{
    BN_GameState g;
    BN_HudPens pens;
    static uint8_t before[BN38_PLANES][16][BPR];
    uint8_t bit, row;
    uint16_t b;
    int touched = 0;

    pens.top_upper = PEN_TU; pens.top_lower = PEN_TL; pens.bottom = PEN_BO;
    clear();
    /* A busy background, like the stage under the band. */
    for (bit = 0; bit < BN38_PLANES; ++bit)
        memset(plane[bit], (int)(0xA5u + bit), BPR * ROWS);
    for (bit = 0; bit < BN38_PLANES; ++bit)
        for (row = 0; row < 16u; ++row)
            memcpy(before[bit][row], plane[bit] + (BN_HUD_Y + row) * BPR, BPR);

    bn_game_init(&g);
    assert(bn_hud_draw(&target, page, &g, 1u, &pens));

    for (bit = 0; bit < BN38_PLANES; ++bit) {
        for (row = 0; row < 16u; ++row) {
            const uint8_t *now = plane[bit] + (BN_HUD_Y + row) * BPR;
            for (b = 0; b < BPR; ++b) {
                /* Outside the band's x range nothing may change at all. */
                int x0 = (int)b * 8;
                if (x0 + 8 <= BN_HUD_X_LABEL_A || x0 >= BN_HUD_X_SCORE + 48)
                    assert(now[b] == before[bit][row][b]);
                else if (now[b] != before[bit][row][b]) touched = 1;
            }
        }
    }
    assert(touched); /* and inside it, something was drawn */

    /* Rows above and below the 16-line band are never touched. */
    for (bit = 0; bit < BN38_PLANES; ++bit) {
        for (b = 0; b < BPR; ++b) {
            assert(plane[bit][(BN_HUD_Y - 1) * BPR + b] == (uint8_t)(0xA5u + bit));
            assert(plane[bit][(BN_HUD_Y + 16) * BPR + b] == (uint8_t)(0xA5u + bit));
        }
    }
}

static void test_geometry(void)
{
    assert(BN_HUD_Y == 0xC3);                       /* SPRITES_PLACAR: #BE+5 */
    assert(BN_HUD_Y + BN_HUD_HEIGHT <= (int)BN39_VISIBLE_LINES);
    assert(BN_HUD_Y >= 0xB6 + 6);                   /* below the lower paddle */
    assert(BN_HUD_X_LABEL_A == 60 && BN_HUD_X_NUMS == 92);
    assert((BN_HUD_X_LABEL_A & 7) == 4); /* MSX sprites sit at any pixel */
    assert(BN_HUD_X_LABEL_C == 116 && BN_HUD_X_SCORE == 148);
    assert(BN_HUD_X_SCORE + (BN_HUD_SCORE_COLS + 1) * 8 <= 320);
    assert(BN39_VISIBLE_LINES == 212u);
    /* The band below the stage, where the scoreboard belongs. */
    assert(BN39_FIELD_LINES == 192u);
    assert(BN_HUD_Y >= (int)BN39_FIELD_LINES);
    assert(BN_HUD_Y + BN_HUD_HEIGHT <= (int)BN39_VISIBLE_LINES);
    /* RAQ2's sprites end on the last field line, which is what fixes 192. */
    assert(0xB6 - BN_SPR_ORIGIN + 16 == (int)BN39_FIELD_LINES);
}

int main(void)
{
    setup();
    test_font_is_original();
    test_digit_two_tone();
    test_number_is_zero_padded();
    test_labels_come_from_the_page();
    test_level();
    test_scoreboard();
    test_background_survives();
    test_geometry();
    teardown();
    puts("HUD: PASS");
    return 0;
}
