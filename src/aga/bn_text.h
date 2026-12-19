#ifndef BN_TEXT_H
#define BN_TEXT_H
/* IMPRIME_STR (A3F6) / IMPRIME_CHAR (A309): the text the menus print.
 *
 * In the original every glyph comes from CGTABL, the BIOS font pointed at by
 * #0004. That font is not in BREAK.PRG - the program only keeps the pointer
 * and lets the ROM supply the shapes - so this port draws its own, in
 * tools/gen_font_text.py. The letters are the one visible thing here that
 * does not come from the original data; everything about how they are
 * placed and coloured does.
 *
 * Each character is composed in a cell: the 8x8 glyph at (1,1), then
 * TXT_CONTORNO (A28C) puts the shadow colour on the background pixels to
 * the right, below and below-right of every glyph pixel. The background is
 * TXT_COR_FUNDO, which TELA_TITULO sets to #00 - transparent - so only the
 * glyph and its shadow reach the screen. The cursor then advances by
 * TXT_ESPACO, which is 7 on the title screen: one less than the glyph, so
 * the letters sit close together. */
#include <stdint.h>
#include "bn_hud.h"

#define BN_TEXT_ADVANCE 7u   /* TXT_ESPACO on the title screen (AF99) */

/* The globals the original sets before IMPRIME_STR. Keeping them together
 * is closer to the original than a growing list of arguments: a screen
 * sets them once and prints its lines. */
typedef struct {
    uint8_t pen_text;    /* TXT_COR */
    uint8_t pen_shadow;  /* TXT_COR_SOMBRA; equal to pen_text for none */
    uint8_t tall;        /* TXT_ALTO (A24D): every glyph row written twice,
                          * so the box is 10x18 instead of 10x10 - which is
                          * why TXT_CONTORNO walks 180 bytes, not 100 */
    uint8_t advance;     /* TXT_ESPACO: 7 on the title and points screens,
                          * 6 on the game over screen */
    uint8_t surround;    /* TXT_SOMBRA: 0 shades right, below and
                          * below-right; #FF shades all eight neighbours */
    uint8_t opaque;      /* TXT_COR_FUNDO is a colour, not transparency:
                          * the whole cell is painted with pen_bg first.
                          * TELA_RECORDES prints with it set, which is how
                          * LE_NOME erases a cell by printing a space */
    uint8_t pen_bg;      /* the pen for TXT_COR_FUNDO */
} BN_TextStyle;

/* Draw len characters of s with its top-left cell at (x, y), in screen
 * coordinates. */
void bn_text_draw_styled(const BN_PlanarTarget *target, const char *s,
                         uint16_t len, int x, int y,
                         const BN_TextStyle *style);

/* The title screen's style: plain height, spacing 7, shadow below-right. */
void bn_text_draw(const BN_PlanarTarget *target, const char *s, uint16_t len,
                  int x, int y, uint8_t pen_text, uint8_t pen_shadow);

/* The width TXT_ESPACO gives a string of len characters. */
uint16_t bn_text_width(uint16_t len);
#endif
