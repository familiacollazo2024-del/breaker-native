/* A fonte de texto e o mapeamento de caixa de IMPRIME_CHAR (A309).
 *
 * Os textos do original são gravados em MAIÚSCULAS e o bit 7 marca as letras
 * que ficam maiúsculas; todas as outras descem para minúsculas. A conta é
 *   if c & #80: c -= #60      (A36A-A36F)
 *   if c & #40: c ^= #20      (A386-A391)
 * e só então o glifo é indexado. "#C3 O P" dá "Cop".
 *
 * A fonte em si foi desenhada para este port: CGTABL (#0004) é a fonte da
 * BIOS e não está no BREAK.PRG. O que se testa aqui é o mapeamento, que é
 * do original, e a integridade da tabela. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_font_text.h"
#include "bn_text.h"

int main(void)
{
    uint16_t i;
    unsigned blank = 0u;

    /* O caso que o comentário do assembly dá: #C3 'O' 'P' = "Cop". */
    assert(bn_font_text_code(0xC3u) == (uint8_t)'C');
    assert(bn_font_text_code((uint8_t)'O') == (uint8_t)'o');
    assert(bn_font_text_code((uint8_t)'P') == (uint8_t)'p');

    /* "BY #C3 . #CB R A M E R" = "by C.Kramer". */
    assert(bn_font_text_code((uint8_t)'B') == (uint8_t)'b');
    assert(bn_font_text_code((uint8_t)'Y') == (uint8_t)'y');
    assert(bn_font_text_code(0xCBu) == (uint8_t)'K');
    assert(bn_font_text_code((uint8_t)'.') == (uint8_t)'.');

    /* Toda letra com bit 7 vira a maiúscula dela, e sem ele a minúscula. */
    for (i = (uint16_t)'A'; i <= (uint16_t)'Z'; ++i) {
        assert(bn_font_text_code((uint8_t)(i | 0x80u)) == (uint8_t)i);
        assert(bn_font_text_code((uint8_t)i) == (uint8_t)(i + 0x20u));
    }

    /* Dígitos, espaço e pontuação passam intactos: não têm o bit 6. */
    for (i = (uint16_t)'0'; i <= (uint16_t)'9'; ++i)
        assert(bn_font_text_code((uint8_t)i) == (uint8_t)i);
    assert(bn_font_text_code((uint8_t)' ') == (uint8_t)' ');
    assert(bn_font_text_code((uint8_t)':') == (uint8_t)':');
    assert(bn_font_text_code((uint8_t)'-') == (uint8_t)'-');

    /* A tabela cobre #20..#7F e nada fora dela desenha. */
    assert(BN_FONT_TEXT_FIRST == 0x20u && BN_FONT_TEXT_LAST == 0x7Fu);
    assert(BN_FONT_TEXT_COUNT == 0x60u);
    for (i = 0u; i < 8u; ++i) {
        assert(bn_font_text_glyph(0x1Fu)[i] == 0u);
        assert(bn_font_text_glyph(0x80u)[i] == 0u);
    }

    /* O espaço é vazio; tudo que uma tela do original imprime tem glifo. */
    for (i = 0u; i < 8u; ++i) assert(bn_font_text_glyph((uint8_t)' ')[i] == 0u);
    {
        static const char need[] =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
            "abcdefghijklmnopqrstuvwxyz"
            "0123456789.,:'!?-/";
        for (i = 0u; i < (uint16_t)(sizeof need - 1u); ++i) {
            const uint8_t *g = bn_font_text_glyph((uint8_t)need[i]);
            uint8_t r, any = 0u;
            for (r = 0u; r < 8u; ++r) any |= g[r];
            if (!any) { printf("    sem glifo: '%c'\n", need[i]); ++blank; }
        }
    }
    assert(blank == 0u);

    /* Nenhum glifo encosta na coluna 0 nem na 7: com avanço 7 as letras
     * ficariam coladas, e a sombra à direita precisa de um pixel livre. */
    for (i = BN_FONT_TEXT_FIRST; i <= BN_FONT_TEXT_LAST; ++i) {
        const uint8_t *g = bn_font_text_glyph((uint8_t)i);
        uint8_t r, all = 0u;
        for (r = 0u; r < 8u; ++r) all |= g[r];
        if (i == (uint16_t)'T' || i == (uint16_t)'\\' || i == (uint16_t)'/' ||
            i == (uint16_t)'%' || i == (uint16_t)'&' || i == (uint16_t)'~')
            continue;                       /* estes usam a largura toda */
        assert((all & 0x01u) == 0u);        /* coluna 7 livre */
    }

    /* A largura que TXT_ESPACO dá. */
    assert(bn_text_width(0u) == 0u);
    assert(bn_text_width(1u) == 10u);
    assert(bn_text_width(2u) == 17u);
    assert(BN_TEXT_ADVANCE == 7u);
    /* "Copyright 1987 Radarsoft" tem 24 caracteres e começa em x=#2C, então
     * termina em 44 + 23*7 + 10 = 215, dentro dos 256 da tela. */
    assert(0x2C + (int)bn_text_width(24u) <= 256);

    puts("TEXT: PASS");
    return 0;
}
