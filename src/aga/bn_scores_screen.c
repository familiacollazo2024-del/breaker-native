#include "bn_scores_screen.h"
#include "bn_text.h"

/* #D9 "OUR NAME PLEASE" at B291 and " HIGHSCORES" at B32A, in the case
 * fold the font reads. */
static const char ask_text[] = {
    (char)0xD9,'O','U','R',' ','N','A','M','E',' ','P','L','E','A','S','E'
};
static const char none_text[] = {
    ' ',(char)0xC8,(char)0xC9,(char)0xC7,(char)0xC8,(char)0xD3,
    (char)0xC3,(char)0xCF,(char)0xD2,(char)0xC5,(char)0xD3
};
const char bn_scores_anon_text[9] = {
    (char)0xC1,'N','O','N','Y','M','O','U','S'
};

static void style_of(BN_TextStyle *st, const BN_ScoresPens *p, uint8_t advance)
{
    st->pen_text = p->pen_text;
    st->pen_shadow = p->pen_shadow;
    st->tall = 0u;          /* TXT_ALTO_DESLIGA at B13B */
    st->advance = advance;
    st->surround = 0u;      /* TXT_SOMBRA 0 at B138 */
    st->opaque = 1u;
    st->pen_bg = p->pen_bg;
}

/* RT_STR_NUM (8838) gives five digits and B266 prints a "0" after them:
 * the table keeps the score divided by ten, as the scoreboard does. */
static void digits_of(char *out, uint16_t points)
{
    int i;
    for (i = 4; i >= 0; --i) {
        out[i] = (char)('0' + (points % 10u));
        points = (uint16_t)(points / 10u);
    }
    out[5] = '0';
}

void bn_scores_draw_table(const BN_PlanarTarget *t, const BN_Scores *sc,
                          const BN_ScoresPens *pens, int field_x)
{
    BN_TextStyle st;
    uint8_t row;

    if (!t || !sc || !pens) return;
    style_of(&st, pens, (uint8_t)BN_SCORES_SPACE);
    for (row = 1u; row <= BN_SCORES_SLOTS; ++row) {
        char digits[6];
        bn_text_draw_styled(t, (const char *)sc->name[row],
                            (uint16_t)sc->name_len[row],
                            field_x + BN_SCORES_NAME_X,
                            BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * (int)row,
                            &st);
        digits_of(digits, sc->points[row]);
        bn_text_draw_styled(t, digits, 6u,
                            field_x + BN_SCORES_PTS_X,
                            BN_SCORES_PTS_Y0 + BN_SCORES_ROW_H * (int)row,
                            &st);
    }
}

void bn_scores_draw_heading(const BN_PlanarTarget *t,
                            const BN_ScoresPens *pens, int field_x,
                            int asking)
{
    BN_TextStyle st;

    if (!t || !pens) return;
    /* B289 narrows the spacing to 6 for the question; the other branch
     * never touches TXT_ESPACO, so it prints at 8. */
    style_of(&st, pens, asking ? (uint8_t)BN_SCORES_HEAD_SP
                               : (uint8_t)BN_SCORES_SPACE);
    if (asking)
        bn_text_draw_styled(t, ask_text, (uint16_t)sizeof ask_text,
                            field_x + BN_SCORES_HEAD_X, BN_SCORES_HEAD_Y, &st);
    else
        bn_text_draw_styled(t, none_text, (uint16_t)sizeof none_text,
                            field_x + BN_SCORES_HEAD_X, BN_SCORES_HEAD_Y, &st);
}

void bn_scores_draw_field(const BN_PlanarTarget *t, const BN_ScoresPens *pens,
                          int field_x, uint8_t slot, const char *buf,
                          uint8_t len, int cursor)
{
    BN_TextStyle st;
    char blank[BN_SCORES_NAME_MAX + 1u];
    uint8_t i;
    int x, y;

    if (!t || !pens || slot < 1u || slot > BN_SCORES_SLOTS) return;
    style_of(&st, pens, (uint8_t)BN_SCORES_SPACE);
    x = field_x + BN_SCORES_NAME_X;
    y = BN_SCORES_NAME_Y0 + BN_SCORES_ROW_H * (int)slot;

    /* A4B8-A4DD: LE_NOME opens by printing max+1 spaces, which with an
     * opaque background clears the field, then comes back to the start. */
    for (i = 0u; i <= BN_SCORES_NAME_MAX; ++i) blank[i] = ' ';
    bn_text_draw_styled(t, blank, (uint16_t)(BN_SCORES_NAME_MAX + 1u),
                        x, y, &st);
    if (len && buf) bn_text_draw_styled(t, buf, (uint16_t)len, x, y, &st);
    if (cursor) {
        const char under[1] = { (char)BN_SCORES_CURSOR };
        bn_text_draw_styled(t, under, 1u,
                            x + (int)len * (int)BN_SCORES_SPACE, y, &st);
    }
}
