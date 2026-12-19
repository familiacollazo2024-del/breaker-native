#ifndef BN_FONT_DIGITS_H
#define BN_FONT_DIGITS_H

/* The original scoreboard font: ten 8x8 digit glyphs, FONTE_DIGITOS at #91D6
 * of BREAK.PRG. Regenerate with tools/gen_font_digits.py.
 *
 * These are the only glyphs the game program carries. The lettered screens -
 * the high-score table (TELA_PONTOS) and the menus - go through IMPRIME_CHAR
 * and the MSX BIOS font at CGTABL, which lives in the machine's ROM and is in
 * neither BREAK.PRG nor BREAK.VD1/VD2. So numbers can be drawn exactly as the
 * original drew them, and words cannot be drawn at all yet. */

#include <stdint.h>

#define BN_FONT_DIGIT_COUNT 10u
#define BN_FONT_DIGIT_BYTES  8u

extern const uint8_t bn_font_digits[BN_FONT_DIGIT_COUNT][BN_FONT_DIGIT_BYTES];

#endif
