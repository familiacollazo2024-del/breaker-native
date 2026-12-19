/* A geometria da TELA_OPCOES, conferida contra a arte que está no mapa.
 *
 * A tela não é impressa: as palavras e os desenhos fazem parte do mapa em
 * NIVEL_VRAM #1FC0, e as seleções são caixas XOR (OPC_DESENHA_J1/J2/MODO).
 * É por isso que esta tela pode existir neste port enquanto a TELA_PONTOS
 * ainda não pode: aquela precisa da CGTABL da BIOS, esta não precisa de
 * fonte nenhuma.
 *
 * As caixas vêm de três rotinas que empilham (y2, x2, y1, x1):
 *   OPC_DESENHA_MODO B3C2  x = DOIS_JOGADORES*#1C + #28..#3E, y = #11..#3E
 *   OPC_DESENHA_J1   B34F  x = CONTROLE_J1 *#20 + #44..#63, y = #42..#7E
 *   OPC_DESENHA_J2   B38B  x = CONTROLE_J2 *#20 + #44..#63, y = #82..#BE
 *
 * Se as contas estiverem certas, cada caixa cai em cima de um ícone. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_input.h"
#include "bn_line_renderer_bn39.h"
#include "bn_map_data.h"

#define OPTIONS_MAP_LINE 0x1FB8u
#define FIELD_X 32
#define BPR 40u
#define ROWS 272u

static uint8_t *plane[BN38_PLANES];
static BN38_PlanarRing ring;
static BN39_Renderer renderer;
static uint8_t *page;

/* How many pixels in the box differ from the screen's most common colour. */
static long ink_in(int x1, int y1, int x2, int y2, uint8_t background)
{
    long ink = 0;
    int x, y, p;

    for (y = y1; y <= y2; ++y)
        for (x = x1; x <= x2; ++x) {
            int sx = FIELD_X + x, pen = 0;
            for (p = 0; p < (int)BN38_PLANES; ++p) {
                uint8_t *row = bn38_ring_row(&ring, (uint8_t)p, (uint16_t)y);
                if ((row[sx >> 3] & (0x80u >> (sx & 7))) != 0u) pen |= (1 << p);
            }
            if (renderer.color_value[pen & 63] != background) ++ink;
        }
    return ink;
}

int main(void)
{
    int i, y;
    long count[64];
    uint8_t background = 0u;
    long best = -1;
    long ink[BN_CTRL_COUNT], ink2[BN_CTRL_COUNT], mode_ink[2];

    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    for (i = 0; i < (int)BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * ROWS);
        assert(plane[i]);
    }
    assert(bn38_ring_init(&ring, plane, BPR, ROWS));
    for (y = 0; y < (int)BN39_FIELD_LINES; ++y)
        assert(bn39_render_map_scanline(&renderer, page,
                   (uint16_t)(OPTIONS_MAP_LINE + (y >> 3)), (uint8_t)(y & 7),
                   &ring, (uint16_t)y));

    /* The screen's background is whatever colour covers most of it. */
    memset(count, 0, sizeof(count));
    for (y = 0; y < (int)BN39_FIELD_LINES; ++y) {
        int x, p;
        for (x = 0; x < (int)BN39_WIDTH; ++x) {
            int sx = FIELD_X + x, pen = 0;
            for (p = 0; p < (int)BN38_PLANES; ++p) {
                uint8_t *row = bn38_ring_row(&ring, (uint8_t)p, (uint16_t)y);
                if ((row[sx >> 3] & (0x80u >> (sx & 7))) != 0u) pen |= (1 << p);
            }
            ++count[pen & 63];
        }
    }
    for (i = 0; i < 64; ++i)
        if (count[i] > best) { best = count[i]; background = renderer.color_value[i]; }

    /* Each of the five control boxes has to land on a drawing. */
    for (i = 0; i < (int)BN_CTRL_COUNT; ++i) {
        int x1 = i * 0x20 + 0x44, x2 = i * 0x20 + 0x63;
        assert(x1 >= 0 && x2 < (int)BN39_WIDTH);      /* inside the field */
        ink[i]  = ink_in(x1, 0x42, x2, 0x7E, background);
        ink2[i] = ink_in(x1, 0x82, x2, 0xBE, background);
        printf("    controle %d: caixa x %3d..%3d  J1 %4ld px  J2 %4ld px\n",
               i, x1, x2, ink[i], ink2[i]);
        assert(ink[i]  > 100);    /* an icon, not empty background */
        assert(ink2[i] > 100);
    }

    /* The two rows draw the same five icons, so they carry the same ink. */
    for (i = 0; i < (int)BN_CTRL_COUNT; ++i)
        assert(ink[i] == ink2[i]);

    /* The five boxes are 32 wide and sit side by side without overlapping. */
    for (i = 1; i < (int)BN_CTRL_COUNT; ++i)
        assert((i * 0x20 + 0x44) == ((i - 1) * 0x20 + 0x63) + 1);

    /* And the player-count box lands on each of its two icons. */
    for (i = 0; i < 2; ++i) {
        int x1 = i * 0x1C + 0x28, x2 = i * 0x1C + 0x3E;
        assert(x1 >= 0 && x2 < (int)BN39_WIDTH);
        mode_ink[i] = ink_in(x1, 0x11, x2, 0x3E, background);
        printf("    %d jogador(es): caixa x %3d..%3d  %4ld px\n",
               i + 1, x1, x2, mode_ink[i]);
        /* A single small figure is a thin drawing: the two-figure icon
         * below carries well over twice its ink. */
        assert(mode_ink[i] > 50);
    }
    /* Two figures carry more ink than one - that is how you can tell the
     * box is on the right icon and not on empty background. */
    assert(mode_ink[1] > mode_ink[0]);

    puts("OPTIONS_BOXES: PASS");
    return 0;
}
