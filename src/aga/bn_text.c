#include "bn_text.h"
#include "bn_font_text.h"

#define CELL 10u   /* the 10x10 box IMPRIME_CHAR builds in #F444 */
#define CELL_TALL 18u /* and 10x18 once TXT_ALTO is on */

static void put(const BN_PlanarTarget *t, int x, int y, uint8_t pen)
{
    uint8_t p;
    uint16_t byte;
    uint8_t bit;

    if (x < 0 || y < 0) return;
    if ((uint16_t)y >= t->rows) return;
    byte = (uint16_t)(x >> 3);
    if (byte >= t->row_bytes) return;
    bit = (uint8_t)(0x80u >> (x & 7));

    for (p = 0; p < BN38_PLANES; ++p) {
        uint8_t *row = t->plane[p] + (uint32_t)y * t->row_bytes;
        if (((pen >> p) & 1u) != 0u) row[byte] |= bit;
        else row[byte] &= (uint8_t)~bit;
    }
}

void bn_text_draw(const BN_PlanarTarget *t, const char *s, uint16_t len,
                  int x, int y, uint8_t pen_text, uint8_t pen_shadow)
{
    BN_TextStyle style;
    style.pen_text = pen_text;
    style.pen_shadow = pen_shadow;
    style.tall = 0u;
    style.advance = (uint8_t)BN_TEXT_ADVANCE;
    style.surround = 0u;
    style.opaque = 0u;
    style.pen_bg = 0u;
    bn_text_draw_styled(t, s, len, x, y, &style);
}

void bn_text_draw_styled(const BN_PlanarTarget *t, const char *s,
                         uint16_t len, int x, int y,
                         const BN_TextStyle *style)
{
    uint16_t i;
    uint8_t  rows, scale;

    if (!t || !s || !style) return;
    rows = style->tall ? CELL_TALL : CELL;
    scale = style->tall ? 2u : 1u;

    for (i = 0u; i < len; ++i) {
        /* A36A-A391: bit 7 takes off #60, bit 6 flips #20. */
        uint8_t code = bn_font_text_code((uint8_t)s[i]);
        const uint8_t *glyph = bn_font_text_glyph(code);
        uint8_t cell[CELL_TALL][CELL];
        uint8_t r, c;

        /* A340-A353: the box starts filled with the background. */
        for (r = 0u; r < rows; ++r)
            for (c = 0u; c < CELL; ++c) cell[r][c] = 0u;

        /* TXT_EXPANDE (A26D): the glyph goes in at (1,1), each of its rows
         * written once, or twice with TXT_ALTO. */
        for (r = 0u; r < 8u; ++r)
            for (c = 0u; c < 8u; ++c)
                if ((glyph[r] & (uint8_t)(0x80u >> c)) != 0u) {
                    uint8_t k;
                    for (k = 0u; k < scale; ++k)
                        cell[(uint8_t)(r * scale + k + 1u)][c + 1u] = 1u;
                }

        /* TXT_CONTORNO (A28C): the shadow colour goes on the background
         * pixels beside each glyph pixel - right, below and below-right,
         * and with TXT_SOMBRA set the other five as well. Walking
         * backwards keeps a shadow pixel from seeding another one. */
        for (r = rows; r-- > 0u; ) {
            for (c = CELL; c-- > 0u; ) {
                int dr, dc;
                if (cell[r][c] != 1u) continue;
                for (dr = 0; dr <= 1; ++dr) {
                    for (dc = 0; dc <= 1; ++dc) {
                        int rr = (int)r + dr, cc = (int)c + dc;
                        if (dr == 0 && dc == 0) continue;
                        if (rr < (int)rows && cc < (int)CELL &&
                            cell[rr][cc] == 0u) cell[rr][cc] = 2u;
                    }
                }
                if (!style->surround) continue;
                for (dr = -1; dr <= 1; ++dr) {
                    for (dc = -1; dc <= 1; ++dc) {
                        int rr = (int)r + dr, cc = (int)c + dc;
                        if (rr < 0 || cc < 0) continue;
                        if (rr >= (int)rows || cc >= (int)CELL) continue;
                        if (cell[rr][cc] == 0u) cell[rr][cc] = 2u;
                    }
                }
            }
        }

        /* With TXT_COR_FUNDO transparent only 1 and 2 are drawn; with a
         * colour behind them the whole cell goes down. */
        for (r = 0u; r < rows; ++r)
            for (c = 0u; c < CELL; ++c) {
                if (cell[r][c] == 1u)
                    put(t, x + (int)c, y + (int)r, style->pen_text);
                else if (cell[r][c] == 2u)
                    put(t, x + (int)c, y + (int)r, style->pen_shadow);
                else if (style->opaque)
                    put(t, x + (int)c, y + (int)r, style->pen_bg);
            }

        x += (int)style->advance;
    }
}

uint16_t bn_text_width(uint16_t len)
{
    if (len == 0u) return 0u;
    /* The last cell is 10 wide; the ones before it advance by seven. */
    return (uint16_t)((len - 1u) * BN_TEXT_ADVANCE + CELL);
}
