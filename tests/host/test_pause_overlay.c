/* The port's own pause overlay. NOT IN THE ORIGINAL - Breaker has no
 * pause at all: JOGO_LACO (B934-B9AF) compares one key code, #1B, and
 * INT_JOGO (9ED2) never reads the keyboard. What is testable here is
 * that the word is spelled in the original's text encoding and that it
 * sits inside the 256-pixel playfield.
 *
 * bn_font_text_code (A36A-A391) takes #60 off a byte with bit 7 and then
 * flips #20 when bit 6 is set, so a plain 'P' comes out lowercase and
 * only #D0 gives the capital. Getting that backwards would put "pause"
 * on the screen, which no test of the frontend would ever catch because
 * the frontend needs Intuition and Paula to run at all. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_font_text.h"
#include "bn_text.h"

#define BPR   40u
#define ROWS 192u
#define PLANES 6u
#define FIELD_X   32
#define FIELD_W  256
#define PAUSE_X  (FIELD_X + 0x6F)
#define PAUSE_Y  0x5C

/* The bytes bn_frontend.c draws. */
static const char pause_text[] = {
    (char)0xD0, (char)0xC1, (char)0xD5, (char)0xD3, (char)0xC5
};

static uint8_t planes[PLANES][BPR * ROWS];

int main(void)
{
    BN_PlanarTarget t;
    unsigned i, p, x, y;
    unsigned lit = 0u, min_x = 9999u, max_x = 0u, min_y = 9999u, max_y = 0u;
    uint16_t width;

    /* 1. The five bytes are the five capitals. */
    {
        static const char want[] = "PAUSE";
        for (i = 0u; i < sizeof pause_text; ++i) {
            uint8_t code = bn_font_text_code((uint8_t)pause_text[i]);
            printf("  %02X -> %02X ('%c'), wanted '%c'\n",
                   (unsigned)(uint8_t)pause_text[i], code,
                   code >= 32u && code < 127u ? (char)code : '?', want[i]);
            assert(code == (uint8_t)want[i]);
        }
        /* And the plain letter really would come out lowercase, which is
         * the mistake this guards against. */
        assert(bn_font_text_code((uint8_t)'P') == (uint8_t)'p');
    }

    /* 2. It is drawn, and every pixel of it is inside the playfield. */
    for (p = 0u; p < PLANES; ++p) {
        memset(planes[p], 0, sizeof planes[p]);
        t.plane[p] = planes[p];
    }
    t.row_bytes = BPR;
    t.rows = ROWS;

    bn_text_draw(&t, pause_text, (uint16_t)sizeof pause_text,
                 PAUSE_X, PAUSE_Y, 15u, 0u);

    for (y = 0u; y < ROWS; ++y)
        for (x = 0u; x < BPR * 8u; ++x) {
            unsigned on = 0u;
            for (p = 0u; p < PLANES; ++p)
                if (planes[p][y * BPR + (x >> 3)] & (0x80u >> (x & 7u))) on = 1u;
            if (!on) continue;
            ++lit;
            if (x < min_x) min_x = x;
            if (x > max_x) max_x = x;
            if (y < min_y) min_y = y;
            if (y > max_y) max_y = y;
        }

    width = bn_text_width((uint16_t)sizeof pause_text);
    printf("  %u pixels, x %u..%u, y %u..%u, advance width %u\n",
           lit, min_x, max_x, min_y, max_y, (unsigned)width);

    assert(lit > 40u);                       /* five letters really drawn */
    assert(min_x >= (unsigned)FIELD_X);
    assert(max_x < (unsigned)(FIELD_X + FIELD_W));
    assert(max_y < ROWS);

    /* 3. And it is roughly centred on the field, so it cannot be mistaken
     * for part of the scenery at one edge. */
    {
        int centre = (int)((min_x + max_x) / 2u);
        int want = FIELD_X + FIELD_W / 2;
        printf("  centred at %d, field centre %d\n", centre, want);
        assert(centre > want - 24 && centre < want + 24);
    }

    puts("pause overlay: spelled in capitals and inside the playfield");
    return 0;
}
