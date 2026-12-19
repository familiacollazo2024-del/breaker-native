#ifndef BN_HUD_H
#define BN_HUD_H

/* The scoreboard - MOSTRA_PLACAR (9586) and SPRITES_PLACAR (A9BF) on AGA.
 *
 * The original builds it from eight 16x16 sprites, all at Y = #BE+5 = #C3,
 * so the band is 16 pixels tall and holds TWO text lines of 8 pixels each.
 * A 16x16 sprite pattern is 32 bytes: a character written at +0 lands top
 * left, +8 bottom left, +16 top right, +24 bottom right - which is how one
 * sprite carries the level on its top line and the lives on its bottom line
 * (MOSTRA_PLACAR writes #C640 and #C648, eight bytes apart).
 *
 *   slot  pattern   X    top line            bottom line
 *     8     #C0     60   "LEVEL:"            "BALLS:"
 *     9     #C4     76     (continues)         (continues)
 *    10     #C8     92   level digits        lives digits
 *    11     #E0    116   "SCORE:"            "EB:"
 *    12     #E4    132     (continues)       bonus circle
 *    13     #E8    148   score digits        bonus circle
 *    14     #EC    164     (continues)       bonus circle
 *    15     #F0    180     (continues)       bonus circle
 *
 * The labels and the circles are fixed bitmaps living in the sprite pattern
 * table of the original page, so they are drawn from the data rather than
 * redrawn by hand. Only the digits are generated, with FONTE_DIGITOS.
 *
 * Colours come from the VDP colour table the game loads for slots 8-15:
 * rows 0-3 colour 14 (#FF0), rows 4-7 colour 15 (#FFF), rows 8-15 colour 0
 * (#000, opaque through the TP bit of R#8). So the top line is yellow over
 * white and the bottom line is black. */

#include <stdint.h>
#include "bn_game_core.h"
#include "bn_scroll_ring_bn38.h"
#include "bn_line_renderer_bn39.h"

typedef struct BN_PlanarTarget {
    uint8_t *plane[BN38_PLANES];
    uint16_t row_bytes;
    uint16_t rows;
} BN_PlanarTarget;

/* The three pens the scoreboard needs, in the original's colours. */
typedef struct BN_HudPens {
    uint8_t top_upper;  /* rows 0-3 of the top line    - colour 14, #FF0 */
    uint8_t top_lower;  /* rows 4-7 of the top line    - colour 15, #FFF */
    uint8_t bottom;     /* the whole bottom line       - colour 0,  #000 */
    /* One pen per bonus oval, in the colour BLOCO_BONUS lights it with:
     * red 10, green 12, blue 9, yellow 14. An unlit oval is drawn in
     * `bottom`, because the original writes colour 0 into its sprite and
     * the TP bit makes that an opaque black. */
    uint8_t bonus[BN_BONUS_COUNT];
} BN_HudPens;

/* Y of the sprite band, and the two text lines inside it. */
#define BN_HUD_Y          195
#define BN_HUD_TOP_Y      (BN_HUD_Y)
#define BN_HUD_BOTTOM_Y   (BN_HUD_Y + 8)
#define BN_HUD_HEIGHT     16

/* X of each slot, straight from SPRITES_PLACAR. */
#define BN_HUD_X_LABEL_A  60   /* LEVEL: / BALLS:, patterns #C0 and #C4 */
#define BN_HUD_X_LABEL_B  76
#define BN_HUD_X_NUMS     92   /* level on top, lives below: 2 cells     */
#define BN_HUD_X_LABEL_C  116  /* SCORE: / EB:, patterns #E0 and #E4     */
#define BN_HUD_X_LABEL_D  132
#define BN_HUD_X_SCORE    148  /* 6 cells: 5 PONTOS digits plus the "0"  */

#define BN_HUD_NUM_COLS    2
#define BN_HUD_SCORE_COLS  5   /* RT_STR_NUM produces five, zero padded  */

/* Patterns, for the fixed halves taken from the page. */
#define BN_HUD_PAT_A 0xC0u
#define BN_HUD_PAT_B 0xC4u
#define BN_HUD_PAT_C 0xE0u
#define BN_HUD_PAT_D 0xE4u
#define BN_HUD_PAT_E 0xE8u
#define BN_HUD_PAT_F 0xECu
#define BN_HUD_PAT_G 0xF0u

/* The level MOSTRA_PLACAR shows: (#1F18 - NIVEL_VRAM) >> 6, then RT_INC. */
#define BN_HUD_LEVEL_BASE_LINE 0x1F18u
uint8_t bn_hud_level_for_map_line(uint16_t nivel_vram);

/* One 8x8 digit glyph, at any x: the original's slots are 4 modulo 8. */
int bn_hud_digit(const BN_PlanarTarget *target, int x, int y,
                 uint8_t digit, uint8_t pen_upper, uint8_t pen_lower);

/* Blank one 8x8 cell. */
int bn_hud_blank(const BN_PlanarTarget *target, int x, int y);

/* An unsigned value in `cols` columns, zero padded on the left, the way
 * RT_STR_NUM (8838) fills five digits by repeated subtraction of powers of
 * ten and RT_STR_RIGHT then keeps the rightmost ones. A value too large for
 * the field shows all nines rather than wrong digits. */
int bn_hud_number(const BN_PlanarTarget *target, int x, int y,
                  uint32_t value, uint8_t cols,
                  uint8_t pen_upper, uint8_t pen_lower);

/* Eight rows of a 16x16 sprite pattern straight from the original page:
 * half 0 is the top line, half 1 the bottom. This is how the labels and the
 * bonus circles are drawn. */
int bn_hud_sprite_half(const BN_PlanarTarget *target, const uint8_t *page,
                       uint8_t pattern, int x, int y, uint8_t half,
                       uint8_t pen_upper, uint8_t pen_lower);

/* The whole scoreboard, with its top line at `y_top` instead of at
 * BN_HUD_Y. The frontend draws it once into a 16-row strip of its own,
 * whose first row is row 0, and copies that strip into the screen every
 * frame; redrawing it in place cost 284 of the 313 lines of a PAL field
 * on a 14 MHz 020, because every glyph pixel is a read-modify-write in
 * six planes of Chip RAM. */
int bn_hud_draw_at(const BN_PlanarTarget *target, const uint8_t *page,
                   const BN_GameState *game, uint8_t level,
                   const BN_HudPens *pens, int y_top);

/* The whole scoreboard, where the original puts it. */
int bn_hud_draw(const BN_PlanarTarget *target, const uint8_t *page,
                const BN_GameState *game, uint8_t level,
                const BN_HudPens *pens);

/* The score field only, blanked - the game-over blink. */
int bn_hud_blank_score_at(const BN_PlanarTarget *target, int y_top);
int bn_hud_blank_score(const BN_PlanarTarget *target);

#endif
