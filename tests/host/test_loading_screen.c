/* BREAK.TIT: o RLE do BREAK.RFF, a paleta de 16 cores e a figura nos
 * planos. Com um caminho em argv[1] escreve o PPM da tela montada. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_loading_screen.h"
#include "bn_rff_data.h"

#define BPR    40u
#define LINES 212u
#define FIELD_X 32

static uint8_t         block[BN_RFF_BLOCK_BYTES];
static uint8_t         planes[BN38_PLANES][BPR * LINES];
static BN_PlanarTarget target;
static uint16_t        palette[BN_RFF_PALETTE_COLORS];

static unsigned pen_at(unsigned x, unsigned y)
{
    unsigned pen = 0u, p;
    for (p = 0; p < BN38_PLANES; ++p) {
        const uint8_t *row = target.plane[p] + (size_t)y * BPR;
        if (row[x >> 3] & (uint8_t)(0x80u >> (x & 7u))) pen |= 1u << p;
    }
    return pen;
}

/* O pixel como o SCREEN 5 o guarda: dois por byte, esquerda no nibble alto. */
static unsigned src_pixel(unsigned x, unsigned row)
{
    uint8_t b = block[(BN_RFF_HEADER_LINES + row) * BN_RFF_LINE_BYTES + (x >> 1)];
    return (x & 1u) ? (unsigned)(b & 15u) : (unsigned)(b >> 4);
}

static void write_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    unsigned x, y;
    if (!f) return;
    fprintf(f, "P6\n320 %u\n255\n", LINES);
    for (y = 0; y < LINES; ++y)
        for (x = 0; x < 320u; ++x) {
            unsigned pen = pen_at(x, y);
            uint16_t c = (pen < BN_RFF_PALETTE_COLORS) ? palette[pen] : 0u;
            unsigned char rgb[3];
            rgb[0] = (unsigned char)(((c >> 8) & 15u) * 17u);
            rgb[1] = (unsigned char)(((c >> 4) & 15u) * 17u);
            rgb[2] = (unsigned char)((c & 15u) * 17u);
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

int main(int argc, char **argv)
{
    unsigned p, x, y, used[16], distinct = 0, lit = 0;
    uint32_t out;

    /* O arquivo do disco fecha a conta exatamente: 25600 bytes de saida,
     * sem estourar nem faltar. E o que prova que o RLE esta certo. */
    out = bn_rff_decode(bn_rff_data, BN_RFF_DATA_BYTES,
                        block, BN_RFF_BLOCK_BYTES);
    assert(out == BN_RFF_BLOCK_BYTES);

    /* Um fluxo truncado nao pode escrever fora do buffer nem travar. */
    {
        static uint8_t small[64];
        assert(bn_rff_decode(bn_rff_data, 3u, small, sizeof small) <= sizeof small);
        assert(bn_rff_decode(bn_rff_data, BN_RFF_DATA_BYTES, small,
                             sizeof small) == sizeof small);
    }

    /* As 32 primeiras palavras do bloco sao a paleta que SETPLT recebe,
     * uma cor por iteracao do laco em 8B50. A cor 0 e preta, a 1 branca
     * e a 2 amarela: o texto "Copyright 1987 Radarsoft" e amarelo. */
    bn_rff_palette(block, palette);
    assert(palette[0] == 0x000u);
    assert(palette[1] == 0xFFFu);
    assert(palette[2] == 0xFF0u);
    /* As canetas 9 a 14 sao a rampa de vermelho do logo: o verde e o azul
     * ficam em zero e o vermelho so cai. */
    for (p = 9u; p <= 14u; ++p) {
        assert(((palette[p] >> 4) & 15u) == 0u);
        assert((palette[p] & 15u) == 0u);
        assert(((palette[p] >> 8) & 15u) > 0u);
        if (p > 9u) assert(((palette[p] >> 8) & 15u) <=
                           ((palette[p - 1u] >> 8) & 15u));
    }

    for (p = 0; p < BN38_PLANES; ++p) {
        memset(planes[p], 0, sizeof planes[p]);
        target.plane[p] = planes[p];
    }
    target.row_bytes = BPR;
    target.rows = LINES;

    /* 8BA8-8BBF: 256x190 da linha 5 do bloco para a linha 14 da tela. */
    assert(bn_loading_draw(&target, block, FIELD_X, BN_RFF_SCREEN_Y));

    /* Cada pixel da figura tem de chegar como a caneta de mesmo numero. */
    for (y = 0; y < BN_RFF_PICTURE_LINES; ++y)
        for (x = 0; x < BN_RFF_PICTURE_WIDTH; ++x)
            assert(pen_at(FIELD_X + x, BN_RFF_SCREEN_Y + y) == src_pixel(x, y));

    /* Fora da figura nada foi tocado, e as margens de 32 pixels de cada
     * lado continuam na cor 0 - que e justamente o preto da borda que o
     * 8B97 poe no R#7. */
    for (y = 0; y < LINES; ++y)
        for (x = 0; x < 320u; ++x) {
            if (y >= BN_RFF_SCREEN_Y && y < BN_RFF_SCREEN_Y + BN_RFF_PICTURE_LINES
                && x >= (unsigned)FIELD_X && x < (unsigned)FIELD_X + BN_RFF_PICTURE_WIDTH)
                continue;
            assert(pen_at(x, y) == 0u);
        }

    /* A figura usa a paleta inteira e nenhuma caneta acima de 15, senao
     * os seis planos nao bastariam. */
    memset(used, 0, sizeof used);
    for (y = 0; y < BN_RFF_PICTURE_LINES; ++y)
        for (x = 0; x < BN_RFF_PICTURE_WIDTH; ++x) {
            unsigned pen = pen_at(FIELD_X + x, BN_RFF_SCREEN_Y + y);
            assert(pen < 16u);
            if (!used[pen]++) ++distinct;
            if (pen != 0u) ++lit;
        }
    /* Das 16 cores programadas a figura usa cinco: o preto do fundo, o
     * amarelo dos dois textos e as tres do logo - #8 no realce, #A na
     * face e #C na sombra. As outras onze estao na paleta e nao aparecem
     * em lugar nenhum. */
    assert(distinct == 5u);
    assert(used[0] && used[2] && used[8] && used[10] && used[12]);
    assert(lit == 8203u);

    /* Fora dos limites: nao escreve. */
    assert(!bn_loading_draw(&target, block, FIELD_X + 1, BN_RFF_SCREEN_Y));
    assert(!bn_loading_draw(&target, block, FIELD_X,
                            (int)(LINES - BN_RFF_PICTURE_LINES + 1u)));
    assert(!bn_loading_draw(&target, block, 128, BN_RFF_SCREEN_Y));

    if (argc > 1) write_ppm(argv[1]);
    printf("loading screen: %u bytes, %u cores, %u pixels acesos\n",
           (unsigned)out, distinct, lit);
    return 0;
}
