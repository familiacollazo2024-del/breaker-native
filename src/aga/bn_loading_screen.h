#ifndef BN_LOADING_SCREEN_H
#define BN_LOADING_SCREEN_H
/* A tela de carregamento do original: o que BREAK.TIT faz.
 *
 * AUTOEXEC.BAS abre com BLOAD "break.tit",R. BREAK.TIT nao e uma imagem:
 * e um segundo programa Z80 (#8200-#8C00, entrada #8B7E) do mesmo
 * compilador de pilha do BREAK.PRG - o runtime esta nos mesmos enderecos,
 * RT_PUSH_L_A em #8473 e todos os outros. Ele faz, em ordem:
 *
 *   8B85  SCREEN 5                        (CHGMOD pela SUB-ROM #00D1)
 *   8B8D  SETPAG com ACPAGE=0, DPPAGE=0   (#013D)
 *   8B97  VDP R#7 = 0                     (a borda fica preta)
 *   8B9F  CLSSUB                          (#0115)
 *   8AE4  COPY "BREAK.RFF" TO (0,768)     (#019D, disco para a pagina 3)
 *   8B0C  descompacta #8000 -> #0000, #80 * #C8 = 25600 bytes de saida,
 *         com ACPAGE=2: a pagina 3 e a origem e a pagina 2 o destino
 *   8B21  le 56 bytes da linha 0 da pagina 2 e programa as 16 cores
 *         com SETPLT (#014D), uma por vez
 *   8BA8  BLTVV (0,517) 256x190 -> (0,14): a figura, que comeca na linha
 *         5 do bloco, vai para a pagina 0 na linha 14
 *
 * O RLE e por byte: bit 7 ligado repete o proximo byte, bit 7 desligado
 * copia literalmente, e os sete bits baixos mais um sao o comprimento.
 *
 * Nada disto depende do Amiga, entao mora aqui e o host testa. */
#include <stdint.h>
#include "bn_hud.h"

/* 8B0C-8B15: #80 * #C8 bytes de saida, em linhas de 128 (SCREEN 5). */
#define BN_RFF_BLOCK_BYTES   25600u
#define BN_RFF_LINE_BYTES      128u
#define BN_RFF_BLOCK_LINES     200u

/* As cinco primeiras linhas do bloco sao cabecalho; a figura vem depois.
 * 8BA8-8BBF: SY #205 = 517, que na pagina 2 (linha 512) e a linha 5. */
#define BN_RFF_HEADER_LINES      5u
#define BN_RFF_PICTURE_LINES   190u   /* NY */
#define BN_RFF_PICTURE_WIDTH   256u   /* NX */
#define BN_RFF_SCREEN_Y         14u   /* DY */

/* 8B2B-8B38 le 56 bytes, mas so as 16 primeiras palavras viram cor. */
#define BN_RFF_PALETTE_COLORS   16u

/* Descompacta o fluxo do BREAK.RFF. Devolve quantos bytes foram escritos:
 * com o arquivo original e dst_len = BN_RFF_BLOCK_BYTES isso e exatamente
 * BN_RFF_BLOCK_BYTES. Para antes se o fluxo acabar - o original nao
 * verifica isso porque o arquivo dele sempre fecha a conta. */
uint32_t bn_rff_decode(const uint8_t *src, uint32_t src_len,
                       uint8_t *dst, uint32_t dst_len);

/* As 16 cores que SETPLT recebe, em RGB de 4 bits por canal.
 * Cada entrada do cabecalho e uma palavra: o byte baixo vai para E (verde)
 * e o alto para A (vermelho nos quatro bits altos, azul nos baixos), que e
 * o par de bytes que o VDP espera num registrador de paleta. */
void bn_rff_palette(const uint8_t *block, uint16_t *rgb12);

/* Escreve a figura nos seis planos, com os pixels como canetas 0-15.
 * field_x tem de ser multiplo de 8. Devolve 0 se nao couber. */
int bn_loading_draw(const BN_PlanarTarget *target, const uint8_t *block,
                    int field_x, int top_y);

#endif
