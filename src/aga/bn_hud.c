#include "bn_hud.h"
#include "bn_font_digits.h"

/* No / or % anywhere in this file, on purpose. BN45 lost an iteration to an
 * unresolved __lmodu: VBCC emits a runtime helper for 32-bit unsigned divide
 * and modulo that the m68k link does not provide. Digits come out by repeated
 * subtraction of powers of ten - which is also exactly how RT_STR_NUM (8838)
 * does it on the Z80. */
static const uint32_t bn_pow10[11] = {
    1ul, 10ul, 100ul, 1000ul, 10000ul, 100000ul,
    1000000ul, 10000000ul, 100000000ul, 1000000000ul, 0ul
};

uint8_t bn_hud_level_for_map_line(uint16_t nivel_vram)
{
    /* MOSTRA_PLACAR 95A6-95BD: (#1F18 - NIVEL_VRAM) >> 6, then RT_INC. */
    uint16_t delta;
    if (nivel_vram > BN_HUD_LEVEL_BASE_LINE) return 1u;
    delta = (uint16_t)(BN_HUD_LEVEL_BASE_LINE - nivel_vram);
    return (uint8_t)((delta >> 6) + 1u);
}

/* The original's scoreboard is not byte aligned: SPRITES_PLACAR puts the
 * slots at x 60, 76, 92, 116, 132, 148, 164 and 180, all 4 modulo 8, because
 * an MSX sprite sits at any pixel. So every write goes through a three-byte
 * masked window instead of a single byte. */
static int fits(const BN_PlanarTarget *t, int x, int y)
{
    if (!t || x < 0 || y < 0) return 0;
    if ((uint16_t)(((uint16_t)x >> 3) + 3u) > t->row_bytes) return 0;
    if ((uint16_t)(y + 8) > t->rows) return 0;
    return 1;
}

/* Place an 8- or 16-bit pattern at an arbitrary x. rows[] holds the pattern
 * right aligned in `wide * 8` bits.
 *
 * The mask is the pattern itself, not the cell rectangle: an MSX sprite is
 * transparent wherever its bit is 0, and the scoreboard sits over the stage.
 * Masking by the rectangle instead painted a black box around every label.
 * Nothing needs erasing here because the frontend re-blits the ring under the
 * scoreboard every frame, so last frame's glyph is already gone. */
static void put_block(const BN_PlanarTarget *t, int x, int y,
                      const uint16_t *rows, uint8_t wide,
                      uint8_t pen_upper, uint8_t pen_lower)
{
    uint16_t off = (uint16_t)((uint16_t)x >> 3);
    uint8_t shift = (uint8_t)(x & 7);
    uint8_t width = (uint8_t)(wide * 8u);
    uint8_t slide = (uint8_t)(24u - width - shift);
    uint8_t row, bit, i;

    for (row = 0; row < 8u; ++row) {
        uint32_t acc = ((uint32_t)(rows ? rows[row] : 0u)) << slide;
        uint8_t vb[3];
        uint8_t pen = (row < 4u) ? pen_upper : pen_lower;
        uint16_t at = (uint16_t)((uint16_t)((uint16_t)(y + row) * t->row_bytes) + off);

        vb[0] = (uint8_t)(acc >> 16);
        vb[1] = (uint8_t)(acc >> 8);
        vb[2] = (uint8_t)acc;

        for (bit = 0; bit < BN38_PLANES; ++bit) {
            uint8_t on = (uint8_t)((pen & (uint8_t)(1u << bit)) != 0u);
            uint8_t *dst = t->plane[bit] + at;
            for (i = 0; i < 3u; ++i) {
                if (vb[i] == 0u) continue;
                /* Inside the glyph the pixel takes the pen's colour exactly. */
                dst[i] = (uint8_t)((dst[i] & (uint8_t)~vb[i]) |
                                   (on ? vb[i] : (uint8_t)0u));
            }
        }
    }
}

int bn_hud_digit(const BN_PlanarTarget *t, int x, int y,
                 uint8_t digit, uint8_t pen_upper, uint8_t pen_lower)
{
    uint16_t rows[8];
    uint8_t i;

    if (digit >= BN_FONT_DIGIT_COUNT) return 0;
    if (!fits(t, x, y)) return 0;
    for (i = 0; i < 8u; ++i)
        rows[i] = (uint16_t)bn_font_digits[digit][i];
    put_block(t, x, y, rows, 1u, pen_upper, pen_lower);
    return 1;
}

int bn_hud_blank(const BN_PlanarTarget *t, int x, int y)
{
    /* A full-cell mask: this one really does clear the 8x8, which is what the
     * game-over blink wants. put_block() masks by the glyph and so would do
     * nothing for an all-zero pattern. */
    uint16_t rows[8];
    uint8_t i;
    if (!fits(t, x, y)) return 0;
    for (i = 0; i < 8u; ++i) rows[i] = 0x00FFu;
    put_block(t, x, y, rows, 1u, 0u, 0u);
    return 1;
}

