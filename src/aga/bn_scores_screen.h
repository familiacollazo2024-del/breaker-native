#ifndef BN_SCORES_SCREEN_H
#define BN_SCORES_SCREEN_H
/* What TELA_RECORDES (B121) draws: the seven rows of the table, the
 * heading above them, and the field the name is typed into.
 *
 * The text prints with TXT_COR_FUNDO = 1 (B145) - a colour, the same dark
 * navy the boxes in the map are filled with, not transparency. That is
 * what lets LE_NOME rub a character out by printing a space over it, so
 * everything here draws opaque.
 *
 * Coordinates are in the original's 256-pixel picture; field_x says where
 * that picture sits in the target's wider bitmap. */
#include <stdint.h>
#include "bn_hud.h"
#include "bn_scores.h"

#define BN_SCORES_NAME_X   0x24   /* B216 */
#define BN_SCORES_NAME_Y0  0x2A   /* B203: y = #2A + #10 * row */
#define BN_SCORES_PTS_X    0xA4   /* B246 */
#define BN_SCORES_PTS_Y0   0x32   /* B233 */
#define BN_SCORES_ROW_H    0x10
#define BN_SCORES_HEAD_X   0x3C   /* B277 */
#define BN_SCORES_HEAD_Y   0x22
#define BN_SCORES_SPACE    8u     /* TXT_ESPACO at B14D */
#define BN_SCORES_HEAD_SP  6u     /* and at B289, for "Your name please" */
#define BN_SCORES_BG_COLOR 0x01u  /* TXT_COR_FUNDO */
#define BN_SCORES_CURSOR   0xDFu  /* TXT_APAGA_CURSOR (A493): an underscore */

typedef struct {
    uint8_t pen_text;    /* #FC */
    uint8_t pen_shadow;  /* #1C */
    uint8_t pen_bg;      /* the pen for BN_SCORES_BG_COLOR */
} BN_ScoresPens;

/* The seven rows: the name on the left, and the score with the "0" that
 * B266 prints after RT_STR_NUM's five digits. */
void bn_scores_draw_table(const BN_PlanarTarget *target, const BN_Scores *sc,
                          const BN_ScoresPens *pens, int field_x);

/* asking draws "Your name please" (B291); otherwise " HIGHSCORES" (B32A). */
void bn_scores_draw_heading(const BN_PlanarTarget *target,
                            const BN_ScoresPens *pens, int field_x,
                            int asking);

/* The name being typed on the row the new score took, blanked first and
 * with the underscore after it while cursor is set. */
void bn_scores_draw_field(const BN_PlanarTarget *target,
                          const BN_ScoresPens *pens, int field_x,
                          uint8_t slot, const char *buf, uint8_t len,
                          int cursor);

/* #C1 "NONYMOUS" at B305, which B302-B31E puts in when the name is left
 * empty. */
extern const char bn_scores_anon_text[9];

#endif