int bn_hud_number(const BN_PlanarTarget *t, int x, int y,
                  uint32_t value, uint8_t cols,
                  uint8_t pen_upper, uint8_t pen_lower)
{
    uint32_t v = value;
    uint8_t i;

    if (!t || cols == 0u || cols > 10u) return 0;
    if (!fits(t, x, y)) return 0;
    if (!fits(t, x + (int)(cols - 1u) * 8, y)) return 0;

    /* A value wider than the field shows all nines, never wrong digits. */
    if (v >= bn_pow10[cols]) v = (uint32_t)(bn_pow10[cols] - 1ul);

    for (i = cols; i > 0u; --i) {
        uint32_t p = bn_pow10[i - 1u];
        uint8_t d = 0u;
        while (v >= p) { v -= p; ++d; }
        /* Zero padded: RT_STR_NUM emits a digit for every power of ten. */
        if (!bn_hud_digit(t, x + (int)(cols - i) * 8, y, d,
                          pen_upper, pen_lower)) return 0;
    }
    return 1;
}

int bn_hud_sprite_half(const BN_PlanarTarget *t, const uint8_t *page,
                       uint8_t pattern, int x, int y, uint8_t half,
                       uint8_t pen_upper, uint8_t pen_lower)
{
    uint16_t rows[8];
    uint8_t i;

    if (!page || half > 1u) return 0;
    if (!fits(t, x, y)) return 0;
    for (i = 0; i < 8u; ++i)
        rows[i] = bn39_sprite_row(page, pattern, (uint8_t)(half * 8u + i));
    put_block(t, x, y, rows, 2u, pen_upper, pen_lower);
    return 1;
}

int bn_hud_blank_score_at(const BN_PlanarTarget *t, int y_top)
{
    uint8_t c;
    for (c = 0; c <= BN_HUD_SCORE_COLS; ++c)
        if (!bn_hud_blank(t, BN_HUD_X_SCORE + (int)c * 8, y_top)) return 0;
    return 1;
}

int bn_hud_blank_score(const BN_PlanarTarget *t)
{
    return bn_hud_blank_score_at(t, BN_HUD_TOP_Y);
}

int bn_hud_draw(const BN_PlanarTarget *t, const uint8_t *page,
                const BN_GameState *game, uint8_t level,
                const BN_HudPens *pens)
{
    return bn_hud_draw_at(t, page, game, level, pens, BN_HUD_TOP_Y);
}

/* The two lines are eight pixels apart wherever the band is put, because
 * that is how the original's 16x16 sprites carry them: a character at +0
 * is the top line and the same sprite's +8 is the bottom one. */
int bn_hud_draw_at(const BN_PlanarTarget *t, const uint8_t *page,
                   const BN_GameState *game, uint8_t level,
                   const BN_HudPens *pens, int y_top)
{
    const int top = y_top;
    const int bottom = y_top + 8;
    uint8_t tu, tl, bo;
    int ok = 1;

    if (!t || !page || !game || !pens) return 0;
    tu = pens->top_upper; tl = pens->top_lower; bo = pens->bottom;

    /* Top line: LEVEL: <nn>   SCORE: <nnnnn0> */
    ok &= bn_hud_sprite_half(t, page, BN_HUD_PAT_A, BN_HUD_X_LABEL_A, top, 0u, tu, tl);
    ok &= bn_hud_sprite_half(t, page, BN_HUD_PAT_B, BN_HUD_X_LABEL_B, top, 0u, tu, tl);
    ok &= bn_hud_number(t, BN_HUD_X_NUMS, top, level, BN_HUD_NUM_COLS, tu, tl);
    ok &= bn_hud_sprite_half(t, page, BN_HUD_PAT_C, BN_HUD_X_LABEL_C, top, 0u, tu, tl);
    ok &= bn_hud_sprite_half(t, page, BN_HUD_PAT_D, BN_HUD_X_LABEL_D, top, 0u, tu, tl);
    ok &= bn_hud_number(t, BN_HUD_X_SCORE, top, game->score, BN_HUD_SCORE_COLS, tu, tl);
    /* The literal "0" MOSTRA_PLACAR appends at #C790: the score reads x10. */
    ok &= bn_hud_digit(t, BN_HUD_X_SCORE + BN_HUD_SCORE_COLS * 8, top, 0u, tu, tl);

    /* Bottom line: BALLS: <nn>   EB: and the four bonus circles. */
    ok &= bn_hud_sprite_half(t, page, BN_HUD_PAT_A, BN_HUD_X_LABEL_A, bottom, 1u, bo, bo);
    ok &= bn_hud_sprite_half(t, page, BN_HUD_PAT_B, BN_HUD_X_LABEL_B, bottom, 1u, bo, bo);
    ok &= bn_hud_number(t, BN_HUD_X_NUMS, bottom, game->lives, BN_HUD_NUM_COLS, bo, bo);
    ok &= bn_hud_sprite_half(t, page, BN_HUD_PAT_C, BN_HUD_X_LABEL_C, bottom, 1u, bo, bo);
    /* The four bonus ovals, each in its own colour while BLOCO_BONUS has it
     * lit and in the bottom-line colour while it does not. */
    {
        static const uint8_t oval_pat[BN_BONUS_COUNT] = {
            BN_HUD_PAT_D, BN_HUD_PAT_E, BN_HUD_PAT_F, BN_HUD_PAT_G
        };
        static const int oval_x[BN_BONUS_COUNT] = {
            BN_HUD_X_LABEL_D, BN_HUD_X_SCORE, BN_HUD_X_SCORE + 16, BN_HUD_X_SCORE + 32
        };
        uint8_t i;
        for (i = 0; i < BN_BONUS_COUNT; ++i) {
            uint8_t pen = bn_game_bonus_lit(game, i) ? pens->bonus[i] : bo;
            ok &= bn_hud_sprite_half(t, page, oval_pat[i], oval_x[i],
                                     bottom, 1u, pen, pen);
        }
    }

    return ok;
}
